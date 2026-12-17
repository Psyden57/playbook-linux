# Session 103 (absolute) — QNX 1917 reference A/B: SGX clock 307.2 MHz confirmed, DRAM latency ~47 ns vs Linux ~280 ns on identical EMIF registers, eMMC and GLES baselines; hardware buttons and sensor calibration captured

> Numbering: absolute `103` (the project's chronological scheme — see
> `NUMBERING.md`).  The reports call it Linux-era `97` (`absolute = Linux-era + 6`).

Date: 2026-12-16 (local -03; the device and UTC showed 2026-12-17)
Unit state at the end: **Linux**, the clean stack restored — region 0 r10
`7.3.3 #11-winchester SMP` (crc **`0x25A28CD3`**, sha256
`7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`), region 1
sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`**
(both re-read from `/dev/mmcblk1` read-only at the close); the `cheip5` hd3
rootfs with the session-102 file set (shell `d041e4cc…`, shell.env
`91f75079…`, cheip-web `a5d6753f…`, helper `76d08652…`, 843 modules, Waydroid
Lineage 20 images); `BOOTCTR_FCTRY` **`0x30`** at the close (`/init` tops up
below `0x1e`); battery Full 100 % (4.055 V at the close read); `wlan0`
connected to TeleCentro-AW `192.168.0.232/24`; SSH `172.16.42.1`; touch
`/dev/input/event0` present.  No restore is required.

## Goal of this session

HANDOFF §3 / DECISIONS §158: while the unit next ran the 1917 reference
TabletOS, measure the same memory/storage probes and read the SGX clock on it,
then restore the r10 Linux image.  The operator then widened it: use the
reference boot for the queued QNX captures too (hardware buttons, accelerometer/
magnetometer, graphics).

## Confirmed (measured, read in a file, or seen on the bench)

**Reference platform.**  `QNX localhost 6.6.0 2014/03/19 … OMAP4430_ES2.2_HS_
Winchester_Rev:07 armle`; `pidin info`: `Processor1` and `Processor2` both
`Cortex A9 MPCore 1008MHz`, FreeMem 613 Mb/1024 Mb, 155 processes/585 threads.
`mount`: `/dev/hd3 on / type qnx6`, `/dev/hd1t179 on /base type qnx6`.
(`local/work/build103/oracle-info.txt`, `qnx-pidin-arg.txt`.)

**SGX clock (live, this session).**
* `CM_CLKSEL_DPLL_PER 0x4A00814C = 0x00002801` → 38.4 × 40 / 2 = **768 MHz**.
* `CM_DIV_M7_DPLL_PER 0x4A008164 = 0x00000025` → ÷5 = **307.2 MHz**.
* `CM_SGX_SGX_CLKCTRL 0x4A009220 = 0x01070000` live (bit 24 = 1 selects
  `dpll_per_m7x2`; MODULEMODE bits [1:0] = 0, IDLEST bits [17:16] = 3).  It read
  the same during a running GLES workload (12 back-to-back `qnx_gles_bench`
  runs sampled 8×).  This differs from the recorded capture
  `0x01000002` (reports 185/118/223); the mux bit 24 agrees, the module state
  does not (see the contradiction file).
* Full DPLL_PER block `0x4A008140 0x30`: `00000007 00000001 00000001
  00002801 00000808 0000030D 0000002C 00000329 00000024 00000025 00000000
  00000000` (matches report 185's QNX column).
* `CM_CLKSEL_DPLL_CORE 0x4A00412C = 0x00007D05` → 38.4 × 125 / 6 = **800 MHz**.
  `CM1 0x4A004100 = 0x00000110`; `CM2 0x4A008100 0x40` is all zero except
  `0x4A008104 = 1`.
(`local/work/build103/oracle-regs.txt`.)

**EMIF/DMM (live, read-only).**  EMIF1 (`0x4C000000`) and EMIF2
(`0x4D000000`) read **identically**, and exactly the values report 263 §4b
recorded on Linux: `SDRAM_CONFIG +0x08 = 0x80001AB9`, `REFRESH +0x10 =
0x00000618`, `TIM1 +0x18 = 0x10EB0662`, `PWR_MGMT +0x38 = 0`, `L3_CONFIG +0x54 =
0x070700FF` (plus `+0x20 = 0x20370DD2`, `+0x28 = 0x00B1C33F`, `+0x30 =
0x11220C0C`, `+0x58 = 0x9000190A`, `+0x5C = 0x00042727`).  DMM
`0x4E000000`: `+0x00 = 0x40000008`, `+0x04 = 0x00020102`, `+0x08 =
0x00000204`, `+0x10 = 8`, `LISA_MAP_0 +0x40 = 0x80640300`, `+0x4C =
0xFF020100`, rest 0.  So the DDR/EMIF configuration is **not** the difference.

**PL310 L2 (live, read-only).**  `0x48242100 = 1` (enabled),
`AUX_CTRL 0x48242104 = 0x1E070000`, `TAG_LATENCY_CTRL 0x48242108 = 0x00000000`,
`DATA_LATENCY_CTRL 0x4824210C = 0x00000111`; the rest of `0x100..0x13C` is 0.
Linux's board DTS deliberately sets `arm,tag-latency = <3 3 3>` and
`arm,data-latency = <3 3 3>` (`kernel/source/omap4-winchester.dts:161-162`,
where the comment names QNX's 1-cycle config as the prime suspect for earlier
wedges), and report 301 recorded Linux's boot-log `AUX_CTRL = 0x7E470000`
(16-way, 1 MiB, data+instruction prefetch, early BRESP, shared override).  The
reference AUX_CTRL lacks the Linux bits 30/29/22 (early BRESP, instruction
prefetch, shared override) but has data prefetch (bit 28).  The latency
registers are lower on the reference (0/0x111 vs the 0x222 each that `<3 3 3>`
encodes through `arch/arm/mm/cache-l2x0.c`).  These are candidates, not a
proof of the latency difference below.

**Memory A/B, same source both sides.**  `tools/bench/membw.c` (this session
gained `#ifdef __QNX__`: `ThreadCtl(_NTO_TCTL_RUNMASK)` pinning, no cpufreq
sysfs read; the asm/NEON arms unchanged) was built for QNX with the 6.6
toolchain and run on the reference, and rebuilt for Linux (musl) and run on
the unit at the performance governor (both cores 1008 MHz), pinned CPU0.
64 MiB working set, GB/s:

| arm | QNX reference | Linux r10 |
|---|---|---|
| read (C, 8 acc) | **0.44** | 0.16 |
| LDRD | 0.32 | 0.16 |
| NEON | 0.32 | 0.16 |
| 8 interleaved streams | 0.14 | 0.15 |
| asm LDMIA×8 | 0.33 | 0.16 |
| asm NEON×4 | 0.32 | 0.16 |
| asm NEON×12 | 0.33 | 0.16 |
| write (`memset`) | 1.08 | 1.79 |
| copy (`memcpy`) | 0.49 | 0.30 |
| 2-thread read | 0.47 | 0.19 |

* Prefetch sweep (NEON + PLD, 64 MiB): QNX 64B 0.41, 128B 0.45, 256B 0.45,
  512B 0.46, 1K 0.43, 2K 0.48, 4K 0.44, 8K 0.45 GB/s (Linux 0.36 → 0.54 → 0.52
  flat).
* Thread scaling (64 MiB): QNX 1t 0.40 / 2t 0.46 / 4t 0.47 GB/s (Linux
  0.16 / 0.16 / 0.16).
* Dependent-load ladder (ns/access): QNX 8K 4.1, 32K 4.8, 128K 29.3, 256K 32.1,
  512K 31.0, 1M 51.6, **4M 47.2, 64M 47.2**.  Linux 8K 2.8, 32K 13.6, 128K 22.6,
  256K 29.7, 512K 33.1, 1M 55.4, **4M 197.3, 64M 291.8**.
* ALU dependent chain: QNX 200.0 Mops/s (5.00 ns/op); Linux 250.6 Mops/s
  (3.99 ns/op) — a codegen difference, both consistent with ~1 GHz.

The L2-size boundary is visible on both, but only Linux steps up sharply once
the working set exceeds the L2 (and the 512-entry L2 TLB for 4 KiB pages):
Linux jumps at 4 MiB, QNX stays at DRAM latency.  QNX documents that its VMM
may use variable page sizes when the processor supports them ("fewer TLB
entries", "fewer TLB misses", `com.qnx.doc.neutrino.sys_arch.md`), so the
page-size/TLB difference is the strongest latency candidate; the PL310 latency
registers are the second.
(`local/work/build103/oracle-membw.txt`, `linux-membw-2026-12-16.txt`.)

**eMMC A/B (read-only).**  QNX `devb-mmcsd-winchester blk cache=10M,noatime,
ra=128k:128k,…`; probe `/dev/hd0` with 64-bit offsets (`_FILE_OFFSET_BITS=64` +
`pread64`):
* sequential 64 MiB @ 1 GiB: **22.8–26.3 MB/s** across runs (final run
  22.81 MB/s); 256 MiB @ 8 GiB: **23.1 MB/s** (final run 23.08);
* random 4 KiB over a 16 GiB window: **821.5 IOPS** (1 thread), **816.0**
  (2), **812.5** (4) — 3.3 MB/s, flat with queue depth;
* offset sanity `peek`: 0 MiB `00 40 00 00 70 4d 00 00`, 1 GiB zeros,
  8 GiB `02 24 00 00 68 48 0c 00`, 16 GiB zeros (the offsets are real, not
  wrapped).
Linux (report 301 §3): raw cold 30 MB/s (O_DIRECT 27.7–37.9), 4 KiB random
~870 IOPS flat.  Same 52 MHz 8-bit High-Speed class; QNX's sequential is a
little lower, its random IOPS the same.
(`local/work/build103/oracle-disk.txt`.)

**Reference GLES (graphics).**  The navigator logs `GL_VENDOR = 'QNX Software
Systems'`, `GL_RENDERER = 'PowerVR SGX 540'`, `Slow GLES config: 0`, and
supports `GL_OES_blend_func_separate`, `GL_OES_draw_texture`,
`GL_EXT_texture_format_BGRA8888`.  A purpose-built EGL test on a QNX Screen
pixmap (offscreen) reports `EGL 1.4 build 1.7@788837`,
`OpenGL ES 2.0 build 1.7@788837` — the reference DDK is **1.7@788837**, older
than the Linux stack's `1.17@4948957`.  The ported `pvr-gles-bench` (same arms)
on the reference:

| arm | QNX reference | Linux (report 300) |
|---|---|---|
| `gpu_sync()` barrier | 21.0 ms | 47.6 ms |
| fill, 20 full-screen quads (12.3 Mpix) | 25.0 ms | 13.4 ms |
| many, 400 draws over a VBO | 6.7 ms (0.017 ms/draw) | — |
| batch, same 400 quads, 1 indexed draw | 5.0 ms | 1.94 ms/frame |
| kick, 50 draw+barrier | 166.9 ms (3.34 ms/kick) | — |
| femtovg sequence, 400 AA paths ×8 | **232.7 ms = 0.073 ms/path, 29.1 ms/frame** | **368.3 ms = 0.115 ms/path, 46.0 ms/frame** |
| batched 400 quads ×8 | 26.1 ms (3.27 ms/frame) | 15.5 ms (1.94 ms/frame) |
| femtovg / batched ratio | 8.91× | 23.7× |
| control draw+glFinish / +readback | 34.5 / 55.5 ms (readback 21.0) | 46.9 / 69.4 ms (readback 22.4) |

So the per-path/state sequence is 1.58× faster on the reference (consistent
with 307.2 / 192 = 1.6), while the newer Linux DDK is faster at fill and batched
draws.  The reference UI is not drawing 400 AA paths a frame; the per-path
cost is the same class on both and remains the wall.
(`local/work/build103/oracle-gles.txt`.)

**Display.**  `screen` logs `win_mode_match: 1024x600p @ 60 0:0 matched mode
0`, two display ports (detachable 1), and attaches `mtouch0`, `mtouch1`,
`keyboard0`, `mouse0`.  `/base/usr/lib/graphics/omap4430/graphics.conf`:
`video-mode = 1024 x 600 @ 60`, `formats = rgb565 rgba8888 rgbx8888 nv12`,
framebuffer `usage = pvr2d gles2 rotation`, `blit-config = pvr2d`,
`rotation-mode = blits`, `gpu-string = SGX540rev120`, `gralloc-module = SGX`,
`mtouch driver = munin options = i2c_lib=i2c-resmgr-client,tp_intr=1035,
i2c_slave=0x65`.  (`local/work/build103/qnx-sloginfo.txt`.)

**Hardware buttons (live, this session).**  `winchester-avcontrols` (pid
5566587) mmaps GPIO1 and attaches both-edge interrupts.  Live GPIO1:
`OE 0x4A310134 = 0x6FFB1FAA` (bits 20–22 = 1 = inputs; the kernel's
`omap_set_gpio_direction` writes 1 for input), `IRQENABLE_SET_0 0x34 =
0x00700000` (bits 20,21,22), `IRQENABLE_CLR_0 0x3C = 0x00700000`, `DATAIN
0x138 = 0x20700600` (bits 20–22 all 1 at rest).  `startup-playbook` configures
GPIO 20/21/22 as inputs with both-edge detect (records 41–43 of the 75-record
table, `docs/reference/startup-playbook/gpio-pins.md`) on pads `0x4A1001C0`
(lo/hi) and `0x4A1001C4` (lo), mux 3, debounce enabled (`0xFF`).
* A live press test (operator pressed each button; `/tmp/qnx_btnmon` sampled
  GPIO DATAIN and `/pps/system/buttons/status` at 100 Hz): bit 20 low →
  `bid_minus::b_down`; bit 21 low → `bid_playpause::b_down`; bit 22 low →
  `bid_plus::b_down`; each back to `b_up` on release.  So **GPIO1_20 = volume
  down, GPIO1_21 = play/pause, GPIO1_22 = volume up**, active-low.
* The `avcontrols` disassembly agrees: `sensor_cal`-style init attaches
  `plus` to pin 22, `playpause` to 21, `minus` to 20 (the "Colt" branch would
  use GPIO2 bits 20/0/19 and attach `hall`/`power`; on Winchester it skips
  them because the platform string is not "Colt").
* **Power is not an OMAP GPIO.**  The operator's power press changed no
  GPIO1/GPIO2 bit and no `bid_power` state; the `slog` instead shows
  `munin: System asleep - sending be_awake`, `navigator: lcd_on`,
  `screen: leaving idle on display 1`, and a `SystemDialog` window.  The
  owner is `battery_win` (`battery_win -U 99:0 -r 71`): its
  `pmic_interrupt_thread` (0x122FC) handles press/release, `be_asleep_by_button`,
  `be_asleep_and_locked_by_button`, the power dialog and
  `/pps/services/power/shutdown/control`; strings include "PRESS/RELEASE WHILE
  POWER ON/OFF".  It reads the TWL6030 PMIC over I2C (the PMIC's PWRON IRQ),
  not a GPIO.
* Linux: `CONFIG_INPUT_TWL4030_PWRBUTTON=m` is already set, and
  `drivers/input/misc/twl4030-pwrbutton.c` has a `ti,twl6030-pwrbutton`
  compatible (`status_reg = 0x2`, `PWR_PWRON_IRQ = BIT(0)`, manual unmask of
  `REG_INT_MSK_LINE_A`/`REG_INT_MSK_STS_A`).  A DT child under `&twl` is
  needed (the upstream Epson board does exactly this:
  `pwrbutton { compatible = "ti,twl6030-pwrbutton"; interrupts = <0>; };`).
  The GPIO buttons would be a `gpio-keys` node on GPIO1_20/21/22 (pad mux 3,
  the reference has no internal pull).  **Not implemented this session.**
(`local/work/build103/oracle-buttons-live.txt`, `qnx-dev-pps.txt`.)

**Sensors and calibration (live).**  `sensor-services -U 345:0 -d
sensor-accel-bma150.so -d sensor-mag-hmc5883l.so -d sensor-gyro-mpu3050.so`.
`/base/etc/system/config/sensor_config.xml` for board `Winchester` rev `0`:
* accel `bma150`, i2c `/dev/i2c3`, addr `0x38`, orientation `x,y,z`, gpio 34;
* gyro `mpu3050`, `0x68`, orientation `x,y,z`, gpio 50;
* mag `hmc5883l`, `0x1E`, orientation **`-x,-y,z`**, gpio 59.

I²C reads via `tools/pbi2c` on `/dev/i2c3`:
* BMA150 `0x38` ACK, chip id `reg0x00 = 0x02`; registers `0x00..0x10`:
  `02 12 81 F1 41 00 C1 3A 83 00 00 43 14 96 A0 96 01`.
* HMC5883L `0x1E` ACK, `0x00..0x12`: CRA `0x18`, CRB `0xE0`, mode `0x03`,
  data `00 0E FF 8B FF DB`, status `03`, ID `48 34 33` ("H43").
* MPU3050 `0x68` ACK, but every register read `0x00` (it did not answer data
  reads in this state, though the QNX gyro device produces live values).

`/dev/sensor/*` 96-byte samples (u32 len 0x60, type, flags, u64 ns, 3 floats):
accel `(-2.02,-0.21,9.70)` m/s²; mag `(-10.5,16.0,-54.8)` µT; gravity
`(-0.21,-0.02,9.61)`; gyro ≈ 0 (`(0.0004,-0.0010,-0.0004)` rad/s); orientation
`FACE_UP`.  `/pps/services/accelerometer/status` and `/pps/services/sensor/
orientation`: `Orientation::FACE_UP`, `screenOrientation::0`.

NVRAM calibration (read-only through `/accounts/devuser/nvram`, needs
`LD_LIBRARY_PATH=/accounts/devuser` for `libgcc_s.so.1`):
* **record `0x282F` exists, 56 bytes** = `38 00 00 00 01 00 00 00` + 12 floats:
  matrix `[1.005468, 0.007017, 0.013688; -0.001350, 1.000895, 0.003324;
  -0.004062, 0.015767, 1.001812]`, offsets `9.014478, -32.212101, 65.003830`.
  `slog` prints the same values from `sensor_cal_init`; `bma150_init` calls it
  with `r0 = 0x282F` and `nvr_util_init(…, size 0x38)`.
* **record `0x2831` does not exist (0 bytes)**; `sensor-services` requests
  `0x2831` with size `0x210` (528 B) for the DSP (gyro/mag) calibration, so the
  DSP starts from defaults.
* `nvram get_record_count` printed `28` then `3`; the meaning of the two
  numbers is not established.
(`local/work/build103/qnx-sensor-live.txt`.)

## Inferred (reasoning from evidence, not directly measured)

* **The memory read/latency gap is a Linux-side memory-path configuration, not
  the DDR setup.**  Strength: high that the DDR/EMIF configuration is
  identical (live register reads match), high that the difference is real
  (same source, same day, both at 1008 MHz), moderate on the *cause*: the
  Linux latency ladder's step exactly at the 1 MiB L2/512-entry-TLB boundary
  points at 4 KiB-page TLB walks, and QNX's documented variable page sizes
  would avoid them; the PL310 latency/AUX difference is a second candidate.
  It does not yet distinguish the two.
* **The SGX clock on the reference is 307.2 MHz when the mux is used.**  The
  DPLL_PER and M7 dividers are live, bit 24 of the clkctrl selects
  `dpll_per_m7x2`, and the reference GLES runs at 1.58× the Linux per-path time
  (≈ the 1.6× clock ratio).  Strength: high for the dividers and the mux;
  the module's live MODULEMODE/IDLEST state is not understood (it reads
  disabled even while GLES runs).
* **The reference's graphics are GLES2 on the SGX, composed by QNX Screen.**
  Strength: high (`GL_RENDERER PowerVR SGX 540` from the navigator, `screen`
  as the display owner, `wsegl-screen.so` in the EGL path, `graphics.conf`
  `usage = pvr2d gles2 rotation`).  This refines report 300 §6's "DISPC GFX
  overlay composition" phrasing: the overlay/DISPC path exists, but the
  navigator is a GLES client.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"The reference is expected to read like Linux because the EMIF is the
  shared bootloader's."**  Half true: the EMIF registers are identical, but the
  measured read bandwidth and especially the dependent-load latency are not
  (0.32–0.44 GB/s and ~47 ns vs 0.16 GB/s and ~197–292 ns).  The "platform
  intrinsic, close the RAM question" branch did not happen.
* **`off_t` is 32-bit on QNX 6.6 by default.**  The first disk probe's reads
  past 2 GiB failed (`EINVAL`), and an 8 GiB sequential read silently wrapped to
  offset 0.  Fixed with `_FILE_OFFSET_BITS=64` + `_LARGEFILE64_SOURCE=1` and
  `pread64`; the offsets were then proven distinct by `peek`ing data at 0,
  1 GiB, 8 GiB, 16 GiB.
* **The QNX `/tmp` image has no `head` or `timeout`.**  Commands piped to
  `head` printed "cannot execute"; use host-side filtering and `timeout` on the
  host.
* **A `dd` with a huge `skip` on QNX blocks for a long time** (it appears to
  walk the blocks rather than seek); it was left reading and had to be slayed.
  Use `pread64` in a probe, not `dd skip`.
* **`/dev/sensor/*` is readable but not with `timeout`** (same missing tool);
  read it from a small C program instead.
* **A plain `reboot` did not reset the unit** (uptime kept climbing); `reboot
  -f` did.  (The operator notes a *graceful* reboot does eventually reset, just
  slowly; the UI reboot is quick.  Why is open.)
* **The power button is not on GPIO1/GPIO2.**  It was expected to be a GPIO
  like the others; the live press showed no GPIO change, and the PMIC path
  (`battery_win`) explains it.
* **`CM_SGX_SGX_CLKCTRL` read 0x01070000, not the recorded 0x01000002**, and
  did not change while GLES ran.  The mux bit agrees; the module-state field
  does not.

## Unknown / open questions

* **Which memory-path setting explains ~47 ns vs ~280 ns?**  Candidates: QNX
  variable page sizes / TLB (QNX docs; the Linux step at the TLB boundary),
  PL310 TAG/DATA latency (`0x000/0x111` vs `<3 3 3>`) and AUX_CTRL
  (`0x1E070000` vs `0x7E470000`).  Settle with one-variable Linux boot images
  (latency values first, then a large-page/THP experiment) and the same probe.
* **Why does `CM_SGX_SGX_CLKCTRL` read module-disabled while GLES runs?**  Read
  the SGX power/clock state with the driver's own interface, or compare with
  the earlier capture's context.
* **MPU3050 register reads return 0** even though `/dev/sensor/gyro` is live;
  is it held in reset/power-down until a client enables it?  Settle by reading
  it through the QNX driver's own enable or after a gyro client starts.
* **`nvram get_record_count` prints `28` and `3`** — what are they?
* **The BMA150 is missing on the clean Linux stack** although the QNX
  reference binds it at `0x38` (report 177 had it working on an earlier
  image); is the clean DTS/module set missing the node or the `evdev` closure?
* **Graceful reboot duration** on the loop root (operator: it does reset, but
  slowly; the UI reboot is fast) — to investigate later.

## Superseded / uncertain

* **Session 102's "the reference DDK is the same 1.17@4948957"** is superseded:
  the reference reports `OpenGL ES 2.0 build 1.7@788837` (measured this
  session).  The Linux stack remains 1.17@4948957.
* **Trap 523 / report 301 §4's open branch "whether the 1917 reference OS reads
  the same"** is answered here: it does not read the same; the reference is
  faster.  The "platform-intrinsic" outcome did not occur.
* **Report 300 §6's "DISPC GFX overlay composition (no per-layer GPU draw)"
  as the summary of the reference**: the reference navigator is a GLES2 SGX
  client through QNX Screen.  The overlay/DISPC path is real, but the summary
  was incomplete.

## Artefacts produced

* Session note: `docs/sessions/session-103.md`.
* Tools (tracked): `tools/bench/membw.c` (QNX portability), `tools/bench/
  qnx_disk.c` (read-only eMMC probe), `tools/bench/qnx_sensor.c` (sensor sample
  reader).  Local only: `local/work/build103/qnx_offtest.c`, `qnx_btnmon.c`,
  `qnx_egltest.c`, `qnx_gles_bench.c` (adapted `pvr-gles-bench`).
* Host builds (gitignored): `local/work/build103/{membw-qnx,membw-linux,
  qnx_disk,qnx_sensor,qnx_btnmon,qnx_egltest,qnx_gles_bench,oracle-set.signed,
  restore-linux.signed}`.
* Rootfs backup (gitignored): `local/work/build103/hd3-root-baseline.tar.gz`
  (2 221 278 634 B, sha256
  `2a1e44992cd1a74bad117726c9d28dbd3e66e39c7b0a03f73be8563106e3d3e2`,
  24 650-entry manifest `hd3-root-manifest.txt`).
* Captures: `docs/captures/playbook-live-2026-12-16-qnx-clocks-and-memory.txt`,
  `…-gles-sensors-and-buttons.txt`, `…-platform-and-storage.txt` (see
  `docs/captures/README.md`).
* No kernel, DTS, module, rootfs or media-content change was intended: region 0
  `0x25A28CD3` and region 1 `3662f262…` are unchanged; hd3 was backed up, replaced
  by the 1917 UFS for the reference boot, and restored (base image + the saved
  file set).  No NVRAM/RPMB write by the agent (the reference's own startup
  script topped `BOOTCTR_FCTRY` up `0x2F → 0x32`; `/init` on Linux does the same
  below `0x1e`).
