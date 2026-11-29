# Report 290 — stage 1 as scoped does not exist: we already re-point the register, and PDS0 *is* our event program

Date: 2026-11-28 (session 87).  **Static plus one read-only debugfs check — no
boot, no build.**  This withdraws report 288's stage 1 and re-scopes what is left.

## What report 288 proposed for stage 1

> Emit `InituKernelPrimary2` from our µkernel so it re-points `0x0a68`/`0x0a6c` at
> the event program, which we never do.

## Why that is wrong on both halves

**1. We already re-point `0x0a68` — from the host, and correctly.**
`pvrsgx_fw.c:680`:

```c
sgx_wr(sdev, cr->event_pds_base, event_pds_addr(sdev));
```

and `event_pds_addr()` (`:577-585`) does exactly what the vendor's
`#if !defined(SGX_FEATURE_EDM_VERTEX_PDSADDR_FULL_RANGE)` branch does — **the same
`PDSExecBase` subtraction**:

```c
u32 a = sdev->fw.addr[PVRSGX_FW_PDS0] & ~0xfu;
if (!(sdev->family->features & PVRSGX_FEATURE_EDM_VERTEX_PDSADDR_FULL_RANGE))
        a -= pvrsgx_heaps(sdev)->pds_pixel.base;
```

So my report 286 claim that "we write a raw device address where the vendor writes
a relative one" was **wrong** — the subtraction was there all along, four lines
below the comment that says so.

**2. The value we point it at *is* our event program.**  The driver's own debugfs
node settles it (`/sys/kernel/debug/dri/129/pds`):

```
event_pds_base reg 0x0a68 = 0x00803930
  as an offset from pds_pixel.base 0x0dc00000 -> 0x0e403930
  PDS0 buffer dev addr (aligned)   = 0x0e403930
  offsets match: yes
  resolved target 0x0e403930 is exactly the PDS0 stub
```

The register holds the PDS0 stub.  In the vendor's architecture that same register
holds a **220-word dispatcher** (`g_pui32PDSUKERNEL_EVENTS`, data segment 144 B);
ours holds a **6-word stub** that hands every event to the µkernel:

```
PDS0 stub (6 words):  0020000f 00000002 00000000 00000000 07000305 af000000
image entry 0 (event) at 0x0e400000 -- the µkernel's own event handler
```

**So there is no stage 1 to build.**  The re-point exists, is host-side, and already
targets the right program — a different program from the vendor's, by design.

## What this corrects, and it is a chain of three

Report 286 said we do not write the triple.  Report 288 said stage 0 showed we
write `DATA`/`INFO` but that `EXEC` differed in encoding, and that Primary2's
re-point was missing.  Both were wrong about `EXEC`.  The correct statement is:

* we write all three registers, host-side, before the microkernel starts;
* `EXEC` carries the `PDSExecBase`-relative encoding the vendor uses;
* and it points at **our** event program, which is a 6-word stub rather than the
  vendor's 220-word dispatcher.

That last difference is the real architectural one and it is deliberate: in the
vendor's design the **PDS** dispatches events; in ours the **µkernel** does, and
PDS0 only hands over.  This is the same inversion DECISIONS §132 established for
dispatch generally, now visible concretely in the launch registers.

**Consequence for `ATTRIBUTE_SIZE = 9` (report 289).**  It is not the vendor's
dispatcher figure left lying around — it is the field that tells the DOUTU how much
attribute data to route.  With our stub it is still 9, and report 289 measured that
forcing it to 1 **stops the driver from coming up at all**.

I then tested the obvious explanation — that 9 bounds the attribute window our event
handler may read — and **it is excluded by arithmetic**: our handler addresses
control-block words up to `0x3c` (word 60, 240 bytes), while 9 units is only 144
bytes = 36 words.  So the field cannot be a window over our handler either:

| ATTR_SIZE | window | covers word | our handler needs |
|---|---|---|---|
| 1 unit | 16 B | 4 | **too small** |
| 9 units | 144 B | 36 | **too small** |
| 16 units | 256 B | 64 | would cover it |

So `ATTRIBUTE_SIZE = 9` is **load-bearing and not understood**: 1 fails the probe,
9 works, and 9 is too small to describe the region our handler actually reads.  The
honest statement is that the field's meaning in our configuration is unexplained;
recording a story for it would be the trap-452/453 error a third time.  What is
established is only what was measured: **9 is required.**

## What is genuinely left

Report 288's stages 1 and 2 are both closed (2 by measurement in report 289, 1 by
this report).  What remains is **stage 3**: `InituKernelPrimary1`'s structure — the
two `PDSSEQDEPENDENCY`-chained emits plus `phas`/`nop.end` — which is the one thing
we have never had in any form.  And it is **not obviously applicable**, because its
whole purpose is to chain *the vendor's* Secondary/Primary2 programs, which do not
exist in our design; our µkernel dispatches events itself and needs no Secondary
task to DMA attributes for it.

**So the honest reading of the axis:** the launch-stub difference has now been
reduced from "we are missing a chain of three tasks" to "our design has one stub
where the vendor has a dispatcher", and **that difference is the design choice
DECISIONS §132/§130 already recorded**, not an oversight.  The rewrite as scoped
would mean rebuilding our µkernel to *be* the vendor's dispatcher — which is a
rewrite of the port's central architectural decision, not a launch-stub fix.

**That is a decision for the operator, and it should be made explicitly**, because
it is qualitatively different from the four stages report 288 priced.  My
recommendation is not to take it: the vendor's architecture is the one whose
dispatcher we have never managed to reproduce in eight sessions, and the alternative
in hand — the parked vendor stack — implements it exactly.

## Provenance

* `pvrsgx_fw.c:577-585` (`event_pds_addr`, the subtraction), `:680` (the write),
  `:593-600` (`check_event_pds` read-back); `/sys/kernel/debug/dri/129/pds`
  (the live resolution); `pvrsgx_pds.c:79-100` (the 4-word stub and why).
* `eventhandler_pds.h` (the vendor's 220-word, 144-byte program);
  `sgx_init.use.asm:73-171`; `sgxinit.c:2813-2821`.
* Reports 286, 287, 288, 289; DECISIONS §130, §132; traps 447, 451, 452, 453.
