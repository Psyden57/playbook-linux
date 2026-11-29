#!/bin/sh
# ukernel-roundtrip.sh — disassemble a µkernel image to editable assembly and
# reassemble it, proving the round-trip is exact.
#
# WHY.  "Extracted, but only patchable as a binary" was an assumption; it is false
# (report 294).  The images round-trip byte-identically, so a vendor µkernel is
# editable at instruction level: change an instruction, rebuild, know exactly what
# changed.
#
# USAGE
#   tools/bench/gpu/ukernel-roundtrip.sh IMAGE.bin [--out DIR] [--check MD5]
#
#   IMAGE.bin   a µkernel image (e.g. from extract-uk117-ukernel.sh, or the DDK's
#               own ukernel.bin)
#   --out       work directory (default: a dir beside the image)
#   --check     expected md5 of the reassembled image; exits 1 on mismatch
#
# OUTPUTS
#   <out>/<name>.asm   readable USE assembly (editable)
#   <out>/<name>.rebuilt.bin  the reassembled image
#
# TWO TRAPS THIS ENCODES:
#   1. sgx-asm's DEFAULT OUTPUT IS TEXT HEX, not binary.  Without -b the result is
#      ~2.25x larger and looks like a mismatch.  Always pass -b.
#   2. The 1.17 image ships with its LOADER PATCH SITES ALREADY FILLED (no
#      0xDEADBEEF sentinels), so editing an instruction whose immediate the loader
#      overwrites will silently measure nothing.  Identify the patch points first.
set -eu

[ $# -ge 1 ] || { sed -n '2,28p' "$0" | sed 's/^# \{0,1\}//'; exit 2; }
IMG=$1; shift
[ -f "$IMG" ] || { echo "no such image: $IMG" >&2; exit 1; }

OUT=
CHECK=
while [ $# -gt 0 ]; do
	case $1 in
	--out) OUT=$2; shift 2 ;;
	--check) CHECK=$2; shift 2 ;;
	-h|--help) sed -n '2,28p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
	*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done

root=$(cd "$(dirname "$0")/../../.." && pwd)
DIS=$root/local/work/sgxasm/sgx-disasm
ASM=$root/local/work/sgxasm/sgx-asm
for t in "$DIS" "$ASM"; do
	[ -x "$t" ] || { echo "missing tool: $t" >&2; exit 1; }
done

name=$(basename "$IMG" .bin)
: "${OUT:=$(dirname "$IMG")}"

"$DIS" "$IMG" > "$OUT/$name.asm" 2>/dev/null
lines=$(wc -l < "$OUT/$name.asm")
[ "$lines" -gt 0 ] || { echo "disassembly produced no instructions" >&2; exit 1; }

# -b: BINARY output.  Without it the assembler writes text hex (~2.25x larger).
"$ASM" -c sgx540 -b -o "$OUT/$name.rebuilt.bin" "$OUT/$name.asm" >/dev/null 2>&1

a=$(md5sum "$IMG" | cut -d' ' -f1)
b=$(md5sum "$OUT/$name.rebuilt.bin" | cut -d' ' -f1)
printf 'input   %s  %s\n' "$a" "$IMG"
printf 'rebuilt %s  %s (%s instructions)\n' "$b" "$OUT/$name.rebuilt.bin" "$lines"

if [ "$a" = "$b" ]; then
	echo "ukernel-roundtrip: EXACT round-trip -- the image is editable source"
else
	echo "ukernel-roundtrip: round-trip DIFFERS -- do not treat as editable" >&2
	exit 1
fi

if [ -n "$CHECK" ] && [ "$b" != "$CHECK" ]; then
	echo "ukernel-roundtrip: expected $CHECK" >&2
	exit 1
fi
