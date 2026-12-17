# Current state

## Current state — 2026-12-16 (session 103 close: the 1917 reference A/B measured — DRAM latency ~47 ns vs Linux ~280 ns on identical EMIF registers, SGX 307.2 MHz confirmed; buttons/sensors/graphics captured; Linux restored)

**The reference A/B is done (session 103).**  The 1917 TabletOS oracle ran the
same probes as Linux, and the memory anomaly is **not** platform-intrinsic:

* **SGX clock confirmed.**  Live `CM_CLKSEL_DPLL_PER = 0x2801` (768 MHz),
  `CM_DIV_M7_DPLL_PER = 0x25` (÷5 = **307.2 MHz**), `CM_SGX_SGX_CLKCTRL =
  0x01070000` (bit 24 selects `dpll_per_m7x2`; module state reads disabled/idle
  even under GLES load).  `CM_CLKSEL_DPLL_CORE = 0x7D05` (800 MHz).
* **DDR configuration is identical.**  EMIF1/EMIF2 read exactly report 263
  §4b's Linux values (`SDRAM_CONFIG 0x80001AB9`, `REFRESH 0x00000618`,
  `TIM1 0x10EB0662`, `PWR_MGMT 0`, `L3_CONFIG 0x070700FF`), both EMIFs the same;
  DMM `LISA_MAP_0 = 0x80640300`.
* **Yet the reference is much faster.**  Same `tools/bench/membw.c` at
  1008 MHz: reference 64 MiB reads **0.32–0.44 GB/s** with dependent-load
  latency **~47 ns** (4M and 64M); Linux **0.16 GB/s** with **197/292 ns**.
  Thread scaling reference 0.40/0.46/0.47 GB/s (1/2/4) vs Linux flat 0.16.
  The Linux ladder steps up exactly at the L2/512-entry-TLB boundary; QNX
  documents variable page sizes (fewer TLB misses), and the PL310 latency/AUX
  registers also differ (`0x000`/`0x111`/`AUX 0x1E070000` vs the DTS
  `<3 3 3>` / `AUX 0x7E470000`).  **Fix target: the Linux memory-path
  configuration, not the DDR.**
* **eMMC** is the same class: reference sequential **22.8–26.9 MB/s**, random
  4 KiB **812–822 IOPS** at 1/2/4 threads; Linux ~30 MB/s and ~870 IOPS.

**Reference captures also done (session 103).**
* **Buttons:** `winchester-avcontrols` reads GPIO1: live `IRQENABLE_SET_0 =
  0x00700000`, `OE` bits 20–22 inputs, active-low; operator press test:
  **GPIO1_20 = volume down, GPIO1_21 = play/pause, GPIO1_22 = volume up**
  (`/pps/system/buttons/status` `bid_minus`/`bid_playpause`/`bid_plus`).  The
  **power button is the TWL6030 PMIC PWRON interrupt**, handled by
  `battery_win` (no GPIO change; it woke the panel).  Linux already has
  `CONFIG_INPUT_TWL4030_PWRBUTTON=m` with a `ti,twl6030-pwrbutton`
  compatible; a `gpio-keys` node is needed for the three GPIO buttons.
  **Not implemented yet.**
* **Sensors:** `sensor_config.xml` (Winchester rev 0): BMA150 `0x38`,
  orientation `x,y,z`, gpio 34; MPU3050 `0x68`, `x,y,z`, gpio 50; HMC5883L
  `0x1E`, **`-x,-y,z`**, gpio 59.  I²C ACK + registers captured (BMA150 chip ID
  `0x02`, HMC5883L ID `H43`), live `/dev/sensor/*` samples, and the BMA150
  calibration NVRAM record **`0x282F`** (matrix + offsets, matching slog);
  the DSP record **`0x2831` is absent**.
* **Graphics:** QNX Screen owns the 1024x600@60 display; the navigator is a
  **GLES2 SGX client** (`GL_RENDERER PowerVR SGX 540`, DDK **1.7@788837**).
  Ported `pvr-gles-bench`: femtovg 400 AA paths **0.073 ms/path = 29.1
  ms/frame** (Linux 0.115 / 46.0), batched 3.27 ms/frame (Linux 1.94), fill
  25.0 ms (Linux 13.4), barrier 21.0 ms (Linux 47.6).

**The r10 Linux image is restored and the unit is on it.**  hd3 was backed up
to the host, replaced by the 1917 UFS for the reference boot, then restored
(base `cheip5` image + the saved session-102 file set).  Region 0 and region 1
were never rewritten by the restore and re-read unchanged.

**Bench at the session-103 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** (re-read from `/dev/mmcblk1` read-only: image at raw `0x8100000`, 10 701 612 B = `0xA34B2C`, sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, trailer last-4 `d3 8c a2 25` at raw `0x8B34B28`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`) |
| hd3 | `cheip5` rootfs restored with the session-102 file set: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` (`a5d6753f…`); patched helper (`76d08652…`); `/etc/hosts`/`/etc/apk/repositories`/`/etc/cheip/update.json`; Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x30`** read at the close boot (`/init` tops up below `0x1e`; the reference's own startup script topped `0x2F → 0x32` during the oracle boot) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel / touch | panel connected; `/dev/input/event0` `PlayBook Munin Touch` (irq 118) |
| battery | **Full, 100 %**, 4.055 V at the close read |
| SGX/DRM | `pvrsrvkm` 1.17@4948957 (`SGX revision = 120`); **clock 192 MHz** (`dpll_per_ck` 192, `sgx_clk_mux` 192); `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = **pvrsrvkm** |
| memory | `ddrphy_ck` 400 MHz, L3 200; reads ~0.16 GB/s, latency ~197–292 ns, no thread scaling (the reference measures 0.32–0.44 GB/s, ~47 ns) |
| storage | eMMC 8-bit High-Speed 52 MHz: ~30 MB/s sequential read, ~870 random 4K IOPS |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present; **no Android app verified** |

**No restore is needed.**  The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`); r5 `imgpmb5`
(`0x8A551A42`); quiet readback `local/work/kernel-readback-quiet.img`
(`0x5BBCD22E`).
The hd3 pre-session backup is `local/work/build103/hd3-root-baseline.tar.gz`
(2 221 278 634 B, sha256 `2a1e4499…`), restored over `rootfs-cheip5.img`.

**Next step (operator direction, session-103 close):** the next session
**implements the hardware buttons** (the `gpio-keys` node for GPIO1_20/21/22 +
the `twl6030-pwrbutton` child), **fixes the SGX clock** (DPLL_PER 768 MHz in a
one-variable boot image), **brings up the sensors** from the captured reference
config/calibration, and **looks into the memory fix** (the Linux memory-path
configuration behind the ~47 vs ~280 ns gap).  Detailed handoff in
`HANDOFF.md`.
