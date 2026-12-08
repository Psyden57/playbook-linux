# Current state

## Current state — 2026-12-07 (session 92 close: the zero-handle guard is deployed)

**Bench at the session-92 close — every value below read on the unit this
session, after the last `reboot -f`, with the patched GLES driver installed.**

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #5 SMP`, `armv7l`)**, `PRETTY_NAME="Nura edge"` — **not** TabletOS.  **No restore required.**  `/dev/loop0 on / type ext4 (rw,relatime,nobarrier)` |
| region 0 | **`0x02C1DDC2`** — **measured this session.**  Read from media at raw `0x8100000` (`dd bs=1M skip=129 count=10 \| head -c 10450520`): sha256 **`70474c0169c8771a29cfa2cf9edea2e196e4d725becd5706b01d23a5bf205975`**, **identical to `boot/chainloader/kernel.img`**; first bytes `fe 01 00 ea`; 10 450 520 B; trailer ends `1f 2d c8 d7 c2 dd c1 02` ⇒ magic `0xD7C82D1F`, CRC **`0x02C1DDC2`** |
| region 1 | **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — **measured this session** at raw `0x29000000` (`dd bs=1M skip=656 count=64`); ext4 magic `53ef` at `+0x438` |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G; measured this session — ext4 magic `53ef` and UUID `aed244ce021b4bd8903105c4a56dd213` at raw `0x49000438` |
| `BOOTCTR_FCTRY` | **`0x2c`** — `pbrpmb: topup: 0x2c >= threshold 0x1e, no write`.  Health check only; `/init` tops it up below `0x1e`.  **Five `reboot -f` this session** (three to load the patch, two to clear wedges) |
| CPU | `nproc` 2 |
| GPU | `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; `card1`/`renderD129` = the closed driver, `card0`/`renderD128` = omapdrm; **0 `PVR_K:(Error)`** |
| module | **`1b56156591cf0d10a54b4cced306b94c`** (the working GEM build); the session-91 instrumented modules are gone |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa776110534e9fd6df7fdb615c1`** (the zero-handle guard, report 298 §10).  **Rollback:** stock is on the unit as `…so.1.17.4948957.stock-s92` = **`ce00fb378c0efc99d4974333c9cc8e18`** (`cp` it back), or `tools/bench/gpu/gles2-srcsync-guard.py --undo` |
| Mesa | `libgbm.so.1.0.0` **`3b95d1b8136797b12eeef8508c70b802`** (the session-90 patched pair) |
| desktop | **SGX540** — `epitaph: GL renderer "PowerVR SGX 540", version "OpenGL ES 2.0 build 1.17@4948957"`; clients `catacomb`×2, `tabula`×2, `epitaph`×2, `elogind`×1; `catacomb` in `do_epoll_wait` at idle (the healthy baseline) |
| net | `usb0` `169.254.0.1/16` **UP** (the bench link, `PB_LINK=usb`); dropbear up (**3** procs).  **`wlan0` UP and associated this boot** (`192.168.0.231/24`) — read it every time, never inherit |
| panel | `card0-LVDS-1` `connected`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.152 V** (`VOLTAGE_NOW=4152000`) |
| Kumo | **not running** |

**No restore is required.**  The unit is on the image the project wants; the
factory counter is above threshold and self-replenishes.

**The one device-side file this session changed** is
`/usr/lib/libGLESv2_PVR_MESA.so.1.17.4948957` (`ce00fb37…` → `5727eaa7…`), with
the stock copy preserved beside it.  Nothing else is modified: **no flash, no
module change, no RPMB/NVRAM/MCT write.**

**THE pvr RENDER NODE NOW EXPORTS — the buffer wall is gone; the browser is not
yet** (session 90).  `gbm_bo_create(GBM_BO_USE_RENDERING)` on `renderD129`
returns `fd_for_plane0=6, gbm_bo_get_fd=7`, exactly 1.000× at 1024×600
(2 457 600 B) and 1024×515 (2 109 440 B).  The full WebKit sequence —
GBM BO → `gbm_bo_get_fd_for_plane` → `eglCreateImage(EGL_LINUX_DMA_BUF_EXT)` →
`glEGLImageTargetTexture2DOES` → complete FBO → clear — passes 3/3 with the
**installed** libraries (no `LD_LIBRARY_PATH`).  **Kumo has since been run** and
the page is still gray, on a different fault (§ NEXT, below).

How it was done, and what each layer was:

1. **Mesa `gbm_dri`** (`0002-gbm-dumb-buffer-on-render-node.patch`): opens the
   matching **primary** node once, allocates dumb buffers through it (DRM core
   refuses `CREATE_DUMB` to any render client with `EACCES`), skips `map_dumb`
   on that path, and PRIME-exports the handle through the fd that owns it.  A
   `RENDERING`-only request is diverted there; `SCANOUT`/`CURSOR`/
   `RENDERING|SCANOUT` keep the DRI-image path, so the compositor is untouched.
2. **`libdbm`** (`kernel/vendor/dbm-1.17.4948957/dbm.c`): it accepted only the
   `omapdrm` driver name; now also `pvr`.  It also asked for `bpp=8`, which the
   pvr `dumb_create` refuses — now `bpp=32, width=bytes/4`.  And
   `cpu_access_prepare` now uses `get_primary_fd()` like `buffer_get_fd` does.
   Measured: exact 1.000× allocations on both pvr nodes.
3. **The DDK userspace was NOT the lever for the *render node*.**  `PVRDRIGetDeviceTypeFromFd`
   returns **3** for a pvr render node (`strcmp(name,"pvr")==0` ⇒ 3, else 2) and
   the type-3 branch deliberately skips `dbm_device_create`, so its screen has no
   dbm device there.  Forcing it to 2 collapses both arms and **breaks `card1`**
   (measured).  **But this does not make the userspace untouchable** — session 91
   found a genuine defect *in* the userspace (see NEXT), and DECISIONS §141
   permits patching the 1.17 pvrports userspace.  Keep the two findings apart:
   the type-3 gate is vendor design and must not be forced; the source-sync
   handle is a bug and should be fixed.

**`libgbm` and `libEGL_amber` are a matched pair.**  The EGL platform code
compiles `struct gbm_dri_device`/`gbm_dri_bo`, so installing one without the
other segfaults in `eglInitialize`.  Both ship in the same APK; install the
package, not individual files.

**The desktop is unregressed:** `catacomb`/`tabula`/`epitaph` on dev 129, panel
`On`, `bl_power` 0, 0 `PVR_K` errors, and a fresh client still renders
(CPU-verified dumb-buffer readback).

**NEXT: the zero-handle guard is DEPLOYED and the handle error is GONE — the
remaining wedge is a busy retry in the pvr bridge.**  The history in one line:
session 91 found the symptom (`WPEWebProcess` kicks with `ui32NumSrcSyncs = 1`
and `ahSrcKernelSyncInfo[0] = 0` → `e=149`); session 92 read the source, found
the defect is an **unvalidated sync-info handle** in the DDK userspace, patched
the producer, and deployed it.

* **The defect** — the shipped `libGLESv2_PVR_MESA` `AttachTextureDependency`
  (1.8 name; the 1.17 binary is stripped) stored a sync info and bumped
  `ui32NumSrcSyncs` with **no check that `hKernelSyncInfo` is non-zero**, and
  `libsrv_um` `SGXKickTA` copied it unchecked into the kick.  A second origin
  exists in the KM (`PVRSRVMapDmaBufBW` allocates the handle with the
  no-return-value `PVRSRVAllocSubHandleNR` and opens no handle batch).
* **The patch, installed on the unit** — `tools/bench/gpu/gles2-srcsync-guard.py`
  writes 12 bytes at `0xba88..0xba93`: `ldr r6,[r1,#20]` moved up and a
  `cbz r6, baa4` that returns without storing.  `libGLESv2_PVR_MESA.so.1.17.4948957`
  is now **`5727eaa7…`**; the stock file is kept as `…so.1.17.4948957.stock-s92`
  (**`ce00fb37…`**) and `--undo` restores it byte-identically.
* **Measured: no handle error of any kind** across two full Kumo runs — no 149,
  150, 151 and no `SGXKickSubmit` failure.  The desktop is unregressed (SGX540,
  `catacomb`/`tabula`/`epitaph` on dev 129, 0 `PVR_K:(Error)`).
* **BUT the page still does not composite, and the wedge has CHANGED.**  It is no
  longer a blocked fence: `catacomb` now **spins** — wchan 0, ~39 % of a core,
  half its samples in `ioctl` on fd 27 (`/dev/dri/renderD129`) command
  `0x401c6440` (= `DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE)`)
  returning `0xb` **EAGAIN**.  `epitaph` freezes and `grim` cannot complete.
  **No kernel-side error accompanies it.**

**So the next question is a fresh one:** why does the compositor busy-retry in
`PVRSRV_BRIDGE_PACKAGE` with EAGAIN after Kumo's first frames?  Capture
`docs/captures/kumo-srcsync-guard-run-2026-12-07.txt` has the fd, command,
return code and CPU profile.  Full analysis and both rejected patch drafts:
**report 298** (`docs/reports/298-kumo-srcsync-source-read-2026-12-07.md`).

**The wedge victim and form vary.**  Before the patch it was a *blocked* fence in
`LinuxEventObjectWait` (system compositor usually, the web process's
`ThreadedCompositor` once); after it, the *spin* above.  Both have **0**
`HWRecoveryResetSGX` and **0** DSI errors, and `reboot -f` clears both; closing
Kumo is never needed.  Tell them apart by `catacomb`'s `wchan` (a pathname =
blocked; `0` = spinning) and by `/proc/PID/syscall`.

Captures: `docs/captures/kumo-srcsync-guard-run-2026-12-07.txt` (the patched
runs), `kumo-null-srcsync-2026-12-06.txt` (the symptom), `kumo-kick-values-2026-12-06.txt`,
`kumo-kick-field-2026-12-06.txt` (values are `%p` hashes; trap 475).  Analysis:
report 298 (session 92) and `docs/contradictions/kumo-handle-type-mismatch.md`.

**And closing Kumo wedges the GPU** (trap 472): the operator swiped the window
away and `HWRecoveryResetSGX` looped with `SGXInitialise failed (24)` =
`DEVICE_REGISTER_FAILED`, with no panic escape compiled in for omap4.  Only
`reboot -f` clears it.  Capture: `docs/captures/kumo-render-node-2026-11-30.txt`.

**Device-side files deployed in session 91 — both reverted.**  Two instrumented
`pvrsrvkm` modules were installed for one boot each (`04d4f4ac…` and
`aa9db39a…`) and the working build restored (`1b561565…`), `depmod -a 7.3.3`
re-run.  The tree's `bridged_sgx_bridge.c` and `handle.c` are byte-identical to
their pristine copies (`79cc8c7e…`, `677c8fe7…`) with 0 instrument strings —
**verified by grepping the tree at wrap-up, because the first revert restored
only the module.**  The working module is kept on the unit as
`…pvrsrvkm_omap4_sgx540_120.ko.work-s91`.  Session 90's
`mesa-pvr-dri-classic` replacement and its stock-`libgbm` backup remain in place.
