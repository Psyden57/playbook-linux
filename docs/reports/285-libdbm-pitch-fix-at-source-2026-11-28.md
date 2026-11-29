# Report 285 — the libdbm pitch bug fixed at source (session 87)

Date: 2026-11-28 (host-local; the unit was on UTC 2026-11-29).  **On the unit, one boot, no flash, no media write, no
firmware or module change.**  Closes the one deliverable that survived report
284's correction.

## The result

`libdbm`'s 8× allocation waste is fixed **at source**, built for the unit's musl
root, and validated against omapdrm as an A/B.  Measured through the library's
own `dbm_buffer_create()`, reading the kernel's own GEM total:

| requested | upstream `dbm.c` | patched `dbm.c` |
|---|---|---|
| 2 457 600 B | **19 660 800 B (8.00×)** | **2 457 600 B (1.00×)** |
| 4 096 000 B | **32 768 000 B (8.00×)** | **4 096 000 B (1.00×)** |
| 1 048 576 B | **8 388 608 B (8.00×)** | **1 048 576 B (1.00×)** |

Both arms produced by `tools/bench/gpu/build-libdbm.sh` from the committed
sources, each pushed with its md5 verified (`9a5fe36b…` stock, `4a86f6f2…`
patched), each run with its own library in place.  So this is a real A/B, not
two readings of the same file.

## The defect, and why the source was worth having

`dbm.c`'s `buffer_create()` asks the dumb-buffer API for a linear buffer as

```c
create_dumb_req.height = size;   /* total bytes used as a HEIGHT */
create_dumb_req.width  = 1;      /* one 8-bpp column                   */
create_dumb_req.bpp    = 8;
```

The dumb-buffer API has no "bytes" mode, and **omapdrm aligns the scanline
pitch** (`drm_mode_size_dumb(dev, args, SZ_8, 0)`).  With `width = 1` the pitch
is rounded up from 1 to 8, so the allocation becomes `8 × height` = 8× the
request.  Report 271 measured exactly this (19 660 800 B for a 2 457 600 B
frame) but had no source, so the fix was an `LD_PRELOAD` shim on `ioctl`
(`tools/bench/gpu/dbmfix.c`) — which is what has been deployed since session 70.

**The fix is one line of intent:** re-express the same byte count as one wide
8-bpp scanline, `width = size; height = 1`, so the pitch is already 8-aligned
and `size == pitch × 1 == the request`.  This is precisely what `dbmfix.c` does
on the way past, now applied where the defect is.

## Provenance: this is genuinely the library we ship

Not an assumption — checked three ways:

* **The device's `libdbm.so.1.17.4948957` exports exactly this source's 17
  `dbm_*` symbols**, and its strings carry `dbm_helpers.c`, matching the
  `dbm/Makefile.am` source list (`dbm_helpers.c dbm.c`).
* **`configure.ac` pins `ddk_version 1.17.4948957`**, i.e. the same DDK version
  as the shipped blob, and `dbm/Makefile.am` derives the soname from it
  (`LIBDBM_VER = libdbm.so.$(ddk_version)`).
* The file is **LGPL-2.1** (`Copyright (C) 2022 Ivaylo Dimitrov`), so vendoring
  it is clean.

**Upstream has not fixed it.**  The last change to `dbm/dbm.c` is
`17ba0239c0` (2025-01-08, "Fix drmPrimeHandleToFD() flags"); the `width = 1`
creation is unchanged on `master`.  So this is a carried patch, not a
"use a newer commit".

Upstream also **installs no header** (`dbm/Makefile.am` installs only the
library), so `dbmcheck.c` declares the four entry points itself.

## What was built

| path | what |
|---|---|
| `kernel/vendor/dbm-1.17.4948957/dbm.c` | the patched source (one hunk) |
| `kernel/vendor/dbm-1.17.4948957/dbm_stock.c` | **unpatched upstream, byte-identical to `94ea3944` (`8270fdf1…`)** — the control arm |
| `kernel/vendor/dbm-1.17.4948957/{dbm.h,dbm_helpers.c,dbm_helpers.h,config.h,include/}` | the rest of the build; `config.h` is a stand-in for the autotools output, `include/` holds the two headers libdrm/gbm do not install for this vintage |
| `tools/bench/gpu/build-libdbm.sh` | builds either arm; `--stock` for the control |
| `tools/bench/gpu/dbmcheck.c` | the harness: allocates through `dbm_buffer_create()`, reads the kernel's GEM delta |

`dbmcheck` reports the **delta of the kernel's own total** across an allocation
with the buffer still alive.  The per-object debugfs lines key on the GEM object
*name*, not the handle a caller holds, so a delta is the only trustworthy read
here — the same "the number must come from the kernel's record" rule the
session-70 probes used.

**A toolchain note worth keeping:** the repo has two cross-compilers, and this
matters.  `local/toolchains/armv7-eabihf` is **glibc** (`ld-linux-armhf.so.3`);
the unit is **musl** (`ld-musl-armhf.so.1`).  A glibc `libdbm.so` will not load.
Building with `MUSL_CC` gives `NEEDED libc.so`, which is correct on the unit.

## Where this leaves the deployment

**Not deployed — and the reason matters.**  The desktop is **llvmpipe**
(DECISIONS §119): `/usr/lib/dri/` does not exist and no closed `pvrsrvkm` is
loaded, so nothing renders on the SGX.  But `libdbm` *is* live: `catacomb`,
`tabula` and `epitaph` all map `/usr/lib/libdbm.so.1.17.4948957`, launched via
`tinydm` → `autologin` → `/usr/share/wayland-sessions/catacomb.desktop`
(`Exec=/usr/local/bin/catacomb-dbmfix`), with `DBMFIX=1
LD_PRELOAD=/usr/local/lib/dbmfix.so`.  Live omapdrm GEM is 7 700 480 B in 3
objects, i.e. the shim is holding it down right now.

So the source patch is **a replacement for a workaround that is currently
carrying the desktop**, not a fix for a live 8× regression.  Retiring the shim
needs, in one deploy and ideally one boot:

1. ship the patched `libdbm.so` as `/usr/lib/libdbm.so.1.17.4948957` (keeping
   the stock file as `.stock`), symlinks `libdbm.so`/`libdbm.so.1` unchanged;
2. repoint `catacomb.desktop` `Exec=` to plain `catacomb` and remove the
   `catacomb-desktop.orig` step / `catacomb-dbmfix` wrapper from the path;
3. keep `/usr/local/lib/dbmfix.so` on disk for one boot as the revert;
4. confirm on the panel that the desktop composites, and that pinned TILER is
   **flat, not climbing** — the session-70 acceptance test (59.4 → 9.5 MiB).

**Not done this session, deliberately:** the deploy touches the live desktop,
and the operator decides when that happens.  Also note the hd3 rebake
(`tools/rebake-hd3.sh`) takes no `DBMFIX_SO` once the shim is retired, so the
rebake path needs the same edit when the deploy is made.


## DEPLOYED (session 87, same session) — the shim is retired

The operator approved the deploy as "cleaner than the shim, which was a
workaround".  Done in one boot with the acceptance test passed:

| check | result |
|---|---|
| `/usr/lib/libdbm.so.1.17.4948957` | **`fb3b33507ea7b552088fa1104220e8c8`** (the patched build) |
| `.stock` preserved beside it | `9a49693765ec8d10d4710b7e9c897afc` |
| SONAME | `libdbm.so.1` — **matched to the shipped library**; the first build had none, because upstream gets it from libtool's `-version-info` and our direct `-shared` link did not.  Without it the loader would record the *file name*, a real latent difference.  `build-libdbm.sh` now passes `-Wl,-soname,libdbm.so.1`. |
| `/usr/share/wayland-sessions/catacomb.desktop` | `Exec=catacomb` (plain), matching the shipped `.orig`; the old file kept as `.dbmfix-bak` |
| processes preloading `dbmfix.so` | **0** |
| catacomb | running, maps the patched `/usr/lib/libdbm.so.1.17.4948957` |
| panel | LVDS `dpms On`, backlight `bl_power` 0 |
| omapdrm GEM | **7 700 480 B in 3 objects — identical to the shim's result** |

**The identical GEM total is the correct outcome, not a null result:** the shim
already produced 1.00×, so the source patch must reproduce it.  What changes is
that the fix is now unconditional — no `LD_PRELOAD`, no exec wrapper, no repointed
`.desktop` — so a client launched outside catacomb's environment gets it too.

**Still owed:** `tools/rebake-hd3.sh` takes a `DBMFIX_SO=` argument that should be
retired now that the shim is gone, so the next hd3 rebake does not reintroduce it.

**One thing this deploy does not touch:** `dbmfix.c` and `.so` remain on the unit
and in the tree as the revert and as this report's control arm
(`build-libdbm.sh --stock` builds the same comparison from source).

## What this does NOT establish

* **Nothing about the render wall.**  omapdrm is the scan-out path; the SGX540
  stall is unchanged and unrelated.
* **Nothing about `pvr_dri`.**  The closed userspace *also* uses this library
  (`libdbm` is the DDK's own), and the pitch fix will apply to it too, but the
  closed stack does not load (modprobe), so that path is untested here.
* The 8× figure is measured **through this harness**, on this kernel's omapdrm.
  It reproduces report 271's number exactly, which is the cross-check.

## Provenance

* `https://github.com/maemo-leste/sgx-ddk-um` @ `94ea394473ea72db5e77cdf49e4bb3a8491ced09`:
  `dbm/{dbm.c,dbm.h,dbm_helpers.c,dbm_helpers.h,Makefile.am}`, `configure.ac`.
  LGPL-2.1.
* Unit: `7.3.3`, `/dev/dri/renderD128` = omapdrm, `card1` = pvr,
  `dri/0/gem` = omapdrm's record.  Boot up 55 min, `resets 1` (so this is not a
  fresh-boot measurement — none was needed: the harness allocates, it does not
  render).
* `tools/bench/gpu/{dbmcheck.c,build-libdbm.sh}`; report 271 and DECISIONS §104
  for the original diagnosis.
