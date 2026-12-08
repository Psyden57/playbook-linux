# Vendored third-party sources

## `dbm-1.17.4948957/` — the PowerVR dumb-buffer manager, LGPL-2.1

`libdbm` is what the PowerVR DDK uses to allocate linear buffers.  It has an
**8× allocation bug**: `buffer_create()` asks the dumb-buffer API for
`width = 1, height = <total bytes>, bpp = 8`, and omapdrm aligns the *scanline
pitch* to 8 bytes (`drm_mode_size_dumb(dev, args, SZ_8, 0)`), so a 1-pixel pitch
becomes 8 and every buffer is allocated 8× too large.  Measured on the unit:
2 457 600 B requested → 19 660 800 B allocated (report 271).

We worked around it with an `LD_PRELOAD` on `ioctl` for many sessions
(`tools/bench/gpu/dbmfix.c`, DECISIONS §104).  `maemo-leste/sgx-ddk-um` publishes
the source, and **it is the library we ship** — the unit's
`libdbm.so.1.17.4948957` exports exactly its 17 `dbm_*` symbols and carries its
`dbm_helpers.c` string.  So the defect is now fixed where it lives.

| file | what |
|---|---|
| `dbm.c` | **patched**: `width = size / 4; height = 1; bpp = 32` — one row at the device's own bpp, so the pitch is already aligned and `size == pitch` (see below for why 32 bpp, not the original 8) |
| `dbm_stock.c` | **unpatched upstream, byte-identical to the pinned commit (`8270fdf1…`)** — kept so the fix is validated as an A/B, never asserted |
| `dbm.h`, `dbm_helpers.{c,h}` | the rest of the build |
| `config.h` | stand-in for autotools' output; `dbm.c` uses nothing from it |
| `include/` | `xf86drm.h`, `xf86drmMode.h`, `gbm.h` — the headers libdrm/gbm do not install for this vintage |

### Three further fixes, for the pvr node (session 90)

The 8× pitch fix above was validated on **omapdrm**.  To let the DDK allocate on
its *own* node, three more defects had to be corrected, all measured:

1. **`dbm_device_create()` accepted only the `omapdrm` driver name**
   (`strcmp("omapdrm", ver->name)`), refusing every other DRM device with
   `ENODEV`.  That is why the whole desktop borrows buffers from omapdrm.  It
   now also accepts `"pvr"`.  A/B on the unit: stock returns NULL on both
   `/dev/dri/card1` and `/dev/dri/renderD129`; patched returns a device on both.
2. **`buffer_create()` asked for `bpp = 8, width = <bytes>`**, which
   `pvr_gem_dumb_create()` refuses with `EINVAL` — the pvr driver implements
   32 bpp only.  It now asks for `width = bytes / 4, height = 1, bpp = 32`,
   the same byte count with a 4-aligned width, so the pitch equals the request.
   Measured: 1024×600 → 2 457 600 B (1.000×) on both nodes.
3. **`buffer_cpu_access_prepare()` mapped through `dev->fd`** while
   `buffer_create()` allocates through `get_primary_fd(dev)`.  On a render node
   those differ, and `MAP_DUMB` of a primary-node handle on the render node is
   refused with `EACCES`.  It now uses `get_primary_fd()`, as
   `dbm_buffer_get_fd()` already did.

**What this does *not* fix.**  A pvr **render** node still cannot hand its
buffers to GBM: `PVRDRIGetDeviceTypeFromFd()` returns type 3 for a pvr render
node (`strcmp(name,"pvr") == 0` ⇒ 3, else 2), and the type-3 branch skips
`dbm_device_create()` entirely, so the DDK's screen has no dbm device there and
`gbm_bo_create(RENDERING)` falls back to device memory with no exportable
handle.  That is a deliberate vendor design decision; overriding it by patching
the `moveq` broke `card1`'s own path (session 90).  The route that avoids it is
in Mesa's `gbm_dri` backend — allocate a dumb buffer on the **primary** node and
PRIME-export it (`0002-gbm-dumb-buffer-on-render-node.patch` in the
`mesa-pvr-dri-classic` package).

| field | value |
|---|---|
| upstream | `https://github.com/maemo-leste/sgx-ddk-um` |
| commit | `94ea394473ea72db5e77cdf49e4bb3a8491ced09` |
| DDK | `1.17.4948957` (the soname is derived from it) |
| licence | **LGPL-2.1** (`Copyright (C) 2022 Ivaylo Dimitrov`) |
| upstream fix | **none** — the last `dbm/dbm.c` change is `17ba0239c0` (2025-01-08, a prime-fd flag fix); the `width = 1` creation is unchanged on `master` |

Build either arm with `tools/bench/gpu/build-libdbm.sh` (`--stock` for the
control) and validate with `tools/bench/gpu/dbmcheck.c`.  **Use `MUSL_CC`** —
`local/toolchains/armv7-eabihf` is glibc and its output will not load on the musl
unit.  Result: report 285, DECISIONS §135.

**Deploying it:** the DDK (`libpvr_dri_support.so`) links `libdbm.so.1` by
SONAME, so an override must be named `libdbm.so.1`, not `libdbm.so` — a copy
under the wrong name is silently ignored (`LD_LIBRARY_PATH` only helps if the
file name matches the SONAME).  Likewise `pvr_dri.so` `dlopen`s
`libpvr_dri_support.so` by bare name, so a DDK override must carry that exact
name.  Both were traps in session 90.

## Mesa `gbm_dri` — dumb buffers on a render node

`local/work/nura/pmaports/main/mesa-pvr-dri-classic/0002-gbm-dumb-buffer-on-render-node.patch`
(mesa-pvr `eaad230a…`, package `mesa-pvr-dri-classic` 21.3.9):

`DRM_IOCTL_MODE_CREATE_DUMB` / `_MAP_DUMB` are declared without
`DRM_RENDER_ALLOW`, so **any** render node refuses them with `EACCES` — measured
on `renderD128` (omapdrm) as well as `renderD129` (pvr), so this is DRM core's
policy, not a driver defect.  The patch makes `gbm_dri` open the matching
primary node once (`dri->primary_fd`), allocate dumb buffers through it, skip
`map_dumb` on that path, and PRIME-export the handle via the fd that owns it.
`GBM_BO_USE_RENDERING` is accepted, because on this stack the dumb/PRIME buffer
is the one allocation that both exports and that the SGX renders into.

Build with `local/work/nura/run-build-mesa-pvr.sh` (needs root: the pmbootstrap
chroot is root-owned).  Output:
`work/packages/edge/armv7/mesa-pvr-dri-classic-21.3.9-r1.apk`.

## `pvrsgx-1.17.4948957-101c687a.tar.xz` — the SGX540 kernel driver

The PlayBook's GPU (PowerVR SGX 540, DDK **1.17.4948957**) has no mainline
driver.  The driver used by this project is the **openpvrsgx-devgroup**
kernel driver, vendored here as a pinned archive because it is a third-party
GPL-2 source tree of **362 files / 6.5 MB** (mostly the DDK's `eurasia_km`).
It is kept out of the device patch series
(`devices/blackberry-playbook/kernel/`) so the board patches stay reviewable.

| field | value |
|---|---|
| upstream | `https://github.com/openpvrsgx-devgroup/linux_openpvrsgx` |
| branch | `pvrsrvkm-7.3` |
| commit | `101c687ac73c384e1ae1a0c50cc40efd6e1f6ba9` (2026-10-19) |
| DDK | `1.17.4948957` |
| archive | `pvrsgx-1.17.4948957-101c687a.tar.xz` (606 964 B) |
| sha256 | `a9d04d3cc9219d8dfb465156afeb63e7f12fd4e22a786920546cac5f291fea1e` |
| licence | GPL-2.0-only (the driver's module code; the archive carries the DDK's `GPL-COPYING`/`MIT-COPYING`) |

The archive contains only `pvrsgx/Kconfig`, `pvrsgx/Makefile`,
`pvrsgx/pvr-drv.{c,h}` and `pvrsgx/1.17.4948957/` — the subset this board
builds.  The upstream checkout also carries every other DDK version under
`pvrsgx/`; they are not included.

### How to use it

The main patch expects `drivers/gpu/drm/pvrsgx/` to exist.  Extract the
archive into the kernel tree **after** applying the device patch series
(`devices/blackberry-playbook/kernel/000*.patch`; `kernel/patches/7.3.3-series/`
is a set of symlinks to the same files) and **before** building:

```bash
K=local/kernel-tree
for p in devices/blackberry-playbook/kernel/000*.patch; do
    git -C "$K" apply "$p"          # or: patch -d "$K" -p1 < "$p"
done
tar -xJf kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz \
    -C "$K/drivers/gpu/drm"
# required: GEM / dumb / PRIME on the pvr node (see below)
patch -d "$K/drivers/gpu/drm" -p1 \
    < kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch
cp kernel/winchester-7.3.3.config "$K/.config"
```

### `patches/0001-pvrsgx-gem-dumb-prime.patch` — GEM, dumb buffers and PRIME

**Why.**  As shipped, `pvr_drm_driver` advertised only `DRIVER_RENDER`: no
`DRIVER_GEM`, no `dumb_create`, no `gem_prime_*`.  Measured on the unit, with
`errno` left at 0 by DRM core:

| operation | result |
|---|---|
| `DRM_IOCTL_MODE_CREATE_DUMB` on `card1` | `-1` |
| `drmPrimeFDToHandle()` on the pvr nodes | `-1` |
| `gbm_bo_get_fd_for_plane()` on a pvr BO | `-1` |
| `gbm_bo_get_handle_for_plane()` | `0xffffffff` |

so a GBM client could not export a buffer from the pvr node — which is what WPE
WebKit's GBM accelerated surface, and any other dmabuf-sharing application,
needs.  libdbm allocates its buffers with `CREATE_DUMB`, so the missing op also
forced the whole desktop to borrow buffers from omapdrm.

**What it does.**  Adds `pvr-gem.{c,h}` (a `drm_gem_dma` object with
`get_sg_table`/`vmap`/`mmap` and an `export` hook, plus a 32bpp linear
`dumb_create`), and sets `DRIVER_GEM`, `.dumb_create`,
`.gem_prime_import_sg_table` and the module object list.

**Measured effect** (`card1`, 1024×600): `gbm_bo_create` went from *FAILED* to
`plane_count=1 fd_for_plane0=5 gbm_bo_get_fd=6`, with a full
`CREATE_DUMB → PrimeHandleToFD → PrimeFDToHandle` round-trip.  The render node
(`renderD129`) is unchanged: the DDK refuses non-`RENDERING` usage there and
allocates device memory for `RENDERING`, so it still exports nothing.

**Two build-system facts, both found the hard way:**

1. **This tree never defined `-DMODULE`.**  `MODULE_IMPORT_NS("DMA_BUF")` in
   `services4/srvkm/env/linux/dmabuf.c` therefore compiled to nothing while the
   `dma_buf_*` calls stayed, and `modpost` rejects that link ("uses symbol …
   does not import it").  The patch adds `ccflags-y += -DMODULE` — the previous
   line was commented out with a note about `AcquireGPTimer`, and the module
   loads and runs normally with it.
2. **All nine SoC variants share one set of `.o` files** (the Makefile's own
   comment admits this).  `dmabuf.o` therefore ends up stamped with whichever
   variant was compiled last (`pvrsrvkm_dra7_….import_ns=DMA_BUF`), so modpost
   attributes the namespace import to the wrong module.  Build **only the
   variant you need**, e.g.

   ```bash
   make ARCH=arm CROSS_COMPILE=$CROSS_COMPILE M=drivers/gpu/drm/pvrsgx modules \
     CONFIG_ARCH_OMAP3= CONFIG_SOC_AM33XX= CONFIG_SOC_AM43XX= \
     CONFIG_SOC_OMAP5= CONFIG_SOC_DRA7XX=
   ```

**Deploying it.**  The result depends on `drm_dma_helper`, so the module index
must be regenerated after the copy (`depmod -a 7.3.3`) or the next boot fails
with `Unknown symbol drm_gem_dma_*`.  Keep the previous `.ko` aside; rollback
is a copy plus `reboot -f`.  A module change always costs a boot (never unbind
`pvrsrvkm` live, trap 383).

The integration itself lives in the main patch and the config:
`drivers/gpu/drm/Kconfig` sources `pvrsgx/Kconfig`,
`drivers/gpu/drm/Makefile` adds `obj-$(CONFIG_SGX) += pvrsgx/`,
`mm/vmalloc.c` exports `__vmalloc_node_range_noprof` (the driver calls it and
modpost fails without the GPL export), the board DTS enables `&sgx_module`,
and `kernel/winchester-7.3.3.config` selects `CONFIG_SGX=y`,
`CONFIG_PVRSGX_1_17_4948957=y` (+ABI), `CONFIG_SGX_DRM=y`, `CONFIG_SGX_OMAP=m`.
The pvrsgx Makefile builds nine variants; only
`pvrsrvkm_omap4_sgx540_120.ko` is packaged.

Reference: `docs/reports/244-sgx540-kernel-bringup-2026-11-15.md`,
`DECISIONS.md` §77, traps 275/276.
