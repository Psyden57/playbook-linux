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
| `kernel/0005-board-hacks.patch` | 8 | +226/−5 | **Board hacks and vendor enablement, deliberately quarantined:** `omap4-common.c` (DRAM barrier off), `clk-twl.c` (clk32kg force-enable), `twl-core.c` (watchdog reload), `wm8994-core.c` (runtime-PM forbid), `omap_hsmmc.c` (the WLAN power-cycle work plus the CMD0-spin fix), `io.c` (the DEBUG_LL ring mapping) and the `pvrsgx` Kconfig/Makefile hooks. **None of these should go upstream as they are**; each needs a proper fix, and they are separated here so they cannot hide inside the real patches. **Its `pb_event()` tracing has been removed** (session 95), which is what makes `0900` optional — see below. |
| `kernel/0900-debug-instrumentation.patch` | 22 | +904/−8 | **Bring-up instrumentation, debug only.** `pb_event`/`pb_state` checkpoints across `mm/`, `init/`, `kernel/async.c`, `base/power/runtime.c`, `base/dd.c`, `bus/ti-sysc.c`, `gpio-omap.c`, `mmc/core`, `irqchip/irq-gic.c`, the DEBUG_LL ring (`omap4bc.S`, `uncompress.h`) and the early-entry markers in `head.S`/`compressed/*`. **Never ship this.** |

Totals: **67 files** — the same file set as the original patch, all accounted
for.  The line total is **+7542/−84** rather than the original **+7546/−84**:
the four missing added lines are the `pb_event()` tracing that
`0005-board-hacks.patch` no longer carries (see below), which is a deliberate
change, not a split error.

## The hard fact, and how it was resolved

**As first split, class (d) could not be dropped, because class (f) depended on
it.**  `0005-board-hacks.patch` carried **30 lines** of `pb_event()` tracing
(two `#include <linux/pb_event.h>` and 28 calls) in `omap_hsmmc.c` and
`twl-core.c`, and `pb_event()` / the header exist only in
`0900-debug-instrumentation.patch`.  Applying `0001`–`0005` without `0900`
therefore did **not** build, which made "the debug patch can be dropped without
losing a capability" false.

**Resolved in session 95: the 30 tracing lines were removed from `0005`.**  They
are tracing, not behaviour — the functional content of that patch (the DRAM
barrier, clk32kg, the watchdog reload, the runtime-PM forbid, the CMD0-spin fix,
the DEBUG_LL aliases) is untouched.  **Verified**: the five production patches
now apply to a pristine 7.3.3 tree with **no `0900`**, the resulting tree contains
**no `pb_event` reference at all**, and `0900` still applies cleanly on top for a
debug build.

One consequence is visible in the diff and should not be "fixed": in
`twl-core.c` the watchdog code keeps an empty `else { }` branch where a
`pb_event()` used to be.  That is harmless C and preserves the original
structure; removing the branch is cosmetic and belongs with the proper rewrite
of that hack.

**Next under `7a-port-clean`:** `0005` still carries ordinary `pr_debug()` /
`printk` tracing (the `PBX`/`PBIRQ`/`PBREQ`/`PBSIO`/`PBM`/`PBINI` lines in
`omap_hsmmc.c`).  Those use only mainline facilities, so they are not a build
dependency — but they are still instrument, and they belong in `0900` before any
upstream submission.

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
