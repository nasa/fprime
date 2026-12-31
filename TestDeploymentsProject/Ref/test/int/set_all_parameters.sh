#!/usr/bin/env bash
#
# Set and save every parameter in the Ref deployment, then capture and verify them as a
# PrmDpWriter data product snapshot.
#
# Each parameter is set with PRM_SET, which updates the value in the owning
# component's local parameter copy, and then saved with PRM_SAVE, which pushes that
# value to the PrmDb working set. Neither writes the database to disk: the single
# FileHandling.prmDb.PRM_SAVE_FILE at the end does that, so the values survive a
# restart.
#
# The snapshot is then requested from PrmDataProducts.prmDpWriter, which reads the same
# values back over its getPrm port and writes them to disk as data products, and
# verify_parameter_dp.py decodes those products and checks them against the values sent.
#
# Requires a running GDS session for the Ref deployment (fprime-gds --deployment ...).
#
# Usage:
#   ./set_all_parameters.sh [DEPLOYMENT_PATH]
#
# DEPLOYMENT_PATH defaults to the Ref build artifacts directory. The values below are
# non-default on purpose, so that a save-and-reload can be seen to have taken effect;
# edit them to taste -- but keep EXPECTED in verify_parameter_dp.py in step with them.
#
# The verification step needs `fprime-dp prm`, which postdates some fprime-gds releases. If
# the installed fprime-gds does not have it, set FPRIME_GDS_SRC to the src directory of a
# checkout that does; it is passed through to verify_parameter_dp.py.

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEPLOYMENT="${1:-$(cd "${SCRIPT_DIR}/../../../" && pwd)/build-artifacts/Linux/Ref}"

if [ ! -d "${DEPLOYMENT}" ]; then
    echo "Deployment path not found: ${DEPLOYMENT}" >&2
    exit 1
fi

DICTIONARY="${DEPLOYMENT}/dict/RefTopologyDictionary.json"

# PrmDataProducts.prmDpFileWriter writes to PrmDataProductsConfig::Paths::dpDir, which is
# relative to the flight software's working directory, not to this script's.
DP_DIR="${DEPLOYMENT}/bin/DpCat"

# The parameter ID ranges to snapshot. PrmDpWriter cannot enumerate the database: it probes
# every ID in the requested range, so the range is capped at PrmDpWriterCfg::MAX_IDS_PER_REQUEST
# (1024 by default). The Ref parameter IDs sit in two clusters 0x2000 apart, far wider than that
# cap, so each cluster is requested separately rather than as one span.
#   Ref.typeDemo  0x10005000 - 0x10005004
#   Ref.wasmSeq   0x10007000 - 0x10007004
PRM_ID_RANGES=(
    "$((0x10005000)) $((0x10005004))"
    "$((0x10007000)) $((0x10007004))"
)

# 0 selects the EntryContainer default priority from the model
# (Svc::PrmDpWriterCfg::DEFAULT_DP_PRIORITY) rather than overriding it.
DP_PRIORITY=0

send() {
    echo ">>> $1 ${2-}"
    if [ $# -ge 2 ]; then
        fprime-cli command-send -d "${DEPLOYMENT}" "$1" --arguments "$2"
    else
        fprime-cli command-send -d "${DEPLOYMENT}" "$1"
    fi
}

# Set then save, as a pair. command-send does not wait for the command response, so a rejected
# set is not detected here: the save still runs and stores the value the component already held.
set_and_save() {
    send "$1_PRM_SET" "$2"
    send "$1_PRM_SAVE"
}

# ----------------------------------------------------------------------
# Ref.typeDemo -- enum, array-of-enum, and struct-of-enum parameters
#
# Array and struct arguments are passed as a single JSON string. Enum members are
# given by their bare name (ONE, TWO, RED, BLUE), not qualified as Ref.Choice.RED.
# ----------------------------------------------------------------------

# Ref.Choice enum
set_and_save Ref.typeDemo.CHOICE_PRM 'RED'

# Ref.ManyChoices: 2-element array of Ref.Choice
set_and_save Ref.typeDemo.CHOICES_PRM '["TWO","BLUE"]'

# Ref.ManyChoices again (the "too many choices" demo parameter)
set_and_save Ref.typeDemo.EXTRA_CHOICES_PRM '["RED","ONE"]'

# Ref.ChoicePair: struct of two Ref.Choice members
set_and_save Ref.typeDemo.CHOICE_PAIR_PRM '{"firstChoice":"TWO","secondChoice":"RED"}'

# Ref.ChoiceSlurry: struct holding an array-of-array, a scalar enum, a nested
# struct, and a U8 member array
set_and_save Ref.typeDemo.GLUTTON_OF_CHOICE_PRM '{"tooManyChoices":[["ONE","TWO"],["RED","BLUE"]],"separateChoice":"BLUE","choicePair":{"firstChoice":"RED","secondChoice":"ONE"},"choiceAsMemberArray":[1,2]}'

# ----------------------------------------------------------------------
# Ref.wasmSeq -- scalar parameters
# ----------------------------------------------------------------------

# F32, default 60.0
set_and_save Ref.wasmSeq.HOST_FUNCTION_TIMEOUT_SECS '45.0'

# FwSizeType, default 1000
set_and_save Ref.wasmSeq.INSTRUCTION_FUEL '2000'

# string size 240, default "". Acts as a containment boundary when non-empty, so a
# sequence path with a ".." component is rejected rather than escaping the prefix.
set_and_save Ref.wasmSeq.SEQ_BASE_DIR '/seq'

# bool, default false
set_and_save Ref.wasmSeq.READ_BACKTRACE_ENABLED 'true'

# bool, default true. Setting this false stops the engine enforcing the sequence CRC
# at load time; a sequence that carries an fp1 section is still validated.
set_and_save Ref.wasmSeq.REQUIRE_CRC 'false'

# ----------------------------------------------------------------------
# Write the parameter database to disk
#
# Until this runs, every PRM_SAVE above has only updated the in-memory working set:
# the values would be lost on restart. The file written is
# FileHandlingConfig::Paths::prmDbFile ("PrmDb.dat") relative to the process working
# directory.
# ----------------------------------------------------------------------

send FileHandling.prmDb.PRM_SAVE_FILE

echo "All Ref parameters set, saved, and written to the parameter database."

# ----------------------------------------------------------------------
# Generate the parameter data product snapshot
#
# REQUEST_DP queries getPrm once per ID across the range and packs the values that come back
# into EntryContainer data products, which prmDpFileWriter writes to DP_DIR. Only the IDs the
# database reports as valid land in the snapshot, so an ID in the range that was never set is
# skipped rather than being recorded as empty.
#
# fprime-cli command-send returns once the command is sent; it does not wait for the command
# response. The short wait after the loop therefore covers both the snapshot itself and
# prmDpFileWriter -- a separate active component, further down the pipeline -- writing the
# containers to disk before the files are read back.
# ----------------------------------------------------------------------

echo
echo "Requesting parameter data product snapshots..."

# Snapshots from earlier runs would be merged with this one, and the newest value of each
# parameter kept. That is the right behavior for reading a flight directory, but here it could
# mask a snapshot this run failed to write, so the directory starts empty.
if [ -d "${DP_DIR}" ]; then
    rm -f "${DP_DIR}"/*.fdp
fi

for range in "${PRM_ID_RANGES[@]}"; do
    read -r start_id end_id <<< "${range}"
    printf '>>> REQUEST_DP [0x%x, 0x%x]\n' "${start_id}" "${end_id}"
    fprime-cli command-send -d "${DEPLOYMENT}" \
        PrmDataProducts.prmDpWriter.REQUEST_DP \
        --arguments "${start_id}" "${end_id}" "${DP_PRIORITY}"
done

sleep 2

if ! compgen -G "${DP_DIR}/*.fdp" > /dev/null; then
    echo "No data products were written to ${DP_DIR}" >&2
    echo "Check the GDS event log for NotConfigured, BufferFailed or NoEntriesInRange events." >&2
    exit 1
fi

echo
echo "Data products written to ${DP_DIR}:"
ls -1 "${DP_DIR}"/*.fdp

# ----------------------------------------------------------------------
# Decode and verify the snapshot
#
# verify_parameter_dp.py runs `fprime-dp prm`, which recovers each parameter's typed value
# from its EntryRecord using the dictionary, and compares the result against the values set
# above. A mismatch exits nonzero, so this script can be used as a check.
# ----------------------------------------------------------------------

echo
echo "Verifying the snapshot against the values that were set..."
"${SCRIPT_DIR}/verify_parameter_dp.py" --dictionary "${DICTIONARY}" --bin-dir "${DP_DIR}"
