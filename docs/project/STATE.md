# Current state

## Current state — 2026-12-06 (session 91 close)

**Bench at the session-91 close — every value below read on the unit after the
last `reboot -f`.**

| item | value |
|---|---|
| OS | Linux **7.3.3** `#5 SMP`, `Nura edge` — **not** TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — **no flash.**  Read from media at the session-91 close (`dd if=/dev/mmcblk1 bs=1M skip=129 count=10 \| head -c 10450520`): sha256 **`70474c0169c8771a29cfa2cf9edea2e196e4d725becd5706b01d23a5bf205975`**, **identical to `boot/chainloader/kernel.img`** (10 450 520 B, magic `0xD7C82D1F`) |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — re-read from media this session (`dd bs=1M skip=656 count=64`); no flash |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G; verified this session by ext4 magic `53ef` at `0x49000438` and UUID `aed244ce021b4bd8903105c4a56dd213`; `/dev/loop0` ext4 rw, 122191872 sectors, 1009 MB used |
| `BOOTCTR_FCTRY` | **`0x31`** (`pbrpmb: topup: BOOTCTR_FCTRY at block 0x3a record@196 = 31000000`, `0x31 >= threshold 0x1e, no write`) — health check only; `/init` tops it up below `0x1e` |
| CPU | `nproc` 2, PID 1 affinity mask `3` |
| GPU | `56000000.gpu` bound to **`pvrsrvkm`** (closed driver), `card1`/`renderD129`; desktop on the **SGX540**, 8 clients on dev 129, **0 `PVR_K:(Error)`**, **0 DSI errors** on the closing boot |
| module | **patched** `pvrsrvkm_omap4_sgx540_120.ko` md5 **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B) + `drm_dma_helper`; stock kept as `…ko.stock-0x56e` (`56eac1ba…`), working copy as `…ko.work-s91` |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; `powervr-open.conf` is gone |
| **Mesa** | **`mesa-pvr-dri-classic` 21.3.9-r1 REPLACED with the session-90 build**: `libgbm.so.1.0.0` md5 **`3b95d1b8136797b12eeef8508c70b802`**, `libEGL_amber.so.0.0.0` md5 **`a041c092590f1e9150c86b00dcb22b2f`**.  **Rollback:** stock `libgbm` kept as `/usr/lib/libgbm.so.1.0.0.stock-s90` — but `libgbm` and `libEGL_amber` are a **struct-ABI pair** (see trap 470), so restore both |
| libdbm | **system copy unchanged** (`fb3b3350…`); the session-90 source fixes are in the tree, **not deployed** |
| net | `usb0` `169.254.0.1/16` **UP**, dropbear running (3 procs).  **`wlan0` DOWN** — DHCP, read it |
| panel | `card0-LVDS-1` `connected`, dpms `On`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.146 V** |
| GEM | **not read in session 91** — `dri/1/gem` does not exist on this build.  Session-90 figures: 8 objects / 14 725 120 B, largest 2 457 600 B (1.00× a frame).  The **8 clients** on dev 129 are a client count, not GEM objects |
| user state | Kumo **not** running |

**No restore is required.**  The unit is on the image the project wants; the
factory counter is above threshold and self-replenishes.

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

**NEXT: the bug is found, and it is in USERSPACE — the web process sends a
NULL source-sync handle.**  Session 91 instrumented `handle.c` (every `SYNC_INFO`
alloc/free) *and* the kick together:

```
S91LIFE KICK  pid=1818 nsrc=1 s0=0 s1=0 s2=0
S91LIFE FAILED at ahSrcKernelSyncInfo[0] (h=0 e=149)
```

* `pid 1818` = **`WPEWebProcess`**.  The kick declares
  **`ui32NumSrcSyncs = 1`** and sets **`ahSrcKernelSyncInfo[0] = 0`** — a
  **NULL**.
* **No `ALLOC` in the entire log ever produced `h=0`**
  (`INDEX_TO_HANDLE(i) = i + 1`), so `HANDLE_TO_INDEX(0) = 0xFFFFFFFF` ⇒
  `e=149` `INDEX_OUT_OF_RANGE`.  **4** such kicks, **4** failures; every
  `nsrc=0` kick passed.
* **The KM is exonerated:** in the same log `catacomb` allocates real
  `SYNC_INFO` handles (`18/22/24/66/68/6a/6c`) and kicks with real source syncs
  (`0x122`–`0x13a`, `nsrc` 1–2) throughout, **never failing**.
* The three earlier error codes (149/150/151) are **one userspace defect** with
  whatever value happened to occupy that slot.

**So the remaining work is in userspace** — `libsrv_um`/`libpvr_dri_support` or
WPE's `AcceleratedSurface` fence path — not in the driver, not in Mesa's buffer
path, and not in the DDK's handle machinery.  The leading hypothesis is a fence
whose `eglCreateSyncKHR`/import failed while `ui32NumSrcSyncs` was already
incremented.  **No bench time is needed for the next step: read
`AcceleratedSurface.cpp`'s `sync()`/`willRenderFrame()` and `SGXKickTA` in
`libsrv_um`.**

**The wedge victim varies** (system compositor in most runs, the web process's
own `ThreadedCompositor` in one), always in `LinuxEventObjectWait` on the refused
kick's fence, with **0** `HWRecoveryResetSGX` and **0** additional DSI errors.
`reboot -f` clears it; closing Kumo is never needed.

Captures: `docs/captures/kumo-null-srcsync-2026-12-06.txt` (**the answer**),
`kumo-kick-values-2026-12-06.txt`, `kumo-kick-field-2026-12-06.txt` (values are
`%p` hashes; trap 475).  Analysis and the next step:
`docs/contradictions/kumo-handle-type-mismatch.md`.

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
