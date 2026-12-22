#!/usr/bin/env bash
# Set FpConfig.h toggles for a CI configuration profile.
# Usage, from the repository root: bash ci/set-fpconfig.sh [NAME=VALUE]...
#
# FpConfig.h guards each default with "#ifndef NAME", so a "#define NAME VALUE"
# inserted above the guard replaces the default, however the default is formatted.
set -euo pipefail

HEADER="default/config/FpConfig.h"

for SETTING in "$@"; do
    if [[ ! "${SETTING}" =~ ^[A-Za-z_][A-Za-z0-9_]*=[A-Za-z0-9_]+$ ]]; then
        echo "[ERROR] Expected NAME=VALUE, got '${SETTING}'" >&2
        exit 1
    fi
    NAME="${SETTING%%=*}"
    VALUE="${SETTING#*=}"
    if [ "$(grep -cx "#ifndef ${NAME}" "${HEADER}")" != "1" ]; then
        echo "[ERROR] Expected exactly one '#ifndef ${NAME}' in ${HEADER}" >&2
        exit 1
    fi
    # perl rather than sed: in-place editing differs between GNU and macOS sed
    perl -pi -e "s/^#ifndef ${NAME}\$/#define ${NAME} ${VALUE}\n\$&/" "${HEADER}"
done
git diff -- "${HEADER}"
