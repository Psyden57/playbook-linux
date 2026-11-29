# Report 288 — scoping the launch-stub rewrite (DECISIONS §118)

Date: 2026-11-28 (session 87).  **Static reading only — nothing built, nothing
booted.**  Operator decision: go with the rewrite rather than the vendor-stack
fallback.

## What the rewrite actually is, in the vendor's own code

The vendor starts its microkernel in **three chained PDS→USE tasks**, and the
chain is load-bearing in a way we have never reproduced.  From
`sgx_init.use.asm` and `sgxinit.c`:

**Stage 0 — the host starts the init PDS task.**  `EVENT_OTHER_PDS_EXEC/DATA/INFO`
are written at `sgxinit.c:4199-4201` and point at `psMicrokernelPDSInitPrimary1`
with `DOUTU0` = the USE address of `InituKernelPrimary1`
(`:1866-1899`).

**Stage 1 — `InituKernelPrimary1` emits TWO more tasks** (`sgx_init.use.asm:73-171`):

| emit | target | flags |
|---|---|---|
| #1 | `IUKP1_PDSDevAddrSec` → `InituKernelSecondary` | `USEATTRIBUTEPERSISTENCE`, DM = `SGX_MK_SECONDARY_LOOPBACK_DM`, **`PDSSEQDEPENDENCY`**, instance count 1 |
| #2 | `IUKP1_PDSDevAddrPrim2` → `InituKernelPrimary2` | **`PDSSEQDEPENDENCY`**, DM = `USEDATAMASTER_EVENT`, instance count 1 |

It then ends with `phas` (`UKERNEL_PROGRAM_PHAS`, live on this core —
`SGX_FEATURE_USE_UNLIMITED_PHASES` is defined for the 540) and `nop.end`.

**Stage 2 — `InituKernelPrimary2` RE-POINTS the launch registers from the
µkernel side** (`sgx_init.use.asm:207-230`):

```
IUKP2_PDSExec:  mov r0, #0xDEADBEEF
                str #(EUR_CR_EVENT_OTHER_PDS_EXEC >> 2), r0      # 0x0a68
IUKP2_PDSData:  mov r0, #0xDEADBEEF
                str #(EUR_CR_EVENT_OTHER_PDS_DATA >> 2), r0      # 0x0a6c
```

and the host patches those two immediates (`sgxinit.c:2813-2821`) with

* `EXEC` = **`psMicrokernelPDSEventMemInfo`** — the **event handler** PDS program,
  `PDSExecBase`-relative, in bits 4..25;
* `DATA` = `PDS_UKERNEL_EVENTS_DATA_SEGMENT_SIZE >> 4` = **144 >> 4 = 9**.

So after init, the same two registers that started the init task are re-pointed at
the **event** task, and the value `9` is exactly the `ATTRIBUTE_SIZE` field we
carry in our `0x0a70` (`0x00013c01` = 9 units + `USE_PIPELINE_0` + `SD`) — which
explains why our value looked odd under the init program's field layout (report
287) while being *correct* for the event program.  **Report 287's conclusion stands
and is now explained rather than merely established.**

## The three substantive differences from our port

1. **We never emit Stage 1's second task.**  Our `init` runs via the event-PDS
   path and does its register writes, but nothing in our µkernel emits
   `InituKernelPrimary2` as a separate sequencer-dependent task.  Verified: our
   whole image contains **one** `emitpds` (the loopback, `ukernel.py:180`).
2. **We never re-point `OTHER_PDS_EXEC/DATA` from the GPU side.**  Verified: our
   image's `str` destinations are `{0x218, 0x234, 0x43c, 0x50c, 0x600, 0x604,
   0x61c, 0x624, 0x628, 0x62c, 0x630, 0x634, 0x638, 0x648, 0x64c, 0x658, 0x660,
   0x674, 0x804}` — **neither 0x0a68 nor 0x0a6c**, i.e. words 666/667.  We leave
   those at whatever the host wrote, which is the *init* program, not the *event*
   program.
3. **`PDSSEQDEPENDENCY` chaining is unused.**  Both of Stage 1's emits carry it, so
   the hardware orders `Secondary` and `Primary2` after the task that emitted them.
   Our single loopback emit does not depend on anything.

**Difference 2 is the sharpest hypothesis this session has produced and it is new.**
If the event PDS task is still pointing at the *init* program's address and data
size, then whatever the microkernel expects the event program to route (attribute
sizes, data master, pipe) is being served by the wrong program's parameters.  It
is a natural candidate for "the state-copy task is dispatched and never emits",
because the *event* program is what the EDM timer and the host kick dispatch
through.

**But it is a hypothesis with a known disconfirmer**, and that must be checked
before a build: our `0x0a70` already reads `0x00013c01`, which report 287 showed
is 9 attribute units — the **event** program's value, not the init's.  So either
the host writes it and we are already right (making difference 2 moot), or our
driver writes it for its own reasons and the register happens to be correct.  The
first thing to do is establish which.

### STAGE 0 IS ALREADY ANSWERED, STATICALLY, AND IT DROPS A STAGE

Traced every writer of the two registers in our driver:

| register | writers |
|---|---|
| `0x0a6c` (`data0`) | `pvrsgx_fw.c:694` (edm path) `= 1`; `:702` (else) `= 1`; `:719` (deinit) `= 0` |
| `0x0a70` (`data1`) | `pvrsgx_fw.c:700` (edm path) `= 0x00013c01`; `:703` (else) `= 6`; `:720` (deinit) `= 0` |

So **we write them, deliberately, and the values describe OUR program.**
`pvrsgx_fw.c:222` says it outright: our PDS0 launch stub's data segment is **4
words = 0x10 bytes**, which is `1` in the 16-byte units the field takes — so
`data0 = 1` and the `0x10`-byte segment are the same fact stated twice.  And the
reason our `INFO` carries `ATTRIBUTE_SIZE 9` while the vendor's carries 1 is that
the vendor's figure belongs to **its** event program:

* **vendor event program** (`psMicrokernelPDSEventMemInfo`): data segment
  `PDS_UKERNEL_EVENTS_DATA_SEGMENT_SIZE = 144` → `144>>4 = **9**`;
* **our PDS0 stub**: 4 words → `**1**`, and our `0x0a70`'s attribute field is 9 —
  because `0x00013c01` was written as a single literal whose low bits are
  `USE_PIPELINE_0 | SD` and whose field 13..18 happens to encode 9.

**That last point is the important correction to report 287.**  Report 287 read
our `0x00013c01` through the vendor's `ATTRIBUTE_SIZE` layout, found 9 units
against a 16-byte segment, and called it *impossible* — concluding the encodings
differ.  They do not differ in layout; **the field simply is 9, matching the
vendor's event-program value, while our segment is 1 because our program is
smaller.**  So report 287's *conclusion* (the triple is closed as a lead) stands,
but its *reason* was wrong: this is not an impossible value, it is a **real
inconsistency between our `INFO` attribute size (9) and our segment size (1)** —
the two describe different programs, and the register pair has been carrying a
value copied from the vendor's dispatcher while running our 4-word stub.

**So difference 2 is a genuine defect, not a moot point**, and stage 2 (re-point
from the host) is *promoted*: set `0x0a70`'s attribute size to match our segment
rather than the vendor's, as a one-register host-side change with no firmware
build.  That is now the cheapest remaining experiment on this axis.


## Why this is a multi-session job, not a build

The rewrite is not "add two writes".  `InituKernelPrimary1` is a *replacement for
our `init` entry*, and `InituKernelPrimary2` is where the vendor does a large block
of `UKERNEL_PROGRAM_INIT_COMMON` work (register programming we drive from the host
today).  Moving that GPU-side changes who owns init — and our `init` path is the
one thing on this port that provably works (`hostctl init 0x1`, `SC_VERSION`).

So the honest shape is a **staged rewrite with a boot between every stage**, each
stage independently revertable, and a defined abort condition.

## The stages

| # | what | boot? | closes when |
|---|---|---|---|
| **0** | **Establish who writes `0x0a70` and with what.** Static: trace every write in our driver (`event_pds_data1`) and confirm the value's provenance; then a *read-only* mid-hang status on a fresh boot. | 1 (read-only) | we know whether the "event program" parameters are already correct. **If they are, difference 2 is moot and stage 2 drops from the plan.** |
| **1** | **Emit `InituKernelPrimary2` from our µkernel**, with `PDSSEQDEPENDENCY`, re-pointing `0x0a68`/`0x0a6c` at our *event* program. Firmware-only change. Read `VDM_WAIT_FOR_KICK` b0. | 1 | b0 changes, or the stage is excluded. |
| **2** | *(only if stage 0 shows the parameters are wrong)* Re-point from the host instead of the µkernel — cheaper, no firmware build. | 1 | as above |
| **3** | **Implement `InituKernelPrimary1` proper**: two emits with `PDSSEQDEPENDENCY` + `phas` + `nop.end`, replacing our `init` entry. This is the real rewrite and the risky one. | several | a frame, or a defined reason it cannot work |

**Abort condition, agreed in advance:** if stages 1 and 2 leave `VDM_WAIT_FOR_KICK`
b0 at 0 through the full window, the launch-stub axis is excluded like the eight
before it, and the remaining honest conclusion is that this port cannot reach a
first frame without a different class of work entirely — at which point the parked
vendor stack becomes the answer rather than the fallback.

## Instrument rules for this work

* Firmware-only changes do not cost a module rebuild — but every stage must
  re-confirm `open microkernel <id>` in dmesg (trap 390) and the md5 of the file.
* `VDM_WAIT_FOR_KICK` b0 is the read (trap 447), with its `1 → 0 → 1` control
  available from `SGXGEN_STATE_NO_MTEEMIT`.
* Every measurement from a fresh boot (`resets 0`), fault cleared, `gen 0`.
* Revert by rebuilding the `kick18ccb` recipe and proving `d4087521…` — the one
  byte-reproducible artefact we have.
* **Do not** touch the vendor binary (trap 399) and do not re-run anything on the
  "do not re-run" lists.

## What this is not

Not a promise that it works.  Stage 3 is the largest firmware change this port has
attempted, and it moves init ownership from the host to the GPU — the area where
this project has the least measured ground.  The staged form exists so that each
step either produces a readable difference or is cheaply abandoned.

## Provenance

* `sgx_init.use.asm:73-171` (Primary1's two emits, `phas`, `nop.end`),
  `:173-205` (Secondary), `:207-230` (`IUKP2_PDSExec/Data` stores);
  `sgxinit.c:1866-1899` (Primary1 patch), `:2805-2821` (Primary2 patch, and the
  `PDSEvent` derivation), `:3634-3650` (the `OTHER_PDS_*` formulas);
  `usedefs.h:540-543` (`UKERNEL_PROGRAM_PHAS`), `sgxfeaturedefs.h` (UNLIMITED_PHASES
  on the 540); `eventhandler_pds.h` (`PDS_UKERNEL_EVENTS_DATA_SEGMENT_SIZE 144`).
* Our side: `ukernel.py` (`init`/`init_set`, the single loopback `emitpds`, the
  `str` destination list); report 287 (the `ATTRIBUTE_SIZE` 9 explanation).
