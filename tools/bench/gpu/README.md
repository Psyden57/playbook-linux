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

**(2) `dbmfix.c` — the ORIGINAL workaround, since RETIRED.**  An `LD_PRELOAD`
wrapper on `ioctl` that re-expresses the DDK's `width=1, height=<bytes>, bpp=8`
request as `width=<bytes>, height=1`, so omapdrm's 8-byte pitch alignment stops
inflating it.  Gated on `DBMFIX=1`, logs every rewrite, touches nothing else.

**This shim is no longer the deployed mechanism — do not treat "dbmfix is not
loaded" as a regression.**  The fix now lives in `libdbm` at source
(`kernel/vendor/dbm-1.17.4948957/dbm.c`), which is installed as
`/usr/lib/libdbm.so.1.17.4948957` (`fb3b3350…`, 17 980 B) with the vendor stock
kept as `.stock` (`9a496937…`, 15 040 B); `catacomb.desktop` deliberately runs
the plain `Exec=catacomb` (session 285, operator-approved,
`docs/history/STATE-HISTORY.md`).  Verify the deployed state with the A/B tool,
which reads the kernel's own GEM size:

```sh
/tmp/dbmtest/dbmcheck      # every allocation must print 1.00x [OK]
```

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

### Session 93 — naming the pvr bridge command a client is in

The Kumo wedge leaves a compositor blocked in (or spinning through) the single
`DRM_IOCTL_PVR_SRVKM = DRM_IOWR(DRM_COMMAND_BASE+0, PVRSRV_BRIDGE_PACKAGE)`
ioctl (`0x401c6440`).  That ioctl number names **no** command: the command is
`PVRSRV_BRIDGE_PACKAGE.ui32BridgeID` (offset 0), whose `_IOC_NR` is the index.
These tools turn that into a name and a result.

| tool | what it does |
|---|---|
| `pvr-bridge-probe.py` | for a pid (or `--all`), reads every thread's `/proc/PID/task/TID/syscall`, and when one is parked in the bridge ioctl decodes the 28-byte `PVRSRV_BRIDGE_PACKAGE` from `/proc/PID/mem`: prints the index, its name, the buffer sizes and the OUT `eError`.  `--ids <table>` names the index.  A healthy idle compositor sits in `epoll_pwait` (syscall 346) and yields nothing — that *is* the control arm. |
| `pvr-bridge-ids.sh` + `pvr-bridge-ids-eval.py` | resolve every index → name from **the module's own preprocessor**: `gcc -E -dM` over `pvr_bridge.h`/`sgx_bridge.h` with the shipped `-D/-I` from `.pvr-drv.o.cmd`.  Do not read the `#define` chain by eye — `PVR_ABI_COMPAT`, `TRANSFER_QUEUE`, `SGX_FEATURE_2D_HARDWARE` and `PDUMP` all shift the numbering (trap 452).  Output feeds `--ids`. |
| `pvrbridgelog.c` | `LD_PRELOAD` `ioctl` logger for a **controllable** client (it prints the request, the package id, the ioctl **return** *and* the OUT `eError` after the call).  Cannot be preloaded into an already-running compositor; use it for the control arm or a boot-time preload. |
| `pvrbridgelog-file.c` | the same logger, made safe to run inside the **system compositor** for one boot: writes to a **file** (not stderr), logs only ids 90/73 plus non-zero eErrors (and only for commands whose OUT is a `PVRSRV_BRIDGE_RETURN`), rate-limits at 400 lines/s, and never dereferences the OUT pointer unless the ioctl returned 0.  Env: `PVRL_LOG`, `PVRL_IDS`, `PVRL_MAX`.  This is what produced the post-return kick data in `docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt`.  It must be launched **at session start** — the desktop's `Exec=` repointed to a wrapper (`/usr/local/bin/catacomb-pvrlog`), with the wrapper exec'ing `/usr/bin/catacomb` — and **reverted afterwards** (restore the backup `catacomb.desktop.s93-backup`, reboot). |
| `pvrclear.c` | a minimal surfaceless-EGL GL client that clears an FBO on the SGX and exits — the controllable healthy arm (`PVRCLEAR_ITERS=N` loops).  Runs `RESULT: PASS` on the installed stack. |

**What the bridge ioctl's return value is — measured, and it matters.**
`BridgedDispatchKM` stores the handler's result in the OUT struct's `eError`
and then sets `err = 0` before returning (`bridged_pvr_bridge.c:5050`); a
**negative** value is returned only for a pre-dispatch rejection.  So the ioctl
returns 0 for any completed dispatch, whatever the handler's error, and a
**positive** value is impossible.  A healthy GL client made **1081** bridge
ioctls with **every one `ret = 0`**.  The failure lives in `eError`:
`PVRSRV_ERROR_RETRY` is **24**, `HANDLE_INDEX_OUT_OF_RANGE` **149**,
`HANDLE_NOT_ALLOCATED` **150**, `HANDLE_TYPE_MISMATCH` **151**,
`EVENT_OBJECT_WAIT`'s `TIMEOUT` **9** (`services4/include4/servicesext.h`;
ordinal **11** is `INVALID_SWAPINTERVAL`, not EAGAIN).  The only `-EAGAIN` in the
whole KM is `PVRMMap` (`mmap.c:1156`), the `.mmap` fop.

**A mid-flight `eError` is not authoritative.**  The probe reads the OUT buffer
while the call is still in progress, so a value there may be from the previous
completed call.  Use the in-flight read to name the **command** (stable), and
the `LD_PRELOAD` logger (or a boot-time preload) to read the **result** after
`ioctl()` returns.

Result and the wedge capture: `docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt`.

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

## Session 94 — is the SGX's GLES2 texture upload faithful? (`pvr-gles-*.c`)

Two C probes, cross-compiled for the unit (`rootfs/cheip/build-shell.sh` gives
the sysroot and wrappers; `cc-armv7 -O2 -o X X.c -lEGL -lGLESv2`), run with
`MESA_LOADER_DRIVER_OVERRIDE=pvr` on a surfaceless EGL context.

* **`pvr-gles-upload.c`** — uploads a Gray8 (`GL_LUMINANCE`) image at widths
  1..8, tight rows, `UNPACK_ALIGNMENT=1` (what FemtoVG sets), renders it through
  an FBO with a NEAREST fullscreen quad and compares the readback.
  **Result: faithful at every width (0 wrong).**
* **`pvr-gles-atlas.c`** — the glyph-atlas path: writes a small pattern into a
  64×64 LUMINANCE atlas with `glTexSubImage2D` at odd widths **and odd offsets**,
  then compares the written rectangle.  **Result: 12/12 cases faithful.**

So the SGX540 honours `UNPACK_ALIGNMENT` and writes atlas sub-rectangles
correctly, and the Cheip/FemtoVG glyph/icon artifacts are **not** an upload-path
fault.  Two operational notes: `glReadPixels` from a plain RGBA FBO works here
(only a pvr *EGL image* readback segfaults, note above), and the first run of
`pvr-gles-atlas.c` reported 12/12 `GARBLED` because the comparison flipped the
rows — a probe that fails uniformly including its aligned control is the probe
(trap 484).

## Session 94 addendum — filtered sampling, and what the glyph/icon damage was NOT

`pvr-gles-filter.c` renders a glyph-like pattern with `GL_LINEAR` at identity,
half- and quarter-texel offsets and 2× magnification, and compares against a CPU
bilinear reference: **faithful** (worst 0.5 of one level).  Together with the two
upload probes this closes the whole GL *texture* path as a cause of the damaged
small text/icons shared by the catacomb desktop (trap 350) and the Cheip shell.

What the damage was **not**, each tested on the panel: stock `libGLESv2`, stock
`libdbm`, the stock Mesa pair, a full `mesa-pvr-dri-classic` rebuild with our
`0002` gbm patch removed, the stock `pvrsrvkm` module, a requested stencil
buffer, and integer `SLINT_SCALE_FACTOR=2.0`.  All gave the same damage.

What it **was**: `i-slint-renderer-femtovg` passes femtovg's canvas dpi as
`window.scale_factor().ceil()`, so a **fractional** Slint scale (1.5) gives
femtovg dpi 2 against a ratio of 1.5 — its canvas is 512×300 for a 683×400
logical surface and its AA fringes land on the wrong pixel grid.  Clean at
`SLINT_SCALE_FACTOR=1.0`.  General rule: **a rendering defect shared by two
independent clients on the same driver is not proved to be the driver until the
clients' own scale/raster settings are ruled out** — here two different damage
trackers and two different AA paths produced a visually identical artifact.

## Session 94 — why the GPU path is SLOWER than the CPU (`pvr-gles-bench.c`)

Cheip's FemtoVG renderer measured **3 fps** at 1024x600 using ~12 % of one core
(it is *waiting*, not computing), while the software renderer of the same scene
did **30 fps** at ~83 %.  This probe says why.

| case | time |
|---|---|
| fill: 20 full-screen layered quads (12.3 Mpix of blending) | 5 ms |
| **400 draw calls over a bound VBO** (femtovg's shape) | **63 ms** (0.16 ms/draw) |
| the same 400 quads in **one** indexed draw | **0.1 ms** |
| 50 draw+`glFinish` round trips | 16 ms (0.32 ms/kick) |

**Fill rate is fine; per-draw-call overhead is not.**  FemtoVG emits **one draw
per path**, and *two* draws plus two `set_uniforms` (16 uniforms each) and ~6
GL state changes for every **antialiased** path (`concave_fill` = stencil pass +
cover pass in `renderer/opengl.rs`).  A few hundred UI elements therefore cost
~0.3 s/frame — exactly the 3 fps — with the CPU idle because it is all DDK
round-trip.  The software renderer never pays it.

So on this unit the renderer choice is **inverted**: `linuxkms-software` (30 fps)
beats `linuxkms-femtovg` (3 fps).  To use the GPU the renderer must **batch**
geometry into few draw calls — Skia (Ganesh) does, FemtoVG does not; the shell's
`device-skia` feature is the candidate, at the cost of a heavy build (skia-safe,
clang/libstdc++ for armv7).

**Measurement hygiene, again:** the first version of this benchmark ran the
"many draws" case with **client-side vertex arrays** (no VBO) and reported
1.45 ms/draw — 9× the real cost — because the driver copies the arrays per draw.
femtovg uses a VBO and a per-frame vertex upload, so the VBO form is the one that
matches reality (0.16 ms/draw).  Compare like with like before drawing a
conclusion from a microbenchmark.

## Session 95 — the renderer decision, measured (and why glFinish lies here)

The session-94 numbers above were all `glFinish`-timed.  **That is wrong on this
DDK, and wrong in the direction that would have blessed a Skia build.**  This
section is the corrected measurement, and it answers step 0 of
`docs/sessions/session-95.md`: *is a batching renderer enough?*

### The trap: `glFinish` does not wait for FBO work here

The control arm (the same 12.3 Mpix of fill the `fill` case does in ~5–30 ms, but
issued as **one** indexed draw) timed **0.0 ms** under `glFinish`.  12.3 Mpix of
blending cannot complete in 0 ms, so the timing was measuring an elision.  A
`glReadPixels` of a drawn pixel *does* force completion:

| control, 12.3 Mpix in ONE indexed draw | time |
|---|---|
| `glDrawElements` + `glFinish` | **48.7 ms** |
| + one `glReadPixels` (real barrier) | **77.3 ms** (the readback itself ~28 ms) |
| the same pixels as 20 *separate* draws (`fill` case) | ~30–40 ms |

So every earlier "one draw = 0.1 ms" is a **lower bound of unknown size**, not a
measurement.  `pvr-gles-bench.c` now uses `gpu_sync()` (glFinish + a 1-pixel
readback) and, because the readback alone costs ~33 ms, **each arm runs 8×
inside one barrier** and the barrier is timed separately and subtracted.  The
readback is the honest barrier; the barrier cost is reported so it can be judged.

### The arms (median of 5 runs, barrier-corrected)

| arm | ms / 400 elements | ms per element |
|---|---|---|
| **femtovg's real per-path sequence** (stencil + fill + cover: 2× `glUniform4fv(16)`, 3 texture binds, ~12 state changes, 3 draws per antialiased path) | **427 ms / frame** | **0.133** |
| **batched** (same 400 quads, same uniforms uploaded once, one state set, **one** indexed draw) | **5.1 ms / frame** | **0.0126** |
| fill rate, 12.3 Mpix of blended overdraw | 30–40 ms | — |
| one `gpu_sync()` barrier (subtracted) | 33 ms | — |

Runs: femtovg 0.132–0.141 ms/path (tight); batched 4.3–5.4 ms/frame.

### What this decides

**Batching helps about 11×, and femtovg's own number reproduces session 94's
3 fps from first principles**: 0.133 ms/path × ~2 500 paths ≈ 333 ms/frame ≈
3 fps.  That agreement is the reason to trust the corrected bench — two
independent measurements of the same effect.

But **the batched floor is ~5 ms/frame (≈200 fps) for 400 same-paint rects, and
a real UI is not 400 same-paint rects.**  Split the 427 ms:

* **per-path state + uniform + draw-call overhead** ≈ the 422 ms gap to batched —
  this is what Skia removes;
* **fill** ≈ 5 ms for 400 small quads at this size — cheap, not the problem.

So the honest statement is: **the cost is per-draw/per-state, and batching is the
right cure** — which is what a Ganesh build would do.  What this bench can *not*
say is whether Skia's C++ CPU prep on a 2-core 1.0 GHz Cortex-A9 stays under the
16 ms frame budget for a realistic element count; that needs a Ganesh prototype
(a few hundred rects timed end-to-end), not this microbenchmark.

**One caveat that must not be lost:** 400 elements at 0.133 ms/path is 53 ms
*frame*, and a real Cheip screen has more paths than that.  Skia reduces the
per-path cost but does not make the SGX fast; the target (30 fps, 33 ms/frame)
leaves ~0 ms headroom at 400 paths if anything else is slow.  A Skia build is
worth a **prototype measurement**, not a committed rebuild, and the glyph defect
(`7a-cheip-gl`) is still open on the GL path regardless.

### Also measured: the wl12xx firmware-recovery warnings are NOT the GPU

The bench runs emit `WARNING ... wlcore/main.c:880 at
wl12xx_queue_recovery_work` (17 times over the session).  That is the **Wi-Fi**
driver: the threaded IRQ returns nonzero, `wlcore` decides the firmware is wedged
and restarts it.  It is unrelated to rendering and does not affect any GPU
number — but it is the mechanism behind "Wi-Fi is a hassle": each recovery is a
firmware reload, which is why scans are slow and the first scan after boot
misses APs.  Our kernel patch already sets `sta_sleep_auth = WL1271_PSM_CAM` and
pins the 4-sr/7.3.5.0.98 firmware floor for exactly this class; these recoveries
are a *residual* in the IRQ path, not the ELP or 5-sr bug the patch fixed.
