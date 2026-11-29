# Session 87 (absolute; Linux-era 81) — 2026-11-28

**Subject: the libdbm 8× pitch bug fixed at source.**  Report 284 left exactly one
deliverable standing after the operator corrected its two wrong findings: build the
`dbm/` source that maemo-leste publishes, patch the pitch defect where it lives,
and retire the `LD_PRELOAD` shim.  That is done and A/B-validated.  Nothing was
flashed, no media was written, the firmware and module were not touched, and the
render wall is untouched.

## What was done

**1. Established that the published source IS the library we ship** — three checks,
not an assumption:

* The unit's `/usr/lib/libdbm.so.1.17.4948957` exports exactly the 17 `dbm_*`
  symbols this source defines.
* It carries the `dbm_helpers.c` string, matching `dbm/Makefile.am`'s source list
  (`dbm_helpers.c dbm.c`).
* `configure.ac` pins `ddk_version 1.17.4948957`, the same DDK version as the
  shipped blob, and `dbm/Makefile.am` derives the soname from it.

Upstream **has not fixed the defect** — the last `dbm/dbm.c` change is
`17ba0239c0` (2025-01-08, "Fix drmPrimeHandleToFD() flags") and the `width = 1`
creation is unchanged on `master`.  So this is a carried patch, which is why the
unpatched file is vendored too.

**2. Fixed it at source.**  `buffer_create()` asked for `height = size; width = 1;
bpp = 8`.  The dumb-buffer API has no bytes mode and omapdrm aligns the scanline
pitch (`drm_mode_size_dumb(dev, args, SZ_8, 0)`), so a 1-pixel pitch rounds to 8
and the allocation is 8× the request.  The patch is `width = size; height = 1`:
one wide 8-bpp scanline, pitch already 8-aligned, `size == pitch`.

**3. Built both arms and validated the A/B.**  `tools/bench/gpu/build-libdbm.sh`
builds either arm from committed sources (`--stock` for the control).
`tools/bench/gpu/dbmcheck.c` allocates through the library's own
`dbm_buffer_create()` against omapdrm and reads the kernel's GEM total delta:

| requested | stock (`dbm_stock.c`) | patched (`dbm.c`) |
|---|---|---|
| 2 457 600 B | **19 660 800 B (8.00×)** | **2 457 600 B (1.00×)** |
| 4 096 000 B | **32 768 000 B (8.00×)** | **4 096 000 B (1.00×)** |
| 1 048 576 B | **8 388 608 B (8.00×)** | **1 048 576 B (1.00×)** |

`dbm_stock.c` is byte-identical to upstream `94ea3944` (`8270fdf1…`), so the
control is genuinely unpatched.

## Method failure and its fix

**The first A/B run was invalid and would have been reported as a null.**  The
shell copied the patched library *before* the first arm ran, so both arms read
1.00× and the patch appeared to change nothing.  What caught it: each arm's md5
was printed beside its result, and two identical results under two different
labels is the tell.  Re-run as `cp <arm> libdbm.so; md5sum; run` per arm, it is
clean and reproducible.  Recorded as **trap 450** — the same class as trap 448's
"sample only once the job is provably in flight": an instrument state that is not
the state the label claims.

Two smaller instrument lessons from the harness itself, both mine not the
library's:

* `dbm_buffer_create()` returns `dbm_buffer *`, not `int` — I first declared it
  from the docstring rather than `dbm.c`.
* The per-object debugfs lines key on the GEM object **name**, not the caller's
  handle, and destroying the buffer before reading removes it from the record.  A
  before/after **total** with the buffer held alive is the sound read.

## Toolchain

`local/toolchains/armv7-eabihf` is **glibc** (`ld-linux-armhf.so.3`); the unit is
**musl** (`ld-musl-armhf.so.1`), so a glibc `libdbm.so` will not load.  Built with
`MUSL_CC`, `NEEDED libc.so` — correct on the unit.  Also needed: the two headers
libdrm/gbm do not install for this vintage (`xf86drm.h`, `gbm.h`), vendored under
`kernel/vendor/dbm-1.17.4948957/include/`, and a stand-in `config.h` (autotools'
output is not needed — the file uses nothing from it).

## Why it is not deployed

The desktop is **llvmpipe** (DECISIONS §119): `/usr/lib/dri/` does not exist and
no closed `pvrsrvkm` is loaded, so nothing renders on the SGX.  But `libdbm` is
live — `catacomb`, `tabula` and `epitaph` all map the stock
`/usr/lib/libdbm.so.1.17.4948957` with `DBMFIX=1
LD_PRELOAD=/usr/local/lib/dbmfix.so`, launched via `tinydm` → `autologin` →
`/usr/share/wayland-sessions/catacomb.desktop`
(`Exec=/usr/local/bin/catacomb-dbmfix`).  Live omapdrm GEM: 7 700 480 B, 3
objects — the shim is holding it down.

So this **replaces a workaround that is currently carrying the desktop**.  The
deploy touches the live compositor, so it is the operator's call.  The exact
steps are in report 285 §"Where this leaves the deployment": ship the patched
library keeping `.stock`, repoint `catacomb.desktop` `Exec=` to plain `catacomb`,
keep `dbmfix.so` on disk for one boot as the revert, confirm on the panel that the
desktop composites and that pinned TILER is **flat, not climbing** (the session-70
acceptance test, 59.4 → 9.5 MiB).  The hd3 rebake takes a `DBMFIX_SO=` argument
that also needs editing when the shim goes.

## Bench, measured at the open (not assumed)

`7.3.3`, up 55 min.  Firmware `kick18ccb` (`d4087521…`) and module `96368b07…` —
both match HANDOFF §1.  **`BOOTCTR_FCTRY 0x25`** (`pbrpmb: topup: 0x25 >=
threshold 0x1e, no write`; `record@196 = 25000000`); HANDOFF §1's `0x31` was
stale and is corrected.  `resets 1` on this boot — fine, because the harness
allocates rather than renders; any *render* measurement still needs `resets 0`.
`usb0` up, `wlan0` down.  DRM: `card1`/`renderD129` = pvr, `card0`/`renderD128` =
omapdrm, `dri/0/gem` = omapdrm's record.

## Artefacts

New: `docs/reports/285-libdbm-pitch-fix-at-source-2026-11-28.md` and
`docs/reports/286-launch-stub-other-pds-2026-11-28.md`;
`kernel/vendor/dbm-1.17.4948957/{dbm.c,dbm_stock.c,dbm.h,dbm_helpers.c,dbm_helpers.h,config.h,include/}`;
`tools/bench/gpu/{build-libdbm.sh,dbmcheck.c}`.  Updated: INDEX (285, 286), STATE,
DECISIONS §135 and §136, KNOWN-ISSUES traps 450/451 and trap 396 corrected,
HANDOFF §1's BOOTCTR correction.

## Still open

**The render wall.**  The VDM never leaves the control stream and `MTE_EMIT` b17
holds it there (trap 447).  Unchanged by anything this session.

**The `OTHER_PDS` lead is CLOSED, without a boot (report 287).**  I proposed setting
the `OTHER_PDS_INFO` `DM_EVENT` bit (`0x13c01 | 0x1800`) as a one-bit experiment.
**`DM_EVENT` is already set in our value** — `0x00013c01 & 0x00001800 = 0x00001800`
— so the write would have been a **no-op**, and the resulting "the bit did not move
the wall" would have been true and meaningless.  The real difference is **b16
alone** (`ours ^ vendor = 0x00010000`), bit 3 of `ATTRIBUTE_SIZE`, a *per-program*
field; and reading our value with the vendor's layout gives an **impossible** result
(144 B of attributes in a 16 B segment), which proves the two names share an offset
but not an encoding.  So `EXEC` we already write, `DATA`/`INFO` are per-program and
coherent for ours, and **the launch-stub rewrite (§118) is the only remaining
option** — the operator's decision, not a boot.

The tell was mechanical and I did not run it: `ours & MASK`.  Recorded as **trap
452**.  Fourth instance in three sessions of reporting a plausible value without
computing it — and the first caught before it cost a boot.

**Also recorded: a module rebuild does not reproduce the shipped binary**
(`a0a2ad3f` vs `96368b07`, 2048 B apart), because the work tree carries the
project's accumulated driver work and the link is not bit-reproducible here.  So
"prove the revert" for a module means proving it **at source**; the shipped module
is preserved on the unit as `powervr_sgx.ko.s87clean`.

**The wider question, still unanswered:** the open µkernel versus the parked
vendor stack.  Session 87 established that the vendor stack is complete on the
unit and parked by one `modprobe.d` line, and that its WebKit-specific defect is a
single missing `BufferGetFd` export in the closed `libsrv_um` — not a broken stack.
That is now a decision for the operator rather than a premise.
