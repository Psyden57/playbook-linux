#!/bin/sh
# extract-uk117-ukernel.sh — pull the DDK 1.17 microkernel out of libsrv_init.so
#
# WHY.  The 1.17 DDK drop we hold is kernel-module only: no .asm sources, no
# assembler, so the 1.17 microkernel cannot be built from source the way the 1.8
# one can (tools/bench/gpu/build-vendor-ukernel.sh).  It IS nevertheless shipped,
# embedded in the userspace library.  Extracting it makes it diffable and
# disassemblable, which is what answers "how far apart are 1.8 and 1.17 really".
#
# FOUND (session 87, report 293):
#   /usr/lib/libsrv_init.so.1.17.4948957, offset 0x121e0, 19984 bytes
#   md5 fb27ce82eaf6b85cdab189c8163ec1b7
#   header 0026000280b022fc... -- identical to the 1.8 image's 32-byte header
#   ...but only 277/4996 words (5.5%) of the code are shared with the 1.8 build.
#
# METHOD NOTE.  Search for the 32-byte HEADER MAGIC, not for "code-like" bytes:
# entropy and printable-ratio scans both miss this region, because it sits among
# ARM code and its header words decode as plausible instructions.
#
# USAGE
#   tools/bench/gpu/extract-uk117-ukernel.sh [--libsrv-init PATH] [--out DIR]
#
#   --libsrv-init  the library to read (default: fetch from the unit over pbssh)
#   --out          where to write (default /tmp/uk117)
set -eu

here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../../.." && pwd)

LIB=
OUT=/tmp/uk117
while [ $# -gt 0 ]; do
	case $1 in
	--libsrv-init) LIB=$2; shift 2 ;;
	--out) OUT=$2; shift 2 ;;
	-h|--help) sed -n '2,28p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
	*) echo "unknown argument: $1" >&2; exit 2 ;;
	esac
done

mkdir -p "$OUT"
tmp=$OUT/libsrv_init.so
if [ -n "$LIB" ]; then
	cp "$LIB" "$tmp"
else
	echo "extract-uk117: fetching libsrv_init from the unit"
	"$root/tools/pbssh.sh" 'cat /usr/lib/libsrv_init.so.1.17.4948957' > "$tmp"
fi
[ -s "$tmp" ] || { echo "extract-uk117: empty library" >&2; exit 1; }

python3 - "$tmp" "$OUT" <<'PY'
import sys, hashlib, pathlib
lib, out = sys.argv[1], pathlib.Path(sys.argv[2])
d = pathlib.Path(lib).read_bytes()

# The microkernel image begins with this 32-byte header.  Both the 1.8 build and
# the 1.17 library share it verbatim; it is the only reliable signature.
MAGIC = bytes.fromhex('0026000280b022fc1047008004002ef0')
off = d.find(MAGIC)
if off < 0:
    sys.exit("extract-uk117: header magic not found -- wrong library or new layout")

SIZE = 19984
img = d[off:off + SIZE]
if len(img) != SIZE:
    sys.exit(f"extract-uk117: truncated ({len(img)} of {SIZE} bytes)")

p = out / 'uk117_ukernel.bin'
p.write_bytes(img)
print(f"extract-uk117: offset 0x{off:x}  size {len(img)}  md5 {hashlib.md5(img).hexdigest()}")
print(f"extract-uk117: wrote {p}")
PY

DIS="$root/local/work/sgxasm/sgx-disasm"
if [ -x "$DIS" ]; then
	"$DIS" "$OUT/uk117_ukernel.bin" > "$OUT/uk117.dis" 2>/dev/null || true
	echo "extract-uk117: disassembly -> $OUT/uk117.dis ($(wc -l < "$OUT/uk117.dis") instructions)"
fi

want=fb27ce82eaf6b85cdab189c8163ec1b7
got=$(md5sum "$OUT/uk117_ukernel.bin" | cut -d' ' -f1)
if [ "$got" = "$want" ]; then
	echo "extract-uk117: MATCHES the recorded image"
else
	echo "extract-uk117: DIFFERS from the recorded image (want $want, got $got)" >&2
	# not fatal: a userspace update would legitimately carry a new microkernel
fi
