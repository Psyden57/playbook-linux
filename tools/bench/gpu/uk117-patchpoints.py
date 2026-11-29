#!/usr/bin/env python3
"""uk117-patchpoints.py — locate the loader patch sites in an SGX µkernel image.

WHY.  The vendor patches a µkernel at load time by overwriting specific
immediates with real PDS addresses/sizes.  An edit at one of those sites is
silently overwritten, so the experiment measures nothing (trap 457).  This finds
them so an edit can avoid them.

THE SENTINEL IS NOT 0xDEADBEEF.  The .asm source writes `#0xDEADBEEF`, but
`uselink` resolves the relocation to small BEEF-family values -- 0x000DBEEF,
0x004DBEEF, 0x008DBEEF, 0x024DBEEF, 0x028DBEEF -- each followed by the `limm`
opcode 0xFC237150.  Searching for the source constant (either byte order) finds
NOTHING, even in the image we build ourselves; provenance is by the BEEF low
half, which is unique in these images.

USAGE
    uk117-patchpoints.py IMAGE.bin [IMAGE.bin ...]

Prints each site: offset, word index, sentinel, and the next word (the limm).

NAMING.  Names come from the 1.8 DDK source's `.export` labels, matched by
sentinel ORDER and VALUE (the offsets between versions are NOT a constant delta --
1.8->1.17 is +0x4c0/+0xc60/+0xcb0 depending on the site).  If a future image has a
different number of sentinels, the names are withheld rather than guessed.
"""
import sys
import struct

LIMM = 0xFC237150
# 1.8 source order, from sgx_init.use.asm:68-72,195-196 and sgx_utils.asm:74-75
NAMES = [
    "IUKP1_PDSConstSizeSec",
    "IUKP1_PDSDevAddrSec",
    "IUKP1_TA3DCtl",
    "IUKP1_PDSConstSizePrim2",
    "IUKP1_PDSDevAddrPrim2",
    "IUKP2_PDSExec",
    "IUKP2_PDSData",
    "ELB_PDSConstSize",
    "ELB_PDSDevAddr",
]


def scan(path):
    d = open(path, "rb").read()
    hits = []
    for off in range(0, len(d) - 8, 4):
        w, nxt = struct.unpack_from("<II", d, off)
        if (w & 0xFFFF) != 0xBEEF or nxt != LIMM:
            continue
        hits.append((off, w))
    return d, hits


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    for path in argv[1:]:
        d, hits = scan(path)
        named = len(hits) == len(NAMES)
        print(f"{path}: {len(d)} bytes, {len(hits)} patch site(s)")
        for i, (off, w) in enumerate(hits):
            name = NAMES[i] if named else f"site{i}"
            print(f"  +0x{off:05x}  word {off // 4:5d}  imm 0x{w:08x}  {name}")
        if not named:
            print("  (count differs from the 9 documented sites -- names withheld)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
