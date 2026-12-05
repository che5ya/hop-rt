#!/usr/bin/env bash
set -euo pipefail
args=()
for arg in "$@"; do
    if [[ "$arg" == "-lunwind" ]]; then
        args+=("$("$HOP_REAL_CC" -print-file-name=libunwind.a)")
    else
        args+=("$arg")
    fi
done
exec "${HOP_REAL_CC:?}" "${args[@]}" "${HOP_ABI_LIB:?}" -static-libgcc --unwindlib=none \
    -Wl,--major-os-version,6,--minor-os-version,3,--major-subsystem-version,6,--minor-subsystem-version,3,--stack,8388608
