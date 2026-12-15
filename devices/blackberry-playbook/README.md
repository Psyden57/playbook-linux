# `devices/blackberry-playbook/` — the port, in the shape upstream expects

This directory is the **device folder** for the BlackBerry PlayBook (OMAP4430
ES2.2 "winchester"), laid out the way
[`cheip-os/docs/PORTING.md`](https://github.com/cheipstudio-cmyk/cheip-os/blob/main/docs/PORTING.md)
defines it: a `devices/<codename>/` folder of numbered kernel patches with a
header each, a `device.json`, and whatever else is device-specific — while the
system itself never contains a device check.

**This directory is canonical.**  The patches live here and
`kernel/patches/7.3.3-series/` is a set of **symlinks** to them, so the build
notes that point at `kernel/patches/` and the Cheip layout each resolve to one
file.  The folder passes Cheip's own checker:

```sh
python3 tools/device_check.py devices/blackberry-playbook    # from a cheip-os checkout
# devices/blackberry-playbook: ok
```

It was produced in **session 95** from the single 67-file patch the port had been
carrying (**+7546/−84**), which could not be offered upstream as it stood.  **The
original is archived, not deleted:**
`kernel/archive/monolith/0001-playbook-winchester-7.3.3-monolith.patch`.  Do not
build from it — it still carries the bring-up tracing `0005` no longer has.

## The split, and what each part is for

| patch | files | +/− | purpose |
|---|---|---|---|
| `kernel/0001-board-dts.patch` | 6 | +1518/−7 | **Board description.** The DTS is the real upstream vehicle: `omap4-winchester.dts` (the whole board), plus the small `omap4.dtsi`, `omap4-l4.dtsi`, `omap4-l4-abe.dtsi`, `twl6030.dtsi` and the DTS `Makefile` entry. |
| `kernel/0002-new-drivers.patch` | 19 | +3567/−0 | **New drivers written for this board:** `playbook-munin` (touchscreen), `playbook-wm8994` (audio card), `isl9519` (charger), `cm3217` (ambient light), `leds-fan5702` (backlight fan), `pbmon` (the panel-monitor misc device), and their Kconfig/Makefile lines. |
| `kernel/0003-generic-fixes.patch` | 8 | +101/−9 | **Generic fixes that are submittable as they are:** `u_ether` TX alignment for musb HSDMA, the `omap2430` mailbox mutex, `phy-twl6030-usb` comparator lifetime, `phy-omap-usb2` phy refcount, the `wl12xx` CAM/firmware-floor change, and an `omap-mcbsp` stream-reconfiguration fix. |
| `kernel/0004-display.patch` | 4 | +1202/−58 | **The display chain:** `dsi.c`, `pll.c`, `dss.c` and the `tc358764` bridge. This is the largest *real* work item — the reference-OS DSI timing/PHY register set, the TC358764 programming order and self-test, and the PLL words. |
| `kernel/0005-board-hacks.patch` | 8 | +111/−3 | **Board hacks and vendor enablement, deliberately quarantined:** `omap4-common.c` (DRAM barrier off), `clk-twl.c` (clk32kg force-enable), `twl-core.c` (watchdog reload), `wm8994-core.c` (runtime-PM forbid), `omap_hsmmc.c` (the CMD0 stray-stat fix plus a runtime-PM device link to its ti-sysc parent), `io.c` (the DEBUG_LL ring mapping) and the `pvrsgx` Kconfig/Makefile hooks. **None of these should go upstream as they are**; each needs a proper fix, and they are separated here so they cannot hide inside the real patches. **Functional only** — all PB tracing is gone (session 95 and 96) — and **compile-checked**. |
| `kernel/0006-vendor-prefixes.patch` | 1 | +4/−0 | **Registers the `blackberry,` and `rim,` vendor prefixes** in `vendor-prefixes.yaml`. Without it every board node fails `dtbs_check` with "does not match any of the regexes" — the kind of thing an upstream reviewer rejects on sight, so it is its own patch. |
| `kernel/0007-decompressor-xz-lookahead.patch` | 1 | +15/−2 | **Extracted from `0900` — a real bug.**  The LZMA range decoder reads a few bytes past the end marker; `input_data_end` leaves no slack, so `rc_read()` runs off the buffer and faults before the kernel Image exists.  Hands it `_edata` instead.  Session 95 found this by reading `0900` line by line, not by instrumenting. |
| `kernel/0008-ti-sysc-no-idle-on-init.patch` | 1 | +12/−0 | **Extracted from `0900` — a real workaround.**  A child's runtime-resume does not resume its `ti-sysc` parent, so its first register access can stall on an idled L4 target.  Sets `SYSC_QUIRK_NO_IDLE_ON_INIT` for this machine.  Board workaround, not upstream-ready: the real fix is in `ti-sysc`'s runtime PM. |
| `kernel/0009-wdt2-pet-timer.patch` | 1 | +135/−0 | **Extracted from `0900`, rewritten session 96 — a real requirement.**  The loader arms WDT2 with a 7.812 s window (`WLDR = 0xfffc1800`) and nothing in mainline pets it, so the board resets a few seconds into boot.  Polled disable at `gic_of_init` bridges the window; at late_initcall it rewrites WLDR to 58.6 s, enables, **WTGR-kicks immediately** (WSPR enable only *resumes* the counter — trap 493) and pets via WTGR every 10 s.  Belongs in the watchdog driver; lives here because WDT2 must be petted before any driver can probe. |
| `kernel/0010-debug-ll-backend.patch` | 6 | +209/−1 | **Extracted from `0900` (session 96) — functional, mis-filed as instrumentation.**  The DEBUG_LL ring backend (`DEBUG_PLAYBOOK_BC` + `omap4bc.S` + `uncompress.h` putc + `head.S` early maps) the tracked config selects, the `__vmalloc_node_range_noprof` export the modular PVR driver needs, and the `active_rate/active_width` fields `0003` uses.  Without it the series neither boots (config trap below) nor builds the McBSP module. |
| `kernel/0900-debug-instrumentation.patch` | 16 | +525/−5 | **Bring-up instrumentation, debug only.** `pb_event`/`pb_state` checkpoints across `mm/`, `init/`, `kernel/async.c`, `base/power/runtime.c`, `base/dd.c`, `bus/ti-sysc.c`, `gpio-omap.c`, `mmc/core`, `irqchip/irq-gic.c`, and the early-entry markers in `head.S`/`compressed/*`.  Never ship this.  (Session 96: functional hunks moved to 0010.) |

Totals (measured, `git apply --numstat` against pristine 7.3.3 — see trap 491;
re-extract the tarball, never trust `local/pristine/linux-7.3.3/`): the
production series **0001–0010 is 56 files, +6891/−85**; adding `0900` (debug
builds only) gives **72 files, +7416/−90**.  The original was **67 files,
+7546/−84** — the difference is the bring-up tracing that no longer ships plus
the lines the new patches add.  Not a split error.

## THE DISQUALIFIER — resolved in session 96

**The tracked config was `0900`'s config, and booting proved it did not boot
without it.**  `kernel/winchester-7.3.3.config` carries
`CONFIG_DEBUG_PLAYBOOK_BC=y`, a symbol defined only in `0900`
(`arch/arm/Kconfig.debug`).  Without `0900` kconfig drops the unknown symbol
**silently**, then `DEBUG_LL_INCLUDE` falls through its default chain to
`debug/8250.S`, pulling in `DEBUG_OMAP2UART1=y` — early printk aimed at
**UART1 at 0x4806a000**, which the board DTS does not enable.

**Measured, not reasoned** (session 95, on the unit):

| build | result |
|---|---|
| 0001–0006 **+ 0900**, tracked config | **boots**; `7.3.3 #2 SMP`, desktop up, panel correct |
| 0001–0006 **without 0900**, same config | backlight on, both Tux on screen, then **resets in 1–2 s**, looping |

**Resolved (session 96):** the backend moved to `0010-debug-ll-backend`
(the first fix option below), and the remaining reset cause was WDT2
semantics (trap 493: enable *resumes*, WTGR *reloads*; the old kick was a
poll-less disable). 0001–0010 with no `0900` now boots to userspace,
verified with candidates H and the pmbootstrap r5. The alternative fix
(not taken) was a production config with no `DEBUG_PLAYBOOK_BC` —
`DEBUG_LL=n` does not hit the dangling `mach/debug-macro.S` fallback in
practice because `debug.o` is gated on `CONFIG_DEBUG_LL` and the include
is guarded (`arch/arm/kernel/head.S:23`); session 95's `debug.o` failure
was its own hand-invoked target (trap 490).

Two flashing mistakes made while finding this are recorded as traps so they are
not repeated: a build that "succeeds" while reusing a stale `debug.o` is not a
build (the config edit looked validated and was not), and `build_kernel_image.py`
overwrites the tracked image on *any* argument (trap 488).

## Device-tree bindings — required to upstream, and the original patch had none

`kernel/bindings/` holds a YAML binding for each device with a `compatible`
string, because **upstream will not take a driver with no binding** — and the
original 67-file patch contained **zero** of them (verified: no
`Documentation/devicetree/bindings` hunk and no `.yaml` in it at all).  Each is
written to be dropped straight into the kernel at this path:

| binding | goes to |
|---|---|
| `rim,playbook-munin.yaml` | `Documentation/devicetree/bindings/input/touchscreen/` |
| `capella,cm3217.yaml` | `Documentation/devicetree/bindings/iio/light/` |
| `fairchild,fan5702.yaml` | `Documentation/devicetree/bindings/leds/` |
| `intersil,isl9519.yaml` | `Documentation/devicetree/bindings/power/supply/` |

They were validated with the kernel's own tooling, not by eye — `dt-doc-validate`
for the schema and `dt-validate` against the real board DTB inside a full
bindings tree.  **All four validate clean, and the four board nodes
(`touchscreen@65`, the charger, the `led@` children, the light sensor) report no
errors against them.**  Two things this found and fixed:

* `rim,playbook-munin`'s calibration is **four** u32 cells, not three — the DTS
  carries the QNX `scaling.conf` four-point form (`172 1108 102 922`), and the
  binding now says so;
* the `rim,` and `blackberry,` prefixes were **not registered upstream**, which
  is why `0006-vendor-prefixes.patch` exists.

`dt-validate` over the **whole** DTB still reports ~273 lines, and **none are
from these four bindings**: they are pre-existing board issues in the upstream DT
(`simple-pm-bus` nodenames, `clock-output-names` without `#clock-cells`, several
`ti,abb-v2` properties, the `tc358764` binding wanting three supplies the board
does not model, `panel-lvds` without a panel-specific compatible).  Those are a
real upstreaming to-do and are **not** fixed here — fixing the DT is a larger job
than splitting the patch, and it is recorded under `7a-port-clean`.

## The hard fact, and how it was resolved

**As first split, class (d) could not be dropped, because class (f) depended on
it.**  `0005-board-hacks.patch` carried **30 lines** of `pb_event()` tracing
(two `#include <linux/pb_event.h>` and 28 calls) in `omap_hsmmc.c` and
`twl-core.c`, and `pb_event()` / the header exist only in
`0900-debug-instrumentation.patch`.  Applying `0001`–`0005` without `0900`
therefore did **not** build, which made "the debug patch can be dropped without
losing a capability" false.

**Resolved in session 95: first the `pb_event` calls, then everything else.**  `0005` is now **functional only**: no `pb_event()`, no `pb_trace`
module parameter, no `pb_mmc_state()`, no `PB*` `pr_debug()`/`pr_info()`.  What
remains is behaviour.  **Verified four ways:**

1. all ten patches apply **in order** to a genuinely pristine 7.3.3 tree (from
   `local/pristine/linux-7.3.3.tar.xz`, verified `PlayBook` count 0) with **0
   rejects**, and `0900` also applies alone — see trap 491 for why the
   `local/pristine/linux-7.3.3/` directory must not be used for this;
2. the resulting `omap_hsmmc.c` **compiles with no warnings and no errors**
   (`make ARCH=arm CROSS_COMPILE=arm-linux- drivers/mmc/host/omap_hsmmc.o`);
3. the whole series **builds** a zImage and the board DTB from pristine 7.3.3 +
   `0001`–`0006` (no `0900`) + `kernel/winchester-7.3.3.config` + the vendored
   pvrsgx drop;
4. `0900` still applies cleanly on top for a debug build.

**It did not boot as first split (session 95)** — resolved in session 96, see "THE
DISQUALIFIER" above.  Compiling was the wrong test; the config silently requires
a symbol `0900` defines, and without it early printk is aimed at a UART the board
does not wire, so the kernel dies 1–2 s after SMP with the panel lit and Tux on
screen.  **"Builds" must never again be written as if it meant "boots".**

(The kernel build was done out-of-tree in a scratch copy, since removed; the bench
kernel tree was not modified, verified by md5.)

**The tracing is recoverable from git** — the previous version of
`0005-board-hacks.patch` (commit `74d52eb`) has all of it, should MMC bring-up
ever need those `PBREQ`/`PBIRQ` dumps again.  It is deliberately *not* carried
into `0900`: that patch does not touch `omap_hsmmc.c`, and re-adding it there
would be a different, larger change than the brief asked for.

Two consequences in the diff should not be "fixed":

* in `twl-core.c` the watchdog code keeps an empty `else { }` branch where a
  `pb_event()` used to be — harmless C, and removing it belongs with the proper
  rewrite of that hack;
* in `omap_hsmmc.c`'s probe path the `device_link_add()` was previously an
  *argument inside* a `pr_debug()`, so its side effect only happened when debug
  output was enabled.  It is now a real statement, which is what the comment
  always claimed.  **This is a behaviour change, and a fix.**

## Applying it

Patches are ordinary `git apply` patches with a `Subject:` header, ordered so
they apply in sequence to a pristine **Linux 7.3.3** tree:

```sh
cd linux-7.3.3
for p in devices/blackberry-playbook/kernel/000*.patch \
         devices/blackberry-playbook/kernel/0900-*.patch; do
    git apply "$p"
done
```

`0900` is last on purpose: it is optional once the `pb_event` entanglement
above is resolved, and it must never be part of a production series.

## What is deliberately not here

* `kernel/*.config` — the running kernel's `.config` lives with the build tree
  (`local/kernel-tree`, report-level detail in `project/KERNEL-PORT.md`).  Add
  it here when the port is offered upstream, as `devicejson`/pmaports expects.
* `ucm/` — the WM8994 audio routing is in the DTS and the `playbook-wm8994`
  card driver for now; a UCM file is a packaging task (`7a-pkg`).
* `boot/` — the PlayBook's boot chain is a CRC-sealed chainloader image and an
  initramfs, not a U-Boot/LK setup, so there is nothing here that maps to
  Cheip's `boot/` (see `project/BOOT-CHAIN.md`).

## Hardware status (tracked like the other Cheip devices)

Two different claims are kept apart, because bare-Linux verification and
Cheip detection are not the same thing (operator correction, session 98).
`device.json` carries the machine-readable form.

**Works in the kernel** (bare-Linux BusyBox measurements, re-verified
live session 98): display (TC358764/omapdrm 1024×600), Munin touch,
USB RNDIS/ACM gadget + SSH, backlight (LM3532), FAN5702
status LED, Wi-Fi WL1283 (**flaky**: manual connect 1–2 s, unattended
autoconnect ~100 s NM backoff; FW watchdog on failed auths), WM8994
audio speakers+headphones at 48 kHz, ISL9519+TWL6030 charging and
BQ27541 gauge, MPU3050 gyroscope (live IIO), CM3217 ambient light,
TMP103 temperature, cpufreq. GPU hardware works (closed SGX540 DDK via
pvrports, `GL_RENDERER: PowerVR SGX 540` cold-verified); the Cheip desktop
runs on Skia OpenGL (GPU) and is smooth since session 100's ALPHA8 atlas
fix (`gpu-ui` now listed in *works*; ~32 fps main, 20–28 fps Settings).

**Works in the kernel, NOT detected right by Cheip yet:** charging/battery
(the UI freezes at its shell-start reading — `smooth_battery`'s 2 %/min
rate limit plus a 2220 mAh Nokia gauge profile over two competing
power_supply gauges), audio playback through Cheip (card enumerates,
`has_audio` true, but no `DAC1 Volume` control and the asound/UCM path
is unverified; bare-Linux `pbplay` works), auto-rotate (needs
`in_accel_x_raw`; no BMA150 accel device registers on the clean stack —
only gyro+magnetometer IIO devices exist, so the accel's presence is
itself unverified here).

**Missing:** hardware buttons — power, volume up/down, play/pause (no
input device registers: `omap4-keypad` probe fails with "rows/columns
not specified", no keypad/`gpio-keys` node in the board DTS; Cheip's
`keys.rs` evdev thread handles `KEY_POWER`/`KEY_VOLUME*` but sees only
the touch panel; trap 377), magnetometer in any usable form (HMC5883L
reads raw IIO values but is uncalibrated/unused), Bluetooth (core
loads, no `hci0`; controller open blocked on a stray H4 byte, trap
250), cameras front and back, GPS, FM radio, modem (none fitted),
suspend, smooth video.

## Status

**The production series boots without `0900` (session 96, verified on the
unit).** Remaining before submission, in order:

1. the board DT `dtbs_check` cleanup (~273 pre-existing lines, none from
   the new bindings);
2. Wi-Fi association in the pmbootstrap-built stack (currently broken —
   see HANDOFF §3; the split itself is unaffected);
3. move the cheip-device package
   (`cheip-device-blackberry-playbook`, canonical copy in
   `devices/blackberry-playbook/APKBUILD` + `files/`) into the Cheip
   tree alongside the kernel patches, per `docs/PORTING.md`.

`device.json` records what works and what is missing on the unit.

## Measured totals (authoritative: `git apply --numstat` against pristine 7.3.3)

| patch | files | + | − |
|---|---|---|---|
| `0001-board-dts.patch` | 6 | 1518 | 7 |
| `0002-new-drivers.patch` | 19 | 3567 | 0 |
| `0003-generic-fixes.patch` | 9 | 118 | 14 |
| `0004-display.patch` | 4 | 1202 | 58 |
| `0005-board-hacks.patch` | 8 | 111 | 3 |
| `0006-vendor-prefixes.patch` | 1 | 4 | 0 |
| `0007-decompressor-xz-lookahead.patch` | 1 | 15 | 2 |
| `0008-ti-sysc-no-idle-on-init.patch` | 1 | 12 | 0 |
| `0009-wdt2-pet-timer.patch` | 1 | 135 | 0 |
| `0010-debug-ll-backend.patch` | 6 | 209 | 1 |
| **production total (0001–0010)** | **56** | **6891** | **85** |
| `0900-debug-instrumentation.patch` | 16 | 525 | 5 |
| **with 0900 (debug builds only)** | **72** | **7416** | **90** |

Against the original **67 files, +7546/−84**: the difference is the bring-up
tracing that no longer ships — 30 `pb_event()` lines plus the
`PBX`/`PBIRQ`/`PBREQ`/`PBSIO`/`PBM`/`PBINI` calls, the `pb_trace` parameter and
`pb_mmc_state()` — less the lines the new patches add.  Nothing functional was
lost: every board hack's marker was checked present in the built tree
(`dram barrier disabled`, `clk32kg`, the `twl6030` PM_MASTER timeout,
`pm_runtime_forbid`, the CMD0 `stray stat` fix, the `0xFE800000` DEBUG_LL
aliases, and the `pvrsgx` Kconfig/Makefile hooks), and the series **builds a
zImage**.
