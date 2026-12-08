# Session 92 (absolute; Linux-era 86) — the zero-handle guard: built, deployed, and it removes the handle error

> Numbering: absolute `92` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 86**
> (`absolute = Linux-era + 6`).  Continues session 91, which proved the symptom
> by instrumentation: the web process kicks with `ui32NumSrcSyncs = 1` and
> `ahSrcKernelSyncInfo[0] = 0`.

Date: 2026-12-07.  Unit state at the end: **Linux 7.3.3** on hd3, region 0
`0x02C1DDC2` (no flash), `BOOTCTR_FCTRY` **`0x2c`**, GPU bound to the closed
`pvrsrvkm`, the **GLES driver patched** (`5727eaa7…`), desktop on the SGX540,
Kumo not running, `wlan0` **UP**.

## Goal of this session

HANDOFF §0d: read the source, pick the patch site, then fix the defect.  The read
was done first (report 298); this note records the patch, the deployment and the
result.

## Confirmed (measured, read in a file, or seen on the bench)

* **The inherited stack was the session-91 state.**  `56000000.gpu` →
  `pvrsrvkm`; module `1b561565…`; `libgbm.so.1.0.0` `3b95d1b8…`; 0
  `PVR_K:(Error)`; panel `connected`, `bl_power` 0; battery Full 4.077 V; `usb0`
  `169.254.0.1/16` UP.  **`wlan0` was UP** on this boot — read it every time.
* **WPE's fence path is correct, and is NOT the producer.**  In
  `wpewebkit-2.54.3` `AcceleratedSurface.cpp`:
  - `sync()` (line 252): `m_renderingFenceFD = fence->exportFD(); if
    (!m_renderingFenceFD) fence->clientWait();` — a failed export **waits**, it
    does not leave a slot zeroed;
  - `createRenderingFence()` (line 242): `createExportable()` first, else
    `GLFence::create()` — a plain fence, not a hole;
  - `willRenderFrame()` (line 228): `if (auto fence = GLFence::importFD(...))
    fence->serverWait();` — guarded.
  **The §0d hypothesis — "a fence counted while `createExportable`/`importFD`
  failed" — is disproved.**
* **The producer stores an unvalidated sync info.**  Shipped
  `libGLESv2_PVR_MESA.so.1.17.4948957`, the 1.8 `AttachTextureDependency` at
  **`0xba80`** (nearest exported symbol `glDrawElements`; the binary is
  stripped, so the identification is by shape): de-duplicates on
  `[entry + 20]`, caps the count at 32 (`cmp r5,#32`), then
  `str.w r1,[r7,r5,lsl #2]` and `str r2,[r7,#0x22a4]` — **no branch rejects a
  zero `hKernelSyncInfo`**.
* **The consumer copies it unchecked.**  Shipped `libsrv_um.so.1.17.4948957`
  `SGXKickTA` (`0xaa3c`) at **`0xb2f2`**: `ldr r1,[r1,#20]` (the handle) →
  `sCCBKick.ahSrcKernelSyncInfo[i]`, then `str.w ip,[r5,#500]` (the count) —
  **no validity check**.  A zero handle reaches the KM as slot 0.
* **A zero handle can also originate in the KM.**  The shipped 1.17 KM's
  `PVRSRVMapDmaBufBW` allocates the sync-info handle with
  **`PVRSRVAllocSubHandleNR`** — the no-return-value macro — and **opens no
  handle batch** (`NEW_HANDLE_BATCH_*` is used by `AllocDeviceMem`, `MapDevMem`,
  `MapDevClassMem`, `WrapExtMem`, the SGX context regs and the shared-PB calls,
  not here).  `PVRSRVAllocSubHandle` sets `*phHandle = IMG_NULL` on entry, so a
  failed allocation silently leaves 0 and the map still returns success.  Its
  `NO_SYNCOBJ` arm instead publishes a **NULL pointer** (would fault, not give 0).
* **The struct offsets were measured, not assumed.**  The shipped headers
  compiled for the **unit's own 32-bit ABI** give `hKernelSyncInfo +20`
  (`PVRSRV_CLIENT_SYNC_INFO`, size 24) and `psClientSyncInfo +24`
  (`PVRSRV_CLIENT_MEM_INFO`, size 44).  A host 64-bit build prints `+24`/`+40` —
  **wrong for the target**, and it would have decoded the wrong instruction.
* **The 1.17 `sgx-ddk-um` package ships blobs only.**  `local/work/
  sgx-ddk-um.tar.gz` contains `dbm/`, `pvrsrvinit/` and the headers, and the
  GLES/EGL/`libsrv_um` are prebuilt `.so`s.  So the fix is a **binary patch**,
  not a source rebuild.
* **The patch works and is deployed.**  `tools/bench/gpu/gles2-srcsync-guard.py`
  writes 12 bytes at `0xba88..0xba93` — `ldr r6,[r1,#20]` moved up, plus
  `cbz r6, baa4` — leaving the de-dup loop (`ba94..baa2`) and the store path
  (`baaa..bac8`) byte-identical.  Stock `ce00fb37…` → patched **`5727eaa7…`**
  (same size); stock kept as `…so.1.17.4948957.stock-s92`; `--undo` round-trips
  byte-identically.  Installed atomically, confirmed by md5 on both sides.
* **No handle error of any kind** in two full Kumo runs: no `e=149`, `150` or
  `151`, no `SGXKickSubmit: failed call to SGXDoKick`.  In the four previous
  sessions that line defined the run.  The defect is fixed.
* **The desktop is unregressed**: SGX540, `catacomb`/`tabula`/`epitaph` on dev
  129, `catacomb` in `do_epoll_wait` at idle (the healthy baseline — verified with
  no Kumo running), 0 `PVR_K:(Error)` on every boot after the patch.
* **The page still does not composite, and the wedge CHANGED.**  `catacomb` now
  **spins**: `wchan` 0, ~39 % of one core, `/proc/PID/syscall` = 54 (`ioctl`)
  about half the samples, fd 27 (`/dev/dri/renderD129`), command `0x401c6440` =
  `DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE)`, returning `0xb`
  (EAGAIN).  `epitaph` freezes (0 draws in 8 s), `grim` hangs and has to be
  killed.  **0 `PVR_K:(Error)`, 0 DSI errors, no `HWRecoveryResetSGX`.**
* **Five `reboot -f`** — three to load the patch, two to clear the wedges.
  `BOOTCTR_FCTRY` `0x30 → 0x2c`.

## Two patch designs rejected before one was deployed (important)

1. **Deleting `ba94`/`ba96` as "slack".**  Those are the de-dup loop's
   `cmp r3,r5` / `beq.n baaa`.  Removing them makes the dedup read past the end
   of the array.
2. **Dropping `cbz r5, bac6` as redundant with the loop's own compare.**  It is
   not: the loop reads `array[0]` *before* its first compare, so with
   `count == 0` it reads an element that does not exist — the first-ever entry on
   a fresh surface.

Both were caught by modelling the control flow over seven input classes before
anything was written to the unit.  The tool now refuses to write unless its
output disassembles (real objdump) to the documented listing **and** the model
shows only the zero-handle cases change.

## Inferred (reasoning from evidence, not directly measured)

* **The busy retry is a different defect from the source-sync one, and probably
  kernel-side.**  Strength: moderate.  The command is the pvr *bridge* ioctl, not
  a kick; the return is EAGAIN; there is no `PVR_K` error.  The likeliest class
  is a bridge command whose resource is exhausted (the same family as the
  unchecked `PVRSRVAllocSubHandleNR`), but that is not measured yet.
* **The patch is not the cause of the new wedge — it removed the old one.**
  Strength: moderate-to-strong.  The old symptom (a refused kick → a
  never-signalled fence → `LinuxEventObjectWait`) is gone; what remains is the
  next failure in the chain, now visible because the first no longer masks it.
* **A "disable dmabuf" WPE build is not the fix.**  Strength: strong — every
  `RenderTargetShareableBuffer` (including `RenderTargetSHMImage`) creates and
  imports fences, so the dependency is not removed by removing dmabuf.

## Dead ends and wrong assumptions (valuable)

* **The handoff's leading hypothesis was wrong, and it was the first thing
  checked.**  Three sessions of inference had converged on WPE counting a fence
  whose export/import failed.  The source says WPE waits on failure.  Recorded so
  it is not re-tried.
* **A 64-bit host build of the offset probe is a trap.**  It printed
  `hKernelSyncInfo +24`, which would have pointed at the wrong instruction in the
  disassembly.  The header must be compiled for the target ABI (or, better, run
  on the unit).  Trap 452 applied to a struct offset.
* **The DDK 1.8 drop is not the code we run** (trap 463).  It matched the shipped
  binaries instruction-for-instruction on these two functions, but the claim is
  backed by the 1.17 disassembly, not by the drop.
* **Two patch drafts were wrong and were caught before deployment** — see above.
  This is why the tool verifies itself.

## Unknown / open questions

* **Which bridge command returns EAGAIN** and why.  *Settle with:* read the
  `PVRSRV_BRIDGE_PACKAGE` at the pointer `/proc/PID/syscall` reports
  (`0xbea64e2c` on the wedged run) and take its `ui32BridgeID`; compare with a
  healthy client.  No boot needed.
* **Whether the KM half is also required.**  *Settle with:* report 298 §7's
  instrument 4 (a PID-gated `PVR_DPF` in `PVRSRVMapDmaBufBW`).
* **Whether a page ever composited before the spin.**  Not confirmed visually
  (the operator saw gray) and `grim` could not capture; the host log shows the
  page fetched and 8 dev-129 clients from the web process, but no frame evidence.
* The `7a-*` non-GPU items are unchanged (CPU supply, PID-1 affinity, USB
  teardown, GEM growth, DPMS binding, `pvr-dbmfix` packaging).

## Superseded / uncertain

* **"The bug is a fence counted while `GLFence::createExportable()`/
  `importFD()` failed"** (HANDOFF-91 §0d, STATE, ROADMAP) — disproved by the
  WPE source read.  Current: report 298, this note, STATE's NEXT paragraph.
* **"The KM is exonerated"** (session 91) — true of the *handle lookup*
  machinery (`catacomb` exercises it), but **not** of `PVRSRVMapDmaBufBW`, which
  has a separate unchecked-allocation defect.  Keep the two apart.
* **"Patch the producer and it should render the page."**  The first half is
  right and is done; the second is false.  The source-sync defect was real and is
  fixed; it was not the last gate.
* **"The wedge is always `catacomb` blocked in `LinuxEventObjectWait`."**  True
  before the patch; after it the wedge is a *spin* in the bridge ioctl.  Tell
  them apart by `catacomb`'s `wchan` (pathname vs `0`) and `/proc/PID/syscall`.

## Artefacts produced

* **`tools/bench/gpu/gles2-srcsync-guard.py`** — the patch tool: verifies its own
  output with the project toolchain's objdump, models the control flow over seven
  input classes, refuses on any mismatch, and `--undo` restores exactly.
* **Report 298**, `docs/reports/298-kumo-srcsync-source-read-2026-12-07.md` — the
  analysis, the instruction sequences, the measured offsets, and §10 the patch
  with the two rejected drafts and the result.
* **Capture `docs/captures/kumo-srcsync-guard-run-2026-12-07.txt`** — the runs,
  the wedge state, the ioctl decode and the bench values.
* **Trap 477** in `KNOWN-ISSUES.md` §2 — a count/array pair must be validated at
  the producer, and a struct offset must be measured on the target ABI.
* **Device-side: one file replaced** — `libGLESv2_PVR_MESA.so.1.17.4948957`
  (`ce00fb37…` → `5727eaa7…`), stock preserved alongside as `.stock-s92`.
  Rollback is a `cp` of that file, or `--undo`.  **No flash, no module change, no
  RPMB/NVRAM/MCT write.**

## Bench at the close (read on the unit — all three media identities re-read this session)

| item | value |
|---|---|
| OS | Linux `7.3.3 #5 SMP` (`Thu Nov 26 07:02:43 -03 2026`, `armv7l`), `PRETTY_NAME="Nura edge"`; musl (`/lib/ld-musl-armhf.so.1`); `/dev/loop0 on / type ext4 (rw,relatime,nobarrier)` |
| **GLES lib** | **`5727eaa7…`** (patched); stock **`ce00fb37…`** as `.stock-s92` |
| region 0 | **`0x02C1DDC2`**, sha256 **`70474c01…`** — re-read from media this session at raw `0x8100000`; first bytes `fe 01 00 ea`, trailer ends `1f 2d c8 d7 c2 dd c1 02` |
| region 1 | **`20a5edd3…`** — re-read from media this session at raw `0x29000000` (`dd bs=1M skip=656 count=64`) |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G — ext4 magic `53ef` and UUID `aed244ce…` re-read at raw `0x49000438` / `0x49000468` |
| `BOOTCTR_FCTRY` | **`0x2c`** (`pbrpmb: topup: 0x2c >= threshold 0x1e, no write`) — health check |
| GPU | `pvrsrvkm`; `card1`/`renderD129`; clients `catacomb`×2, `tabula`×2, `epitaph`×2, `elogind`×1; 0 `PVR_K:(Error)` |
| module | `1b561565…` (working GEM build); the instrumented modules are gone |
| Mesa | `libgbm.so.1.0.0` `3b95d1b8…` |
| desktop | SGX540, `epitaph: GL renderer "PowerVR SGX 540"`, `catacomb` in `do_epoll_wait` |
| net | `usb0` `169.254.0.1/16` UP, dropbear up (**3** procs); **`wlan0` UP and associated** `192.168.0.231/24` |
| panel / battery | `connected`, `bl_power` 0; `Full`, 100 %, **4.152 V** |
| user state | Kumo **not** running |

The three media identities above were re-read **in this session**, not carried:
region 0 with `dd if=/dev/mmcblk1 bs=1M skip=129 count=10 | head -c 10450520 |
sha256sum` (equals `boot/chainloader/kernel.img`), region 1 with
`dd bs=1M skip=656 count=64 | sha256sum`, hd3 with a 2-byte read at raw
`0x49000438` (`53 ef`) and a 16-byte read at `0x49000468` (the UUID).
