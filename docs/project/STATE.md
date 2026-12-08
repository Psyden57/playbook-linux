# Current state

## Current state — 2026-12-08 (session 93 close: Kumo PARKED; the desktop UI moves to Cheip OS)

**OPERATOR DIRECTION (session 93): the next session switches the desktop UI from
`catacomb` to Cheip OS** (`github.com/cheipstudio-cmyk/cheip-os`, GPL-3.0, Rust +
Slint on mainline Linux + Nura/postmarketOS).  **The Kumo/WebKit-on-SGX line is
PARKED** — see ROADMAP **7a-cheip**, DECISIONS **§145**, HANDOFF **§0e** and
report **299**.  Why it is expected to work where catacomb does not: Cheip draws
through Slint's `i-slint-backend-linuxkms` — **direct DRM/KMS, no compositor** —
so the Wayland/`wl_drm`/PRIME path that carries every fault since session 88 is
never entered.  The guard, Mesa and libdbm deployments below **stay** and are
still live.

**Bench at the session-93 close — every value below read on the unit this
session, after the last `reboot -f`, with the patched GLES driver installed.**

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #5 SMP`, `armv7l`)**, `PRETTY_NAME="Nura edge"` — **not** TabletOS.  **No restore required.**  `/dev/loop0 on / type ext4 (rw,relatime,nobarrier)` |
| region 0 | **`0x02C1DDC2`** — **not re-read in session 93** (no flash, no media write; stands as session 92 measured it from media at raw `0x8100000`).  sha256 **`70474c0169c8771a29cfa2cf9edea2e196e4d725becd5706b01d23a5bf205975`**, **identical to `boot/chainloader/kernel.img`**; 10 450 520 B; magic `0xD7C82D1F` |
| region 1 | **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — **not re-read in session 93**; session-92 read at raw `0x29000000` |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G — **not re-read in session 93**; session-92 read the ext4 magic `53ef` and UUID `aed244ce021b4bd8903105c4a56dd213` |
| `BOOTCTR_FCTRY` | **`0x28`** — `pbrpmb: topup: 0x28 >= threshold 0x1e, no write`.  Health check only; `/init` tops it up below `0x1e`.  Session 93 spent **four** boots (`0x2c → 0x28`: two wedge captures, the instrumented run, the closing boot) |
| CPU | `nproc` 2 |
| GPU | `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; `card1`/`renderD129` = the closed driver, `card0`/`renderD128` = omapdrm; **0 `PVR_K:(Error)`** |
| module | **`1b56156591cf0d10a54b4cced306b94c`** (the working GEM build); the session-91 instrumented modules are gone |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa776110534e9fd6df7fdb615c1`** (the zero-handle guard, report 298 §10).  **Rollback:** stock is on the unit as `…so.1.17.4948957.stock-s92` = **`ce00fb378c0efc99d4974333c9cc8e18`** (`cp` it back), or `tools/bench/gpu/gles2-srcsync-guard.py --undo` |
| Mesa | `libgbm.so.1.0.0` **`3b95d1b8136797b12eeef8508c70b802`** (the session-90 patched pair) |
| desktop | **SGX540** — `epitaph: GL renderer "PowerVR SGX 540", version "OpenGL ES 2.0 build 1.17@4948957"`; clients `catacomb`×2, `tabula`×2, `epitaph`×2, `elogind`×1; `catacomb` in `do_epoll_wait` at idle (the healthy baseline) |
| net | `usb0` `169.254.0.1/16` **UP** (the bench link, `PB_LINK=usb`); dropbear up.  **`wlan0` DOWN on the session-93 closing boot** (it has been UP on other boots) — DHCP, read it every time, never inherit |
| panel | `card0-LVDS-1` `connected`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.151 V** (`VOLTAGE_NOW=4151000`) |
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

**NEXT: the wedge is NAMED — the compositor is in `EVENT_OBJECT_WAIT` (bridge
id 73) on a GPU fence that is never signalled; the `EAGAIN` was not a bridge
return.**  The history in one line: session 91 found the symptom
(`WPEWebProcess` kicks with `ui32NumSrcSyncs = 1` and `ahSrcKernelSyncInfo[0] =
0` → `e=149`); session 92 read the source, patched the **unvalidated sync-info
handle** in the DDK userspace (the guard, `5727eaa7…`) and deployed it; session
93 named the remaining fault.

* **The guard is deployed and works.**  No handle error of any kind (no 149,
  150, 151) and the desktop is unregressed (SGX540, 0 `PVR_K:(Error)`).
* **The remaining fault, instrumented (session 93, a boot-time post-return
  logger in catacomb — see the capture).**  The compositor stops inside
  **`EVENT_OBJECT_WAIT` (bridge 73)** and the desktop/page freeze; 0
  `PVR_K:(Error)`, 0 `HWRecoveryResetSGX`, 0 DSI errors, every DRM handle still
  held.  Crucially, **its `SGX_DOKICK` (90) is NEVER refused** — every kick
  returned `eError=0 (OK)` on every instrumented run.  The wait itself returns
  both `eError=0 (OK)` and `eError=9 (PVRSRV_ERROR_TIMEOUT)`; the timeouts are
  the "fence never advanced", measured directly.
* **The wedge has THREE states** (all with the arms in place); tell them apart
  by CPU ticks and `grep 147 /proc/interrupts`, **not** by `wchan` alone (the
  first and third both report `LinuxEventObjectWait`):
  * **healthy, no Kumo** — `catacomb` idle-blocked, IRQ 147 ~13/s;
  * **blocked fence** — `state=S`, 0 % CPU, **IRQ 147 0/s**, waits return
    `TIMEOUT`; the last kick was ~150 s earlier and no new one is issued;
  * **interrupt storm** — `state=R`, ~49 % CPU, **IRQ 147 13 000–26 000/s**,
    waits return `OK` instantly (the MISR signals the global event object on
    every interrupt, so the wait never blocks).  This is the form that matches
    session 92's "spins in ioctl".  Trap-423/424 class, but **sustained** — the
    kernel did not disable IRQ 147 here.
* **The `EAGAIN` is corrected, twice over.**  The bridge ioctl **cannot** return
  a positive `0xb`: `BridgedDispatchKM` forces `err = 0` for a completed
  dispatch and puts the failure in `eError`; every instrumented call returned
  `ret=0`; the only `-EAGAIN` in the KM is `PVRMMap` (`.mmap`); enum 11 is
  `INVALID_SWAPINTERVAL`, not RETRY (24).  Trap 479.  The earlier
  `eError=6 (INVALID_DEVICE)` on a kick was a **mid-flight** OUT read (the
  previous call's result) and is withdrawn.

**So the next question is:** with the kick returning OK and the wait timing out,
the fence is **not being advanced by a kick that succeeded** — so the fault is on
the *consume/target* side, not a rejected submit.  Cheapest: one boot that first
`grep 147 /proc/interrupts` (which form) and then a **pid-gated `PVR_DPF` in
`SGXDoKickBW`** printing `hDevCookie` and the kick's `sCCBKick` target handles,
paired with a `PVR_DPF` in `LinuxEventObjectWait` printing `(handle, timestamp,
timeout)` to show the same object never advancing.  Tools:
`tools/bench/gpu/pvr-bridge-probe.py`, `pvr-bridge-ids.sh`,
`pvrbridgelog.c`, `pvrclear.c`.

**The wedge victim and form vary.**  Before the session-92 patch it was a
*blocked* fence in `LinuxEventObjectWait` (system compositor usually, the web
process's `ThreadedCompositor` once); with it, session 92 saw the *spin* above,
and session 93 saw the *blocked* form again in the tokened wait.  Both have
**0** `HWRecoveryResetSGX` and **0** DSI errors, and `reboot -f` clears both;
closing Kumo is never needed.  Tell them apart by `catacomb`'s `wchan` (a
pathname = blocked; `0` = spinning) and by `/proc/PID/syscall`.

Captures: `docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt` (session
93: the blocked form, the named bridge command and the event-object path),
`kumo-srcsync-guard-run-2026-12-07.txt` (the patched runs),
`kumo-null-srcsync-2026-12-06.txt` (the symptom), `kumo-kick-values-2026-12-06.txt`,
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
