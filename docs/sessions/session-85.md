# Session 85 (absolute) — the ctlblk store offset is settled (`#N` is word N), a GPU reset is what wiped the trace, the instrument is recovered — and the render wall is re-confirmed and narrowed to task ADMISSION

> Numbering: absolute `85` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 79**
> (`absolute = Linux-era + 6`).  Continues session 84 (the write fault is
> bounded and structurally sound and is not a client field; the ctlblk trace
> was built but read zero six times).

Date / span: 2026-11-28 (UTC; the session began late on 2026-11-27 local).

Unit state at the end: **Linux 7.3.3 "Nura edge"** on hd3, not TabletOS.
Region 0 `0x02C1DDC2` (unchanged; no flash this session); region 1
`20a5edd3…`; hd3 `/dev/loop0` ext4 rw (56.5 G, 985.9 M used, 53.2 G free);
`BOOTCTR_FCTRY 0x21` at the final boot (`0x21 >= threshold 0x1e, no write`);
firmware **`kick18ccb`** (`d4087521…`, reverted and proven); module
**`96368b07…`** (unchanged); `wlan0` up (`192.168.0.232/24`), `usb0`
`169.254.0.1/16` up, dropbear running; `nproc` 2, PID 1 affinity `0-1`;
battery `Full` 100 %, 4.151 V; panel `bl_power` 0; desktop llvmpipe.

## Goal of this session

HANDOFF-84 §0b's TWELFTH PART: before any further µkernel work, settle whether
`st.a.d r17, #N` addresses control-block word N or word N+1 — the contradiction
(`ISA.md:1484` says 1-based; the working TICKLOG site says 0-based) that was
blocking every ctlblk-store instrument.  The prescribed experiment: copy the
proven TICKLOG store verbatim to a different word, add a store of `0x12345678`,
read words `0x37`/`0x3d`/`0x3e`/`0x3f` by index.

Mid-session the operator set the standing goal — **desktop and apps rendering on
the GPU** — and chose the **open `powervr_sgx` stack** over re-enabling the
closed one, on compatibility grounds: the closed 2014 DDK runs Amber-era Mesa
and needs catacomb and apps patched per device, whereas an open stack does not
and leaves room to improve performance.  The rest of the session therefore
confirmed the render wall and excluded the last program-content suspect.

## Confirmed (measured, read in a file, or seen on the bench)

**The bench matched the handoff on arrival.** `kick18ccb` (`d4087521…`) live
and named by dmesg, module `96368b07…`, `resets 0`, `BIF_FAULT 0`, the
session-84 tools with their recorded md5s (`/tmp/frame-mapto2` `f6b5c81a…`,
`/tmp/frame-cover` `756ffd30…`), battery `Full` 4.152 V.  [live reads]

**The static decode agreed with the live dump before any boot was spent.**  The
deployed image's TICKLOG store disassembles as `limm r4, #572662306`
(= `0x22222222`) then `st.a.d r17, #55, r4 [moe]`, and word 0x37 reads
`0x22222222` live — so a `#0x37` store lands at word 0x37.  The offline
emulator gives the mechanism: `tools/ukernel/emu.py`'s `addrs()` is
`base + off*4` (**0-based**) for `[moe]` with no repeat, and `base + 4·(i+1)`
only for the **non-`moe`, repeated** form.  [disassembly of `/tmp/k18live.bin`
= the deployed image; live `ctlblk`]

**The offset is settled: `#N` is word N (0-based).**  `UK_STORE_PROBE=1` writes
the proven TICKLOG store verbatim at `#0x37` (`0x22222222`), the same form at
`#0x3e` (`0x12345678`), and a `0x5a5a5a5a` stamp at `#0x3d`.  Read mid-hang with
the page fault cleared (`SGXGEN_MAP_AT=0x400000 SGXGEN_MAP_SIZE=0x6000`), one
clean boot (`resets 0`):

| word | value | store |
|---|---|---|
| `0x37` | `0x22222222` | `#0x37` (control, proven) |
| `0x3d` | `0x5a5a5a5a` | `#0x3d` (do_ta-site stamp) |
| `0x3e` | `0x12345678` | `#0x3e` (the question) |
| `0x3f` | `0` | untouched |

Every store landed at its immediate's word; the neighbours stayed 0 — outcome
#1 of the handoff's three.  [probe firmware `storeprobe3` `ce5e820b…`,
`storeprobe4` `e1ec0f68…`; capture "SESSION 85"]

**The real cause of session 84's six zeros: a GPU reset memsets the control
block.**  `fw_start(first=false)` — the path every render reset takes — runs
`memset(sdev->fw.data.cpu, 0, …)` and rebuilds the image
(`drm/powervr_sgx/pvrsgx_fw.c:766`); the ta3dctl block is in that arena.
Measured with the probe: the `do_ta` stamp `0x3d = 0x5a5a5a5a` is present
through the whole stalled job (`gen 0`) and **gone after the reset** (`gen 1`,
word 0), while the `event`-entry stamps (`0x37`/`0x3e`) survive because the
event entry re-runs on the post-reset init pass.  Session 84 read 0x3d/0x3e
*after* the render, i.e. after the reset.  [same build; `pvrsgx_fw.c:766`]

**The trace instrument is RECOVERED.**  `UK_ADDRLOG=1 UK_ADDRLOG_REG=0x21c`
(the session-84 `addr21c` experiment), read mid-hang with the fault cleared:
word `0x3d = 0x0000021c` (the register traced), word `0x3e = 0x0c805000` (the
value written to `TE_PSGREGION_BASE`).  That value equals the live
`cmd[0x258]` parsed by word index — the TA_TE write is faithful to the command.
[firmware `addr21c85` `25be0d0a…`]

**The render wall, re-confirmed on a validator-clean 2 s window.**
`UK_CCBTRACE=1` (the monotonic `do_ta` counter), fresh boot, page fault cleared
(dmesg shows the job running the full **2.04 s**, `23.888 → 25.929`), read
mid-hang at `gen 0` (live, not post-reset): `do_ta` count **1**,
`cmd+0x04 = 0x71` (`BASE 0x60 | FIRST_KICK 1 | INVAL_USE 0x10`), `cmd+0x58`
ready **1**.  So `do_ta` runs once, reads the command after the host wrote it,
kicks the TA, and **no `ta_finished` follows**.  `USE0_SERV_VERTEX` /
`USE1_SERV_VERTEX` stay `0x00010000` (EMPTY) through the whole hang while
`USE0_SERV_EVENT` climbs — but they read EMPTY under `NO_STATE` too (where the
TE wakes), so they are not a valid observable (trap 430).
[firmware `ccb85` `a9996b82…`]

**`UK_STAGELOG`'s stage word is clobbered by `kick` re-entry.**  `ta_finished`
ends with `ba kick` (the deferred-kick relaunch) and `kick` runs `stage(100)`
first, so word 0x3e reads **100** whatever `do_ta` stamped.  A stage build read
`0x3e = 0x64` mid-hang *and* `SC_TAFLIGHT 0x36 = 1`, `SC_INFLIGHT 0x14` =
`SC_RTENTRY 0x34` = the RT entry — i.e. `do_ta` had run and the 100 was a later
`kick`.  [firmware `stage85` `3a203bfa…`]

**The vendor's own compiled 540 state-copy program does not wake the TE either.**
`SGXGEN_STATE_VEND540` emits the vendor's compiled 540 `pds_mte_state_copy`
verbatim (`07030203 87040000 90000004 07070203 17000CE0 070B0305 AF000000` —
unconditional `doutd` sourcing DS1 row 0x18, `mov32 ds1[0x30] = ds0[6]`,
`doutu DS0[4..5], DS1[0x18]`), with the state block still DMA'd into
ds0[0..5] and the segment grown to the vendor's 4 rows (64 B).  Clean boot,
fault cleared, one render: **`CLKGATESTATUS 0x001800f0` (TE asleep)**,
`DPM_PAGE_STATUS 0`, `EVENT_STATUS 0x20000000` (MADD b26), `0/1 frames right`,
`job timed out (… events 0x20000000/0x00000010)` — field-for-field the
baseline.  Submission proven by the record's info word being `0x12022403`
(rows 4, the grown segment) in the dump, not the baseline's `0x0e022403`.
[tool `/tmp/frame-vend540` `eed54ce1…`; client-only]

**Two static checks that came out clean.**  Our clear record's info word is
`0x0e022403`, **byte-identical to the DDK capture** (my first arithmetic said
`0x0a022403` — my error, 2 rows instead of 3).  And `SEC_EXEC` (b16) is
legitimately **0**: the SGX540 defines
`SGX_FEATURE_SECONDARY_REQUIRES_USE_KICK` (`eurasia/hwdefs/sgxfeaturedefs.h:263`),
so the hardware infers the secondary exec from the USE kick.
[`tools/gen/sgxgen.c` `state_block`; the vend540 dump]

**The concrete remaining lead, found this session (trap 446).**  The SGX540
rev-120 defines `FIX_HW_BRN_27330` (`sgxerrata.h`, the `#if defined(SGX540)`
block at 851, rev-120 branch at 951, the define at 969), which forces the
`#else` branch of every PDS codegen — the reason the compiled 540 program above
differs from our 545-derived one, and why the `mov32` exists (BRN 27330 forbids
PDS bank 1 as a source, `codegen/pdsasm/main.c:1177-1199`).  Session 82's
"stream byte-identical to the DDK capture" is against a **CE5300 = SGX545**
capture.

**Production is byte-identical and the reverts are proven.**  Rebuilding
`kick18ccb`'s exact recipe reproduces `d4087521803889e860e6eccf1cb3c995`
bit-for-bit with the new flags off; the SGX545 golden `83b5b0a7…` and
`test_emu.py` (all OK) pass with the flags on.  Firmware reverted to
`kick18ccb` and named by dmesg at the close.  [build + md5; dmesg]

## Inferred (reasoning from evidence, not directly measured)

* **The ctlblk-instrument method is sound; only the read phase was wrong.**
  Three stamps landed exactly, one survived the reset and two did not, and the
  recovered ADDRLOG read a correct, command-consistent value.  Strength: strong
  (one-variable boots with a positive control in the same build).
* **The wall is now the PDS→USE task ADMISSION, not the program body.**  With
  `do_ta` confirmed running and kicking the TA, the state-copy program body
  excluded by measurement, the record encoding byte-clean and `SEC_EXEC`
  correct, and no `ta_finished`, the single remaining question is whether a USE
  (vertex-pipe) task is ever admitted for the VDM's state record.  Strength:
  strong as an elimination; the mechanism (why admission would fail) is unknown.
* **A render-site (`do_ta`) trace must be read mid-hang before the reset.**  The
  `do_ta` stamp is wiped by the render's own reset, so reading after reads
  nothing whatever the µkernel did.  Strength: strong (directly measured).

## Dead ends and wrong assumptions (valuable — do not skip)

* **"`st.a.d r17, #N` is 1-based, so `#(W−1)` is needed."**  Wrong — session 84's
  hypothesis (2).  The 1-based rule is the non-`moe` repeated form; every store
  here carries `[moe]`.  Measured directly (trap 443).  The false claim sat in
  `stage()`'s comment; corrected in place.
* **"`UK_STAGELOG`'s zero (or 100) means `do_ta` never ran."**  Wrong: `kick`
  re-entry overwrites the word with 100 (trap 444).  Refuted by
  `SC_TAFLIGHT`/`SC_INFLIGHT`/`SC_RTENTRY` being set in the same dump.
* **"The trace instrument is broken."**  It is not — read mid-hang it returns a
  correct, command-consistent value.  The zeros were the reset wipe (trap 443).
* **"The tick site is a deterministic place to stamp."**  It is not: at idle it
  fires only when `EVENT_STATUS` has the TIMER bit, so one probe boot wrote both
  words and the next wrote none.  The `event` entry (runs on every dispatch) is
  reliable.
* **"Our state record under-declares its size (`0x0a022403` vs `0x0e022403`)."**
  Wrong — my arithmetic used 2 rows where `pds_emit` yields 3.  The code emits
  the DDK's exact word.  Caught before any build.
* **"BRN 27330 forbids bank 1, so the vendor's program must be the fix."**  Half
  right: the bank rule holds, but the vendor's compiled program was then measured
  and **also stalls** — so neither program body is the wall.
* **"The run at `resets 1` was a valid VEND540 negative."**  No — the first
  attempt started degraded.  Redone on a fresh boot (`resets 0`); only that
  reading is cited.
* **My own shell `sed` line-indexing misread the dump twice.**  A `sed -n` over
  the flattened words is off by the header token; the authoritative read is the
  Python parser that skips the `ta3dctl` header and indexes by word (trap 116).
  Two "all-zero"/"wrong-word" readings were that, not the hardware.
* **"The bank-1 `USE2` can be read directly by a DOUTU."**  On rev-120 it cannot
  (BRN 27330); the vendor copies it to a DS1 temp first.  My first encoding of
  the VEND540 DOUTU was also wrong (`0x070b0905`); the vendor's exact bytes are
  `0x070b0305` (src2 = 0x18), verified field by field before use.

## Unknown / open questions

* **Is a USE (vertex-pipe) task ever admitted for the VDM's state record?**  The
  one question the wall now reduces to.  Would be settled by a µkernel- or
  driver-side observable of **task admission** (a counter/flag the µkernel sets
  when it starts a USE task, or a driver read of the pipe's admission state) —
  not another client program, and not `USE*_SERV_VERTEX` (blind under
  `NO_STATE`, trap 430).
* **Why does the VDM's state record never get its USE task?**  Would follow from
  the admission answer; candidates are the µkernel's dispatch of the PDS program
  itself, or a VDM-side wait the µkernel never satisfies.
* **Which block computes the faulting 4 MiB base, and why 5 pages?**  Unchanged
  from session 84; the recovered ADDRLOG trace can now pursue it (a `do_ta`-site
  trace of the address the TA computes before its first `stad`, read mid-hang).
* Unchanged: `FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`, unimplemented), the frame
  tool's two-kick layout, the owed patch-series export (DECISIONS §110).

## Superseded / uncertain

* **Trap 442's "the trace instrument is unvalidated and its zeros are not
  evidence"** — the zeros were real but caused by the post-reset wipe, not the
  instrument.  The store path is validated and the instrument is recovered.
  (Trap 443 is the current statement.)
* **Trap 446's first half ("the program-content difference is the one untested
  lead")** — it was tested the same session and is **excluded**; trap 446's
  appended section and DECISIONS §131 are current.
* **Session 82's "the client stream is proven correct"** — still true as a
  statement about a 545 capture, but it does **not** establish that the program
  is what the 540 runs; trap 446 records the distinction.
* **This session's own first reading of our info word as `0x0a022403`** —
  withdrawn as my arithmetic error; the code emits `0x0e022403`, matching the
  DDK.
* **Trap 432 / session 83's "two requestors write the heap"** — already
  withdrawn in session 84 (the relocating tool); not re-opened here.

## Artefacts produced

* **µkernel instruments** (`ukernel/ukernel.py`, clone, uncommitted, not in a
  patch — DECISIONS §110): `UK_STORE_PROBE=1` (the offset probe: TICKLOG store
  verbatim, a `#0x3e` store, an `event`-entry copy, a `do_ta` `#0x3d` stamp; all
  default off, production byte-identical, mutual-exclusion checked against
  TICK/KICK/FRAMEPROF/ADDR/STAGELOG).  `stage()`'s docstring and its false
  1-based note corrected in place, with the "don't read a do_ta milestone here"
  warning.
* **Firmware built, not kept live**: `storeprobe` `af8aaa50…`, `storeprobe3`
  `ce5e820b…`, `storeprobe4` `e1ec0f68…`, `addr21c85` `25be0d0a…`, `stage85`
  `3a203bfa…`, `ccb85` `a9996b82…`; kept on the unit as
  `/lib/firmware/powervr_sgx/sgx540_ukernel.bin.{storeprobe*,a21,stage85,ccb85}`.
  Live reverted to `kick18ccb` `d4087521…` and proven.
* **Generator/tool** (`local/work/powervr_sgx/tools/gen/sgxgen.c`):
  `SGXGEN_STATE_VEND540` in `state_block()` — the vendor's compiled 540
  state-copy program, verbatim bytes, DS0 block preserved, segment grown to 64 B.
  Device tool `/tmp/frame-vend540` `eed54ce1…`.
* **Docs**: traps 443/444/445/446, DECISIONS §129/§130/§131, capture
  "SESSION 85", STATE/HANDOFF/ROADMAP updates, this note.
* **No media write, no flash, no RPMB write.**
