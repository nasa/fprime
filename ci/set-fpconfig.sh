#!/usr/bin/env bash
# Set FpConfig.h toggles for a CI configuration profile.
# Usage, from the repository root: ci/set-fpconfig.sh [NAME=VALUE]...
#
# FpConfig.h guards each default with "#ifndef NAME", so a "#define NAME VALUE"
# inserted above the guard replaces the default.
set -euo pipefail

HEADER="default/config/FpConfig.h"

for SETTING in "$@"; do
    NAME="${SETTING%%=*}"
    VALUE="${SETTING#*=}"
    if [ "$(grep -cx "#ifndef ${NAME}" "${HEADER}")" != "1" ]; then
        echo "[ERROR] Expected exactly one '#ifndef ${NAME}' in ${HEADER}" >&2
        exit 1
    fi
    sed -i "s/^#ifndef ${NAME}\$/#define ${NAME} ${VALUE}\n&/" "${HEADER}"
done
git diff -- "${HEADER}"
