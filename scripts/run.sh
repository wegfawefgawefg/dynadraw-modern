#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${ROOT_DIR}/build"
BIN_NAME="dynadraw_modern"
PROGRAM_ARGS=()
BUILD_ARGS=()
REQUEST_FLOATING=0
TARGET_WIDTH=""
TARGET_HEIGHT=""

while (($#)); do
    case "$1" in
        --build-dir)
            BUILD_DIR="$2"
            shift 2
            ;;
        --bundled-sdl)
            BUILD_ARGS+=("--bundled-sdl")
            shift
            ;;
        --)
            shift
            PROGRAM_ARGS+=("$@")
            break
            ;;
        *)
            PROGRAM_ARGS+=("$1")
            shift
            ;;
    esac
done

BIN_PATH="${BUILD_DIR}/${BIN_NAME}"
if [[ ! -x "${BIN_PATH}" ]]; then
    "${ROOT_DIR}/scripts/build.sh" --build-dir "${BUILD_DIR}" "${BUILD_ARGS[@]}"
fi

for ((i = 0; i < ${#PROGRAM_ARGS[@]}; ++i)); do
    arg="${PROGRAM_ARGS[i]}"
    case "${arg}" in
        --floating)
            REQUEST_FLOATING=1
            ;;
        --size=*)
            if [[ "${arg#--size=}" =~ ^([0-9]+)x([0-9]+)$ ]]; then
                TARGET_WIDTH="${BASH_REMATCH[1]}"
                TARGET_HEIGHT="${BASH_REMATCH[2]}"
            fi
            ;;
        --size)
            if ((i + 1 < ${#PROGRAM_ARGS[@]})) && [[ "${PROGRAM_ARGS[i + 1]}" =~ ^([0-9]+)x([0-9]+)$ ]]; then
                TARGET_WIDTH="${BASH_REMATCH[1]}"
                TARGET_HEIGHT="${BASH_REMATCH[2]}"
            fi
            ;;
        --width=*)
            if [[ "${arg#--width=}" =~ ^[0-9]+$ ]]; then
                TARGET_WIDTH="${arg#--width=}"
            fi
            ;;
        --width)
            if ((i + 1 < ${#PROGRAM_ARGS[@]})) && [[ "${PROGRAM_ARGS[i + 1]}" =~ ^[0-9]+$ ]]; then
                TARGET_WIDTH="${PROGRAM_ARGS[i + 1]}"
            fi
            ;;
        --height=*)
            if [[ "${arg#--height=}" =~ ^[0-9]+$ ]]; then
                TARGET_HEIGHT="${arg#--height=}"
            fi
            ;;
        --height)
            if ((i + 1 < ${#PROGRAM_ARGS[@]})) && [[ "${PROGRAM_ARGS[i + 1]}" =~ ^[0-9]+$ ]]; then
                TARGET_HEIGHT="${PROGRAM_ARGS[i + 1]}"
            fi
            ;;
    esac
done

if [[ "${REQUEST_FLOATING}" -eq 1 ]] && command -v i3-msg >/dev/null 2>&1 && i3-msg -t get_version >/dev/null 2>&1; then
    "${BIN_PATH}" "${PROGRAM_ARGS[@]}" &
    APP_PID=$!

    for _ in {1..80}; do
        if ! kill -0 "${APP_PID}" 2>/dev/null; then
            break
        fi

        i3-msg "[pid=${APP_PID}]" floating enable >/dev/null 2>&1 || true
        i3-msg "[pid=${APP_PID}]" move position center >/dev/null 2>&1 || true
        i3-msg "[title=\"^dynadraw-modern.*\"]" floating enable >/dev/null 2>&1 || true

        if [[ -n "${TARGET_WIDTH}" && -n "${TARGET_HEIGHT}" ]]; then
            i3-msg "[pid=${APP_PID}]" resize set "${TARGET_WIDTH}" "${TARGET_HEIGHT}" >/dev/null 2>&1 || true
            i3-msg "[title=\"^dynadraw-modern.*\"]" resize set "${TARGET_WIDTH}" "${TARGET_HEIGHT}" >/dev/null 2>&1 || true
        fi

        sleep 0.05
    done

    wait "${APP_PID}"
    exit $?
fi

if [[ "${REQUEST_FLOATING}" -eq 1 ]]; then
    echo "warning: --floating requested but i3 IPC not available; running without i3 floating rule" >&2
fi

exec "${BIN_PATH}" "${PROGRAM_ARGS[@]}"
