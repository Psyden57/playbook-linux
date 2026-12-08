# `devices/blackberry-playbook/` — the port, in the shape upstream expects

This directory is the **device folder** for the BlackBerry PlayBook (OMAP4430
ES2.2 "winchester"), laid out the way
`local/work/cheip-os/docs/PORTING.md` defines it: a `devices/<codename>/`
folder of numbered kernel patches with a header each, a `device.json`, and
whatever else is device-specific — while the system itself never contains a
device check.

It was produced in **session 95** from the single 67-file patch that the port
had been carrying (`kernel/patches/0001-playbook-winchester-7.3.3.patch`,
**+7546/−84**), which cannot be offered upstream as it stood.  The original is
kept unchanged; this directory is the split.

## The split, and what each part is for

| patch | files | +/− | purpose |
|---|---|---|---|
| `kernel/0001-board-dts.patch` | 6 | +1518/−7 | **Board description.** The DTS is the real upstream vehicle: `omap4-winchester.dts` (the whole board), plus the small `omap4.dtsi`, `omap4-l4.dtsi`, `omap4-l4-abe.dtsi`, `twl6030.dtsi` and the DTS `Makefile` entry. |
| `kernel/0002-new-drivers.patch` | 19 | +3567/−0 | **New drivers written for this board:** `playbook-munin` (touchscreen), `playbook-wm8994` (audio card), `isl9519` (charger), `cm3217` (ambient light), `leds-fan5702` (backlight fan), `pbmon` (the panel-monitor misc device), and their Kconfig/Makefile lines. |
| `kernel/0003-generic-fixes.patch` | 8 | +101/−9 | **Generic fixes that are submittable as they are:** `u_ether` TX alignment for musb HSDMA, the `omap2430` mailbox mutex, `phy-twl6030-usb` comparator lifetime, `phy-omap-usb2` phy refcount, the `wl12xx` CAM/firmware-floor change, and an `omap-mcbsp` stream-reconfiguration fix. |
| `kernel/0004-display.patch` | 4 | +1202/−58 | **The display chain:** `dsi.c`, `pll.c`, `dss.c` and the `tc358764` bridge. This is the largest *real* work item — the reference-OS DSI timing/PHY register set, the TC358764 programming order and self-test, and the PLL words. |
| `kernel/0005-board-hacks.patch` | 8 | +111/−3 | **Board hacks and vendor enablement, deliberately quarantined:** `omap4-common.c` (DRAM barrier off), `clk-twl.c` (clk32kg force-enable), `twl-core.c` (watchdog reload), `wm8994-core.c` (runtime-PM forbid), `omap_hsmmc.c` (the CMD0 stray-stat fix plus a runtime-PM device link to its ti-sysc parent), `io.c` (the DEBUG_LL ring mapping) and the `pvrsgx` Kconfig/Makefile hooks. **None of these should go upstream as they are**; each needs a proper fix, and they are separated here so they cannot hide inside the real patches. **Functional only** — all PB tracing is gone (session 95 and 96) — and **compile-checked**. |
| `kernel/0900-debug-instrumentation.patch` | 22 | +904/−8 | **Bring-up instrumentation, debug only.** `pb_event`/`pb_state` checkpoints across `mm/`, `init/`, `kernel/async.c`, `base/power/runtime.c`, `base/dd.c`, `bus/ti-sysc.c`, `gpio-omap.c`, `mmc/core`, `irqchip/irq-gic.c`, the DEBUG_LL ring (`omap4bc.S`, `uncompress.h`) and the early-entry markers in `head.S`/`compressed/*`. **Never ship this.** |

Totals: **67 files, +7403/−85** — the same file set as the original patch, all
accounted for.  Against the original **+7546/−84** the difference is the
bring-up tracing that `0005` no longer carries: 30 `pb_event()` lines (session
95) and the `PBX`/`PBIRQ`/`PBREQ`/`PBSIO`/`PBM`/`PBINI` `pr_debug()`/`pr_info()`
tracing plus its `pb_trace` parameter and `pb_mmc_state()` helper (session 95, continued).
That is a deliberate change, not a split error.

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

1. the five production patches apply to a pristine 7.3.3 tree with **no `0900`**
   and contain no `pb_` reference;
2. the resulting `omap_hsmmc.c` **compiles with no warnings and no errors**
   (`make ARCH=arm CROSS_COMPILE=arm-linux- drivers/mmc/host/omap_hsmmc.o`);
3. **the whole series builds a bootable kernel** — pristine 7.3.3 + `0001`–`0005`
   (no `0900`) + `kernel/winchester-7.3.3.config` + the vendored pvrsgx drop
   produces `arch/arm/boot/zImage` at **7 462 920 B**, against the running
   kernel's 7 472 136 B (a 9 KB difference — the tracing that is no longer
   there), and `omap4-winchester.dtb` at 96 507 B with the board's own nodes
   present;
4. `0900` still applies cleanly on top for a debug build.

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

This is **step 1 of session 95**: the inventory and the shape.
It is **not yet** an upstream submission — `0005` and `0900` are the two
patches that must change first, and the `pb_event` entanglement is the concrete
task.  `device.json` records what works and what is missing on the unit.

## Measured totals (authoritative: `git apply --numstat` against pristine 7.3.3)

| patch | files | + | − |
|---|---|---|---|
| `0001-board-dts.patch` | 6 | 1518 | 7 |
| `0002-new-drivers.patch` | 19 | 3567 | 0 |
| `0003-generic-fixes.patch` | 8 | 101 | 9 |
| `0004-display.patch` | 4 | 1202 | 58 |
| `0005-board-hacks.patch` | 8 | 226 | 5 |
| `0900-debug-instrumentation.patch` | 22 | 904 | 8 |
| **total** | **67** | **7518** | **87** |

Against the original **67 files, +7546/−84**: the −30/+3 difference is the
`pb_event()` tracing removed from `0005` (28 calls plus 2 includes) and the
three context lines that became deletions when the `if`/`else` arms around them
were joined.  Nothing functional moved: every board hack's marker was checked
present in the built tree (`dram barrier disabled`, `clk32kg`, `twl6030` PM_MASTER
timeout, `pm_runtime_forbid`, the CMD0 `stray stat` fix, the `DEBUG_LL`
`0xFE800000` aliases, the `pvrsgx` Kconfig/Makefile hooks).
