# HANDOFF §0b — the full session 78–86 account (moved at the session-87 wrap-up)

This is the previous `docs/project/HANDOFF.md` section 0b, verbatim, 335 lines.
It narrates the render-wall campaign one boot at a time.  The live handoff now
carries only the conclusions (its §0b); read this before re-opening anything.

---

## 0b. Where the next session picks up — WHICH record is the VDM parked in?

**State (session 85).**  The blocking question is SETTLED and the instrument is
RECOVERED.  `st.a.d r17, #N` addresses **word N (0-based)** — measured directly
and matching the emulator's `[moe]` model — so `ISA.md:1484`'s 1-based rule is the
non-`moe`, repeated form and **must not be "corrected" to `#(W−1)`**.  Session
84's trace read zero not because of the offset but because a **GPU reset memsets
the control block** (`fw_start(first=false)`, `pvrsgx_fw.c:766`): a `do_ta`-site
store is present through the hang and gone after the reset, so it must be read
**mid-hang**.  Read that way, `UK_ADDRLOG=1 UK_ADDRLOG_REG=0x21c` returns the
register and the value it was written with, and the value equals the live
`cmd[0x258]` — the instrument works.

**THE PROGRAM BODY IS NOW EXCLUDED (session 85, measured).**  The vendor's own
compiled 540 `pds_mte_state_copy` (`SGXGEN_STATE_VEND540`:
`{07030203 87040000 90000004 07070203 17000CE0 070B0305 AF000000}` — unconditional
`doutd` from DS1[0x18], `mov32 ds1[0x30]=ds0[6]`, `doutu DS0[4..5],DS1[0x18]`) was
built verbatim and submitted on a clean boot with the fault cleared: **the TE
still does not wake** (`CLKGATESTATUS 0x001800f0`, `DPM_PAGE_STATUS 0`,
`job timed out` — field-for-field the baseline; the record's info word `0x12022403`
proves submission).  So do not vary the state-copy program further.  Two more
static checks came out clean: our clear record's info word is `0x0e022403`
(byte-identical to the DDK capture) and `SEC_EXEC` (b16) is legitimately 0 (the
SGX540 defines `SGX_FEATURE_SECONDARY_REQUIRES_USE_KICK`).

**ANSWERED IN SESSION 86 — THE QUESTION WAS MISPOSED, AND THE WALL IS NOW A
REGISTER FACT.**  The text below (session 85) asked for a µkernel instrument of
"task admission".  **No µkernel dispatches the state-copy task**, so there was no
site to instrument: our image writes `VDM_CTRL_STREAM_BASE` then pulses
`VDM_START` then `lapc` and never reads the stream base back; the vendor's
`KickTA` writes the same two registers unconditionally (`ta.asm:3450`, `:4630`);
the DDK spec says USSE execution "is triggered by the **SGX PDS hardware
component**" (`Microkernel.Overview.1.1.5` §5); and the clone's own `docs/PDS.md`
agrees.  The hardware's own status register answers it instead:
**`EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) STATUS b0** — "the VDM has finished the
control stream and idled".  **Measured, four clean boots, module `27d6fedf…`:**
idle **1**; the stalling frame **0** at every sample through the full 2 s (twice);
`SGXGEN_NO_STATE` **1** throughout; and `SGXGEN_STATE_NO_MTEEMIT` **1 → 0** (TE
awake) **→ 1** in one tight run — the instrument's own positive control here.
**So the VDM never leaves the control stream in a stalling frame, and `MTE_EMIT`
b17 is what holds it there** (session 82's inference, now a register fact).  Two
negatives in the same build: `PDS_PC_BASE` (0x0b2c) is not a live PC, and USE2/USE3
counters are EMPTY.  Trap 447; DECISIONS §132.  **Do not build the admission
instrument**; the next read is `VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344), which
carry a state record's own `MTE_EMIT`/`SD`/`USEPIPE`/`BASEADDR`.

**CONTINUATION (same session): that next read was done and is EXCLUDED, and the
two-kick A/B produced a new, unexplained state.**  `VDM_CONTEXT_STORE_STATE0/1`
read **zero in idle, in the stalling baseline, and under `NO_STATE`** — the arm
where the stream completes — so they are inert here, not a per-record trace (the
vendor only writes them inside `SGX_FEATURE_VDM_CONTEXT_SWITCH`; the read path was
controlled in the same dump).  Trap 448; DECISIONS §133.  And **`-k 1` puts the
MTE clock asleep**: `CLKGATESTATUS 0x001800e0` (bit 4 clear) against the
baseline's `0x001800f0`, reproducible on two clean boots per arm, with the VDM
still in the stream and the same timeout in both.  That is a **question, not a
mechanism** — the correlation runs against the causal direction (the MTE-awake
baseline still stalls), so do not build on it.

**The session-85 text, kept as the record of what was prescribed:**

**The experiment that was prescribed — does a USE (vertex-pipe) task ever get
ADMITTED?**  This is what the wall then reduced to, after every client-side and
program-body cause was excluded by measurement.  Build a µkernel instrument that
records **task admission** (a store at the moment the µkernel issues the task
start for a state record — i.e. around the PDS program's DOUTU path or the
µkernel's own USE dispatch, NOT the client program), read it mid-hang with the
fault cleared, on a fresh boot (`resets 0`), with `gen 0` and a live `TAFLIGHT`
in the same dump.  Use the
session-85 instrument rules below (monotonic counter, not the stage word; parsed
by word index).  The possible results and what each means:

* **admission counter increments and the TE still sleeps** → the task was started
  but never ran to its emit: a USE-pipe execution problem (the pipe's own state
  or a dependency), not dispatch.
* **admission counter stays 0 while `do_ta` count is 1** → the µkernel never
  issues the task start: the defect is in the µkernel's dispatch of the PDS
  program (`pd_load`/the PDS fetch/its own event handler), and the next step is a
  trace of that path.
* **neither the counter nor `USE0_SERV_EVENT` moves at all** → the instrument
  itself is suspect (trap 430/443): fix the read phase before interpreting.

`USE0/1_SERV_VERTEX` is NOT this instrument — it reads EMPTY under `NO_STATE`
too, where the TE wakes (trap 430).  **(Session 86 adds: USE2/USE3 read EMPTY as
well, so no vertex-pipe task is serviced on any of the four pipes.)**

**Instrument rules that now apply (session 85).**  Use `UK_CCBTRACE`'s monotonic
`do_ta` count (word 0x35) for "how far did the TA path get" — NOT the
`UK_STAGELOG` stage word (0x3e), which `kick` re-entry overwrites with 100 (trap
444).  Clear the page fault (`SGXGEN_MAP_AT=0x400000 MAP_SIZE=0x6000`) so the job
runs its full 2 s, and read only dumps with `gen 0` AND a live `TAFLIGHT` (post-
reset dumps read the wipe).  Do NOT re-run the offset experiment (`#N` is word N,
trap 443), the VEND540 program variant (trap 446, excluded), or the
bounded-writer size sweep.

**The measurement already done (do not repeat it).**  Coverage at `0x400000`
with `/tmp/frame-mapto2` `f6b5c81a…`, three clean boots: 4/8/16 KiB → the fault
lands at the range top (`0x402000`/`0x404000`/`0x405000`); 20 KiB → `0x405000`;
**24 KiB → no fault**, `job timed out (… events 0x20000000/0x00000010)`.
`SGXGEN_NO_STATE` alone moves the write to `0x0dc00000` = `PDS_EXEC_BASE`
exactly, so the base is picked from two field classes and the **offset** is the
defect.  No register in the mid-hang `status` dump equals `0x400000`,
`0x401000` or `0x405000`, so the base is computed inside the VDM/MTE/ISP block
rather than programmed.

**THE NEXT EXPERIMENTS, cheapest first.**  (a) and (b) below were **done in the
same session**; see the continuation block after them for what they returned and
what is left.

**(a) Add `BIF_FAULT`'s `SB` field to the fault message — DONE, names nothing.**
`EUR_CR_BIF_FAULT_SB_MASK` is b4-8 (`sgx540defs.h:2828`), a sub-block selector
below the requesting master.  One module build (`154bc398…`, reverted to
`.pre-sb` `96368b07…`) read **`sb 0x00`**, so it does not narrow requestor
bit 13 either.

**(b) Read `BIF_CTRL` b8-15 mid-hang (`MMU_BYPASS_{CACHE,VDM,TE,PBE,TSPP,ISP,
USE}`, `sgx540defs.h:2794-2813`).**  Still open, and now the cheapest thing left:
`status` does not carry `BIF_CTRL`, so add it (or read it in the fault message).
A bypass bit set for the writing block would be a different mechanism than a bad
pointer — worth reading *before* assuming a pointer arithmetic bug.

**(c) Then decide with the operator** whether a 20 KiB out-of-allocation access at
a fixed 4 MiB offset is in scope before the render wall.

**CONTINUATION (same session) — what (a) returned, and two corrections.**

* **The fault ENDS the job in ~0.07 s and has been MASKING the 2 s wall.**  Timed
  with `/proc/uptime` (the BusyBox `date` has no `%N`; my first attempt with it
  said "0 ms" for everything): coverage 4 KiB → **0.07 s** `page fault`; 24 KiB →
  **2.05 s** `job timed out`.  So **clear the fault before any mid-hang sample**
  or the window is 28× shorter than it looks.  This also explains 79–82: the fault
  was unreachable until the DMS_CTRL fix (trap 431) got the job far enough to
  touch memory.
* **With the fault cleared the writer deposits NO data** — the coverage range
  reads back `16384 dwords, 16384 untouched` (pre-filled `0xA5A5A5A5`).  Per trap
  430 that is *directional*, not evidence (no validated GPU store into a client BO
  exists here): it looks like a **page-table walk**, not a mis-addressed store.
  Tool `/tmp/frame-cover` `756ffd30…`.
* **`FIX_HW_BRN_31620` checked and NOT implicated.**  It is in the 540 rev-120
  block, our driver implements none of it, and its constants match the arithmetic
  exactly (4 MiB PT range `SHIFT 22`; dummy page at `0x1000` in every directory,
  PDE 0/PTE 1; the fault `0x401000` is PDE 1/PTE 1).  But mapping `0x1000` does
  not move the fault and the successful access deposits nothing — unimplemented
  and **unfalsified**, an MMU-writer candidate, not the cause.
* **Two of my own readings retracted:** "mapping `0x1000` makes the render done"
  was a firmware-down fence artefact (`elapsed 0.04 s`, `firmware running: 0` —
  trap 388/389), and the first readback's all-zeros was the instrument
  (`__clear_cache` *cleans*, so the dirty pre-fill was written back over the GPU's
  data; the fill is now flushed before the render).  Trap 434.

**THIRD PART — THE WALK IS STRUCTURALLY SOUND (trap 435), and it was already
measurable.**  The driver's own `dump_bif()` translates the faulting address **in
the client directory** and prints PDE + PTE, riding the **devcoredump** — it had
never been read.  Two one-variable boots:

| configuration | `job's` directory |
|---|---|
| baseline (nothing at `0x401000`; PDE index 1 never created) | `pde 0x00000000 pte 0x00000000` |
| `0x400000` covered (table at PDE 1, one page at PTE 0) | **`pde 0x8ae68001`** `pte 0x00000000` |

* **Baseline: no page table exists at all** for that 4 MiB block, in the client
  *or* the firmware directory — session 83's "in the general heap, merely
  unallocated" was **too generous**: the heap *range* is declared but no table
  exists inside it.  The GPU faults on the **walk**.
* **With a table present the PDE is valid and the PTE is still empty** — the walk
  is sound: a correct lookup that finds an unmapped page, not a corrupt directory
  or a wild pointer.
* **`0x401000` = `heap_base (0x1000)` + 4 MiB + 1 page**, and 4 MiB is exactly one
  full page table, so the two candidate mechanisms are now separable: a **PT range
  shift (22) used as an address shift**, or **a ~4 MiB size used as an address**.
  Both are the §124 class, one level down, in the addressing.  Not the colour
  buffer (`0x47000`, PDE 0).
* **Instrument note:** no `dismiss` node on this kernel, the dump node is consumed
  by the read, and `devcoredump/disabled` is a **one-way kill switch** (do not
  write it; reboot restores it).  One fault per fresh boot, read in the same pass.

**FIFTH–SEVENTH PARTS — the audit is done and the faulting value is computed
INSIDE the µkernel (traps 436/437).**

* The **timeout-path coredump carries no new 4 MiB** — the only `0x00400000` in
  all 30 389 bytes is `cmd[0x24c]` -> `TE_PSG` `BIT(22)`, the flag trap 436
  explained.
* The **convention audit against the vendor's *client* builder**
  (`eurasia/services4/srvclient/devices/sgx/sgxkick_client.c` — `srvclient`, not
  `srvinit`) is **complete**: `aui32SpecObject[0..2]` -> our `bg_pds[0..2]` is a
  straight copy (:2481-2483); `ui32NumPixelPartitions` is a shifted *count*
  (:896-913); `ui32TEState[]` is zeroed by the client (:2101);
  `sHWRTDataDevAddr` is `base + offsetof + sel*size` (:2092-2096).  **Every
  address the live TA command carries is well-formed** (`TE_PSGREGION_BASE
  0x0f025000`, `TE_TPC_BASE 0x0f025050`, `BIF_TA_REQ_BASE 0x08800000`,
  `render_details 0x0f02c000`, `rt_data 0x0f025000`).  Nothing in the command can
  produce an address at the general heap's base.
* **A "unique arithmetic fit" was withdrawn as an identity, not evidence.**
  `0x401000 = 0x1000 + ((ta_data_base − pb_base) >> 4)` is the only fit of 90 heap
  pairs, but the value that fits is the **TADATA heap base**, so it is the
  difference of two *fixed heap bases* — any fixed layout satisfies it.  Its
  falsifiable prediction is recorded: the fault should move to `0x003f1000` if
  `pb_base` moves to `0x08900000`; if it does not, the line closes.

**EIGHTH–NINTH PARTS — bypass EXCLUDED, and every bg-write input confirmed
correct (traps 438/439).**

* **`BIF_CTRL` b8-15 (`MMU_BYPASS_*`) is zero at idle, 0.5 s, 1.3 s and after**
  (fault cleared, so the job runs its full 2 s): `BIF_CTRL 0x00000000`,
  `BIF_INT_STAT 0x00008000` (`FLUSH_COMPLETE` only), `BIF_FAULT 0`.  No bypass bit
  is ever set, so every block goes through the MMU and **the walk in trap 435 is a
  genuine page-table walk**.  That hypothesis is closed by measurement.
* **`bg_block` is correct** (entry+0x10 = `09863000`, 3DPARAMS, in the VM's own
  `drm_mm`), as are `cmd+0x08/+0x0c` (proper PDS words), `rd+0x114` (a valid
  address) and the PB descriptor (`command+0x24` = `0f010000`).  So the bg-object
  write path is **not** obviously the source.
* **A latent defect, not this fault:** our µkernel computes the third bgblock word
  *through an address* — `r6 = *(rd+0x114)` (a device address), `r7 = *(rd+0x108)`
  (an unwritten pad, hence 0), then `r6 = *(r6 + 4*r7)`.  It dereferences a device
  address and uses an uninitialised field as an index; correct today only because
  `pad_108` is zero.  The vendor writes three words straight from
  `aui32SpecObject` (`3d.asm:3321-3342`).  Fix deliberately, one variable, outside
  a bisect.
* **A parse error of mine:** I read `bg_block` as `0x0f026000` and thought the heap
  was wrong; that was a byte-offset-vs-word-index bug (I was reading `entry_word`).
  Parse dumps by word index and divide byte offsets by four (trap 116).

**So the next experiment is a reading task, then one firmware build:**
1. **The `ldad`-site diff (no boot):** enumerate every `[R_TA3DCtl/R_RTData, #DOFFSET(...)]`
   load in `ta.asm`/`3d.asm` and check the field our table uses at each site — the
   method that found traps 431 and 427.  `sTAHWPBDesc`/`s3DHWPBDesc` (two PB
   descriptors, `ta.asm:605-606`) and `sTARenderContext` vs `sTARenderDetails`
   (`:668` vs `:821`) are the pairs most worth checking.
2. **One firmware trace** (`UK_CCBTRACE=1`, one word, one instrument — trap 422):
   store the address the TA computes just before its first `stad` and read it
   mid-hang.  **This was attempted in session 84 and the instrument failed** — see
   the twelfth-part block below before retrying.
3. **Then `FIX_HW_BRN_33181`** (`IDLETA`/`RESUME_TA`), still unimplemented and now
   more interesting because the TA's USE context is where an address would be
   mis-computed.

**TENTH–ELEVENTH PARTS — the reading route is EXHAUSTED (traps 440/441), so the
next step must be a measurement.**

* The **`ldad`-site diff finds no mixed-up field**: the three PB descriptors
  (`sTAHWPBDesc`/`s3DHWPBDesc`/`sHostHWPBDesc`) are **zeroed at init by the
  vendor itself** (`sgx_init.use.asm:1126-1127`), so 0 is its own "no PB" state and
  ours matches; the render context's `sHWPBDescDevVAddr` is populated and equals
  the command's (`hwctx+0x18 = 0f010000`); and `page_dir = 1` is a **pdtable slot**
  that resolves correctly (session 83 measured `DIR_LIST_BASE0` holding the real
  client PD mid-TA).
* **`0x400000` is a STRUCTURAL constant of this core's layout** — three heaps are
  *exactly* 4 MiB (`sync`, `kernel_code`, `kernel_data`) and several base pairs
  differ by exactly 4 MiB.  So any `(a−b) >> 4` or `size << 12` over these heaps
  yields it for many choices.  **Do not treat a matching number as a mechanism**:
  this session produced four that matched something and three dissolved on
  contact.  `tailptr_bytes` is excluded twice over.
* **So: build the trace.**  A `UK_CCBTRACE`-style instrument that stores the
  address the TA computes immediately before its first `stad`, read mid-hang — one
  word, one instrument (trap 422).  That is the shape that settled LASTKICK in
  session 81 after three sessions of inference failed, and the same build recipe
  applies (`UK_CCBTRACE` **without** `UK_WAITLOG`, or the two collide on word
  0x38).

**TWELFTH PART — the trace was BUILT and is NOT VALIDATED (trap 442).  Its zeros
are not evidence; validate the store path FIRST.**

`UK_ADDRLOG=1 UK_ADDRLOG_REG=<hex>` (records the value just written to a chosen
config register: word 0x3d = the register, 0x3e = the value) and `UK_STAGELOG=1`
(stamps milestones 1–6 through `do_ta` into word 0x3e) are in
`ukernel/ukernel.py`, default off.  **Production is byte-identical** — rebuilding
kick18ccb's exact recipe gives `d4087521803889e860e6eccf1cb3c995`, the deployed
image — SGX545 golden `83b5b0a7…` intact, `test_emu.py` all OK with the flags on.

**Six deploys read 0 at 0x3d/0x3e, including a stamp of 100 at the `kick` entry**
— an entry that demonstrably executes (it reads the CCB, the TA is kicked, the
render faults).  Word 0x37 = `0x22222222` (the existing TICKLOG marker) proves
ctlblk stores from this image *do* land, so the defect is in the instrument.

**THE ONE EXPERIMENT FOR NEXT SESSION (no render, no fault, one boot):** copy the
**proven** TICKLOG store verbatim to a different word, and read both.  Under
`UK_STAGELOG=1`, emit at the tick site

```
limm r4, #0x22222222
st.a.d r17, #0x37, r4 [moe]      # known-good control: word 0x37
limm r4, #0x12345678
st.a.d r17, #0x3e, r4 [moe]      # the question: which word does #0x3e write?
```

then read words 0x37, 0x3d, 0x3e and 0x3f by index.  Outcomes:

* **0x37 = `0x22222222` and 0x3e = `0x12345678`** → `#N` addresses word N; the
  earlier failures were something else (then bisect the *form*, not the word).
* **0x37 = `0x22222222` and 0x3f = `0x12345678`** → `#N` is 1-based after all
  (`ISA.md:1484` right, the TICKLOG comment's `#0x37`→word 0x37 the coincidence);
  use `#(W−1)` everywhere.
* **0x37 correct and 0x3e/0x3f both unchanged** → the store to that word is
  suppressed for some other reason (word 0x3e may be special); pick a different
  free word and repeat.

Do not build another ctlblk instrument until one of those three is settled.  The
unvalidated images are on the unit as `sgx540_ukernel.bin.stagetrace-unvalidated`;
the firmware is reverted and proven (`kick18ccb` `d4087521…`).

**Do NOT re-run** (measured this session): the size sweep itself; the
surface-size / kick-count / `NO_PRIM` / `NO_DRAW` invariance tests; the VDM-ring
doubt (doubling it does not move the boundary); the `0x0001f000`/requestor-`0x0002`
fault (it was session 83's relocating instrument, not a second writer); the
`SB`-field build (`sb 0x00`); covering `0x1000` on its own (identical fault).

**Do NOT re-open** (settled earlier): `TA_CTL`'s provenance (trap 431),
`TE_STATE = 0`, `TE_PSG` b24, the `0x618` page-table base, the `0x234` OTPM base.
**Do NOT** read a marker zero as evidence (trap 430) — the marker is still
unvalidated.

**Still open, unchanged:** `FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`,
`usedefs.h:687`) unimplemented; the frame tool's two-kick layout; the owed
patch-series export (§110).

**Reference inputs (all present).**
* The DDK drop at `/home/psyden/Pdrive/GFX_Linux_DDK-master` (GPL-2; DECISIONS
  §118).  **Both trees:** `eurasia/` (client + microkernel asm + hwdefs) and
  **`eurasia_km/services4/srvkm/devices/sgx/`** (the kernel module:
  `sgxkick.c`, `sgxutils.c`, `sgxinit.c`, `mmu.c`, `sgxreset.c`).
* `local/work/powervr_sgx/docs/log/entries/` — the upstream's own bring-up logs.
* `docs/STATE.md` §2 — the DDK's own 540 capture words (the client reference).
* The frame tool: `tools/gen/sgxgen.c`, `tools/gen/mkusse.py`,
  `drm/tests/powervr_sgx_frame.c`.
* **`local/work/powervr_sgx/docs/ISA.md:1604`** — the `limm` encoding (its immediate lives *inside* one
  instruction word; do not read a bare `0x00400000` word as an immediate — that
  cost a wrong reading this session before it was withdrawn).

**Do NOT re-run:** the excluded record fields (traps 416/425), the PDS address
(trap 427), the state-copy `DOUTD`, the USE pipe (0/1/all), `USE_CTRL`/EDM-32,
`LASTKICK` (420), `IDXFIFO` (419), the TA register tables, the doorbell read-back
(trap 407), `CACHE_CTRL`'s PARTDM (trap 411), the vendor-image load (§5), Mesa
work, **and do not add more marker variants without a positive control** (trap
430: four controls already all read zero).

**SETTLED (trap 417): do not build an argument on `EVENT_STATUS2`.**
