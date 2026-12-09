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
| `kernel/0009-wdt2-pet-timer.patch` | 1 | +92/−0 | **Extracted from `0900` — a real requirement.**  The loader arms WDT2 with a 7.812 s window (`WLDR = 0xfffc1800`) and nothing in mainline pets it, so the board resets a few seconds into boot.  Reprograms to 58.6 s and pets every 10 s from a `late_initcall`.  Belongs in the watchdog driver; lives here because WDT2 must be petted before any driver can probe. |
| `kernel/0900-debug-instrumentation.patch` | 21 | +869/−6 | **Bring-up instrumentation, debug only.** `pb_event`/`pb_state` checkpoints across `mm/`, `init/`, `kernel/async.c`, `base/power/runtime.c`, `base/dd.c`, `bus/ti-sysc.c`, `gpio-omap.c`, `mmc/core`, `irqchip/irq-gic.c`, the DEBUG_LL ring (`omap4bc.S`, `uncompress.h`) and the early-entry markers in `head.S`/`compressed/*`. **Never ship this.** |

Totals (measured, `git apply --numstat` against pristine 7.3.3 — see trap 491,
`local/pristine/linux-7.3.3/` is **not** pristine; use
`local/pristine/linux-7.3.3.tar.xz`): the production
series **0001–0009 is 49 files, +6622/−79**; adding `0900` (debug builds only)
gives **70 files, +7491/−85**.  The original was **67 files, +7546/−84** — the
difference is the bring-up tracing that no longer ships plus the lines the new
patches add.  Not a split error.

## THE DISQUALIFIER — the tracked config is 0900's config, and booting proved it

**The production series (0001–0006) compiles, but it does not boot, and the
reason is the config, not the patch.**  `kernel/winchester-7.3.3.config` carries
`CONFIG_DEBUG_PLAYBOOK_BC=y`, and **that symbol is defined only in `0900`**
(`arch/arm/Kconfig.debug`).  Apply 0001–0006 without `0900` and kconfig drops the
unknown symbol **silently**, then `DEBUG_LL_INCLUDE` falls through its default
chain to `debug/8250.S`, pulling in `DEBUG_OMAP2UART1=y` and `DEBUG_UART_8250=y`
— early printk aimed at **UART1 at 0x4806a000**, which the board DTS does not
enable (only `&uart2` is).  With `EARLY_PRINTK=y` the kernel writes to an
unclocked target before `omapdrm` probes.

**Measured, not reasoned** (session 95, on the unit):

| build | result |
|---|---|
| 0001–0006 **+ 0900**, tracked config | **boots**; `7.3.3 #2 SMP`, desktop up, panel correct |
| 0001–0006 **without 0900**, same config | backlight on, both Tux on screen, then **resets in 1–2 s**, looping |

So "the production series builds and has no `pb_event` dependency" was true but
**incomplete**: it has a *runtime* dependency on `0900`'s Kconfig, which is worse
because it fails silently.  **This is a real upstreaming disqualifier** and it is
not yet fixed.  What a fix has to do (not done):

* move `DEBUG_PLAYBOOK_BC` out of `0900` into `0005`/its own patch, so the
  symbol exists in the production series and the safe `omap4bc.S` backend is
  available without the tracing patch; or
* ship a production config that does not reference `DEBUG_PLAYBOOK_BC` and sets
  `DEBUG_LL=n`, `EARLY_PRINTK=n` — **and removes `CONFIG_DEBUG_LL_INCLUDE`
  entirely**, because with `DEBUG_LL` off this kernel's Kconfig falls back to
  `mach/debug-macro.S` (which does not exist for OMAP) and `debug.o` fails to
  compile.  That dangling fallback is upstream 7.3.3's own bug
  (`arch/arm/Kconfig.debug:1536`), so the config must not rely on it.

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

**But it does not BOOT, and that is the finding of this session** — see "THE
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

## Status

**Not ready to submit, and the reason is now proven rather than suspected.**
The split and the bindings are done, but the **production series does not boot
without `0900`** because the tracked config requires a symbol only `0900`
defines (see "THE DISQUALIFIER").  Three concrete tasks, in order:

1. get `DEBUG_PLAYBOOK_BC` (and the safe `omap4bc.S` backend) out of `0900` so
   the production series can boot on its own — the single most important item;
2. a production config that does not depend on `0900` *and* does not hit
   upstream's `mach/debug-macro.S` dangling fallback;
3. the board DT `dtbs_check` cleanup (~273 pre-existing lines).

`device.json` records what works and what is missing on the unit.

## Measured totals (authoritative: `git apply --numstat` against pristine 7.3.3)

| patch | files | + | − |
|---|---|---|---|
| `0001-board-dts.patch` | 6 | 1518 | 7 |
| `0002-new-drivers.patch` | 19 | 3567 | 0 |
| `0003-generic-fixes.patch` | 8 | 101 | 9 |
| `0004-display.patch` | 4 | 1202 | 58 |
| `0005-board-hacks.patch` | 8 | 111 | 3 |
| `0006-vendor-prefixes.patch` | 1 | 4 | 0 |
| `0007-decompressor-xz-lookahead.patch` | 1 | 15 | 2 |
| `0008-ti-sysc-no-idle-on-init.patch` | 1 | 12 | 0 |
| `0009-wdt2-pet-timer.patch` | 1 | 92 | 0 |
| **production total (0001–0009)** | **49** | **6622** | **79** |
| `0900-debug-instrumentation.patch` | 21 | 869 | 6 |
| **with 0900 (debug builds only)** | **70** | **7491** | **85** |

Against the original **67 files, +7546/−84**: the difference is the bring-up
tracing that no longer ships — 30 `pb_event()` lines plus the
`PBX`/`PBIRQ`/`PBREQ`/`PBSIO`/`PBM`/`PBINI` calls, the `pb_trace` parameter and
`pb_mmc_state()` — less the lines the new patches add.  Nothing functional was
lost: every board hack's marker was checked present in the built tree
(`dram barrier disabled`, `clk32kg`, the `twl6030` PM_MASTER timeout,
`pm_runtime_forbid`, the CMD0 `stray stat` fix, the `0xFE800000` DEBUG_LL
aliases, and the `pvrsgx` Kconfig/Makefile hooks), and the series **builds a
zImage**.
