# Current state

## Current state — 2026-11-30 (session 90 close)

**Bench at the session-90 close — every value below read on the unit after the
closing `reboot -f`.**

| item | value |
|---|---|
| OS | Linux **7.3.3**, `Nura edge` — **not** TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — **no flash this session.**  Recomputed from `boot/chainloader/kernel.img` (10 450 520 B, sha256 `70474c01…`, magic `0xD7C82D1F`, `zlib.crc32(img[:-4])` = `0x02C1DDC2` = its own `end-4`), **and the media was read back and compared byte-for-byte** (`dd bs=512 skip=264192 count=20412`, raw `0x8100000`): identical, sha256 `70474c01…` |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — re-read from media this session (`dd bs=1M skip=656 count=64`); no flash |
| hd3 | the session-71 rebake `5d3eac8f…` at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw (56.5 G, 1.0 G used) |
| `BOOTCTR_FCTRY` | **`0x2a`** (`pbrpmb: topup: 0x2a >= threshold 0x1e, no write`) — health check only; `/init` tops it up below `0x1e` |
| CPU | `nproc` 2, PID 1 affinity mask `3` |
| GPU | `56000000.gpu` bound to **`pvrsrvkm`** (closed driver), `card1`/`renderD129`; desktop on the **SGX540**, 8 clients on dev 129, **0 `PVR_K:(Error)`**, **0 DSI errors** on the closing boot |
| module | **patched** `pvrsrvkm_omap4_sgx540_120.ko` md5 **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B) + `drm_dma_helper`; stock kept as `…ko.stock-0x56e` (`56eac1ba…`) |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; `powervr-open.conf` is gone |
| **Mesa** | **`mesa-pvr-dri-classic` 21.3.9-r1 REPLACED with the session-90 build**: `libgbm.so.1.0.0` md5 **`3b95d1b8136797b12eeef8508c70b802`**, `libEGL_amber.so.0.0.0` md5 **`a041c092590f1e9150c86b00dcb22b2f`**.  **Rollback:** stock `libgbm` kept as `/usr/lib/libgbm.so.1.0.0.stock-s90` — but `libgbm` and `libEGL_amber` are a **struct-ABI pair** (see trap 470), so restore both |
| libdbm | **system copy unchanged** (`fb3b3350…`); the session-90 source fixes are in the tree, **not deployed** — the patched build lives only in `/tmp` |
| net | `usb0` `169.254.0.1/16` **UP**, dropbear running (3 procs).  **`wlan0` DOWN** — DHCP, read it |
| panel | `card0-LVDS-1` `On`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.151 V** |
| GEM | 8 objects / 14 725 120 B on the fresh boot (largest 2 457 600 B = 1.00× a frame) |
| user state | Kumo **not** running (it was closed by a swipe, which wedged the SGX — trap 372 — and a `reboot -f` cleared it) |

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
3. **The DDK userspace was NOT the lever** — and must not be patched for this.
   `PVRDRIGetDeviceTypeFromFd` returns **3** for a pvr render node
   (`strcmp(name,"pvr")==0` ⇒ 3, else 2) and the type-3 branch deliberately
   skips `dbm_device_create`, so its screen has no dbm device there.  Forcing it
   to 2 collapses both arms and **breaks `card1`** (measured).

**`libgbm` and `libEGL_amber` are a matched pair.**  The EGL platform code
compiles `struct gbm_dri_device`/`gbm_dri_bo`, so installing one without the
other segfaults in `eglInitialize`.  Both ship in the same APK; install the
package, not individual files.

**The desktop is unregressed:** `catacomb`/`tabula`/`epitaph` on dev 129, panel
`On`, `bl_power` 0, 0 `PVR_K` errors, and a fresh client still renders
(CPU-verified dumb-buffer readback).

**NEXT: the page is still gray, one layer deeper — a handle-type mismatch.**
Kumo was run against this stack (no reboot needed; userspace only) and the
**buffer gate passed**: `WPEWebProcess` is on dev 129, and
`Failed to extract DMA-buf attributes` is **gone**.  But the page does not
paint, and `dmesg` names why — a one-shot, 0.36 s burst at the first composite:

```
PVR_K:(Error): GetHandleStructure: Handle type mismatch (6 != 5)
PVR_K:(Error): PVRSRVLookupHandle: Error looking up handle (151)
PVR_K:(Error): GetHandleStructure: Handle type mismatch (6 != 4)
```

Handle types (`handle.h`): **5 = `MEM_INFO`, 6 = `SYNC_INFO`**, 4 =
`DEV_MEM_HEAP` — the KM is asked for a `SYNC_INFO` on a slot holding a
`MEM_INFO`.  `(151)` is the *error code*, not a handle number.  The desktop was
unaffected (the compositor sat on dev 129 alongside Kumo's clients) and Kumo was
alive (52 MiB, 12 threads): a failed first composite, not a crash.  **Whether
this is a DDK handle-ABI problem or a consequence of the new dumb/PRIME buffer
path is unresolved** — `docs/contradictions/kumo-handle-type-mismatch.md`.

**And closing Kumo wedges the GPU** (trap 472): the operator swiped the window
away and `HWRecoveryResetSGX` looped with `SGXInitialise failed (24)` =
`DEVICE_REGISTER_FAILED`, with no panic escape compiled in for omap4.  Only
`reboot -f` clears it — which is how this snapshot was taken.  Capture:
`docs/captures/kumo-render-node-2026-11-30.txt`; the next things to try are
listed in `docs/sessions/session-90.md`.

**Device-side files deployed this session:** the replacement
`mesa-pvr-dri-classic` (above) and the stock-`libgbm` backup.  Probes live in
`/tmp` (on the ext4, trap 354); the tracked copies are in `tools/bench/gpu/`.
