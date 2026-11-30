# Session 90 (absolute; Linux-era 84) — the pvr render node exports: the browser's last driver-side wall is removed

> Numbering: absolute `90` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 84**
> (`absolute = Linux-era + 6`).  Continues session 89, which unparked the closed
> PowerVR stack and gave the pvr DRM driver GEM/dumb/PRIME (DECISIONS §140/§141).

Date: 2026-11-30.  Unit state at the end (read after the closing `reboot -f`):
**Linux 7.3.3** on hd3, region 0 **`0x02C1DDC2`** (no flash; the media was read
back and compared byte-for-byte), region 1 `20a5edd3…`, `BOOTCTR_FCTRY`
**`0x2a`**, GPU bound to the **closed** `pvrsrvkm`, desktop on the SGX540
(`catacomb`/`tabula`/`epitaph`, 8 clients on dev 129, 0 `PVR_K`/DSI errors),
`mesa-pvr-dri-classic` replaced with the patched build, Kumo not running.

## Goal of this session

HANDOFF §0d's one experiment: on `card1` create a GBM buffer, import its fd into
the pvr EGL, render into it, read a texel back — PASS would mean the WPE
primary-node route, FAIL would mean the 1.17 DDK userspace.  The operator chose
the DDK/global route first, on the reasoning that a WPE rebuild is hours and a
stack fix helps every app; when the DDK turned out to be blocked by its own
design, the route moved up one layer to Mesa's `gbm_dri`, which is where it
worked.

## Confirmed (measured)

* **The §0d experiment PASSES, and the readback is CPU-verified.**  On `card1`:
  `CREATE_DUMB` → `drmPrimeHandleToFD` → pvr EGL `eglCreateImage`
  (`EGL_LINUX_DMA_BUF_EXT`) → FBO clear → read the **mapped memory**: prefill
  `[17,34,51,68]` before the clear, `[0,255,0,255]` after.  4/4 runs, at
  256×256 and 1024×600.  `glReadPixels` on the imported image **segfaults**, so
  the CPU mapping is the only trustworthy readback here.
* **`0x300c` is `EGL_BAD_PARAMETER`, not `EGL_BAD_MATCH`.**  Session 89 recorded
  the pvr import refusal as `EGL_BAD_MATCH 0x300c`; `eglapi.c`'s
  `_eglCreateImageCommon` returns `EGL_BAD_PARAMETER` when `ctx !=
  EGL_NO_CONTEXT` for `EGL_LINUX_DMA_BUF_EXT`.  Passing a context was the
  probe's error, and with `EGL_NO_CONTEXT` the import **succeeds**.  This
  removes session 89's "the pvr EGL refuses to import" negative.
* **`CREATE_DUMB` is refused on *every* render node with `EACCES`.**  Measured
  on `renderD129` (pvr) **and** `renderD128` (omapdrm, the control) — so it is
  DRM core's policy (`DRM_IOCTL_MODE_CREATE_DUMB` is declared without
  `DRM_RENDER_ALLOW`; the PRIME ioctls have it), not a driver defect.
* **`libdbm` refused every non-omapdrm device.**  `dbm_device_create()` does
  `strcmp("omapdrm", ver->name)` and returns `ENODEV` otherwise — which is why
  the whole desktop borrows buffers from omapdrm.  Three fixes, all measured:
  accept `"pvr"` (A/B: stock NULL on both nodes, patched a device on both);
  ask for `bpp=32, width=bytes/4` (pvr's `pvr_gem_dumb_create` refuses 8bpp with
  `EINVAL`); and route `buffer_cpu_access_prepare` through `get_primary_fd()`
  (`MAP_DUMB` of a primary-node handle on the render node is `EACCES`).
  Result: exact 1.000× allocations on both nodes.
* **The DDK classifies a pvr render node as device type 3, deliberately.**
  `PVRDRIGetDeviceTypeFromFd`: `card1` → 2, `renderD129` → 3,
  `renderD128` → 2.  The disassembly at the type decision is
  `strcmp(driver_name, "pvr")` → `moveq r4,#3` / else `movne r4,#2`, and the
  type-3 branch at `55f8` sets `primary_fd = -1` and **skips
  `dbm_device_create`** — so a pvr render node's screen has no dbm device and
  `PVRDRIBufferCreate` falls to `PVRSRVAllocDeviceMem` (no exportable handle).
  Verified with a trace inside libdbm: `dbm_device_create` fires for `card1`
  and **never** for `renderD129`.
* **The fix is in Mesa `gbm_dri`, and it works.**  A render node's
  `gbm_bo_create(GBM_BO_USE_RENDERING)` now diverts to `create_dumb`, which
  allocates through the matching **primary** node (`dri->primary_fd`, opened
  once), skips `map_dumb` on that path (the pvr driver's own `PVRMMap` cannot
  serve dumb objects), and PRIME-exports the handle through the fd that owns it.
  Measured with the installed package, no `LD_LIBRARY_PATH`:
  `renderD129` `fd_for_plane0=6 fd=7`, 1024×600 → 2 457 600 B (**1.000×**),
  1024×515 → 2 109 440 B, 256×256 → 262 144 B.
* **The whole WPE sequence now passes on `renderD129`** (`pvr-wpe-path.py`):
  GBM BO → `gbm_bo_get_fd_for_plane` → `eglCreateImage(DMA_BUF)` →
  `glEGLImageTargetTexture2DOES` err 0 → FBO complete → clear err 0.  3/3.
* **`libgbm` and `libEGL_amber` must be installed as a matched pair.**  The EGL
  platform code (`platform_drm.c`) compiles `struct gbm_dri_device` /
  `gbm_dri_bo` / `gbm_dri_surface`, so adding a field to `libgbm` and leaving
  the old `libEGL_amber` in place **segfaults in `eglInitialize`**.  Installing
  the package (both ship in it) fixes it.
* **A library override must carry the name the loader looks up.**
  `pvr_dri.so` `dlopen`s `libpvr_dri_support.so` (bare name) and the DDK links
  `libdbm.so.1` by SONAME; copies under other names were silently ignored,
  which made two working patches look inert for several test rounds.
* **The desktop is unregressed** after the swap: `catacomb`/`tabula`/`epitaph`
  on dev 129, panel `On`, `bl_power` 0, 0 `PVR_K` errors, and a **fresh** client
  still renders (dumb-buffer readback PASS).

## Inferred

* **Why the DDK gives a pvr render node type 3.**  Its dbm path needs a primary
  node for `CREATE_DUMB`, so on a render node it would have to open one anyway;
  type 3 looks like "this node is render-only, do not pretend to allocate
  display memory here".  Strength: strong (that is what the branch does), but
  the vendor's intent is not documented.
* **WPE now takes `RenderTargetEGLImage`.**  Its gate is exactly
  `gbm_bo_get_fd_for_plane(...) >= 0`, now true on `renderD129`.
  **Confirmed by the run** (next section) — the surface is created (no "Failed
  to extract"); the remaining failure is one layer deeper.
* **The handle mismatch is one-shot at the first buffer.**  Strength: moderate.
  It rests on four log lines in a 0.36 s window and no further lines for the
  rest of the run — but Kumo never issued a *successful* composite, so
  "one-shot" may mean "the first and only attempt", not "only the first is
  affected".  The session-91 experiment separates those.

## Kumo was run, and the page is still gray — a NEW, narrower blocker

The operator ran Kumo against the installed stack (no reboot; userspace only).
**The buffer gate is passed** — the things that failed in session 89 now
succeed:

* `WPEWebProcess` appears on **dev 129** in `dri/1/clients` (it had no client
  before);
* the log has **no** `Failed to extract DMA-buf attributes` — the export and
  import both work;
* GEM grew 11 objects / 21 913 600 B → 24 / 46 399 488 B (the web process's
  buffers).

**But the page is gray, and the kernel log names why** (capture
`docs/captures/kumo-render-node-2026-11-30.txt`):

```
[ 3323.236755] PVR_K:(Error): GetHandleStructure: Handle type mismatch (6 != 5)
[ 3323.236938] PVR_K:(Error): PVRSRVLookupHandle: Error looking up handle (151)
[ 3323.601531] PVR_K:(Error): GetHandleStructure: Handle type mismatch (6 != 4)
[ 3323.601745] PVR_K:(Error): PVRSRVLookupHandle: Error looking up handle (151)
```

* Decoded against `handle.h`: **5 = `PVRSRV_HANDLE_TYPE_MEM_INFO`**,
  **6 = `SYNC_INFO`**, 4 = `DEV_MEM_HEAP`.  So the kernel is asked to look up a
  **SYNC_INFO** handle on a slot holding a **MEM_INFO** (and once a
  `DEV_MEM_HEAP`).
* The `(151)` is the *error code*, not a handle number: the format is
  `PVRSRVLookupHandle: Error looking up handle (%d)` with `eError`.
* **One-shot**: four lines in a 0.36 s window at t = 3323 s, then nothing for the
  rest of the run.  Not a storm, not the trap-423 IRQ flood.
* The desktop is **unaffected** (6 clients still on dev 129, `catacomb` alive),
  and Kumo itself is alive (52 MiB RSS, 12 threads) — so this is a failed first
  composite, not a crash or a wedge.

**What this means.**  The failure has moved from "no buffer" to "the DDK and this
client disagree about a handle's type at the first submit".  That is
handle-accounting between the pvr userspace (`libsrv_um`) and the KM — the class
where a userspace built against a different DDK revision, or a buffer path that
hands the KM a handle the other side registered as a different type, shows up.
It is **not** the page-locking error (`UNABLE_TO_LOCK_PAGES` is 151 in the
*error* enum, which is a coincidence of numbering worth remembering: the `(151)`
here is an error code, and the adjacent `GetHandleStructure` line is the real
message).

**Next things to try, cheapest first.**

1. **A second request after the first composite** (scroll/reload/another URL).
   If the mismatch is only on the very first buffer, a retry may render.
2. **`MESA_LOADER_DRIVER_OVERRIDE` unset vs `pvr`** for the web process only —
   that changes which client code path allocates, and the handle types follow it.
3. **Compare against `card1`**: run the same Kumo with the web process on the
   primary node.  Session 89's `WPE_DRM_DEVICE=/dev/dri/card1` run wedged the
   compositor, but that was **before** the Mesa fix; it is worth one clean run
   now that `card1`'s DRI-image path is the only allocator in play.
4. **The DDK revision question**: whether the shipped `libsrv_um` (from the
   `MightyM17/sgx-ddk-um` `c7dbb0a0` tarball) matches the KM's handle ABI
   expectations for a PRIME-imported dumb buffer.  This is the "disassemble the
   userspace" axis, and it is the one the vendor source *can* answer because
   `dbm`/`pvrsrvinit` are source (only `libpvr_dri_support` is a blob).

## Dead ends and wrong assumptions (valuable)

* **I first read the `(151)` as a handle number and then as a page-locking
  failure.**  It is the *error code* in
  `PVRSRVLookupHandle: Error looking up handle (%d)`; the real message is the
  `GetHandleStructure: Handle type mismatch` line beside it.  Reading the format
  string before the number is the fix (trap 452's rule, applied to log lines).
* **"Patch the 1.17 DDK userspace" (the operator's first choice) is blocked by
  the vendor's own design, not by a fixable omission.**  The getters already
  forward to libdbm, and the type-3 gate is what stops dbm being used there.
* **I patched `PVRDRIGetDeviceTypeFromFd`'s `moveq r4,#3` to `#2` and it was
  wrong.**  Reading the whole block showed `cmp`/`it eq`/`moveq #3`/`movne #2` —
  i.e. **match ⇒ 3, differ ⇒ 2**.  Changing the `eq` arm collapsed both arms,
  so `card1` (whose name differs, hence 2 either way) still *reported* 2 while
  the library segfaulted at `glEGLImageTargetTexture2DOES`.  Lesson: read the
  `strcmp` output arms before patching a conditional.
* **I drove `PVRDRIBufferCreate` directly from ctypes with a guessed
  7-argument signature, and it hung the unit** — the operator had to power-cycle.
  PVRSRV entry points must not be called directly; use the GBM/EGL path.
  Same class as trap 367 (a live pvr op that does not return).
* **The first Mesa build was correct but incomplete, and testing the artifact
  rather than trusting it is what caught it.**  `gbm_dri_bo_create` only
  diverts to `create_dumb` on `GBM_BO_USE_WRITE` or a NULL `dri->image`, so
  fixing `create_dumb` alone changed nothing for a plain `RENDERING` request.
  The A/B that found it: old `libgbm` 0 hits for `drmGetNodeTypeFromFd`, new 2
  — the symbol check proved the patch was *present*, and the bench proved it was
  not *sufficient*.
* **A stale `/tmp` copy made working code look inert three times.**  Once the
  `libdbm.so.1` copy predated a rebuild (different md5), once the DDK override
  lacked the `libpvr_dri_support.so` name `dlopen` uses, once `libEGL.so.1` was
  symlinked by hand and broke ctypes.  Always `md5sum` the pushed file next to
  the local one.

## The close — the swipe-close wedge, and the reboot

Closing Kumo from the compositor (a **swipe**, not a kill) wedged the GPU.  The
sequence, measured:

```
PVR_K:(Error): HWRecoveryResetSGX: SGXInitialise failed (24)
PVR_K: HWRecoveryResetSGX: SGX Hardware Recovery triggered
... 13 times and still counting, ~1.0 s apart
```

* **24 is `PVRSRV_ERROR_DEVICE_REGISTER_FAILED`** — `SGXInitialise(psDevInfo,
  IMG_TRUE)` (`sgxinit.c:1727`, `HWRecoveryResetSGX`) fails on every attempt, so
  the recovery path spins: `SGXDumpDebugInfo` (the `P/C` sync-info dump in
  `dmesg`), re-init, fail, dummy kick, repeat.
* `SUPPORT_HWRECOVERY_TRACE_LIMIT` is **not** defined for omap4, so the
  `OSPanic()` escape is not compiled in — the loop has no exit.
* **The display was healthy**: panel `On`, `bl_power` 0, **0 DSI errors**.
  `catacomb` was alive in `LinuxEventObjectWait` — blocked on a fence a
  never-initialised SGX cannot signal.  Clients stayed in `dri/1/clients`.
* **`reboot -f` cleared it.**  The closing boot: 0 `PVR_K` errors, 0 DSI errors,
  desktop on the SGX540, 8 clients on dev 129.

Recorded as trap 472 (which sharpens trap 367: closing a pvr client is the same
hazard as killing one).

## Unknown / open questions

* **Why does the first composite fail with a handle-type mismatch?**  The page is
  gray with `GetHandleStructure: Handle type mismatch (6 != 5)` — the KM asked
  for a `SYNC_INFO` on a `MEM_INFO` slot.  *Settle with:* the four attempts
  listed above (a second composite; the loader-override toggle; one run on
  `card1`; the `libsrv_um` handle-ABI question).
* **Whether `SGXInitialise` fails 24 only after a client teardown, or on any
  recovery.**  *Settle with:* if it is specific to a bad shutdown, a clean
  reboot-and-exit path would show it; if it is general, the SGX cannot recover
  at all on this stack.
* **Why does the `card1` DRI-image BO segfault at the FBO clear?**  Its exported
  size is 1.067× at 1024×600 (the DDK's own pitch rounding, pre-existing), and
  importing it through EGL then clearing crashes **with stock libraries too**,
  so it is not a regression from this session — and it is not a path the
  compositor uses.
* **Session 89's `prime.py` negative is retracted by measurement**:
  `drmPrimeFDToHandle` now returns 0 on both pvr nodes.  The file still contains
  the old `rc=-1` expectation in its results table.
* The `7a-*` non-GPU items are unchanged (CPU supply, PID-1 affinity, USB
  teardown, GEM growth, DPMS binding, `pvr-dbmfix` packaging).

## Superseded / uncertain

* **"The pvr EGL refuses to import a dma-buf"** (session 89, and trap 366's
  framing) — the refusal was `EGL_BAD_PARAMETER` from passing a context.  With
  `EGL_NO_CONTEXT` the import succeeds.  Current: this note, `pvr-egl-formats.py`.
* **"`drmPrimeFDToHandle` fails on the pvr nodes"** (session 89 `prime.py`) —
  measured `rc=0` this session.
* **"The browser's remaining blocker is the DDK"** — the export blocker was a
  Mesa `gbm_dri` routing question and that is fixed.  What is now in the way is
  a handle-type mismatch at the first composite, which is a different layer
  again.
* **"The driver side is finished, the app is simply unrun"** (this session's own
  earlier wording in STATE/HANDOFF) — the app was run, and the page is still
  gray, one layer deeper.  Current: STATE's "NEXT" paragraph and HANDOFF §0d.

## Artefacts produced

* **Mesa patch (tracked in the local pmaports):**
  `local/work/nura/pmaports/main/mesa-pvr-dri-classic/0002-gbm-dumb-buffer-on-render-node.patch`
  — 15 hunks over `gbm_dri.c` and `gbm_driint.h`; adds `dri->primary_fd` and
  `gbm_dri_bo.dumb_fd`, diverts `RENDERING`-only requests to `create_dumb`,
  allocates through the primary fd, skips `map_dumb` on that path, and
  PRIME-exports/destroys through the owning fd.  Listed in `source=` and
  `sha512sums`; verified to apply to pristine `eaad230a…`.
  Built with `local/work/nura/run-build-mesa-pvr.sh` (root) →
  `mesa-pvr-dri-classic-21.3.9-r1.apk`.
* **libdbm source fixes (tracked):**
  `kernel/vendor/dbm-1.17.4948957/dbm.c` — accept the `pvr` driver name,
  32bpp dumb request, `get_primary_fd()` in `cpu_access_prepare`;
  `kernel/vendor/README.md` documents all of it, the SONAME/`dlopen` naming
  requirement, and what it does *not* fix (the DDK type-3 gate).
* **Probes (tracked):** `tools/bench/gpu/{pvr-import-dumb.py,
  pvr-import-stages.py, pvr-wpe-path.py, pvr-egl-formats.py}`; the results table
  and the five traps are in `tools/bench/gpu/README.md`.
* **Device-side:** `mesa-pvr-dri-classic` replaced via `apk add --force-overwrite`
  from the built APK (`libgbm.so.1.0.0` md5 `3b95d1b8…`, `libEGL_amber.so.0.0.0`
  md5 `a041c092…`).  **Rollback:** the stock `libgbm` is preserved as
  `/usr/lib/libgbm.so.1.0.0.stock-s90`; all other patched copies were confined
  to `/tmp` and removed.  **The libdbm source fixes are NOT deployed** — the
  system `libdbm` is still `fb3b3350…`; the patched build exists only in `/tmp`.
  No flash, no bootrom session, no RPMB write.
* **Capture:** `docs/captures/kumo-render-node-2026-11-30.txt` (the failed
  first composite: clients, log, the handle-type mismatch), indexed in
  `docs/captures/README.md`.
* **One power cycle** (operator) after the direct-entry hang, and **one
  `reboot -f`** at the close to clear the SGX recovery loop; both recovered
  clean (0 `PVR_K`/DSI errors).

## Bench at the close (read after the closing `reboot -f`)

| item | value |
|---|---|
| OS | Linux `7.3.3`, `Nura edge` — **no restore required** |
| region 0 | **`0x02C1DDC2`**, sha256 `70474c01…` — no flash; **media read back and compared byte-for-byte** (`dd bs=512 skip=264192 count=20412`, raw `0x8100000`) |
| region 1 | sha256 **`20a5edd3…`** — re-read from media (no flash) |
| hd3 | `5d3eac8f…` at `0x4915`, 56.5 G, 1.0 G used |
| `BOOTCTR_FCTRY` | **`0x2a`** (`>= threshold 0x1e, no write`) — health check |
| GPU | `pvrsrvkm`, patched module `1b561565…`; desktop on the SGX540, 8 clients on dev 129, 0 `PVR_K`/DSI errors |
| Mesa | `libgbm` `3b95d1b8…`, `libEGL_amber` `a041c092…` (the patched pair); libdbm still `fb3b3350…` |
| net | `usb0` `169.254.0.1/16` UP, dropbear up; **`wlan0` DOWN** |
| panel / battery | `On`, `bl_power` 0; Full, 100 %, 4.151 V |
| GEM | 8 objects / 14 725 120 B |
| user state | Kumo **not** running |
