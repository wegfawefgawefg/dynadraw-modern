#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_ARGS=()
PROGRAM_ARGS=()
SEEN_SEPARATOR=0

while (($#)); do
    case "$1" in
        --)
            SEEN_SEPARATOR=1
            shift
            ;;
        *)
            if [[ "${SEEN_SEPARATOR}" -eq 0 ]]; then
                BUILD_ARGS+=("$1")
            else
                PROGRAM_ARGS+=("$1")
            fi
            shift
            ;;
    esac
done

"${ROOT_DIR}/scripts/build.sh" "${BUILD_ARGS[@]}"
"${ROOT_DIR}/scripts/run.sh" "${BUILD_ARGS[@]}" -- "${PROGRAM_ARGS[@]}"
