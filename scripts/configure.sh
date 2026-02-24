#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
BUNDLED_SDL="OFF"
EXTRA_ARGS=()

while (($#)); do
    case "$1" in
        --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --bundled-sdl)
            BUNDLED_SDL="ON"
            shift
            ;;
        --)
            shift
            EXTRA_ARGS+=("$@")
            break
            ;;
        *)
            EXTRA_ARGS+=("$1")
            shift
            ;;
    esac
done

cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -DDYNADRAW_USE_BUNDLED_SDL="${BUNDLED_SDL}" "${EXTRA_ARGS[@]}"
