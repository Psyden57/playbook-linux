#!/bin/sh
# Evaluate the PVRSRV_BRIDGE_* command ids from the SHIPPED KM headers with the
# SHIPPED build flags, using the C PREPROCESSOR only.  Session 93.
#
# Why not read the #define chain by eye (trap 452): pvr_bridge.h / sgx_bridge.h
# are full of `#if` ABI forks and commands gated on TRANSFER_QUEUE /
# SGX_FEATURE_2D_HARDWARE / PDUMP, and the headers pull in kernel types.  This
# runs `gcc -E -dM` with the module's own -D/-I list and prelude -- the same
# chain the build used -- then evaluates the resulting constant expressions.
#
# PVRSRV_GET_BRIDGE_ID(X) == _IOC_NR(X) == idx on this KM, and the UM writes
# PVRSRV_IOWR(idx) into ui32BridgeID, so `idx` is what a package carries at
# offset 0 of PVRSRV_BRIDGE_PACKAGE.
#
# Usage:  pvr-bridge-ids.sh
# Output: "<index>  <NAME>" ascending, then the table size.
set -e

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$HERE
while [ "$ROOT" != "/" ] && [ ! -d "$ROOT/.git" ]; do ROOT=$(dirname "$ROOT"); done
K="$ROOT/local/kernel-tree"
PVR="$K/drivers/gpu/drm/pvrsgx"
EK="$PVR/1.17.4948957/eurasia_km"
CMD="$PVR/.pvr-drv.o.cmd"
CC=${CC:-gcc}

if [ ! -f "$CMD" ]; then
    echo "no $CMD -- build the module once so the flags exist" >&2
    exit 1
fi

FLAGS=$(sed 's/^[^:]*:= *//' "$CMD" | tr ' ' '\n' \
    | grep -E '^-D|^-I' \
    | grep -vE '^-DKBUILD|^-D__KBUILD' \
    | sed "s#^-I\./#-I$PVR/#g" \
    | tr '\n' ' ')

TMP=$(mktemp /tmp/pvrbid.XXXXXX.c)
trap 'rm -f "$TMP"' EXIT
{
    echo '#include "pvr_bridge.h"'
    echo '#include "sgx_bridge.h"'
} > "$TMP"

# shellcheck disable=SC2086
$CC -E -dM -w \
    -I"$EK/services4/include" \
    -I"$EK/services4/include/env/linux" \
    -I"$EK/include4" \
    -I"$K/arch/arm/include" \
    -I"$K/arch/arm/include/generated" \
    -I"$K/arch/arm/include/uapi" \
    -I"$K/arch/arm/include/generated/uapi" \
    -I"$K/include" \
    -I"$K/include/uapi" \
    -I"$K/include/generated" \
    -I"$K/include/generated/uapi" \
    -include "$K/include/linux/compiler-version.h" \
    -include "$K/include/linux/kconfig.h" \
    -include "$K/include/linux/compiler_types.h" \
    $FLAGS "$TMP" 2>/tmp/pvr-bridge-ids.err \
  > /tmp/pvr-bridge-ids.macros || {
        echo "preprocess failed; log tail:" >&2
        tail -15 /tmp/pvr-bridge-ids.err >&2
        exit 1
    }

exec python3 "$HERE/pvr-bridge-ids-eval.py" /tmp/pvr-bridge-ids.macros
