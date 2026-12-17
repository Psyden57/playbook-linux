# Current state

## Current state — 2026-12-17 (session 104 close: buttons in the DTS, SGX 307.2 MHz, BMA150 IIO, and the DRAM "latency anomaly" disproved as a QNX `rand()` benchmark artifact)

**The memory "latency anomaly" is a benchmark artifact (session 104).**  QNX's
`stdlib.h` defines `RAND_MAX = 32767`, so `membw.c`'s Fisher-Yates shuffle is
biased for `i > 32767`; on Linux (`RAND_MAX` 2^31-1) it is uniform.  The same
chain builder run on Linux with the QNX-style bias measures **50.8 ns at 4 MiB
and 53.9 ns at 64 MiB** versus **210.7 / 285.5 ns** uniform
(`tools/bench/chasebias.c`) — the reference's 47.2 ns reproduces on Linux
hardware, so session 103's latency conclusion is withdrawn.  EMIF/DDR/L3
register equality still stands.

**Hardware buttons are implemented and verified (session 104).**  `gpio-keys`
on GPIO1_20/21/22 (active-low; `KEY_VOLUMEDOWN`, `KEY_PLAYPAUSE`,
`KEY_VOLUMEUP`) and `ti,twl6030-pwrbutton` under `&twl`.  Operator press tests
captured all four `KEY_*` events.  The mainline TWL6030 power-key polarity was
inverted (the status bit is active-low), leaving `KEY_POWER` stuck down and
making volume-down act as a chord (screenshot); fixed in patch `0003`.

**SGX now runs at 307.2 MHz (session 104).**  A board quirk sets DPLL_PER
768 MHz with M5=16 (DSS 96), M2=8 (func_96m 96) and M7=5 (SGX 307.2); the panel
stayed up.  `pvr-gles-bench` stays noisy (best ~0.092–0.10 ms/path vs 0.115 at
192 MHz); the per-draw wall remains.

**BMA150 is an IIO device now (session 104).**  `CONFIG_BMA180=m`
(`CONFIG_INPUT_BMA150` off) binds at `3-0038`, exposing
`in_accel_{x,y,z}_raw` for Cheip's auto-rotate, with fixed always-on supplies.
HMC5883L carries the reference's `-x,-y,z` mount matrix, MPU3050 identity.

**No media/rootfs change was made beyond the kernel image and modules.**
region 1 is unchanged; hd3 modules are the r13 tree plus r14's
`twl4030-pwrbutton.ko`.

**Bench at the session-104 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #22-winchester SMP`**, clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x3C311F04`** (r21 image `0xA34498` B; media trailer `04 1f 31 3c`; sha256 `87d21ac9fd548f9f063cda214b4fe0cdd0115e5cc11120183fd9948bf86c82d2`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (unchanged) |
| hd3 | `cheip5`; modules = r13 tree + r14 `twl4030-pwrbutton.ko`; backup `/root/modules-7.3.3-r12.bak` |
| `BOOTCTR_FCTRY` | **`0x22`** at the last boot (`/init` tops up below `0x1e`) |
| `wlan0` | connected `192.168.0.232/24` |
| net | **SSH `172.16.42.1`**, gadget `1d6b:0104`; ACM `/dev/ttyACM0` |
| panel / touch | panel connected; `PlayBook Munin Touch` = `event0` |
| battery | Full, 100 %, 3.92 V at the close |
| SGX/DRM | `dpll_per_ck` 768, `sgx_clk_mux` **307.2 MHz**; `pvrsrvkm` 1.17@4948957 |
| memory | `ddrphy_ck` 400, L3 200; 4 MiB chase ~201 ns kernel / ~203 ns user (fair shuffle); no thread scaling |
| storage | eMMC 8-bit HS 52 MHz: ~30 MB/s sequential, ~870 random 4K IOPS |
| buttons | `gpio-keys` event1 (`KEY_VOLUMEDOWN/PLAYPAUSE/VOLUMEUP`), `twl4030_pwrbutton` event2 (`KEY_POWER`) |
| sensors | `bma150` IIO (`-45, 1, 233`, scale 0.002452), `mpu3050`, `hmc5883l` (`-x,-y,z`), `cm3217` |

**No restore is needed.**  The unit is on the r21 Linux image and boots.
Fallbacks (gitignored): `local/work/build104/r21/kernel.img` (`0x3C311F04`,
current), r20 `0xF0BC74AF`, r19 `0x214AE209`, r18 `0x609A85B8`, r16
`0x90D7E705`, r15 `0x31ED58E4`, r14 `0x3D374560`, r13 `0x6FCB616C`, r12
`0x35930518`, r11 `0xE7BCDFF2`, and `kernel-r10-prev.img` (`0x25A28CD3`).
**Do not flash r22 (`0xB8A0861E`)**: its direct PL310 write wedges the unit.

**Next step:** see `HANDOFF.md` §3.  The one open memory experiment is the
sequential-read A/B (QNX 0.32–0.44 GB/s vs Linux 0.16 GB/s without PLD, 0.52
with), which needs a reference boot to read PL310 `PREFETCH_CTRL`/`POWER_CTRL`
and Cortex-A9 ACTLR, or one binary run on both OSes.
