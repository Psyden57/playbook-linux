# Report 295 — the 1.17 µkernel's nine loader patch points, mapped

Date: 2026-11-28 (session 87).  **Host-side only.**  This unblocks editing the
vendor's 1.17 µkernel: without it, an edit at a patch site would be silently
overwritten at load time (trap 457).

## First, a correction to report 294

Report 294 said the 1.17 image "ships with zero `0xDEADBEEF` words".  **That was a
search error, not a fact.**  The sentinel is **`0x000DBEEF`** — not `0xDEADBEEF` —
and it appears as the immediate of a `limm` (`fc237150` + imm), so a search for the
literal `DE DE AD BE` or `EF BE AD DE` finds nothing in *either* image, including
the 1.8 one we can build from source.  Searching for the `BEEF` family instead
finds **nine in both**.

## The mapping

Nine patch points, found by the same sentinel values in the same order in both
images, and named from the 1.8 source's `.export` labels (which we have):

| label (1.8 source) | 1.8 offset | **1.17 offset** | 1.17 word | sentinel |
|---|---|---|---|---|
| `IUKP1_PDSConstSizeSec` | `0x0e50` | **`0x1ab0`** | 1708 | `0x000dbeef` |
| `IUKP1_PDSDevAddrSec` | `0x0e60` | **`0x1ac0`** | 1712 | `0x004dbeef` |
| `IUKP1_TA3DCtl` | `0x0e68` | **`0x1ac8`** | 1714 | `0x008dbeef` |
| `IUKP1_PDSConstSizePrim2` | `0x0ea0` | **`0x1b00`** | 1728 | `0x000dbeef` |
| `IUKP1_PDSDevAddrPrim2` | `0x0eb0` | **`0x1b10`** | 1732 | `0x004dbeef` |
| `IUKP2_PDSExec` | `0x0f00` | **`0x1bb0`** | 1772 | `0x000dbeef` |
| `IUKP2_PDSData` | `0x0f10` | **`0x1bc0`** | 1776 | `0x000dbeef` |
| `ELB_PDSConstSize` | `0x3e38` | **`0x4608`** | 4482 | `0x028dbeef` |
| `ELB_PDSDevAddr` | `0x3e50` | **`0x4620`** | 4488 | `0x024dbeef` |

**The offset delta is not constant** (`2000`, `3168`, `3248` bytes) — so the two
µkernels' code is laid out differently, which is consistent with report 293's 5.5 %
similarity.  The patch points cannot be found by applying a fixed offset to the 1.8
values; they are found by **sentinel value**, which is why the mapping had to be
done this way.

Each site is exactly what the 1.8 loader patches: the PDS data-segment sizes and
device addresses for the init programs, the TA3D control pointer, and the two
`ELB_*` (event-loopback) operands.  These are precisely the values our own
µkernel's `Asm.end` re-emit needs (`pds_size`, `pds_addr` — see report 291).

## What this unblocks

An edit to the vendor 1.17 µkernel is now safe provided it avoids those nine words
(`+0x1ab0, +0x1ac0, +0x1ac8, +0x1b00, +0x1b10, +0x1bb0, +0x1bc0, +0x4608, +0x4620`,
each 8 bytes: 4-byte imm + the `limm` opcode).  That makes the third option real:

* **change one instruction in the vendor's 1.17 image, deploy, measure** — with the
  vendor's own µkernel as the control, which is the experiment the open µkernel has
  never been able to run;
* and if an edit lands near a patch site, we now know it will be overwritten rather
  than believing the change had no effect.

## Method note, worth keeping

Three things made this harder than it needed to be, all mine:

1. **The sentinel is `0x000DBEEF`, not `0xDEADBEEF`.**  The source writes
   `#0xDEADBEEF`; `uselink` resolves the relocation to `0xD BEEF` at four
   different scales (`0x000d`, `0x004d`, `0x008d`, `0x024d`, `0x028d`), which are
   the *low* halves of a scaled address/size encoding.  Searching for the source
   constant finds nothing.
2. **Don't search bytes, search the field.**  `fgrep` for `de ad be ef` fails even
   on the image we build ourselves — the obvious control that would have caught it.
3. **The 1.8 build is the control that makes this decidable**: it gives us the nine
   labels with offsets from `uselink -label_header`, so the 1.17 values can be
   matched by *sentinel* rather than by inference.

## Reproducible

```sh
# 1.8: names + offsets
tools/bench/gpu/build-vendor-ukernel.sh --out /tmp/vuk
uselink -label_header=/tmp/vuk/labels.h -label_prefix=UK_ -out=/tmp/vuk/v18.bin \
        /tmp/vuk/mod/*.obj
# then compare sentinel words at those offsets against /tmp/uk117.bin
```

`tools/bench/gpu/uk117-patchpoints.py` performs the scan and prints the table.

## Provenance

* 1.17 image `fb27ce82…` (report 293); 1.8 build `ff69e400…` (report 292).
* `eurasia/services4/srvinit/devices/sgx/sgx_init.use.asm:68-72,195-196` and
  `sgx_utils.asm:74-75` (the `.export` labels);
  `eurasiacon/build/linux2/use_header.mk:100-103` (the `uselink -label_header`
  invocation).
* Trap 457 (report 294's caveat, now with the actual offsets).
