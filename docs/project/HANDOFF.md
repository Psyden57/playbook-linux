# Handoff — session 87 (absolute) → session 88

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 88 = Linux-era 82**, written at the
session-87 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 87 RESULT: the launch-stub axis is CLOSED by measurement, and the
> vendor µkernel went from unavailable to BUILDABLE (1.8) and EXTRACTED AND
> EDITABLE (1.17).**  Three stages died, each with a measurement: stage 2
> (`ATTRIBUTE_SIZE`) **fails the probe outright** (`microkernel did not start (EDM
> launch faulted: BIF int 0xc002 fault 0x7ac0000)`); stage 1 **does not exist** (we
> already re-point `EVENT_OTHER_PDS_EXEC` host-side with the vendor's
> `PDSExecBase`-relative encoding — `pvrsgx_fw.c:680`); and stage 3 **has no viable
> construction**, because a USSE-side `emitpds` does **not** re-fetch the PDS
> program even when it fires every pass (control `entry=2`/`tick=0x101`, experiment
> `entry=2`/`tick=0x101`, both arms verified in the binary).  Reports 289/290/291.
>
> What opened instead: the 1.8 SGX540 µkernel **builds from source and reproduces
> the shipped image byte-for-byte** (`ff69e400…`), so DECISIONS §115's premise is
> retired (§137); the 1.17 µkernel was **extracted** from `libsrv_init.so` at
> `0x121e0` (`fb27ce82…`) and is only **5.5 %** identical to the 1.8 one; it
> **round-trips exactly** through `sgx-disasm`/`sgx-asm`, so it is editable; and its
> **nine loader patch points are mapped**.  Reports 292–295.

> **Earlier context (sessions 84–86), one line each — the full account is in
> `docs/history/HANDOFF-0b-sessions-78-86.md`:** session 86 dissolved "task
> admission" (no µkernel dispatches the state-copy task) and made the wall a
> register fact (`EUR_CR_VDM_WAIT_FOR_KICK` 0x0348 b0 = 0 throughout a stalling
> frame, 1 at idle — trap 447); session 85 settled the ctlblk store offset
> (`st.a.d r17, #N` is word N, 0-based — trap 443) and recovered the
> `UK_ADDRLOG` trace after finding that a **GPU reset memsets the control block**,
> so an instrument must be read mid-hang; session 84 bounded the page fault to
> `[0x401000, 0x406000)` and showed it is invariant to the client, then found the
> walk structurally sound (valid PDE, empty PTE).

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  The long-term graphics route is the open `powervr_sgx` stack
(DECISIONS §107/§108) — this is that port, driving toward a rendered frame.

## 0a. The campaign in brief — sessions 78–83 (84–86 are in §0b)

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
* **The desktop is llvmpipe** (DECISIONS §119).  The closed pvr stack is **parked
  by a line we wrote** — `/etc/modprobe.d/powervr-open.conf`:
  `install pvrsrvkm_omap4_sgx540_120 /bin/false` — not blocked by any defect.  It
  renders when unparked (session 56); its one WebKit-relevant gap is the missing
  `BufferGetFd` export, (report 72, re-read in session 87).
* **A render can (intermittently) storm IRQ 147 and wedge the DMM/TILER**
  (traps 423/424).

## 0b. The render-wall record, as it stands — CLOSED questions, do not re-derive

**This section used to be 335 lines narrating sessions 78–86 one boot at a time.
The whole account is preserved verbatim in
`docs/history/HANDOFF-0b-sessions-78-86.md`** — read it before re-opening
anything here.  What follows is only what a next session needs.

### The wall, in four facts

1. **The VDM never leaves the control stream in a stalling frame.**
   `EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) b0 = 0 at every sample through the full
   2 s, on two clean boots; it reads **1** at idle and **1** throughout under
   `SGXGEN_NO_STATE` (where the stream completes).  Instrument validated on this
   silicon by `SGXGEN_STATE_NO_MTEEMIT` going **1 → 0** (TE awake, `0x001800f8`)
   **→ 1**.  [trap 447, DECISIONS §132]
2. **`MTE_EMIT` (b17) is what holds it there.**  Clearing it wakes the TE; clearing
   `SD` or setting `USEPIPE_ALL` does not, reproduced twice each.  The state-copy
   USSE task never delivers the emit.  [trap 426, session 82]
3. **The client is proven.**  The DDK's own 540 capture (`43040e00 0e022403`) is
   byte-identical to our clear record, our `emit.t1` equals the vendor's
   `BuildEMITMTE`, the kernel builds the same TA command, and the upstream frame
   tool renders on CE5310.  **So the wall is on the µkernel side.**
   [report 283 §7/§8]
4. **The launch-stub explanation is EXHAUSTED** — three stages, three
   measurements.  [reports 289/290/291]

### Exhausted by measurement — do not re-run

* `ATTRIBUTE_SIZE` of the `OTHER_PDS` triple (forcing 1 **fails the probe**:
  `BIF int 0xc002 fault 0x7ac0000`) — report 289.
* Re-pointing `EVENT_OTHER_PDS_EXEC` from the µkernel: **we already do it
  host-side**, with the vendor's `PDSExecBase`-relative encoding
  (`pvrsgx_fw.c:680`) — report 290.
* A USSE-side `emitpds` re-fetch: it does **not** re-fetch at any cadence
  (control and every-pass arms both `entry=2`, `tick=0x101`) — report 291 / trap 455.
* `DM_EVENT` — **already set** in our value; the proposed write was a no-op —
  report 287.
* The state-copy **program body**, including the vendor's own 540-compiled form
  (`SGXGEN_STATE_VEND540`) — trap 446.
* `VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344) — zero in idle, baseline **and**
  `NO_STATE`, so inert on this core — trap 448.
* `PDS_PC_BASE` (0x0b2c) is **not** a live PC; USE2/USE3 service counters are
  **EMPTY** — trap 447.  Do not read either as progress.
* The record fields (traps 416/425), the `PDSExecBase`-relative address form
  (trap 427), the USE pipe (0/1/all), `USE_CTRL`/EDM-32 (426/428), `LASTKICK`
  (420), `IDXFIFO` (419), `TA_CTL` provenance (431), the TA register tables, the
  doorbell read-back (407), `CACHE_CTRL`'s PARTDM (411), `TE_STATE = 0`,
  `TE_PSG` b24, the `0x618` page-table base, the `0x234` OTPM base.
* The page-fault **size sweep**, the surface-size / kick-count / `NO_PRIM` /
  `NO_DRAW` invariance tests, the VDM-ring doubt, the `0x0001f000`/requestor
  `0x0002` fault, the `SB`-field build (`sb 0x00`), covering `0x1000` alone.
* **Do not add marker variants without a positive control** (trap 430: four
  controls already all read zero).
* **SETTLED (trap 417): do not build an argument on `EVENT_STATUS2`.**

### Instrument rules that cost a defect each

* `st.a.d base,#0` writes `base+4` (`ISA.md:1485`); parse ctlblk dumps **by word
  index**; one word, one instrument (trap 422); a word is free only if no store
  anywhere touches it (trap 403).
* A `limm` carries its immediate **inside one instruction word**
  (`local/work/powervr_sgx/docs/ISA.md:1604`) — a bare `0x00400000` word is data,
  not an immediate.
* Patch a `limm` with read-modify-write or you drop `skipinv`; a shmem BO is
  **cacheable** (`map_wc` unset) so clean+invalidate before reading; put the
  marker **after** the `phas`; a program that uses `r` needs a nonzero DOUTU temp
  count (`PDS.md:301-305`).
* **A GPU reset MEMSETS the control block** (`fw_start(first=false)`,
  `pvrsgx_fw.c:766`), so read a ctlblk instrument **MID-HANG**, before the reset
  — trap 443.  `st.a.d r17, #N` is **word N, 0-based**; `ISA.md:1484`'s 1-based
  rule is the non-`moe` form — **do not write `#(W−1)`**.
* **A knob that RELOCATES is not a knob that COVERS** (trap 433) — prove a layout
  knob with `-n 0` before spending a boot.
* **A footprint that does not respond to the client is not a client field**: try
  to move a measured size with that field's inputs before matching it.
* **Time every failure mode with a real clock** (`/proc/uptime`; BusyBox `date`
  has no `%N`).  The page fault ends the job in ~0.07 s and **masks** the 2 s
  wall — clear it before any mid-hang sample (trap 434).
* **A readback must be shown able to see the write.**  `__clear_cache` on ARM
  *cleans*, so a read-time clean of a dirty pre-fill writes the pattern back over
  the GPU's data; flush the fill before the render and pre-fill with a pattern,
  not zeros (trap 434).

### Still open on the wall itself

`FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`, `usedefs.h:687`) unimplemented; the
frame tool's two-kick layout unchanged; the intermittent DMM wedge / IRQ-147
storm (traps 423/424) with no identified trigger; why the client vertex pipe
services nothing (`USE0/1_SERV_VERTEX` EMPTY, session 83); the owed patch-series
export (DECISIONS §110).  **And the one thing that is newly testable: whether the
vendor's own µkernel stalls the same way — HANDOFF §0d.**

### Reference inputs (all present)

* The DDK drop at `/home/psyden/Pdrive/GFX_Linux_DDK-master` (GPL-2; DECISIONS
  §118): `eurasia/` (client + µkernel asm + hwdefs, **now buildable** — report 292)
  and `eurasia_km/services4/srvkm/devices/sgx/` (`sgxkick.c`, `sgxutils.c`,
  `sgxinit.c`, `mmu.c`, `sgxreset.c`).
* `local/work/powervr_sgx/docs/log/entries/` — the upstream's own bring-up logs.
* `local/work/powervr_sgx/docs/ISA.md` — the ISA (ours is far more complete than
  the public clone's 45 lines).
* The frame tool: `local/work/powervr_sgx/tools/gen/sgxgen.c` and `mkusse.py`,
  `drm/tests/powervr_sgx_frame.c`.  (These are **clone-relative**; the repo root
  does not have a `tools/gen/`.)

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

## 0d. WHERE SESSION 88 STARTS — one experiment on the VENDOR's 1.17 µkernel

The launch-stub axis is closed (reports 289–291); do not re-open it.  What is new
and untried is the ability to run a **controlled experiment on the vendor's own
1.17 µkernel**, using it as its own control — something this port has never been
able to do, since every measurement in sessions 78–86 compared our image only
against its own behaviour.

### The experiment

**Baseline first, then one edit.**  Two boots minimum, one variable each.

**Boot A — vendor 1.17 µkernel, unmodified.**  Deploy the extracted image and read
the wall.  This answers "does the vendor's own µkernel stall the same way ours
does?" and it is a result either way.

* Inputs: `/tmp/uk117.bin` — or regenerate with
  `tools/bench/gpu/extract-uk117-ukernel.sh` (md5 `fb27ce82eaf6b85cdab189c8163ec1b7`).
  It must be wrapped for our loader (`mkukfw --manifest`) exactly as our own
  firmware is; the extracted image has no `ukfw_header`.
* Deploy path: the normal firmware one (HANDOFF §3 step 1), **keeping
  `kick18ccb`** as `.prod87`.
* Read: `open microkernel <id>` in dmesg (trap 390), then mid-hang
  `VDM_WAIT_FOR_KICK` (0x0348) b0 with the fault cleared, `gen 0`, from `resets 0`.

**Boot B — one instruction changed.**  Only if boot A shows the vendor's µkernel
reaching a different state than ours.

* Editing: `tools/bench/gpu/ukernel-roundtrip.sh` gives editable assembly
  (`/tmp/uk117.asm`); reassemble with `sgx-asm -c sgx540 -b`.  Round-trip is exact,
  so a one-line change produces exactly one changed word.
* **AVOID the nine patch points** (`tools/bench/gpu/uk117-patchpoints.py`):
  `+0x1ab0, +0x1ac0, +0x1ac8, +0x1b00, +0x1b10, +0x1bb0, +0x1bc0, +0x4608,
  +0x4620`.  An edit there is overwritten at load time and measures nothing
  (trap 457).

### What each result means

| boot A shows | reading |
|---|---|
| vendor µkernel **stalls identically** (b0 = 0 through the 2 s window) | the wall is **not µkernel-version-specific**: our image is faithful to the vendor's, and the difference is in the driver/host side or below the µkernel entirely. |
| vendor µkernel **does not start** (probe −5 / fault) | the extracted image is not loadable as-is (likely the manifest or a 1.17-specific patch); the answer is in how 1.17's loader patches it, not in the µkernel's behaviour. |
| vendor µkernel **completes the stream** (b0 goes 1) | **the µkernel is the difference** — diff the two disassemblies around the state-emit path (`/tmp/uk117.asm` vs the 1.8/vendor assembly) and boot B tests the candidate. |

**Abort condition:** if boot A cannot start the vendor image after two attempts at
the manifest, stop — that is a loader-format problem, not a µkernel one, and it
belongs in its own session.

### The other open thread, if the operator prefers it

**Deploy the vendor's 1.17 µkernel *with the open driver*, and see whether the
driver talks to it at all.**  The control-block ABI matches field for field
(report 292 §), which is why this is plausible; the driver today only ever loads
our own image.

### Do NOT re-open

**The full exhausted list is §0b** — read it first.  In addition to everything
there: **do not build a µkernel "admission" instrument** (there is no site — trap
447), and **do not re-open the launch-stub axis** (reports 289/290/291).

## 1. Bench state at the session-87 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3`**, `Nura edge` — not TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash.  sha256 `70474c01…`, magic `0xD7C82D1F`, 10 450 520 B |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** (live) |
| hd3 | the session-71 rebake **`5d3eac8f…`** at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw |
| `BOOTCTR_FCTRY` | **`0x1f`** at the session-87 close (`pbrpmb: topup: 0x1f >= threshold 0x1e, no write`; `record@196 = 1f000000`).  Session 87 spent ~6 counts (many reboots); it was `0x25` at that session's open |
| CPU | `nproc` 2; PID 1 affinity `0,1` |
| GPU | `card1`/`renderD129` = `powervr_sgx`; `card0`/`renderD128` = `omapdrm`.  `resets` climbs **one per render** in a sweep, so start every measurement set from a fresh boot (`resets 0`) — a swept GPU returns empty messages (traps 423/424).  `BIF_FAULT 0` at idle |
| firmware | `/lib/firmware/powervr_sgx/sgx540_ukernel.bin` = **`kick18ccb`** (`d4087521…`, 14 760 B) — restored and verified at the session-87 close.  Preserved for the next session: `.prod87` (same), `.e_ctl` `d25a6f50…`, `.e_every` `6ea3abef…` (the report-291 emit arms), plus the older `.kick17ccbtrace` `79bffc34…` (invalid), `.kick16tail` `744b072d…`, `.working` = kick10 `3fbbd11b…`.|
| module | **`a0a2ad3f…`** live at the session-87 close (the production-shape rebuild; byte-neutral against `96368b07…` outside the gated `UK_REARM_EVERY` path, which is off).  Preserved on the unit: **`.s87clean` `96368b07…`** (the shipped module) and **`.s87attr` `e68307ec…`** (the report-289 `ATTR_SIZE=1` experiment, which **fails the probe** — do not deploy it by accident).  `a0a2ad3f…` carries per-core `DMS_CTRL` + fault diagnostics, the `VDM_WAIT_FOR_KICK`/`PDS_PC_BASE`/USE2/USE3 fields from session 86, and the fault message.  Older reverts: `.pre-dms540` `92e14ad4…`, `.pre-reqlog` `91729a08…`, `.pre-pdlog` `21833840…`, `.pre-reqbase` `2c191e1a…`, `.pre-edm32` `6ca3b4bf…`, `.pre-usectrl` `f54af284…`, `.pre-serv` `4a928e15…`, `.pre-render` = `.working` `10c6f435…` |
| desktop | **llvmpipe** (DECISIONS §119).  Do **not** conclude "on the SGX" from `map_files` |
| panel | LVDS `card0-LVDS-1`, `bl_power` 0, dpms On; gesture handle 0 height (temporary, DECISIONS §114) |
| WLAN | **`wlan0` UP at the session-87 close on `192.168.0.232/24`** (re-measured; an earlier reading of `10.194.186.131/13` is stale).  `usb0` `169.254.0.1/16` UP, dropbear running.  **`iw` is not installed.**  GPU resets take `wlan0` down — expect it to need a re-read after a render sweep |
| device-side tools | **`/tmp/frame-mapto2` `f6b5c81a…`** (session 84: `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` as a **coverage** map — layout unchanged, announces `sgxgen: cover …`; **this is the one to use**), `/tmp/frame-vdm8k` `56a55161…` (the VDM-ring negative), `/tmp/powervr_sgx_frame` `1177fafd…` (baseline), **`.loc` `68bc15af…`** (production default + the `SGXGEN_*` knobs), **`.s83` `3da50fab…`** (the marker build), `.relpds` `ebf463f3…`, `.vend` `a0d48593…` (**wrong form — do not cite**), `.doutd` `d285cd17…`, `.pipe` `c7ef9997…`, `.v540` `ef49eb03…`; `/tmp/powervr_sgx_test` `16545fd5…`.  **`/tmp/frame-mapto` `775889e7…` (session 83) RELOCATES the tool's own rings — its layouts must not be cited**; `/tmp` is on the ext4 (trap 354) |
| host | clone `local/work/powervr_sgx` (upstream `95f78ca` + uncommitted patches; DECISIONS §110).  Session 84 touched `tools/gen/{sgxgen.c,sgxgen.h}` (`map_extra_range`) — **not in a patch**.  Session 83 touched `tools/gen/mkusse.py`, `drm/tests/powervr_sgx_frame.c`, and `tools/gen/usse_progs.h` carries the four added marker programs (production programs byte-identical).  Trees `local/kernel-tree-sgx` (compiles) and `local/kernel-tree`; DDK 1.8 at `/home/psyden/Pdrive/GFX_Linux_DDK-master` |

## 2. Working rules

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
# ALL paths below are relative to the CLONE (local/work/powervr_sgx), which is
# gitignored -- not to the repo root.  ROOT is the repo.
cd local/work/powervr_sgx
ROOT=$(cd ../../.. && pwd); export PATH=$ROOT/local/toolchains/armv7-eabihf/bin:$PATH
export SGX_ASM=$PWD/../sgxasm/sgx-asm

# 1. firmware (only if the µkernel changes).  The PRODUCTION recipe, verified in
#    session 87 to rebuild kick18ccb to d4087521... exactly, is UK_CCBTRACE=1 and
#    **NOT** UK_WAITLOG -- the two collide on ctlblk word 0x38 (DECISIONS 120,
#    trap 422).  Use the same UK_* flags for the gate.
F="UK_TICKLOG=1 UK_ENTRYFIRST=1 UK_NO_PHAS=1 UK_TIMERDIV=100 UK_CCBTRACE=1"
env $F UK_BUILD_ID=<id> python3 ukernel/build.py sgx540 /tmp/<id>.bin /tmp/<id>.json
env $F SGX_CORE=sgx540 python3 ukernel/test_emu.py                 # all OK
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
#    NOTE: the DDK drop lives on /home/psyden/Pdrive, which is NTFS (ntfs3).  That
#    is fine for the builds done so far (the drop has ZERO symlinks, so nothing
#    breaks), but if anything starts failing with permissions, case-folding or
#    symlink errors, copy the drop under local/work/ (ext4) and build there.
# 4. confirm `open microkernel <id>` in dmesg; null family FIRST; then background
#    the frame tool and sample /sys/kernel/debug/dri/129/status at ~0.5/1.4 s:
#      S=/sys/kernel/debug/dri/129/status
#      /tmp/powervr_sgx_frame.loc -n 1 >/tmp/r.txt 2>&1 & P=$!
#      sleep 0.5; grep -E 'CLKGATESTATUS|TE_STATE|DPM_PAGE_STATUS|DMS_CTRL|USE_CTRL' $S
#      sleep 0.9; grep CLKGATESTATUS $S; wait $P; grep -E 'frame 0|frames right' /tmp/r.txt
```

## 4. Useful local extracts

**All paths below are repo-relative except where marked clone-relative.**  The
`powervr_sgx` clone lives at `local/work/powervr_sgx` and is gitignored; several
older handoffs cited its files as if they were at the repo root (`tools/gen/...`,
`docs/PDS.md`, `docs/STATE.md`) — they are not.

* **This session's results:** reports 285–295, in that order
  (`docs/reports/`).  295 (patch points) and 294 (round-trip) are the two that
  matter for editing a vendor µkernel.
* `docs/captures/sgx540-first-render-2026-11-27.txt` — **the whole campaign,
  sessions 79–86**; read SESSION 86 and SESSION 85 first, then 83 (the marker
  result), 82 and "SESSION 82 CONTINUATION", before quoting anything.
* `docs/history/HANDOFF-0b-sessions-78-86.md` — the handoff's own old §0b,
  verbatim: the campaign one boot at a time.
* `docs/reports/283-*.md` — the session-82 report (§7/§8 are the continuation:
  the client proof, the two fixes, the `a74` anomaly).
* `docs/sessions/session-86.md`, `session-85.md`, `session-83.md`, `session-82.md`
  — the notes, dead ends included.
* **The DDK's own 540 client capture words:** `docs/reference/
  sgx540-ddk18-facts.md` and the DDK drop's
  `eurasia/services4/include/sgx_mkif.h`.  *(Not `docs/STATE.md` §2 — that path is
  clone-relative: `local/work/powervr_sgx/docs/STATE.md`.)*
* `docs/reference/{sgx540-factsheet,sgx540-ddk18-facts}.md` — the C/K facts.
* **The DDK drop** (`/home/psyden/Pdrive/GFX_Linux_DDK-master`, **on NTFS** — see
  the note in §3): `eurasia/services4/srvinit/devices/sgx/{usedefs.h,ta.asm,
  sgx_utils.asm,sgxinit.c,sgx_init.use.asm}`, `eurasia/hwdefs/{usecodegen.h,
  sgxerrata.h,sgx540defs.h}`, `eurasia/tools/intern/useasm/` (**the assembler**,
  report 292), `eurasia/codegen/{usegen,pds,pdsasm}`.
* **In the clone** (`local/work/powervr_sgx/`, gitignored): `ukernel/` (our
  µkernel build), `docs/ISA.md` (the ISA — far more complete than the public
  clone's 45 lines), `docs/PDS.md`, `docs/STATE.md`, `docs/log/entries/` (the
  upstream's bring-up logs; the `2026-11-03-0925` entry is the TA-completion fix
  to diff against), and `tools/gen/` (`sgxgen.c`, `mkusse.py`, `usse_progs.h`).
* **This session's tooling:** `tools/bench/gpu/` — `build-libdbm.sh`,
  `dbmcheck.c`, `build-vendor-ukernel.sh`, `extract-uk117-ukernel.sh`,
  `ukernel-roundtrip.sh`, `uk117-patchpoints.py`.

## 5. What could not be verified

Each item names what would settle it.  Items this session closed have moved to
§0b's exhausted lists.

* **Whether the vendor's 1.17 µkernel stalls the same way ours does.**  Never
  deployed — it is §0d's experiment.  *Settle with:* boot A.
* **Whether the 1.17 loader accepts a 1.8-built µkernel.**  ABI matches, code 5.5 %
  similar.  *Settle with:* one boot deploying the 1.8 build and reading
  `open microkernel` + `hostctl init`.
* **Why `ATTRIBUTE_SIZE = 9` is required.**  `1` fails the probe (report 289), `9`
  works, and 9 (144 B = 36 words) is too small to cover the control-block words our
  event handler reads (to `0x3c` = 240 B) — so it is not a window over our handler
  either.  *Settle with:* reading the 1.17 µkernel's own use of that field, or
  `usedisasm`-level work on the DOUTU path.
* **Which field supplies the page fault's 4 MiB base and 5-page length.**  Not a
  client field, not a `limm` literal, not a register the driver reads, not the TA
  command.  `BIF_FAULT`'s `SB` field read `0x00` and `BIF_CTRL`'s `MMU_BYPASS_*`
  bits are zero, so both are excluded.  *Settle with:* the µkernel trace, which the
  recovered `UK_ADDRLOG` instrument now permits.
* **Whether `FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`) matters** — unimplemented.
* **Whether the frame tool's two-kick layout matters** — measured in session 86
  (kick 0 = scene + terminate, kick 1 = terminate only) and it did **not** move the
  stall; whether the *layout* should change is still open.
* **The intermittent DMM wedge / IRQ-147 storm** (traps 423/424) — seen on some
  boots, not others; trigger unidentified.
* **Why the client vertex pipe services nothing** — `USE0/1_SERV_VERTEX` EMPTY at
  idle, mid-hang and after.  Whether the counter is simply not a VDM-TA observable,
  or no vertex-pipe task ever runs, is not established; it is why the GPU-side
  marker has no control (trap 430).
* **`TE_PSG` (0x218) reads `0x01000000`** (b24).  The *value* is settled as the
  vendor's unconditional OR (`ta.asm:4346-4352`); what a write/read-back would still
  settle is only whether the register accepts writes at all.
* **The `-O2` segfault in `useasm`** — the post-assembly listing path crashes under
  `-O2`, works under `-O0`; upstream UB, not investigated.  The scripts build `-O0`.
* **The owed patch-series export** for the session-77…87 driver, µkernel and tool
  changes — **nothing is in a patch** (DECISIONS §110).  `local/` is gitignored by
  design, so the µkernel and driver edits live on disk only; the reproducible paths
  are the scripts in `tools/bench/gpu/`.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 88 (absolute; Linux-era 82)

Workspace: this repository — a git checkout.  Map: docs/README.md.

READ FIRST, in this order: docs/project/SAFETY.md, STATE.md, HANDOFF.md (this
file, especially **section 0d**: session 88 is ONE experiment on the vendor's 1.17
ukernel), ROADMAP.md item 7a, KNOWN-ISSUES.md §2 (traps 416-457) and §3 (3.36),
DEVELOPMENT.md §2/3/3a/4/5/7a, DECISIONS.md 112-137, docs/reports/INDEX.md, then
**reports 291, 292, 293, 294, 295** (this session's results, in that order),
report 290, then 289, 288, 287, 286, 285, and report 283 AND 282,
docs/reference/sgx540-factsheet.md AND docs/reference/sgx540-ddk18-facts.md,
docs/captures/sgx540-first-render-2026-11-27.txt (SESSION 87 onwards; sessions
81-86 for context), docs/contradictions/sgx540-cache-ctrl-breaks-dispatch.md,
docs/sessions/session-87.md, session-86.md, session-85.md.

WHAT SESSION 87 CHANGED — read these before doing anything:

 (1) THE LAUNCH-STUB AXIS IS CLOSED BY MEASUREMENT.  Do not re-open it.  Three
     stages died, each with a boot: ATTRIBUTE_SIZE=1 fails the probe outright
     (BIF int 0xc002 fault 0x7ac0000); stage 1 did not exist (we already re-point
     EVENT_OTHER_PDS_EXEC host-side, with the vendor's PDSExecBase-relative
     encoding, pvrsgx_fw.c:680); and stage 3 has no viable construction because a
     USSE-side emitpds does NOT re-fetch the PDS program even when it fires every
     pass (control entry=2 tick=0x101, experiment entry=2 tick=0x101, both arms
     verified in the binary).  Reports 289/290/291.

 (2) THE VENDOR UKERNEL IS NOW REACHABLE, THREE WAYS.
     - 1.8 builds from source and reproduces the shipped image BYTE-FOR-BYTE:
       ff69e400d5fd57c1e8afb3a58d1b8c5d (19984 B).  DECISIONS 137 retires 115's
       "never a deployment target" premise.  tools/bench/gpu/build-vendor-ukernel.sh
     - 1.17 was EXTRACTED from /usr/lib/libsrv_init.so.1.17.4948957 at offset
       0x121e0: fb27ce82eaf6b85cdab189c8163ec1b7 (19984 B).
       tools/bench/gpu/extract-uk117-ukernel.sh
     - The two are ONLY 5.5% identical (277/4996 words), so a 1.8 build is NOT a
       substitute for 1.17 — even though their control-block ABIs match field for
       field.

 (3) THE 1.17 UKERNEL IS EDITABLE, not binary-only: sgx-disasm -> sgx-asm -c sgx540
     -b round-trips EXACTLY (4996/4996 words); a one-line edit changes exactly one
     word.  tools/bench/gpu/ukernel-roundtrip.sh.  NOTE sgx-asm defaults to TEXT
     HEX output — always pass -b.

 (4) ITS NINE LOADER PATCH POINTS ARE MAPPED; an edit at one is overwritten at load
     time and measures nothing.  Offsets: 0x1ab0 0x1ac0 0x1ac8 0x1b00 0x1b10 0x1bb0
     0x1bc0 0x4608 0x4620.  The sentinel is the BEEF family (0x000DBEEF etc), NOT
     0xDEADBEEF.  tools/bench/gpu/uk117-patchpoints.py

THE EXPERIMENT (section 0d): boot A deploys the UNMODIFIED extracted 1.17 ukernel
(wrapped by mkukfw) and reads VDM_WAIT_FOR_KICK b0 mid-hang, fault cleared, gen 0,
resets 0 — the vendor's ukernel as its own control.  Boot B changes ONE instruction
only if boot A differs from ours.  The result table and the abort condition are in
0d; read them before starting so the outcome is interpreted, not improvised.

libdbm IS DEPLOYED AND THE SHIM IS RETIRED (report 285): the patched library is in
place (fb3b3350...), .stock preserved, catacomb.desktop Exec=catacomb, zero
processes preload dbmfix.so, GEM flat at 7700480 B.  Do not reintroduce the shim;
tools/rebake-hd3.sh no longer takes DBMFIX_SO.

WHERE IT STANDS: Linux 7.3.3 on hd3 (Nura).  region 0 0x02C1DDC2 (no flash),
region 1 20a5edd3..., hd3 5d3eac8f grown to 62.5 G, BOOTCTR_FCTRY 0x1f.
card1/renderD129 = powervr_sgx running the open microkernel kick18ccb
(d4087521); module a0a2ad3f (production shape).  wlan0 UP 192.168.0.232, usb0 UP,
dropbear running, catacomb running, panel dpms On.  Desktop LLVMPIPE -- measured.
Do NOT conclude "on the SGX" from /proc/PID/map_files -- ask GL (DECISIONS 119).

THE RENDER WALL IS UNCHANGED: the VDM waits for the MTE state EMIT (MTE_EMIT b17)
and the state-copy USSE task never emits.  THE CLIENT IS PROVEN (session 82).  The
launch-stub axis is closed (above).  What is NOT closed: whether the vendor's own
ukernel stalls identically -- that is the session-88 experiment.

TRAPS THAT STILL APPLY (full list in KNOWN-ISSUES §2; these bit this session):
"upstream has X" must be preceded by a check that we do not already have X (449);
a policy resting on a value OUR OWN instrument produced is unverified (136/396);
never read a bit out of a hex constant by eye -- print & MASK, | MASK, ^ (452);
never treat a cross-field inequality as an anomaly without confirming the fields
measure the same quantity (453); check the whole driver for a per-core FIELD name
before declaring a register unwritten (454); a USSE-side emitpds does not re-fetch
the PDS program at any cadence (455); a size match is not a content match (456);
a vendor ukernel image round-trips exactly and is editable, but its loader patch
sites are overwritten (457).

BENCH: region 0 0x02C1DDC2; region 1 20a5edd3...; hd3 live /dev/loop0 ext4 rw;
BOOTCTR 0x1f; nproc 2; battery ok; panel bl_power 0, dpms On; usb0 169.254.0.1/16
(PB_LINK=usb tools/pbssh.sh works; if it times out check the cable, the host VPN
(trap 341) and ufw (trap 342) first).  Firmware kick18ccb (d4087521); module
a0a2ad3f.  On the unit: firmware .prod87/.e_ctl(d25a6f50)/.e_every(6ea3abef);
modules .s87clean (96368b07) and .s87attr (e68307ec); libdbm .stock (9a496937).
Client tools: /tmp/frame-cover (756ffd30, coverage + READBACK + pre-fill flush --
use this one), /tmp/frame-mapto2 (f6b5c81a, the COVERAGE map only),
/tmp/powervr_sgx_frame (1177fafd), .loc (68bc15af), .s83 (3da50fab).  Do NOT cite
/tmp/frame-mapto (775889e7 -- relocates the tool's own rings) or .vend
(a0d48593 -- wrong form).

Kernel printk goes to the panel; use reboot -f; ask the operator for visual
checks; do not screenshot; do not restart tinydm (353) or kill Kumo (367).  An
agent never writes RPMB; NVRAM read-only.  Revert experiments and prove the
revert; look up every external fact; do not call sync (300); /tmp is on the ext4
(354).  There is NO RAM-boot path.  Do not call sync.

SAFETY: read SAFETY.md first.  One variable per boot.  Flash region 0 only when
only it changed; both regions in one bootrom session only when both changed.
Start the flasher, then reset with reboot -f; the bootrom holds ~20 s.

UPDATE THE DOCS as you go and commit: STATE.md, HANDOFF.md, ROADMAP.md,
KNOWN-ISSUES.md, DECISIONS.md and the session note.  WRAP-UP: only the operator
decides when the session stops; then record the bench state, write the session
note, update the canonical docs, verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
