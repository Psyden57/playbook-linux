# Session 86 (absolute) — "task admission" dissolved: no µkernel dispatches the state-copy task, and the wall becomes a register fact

> Numbering: absolute `86` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 80**
> (`absolute = Linux-era + 6`).  Continues session 85 (the ctlblk store offset is
> settled, the trace zeros explained, the instrument recovered, and the wall
> narrowed to "task admission").

Date / span: 2026-11-28.

Unit state at the end: **Linux 7.3.3 "Nura edge"** on hd3, not TabletOS.
Region 0 `0x02C1DDC2` (unchanged; no flash this session); region 1
`20a5edd3…`; hd3 `/dev/loop0` ext4 rw (989.9 M used, 53.2 G free);
`BOOTCTR_FCTRY 0x31` at the final boot (`0x31 >= threshold 0x1e, no write`);
firmware **`kick18ccb`** (`d4087521…`, never changed this session); module
**reverted to `96368b07…`** and proven (the instrument build `27d6fedf…` is kept
on the unit as `powervr_sgx.ko.s86vdmwait`); `wlan0` **down** (the GPU resets took
it down), `usb0` `169.254.0.1/16` up; `nproc` 2, PID 1 affinity `0-1`; battery
`Full` 100 %, 4.150 V; panel `bl_power` 0; desktop llvmpipe.

## Goal of this session

HANDOFF-86 §0b: build a µkernel instrument that records **USE-task admission** —
"a store at the moment the µkernel issues the task start for a state record" —
and read it mid-hang, to answer whether the VDM's state record ever gets its USE
(vertex-pipe) task admitted.  That question was what sessions 84/85 had narrowed
the render wall to, after the client stream, the record fields, the program body
and every config cause were excluded by measurement.

## Confirmed (measured, read in a file, or seen on the bench)

**The prescribed instrument has no site, and that was settled before a boot.**
Four independent sources agree that no µkernel dispatches the state-copy task:

* **Our image kicks and returns.**  `/tmp/k18k.bin` — rebuilt from `kick18ccb`'s
  recipe and **byte-identical to the deployed image** (`d4087521…`, before any
  measurement) — writes `EUR_CR_VDM_CTRL_STREAM_BASE` (0x238) from `TA_TE`'s
  `cmd+0x250` (instr 937), pulses `EUR_CR_VDM_START` (0x200, instr 1095), and the
  **next instruction is `lapc`**.  `grep 'ldr #142'` over the whole disassembly
  returns **0 hits**, so the image never reads the stream base back and cannot
  walk the stream.  [disassembly of the rebuilt image]
* **The vendor µkernel does the same.**  `ta.asm`'s `KickTA` writes the stream
  base at `:3450` and pulses `VDM_START` at `:4630`, **both unconditional**; the
  guarded copies (`:939`, `:3129`) sit inside
  `SGX_FEATURE_VDM_CONTEXT_SWITCH && FIX_HW_BRN_31425`, and the SGX540's own
  feature block (`sgxfeaturedefs.h:234-271`) defines neither.  Grepping
  `ta.asm`/`3d.asm`/`eventhandler.*`/`sgx_utils.asm` for
  `TAPDSSTATE_{MTE_EMIT,SD,USEPIPE,PARTITIONS}` finds only `cmplxstaterestore.asm`
  (a `pa3` write, a different thing) and `sgx_init.use.asm` (PDS SB fields on
  another register).  [vendor source, preprocessor guards resolved by script]
* **The spec says so outright.**  `SGX Services Microkernel.Overview.1.1.5` §5:
  "Execution of the USSE micro-code is **triggered by the SGX PDS hardware
  component** that schedules tasks on the USSE in response to incoming software
  and hardware events."  [`pdftotext -layout`, the same extraction the project
  already uses]
* **The clone's own docs agree** — `docs/PDS.md` and `docs/STATE.md` describe the
  state-emit programs as USSE `emit` programs the PDS runs.

So an "admission counter" would have been a store at a site that does not exist:
trap 430's cost with no possibility of a nonzero reading.  **Not built.**  (Sent
to the operator as a stop-and-check before spending anything; the direction was
to take the hardware's own register instead, all three families in one build.)

**The instrument that does exist: `EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) STATUS b0.**
Named in `sgx540defs.h:1150` (and in the 530/535/545 headers), read by the
vendor's own per-core debug dump (`eurasia_km/…/sgxinit.c:1073`, the non-MP
block), and polled by the vendor as **"Wait for VDM to go idle"**
(`ta.asm:3134-3148`: `and.testz p0, r4, #EUR_CR_VDM_WAIT_FOR_KICK_STATUS_MASK` /
`p0 ba KTA_VDMWaitForMasterKick`, i.e. exit when it reads 1).  So b0 = 1 means the
VDM has finished the control stream and idled; b0 = 0 means it is still inside it.

**The measurement, and the instrument's own positive control.**  Module
`27d6fedf…` adds the register (plus `PDS_PC_BASE` and the USE2/USE3 counters) to
the `status` node through per-core fields.  Every measurement set started from a
fresh boot (`resets 0`):

| configuration | b0 | `CLKGATESTATUS` |
|---|---|---|
| idle, fresh boot | **1** | `0x001000a0` |
| baseline render, t=0.4/0.8/1.2/1.6 s (boot A) | **0** | `0x001800f0` |
| baseline render, same samples (boot B, independent) | **0** | `0x001800f0` |
| baseline, after the driver's reset | 1 | `0x001000a0` |
| `SGXGEN_NO_STATE` (stream completes, TE wakes) | **1** throughout | `0x001000a0` |
| `SGXGEN_STATE_NO_MTEEMIT`, samples 1-2 | 1 | `0x001000a0` |
| … samples 3-13 | **0** | **`0x001800f8` (TE AWAKE)** |
| … sample 14+ | **1** | `0x001000a0` |

The last three rows are the **positive control on this silicon**: the bit goes
`1 → 0 → 1` in real time as the stream starts and finishes, with the TE awake in
between.  The semantics are therefore measured here, not inferred from a vendor
loop this core does not compile.  **So the VDM never leaves the control stream in
a stalling frame (b0 = 0 at every sample through the full 2 s, twice), and
clearing `MTE_EMIT` b17 is what lets it leave** — session 82's inference is now a
register fact.

**`PDS_PC_BASE` (0x0b2c) is not a live program counter on this core, and that is a
real negative.**  Eight tight idle samples read a constant `0x00200e50` while
`USE0_SERV_EVENT` climbed `0x0001040f → 0x0001043a` — the PDS is provably running
tasks at ~40/s while this word does not move.  Mid-hang it is a constant
`0x00a0048c` at t=0.4/0.8/1.2/1.6 s.  It changes only between phases, so it is a
configured value, not a PC.  (Our own `D3_RD` writes it from `rd+0x8c`, and
`do_3d` never runs in a stalling frame, so its mid-hang value is whatever
init/last-3D left.)

**USE2/USE3 service counters are EMPTY — the operator's third hypothesis is
excluded.**  This core has `SGX_FEATURE_NUM_USE_PIPES (4)`, and the dump had only
ever read pipes 0 and 1, so "the state task ran on a pipe we never watched" was
worth the read.  All six (0x0b88..0x0b9c) read `0x00010000` (EMPTY) at idle and
through the hang, every sample.  No vertex-pipe task is serviced on any of the
four pipes.  (It does not contradict trap 430: the same counters read EMPTY under
`NO_STATE`, where the TE wakes.)

**The per-core discipline held.**  `0x0b2c` is `EUR_CR_USE_FILTER2_EXTRA` on the
SGX545 — a different register — so `pds_pc_base` is a per-core field that is 0 on
the 545 and the dump skips it there (trap 369's unnamed-register rule applied to a
shared dump).  `vdm_wait_for_kick` is 0x0348 on both.  Assertions for both were
added to `core_test_sgx540` (including "the SGX545's `pds_pc_base` is 0"), though
**the KUnit suite itself was not run this session** — no KUnit-enabled kernel tree
exists in `local/` and this session did not create one; the change is additive to
a struct and validated by a clean module build.

## Inferred (reasoning from evidence, not directly measured)

* **The stall is on the VDM's side of the control stream.**  b0 = 0 throughout the
  hang while b0 = 1 for idle and for a stream that completes.  Strength: strong
  (a validated instrument, two independent baseline boots, and a real-time
  transition as its control).
* **`MTE_EMIT` b17 is the field that holds the VDM in the stream.**  One variable
  (clearing b17 alone) flips b0 to 1 with the TE awake at the same sample.
  Strength: strong for the correlation; the mechanism (why b17 in that record
  parks the VDM) is not established.
* **"Task admission" is not a separate observable.**  If the VDM decodes the
  record and the PDS dispatches the task, then "was the task admitted" and "did
  the VDM return from the stream" are the same question seen two ways, and only
  the second is host-visible.  Strength: medium-strong (follows from the
  architecture, and consistent with every measurement).

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Build a µkernel instrument of task admission."**  HANDOFF-86 §0b's premise,
  and it was mine (session 85's note).  There is no site: the µkernel programs the
  stream base and pulses `VDM_START`, and the hardware decodes the records.  Cost
  this session: nothing but reading, because it was checked statically first.
* **"`PDS_PC_BASE` will show where the PDS program is parked."**  It is a
  configured value, not a PC — proven by sampling it against a counter that
  provably moves (`USE0_SERV_EVENT`).  Had I read a plausible constant as "the PDS
  is parked here", it would have been a confident wrong answer.
* **"The state task may have run on USE2/USE3, which we never read."**  A good
  hypothesis, cheaply excluded: all six EMPTY.
* **"b0 = 1 means the render works."**  It does not.  The `NO_MTEEMIT` run idles
  the VDM and still times out, `0/1 frames right`.  A b0 = 1 reading would be easy
  to over-report as progress; it is progress in *diagnosis* only.
* **A first `NO_STATE` control was taken at `resets 1`** (degraded) and finished
  inside the first sampling interval, so it was discarded and redone on a fresh
  boot — the trap-423/424 class, and the project's own rule that every
  measurement set starts from `resets 0`.

## Unknown / open questions

* **Which record is the VDM parked in?**  The next cheap read is
  `VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344), which carry a state record's own
  `BASEADDR`/`SD`/`USEPIPE`/`PARTITIONS`/`SEC_EXEC`/`MTE_EMIT`/`DATASIZE` fields.
  **Caution:** the vendor touches them only inside `SGX_FEATURE_VDM_CONTEXT_SWITCH`,
  which this core does not define, so their meaning on a non-CS core is unproven —
  a plausible value there is a hypothesis, not a result.
* **Why `MTE_EMIT` b17 parks the VDM.**  The field makes the VDM wait for an emit
  from the state-copy task; what the VDM is actually waiting *on* (a PDS task
  completion, a specific bit) is still not established.
* **`FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`)** stays unimplemented.  This session
  found that on a non-MP core `IDLETA` is used only by
  `LOAD3DCONTEXT`/`STORE3DCONTEXT`/`STORETACONTEXT`, all inside context-switch
  blocks, so its relevance to this stall is itself unproven — worth knowing before
  spending a session on it.
* Unchanged: the frame tool's two-kick layout; the owed patch-series export
  (DECISIONS §110 — the session-86 driver change is **not** in a patch); the page
  fault's writer.

## Superseded / uncertain

* **Trap 446 / DECISIONS §131's "the remaining class is the task's ADMISSION to
  the USE pipe"** — the concept dissolves (trap 447): there is no separate
  admission step observable from the host.  §131's *measurement* (the vendor's
  compiled 540 program also stalls) stands unchanged.
* **HANDOFF-86 §0b's prescription** — withdrawn as misposited; the corrected text
  is in HANDOFF-87 §0b and the paste-ready prompt.
* **"`USE0/1_SERV_VERTEX` reading EMPTY means no vertex task runs"** — still not
  evidence either way (trap 430), but session 86 extends the negative: USE2/USE3
  are EMPTY too, so it is not the two-pipe blind spot either.

## Artefacts produced

* **Driver** (`local/work/powervr_sgx`, uncommitted, not in a patch — §110):
  `pvrsgx_dump.c` (the three new register families, with the reasoning and the
  `PDS_PC_BASE` caveat inline), `pvrsgx_core.h` (`pds_pc_base`,
  `vdm_wait_for_kick` with trap 369 cited), `pvrsgx_core.c` (both tables),
  `tests/pvrsgx_core_test.c` (the assertions, including the 545-is-zero one).
  Module **`27d6fedf…`**, kept on the unit as `powervr_sgx.ko.s86vdmwait`; the
  live module reverted to **`96368b07…`** and proven; `.pre-s86` = `96368b07…`.
* **Docs**: trap **447** and **448**, DECISIONS **§132** and **§133**, the
  capture's "SESSION 86" section and its continuation, ROADMAP a4k,
  STATE/HANDOFF updates, this note.
* **No firmware change, no media write, no flash, no RPMB write.**  Five boots
  spent (one deploy + four measurement), all clean.

## Continuation (same session) — the context-store registers are inert, and `-k 1` starves the MTE clock

After the first write-up, the two follow-ups the session had queued: read
`VDM_CONTEXT_STORE_STATE0/1` and fold in the two-kick A/B.  Seven more boots
(each measurement arm from `resets 0`).

**`VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344) are inert on this core — but the A/B
is what proves it.**  These carry a state record's own
`BASEADDR`/`SD`/`USEPIPE`/`MTE_EMIT`/`DATASIZE`, so they looked like the right
read for "which record is the VDM parked in".  Measured with the fault cleared
(full 2 s window), mid-hang:

| configuration | `STATUS` 0x33c | `STATE0` 0x340 | `STATE1` 0x344 |
|---|---|---|---|
| idle | 0 | 0 | 0 |
| baseline, 0.5 s and 1.2 s | 0 | 0 | 0 |
| **`NO_STATE`** (stream completes, VDM idles, TE wakes) | 0 | 0 | 0 |

Zero in every configuration **including the one where the stream completes**, so
these are static/inert here, not a per-record trace — and the vendor only writes
them inside `SGX_FEATURE_VDM_CONTEXT_SWITCH`, which this core does not define.
The read path was controlled in the same dump (`TE_SCREEN 0xf007`,
`MTE_CTRL 0xa2` read correctly beside the three zeros), so the zeros are real
rather than a failed read.  **Line closed.**

**`-k 1` puts the MTE clock asleep — reproducible, and a state no earlier session
recorded.**  Every session since 79 has treated `CLKGATESTATUS 0x001800f0` as
*the* mid-hang signature.  Timestamped on-device series (0.1 s, `/proc/uptime`),
two independent clean boots per arm:

| arm | in-flight `CLKGATESTATUS` | units awake |
|---|---|---|
| `-k 2` (baseline) | `0x001800f0` | MTE, DPM, VDM, PDS0, IDXFIFO, b20 |
| `-k 1` | **`0x001800e0`** | the same set **without MTE** |

`0xf0 ^ 0xe0 = 0x10` = bit 4, the MTE clock.  TE (b3) is asleep in both; the VDM
stays in the stream (b0 = 0 throughout) in both; both end `job timed out (…
events 0x20000000/0x00000010)`, `0/1 frames right`.  So it is a difference in
*which units are clocked*, not in the outcome.

**It is a question, not a mechanism, and the direction is what says so.**  The
tempting story — "the VDM waits on an MTE acknowledge and an unclocked MTE cannot
give one" — predicts the *other* arm should work; the baseline has the MTE awake
and still stalls.  So the correlation cannot be causal as stated.  Recorded as a
new, unexplained state on the same wall.

**Two method flaws of mine, both caught by a check rather than by luck:**
* Fixed-interval sampling that starts before the frame tool has submitted (it
  needs ~2 s of setup) misses the job window entirely.  A run sampled at
  t≈2.0-4.0 s read all-idle and very nearly produced "the VDM finishes under
  `-k 1`".  The fix: sample only once the VDM is provably not idle, and stamp
  each sample against the dmesg timeout for that run.
* One `-k 1` run was taken **without** `SGXGEN_MAP_AT`/`MAP_SIZE`, so it
  page-faulted and ended in 0.07 s (trap 434); every sample then read post-reset
  values.  The fault must be cleared for any mid-hang sample.

**Artefacts (continuation).**  Module `604b1c5b…` (adds
`VDM_CTX_STORE_STATUS/STATE0/STATE1`), kept on the unit as
`powervr_sgx.ko.s86ctx`; live module reverted to `96368b07…` and proven
(`.pre-s86b` = `96368b07…`).  Trap 448; DECISIONS §133.  `BOOTCTR_FCTRY 0x25` at
the close.  No flash, no media write, no firmware change.

## Second continuation — two upstream artefacts checked (report 284, REVISED after the operator challenged it)

At the close the operator asked two questions about public repositories, and
directed session 87 to start on them.  **Host-side only: nothing built, deployed or
booted.**  **The first version of this report was wrong on both findings and the
operator caught both; this section records the corrected, byte-verified position.**

**1. `openpvrsgx` `letux/pvrsrvkm-1.8.869593` ships NOTHING we do not already
have.**  The first version presented its `services4/system/omap4/sysconfig.c` as the
OMAP4 glue "our port had to hand-roll".  Our own
`/home/psyden/Pdrive/GFX_Linux_DDK-master` reads `PVRVERSION_BUILD 869593` /
`"… sgxddk 18 1.8@869593"` — *the same build as the branch name* — and a git-blob
SHA-1 comparison over all 201 blobs in its `eurasia_km` gives **199 identical, 0
differing, 2 missing**.  The two missing are `Makefile` and `build_KM.sh`, and our
`Makefile` (in the 1.17 tree) is the **newer superset** of theirs.  `sysconfig.c`
hashes `25eb83a3cf8c3eabc8feaecaf4b8e05f` on both sides — so the "glue" and the
claimed "independent corroboration" of our session-76 OCP gate were our own file
quoted back.  `SYS_SGX_PDS_TIMER_FREQ (1000)` is local in `sysconfig.h`.  The branch
has **no `eurasia/` tree**, so it builds no microkernel; its prebuilt `ukernel.bin`
is the vendor one already excluded by trap 399.

**2. pvrports' TODO "use latest pvr blobs" does not mean they run 1.8.**
`non-free/sgx-ddk-um/APKBUILD` is `pkgver=1.17.4948957` on `master`
(`_commit=94ea3944`) and `edge` (`_commit=c7dbb0a0`), and DECISIONS §77 records that
we deploy **exactly the `edge` source** (`MightyM17/sgx-ddk-um c7dbb0a0…`,
`ti443x`).  The TODO means **1.17 is the practical ceiling for the closed UM** and
newer blobs need `gcompat`-class shims (the §78 problem) — **not** that pvrports run
1.8.  **There is no newer-blob stack to adopt**, which is a stronger fact than the
first version asserted.

**The one find that survives: `maemo-leste/sgx-ddk-um`'s `dbm/` is source we do
not have** — the proprietary `libdbm` we could only fix through `LD_PRELOAD`
(report 271), and it still carries `width = 1; height = size; bpp = 8`, i.e. the 8×
pitch waste.  Patch at source, retire `dbmfix.so`.

**Failure mode, recorded.**  Third instance in two sessions of the same error class
— a plausible datum reported confidently without a control (report 283's
`PDS_PC_BASE`, session 86's `VDM_CONTEXT_STORE_STATE` zeros, now an in-repo file
reported as a remote discovery).  The control cost one `md5sum`.

**Artefacts.**  Report 284 (revised); DECISIONS §134 (rewritten in place with the
two rules); ROADMAP 7a's three sub-items; STATE/HANDOFF §0d and the paste-ready
prompt.  No bench, no build, no deploy.
