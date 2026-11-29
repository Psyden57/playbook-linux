#!/bin/sh
# Build libdbm (LGPL-2.1) for the PlayBook's musl root, with the dumb-buffer
# pitch fix applied at source.
#
# WHY THIS EXISTS.  libdbm is the PowerVR DDK's dumb-buffer manager.  Upstream
# and the shipped 1.17.4948957 binary create every linear buffer as
#     width = 1, height = <total bytes>, bpp = 8
# and omapdrm aligns the SCANLINE PITCH to 8 bytes (drm_mode_size_dumb(dev,
# args, SZ_8, 0)), so a 1-pixel-wide request gets an 8-byte pitch and every
# buffer is allocated 8x too large.  Measured on this unit: 2,457,600 B asked
# for -> 19,660,800 B allocated (report 271; tools/bench/gpu/dbmtchk.c).
#
# We previously worked around it with an LD_PRELOAD ioctl shim
# (tools/bench/gpu/dbmfix.c) because no source was available.  maemo-leste
# publishes the source, so the fix now lives where the defect is.
#
# PATCH.  kernel/vendor/dbm-1.17.4948957/dbm.c re-expresses the same byte count
# as one wide 8-bpp scanline (width = <bytes>, height = 1), so pitch == bytes
# and size == bytes.  dbm_stock.c is the unpatched upstream file, kept so the
# fix can be re-validated as an A/B rather than asserted.
#
# USAGE
#   tools/bench/gpu/build-libdbm.sh [--stock] [--out DIR]
#     --stock   build dbm_stock.c instead (the control arm)
#     --out     output directory (default: the vendor dir)
#
# REQUIRES the musl cross-compiler (tools/env.sh exports MUSL_CC) and headers
# for libdrm + gbm.  libdrm ships no unversioned .so on the unit, so pass the
# device's libdrm to link against with DBM_LIBDRM=/path/to/libdrm.so.2.
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)
src=$root/kernel/vendor/dbm-1.17.4948957
out=$src
file=$src/dbm.c

while [ $# -gt 0 ]; do
	case $1 in
	--stock) file=$src/dbm_stock.c; shift ;;
	--out) out=$2; shift 2 ;;
	-h|--help) sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
	*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done

. "$root/tools/env.sh" 2>/dev/null || true
CC=${MUSL_CC:-}
if [ -z "$CC" ] || [ ! -x "$CC" ]; then
	echo "build-libdbm: no musl compiler; run '. tools/env.sh' (needs" >&2
	echo "  local/toolchains/armv7-musl-eabihf) or set MUSL_CC" >&2
	exit 1
fi

if [ -z "${DBM_LIBDRM:-}" ]; then
	echo "build-libdbm: set DBM_LIBDRM to the device's libdrm.so.2" >&2
	echo "  (libdbm needs libdrm at link time; the unit has no unversioned .so)" >&2
	exit 1
fi

# The two headers libdrm/gbm do not install into the cross sysroot for this
# vintage.  DBM_INC may name a directory holding xf86drm.h and gbm.h.
inc=${DBM_INC:-$src/include}
if [ ! -f "$inc/xf86drm.h" ] || [ ! -f "$inc/gbm.h" ]; then
	echo "build-libdbm: $inc must hold xf86drm.h and gbm.h (set DBM_INC)" >&2
	exit 1
fi

sysroot=$("$CC" -print-sysroot)

mkdir -p "$out"
echo "build-libdbm: source $(basename "$file")"
# The shipped library carries SONAME libdbm.so.1 (verified on the unit: the
# string is present in /usr/lib/libdbm.so.1.17.4948957).  A build without it
# would let the loader record the FILE NAME instead, so set it explicitly --
# upstream gets this from libtool's -version-info in dbm/Makefile.am.
"$CC" -fPIC -O2 -Wall -shared \
	-Wl,-soname,libdbm.so.1 \
	-o "$out/libdbm.so" \
	"$file" "$src/dbm_helpers.c" \
	-I"$src" -I"$inc" \
	-I"$sysroot/include" -I"$sysroot/include/drm" \
	"$DBM_LIBDRM"

echo "build-libdbm: wrote $out/libdbm.so ($(wc -c < "$out/libdbm.so") B)"
echo "  validate with tools/bench/gpu/dbmcheck.c (A/B against --stock)"
