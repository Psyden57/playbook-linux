# Session 104 (absolute) — hardware buttons in the DTS, SGX clock at 307.2 MHz, BMA150 as an IIO device, and the DRAM "latency anomaly" disproved as a `rand()` benchmark artifact

> Numbering: absolute `104` (the project's chronological scheme — see
> `NUMBERING.md`).  The reports call it Linux-era `98`
> (`absolute = Linux-era + 6`).

Date: 2026-12-17 (local -03; the device and UTC showed 2026-12-17/18)
Unit state at the end: **Linux**, region 0 = r21 `7.3.3 #22-winchester SMP`
(crc **`0x3C311F04`**, image `0xA34498` B, media trailer `04 1f 31 3c`,
sha256 `87d21ac9fd548f9f063cda214b4fe0cdd0115e5cc11120183fd9948bf86c82d2`),
region 1 sha256
`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462` (unchanged);
hd3 = `cheip5` rootfs with the r13 module tree plus r14's
`twl4030-pwrbutton.ko`; `BOOTCTR_FCTRY` `0x22` at the last boot; battery
Full, 100 % (3.92 V); `wlan0` connected `192.168.0.232/24`; SSH
`172.16.42.1`; panel connected.  **No restore is needed.**

## Goal of this session

HANDOFF §3: (1) implement the hardware buttons in the board DTS, (2) fix the
SGX clock in a one-variable boot image, (3) bring up the sensors from the
reference config/calibration, (4) look into the memory fix.  The operator
widened it to "keep going with the RAM fixes" and later asked for a full
wrap-up.

## Confirmed (measured, read in a file, or seen on the bench)

* **Hardware buttons are in the board DTS and work.**  `gpio-keys` on
  `&gpio1 20/21/22` (active-low) plus `ti,twl6030-pwrbutton` under `&twl`;
  pads 0x1C0 lo/hi and 0x1C4 lo muxed mode 3, input enable, no internal pull
  (`startup-playbook` records 41-43).  After booting r11: `gpio-keys` =
  `event1`, `twl4030_pwrbutton` = `event2`, IRQs 136/137/138 (GPIO1 20/21/22)
  and 141 (TWL6030 PWRON); `/proc/bus/input/devices` KEY bitmap
  `72,73,A4` + `KEY_POWER`.  An operator press test captured
  `KEY_VOLUMEDOWN`, `KEY_PLAYPAUSE`, `KEY_VOLUMEUP` and `KEY_POWER`, each
  with paired `KEY_DOWN`/`KEY_UP` (`local/work/build104/power-retest-r14.txt`).
  The operator confirmed the power and volume-up buttons work in the UI;
  volume-down triggers the UI's screenshot action and play/pause has no UI
  action.
* **The power button had inverted polarity in the mainline driver.**  The
  TWL6030 `STS_HW_CONDITIONS` bit is active-low (datasheet: "the polarity of
  the PWRON signal is active-low (key pressed)"), but `twl4030-pwrbutton.c`
  reported it directly: a press produced `KEY_UP` and the release
  `KEY_DOWN`, leaving the key stuck down in the input core.  That is why
  volume-down acted as a power+volume-down chord (screenshot).  Fixed with
  an `active_low` flag for the TWL6030 data (patch `0003`); the retest shows
  `KEY_POWER` `KEY_DOWN` then `KEY_UP` for every press.
* **SGX clock is 307.2 MHz.**  `clk_summary` after r12: `dpll_per_ck`
  768 MHz, `dpll_per_x2_ck` 1536 MHz, `dpll_per_m7x2_ck` and
  `l3-gfx-clkctrl:0000:24` (the SGX mux) **307.2 MHz**, `dpll_per_m5x2_ck`
  96 MHz (DSS), `dpll_per_m2x2_ck` 192 MHz (func_96m 96 MHz).  The board
  quirk in `dss.c` sets DPLL_PER and the three dividers explicitly because the
  divider clocks cannot change their parent.  The panel stayed connected and
  the shell kept running (`card0-LVDS-1/status = connected`).
* **PL310 latency registers on Linux were already the reference's values.**
  `pb l2: ctrl=1 aux=7e470000 tag=00000000 data=00000111 pref=00000000`
  (r15).  The reference: CTRL 1, TAG `0x000`, DATA `0x111`.  The DTS
  `<3 3 3>` values were never applied: the board DTS declared a **second**
  `l2-cache@48242000` node, while `of_find_matching_node()` matched the
  earlier `L2: cache-controller@48242000` from `omap4.dtsi`; and the
  OMAP monitor's `omap4_l2c310_write_sec()` has no case for the latency
  registers anyway (it warns and ignores them).
* **CM1/CM2 live on Linux match the reference except one autoidle bit.**
  r15 read CM1 `120..13c` = `0f 01 01 7d05 201 5 228 224`; the reference
  capture has `0f 01 00 7d05 201 5 228 224` (only `CM_AUTOIDLE_DPLL_CORE`
  differs: Linux 1, reference 0).  Clearing it (r16) changed no memory
  measurement.
* **Matching the reference AUX_CTRL changed no memory measurement.**  With
  the duplicate node fixed and the monitor's supported AUX write used, r18
  read AUX `0x5e070000` (bits 22/29 removed, early BRESP still on) and r21
  read the exact reference `0x1e070000`; all membw arms were unchanged.
* **A 4 MiB pointer chase in the kernel direct map (1 MiB sections) is
  ~201 ns/access**, essentially the userspace 203 ns.  TLB miss/page walk is
  therefore **not** the cause of the DRAM latency figure.
* **The reference's ~47 ns is a QNX `rand()` artifact.**  QNX's
  `stdlib.h` defines `RAND_MAX = 32767`, so `(size_t)rand() % (i + 1)` in
  `membw.c`'s Fisher-Yates shuffle is biased for `i > 32767`; on Linux
  (`RAND_MAX` 2^31-1) it is uniform.  A small probe using the same chain
  builder on Linux measured: 4 MiB uniform **210.7 ns**, QNX-biased
  **50.8 ns**; 64 MiB uniform **285.5 ns**, QNX-biased **53.9 ns**
  (`tools/bench/chasebias.c`; `local/work/build104/chasebias.out`).  An L2
  simulation gives 21.8 % hits for the uniform 4 MiB walk and **87.5 %** for
  the biased one.  The reference's 47.2 ns is exactly what a biased shuffle
  produces on this hardware.
* **The PL310 direct non-secure write wedges the unit.**  r22 wrote
  `PREFETCH_CTRL` bit 28 directly through an ioremap at 0x48242000.  The
  unit came up on a dark screen, hung, and (per the operator) never took a
  WDT2 reset; the operator shut it down and r21 was reflashed.  The PL310 is
  owned by the secure monitor for writes.
* **A plain `reboot -f` hung in the restart path** after the long uptime
  (`ssh` stayed open, uptime kept climbing); `echo b > /proc/sysrq-trigger`
  performs the immediate reset and was used for every flash this session.
* **Sensors:** `bma180` (the IIO driver for BMA150, enabled by
  `CONFIG_BMA180=m` after turning `CONFIG_INPUT_BMA150` off) now binds at
  `3-0038` and gives `in_accel_{x,y,z}_raw`, scale `0.002452`, mount matrix
  identity.  The old input driver only bound on a manual `modprobe` (it has
  no OF match table in the built series).  The bma180 driver needed real
  supplies: it calls `regulator_set_voltage()`, which the dummy regulator
  rejects with `-EINVAL`; fixed with always-on fixed regulators in the DTS.
  HMC5883L reports `-1, 0, 0; 0, -1, 0; 0, 0, 1` (the reference's `-x,-y,z`),
  MPU3050 identity, both matching `sensor_config.xml`.  Values: accel
  `-45, 1, 233` (raw); gyro `255, -21, 0`; magnetometer `-16, -171, -510`.
* **Bench at the end:** region 0 `0x655B2CCA` (r23, `#24-winchester`), region
  1 `3662f262…`, `BOOTCTR_FCTRY 0x21`, battery Full 100 % (3.92 V), WiFi
  `192.168.0.232`, SSH up.

## Inferred (reasoning from evidence, not directly measured)

* **The "reference reads DRAM 6x faster" conclusion is withdrawn.**  The
  biased-shuffle probe reproduces the reference's numbers on the same Linux
  hardware, so the measurements are consistent with identical memory
  latency.  Strength: high (direct Linux experiment, two sizes, plus the
  hit-rate simulation and the QNX header's `RAND_MAX`).
* **The remaining sequential-read difference (QNX 0.32-0.44 GB/s vs Linux
  0.16) is not explained.**  Linux reaches 0.52-0.53 GB/s with software PLD,
  and QNX shows no further gain from PLD, which suggests QNX already had more
  memory-level parallelism (hardware prefetch, or different code).  The
  PL310 prefetch control register is not writable from Linux
  (`PREFETCH_CTRL` stayed 0), and no QNX value was captured.  Strength: weak
  on the cause; the numbers are measured on both sides.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"The reference has ~47 ns DRAM latency, so Linux has a memory-path
  configuration bug."**  Killed by re-running the same shuffle with QNX's
  `RAND_MAX` on Linux: 50.8/53.9 ns.  The latency ladder's "step at the TLB
  boundary" was also a property of the biased permutation, not of Linux.
* **"A 512-entry L2 TLB explains the step."**  The OMAP4 TRM's Cortex-A9
  table says the main TLB is 128 entries, 2-way, plus 4 lockable; the
  kernel-direct-map chase (1 MiB sections, no TLB misses) still measured
  201 ns, so TLB misses were not the cause anyway.
* **"The DTS `<3 3 3>` PL310 latency is in effect on Linux."**  It never was:
  a duplicate `l2-cache` node lost the match to `omap4.dtsi`'s `L2` node, and
  the OMAP monitor ignores latency-register writes.  Hardware readback
  `0x000/0x111` equals the reference.
* **"DPLL_CORE autoidle or the AUX_CTRL bits explain the memory gap."**
  Each was changed in a boot image and measured; no change.
* **"Writing PL310 PREFETCH_CTRL directly is safe."**  It hung the unit with
  no watchdog recovery; do not repeat.
* **"`reboot -f` always works."**  It hung after this long uptime; use
  SysRq-b for an immediate reset (no sync on the eMMC).
* **"`CONFIG_INPUT_BMA150` is the accelerometer bring-up."**  It is the legacy
  input driver with no OF match in the built series; the IIO bma180 driver is
  the one Cheip's `in_accel_x_raw` needs, and it depends on `INPUT_BMA150=n`.

## Unknown / open questions

* **Why is QNX's sequential-read arm 2.7x Linux's?**  Settle by running one
  binary with identical asm on both sides (or reading the reference PL310
  `PREFETCH_CTRL`/`POWER_CTRL` and A9 ACTLR in a reference boot) and by
  checking whether QNX's `read_sum` code differs (its disassembly shows
  register spills that Linux's does not).
- **Which of `PREFETCH_CTRL`/`POWER_CTRL`/ACTLR differ from the reference?**
  Needs a reference boot with a full PL310 dump (0xF60, 0xF80) and an ACTLR
  read; the 1917 captures only covered 0x100..0x13C.
* **Why does `reboot -f` hang after a long uptime?**  Reproduce and capture
  the stuck task (`/proc/*/stack`) before forcing a reset.
* **Sensor calibration:** the BMA150 NVRAM calibration record `0x282F`
  (matrix + offsets) is captured but not applied; Cheip's rotate logic uses
  relative raw magnitudes.  Applying it would need a userspace calibration
  layer (the IIO driver has no calib attributes).
* **Magnetometer use:** HMC5883L is now correctly oriented, but it is still
  uncalibrated and unused by Cheip (the reference DSP calibration record
  `0x2831` does not exist).

## Superseded / uncertain

* `docs/reports/301...` and session-103 trap 531's **"reference DRAM latency
  ~47 ns vs Linux ~280 ns"** is superseded: the 47 ns is the biased-shuffle
  artefact (this session's Linux measurement with the same bias: 50.8/53.9
  ns).  The EMIF/DDR/L3 register equality stands.
* Session 103's **"512-entry L2 TLB"** is superseded by the TRM's main-TLB
  description (128 entries, 2-way + 4 lockable) and by the direct-map chase
  showing no TLB contribution.
* Session 103's **"PL310 latency `0x222` on Linux"** assumption is
  superseded: Linux hardware reads `0x000/0x111`, the same as the reference.

## Artefacts produced

* `docs/sessions/session-104.md`.
* DTS/driver changes (tracked patches): `devices/blackberry-playbook/kernel/`
  `0001-board-dts.patch` (buttons; BMA150 supplies and mount matrices; the
  duplicate L2 node removed), `0003-generic-fixes.patch` (TWL6030 power-key
  polarity), `0004-display.patch` (SGX 307.2 MHz clock setup);
  `kernel/source/omap4-winchester.dts`; `kernel/winchester-7.3.3.config`
  (`CONFIG_BMA180=m`, `CONFIG_INPUT_BMA150` off).
* `tools/bench/chasebias.c` (tracked; the shuffle-bias demonstration).
* Images (gitignored, `local/work/build104/`): r11 buttons `0xE7BCDFF2`
  (`#12`), r12 SGX clock `0x35930518` (`#13`), r13 sensors `0x6FCB616C`
  (`#14`), r14 power fix + latency `0x3D374560` (`#15`), r15 diagnostic
  `0x31ED58E4` (`#16`), r16 DPLL autoidle `0x90D7E705` (`#17`), r18 AUX
  `0x609A85B8` (`#19`), r19 runtime chase `0x214AE209` (`#20`), r20
  prefetch-SMC attempt `0xF0BC74AF` (`#21`), r21 `&L2` prefetch `0x3C311F04`
  (`#22`), r22 direct PL310 write
  `0xB8A0861E` (`#23`, wedged the unit; deleted), r23 cleaned series
  `0x655B2CCA` (`#24`, current).
* Captures/evidence (gitignored): `local/work/build104/{power-retest-r14.txt,
  r15-diag.txt, r19-chase.txt, r20-chase.txt, chasebias.out,
  membw-r13-baseline.txt, membw-r14-pl310-latency.txt,
  membw-r16-dpllcore-autoidle.txt, membw-r18-aux.txt,
  membw-r21-prefetch.txt, bench-r21-clocks-sensors.txt, flash-r*.log}`.
* hd3 module tree: r13 modules installed, then r14's
  `twl4030-pwrbutton.ko`; pre-r13 tree backed up at
  `/root/modules-7.3.3-r12.bak`.
* Final patch cleanup (removed the PL310 diagnostics; restored
  `0005-board-hacks` to pristine) was rebuilt and flashed as **r23**
  (`#24-winchester`, crc `0x655B2CCA`) at the close; boot, clock, button,
  sensor and panel checks passed.  The r22 image was proven unbootable and
  deleted.
