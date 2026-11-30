# Session 89 (absolute; Linux-era 83) — the closed PowerVR stack is unparked and the desktop renders on the SGX540

> Numbering: absolute `89` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 83**
> (`absolute = Linux-era + 6`).  Continues session 88, which parked and archived
> the open stack and made the closed stack the active route (DECISIONS §140).

Date: 2026-11-29 (local; the session ran past midnight UTC).  Unit state at the end: **Linux 7.3.3 `#5 SMP`** on hd3,
region 0 **`0x02C1DDC2`** (no flash), region 1 `20a5edd3…`, hd3 `5d3eac8f…`,
`BOOTCTR_FCTRY` topped to **`0x32`**, GPU bound to the **closed**
`pvrsrvkm_omap4_sgx540_120`, desktop on the SGX540, panel `connected`/`On`.

## Goal of this session

HANDOFF-88 §0d: **step 1 — unpark the closed PowerVR stack** (`rm
/etc/modprobe.d/powervr-open.conf`, `reboot -f`, read `lsmod` / `/dev/dri/` /
`dmesg` / the renderer / the panel), then step 2 — the browser.  The operator
shortened it: "Just switch to the closed stack, the open stack is not really
functional" — so the open-stack baseline arm was skipped and the unpark was done
directly.

## Confirmed (measured, read in a file, or seen on the bench)

* **Trap 461's control, re-run before spending a boot.**  The installed closed
  module against the live `powervr_sgx.ko`: `module_layout` **`0x4b198d2a` on
  both**; 174 vs 241 versioned symbols with **77 shared, 77 CRC-identical, 0
  mismatches**; **0** `pvr*` imports in the closed module; vermagic
  `7.3.3 SMP mod_unload modversions ARMv7 p2v8`.  So the module is loadable and
  self-contained — the block had to be a load-path one, and it was.
* **The block is TWO things, not one (the session's main correction).**  After
  `rm /etc/modprobe.d/powervr-open.conf` and a `reboot -f`, the module loaded but
  **did not bind**: `lsmod` showed `pvrsrvkm_omap4_sgx540_120 286720 0`, and
  `/sys/bus/platform/devices/56000000.gpu/driver` pointed at **`powervr_sgx`**
  (the open driver).  `/proc/cmdline` explains it —
  `modprobe.blacklist=pvrsrvkm_omap4_sgx540_120` in the **DTB bootargs**.  That
  suppresses udev's **alias** autoload from the DT node's `ti,omap4430-gpu`
  compatible, so the open driver (alias `img,powervr-sgx540`) took the device at
  **6.87 s**; `pvrsrvkm`, loaded later by OpenRC's `/etc/init.d/modules` from
  `/etc/modules` **by exact name** (which bypasses the cmdline blacklist — trap
  381), arrived at **~28 s** into an owned device and sat at refcount 0.
* **The device node is compatible with both drivers** — measured on
  `/sys/firmware/devicetree/base/ocp/target-module@56000000/gpu@0`:
  `ti,omap4430-gpu` **and** `img,powervr-sgx540`; `modalias` =
  `of:NgpuT(null)Cti,omap4430-gpuCimg,powervr-sgx540`.  So which driver wins is
  purely a **boot-order** question, which is why the fix is to reorder, not to
  flash.
* **The no-flash fix that worked:** a new `/etc/modprobe.d/powervr-closed.conf`
  with `blacklist powervr_sgx` + `install powervr_sgx /bin/false` (verified by
  `modprobe --show-depends powervr_sgx` printing `install /bin/false …` and
  `modprobe -n -v pvrsrvkm_omap4_sgx540_120` printing the real `insmod`), then
  `reboot -f`.  Result: `pvrsrvkm 56000000.gpu: Enabling quirks 00000001`,
  `[drm] Initialized pvr 1.17.4948957 for 56000000.gpu on minor 1`, module
  refcount **7**, `card1` `DRIVER=pvrsrvkm`, driver directory
  `/sys/bus/platform/drivers/pvrsrvkm`.
* **The desktop is on the SGX540 — measured, not inferred from `map_files`.**  All
  three clients (`catacomb` 1742, `epitaph` 1863, `tabula` 1861) map
  `pvr_dri.so` + `libEGL_amber.so` + `libGLESv2_PVR_MESA` and **no**
  `swrast`/`llvmpipe`/`softpipe`; `epitaph` logs
  `GL renderer "PowerVR SGX 540", version "OpenGL ES 2.0 build 1.17@4948957",
  dual-source=false`; its own draw counters show **`render=` 0.4–1.4 ms** and
  `swap=` 0.1–3 ms for a full 1024×585 frame (softpipe was seconds).
  `/sys/kernel/debug/dri/1/clients` lists `catacomb`, `tabula`, `epitaph` (and
  `elogind`), all on dev 129.
* **Closed userspace is healthy:** `PVR_K: UM DDK-(4948957) and KM
  DDK-(4948957) match. [ OK ]` at 24.1 s, started by
  `/etc/init.d/sgx-ddk-um` → `pvrsrvinit` (in `runlevels/default`); my manual
  re-run at 40 s printed `SrvInit: PVRSRVInitSrvConnect failed (129)` only
  because the server was already up.
* **Display and memory are clean:** 0 DSI errors on the boot; panel `connected`,
  dpms `On`, `bl_power` 0; GEM **15 objects / 31 498 240 B**, largest object
  **2 457 600 B** (1.00× one frame — the session-71 libdbm pitch fix is in place
  and the compositor uses it); `PVR_K:(Error)` count **0**; `free` 584 MiB free.
* **`BOOTCTR_FCTRY`**: unreadable at the open (dmesg ring had wrapped at 22.7 h
  uptime — recorded as unknown, not inferred).  The unpark boot read **`0x1d`**
  and `/init` topped it up: `pbrpmb: topup: writing 0x1d -> 0x32 (RPMB counter
  12747)` / `PASS - BOOTCTR_FCTRY = 0x32`.

## The browser — measured, and it is NOT fixed by unparking

Report 275's three probes were re-run against the **closed** nodes:

```
renderD129 [rend] plane_count=1 fd_for_plane0=-1 gbm_bo_get_fd=-1 stride=256
renderD129 [rend] handle_for_plane(0)=0xffffffff  drmPrimeHandleToFD rc=-1
card1      gbm_bo_create -> NULL   (PVRDRIPlaneCreate: Cannot create display
                                    buffer without a display device)
card0/renderD128: fd_for_plane0=6/7                      (omapdrm — exports fine)
```

Two conclusions, both correcting the docs:

1. **The −1 is a property of the CLOSED DDK's GBM, not of the open port.**  The
   desktop displays only because libdbm allocates DRM dumb buffers and exports
   **PRIME handles** (`drmPrimeHandleToFD`), never the GBM plane API.
2. **Session 72 (report 275) was itself run on the closed stack** — its session
   note records region 0 `0x3547D613`, the desktop up on `pvr_dri`.  So the
   canonical docs' "the pvr GBM on the *open* stack" (HANDOFF §5, trap 366 as
   written, DECISIONS §140's premise) was a **bookkeeping error**, not a second
   measurement.  It is corrected in place in all three.

**Consequence for the browser:** unparking buys the desktop, not WebKit.  The
honest options are unchanged and now both land on the same object — get the DDK
(or a replacement) to give its allocated buffer an exportable handle:
route the pvr GBM image allocation through the dumb/PRIME path libdbm uses, or
replace the DDK.  A WebKit-side PRIME fallback remains impossible (there is no
handle to fall back to).

## Continuation — the pvr buffer path, disassembled and probed

The operator asked the right question ("can't we patch it with RE/Ghidra?") and
then corrected the target: the DDK 1.8 drop is a decade old and **not what we
ship**.  Working on the shipped stack instead produced the clearest picture yet.

**The shipped source is obtainable and was verified.**  `local/work/pvrports/
non-free/sgx-ddk-um/APKBUILD` pins `MightyM17/sgx-ddk-um`
`c7dbb0a08424a4fb1c034444b00f10781c4e7108` with sha512 `513daca4…`.  Fetched that
exact tarball and it hashes **`513daca4…`** — byte-identical to what the package
builds from.  In that tree: `dbm/dbm.c` is **source** and is the working path
(`DRM_IOCTL_MODE_CREATE_DUMB` at `:441`, `drmPrimeHandleToFD` at `:333`);
`libpvr_dri_support.so.1.17.4948957` is a **stripped 104,248-byte binary** with
**no GBM/plane source anywhere**.

**The DDK's export getters forward to libdbm — read by disassembly.**
`libpvr_dri_support.so` is Thumb; `arm-linux-objdump -M force-thumb`:

```asm
PVRDRIBufferGetHandle:              PVRDRIBufferGetFd:
  ldr  r3, [r0, #8]                   ldr  r3, [r0, #8]
  ldr  r0, [r3, #20]                  ldr  r0, [r3, #20]
  cbz  r0, fail                       cbz  r0, fail
  b.w  dbm_buffer_get_handle          b.w  dbm_buffer_get_fd
fail: mov r0, #-1                   fail: mov r0, #-1
```

So the DDK does **not** "fail to export": it delegates to libdbm, the very
dumb/PRIME path that works for the desktop.  It returns −1 only because
`[r3+20]` is NULL — there is no dbm object.

**And `PVRDRIBufferCreate` (`0x5c79`) says when there is one:**

```asm
 5cb2: tst.w  sl, #7     ; sl = the DRI image `use` flags
 5cb4: bne.n  5d8e       ; any of SHARE/SCANOUT/CURSOR -> libdbm path
 ...                      ; else: PVRSRVAllocDeviceMem -> device memory, NO dbm
 5d8e: ... dbm_get_buffer_stride_and_size / dbm_buffer_create
 5e12: str r1, [r4, #40] ; [psBuffer+40] = 1 -> getters delegate to libdbm
```

`PVRDRIBufferCreateFromFds` (`0x6211`) is likewise fully implemented, so the
import direction exists too.

**Mesa is the layer that decides, and we compile it.**  `src/gbm/backends/dri/
gbm_dri.c`:

```c
if (usage & GBM_BO_USE_WRITE || dri->image == NULL)
    return create_dumb(...);        /* exportable: bo->handle from CREATE_DUMB */
...
dri_use |= __DRI_IMAGE_USE_SHARE;   /* -> the export-less index path */
```

**Six probes, all run on the closed stack (`tools/bench/gpu/`, README table):**

| probe | result |
|---|---|
| `gbmusage.py` — usage-flag sweep | `RENDERING`/`LINEAR` create but `fd=-1`, `handle=0xffffffff`; every flag that routes to `create_dumb` (`WRITE`, `SCANOUT`) is **rejected** by `create_dumb`'s `is_cursor/is_scanout` guard |
| `pvr-dumb-validate.py` | the omapdrm dumb buffer and its PRIME fd are **real** — `fstat` on the fd reports exactly the dumb size (2,457,600 B) |
| `dumbimport.py` | `CREATE_DUMB` **fails on both pvr nodes** (`card1`, `renderD129`); works on `card0` |
| `importrender.py` | `eglCreateImage(EGL_LINUX_DMA_BUF_EXT)` on pvr → **`EGL_BAD_MATCH` (0x300c)** with **0** `PVR_K` errors (rejected before the DDK) |
| `pvr-dmabuf-formats.py` | not a format issue: XR24, AR24, AB24 all rejected |
| `prime.py` | `drmPrimeFDToHandle` → `rc=-1` on `renderD129` and `card1` |

**The one caveat that matters.**  `importrender.py`'s control was **invalid**:
the omapdrm-side check needs `/usr/lib/xorg/modules/dri/omapdrm_dri.so`, which is
**not installed** ("failed to load driver: omapdrm"), so "omapdrm imports fine"
was never shown in this configuration.  And `prime.py` contradicts a known-good
fact — the compositor *does* import client buffers — so **that probe's
environment is not yet proven to be the compositor's** (context/display type,
not driver capability).  Until that is settled, none of the negatives above may
be read as "the pvr stack cannot import a dma-buf".

**What this does establish, and it is enough to choose a route:**

1. The export failure is a **Mesa allocation-policy choice**, not a DDK
   incapability: the DDK's handle getter is wired to libdbm and works whenever
   the buffer is dbm-backed.
2. **No GBM usage flag can reach that path on the pvr node today** — measured,
   both directions (the flag route is rejected, the dumb route is not offered).
3. Patching the **getter** would be the wrong lever (it is correct); what was
   missing was a dbm-backed buffer.  **This does not make the DDK userspace
   off-limits** — the operator's position is the opposite, and DECISIONS §141
   records it (see "Superseded" below).

## Continuation 2 — the per-node guard, and the second export path (which crashes)

Two probes closed the remaining questions.  Both are committed
(`pvr-usage-by-node.py`, `pvr-egl-caps.py`, `pvr-egl-export.py`).

**The DDK's own guard is per-node and it is the blocker.**  `PVRDRIBufferCreate`
in the shipped binary takes **7** arguments (`ldr.w fp, [r6, #8]` then
`cmp.w fp, #0`), i.e. a `display`/`is_primary` pair the DDK 1.8 source did not
have — so its `use`-flag routing must be read from the binary, not the old
source.  Measured per node:

| node | `SCANOUT` | `SCANOUT\|WRITE` | `RENDERING` | `RENDERING\|SCANOUT` |
|---|---|---|---|---|
| `card1` (primary) | FAILED | FAILED | FAILED | FAILED |
| `renderD129` (render) | FAILED | FAILED | creates, **fd=−1, handle=0xffffffff** | FAILED |

Every failure is the DDK's own message: `PVRDRIPlaneCreate: Cannot create display
buffer without a display device` (only string in that library).  So on a render
node only `RENDERING` allocates and it allocates device memory — the export-less
path.  **No usage flag reaches the dbm path**, which settles that question for
the GBM route.

**But the pvr GBM display advertises the OTHER export, and it crashes.**
`pvr-egl-caps.py` on an `EGL_PLATFORM_GBM_MESA` display over the pvr device:
`EGL_MESA_image_dma_buf_export` **YES**, `EGL_EXT_image_dma_buf_import` YES,
`EGL_KHR_image_base` YES, `EGL_WL_bind_wayland_display` YES, with a real
config+context (`chooseConfig=1`, current).  `pvr-egl-export.py` then does the
`RenderTargetTexture` sequence: `glGenTextures` + `glTexImage2D` (no GL error),
`eglCreateImage(EGL_GL_TEXTURE_2D)` **succeeds**, `eglExportDMABUFImageQueryMESA`
**succeeds** (`fourcc=AB24`, `plane_count=1`) — and
**`eglExportDMABUFImageMESA` SEGFAULTS**, twice, in both configurations.  It is a
userspace crash: **0** `PVR_K` errors, compositor and GPU untouched afterwards.

**Consequence — the route choice is now forced.**  WPE's three render targets:

| target | requirement | state on this stack |
|---|---|---|
| `RenderTargetEGLImage` (GBM display — Kumo's today) | `gbm_bo_get_fd_for_plane` | **closed**: −1, no usage flag helps |
| `RenderTargetTexture` (Surfaceless display) | `EGL_MESA_image_dma_buf_export` | advertised, but the export **crashes** |
| `RenderTargetWPEBackend` (`PlatformDisplay::WPE`) | host fd, **no dmabuf at all** | **the only one left** |

The third is the legacy libwpe/WPEBackend path — no dma-buf, no GBM plane API.
It is what WPE used before the WPEPlatform API, and Kumo 1.10 targets the newer
API, so this route needs either an older Kumo or a WPE build with
`-DENABLE_WPE_PLATFORM=OFF` plus a Kumo that can use `WPEDisplay` via libwpe.
That is the decision to take next, and it is a *build-configuration* question,
not a driver one.

## Continuation 3 — the kernel driver: GEM, dumb and PRIME (the app-wide fix)

The operator pushed back on "not fixable", preferring a stack fix so every app
benefits rather than a WebKit-only workaround.  That was the right call, and it
found the real root cause.

**The driver implemented none of the buffer plumbing.**  `pvr-drv.c` declared:

```c
static struct drm_driver pvr_drm_driver = {
        .driver_features = DRIVER_RENDER,   /* no DRIVER_GEM */
        ...
};                                          /* no .dumb_create, no .gem_prime_* */
```

With no `dumb_create`, DRM core returns `-EOPNOTSUPP` for
`DRM_IOCTL_MODE_CREATE_DUMB` **without setting errno** — which is exactly the
`-1 errno=0` seen all session — and with no `gem_prime_*` there is no handle to
export.  That single omission explains `CREATE_DUMB -1`,
`drmPrimeFDToHandle -1`, `gbm_bo_get_fd_for_plane -1` and
`gbm_bo_get_handle_for_plane 0xffffffff`, and it is why libdbm (which allocates
with `CREATE_DUMB`) had been pushed onto omapdrm for the whole desktop.

**The patch** — `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch`
(verified to apply to the pristine vendored archive): a new `pvr-gem.{c,h}` with
a `drm_gem_dma` object supplying `get_sg_table`/`vmap`/`mmap` and an `export`
hook (required: `drm_prime.c` calls `obj->funcs->export` with no NULL check),
a 32bpp-linear `dumb_create`, and `DRIVER_GEM` + `.dumb_create` +
`.gem_prime_import_sg_table` in the driver struct.

**Measured, after building and deploying it (one reboot):**

| | before | after |
|---|---|---|
| `card1` `CREATE_DUMB` | −1 (errno 0) | **ok**, handle 1, pitch 4096, size 2 457 600 |
| `card1` PRIME | `drmPrimeFDToHandle -1` | **fd=4, round-trip to handle 1** |
| `card1` GBM | `gbm_bo_create FAILED` | **`plane_count=1 fd_for_plane0=5 gbm_bo_get_fd=6`** |
| `renderD129` GBM | −1 | unchanged (DDK device memory) |
| desktop | SGX540 | SGX540, 0 `PVR_K` errors |

Module: `module_layout 0x4b198d2a` (identical to the kernel), `import_ns:
DMA_BUF`, `depends: drm_dma_helper`.  Stock module kept as `…ko.stock-0x56e`.

**Three build facts that cost real time** (recorded in `kernel/vendor/README.md`):
the tree never defined `-DMODULE`, so `MODULE_IMPORT_NS("DMA_BUF")` compiled out
while the `dma_buf_*` calls stayed and modpost refused the link; all nine SoC
variants share one `.o` set, so `dmabuf.o` is stamped with whichever variant
compiled last — build only the needed variant; and `depmod -a` must be re-run
after copying the module or the next boot fails with `Unknown symbol
drm_gem_dma_*`.

**Attempting the browser on it.**  `WPE_DRM_DEVICE=/dev/dri/card1` + a page
served over USB: Kumo started, the page **was fetched** (`GET /` in the host log,
favicon 404), two `WPEWebProcess` spawned, **0 `PVR_K` errors**, and the old
`Failed to extract DMA-buf attributes` message did not appear — but the page
stayed **gray** and the panel **froze**.  Diagnosis: `catacomb` blocked in
`LinuxEventObjectWait` (a PVR GPU wait), 0 DSI errors, 0 `PVR_K` errors, and
**no Kumo/WPE client in `/sys/kernel/debug/dri/1/clients`**.  Recovered with
`reboot -f` (never a kill, trap 367); desktop back on the SGX540.

**Why it is still gray.**  WPE's web process picks its GBM device with
`DRMDeviceManager::mainGBMDevice(NodeType::Render)`, i.e. the **render node of
the main device** — `renderD129`, where the DDK still allocates device memory.
`WPE_DRM_DEVICE` moves the main device, not that selection, so the exportable
`card1` path was never used by the web process.

## Inferred (reasoning from evidence, not directly measured)

* **Why the DTB blacklist exists at all.**  It is almost certainly a deliberate
  "open driver only" boot setting carried in the image built for the archived
  port (region 0 `0x02C1DDC2` carries `powervr_sgx.allow_unisolated=1` on the
  same cmdline).  Strength: strong for the intent, not measured for who set it.
* **A kernel rebuild for the next image should drop both shims** — the cmdline
  blacklist and the modprobe.d file.  Strength: strong (that is what the two
  files are for), but it costs a flash and was not needed today.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Unparking is one file."**  This was HANDOFF-88 §0d and DECISIONS §140, and
  it is **wrong**: the modprobe.d file was necessary but not sufficient.  The
  first reboot after removing it looked, to a shallow read, like "the module
  loads but the probe fails" — the two-failure-signature distinction the handoff
  draws.  It was neither: it was a **load-order** failure, and `lsmod`'s
  refcount 0 plus the bound `powervr_sgx` said so.  Trap 462 records it.
* **"`modprobe -n -v <mod>` printing an `insmod` means the driver will load at
  boot."**  It answers only the *by-name* question; the boot has three more
  paths (udev alias autoload, `/etc/modules` via OpenRC, and the cmdline
  blacklist).  Checking one and declaring the block gone is trap 449's shape.
* **My first reboot-wait loop kept polling after the unit was back** (operator
  caught it): the loop tested `pbssh 'echo UP'` but never broke out on success
  in the way I wrote it.  No measurement was corrupted — I re-read all state
  afterwards — but it wasted a minute of the operator's time.

## Unknown / open questions

* **Does the pvr stack really refuse an external dma-buf?**  *The* question, and
  it is now specific: `importrender.py` and `prime.py` say yes (refuse), but the
  omapdrm control needs `omapdrm_dri.so` (not installed) and `prime.py`
  contradicts the compositor's known-good behaviour.  ***Settle with:** repeat the
  import inside catacomb's own configuration (its EGL config/context, or a metaclient
  that imports a `wl_drm` buffer exactly as it does).*  Until then the negative
  stands as "not demonstrated", not "measured".
* **Can a dbm-backed buffer be made to back a GBM BO?**  The disassembly says the
  getters work for any dbm-backed buffer, and `create_dumb` produces exactly
  that.  *Settle with:* a Mesa `gbm_dri.c` change on the pvr path (source in tree,
  `local/work/mesa-pvr-src/…eaad230a`) that sends pvr image allocation through
  `create_dumb`, then re-run `gbmplane.py` / `gbmprime`.
* **Will the SGX render into a CPU-accessible dumb buffer at usable speed?**
  Never tested.  Dumb buffers are linear, cached-prone memory, so this could be
  the real cost of that route.  *Settle with:* a render benchmark into a dumb
  buffer once import works.
* **Which of the three WPE render targets is reachable?**  `Surfaceless`+`Texture`
  needs `EGL_MESA_image_dma_buf_export` (present) *and* an exportable buffer (the
  same blocker); `PlatformDisplay::WPE` (legacy path) needs no dmabuf but Kumo
  1.10 targets the new WPEPlatform API.  *Settle with:* deciding after the import
  question.
* **Where did the cmdline blacklist come from, and should the next image keep
  it?**  *Settle with:* the build recipe / DTS history for region 0.
* **Do the trap-350 cosmetic glitches still appear on the hardware renderer?**
  They were observed on the GPU desktop before, so probably unchanged — but the
  renderer is now measurably different from the session-72 state.  *Settle
  with:* the operator's eye on a redraw.
* **The `7a-*` non-GPU items are unchanged** (CPU supply, PID-1 affinity, USB
  teardown, GEM growth, PMIC/DPMS binding, `pvr-dbmfix` packaging, memory
  throughput).

## Artefacts produced

* **Device-side changes (2 modprobe.d files + 1 module, no flash, no bootrom):**
  `/etc/modprobe.d/powervr-open.conf` **removed**;
  `/etc/modprobe.d/powervr-closed.conf` **added** (`blacklist powervr_sgx`,
  `install powervr_sgx /bin/false`); **`pvrsrvkm_omap4_sgx540_120.ko` replaced**
  with the GEM build **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B), the
  stock one preserved beside it as `…ko.stock-0x56e` (`56eac1ba…`), and
  `depmod -a 7.3.3` re-run.  Rollback: copy the stock back, `depmod -a 7.3.3`,
  `reboot -f`.  Probes in `/tmp` (`gbmplane.py`, `gbmprime`, `scanout.py`,
  `dumbtest.py`, `errno.py`, `eglexport2.py`).
* **Kernel driver patch (tracked):** `kernel/vendor/patches/
  0001-pvrsgx-gem-dumb-prime.patch` — `pvr-gem.{c,h}` (GEM object with
  `export`/`get_sg_table`/`vmap`/`mmap`, 32bpp linear `dumb_create`) plus
  `DRIVER_GEM`, `.dumb_create`, `.gem_prime_import_sg_table`, the module object
  list, and `ccflags-y += -DMODULE`; `kernel/vendor/README.md` documents it,
  the build recipe (one variant at a time) and the `depmod` step.  Verified to
  apply to the pristine archive (`patch -p1 --dry-run` clean, then applied).
* **Probes committed** in `tools/bench/gpu/`: `gbmusage.py`, `dumbimport.py`,
  `importrender.py`, `prime.py`, `pvr-dmabuf-formats.py`, `pvr-dumb-validate.py`,
  `pvr-usage-by-node.py`, `pvr-egl-caps.py`, `pvr-egl-export.py` — all `ctypes`
  (the unit has no compiler or binutils, trap 344).  `tools/bench/gpu/README.md`
  carries the results table.
* **Host artefacts:** the pinned `sgx-ddk-um` tarball (sha512 `513daca4…`
  verified against the APKBUILD) and `libpvr_dri_support.so` / `libEGL_amber.so`
  / `pvrsrvkm.ko` pulled for disassembly; the Thumb disassembly came from
  `local/toolchains/armv7-eabihf/bin/arm-linux-objdump -M force-thumb`.
* **Docs:** STATE rewritten for the closed-stack + patched-module state;
  HANDOFF rewritten forward; ROADMAP 7a's header/`7a-closed-boot`/`7a-browser`;
  DECISIONS §140 corrected (two blocks, measured result) and **§141 added**;
  traps **462**, **463**, **464**, **465**; `tools/bench/gpu/README.md`;
  `kernel/vendor/README.md`; this note.
* **No flash, no bootrom session, no media write, no RPMB write by an agent.**
  Boots spent: the unpark (read `0x1d`, `/init` topped to `0x32`), the module
  test, the Kumo-on-card1 run and its recovery; `BOOTCTR_FCTRY` reads **`0x2c`**
  at the close.

## Superseded

* **"The DDK cannot export dmabufs"** (trap 366's framing, report 275 §2.2) —
  the getters are thin forwarders to libdbm (trap 463); what failed was that the
  buffer was not dbm-backed, and then that the **driver had no GEM at all**
  (trap 464).  Current: STATE, `kernel/vendor/README.md`.
* **"Do not patch the vendor blob"** — this session's own inference, written
  into HANDOFF/ROADMAP as though it were the operator's instruction.  The
  operator's actual position: patching the **1.17 pvrports** userspace is good
  and is a legitimate route; only the **DDK 1.8** drop is out of scope.
  Current: DECISIONS §141, trap 465.
* **"Unparking is one file"** (HANDOFF-88 §0d, DECISIONS §140) — it is two
  blocks; trap 462.  Current: STATE/HANDOFF/DECISIONS §140.
* **"The closed stack's one remaining gap is a Mesa allocation policy"** — the
  allocation decision is below Mesa, in the DDK, and the driver-side gap was the
  real cause.  Current: trap 464, ROADMAP 7a-browser.
