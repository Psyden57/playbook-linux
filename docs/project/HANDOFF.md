# Handoff — session 86 (absolute) → session 87

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 87 = Linux-era 81**, written at the
session-86 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 86 RESULT: "TASK ADMISSION" IS DISSOLVED — no µkernel dispatches the
> state-copy task — and the wall is now a REGISTER FACT.**  The session-85
> prescription (instrument the µkernel where it "issues the state-record task
> start") has **no site**, settled statically before any boot: our image writes
> `VDM_CTRL_STREAM_BASE` (0x238), pulses `VDM_START` (0x200), then `lapc`, and
> never reads the stream base back; the vendor's `KickTA` writes the same two
> registers unconditionally (`ta.asm:3450`, `:4630`); the DDK spec says USSE
> execution "is triggered by the **SGX PDS hardware component**"
> (`Microkernel.Overview.1.1.5` §5); the clone's own `docs/PDS.md` agrees.  The
> hardware's own status register answers instead:
> **`EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) STATUS b0** = "the VDM has finished the
> control stream and idled".  Measured on four clean boots (module `27d6fedf…`):
> idle **1**; the stalling frame **0** at every sample through the full 2 s, twice;
> `SGXGEN_NO_STATE` **1** throughout; and `SGXGEN_STATE_NO_MTEEMIT` **1 → 0** (TE
> awake, `0x001800f8`) **→ 1** in one tight 0.15 s run — the instrument's own
> positive control on this silicon.  **So the VDM never leaves the control stream
> in a stalling frame, and `MTE_EMIT` b17 is what holds it there** — session 82's
> inference, now a register fact.  Two negatives, same build: `PDS_PC_BASE`
> (0x0b2c) is **not** a live PC (constant while `USE0_SERV_EVENT` climbed), and
> USE2/USE3 service counters are EMPTY (no vertex-pipe task on any of the four
> pipes).  Trap 447; DECISIONS §132; module reverted to `96368b07…` and proven.

> **SESSION 85 RESULT (context): the ctlblk store offset is SETTLED.**
> `UK_STORE_PROBE=1` wrote the proven TICKLOG store verbatim at `#0x37`
> (`0x22222222`), the same form at `#0x3e` (`0x12345678`) and a `0x5a5a5a5a`
> stamp at `#0x3d`; read MID-HANG with the fault cleared, every store landed at
> its immediate's word and the neighbours stayed 0.  `ISA.md:1484`'s 1-based rule
> is the **non-`moe`, repeated** form; every store here carries `[moe]`, so the
> 0-based rule applies — **do not write `#(W−1)`**.  The zeros: `fw_start(
> first=false)` does `memset(fw.data.cpu, 0, …)` (`pvrsgx_fw.c:766`) and the
> ta3dctl block is in that arena, so the reset that ends every render WIPES it —
> the `do_ta` stamp is present through the hang (`gen 0`) and gone after the reset
> (`gen 1`), while `event`-entry stamps survive (that entry re-runs on the init
> pass).  **Read a ctlblk instrument MID-HANG, before the reset.**  Trap 443;
> DECISIONS §129; capture "SESSION 85".

> **The instrument is recovered.**  `UK_ADDRLOG=1 UK_ADDRLOG_REG=0x21c`, read
> mid-hang with the fault cleared, gives word `0x3d = 0x21c` and
> `0x3e = 0x0c805000` (the value written to `TE_PSGREGION_BASE`), and that equals
> the live `cmd[0x258]`.  So the TA_TE write is faithful to the command, and
> session 84's "the trace could not be validated" is **withdrawn as an instrument
> failure** — it was a read-timing error.  Production is byte-identical
> (`d4087521…`), SGX545 golden intact, firmware reverted and proven.

> **SESSION 84 RESULT (context): the page fault's writer is BOUNDED and is NOT a
> client field.**  It writes `[0x401000, 0x406000)` — 5 pages, 20 KiB, at
> general-heap base (`0x1000`) + 4 MiB — sequentially forward, and is invariant to
> surface size, kick count, the draw and the primitives.  `SGXGEN_NO_STATE` alone
> moves it to `0x0dc00000` = `PDS_EXEC_BASE`.  The walk is structurally sound
> (valid PDE, empty PTE).  The render wall is unchanged.  Trap 433; DECISIONS
> §125.

> **SESSIONS 78–83 (context): the dispatch pipeline is alive; the first render job
> is consumed end to end; the stream's record layout and the `TA_TE` tail are
> walked and excluded; the VDM stall is in the STATE_LOAD records; the render wall
> is the MTE state emit from the state-copy USSE task, the client stream is proven
> against the DDK's own 540 capture, and the DMS_CTRL vertex-partition bug was
> fixed (the failure moved from a timeout to a page fault).**

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  The long-term graphics route is the open `powervr_sgx` stack
(DECISIONS §107/§108) — this is that port, driving toward a rendered frame.

## 0a. What sessions 78–83 established (do not re-derive)

* **The dispatch pipeline is alive and jobs complete** (session 78):
  `EVENT_PDS_INFO` 0x0a70 = `0x00013c01` (`USE_PIPELINE_0`).  Keep it.
* **The µkernel's host-kick path is exhausted as a suspect** (session 79).
* **`LASTKICK` is excluded** (session 81, trap 420): it sits downstream of the
  stall; **do not** add a `ta_finished` branch.
* **The VDM stall is in the STATE_LOAD records** (session 81, trap 425).
* **The record's fields are excluded** (traps 416/425), and so is the
  `PDSExecBase`-relative address form (trap 427, measured not the wall).
* **`MTE_EMIT` (b17) is the wall** (session 82, trap 426): clearing it wakes the
  TE; the state-copy task never delivers the emit.
* **The client stream is PROVEN against the DDK 540 capture** (session 82).
* **Two config bugs fixed, neither moves the stall** (trap 428): `USE_CTRL`
  `0x7c000`; `DMS_CTRL` EDM 32 (`0x00208200`).
* **The GPU-side marker is BUILT but UNVALIDATED** (session 83, trap 430): on
  this stack every client task class that could positively control it is
  downstream of the same stall, so its zeros say nothing.  **The session-82
  question — does the state-copy USSE task RUN? — is still open.**
* **The desktop is llvmpipe** (DECISIONS §119); the closed pvr stack is blocked
  at modprobe.
* **A render can (intermittently) storm IRQ 147 and wedge the DMM/TILER**
  (traps 423/424).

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

## 0d. WHERE SESSION 87 STARTS — two upstream stacks to evaluate (operator's direction, report 284)

The operator has directed the next session to start **off the bench**, reading two
public repositories.  Report 284 is the survey done at the end of session 86;
read it first.  The two questions and their short answers:

**1. `github.com/maemo-leste/sgx-ddk-um` — is it a better stack than the closed
one?  No: it is the SAME stack.**  `configure.ac` pins
`ddk_version 1.17.4948957` — the exact version we vendor and the one the closed
`pvrsrvkm_omap4_sgx540_120` UM is built from — and its `AC_OUTPUT` builds only
`Makefile`, `pvrsrvinit/Makefile` and `dbm/Makefile`, so `ti443x/usr/lib` is
**still prebuilt blobs**.  **But it carries `dbm/` as source, and `dbm/dbm.c` is
the library we shimmed**: `buffer_create()` still does
`width=1; height=size; bpp=8` (report 271's 8× pitch waste, verbatim), and
`dbm_device_create()` still hard-requires `strcmp("omapdrm", ver->name)` and opens
the primary node separately from a render node.  **The win is small and real:**
patch the 8× at source and retire `dbmfix.so` + its exec wrapper + the repointed
`.desktop`.  Then check whether maemo's `ti443x` blobs differ from our pvrports
`v23.12/armv7` set (glibc vs musl matters — our root is musl and leans on
`gcompat`).

**2. `github.com/openpvrsgx-devgroup/linux_openpvrsgx` branch
`letux/pvrsrvkm-1.8.869593` — anything we need?  Yes, and it is the more
interesting of the two.**  It is **not** a driver branch: it is a **full Linux
kernel tree** (1.5 M commits) carrying the **DDK 1.8.869593 kernel module as
GPL-2 source** at `drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km/`.  That is the
*same build* (`PVRVERSION_BUILD 869593`) as the evidence drop we have read since
session 74 — now **buildable**, and it **includes the OMAP4 system glue** our port
hand-rolled (`services4/system/omap4/sysconfig.c`).  Two things in that file are
already useful, verified this session:

* It confirms the **OCP interrupt wrapper gate** we found independently in session
  76: `EUR_CR_OCP_IRQSTATUS_2 <- 1` then `EUR_CR_OCP_IRQENABLE_SET_2 <- 1`
  (`SGX_OCP_NO_INT_BYPASS`).  Independent corroboration from a second copy of the
  vendor source.
* It carries the timing constants we have been guessing at —
  `SYS_SGX_CLOCK_SPEED`, `SYS_SGX_HWRECOVERY_TIMEOUT_FREQ`,
  `SYS_SGX_ACTIVE_POWER_LATENCY_MS`, and **`SYS_SGX_PDS_TIMER_FREQ` →
  `ui32uKernelFreq`**, which is exactly trap 395's "period vs count" question.
  The values are in the OMAP4 `syslocal.h`/`sysconfig.h` in that tree.

**Do not over-read it (inference, flagged in the report):** it is still a
**closed-microkernel** design needing the matching 1.8 UM.  It is a candidate to
replace our closed *pair* with a **source-buildable pair**, NOT a route to the
open stack the operator chose in session 85.  Whether it finds or draws a frame
on our 540 is unknown and is the whole question.

**Five host-side tasks, cheapest first — all boot-free (`report 284 §3`):**
1. Fetch `dbm/`, build it against our libdrm/GBM, decide whether it replaces
   `dbmfix.so`; patch the `width=1`/`bpp=8` creation at source if upstream has not
   (it has not, on `master`).
2. Read `SYS_SGX_PDS_TIMER_FREQ` and `SYS_SGX_CLOCK_SPEED`; settle trap 395 from
   primary source.
3. Check whether `drivers/gpu/drm/pvrsgx/1.8.869593/` **carries the microkernel
   build**.  If the µkernel builds as part of that driver, that is a materially
   different proposition from "our own µkernel, hand-written" and changes the
   whole plan.
4. Compare its SGX540/OMAP4430 Kconfig and DT binding against
   `kernel/source/omap4-winchester.dts` and `pvrsgx_of.c`.
5. Only if we intend to keep the closed UM: diff maemo's `ti443x/usr/lib` against
   our pvrports set.

**Do not conclude either repo is "better" before (1)–(4).**  What is verified is
what each repo *is*, the `dbm` source, and the two corroborations above.

## 0c. The media, and the way back

* **region 0 = `0x02C1DDC2`** — `boot/chainloader/kernel.img`, 10 450 520 B,
  sha256 `70474c01…`, magic `0xD7C82D1F`.  Keep the image FILE.
* **region 1 = `20a5edd3…`** (64 MiB at raw `0x29000000`).
* **hd3 = the session-71 rebake** `5d3eac8f…`, block `0x4915`, grown to 62.5 G.
* **To boot the ORACLE:** flash `local/work/ifs-shim-sealed.ifs` at block
  `0x825`; qconn `169.254.0.1:9090`, `PB_LINK=door tools/pbssh.sh`.
* **To stock TabletOS:** the 1917 IFS at `0x825` **and**
  `local/work/rcfs-1917.rcfs` at `0x8D5`, plus the vendor UFS at `0x4915` if
  hd3 is repurposed.
* **Flash loop:** `python3 tools/bbusb.py flash --component <img>
  --dest-block 0x4915 --from-bootrom --password 0000 --apply`; **start the
  flasher, then reset with `reboot -f`**.  A region-0 flash is block `0x825`.
* **A region-0 flash needs the initramfs rebuilt too** — `make … zImage` after
  `rm -f $K/usr/initramfs_data.cpio*`.

## 1. Bench state at the session-84 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash.  sha256 `70474c01…`, magic `0xD7C82D1F`, 10 450 520 B |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** (live) |
| hd3 | the session-71 rebake **`5d3eac8f…`** at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw |
| `BOOTCTR_FCTRY` | **`0x31`** at the session-86 close (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`) |
| CPU | `nproc` 2; PID 1 affinity `0,1` |
| GPU | `card1`/`renderD129` = `powervr_sgx`; `card0`/`renderD128` = `omapdrm`.  `resets` climbs **one per render** in a sweep, so start every measurement set from a fresh boot (`resets 0`) — a swept GPU returns empty messages (traps 423/424).  `BIF_FAULT 0` at idle |
| firmware | `/lib/firmware/powervr_sgx/sgx540_ukernel.bin` = **`kick18ccb`** (`d4087521…`, 14 760 B) — **unchanged in session 84**.  Preserved `.kick17ccbtrace` `79bffc34…` (invalid), `.kick16tail` `744b072d…`, …, `.working` = kick10 `3fbbd11b…` |
| module | **`96368b07…`** live (reverted from the session-86 instrument and proven).  The session-86 instrument build **`27d6fedf…`** adds `VDM_WAIT_FOR_KICK` 0x0348, `PDS_PC_BASE` 0x0b2c (per-core field, 0 on the 545) and USE2/USE3 service counters 0x0b88-0x0b9c to the `status` node — kept on the unit as `powervr_sgx.ko.s86vdmwait`, pre-session copy `.pre-s86` `96368b07…`.  `96368b07…` is per-core `DMS_CTRL` partitions + the fault message.  Reverts: `.pre-dms540` `92e14ad4…`, `.pre-reqlog` `91729a08…`, `.pre-pdlog` `21833840…`, `.pre-reqbase` `2c191e1a…`, plus `.pre-edm32` `6ca3b4bf…`, `.pre-usectrl` `f54af284…`, `.pre-serv` `4a928e15…`, `.pre-render` = `.working` `10c6f435…` |
| desktop | **llvmpipe** (DECISIONS §119).  Do **not** conclude "on the SGX" from `map_files` |
| panel | LVDS `card0-LVDS-1`, `bl_power` 0, dpms On; gesture handle 0 height (temporary, DECISIONS §114) |
| WLAN | **`wlan0` UP** (`10.194.186.131/13`); `usb0` `169.254.0.1/16` UP, dropbear running.  **`iw` is not installed** |
| device-side tools | **`/tmp/frame-mapto2` `f6b5c81a…`** (session 84: `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` as a **coverage** map — layout unchanged, announces `sgxgen: cover …`; **this is the one to use**), `/tmp/frame-vdm8k` `56a55161…` (the VDM-ring negative), `/tmp/powervr_sgx_frame` `1177fafd…` (baseline), **`.loc` `68bc15af…`** (production default + the `SGXGEN_*` knobs), **`.s83` `3da50fab…`** (the marker build), `.relpds` `ebf463f3…`, `.vend` `a0d48593…` (**wrong form — do not cite**), `.doutd` `d285cd17…`, `.pipe` `c7ef9997…`, `.v540` `ef49eb03…`; `/tmp/powervr_sgx_test` `16545fd5…`.  **`/tmp/frame-mapto` `775889e7…` (session 83) RELOCATES the tool's own rings — its layouts must not be cited**; `/tmp` is on the ext4 (trap 354) |
| host | clone `local/work/powervr_sgx` (upstream `95f78ca` + uncommitted patches; DECISIONS §110).  Session 84 touched `tools/gen/{sgxgen.c,sgxgen.h}` (`map_extra_range`) — **not in a patch**.  Session 83 touched `tools/gen/mkusse.py`, `drm/tests/powervr_sgx_frame.c`, and `tools/gen/usse_progs.h` carries the four added marker programs (production programs byte-identical).  Trees `local/kernel-tree-sgx` (compiles) and `local/kernel-tree`; DDK 1.8 at `/home/psyden/Pdrive/GFX_Linux_DDK-master` |

## 2. Working rules (unchanged, plus what this session cost)

* Read `docs/project/SAFETY.md` before any write.  One variable per boot.  An
  agent never writes RPMB; NVRAM read-only.
* Kernel printk goes to the panel; `console=ttyGS0` is inert.  Use `reboot -f`.
  **Ask the operator what is on the panel**; do not screenshot.
* **Do not restart `tinydm`** (trap 353), **do not leave Kumo running or kill it**
  (trap 367) — reboot.
* **Do not call `sync`** (trap 300).  `/tmp` is on the ext4 (trap 354).
* **Register reads:** only from inside the driver (trap 384).
* **Revert experiments and prove the revert.**  Look up every external fact.
  Write the durable fact into the repository in the same turn.
* **A uAPI "pass" is only evidence once the fence is understood** (trap 388).
* **Parse every ctlblk dump BY WORD INDEX**; **one word, one instrument** (trap
  422); **a word is free only if no store anywhere touches it** (trap 403).
* **New this session (trap 430):** a GPU-side marker's zero is not evidence
  until a task of the **same class and pipe** has been seen to write.  On this
  stack **no client task class can be that control in a stalling frame** — the
  vertex pipe services nothing, and the event pipe that runs is the µkernel's.
  Instrument rules that cost a defect each: `st.a.d base,#0` writes `base+4`
  (ISA.md:1485); patch a `limm` with read-modify-write or you drop `skipinv`;
  a shmem BO is **cacheable** (`map_wc` unset) so clean+invalidate before
  reading; put the marker **after** the `phas`; a program that uses `r` needs a
  nonzero DOUTU temp count (PDS.md:301-305).
* **New this session (trap 433, DECISIONS §125): a knob that RELOCATES is not a
  knob that COVERS.**  Check what an instrument does to the *layout* it is meant
  to probe, before trusting a sweep built on it — and prove it with `-n 0`
  (setup only, no render, so no GPU reset).  Session 83's
  `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` moved the tool's own general allocations
  instead of adding a range, so its size sweep was three duplicate points and its
  readings also unmapped the baseline.  **Also: an instruction's encoding is part
  of reading a binary** — a `limm` carries its immediate *inside one instruction
  word* (`ISA.md:1604`), so a bare `0x00400000` word is data, not an immediate.
* **New this session (trap 433): a footprint that does not respond to the client
  is not a client field.**  Before matching a measured size against a field, try
  to move it with that field's inputs; the writer here was invariant to surface
  size, kick count and the draw, which ruled out every candidate in one pass.
* **New this session (trap 434, DECISIONS §126): time every failure mode, with a
  real clock.**  The page fault ends the job in ~0.07 s while the timeout takes
  2.05 s — the fault has been *masking* the wall, so **clear it before any
  mid-hang sample**.  Use `/proc/uptime`: the device's BusyBox `date` has no `%N`,
  and "0 ms" for every run is the tell that the clock is not working.
* **New this session (trap 434): a readback must be shown able to see the write.**
  `__clear_cache` on ARM *cleans*, so a read-time clean of a dirty pre-fill writes
  the pattern back over the GPU's data; flush the fill to DRAM once, before the
  render, and pre-fill with a pattern (not zeros) so "wrote zeros" and "never
  wrote" differ.  A zero from an unvalidated readback is *directional*, not
  evidence (trap 430 still stands).
* **Firmware builds**: explicit output paths; `build.py`'s output is raw and must
  be wrapped by `mkukfw --manifest`; the SAME `UK_*` flags for `test_emu.py`.
  **A module change costs a reboot**; never unbind pvrsrvkm live (trap 383).
  **GPU resets take `wlan0` down.**
* **Reboot before measuring anything if the boot's `open microkernel` line has
  wrapped out of dmesg** (trap 390) — or confirm the firmware file's md5.
* **A render can (intermittently) wedge the DMM and storm IRQ 147** (traps
  423/424): reboot, or read the GPU's registers mid-hang.
* **The client is proven (session 82)** — match the DDK capture/encoder before
  touching the µkernel; the wall is there.
* **Do not trust the SGX545's init-register offsets for the 540** (trap 428).

## 3. The build and deploy recipe, exactly

```bash
cd local/work/powervr_sgx
ROOT=$(cd ../../.. && pwd); export PATH=$ROOT/local/toolchains/armv7-eabihf/bin:$PATH
export SGX_ASM=$PWD/../sgxasm/sgx-asm
# 1. firmware (only if the µkernel changes): explicit output paths; the SAME
#    UK_* flags for the gate, and a CCBTRACE build must NOT also set UK_WAITLOG.
UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100 UK_WAITLOG=1 \
  UK_BUILD_ID=<id> python3 ukernel/build.py sgx540 /tmp/<id>.bin /tmp/<id>.json
SGX_CORE=sgx540 UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100 \
  UK_WAITLOG=1 python3 ukernel/test_emu.py                        # all OK
python3 ukernel/golden/check.py                    # SGX545 golden 83b5b0a7…
python3 drm/tools/mkukfw.py /tmp/<id>.bin -o /tmp/<id>w.bin --manifest /tmp/<id>.json
python3 drm/tools/mkukfw.py --check /tmp/<id>w.bin                            # ok
# push (hd3 has NO scp/sftp-server — trap 391); preserve the old file first:
cat /tmp/<id>w.bin | ../../../tools/pbssh.sh 'cat > /lib/firmware/powervr_sgx/<name>.new; md5sum …'
# 2. module: build BOTH source copies (env.sh at the REPO root)
. $ROOT/tools/env.sh
cp drm/powervr_sgx/*.c drm/powervr_sgx/*.h $ROOT/local/kernel-tree-sgx/drivers/gpu/drm/powervr_sgx/
cd $ROOT/local/kernel-tree-sgx && make ARCH=arm CROSS_COMPILE=$CROSS_COMPILE \
  M=drivers/gpu/drm/powervr_sgx modules
#    deploy to /lib/modules/7.3.3/kernel/drivers/gpu/drm/powervr_sgx.ko, keeping
#    the old as .pre-<change>; then reboot -f (a module change costs a boot).
# 3. the frame tool (client-side; no reboot).  Plain usse_progs.h = production.
python3 tools/gen/mkusse.py > tools/gen/usse_progs.h     # needs SGX_ASM
arm-buildroot-linux-gnueabihf-gcc -static -O2 -Wall -DSGXGEN_DRM \
  -Idocs/uapi -Itools/gen \
  -I$ROOT/local/toolchains/armv7-eabihf/arm-buildroot-linux-gnueabihf/sysroot/usr/include/drm \
  -o /tmp/pb-frame drm/tests/powervr_sgx_frame.c tools/gen/sgxgen.c -lm
#    push as /tmp/powervr_sgx_frame.* and chmod +x (an upload loses the exec bit).
# 4. confirm `open microkernel <id>` in dmesg; null family FIRST; then background
#    the frame tool and sample /sys/kernel/debug/dri/129/status at ~0.5/1.4 s:
#      S=/sys/kernel/debug/dri/129/status
#      /tmp/powervr_sgx_frame.loc -n 1 >/tmp/r.txt 2>&1 & P=$!
#      sleep 0.5; grep -E 'CLKGATESTATUS|TE_STATE|DPM_PAGE_STATUS|DMS_CTRL|USE_CTRL' $S
#      sleep 0.9; grep CLKGATESTATUS $S; wait $P; grep -E 'frame 0|frames right' /tmp/r.txt
```

## 4. Useful local extracts

* `docs/captures/sgx540-first-render-2026-11-27.txt` — **the whole campaign,
  sessions 79–83**; read "SESSION 83" first (the marker result), then "SESSION
  82" and "SESSION 82 CONTINUATION", before quoting anything.
* `docs/reports/283-*.md` — the session-82 report (§7/§8 are the continuation:
  the client proof, the two fixes, the `a74` anomaly).
* `docs/sessions/session-83.md`, `session-82.md` — the notes (dead ends
  included).
* `docs/STATE.md` §2 — the DDK's own 540 capture words (the client reference).
* `docs/reference/{sgx540-factsheet,sgx540-ddk18-facts}.md` — the C/K facts.
* **The DDK drop**: `services4/srvinit/devices/sgx/{usedefs.h,ta.asm,
  sgx_utils.asm,sgxinit.c}`, `hwdefs/{usecodegen.h,sgxerrata.h,sgx540defs.h}`,
  `codegen/{usegen,pds}`, `unittests/sgx_render_flip_test/`.
* `local/work/powervr_sgx/{ukernel,docs/log/entries/}` — the µkernel build and
  the upstream's own bring-up logs (the `2026-11-03-0925` entry is the
  TA-completion fix to diff against — §0b step 1).

## 5. What could not be verified

* **Whether the ctlblk store instrument works at all** — `UK_ADDRLOG`/`UK_STAGELOG`
  read 0 six times, including their positive control (trap 442).  Blocks the
  µkernel trace.  Settle with the TICKLOG-store-copy experiment above.
* **Which field supplies the fault's 4 MiB base and its 5-page length.**  Not a
  client field (measured), not a `limm` literal, not a register the driver reads,
  not the TA command.  Needs the trace.

* **Whether the state-copy USSE task runs at all** — §0b step 1.  The marker that
  would answer it is built but **unvalidated** (trap 430): on this stack every
  client task class that could positively control it is downstream of the same
  stall.
* **Why the state-copy USSE task never emits to the MTE** — §0b's subject.  All
  client-side and config causes are excluded.
* **Why `do_ta`'s `cmd+0x14` → `0xa74` RMW does not land** (trap 429).  (Note:
  trap 429 was closed as *provenance* — `0x50000000` is a partition constant in
  the wrong field — but the idle/mid-hang `DMS_CTRL` now reads `0x08208200`, so
  the live RMW's landing is visible; what stays open is nothing.)
* **WHICH field supplies the fault's 4 MiB base and the 5-page length** — the
  session-84 subject.  The base is not a client surface/kick field (measured),
  not a `limm` literal in the µkernel (measured), and not a register the driver
  can read (no `status` word equals it).  Next: `BIF_FAULT`'s `SB` field and
  `BIF_CTRL`'s `MMU_BYPASS_*` bits (§0b (a)/(b)).
* **Whether `FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`) matters** — not implemented.
* **Whether the frame tool's two-kick layout matters** — not changed.
* **The intermittent DMM wedge / IRQ-147 storm** — measured on some boots, not
  others; the trigger is not identified.
* **`TE_PSG` (0x218) reads `0x01000000`** (b24 `ENABLE_CONTEXT_STATE_RESTORE`) —
  read live again this session.  The *value* is settled as the vendor's
  unconditional OR (`ta.asm:4346-4352`), so what a write/read-back would still
  settle is only whether the register accepts writes at all.
* **Why the client vertex pipe services nothing** — `USE0/1_SERV_VERTEX` EMPTY
  at idle, mid-hang and after (session 83).  Whether that counter is simply not
  a VDM-TA observable, or no vertex-pipe task ever runs, is not established; it
  is why the marker has no control.
* **The owed patch-series export** for the session-77…84 driver, µkernel and tool
  changes — **nothing is in a patch** (DECISIONS §110).  Session 84 added
  `tools/gen/{sgxgen.c,sgxgen.h}` (`map_extra_range`); session 83 added
  `tools/gen/mkusse.py` and `drm/tests/powervr_sgx_frame.c`.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 87 (absolute; Linux-era 81)

Workspace: this repository — a git checkout.  Map: docs/README.md.

READ FIRST, in this order: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this
file, especially **section 0d**: session 87 starts on report 284, off the bench),
ROADMAP.md item 7a (a4k then a4e), KNOWN-ISSUES.md §2 (traps 416-448) and
§3 (3.36), DEVELOPMENT.md §2/3/3a/4/5/7a, DECISIONS.md 112-133,
docs/reports/INDEX.md, **report 284** then report 283 AND 282,
docs/reference/sgx540-factsheet.md AND docs/reference/sgx540-ddk18-facts.md,
docs/captures/sgx540-first-render-2026-11-27.txt (the SESSION 86 sections AND all
session-81 through session-85 sections incl. CONTINUATION),
docs/contradictions/sgx540-cache-ctrl-breaks-dispatch.md,
docs/sessions/session-86.md, session-85.md, session-84.md, session-83.md,
session-82.md, session-81.md and session-80.md.

SESSION 87'S DIRECTION (operator, at the session-86 close): start by evaluating
two upstream stacks OFF THE BENCH, and report 284 is the survey done on them.

  (1) github.com/maemo-leste/sgx-ddk-um -- IS IT A BETTER STACK THAN THE CLOSED
      ONE?  NO: it is the same 1.17.4948957 UM we already run.  configure.ac pins
      that version and its AC_OUTPUT builds only Makefile, pvrsrvinit/Makefile and
      dbm/Makefile, so ti443x/usr/lib is still prebuilt blobs.  THE REAL FIND is
      dbm/dbm.c -- the source of the libdbm we shimmed with LD_PRELOAD.  It still
      does width=1; height=size; bpp=8 (report 271's 8x pitch waste, verbatim) and
      still hard-requires strcmp("omapdrm", ver->name).  So: patch the 8x at
      SOURCE and retire dbmfix.so + its exec wrapper + the repointed .desktop.

  (2) github.com/openpvrsgx-devgroup/linux_openpvrsgx branch
      letux/pvrsrvkm-1.8.869593 -- ANYTHING WE NEED?  YES, and it matters more.
      It is NOT a driver branch: it is a FULL LINUX KERNEL TREE carrying the DDK
      1.8.869593 kernel module as GPL-2 source at
      drivers/gpu/drm/pvrsgx/1.8.869593/eurasia_km/ -- the SAME build
      (PVRVERSION_BUILD 869593) as the evidence drop we have read since session 74,
      now buildable, INCLUDING services4/system/omap4/sysconfig.c, the OMAP4 glue
      our port hand-rolled.  It independently confirms the OCP interrupt gate we
      measured in session 76 (IRQSTATUS_2 then IRQENABLE_SET_2 bit 0) and carries
      SYS_SGX_PDS_TIMER_FREQ / SYS_SGX_CLOCK_SPEED, which is trap 395's question.
      DO NOT OVER-READ IT (inference): it is still a CLOSED-MICROKERNEL design
      needing the matching 1.8 UM -- a candidate to replace our closed PAIR with a
      source-buildable pair, NOT a route to the open stack chosen in session 85.

  FIVE HOST-SIDE TASKS, CHEAPEST FIRST, ALL BOOT-FREE (report 284 section 3):
   (a) fetch dbm/, build against our libdrm/GBM, decide whether it replaces
       dbmfix.so; patch the width=1/bpp=8 creation at source if upstream has not
       (it has not, on master);
   (b) read SYS_SGX_PDS_TIMER_FREQ and SYS_SGX_CLOCK_SPEED, settle trap 395 from
       primary source;
   (c) CHECK WHETHER drivers/gpu/drm/pvrsgx/1.8.869593/ CARRIES THE MICROKERNEL
       BUILD -- if the ukernel builds as part of that driver, that is a materially
       different proposition from "our own ukernel, hand-written" and changes the
       whole plan.  This is the highest-information item of the five;
   (d) compare its SGX540/OMAP4430 Kconfig and DT binding against
       kernel/source/omap4-winchester.dts and pvrsgx_of.c;
   (e) only if we keep the closed UM: diff maemo's ti443x/usr/lib against our
       pvrports set (glibc vs musl matters -- our root is musl and leans on
       gcompat).

  Do NOT conclude either repo is "better" before (a)-(d).

WHERE IT STANDS: Linux 7.3.3 on hd3 (Nura).  region 0 0x02C1DDC2 (no flash),
region 1 20a5edd3..., hd3 5d3eac8f grown to 62.5 G, BOOTCTR_FCTRY 0x31.
card1/renderD129 = powervr_sgx running the open microkernel kick18ccb
(d4087521); module 96368b07 (per-core DMS_CTRL + fault diagnostics).  wlan0 down
(the resets took it down), usb0 up, desktop LLVMPIPE -- measured.  Do NOT
conclude "on the SGX" from /proc/PID/map_files -- ask GL (DECISIONS 119).

THE RENDER STALL: the VDM waits for the MTE state EMIT (MTE_EMIT b17), and the
state-copy USSE task never emits.  THE CLIENT IS PROVEN (session 82): the DDK's
own 540 capture (43040e00 0e022403) is byte-identical to our clear record, our
emit.t1 equals the vendor's BuildEMITMTE, the kernel builds the same TA command,
and the upstream frame tool renders on CE5310.  Excluded BY MEASUREMENT: the
record fields (416/425), the PDS address (427), the state-copy DOUTD, the USE
pipe (0/1/all), USE_CTRL and EDM-32 (426/428), LASTKICK (420), IDXFIFO (419),
and the state-copy PROGRAM BODY including the vendor's own 540-compiled form
(446).

SESSION 86 RESULT: "TASK ADMISSION" IS DISSOLVED AND THE WALL IS A REGISTER
FACT.  No ukernel -- ours or the vendor's -- dispatches the state-copy task, so
the session-85 prescription had NO SITE to instrument: our image writes
VDM_CTRL_STREAM_BASE (0x238), pulses VDM_START (0x200), then `lapc`, and never
reads the stream base back (grep 'ldr #142' = 0 hits); the vendor's KickTA writes
the same two registers UNCONDITIONALLY (ta.asm:3450, :4630; the guarded copies
are inside SGX_FEATURE_VDM_CONTEXT_SWITCH, which this core does not define); the
DDK spec says USSE execution "is triggered by the SGX PDS hardware component"
(Microkernel.Overview.1.1.5 §5); the clone's own docs/PDS.md agrees.  The
hardware's own status register answers instead: EUR_CR_VDM_WAIT_FOR_KICK (0x0348)
STATUS b0 = "the VDM has finished the control stream and idled".  MEASURED, four
clean boots, module 27d6fedf: idle 1; the stalling frame 0 at every sample
through the full 2 s, TWICE; SGXGEN_NO_STATE 1 throughout; and
SGXGEN_STATE_NO_MTEEMIT going 1 -> 0 (TE awake, 0x001800f8) -> 1 in one tight
0.15 s run -- the instrument's own positive control on this silicon.  So the VDM
NEVER LEAVES THE CONTROL STREAM in a stalling frame and MTE_EMIT b17 is what
holds it there: session 82's inference, now a register fact.  TWO NEGATIVES, same
build: PDS_PC_BASE (0x0b2c) is NOT a live PC (constant 0x00200e50 across 8 tight
idle samples while USE0_SERV_EVENT climbed 0x1040f -> 0x1043a), and USE2/USE3
service counters (0x0b88..0x0b9c) are EMPTY -- no vertex-pipe task is serviced on
any of the four pipes.  Trap 447; DECISIONS 132; module reverted to 96368b07 and
proven (instrument kept on the unit as powervr_sgx.ko.s86vdmwait).

SESSION 85 RESULT (context): THE ctlblk STORE OFFSET IS SETTLED, THE TRACE ZEROS
ARE EXPLAINED, AND THE INSTRUMENT IS RECOVERED.  `st.a.d r17, #N` is word N
(0-based) -- measured directly (control 0x37=22222222, #0x3e=12345678,
do_ta #0x3d=5a5a5a5a, neighbours 0), matching the emulator's [moe] model;
ISA.md:1484's 1-based rule is the non-moe repeated form -- do NOT write #(W-1).
Session 84's six zeros were a READ-TIMING error: fw_start(first=false) memsets
the fw data arena (pvrsgx_fw.c:766), so the reset that ends every render WIPES
the control block -- the do_ta stamp survives the hang (gen 0) and is gone after
the reset (gen 1), while event-entry stamps re-land on the init pass.  READ A
ctlblk INSTRUMENT MID-HANG, before the reset.  Read that way, UK_ADDRLOG
UK_ADDRLOG_REG=0x21c gives 0x3d=0x21c, 0x3e=0x0c805000 = the live cmd[0x258] --
the instrument works.  Trap 443; DECISIONS 129; capture "SESSION 85".

SESSION 84 RESULT (context): THE PAGE FAULT'S WRITER IS BOUNDED AND IS NOT A
CLIENT FIELD.  It writes [0x401000, 0x406000) -- 5 pages, 20 KiB, at
general-heap base (0x1000) + 4 MiB -- sequentially forward; 4/8/16 KiB coverage
lands the fault at the range TOP and 24 KiB clears it (reverting the job to
"job timed out ... events 0x20000000/0x00000010").  It is INVARIANT to surface
64x64/256x256/512x512, to -k 1/-k 2, and to NO_PRIM/NO_DRAW -- so pages,
tail_pointers_size, mt_bytes, MTRegionArraySize, region sizes and strides are
RULED OUT as the base.  SGXGEN_NO_STATE alone moves the write to 0x0dc00000 =
PDS_EXEC_BASE exactly.  Trap 433.  THE WALK IS STRUCTURALLY SOUND (valid PDE,
empty PTE; trap 435).  THE INSTRUMENT HAD TO BE FIXED FIRST and it cost no
boot: session 83's SGXGEN_MAP_AT/MAP_SIZE RELOCATED the tool's own general
allocations instead of adding coverage (found with `-n 0`), which also means
session 83's second fault (0x1f000, requestor 0x0002) does not reproduce -- it
was the unmapped baseline ring, not a second writer.

WORK NEXT (HANDOFF section 0b).  "Task admission" is DISSOLVED: no ukernel
dispatches the state-copy task, so the session-85 prescription had NO SITE --
do NOT build it.  The hardware's own register answered instead:
VDM_WAIT_FOR_KICK (0x0348) b0 = "the VDM finished the control stream and idled"
reads 1 at idle, 0 through the whole stalling frame (twice), 1 under NO_STATE,
and goes 1 -> 0 -> 1 in NO_MTEEMIT.  So the VDM NEVER LEAVES THE STREAM and
MTE_EMIT b17 is what holds it there -- a register fact, not an inference.

SO THE NEXT STEP IS NOT another register probe.  The first-follow-up reads were
both taken this session: VDM_WAIT_FOR_KICK answered the admission question
(above), and VDM_CONTEXT_STORE_STATE0/1 (0x340/0x344) are EXCLUDED -- zero in
idle, baseline and NO_STATE, so inert on this core (trap 448).  The two-kick A/B
also ran: -k 1 puts the MTE clock ASLEEP (CLKGATESTATUS 0x001800e0, bit 4 clear)
against the baseline's 0x001800f0, reproducible, same timeout either way.  That
is a QUESTION, not a mechanism -- the MTE-awake baseline still stalls, so the
correlation runs against the causal direction.  Do not build on it.

TWO WAYS FORWARD, operator's choice:
 (a) ONE focused session to EXPLAIN the MTE-clock dependency: with -k 1 the MTE
     is unclocked and the VDM still waits, which is not what the emit-ack story
     predicts.  Cheap probes: read MTE_CTRL 0x23c across both arms, and check
     whether the MTE gates off because nothing requested it (i.e. the VDM never
     issued the emit boundary in the -k 1 stream, which carries scene+terminate
     in ONE stream).
 (b) STOP probing registers and PRICE THE LAUNCH-STUB REWRITE.  DECISIONS 118
     names it as the largest remaining structural difference: the vendor launches
     with three PDS programs ending in `emitpds.tasks.taske`
     (sgx_init.use.asm.preproc:4622,4643); ours is a driver-side init plus one
     `kick`.  Now that the PDS hardware is proven to be the dispatcher (447),
     this is the most plausible mechanism left -- and it is a µkernel rewrite,
     not a one-boot test.  Scope it before committing a session.

SETTLED BY MEASUREMENT THIS SESSION, do not re-run: the ukernel admission
instrument (no site, 447); PDS_PC_BASE/USE2/USE3 (inert/EMPTY, 447);
VDM_CONTEXT_STORE_STATE0/1 (inert, 448); reading -k 1 as "the VDM finishes"
(two sampling flaws, 448 -- the VDM stays in the stream in both arms).

CARRIED FORWARD from the earlier sessions, they change how to measure: the page
fault ENDS the job in ~0.07 s and MASKS the 2 s wall (clear it before any
mid-hang sample); with the fault cleared the writer deposits NO data -- 16384
dwords all untouched -- directional (a page-table walk) but NOT evidence (trap
430).  Do NOT re-run the size sweep, the invariance tests, the VDM-ring doubt,
the SB build, covering 0x1000 alone, the offset experiment (settled, trap 443),
the VEND540 program (excluded, trap 446), the ukernel admission instrument
(no site, trap 447), or reading a ctlblk instrument after a render (the reset
wipes it).
Every measurement set starts from a FRESH boot (resets 0): a swept GPU returns
empty messages.  Time every failure with /proc/uptime -- BusyBox date has no %N,
and "0 ms" for everything is the tell.

SETTLED EARLIER -- do not re-open: TA_CTL's provenance (trap 431), TE_STATE=0,
TE_PSG b24, the 0x618 page-table base, the 0x234 OTPM base.  Do NOT read a marker
zero as evidence (trap 430): the client-side marker is still unvalidated.  But a
CTLBLK instrument IS validated now (trap 443) -- read it mid-hang -- and so is
the VDM_WAIT_FOR_KICK read (trap 447, with its 1 -> 0 -> 1 control on this
silicon).

READ THE DDK DROP, IT IS ALL EVIDENCE (DECISIONS 118).  DECISIONS 115 stands: the
microkernel we RUN is ours; the vendor binary is evidence, never a deployment
target.

THE METHOD THAT WORKED: read the driver's status node MID-HANG (background the
tool, sample at ~0.5/1.4 s) and follow CLKGATESTATUS/DMS_CTRL/USE_CTRL; advance
one VARIABLE per boot; match the DDK capture/encoder before probing the uKERNEL.
AND (session 83): a GPU-side instrument needs a positive control of the SAME task
class and pipe -- on this stack none exists in a stalling frame (trap 430).
AND (session 84): an instrument that changes the LAYOUT it probes is not an
instrument (trap 433/DECISIONS 125) -- prove a layout knob with `-n 0` before
spending a boot, and try to MOVE a measured size with the client before matching
it against a field.

TRAPS THAT STILL APPLY: a uAPI "pass" is only evidence once the fence is
understood (388); "consumed" after a reset equals "issued" (389); dmesg's "open
microkernel <build>" is the only truth about which firmware ran (390) --
/var/log/dmesg survives when the ring wraps; hd3 has no scp/sftp-server -- push
with cat FILE | tools/pbssh.sh 'cat > /path' and md5sum first (391), chmod +x
after; /dev/mem cannot reach the GPU (384); edm_init=1 is required (385); a
module change costs a reboot; never unbind pvrsrvkm live (383); GPU resets take
wlan0 down; parse every ctlblk dump BY WORD INDEX; one word, one instrument
(422); do not build an argument on EVENT_STATUS2 (417); a render can storm IRQ
147 and wedge the DMM/TILER, INTERMITTENTLY (423/424); the SGX545 init offsets
are NOT the 540's (428); a GPU marker's zero needs a same-pipe control (430); a
knob that relocates is not a knob that covers (433); a GPU reset MEMSETS the
control block, so read a ctlblk instrument MID-HANG (443); a dispatch the
architecture attributes to HARDWARE has no ukernel site to instrument -- find the
hardware's own status register (447, DECISIONS 132); a status register is a trace
only if it CHANGES between two arms whose behaviour differs (448) -- and sample
only once the job is provably in flight, stamped against dmesg, or you read the
pre-submit idle window (448).

BENCH: region 0 0x02C1DDC2; region 1 20a5edd3...; hd3 live /dev/loop0 ext4 rw;
BOOTCTR 0x25; nproc 2, PID 1 affinity 0,1; battery Full; panel
bl_power 0, dpms On; usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh works; if
it times out check the cable, the host VPN (trap 341) and ufw (trap 342) first).
wlan0 is DOWN at the session-86 close (the GPU resets took it down).
iw is NOT installed.  Firmware kick18ccb (d4087521), .working = kick10
(3fbbd11b); module 96368b07 (per-core DMS_CTRL + fault diagnostics), reverts
.pre-dms540 (92e14ad4), .pre-reqlog (91729a08), .pre-pdlog (21833840),
.pre-reqbase (2c191e1a).  Also on the unit: TWO session-86 INSTRUMENT modules --
powervr_sgx.ko.s86vdmwait (27d6fedf: VDM_WAIT_FOR_KICK 0x0348, PDS_PC_BASE,
USE2/USE3) and powervr_sgx.ko.s86ctx (604b1c5b: adds VDM_CTX_STORE_STATUS/
STATE0/STATE1); pre-session copies .pre-s86/.pre-s86b = 96368b07 -- and
instrument firmware
sgx540_ukernel.bin.{storeprobe,storeprobe3,storeprobe4,a21,stage85,ccb85}
(session 85: the store-offset probe, the recovered ADDRLOG trace, the stage and
CCBTRACE builds).  Client tool /tmp/frame-vend540 (eed54ce1, SGXGEN_STATE_VEND540
-- excluded, do not re-run).  Tools: /tmp/frame-cover (756ffd30, coverage + READBACK + pre-fill
flush -- use this one), /tmp/frame-mapto2 (f6b5c81a, the COVERAGE map only), /tmp/frame-vdm8k (56a55161, the VDM-ring negative),
/tmp/powervr_sgx_frame (1177fafd), .loc (68bc15af, production default +
SGXGEN_* knobs), .s83 (3da50fab, the marker build), .doutd (d285cd17),
.pipe (c7ef9997), .relpds (ebf463f3), .vend (a0d48593, wrong form -- do not
cite).  /tmp/frame-mapto (775889e7, session 83) RELOCATES the tool's own rings --
do not cite its layouts.  The clone's tools/gen/usse_progs.h is production PLUS
the four added marker programs.  Full recipe: HANDOFF section 3.

Kernel printk goes to the panel; use reboot -f; ask the operator for visual
checks; do not screenshot; do not restart tinydm (353) or kill Kumo (367).  An
agent never writes RPMB; NVRAM read-only.  Revert experiments and prove the
revert; look up every external fact; do not call sync (300); /tmp is on the ext4
(354).  There is NO RAM-boot path.

SAFETY: read SAFETY.md first.  One variable per boot.  Flash region 0 only when
only it changed; both regions in one bootrom session only when both changed.
Start the flasher, then reset with reboot -f; the bootrom holds ~20 s.

UPDATE THE DOCS as you go and commit: STATE.md, HANDOFF.md, ROADMAP.md,
KNOWN-ISSUES.md, DECISIONS.md and the session note.  WRAP-UP: only the operator
decides when the session stops; then record the bench state, write the session
note, update the canonical docs, verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything
important.
```
