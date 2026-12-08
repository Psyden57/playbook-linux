# GPU buffer-allocation probes and the pitch fix (session 70)

Two kinds of artefact:

**(1) Python `ctypes` probes** — need no compiler and no binutils on the unit
(which has neither, trap 344).  Every size they report is read from the kernel's
own record (`/sys/kernel/debug/dri/omapdrm.0/gem`), not guessed.

| probe | question |
|---|---|
| `dumbchk.py` | does a raw `DRM_IOCTL_MODE_CREATE_DUMB` allocate 1×? (yes) |
| `sizein.py` | does the kernel honour the `size` field, or recompute `pitch×height`? (recomputes) |
| `pitch.py` | **the root cause**: a 1-wide buffer gets an 8-byte pitch |
| `bochk.py`, `bochk4.py` | what `libgbm → gbm_bo_create` costs, across sizes/flags |
| `final.py` | the DDK's `PVRDRIBufferCreate`: 8.00× `stride×h`, every bpp |
| `heightspy.py` | how many rows the DDK effectively gets |
| `bpp.py` | `PVRDRIPixFmtGetBPP` returns **bits** |
| `stride.py` | reported stride is right while the allocation is 8× |

### Session 89 — can the pvr stack export/import a dma-buf at all?

These answer WPE's `gbm_bo_get_fd_for_plane` question against the **closed** stack
(report 275 re-run; traps 366/462).  Results in `docs/sessions/session-89.md`.

| probe | question | answer |
|---|---|---|
| `gbmusage.py` | does any `gbm_bo_create` usage flag give an exportable pvr BO? | **no** — `RENDERING`/`LINEAR` create but `fd=-1`, `handle=0xffffffff`; every flag that would route to `create_dumb` (`WRITE`, `SCANOUT`) is rejected by `create_dumb`'s cursor/XRGB guard |
| `pvr-dumb-validate.py` | is an omapdrm dumb buffer + its PRIME fd real? | **yes** — `fstat` on the fd reports exactly the dumb size (2,457,600 B) |
| `dumbimport.py` | can the pvr node `gbm_bo_import` / EGL-import an omapdrm dma-buf? | **no** — `CREATE_DUMB` itself fails on `card1`/`renderD129`; imports fail |
| `importrender.py` | can pvr EGL wrap a dma-buf and GL-render into it? | **no** — `eglCreateImage(DMA_BUF)` → `EGL_BAD_MATCH` (0x300c), with **0** `PVR_K` errors, i.e. rejected before the DDK |
| `prime.py` | does the `wl_drm` path (`drmPrimeFDToHandle`) work on pvr? | **no** — `rc=-1` on both `renderD129` and `card1` (see the caveat in session 89: the compositor does import client buffers, so this probe's configuration is not yet the compositor's) |
| `pvr-dmabuf-formats.py` | is it only a format mismatch? | **no** — XR24, AR24 and AB24 all rejected |
| `pvr-usage-by-node.py` | per **node**, which usages create, and what they report | on `renderD129` only `RENDERING` creates (`fd=-1`, `handle=0xffffffff`); **every** other usage is refused by the DDK's own guard — `PVRDRIPlaneCreate: Cannot create display buffer without a display device` |
| `pvr-egl-caps.py` | what does the **pvr GBM display** advertise/do? | `EGL_MESA_image_dma_buf_export` **YES**, `EXT_image_dma_buf_import` YES, `KHR_image_base` YES, `WL_bind_wayland_display` YES; a real config+context exists; `gbm_bo_get_fd_for_plane` still −1 |
| `pvr-egl-export.py` | does `eglExportDMABUFImageMESA` work in that config/context? | **no — it SIGSEGVs in the driver** (reproduced twice: configless surfaceless, and a real pvr GBM config), leaving **0** `PVR_K` errors and the compositor intact; the query half succeeds (`fourcc=AB24`, 1 plane) |

**What the table means for WebKit.**  WPE 2.54's `AcceleratedSurface::SwapChain`
picks `RenderTargetEGLImage` for a GBM display (this is Kumo's route: needs
`gbm_bo_get_fd_for_plane`, which is −1 here) and `RenderTargetTexture` only for a
**Surfaceless** display, gated on `EGL_MESA_image_dma_buf_export` + transport-mode
`Hardware`.  The pvr stack advertises that extension, but its export entry point
crashes, so `RenderTargetTexture` is not available either — which makes the
`PlatformDisplay::WPE` path (the legacy `WPEBackend` target, no dmabuf at all) the
only one of the three left.  The DDK's `PVRDRIBufferCreate` gets 7 arguments in
this build (a `display`/`is_primary` pair the 1.8 source did not have), so its
`use`-flag routing cannot be read from the old source; it must be treated as a
binary contract.

**(2) `dbmfix.c` — the fix, built and WORKING.**  An `LD_PRELOAD` wrapper on
`ioctl` that re-expresses the DDK's `width=1, height=<bytes>, bpp=8` request as
`width=<bytes>, height=1`, so omapdrm's 8-byte pitch alignment stops inflating
it.  Gated on `DBMFIX=1`, logs every rewrite, touches nothing else.

```sh
. tools/env.sh                     # exports MUSL_CC (an armv7 **musl** compiler)
$MUSL_CC -shared -fPIC -O2 -o dbmfix.so tools/bench/gpu/dbmfix.c -ldl
tools/pbssh.sh 'cat > /tmp/dbmfix.so' < dbmfix.so
DBMFIX=1 LD_PRELOAD=/tmp/dbmfix.so <pvr client>
```

Measured: 19,660,800 B → 2,457,600 B; a live pvr client renders correctly and
**4/4** back-to-back runs are clean with pinned TILER flat at 66.0 MiB.

**Toolchain:** `MUSL_CC`, exported by `. tools/env.sh` when
`local/toolchains/armv7-musl-eabihf` is present.  It comes from
`https://musl.cc/arm-linux-musleabihf-cross.tgz` (98 MB, sha256 `11e155a0…`),
unpacked so the compiler lands at
`local/toolchains/armv7-musl-eabihf/bin/arm-linux-musleabihf-gcc`.  It is needed
because the pmbootstrap build chroot is deleted after each build and
`local/toolchains/armv7-eabihf` is **glibc** (its output will not load on the
musl unit).

Result and interpretation: **report 271**.

### Session 90 — the render node exports (the browser's wall, removed)

These probes answer "can `gbm_bo_create(GBM_BO_USE_RENDERING)` on `renderD129`
hand back a usable, exportable, renderable buffer?" — the call WebKit's
`AcceleratedSurface` makes.  Results in `docs/sessions/session-90.md`.

| probe | question | answer |
|---|---|---|
| `pvr-import-dumb.py` | does the SGX render into a card1 dumb buffer imported into the pvr EGL? | **YES**, and the readback is CPU-verified: prefill `[17,34,51,68]` → `[0,255,0,255]` after the clear, 4/4 runs incl. 1024×600 |
| `pvr-import-stages.py` | the same chain in stages, so a crash names the stage | import + FBO + clear all clean |
| `pvr-wpe-path.py` | the exact WPE sequence on `renderD129`: GBM BO → `gbm_bo_get_fd_for_plane` → `eglCreateImage(DMA_BUF)` → FBO clear | **PASS** after the Mesa `gbm_dri` patch; was `fd=-1` before |
| `pvr-egl-formats.py` | why `eglCreateImage` returned `0x300c` | **`0x300c` is `EGL_BAD_PARAMETER`, not `EGL_BAD_MATCH`**: `EGL_LINUX_DMA_BUF_EXT` requires `ctx == EGL_NO_CONTEXT` (`eglapi.c`). Passing a context is a probe error, and session 89 recorded it as a driver refusal |

### Session 92 — the DDK userspace source-sync guard (the first binary patch we ship)

`gles2-srcsync-guard.py` patches `libGLESv2_PVR_MESA.so.1.17.4948957` so the GLES
driver stops recording a source sync whose `hKernelSyncInfo` is 0 (report 298,
DECISIONS §143).  It is **not** a probe: it writes the library, so it carries its
own ABI and shipping rules.

```sh
# stock -> patched (md5 ce00fb37… -> 5727eaa7…)
python3 tools/bench/gpu/gles2-srcsync-guard.py <stock.so> <out.so>
# patched -> stock, byte-for-byte
python3 tools/bench/gpu/gles2-srcsync-guard.py <patched.so> <out.so> --undo
```

* It writes **12 bytes at file offset `0xba88`** (the file vaddr == offset: this
  library's text is one LOAD segment at base 0).  It refuses if the bytes it
  finds are not the known stock ones, so it cannot be applied twice.
* **It verifies itself with the project toolchain's `arm-linux-objdump`** and
  refuses to write unless the result disassembles to the documented listing.
  Override the objdump with `ARM_OBJDUMP=`.
* **It models the control flow over seven input classes** (empty array, one
  entry, duplicate, full array, and the zero-handle case) and refuses unless only
  the zero-handle cases change behaviour.  This is what caught two wrong drafts
  — see trap 478.  Do not hand-edit around it.
* **On the unit**, keep the stock file alongside as
  `…so.1.17.4948957.stock-s92`; rollback is a `cp` of that, or `--undo` on a
  saved copy.  The installed patched md5 is **`5727eaa7…`**.

**Traps this table encodes.**

* `glReadPixels` on a pvr EGL image **segfaults**, so verify a render through
  the exported fd's own memory (a dumb buffer is CPU-mappable) rather than a GL
  readback.
* A library override must carry the name the loader looks for:
  `libdbm.so.1` (SONAME, linked by the DDK) and `libpvr_dri_support.so` (the
  bare name `pvr_dri.so` `dlopen`s).  A copy under any other name is silently
  ignored, which makes a working patch look inert.
* `libgbm` and `libEGL_amber` **must be installed as a matched pair**: the EGL
  platform code compiles `struct gbm_dri_device`/`gbm_dri_bo`, so changing a
  field in one and not the other segfaults in `eglInitialize`.
* **Do not drive `PVRDRIBufferCreate` (or any PVRSRV entry) directly from
  ctypes with a guessed signature.**  It enters the GPU services and *hangs the
  unit* on bad arguments — that cost a power cycle in session 90.  Use the
  GBM/EGL path a real client uses.
* The DDK's own routing is **not** the lever: `PVRDRIGetDeviceTypeFromFd`
  returns 3 for a pvr *render* node (`strcmp(name,"pvr") == 0` ⇒ 3, else 2) and
  the type-3 branch deliberately skips `dbm_device_create`, so its screen has no
  dbm device.  Patching that `moveq` to 2 collapses both arms and breaks
  `card1` (measured).
