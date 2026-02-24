#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
CONFIGURE_ARGS=()
BUILD_ARGS=()

while (($#)); do
    case "$1" in
        --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --bundled-sdl)
            CONFIGURE_ARGS+=("--bundled-sdl")
            shift
            ;;
        --)
            shift
            BUILD_ARGS+=("$@")
            break
            ;;
        *)
            BUILD_ARGS+=("$1")
            shift
            ;;
    esac
done

if [[ ! -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
    "${ROOT_DIR}/scripts/configure.sh" --build-dir "${BUILD_DIR}" "${CONFIGURE_ARGS[@]}"
fi

if command -v nproc >/dev/null 2>&1; then
    JOBS="${JOBS:-$(nproc)}"
else
    JOBS="${JOBS:-4}"
fi

cmake --build "${BUILD_DIR}" -j"${JOBS}" "${BUILD_ARGS[@]}"
