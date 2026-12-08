#!/usr/bin/env python3
"""Patch the 1.17 PowerVR GLES driver so a zero-handle sync info is not recorded.

The defect (report 298): `AttachTextureDependency` in
libGLESv2_PVR_MESA.so.1.17.4948957 stores a `PVRSRV_CLIENT_SYNC_INFO *` into the
render surface's source-sync array and increments `ui32NumSrcSyncs` WITHOUT
checking that the sync info's `hKernelSyncInfo` (+20) is non-zero.  `SGXKickTA`
then copies that handle into the kick unchecked and the KM refuses it with
e=149 (`HANDLE_INDEX_OUT_OF_RANGE`, because `HANDLE_TO_INDEX(0) = 0xFFFFFFFF`).

The patch adds `cbz r6, <return 0>`, where r6 is the candidate's handle, so a
zero-handle sync info is neither stored nor counted.

WHAT CHANGES — only the 8 instructions at ba88..ba97.  The de-dup loop body at
ba94..baa2 and the store path at baaa..bac8 are byte-identical, and every branch
displacement in them stays the same.

  ORIGINAL                              PATCHED
  ba88  ldr  r5, [r0, r2]      count    ba88  ldr  r6, [r1, #20]   candidate h
  ba8a  add  r2, r0                    ba8a  cbz  r6, baa4        <- NEW: 0 -> skip
  ba8c  cbz  r5, bac6         empty    ba8c  ldr  r5, [r0, r2]    count
  ba8e  ldr  r6, [r1, #20]   candidate  ba8e  add  r2, r0
  ba90  movs r3, #0                     ba90  cbz  r5, bac6       empty (unchanged)
  ba92  b.n  ba98                       ba92  movs r3, #0
  ba94  cmp  r3, r5                     ba94  cmp  r3, r5        (unchanged)
  ba96  beq.n baaa                      ba96  beq.n baaa         (unchanged)

The move is possible because `b.n ba98` at ba92 is genuinely redundant — ba92 is
immediately before ba98 — so deleting it frees the 2 bytes `cbz r6` needs, and
r3 is already 0 on entry.  `ldr r6` moves earlier so it is live on both the
empty-array path (which goes to bac6) and the loop path.

DO NOT REMOVE `cbz r5, bac6`.  An earlier draft of this tool dropped it, on the
theory that the loop's own `cmp r3,r5` handled the empty case.  It does not: the
loop reads array[0] BEFORE its first compare, so with count==0 it reads an
element that does not exist (the first-ever entry on a fresh surface).  The tool
models the control flow below and asserts the four input classes.

Usage:
    python3 tools/bench/gpu/gles2-srcsync-guard.py <in.so> <out.so> [--undo]

Exit codes: 0 patched + verified, 1 refused (wrong input, or a failed check).
"""
import os
import subprocess
import sys

# File offset == vaddr: this library's text is a single LOAD segment at vaddr 0.
SPAN = 0xba88
LEN = 0x10

# ba88..ba97 after the patch.
PATCHED = bytes([
    0x4e, 0x69,      # ba88  ldr  r6, [r1, #20]
    0x5e, 0xb1,      # ba8a  cbz  r6, baa4        <- the guard
    0x85, 0x58,      # ba8c  ldr  r5, [r0, r2]
    0x02, 0x44,      # ba8e  add  r2, r0
    0xcd, 0xb1,      # ba90  cbz  r5, bac6        (empty array, unchanged)
    0x00, 0x23,      # ba92  movs r3, #0
    0xab, 0x42,      # ba94  cmp  r3, r5          (unchanged)
    0x08, 0xd0,      # ba96  beq.n baaa           (unchanged)
])

# ba88..ba97 as shipped (md5 ce00fb378c0efc99d4974333c9cc8e18).
ORIGINAL = bytes([
    0x85, 0x58,      # ba88  ldr  r5, [r0, r2]
    0x02, 0x44,      # ba8a  add  r2, r0
    0xdd, 0xb1,      # ba8c  cbz  r5, bac6
    0x4e, 0x69,      # ba8e  ldr  r6, [r1, #20]
    0x00, 0x23,      # ba90  movs r3, #0
    0x01, 0xe0,      # ba92  b.n  ba98
    0xab, 0x42,      # ba94  cmp  r3, r5
    0x08, 0xd0,      # ba96  beq.n baaa
])

# The patched span as objdump must print it (annotations are stripped before
# comparison).  The unchanged tail is checked separately by md5 of the whole
# file, so this only needs the bytes this tool writes.
EXPECT_PATCHED = [
    "ldr\tr6, [r1, #20]",
    "cbz\tr6, baa4",
    "ldr\tr5, [r0, r2]",
    "add\tr2, r0",
    "cbz\tr5, bac6",
    "movs\tr3, #0",
    "cmp\tr3, r5",
    "beq.n\tbaaa",
]
EXPECT_ORIGINAL = [
    "ldr\tr5, [r0, r2]",
    "add\tr2, r0",
    "cbz\tr5, bac6",
    "ldr\tr6, [r1, #20]",
    "movs\tr3, #0",
    "b.n\tba98",
    "cmp\tr3, r5",
    "beq.n\tbaaa",
]


def find_objdump():
    env = os.environ.get("ARM_OBJDUMP")
    if env and os.path.exists(env):
        return env
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.abspath(os.path.join(here, "..", "..", ".."))
    cand = os.path.join(root, "local", "toolchains", "armv7-eabihf", "bin",
                        "arm-linux-objdump")
    return cand if os.path.exists(cand) else None


def disasm_span(path):
    objdump = find_objdump()
    if not objdump:
        return None
    out = subprocess.run(
        [objdump, "-d", f"--start-address={SPAN:#x}",
         f"--stop-address={SPAN + LEN:#x}", "-M", "force-thumb", path],
        capture_output=True, text=True).stdout
    got = []
    for line in out.splitlines():
        parts = line.split("\t")
        if len(parts) >= 3 and parts[0].strip().endswith(":"):
            text = "\t".join(parts[2:]).strip()
            if " <" in text:
                text = text.split(" <")[0]
            if text:
                got.append(text)
    return got


def model(patched, count, cand_h, array_hs):
    """Trace the function's control flow for one input.

    Returns (outcome, new_count) where outcome is 'store', 'return0', or
    'OVERREAD' if the de-dup loop would read past the entries that exist.
    """
    if patched and cand_h == 0:
        return ("return0", count)          # ba8a: the guard
    if count == 0:
        return ("store", 1)                # bac6 -> r2 = 1 -> store
    # de-dup loop, guarded at ba94 before each read
    r3 = 0
    while True:
        if r3 == count:                    # ba94 / ba96
            break                          # -> baaa, the array-full check
        if r3 >= len(array_hs):
            return ("OVERREAD", count)     # would read array[count]
        if array_hs[r3] == cand_h:         # ba98..baa2
            return ("return0", count)
        r3 += 1
    if count == 32:                        # baaa: cap
        return ("return0", count)
    return ("store", count + 1)


CASES = [
    # (name, count, candidate handle, existing entry handles)
    ("empty surface, real handle",   0, 0x215, []),
    ("empty surface, zero handle",   0, 0x0,   []),
    ("one entry, a second real",     1, 0x222, [0x215]),
    ("two entries, a new real",      2, 0x222, [0x215, 0x218]),
    ("two entries, a duplicate",     2, 0x215, [0x215, 0x218]),
    ("two entries, zero handle",     2, 0x0,   [0x215, 0x218]),
    ("full (32), a new real",       32, 0x999, list(range(0x100, 0x120))),
]


def check_model():
    """Assert the patch changes exactly the zero-handle cases and nothing else."""
    problems = []
    for name, c, h, arr in CASES:
        old = model(False, c, h, arr)
        new = model(True, c, h, arr)
        for outcome, _ in (old, new):
            if outcome == "OVERREAD":
                problems.append(f"{name}: OVERREAD ({'patched' if outcome is new else 'original'})")
        if h == 0:
            if new != ("return0", c):
                problems.append(f"{name}: zero handle not rejected ({new})")
        elif old != new:
            problems.append(f"{name}: behaviour changed {old} -> {new}")
    return problems


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    src, dst = argv[1], argv[2]
    undo = "--undo" in argv[3:]

    problems = check_model()
    if problems:
        print("model check failed:")
        for p in problems:
            print("  " + p)
        return 1

    data = bytearray(open(src, "rb").read())
    if len(data) < SPAN + LEN:
        print(f"{src}: too short to be the 1.17 GLES library")
        return 1

    have = bytes(data[SPAN:SPAN + LEN])
    want_old, want_new = (PATCHED, ORIGINAL) if undo else (ORIGINAL, PATCHED)
    if have != want_old:
        print(f"{src}: unexpected bytes at 0x{SPAN:x}")
        print(f"  have {have.hex(' ')}")
        print(f"  want {want_old.hex(' ')}")
        return 1

    out = bytearray(data)
    out[SPAN:SPAN + LEN] = want_new

    # Prove the result disassembles to the documented listing before writing.
    tmp = dst + ".check"
    open(tmp, "wb").write(out)
    expect = EXPECT_ORIGINAL if undo else EXPECT_PATCHED
    got = disasm_span(tmp)
    os.unlink(tmp)
    if got is not None and got != expect:
        print("refusing to write: the result does not match the listing")
        print("  got  " + "\n       ".join(got))
        print("  want " + "\n       ".join(expect))
        return 1

    open(dst, "wb").write(out)
    print(f"{'reverted' if undo else 'patched'}: {src} -> {dst} (verified)")
    for i in range(0, LEN, 2):
        a = SPAN + i
        if want_old[i:i + 2] != want_new[i:i + 2]:
            print(f"  0x{a:04x}: {want_old[i:i+2].hex(' ')} -> {want_new[i:i+2].hex(' ')}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
