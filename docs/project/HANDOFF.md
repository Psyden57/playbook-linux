# Handoff — session 104 (absolute) → session 105

Self-contained.  **A paste-ready kickoff prompt is at the end (§8).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 105 = Linux-era 99**, written at the
session-104 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 104, one line each:** buttons implemented in the DTS and verified
> (all four `KEY_*` events), the TWL6030 power-key polarity fixed, SGX raised
> to 307.2 MHz, BMA150 brought up as an IIO device, and the session-103
> "reference DRAM latency ~47 ns" **disproved** as a QNX `RAND_MAX` shuffle
> artifact (Linux with the same biased chain measures 50.8/53.9 ns).

> **THE ONE JOB (operator direction, session-104 close): finish the RAM
> question.**  The dependent-load "gap" is closed as a benchmark artifact;
> the remaining measured difference is the **sequential-read arm** (QNX
> 0.32–0.44 GB/s vs Linux 0.16 GB/s without software prefetch, 0.52 with).
> Run one identical binary on both OSes, and read the reference's PL310
> `PREFETCH_CTRL`/`POWER_CTRL` and Cortex-A9 ACTLR if needed.  Details §3.

## 0. Documents to follow (read these first)

* This repo: `docs/project/STATE.md`, `docs/project/SAFETY.md`,
  `docs/project/ROADMAP.md` item 7a-mem, `docs/project/KNOWN-ISSUES.md`
  traps 523–532, `docs/project/DECISIONS.md` §159–160,
  `docs/sessions/session-104.md` (this session's evidence) and
  `docs/sessions/session-103.md` (the reference A/B it corrects).
* Reports: `300` (GPU/UI), `301` (memory/storage; its latency conclusion is
  superseded), `263` §4b (EMIF/DDR register values).
* Device matrix: `devices/blackberry-playbook/device.json`.
* Kernel build/flash: `docs/project/KERNEL-PORT.md`,
  `docs/project/DEVELOPMENT.md` §3–4; kernel package
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`.
* Reference-oracle procedure: §3 below (from session 103; artefacts in
  `local/work/build103/`).

## 1. Bench state at the session-104 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #22-winchester SMP`**, clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x3C311F04`** (r21 image, `0xA34498` B; media trailer `04 1f 31 3c`; sha256 `87d21ac9fd548f9f063cda214b4fe0cdd0115e5cc11120183fd9948bf86c82d2`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (unchanged) |
| hd3 | `cheip5`; modules = r13 tree + r14 `twl4030-pwrbutton.ko`; backup `/root/modules-7.3.3-r12.bak` |
| `BOOTCTR_FCTRY` | **`0x22`** at the last boot (`/init` tops up below `0x1e`) |
| `wlan0` | connected, `192.168.0.232/24` |
| net / console | **SSH `172.16.42.1`** (host `enp8s0f3u1i2` = `172.16.42.2/24`), gadget `1d6b:0104`; ACM `/dev/ttyACM0` |
| panel / touch | panel connected; `PlayBook Munin Touch` = event0 |
| battery | **Full, 100 %**, 3.92 V at the close |
| SGX/DRM | `dpll_per_ck` 768 MHz, `sgx_clk_mux` **307.2 MHz**; `pvrsrvkm` 1.17@4948957 |
| memory | `ddrphy_ck` 400, L3 200; fair-shuffle 4 MiB chase ~201 ns kernel / ~203 ns user; reads 0.16 GB/s (0.52 with PLD) |
| storage | eMMC 8-bit HS 52 MHz: ~30 MB/s, ~870 4K IOPS |
| buttons | `gpio-keys` event1 (`KEY_VOLUMEDOWN/PLAYPAUSE/VOLUMEUP`), `twl4030_pwrbutton` event2 (`KEY_POWER`) |
| sensors | `bma150` IIO (`in_accel_*`, scale 0.002452, identity), `mpu3050`, `hmc5883l` (`-x,-y,z`), `cm3217` |

**No restore is needed.**  Fallbacks (gitignored): `local/work/build104/`
r21 `0x3C311F04` (current), r20 `0xF0BC74AF`, r19 `0x214AE209`, r18
`0x609A85B8`, r16 `0x90D7E705`, r15 `0x31ED58E4`, r14 `0x3D374560`, r13
`0x6FCB616C`, r12 `0x35930518`, r11 `0xE7BCDFF2`, `kernel-r10-prev.img`
(`0x25A28CD3`).  **Never flash r22 (`0xB8A0861E`)** — it wedges the unit.

**Caveat:** the r21 image predates the session-close patch cleanup (the PL310
diagnostics were removed and `0005-board-hacks` was restored to pristine).
The cleaned series was dry-run against pristine 7.3.3 but **not rebuilt or
flashed**; rebuild it before trusting any memory numbers from a new image.

## 2. What session 104 established (do not re-derive)

* **The 47 ns reference latency is a QNX `rand()` artifact.**  QNX
  `RAND_MAX = 32767`; `membw.c`'s shuffle is biased.  On Linux with the same
  bias: 4M **50.8 ns**, 64M **53.9 ns**; uniform **210.7/285.5 ns**
  (`tools/bench/chasebias.c`).  The L2 hit rates simulate to 87.5 % (biased)
  vs 21.8 % (uniform).
* **TLB is not the cause**: a 4 MiB kernel-direct-map chase (1 MiB sections)
  is ~201 ns, same as userspace.  OMAP4 TRM: A9 main TLB is 128 entries 2-way
  + 4 lockable.
* **PL310 latency registers on Linux are already `0x000`/`0x111`** (same as
  reference).  The old board DTS had a **duplicate** `l2-cache@48242000` node;
  `of_find_matching_node()` matched `omap4.dtsi`'s `L2` node, so the DTS
  properties never applied.  Override `&L2`, never a second node.
* **`omap4_l2c310_write_sec()` supports only CTRL/AUX/DEBUG/PREFETCH**; the
  latency registers are ignored (WARN_ONCE).  The PL310 is secure-owned:
  a **direct non-secure write wedges the unit with no watchdog recovery**
  (r22; operator shut it down).  Do not retry.
* **AUX_CTRL, DPLL_CORE autoidle, PL310 latency: each changed, no memory
  effect.**  AUX can be made exactly the reference's `0x1E070000`.
* **PREFETCH_CTRL cannot be set**: after `prefetch-data = <1>` on `&L2`, the
  monitor's 0x113 write leaves `0xF60 = 0`.  Reference value unknown.
* **SGX clock**: DPLL_PER 768 / M5=16 / M2=8 / M7=5 works; panel survives.
* **Buttons**: `gpio-keys` + `ti,twl6030-pwrbutton`; the TWL6030 status bit is
  active-low, so mainline's driver was inverted (fixed in `0003`).  Operator:
  power and volume-up work in the UI, volume-down is the screenshot action,
  play/pause has no UI action.
* **BMA150**: `CONFIG_BMA180=m` with `CONFIG_INPUT_BMA150` off is the IIO
  driver Cheip needs; it calls `regulator_set_voltage()` on vdd/vddio, so the
  DTS provides fixed always-on supplies.  HMC5883L mount matrix is `-x,-y,z`.

## 3. THE ONE JOB — the sequential-read A/B

**Question.**  QNX's sequential read arm measured 0.32–0.44 GB/s; Linux 0.16
GB/s (0.52–0.53 with software PLD).  Is that a real memory-path difference or
a code/toolchain effect?  (QNX's `read_sum` disassembly spills every load to
the stack; Linux's keeps 8 accumulators in registers.  The hand-written asm
arms should be identical, so also check their disassembly.)

**Exact inputs.**
* `tools/bench/membw.c` (tracked).  **It still uses `rand()`; replace the
  shuffle with an explicit 32-bit xorshift (as in `tools/bench/chasebias.c`)
  before any cross-OS comparison.**
* Linux build: `. tools/env.sh; $MUSL_CC -O2 -pthread -o membw tools/bench/membw.c`
  with the usual `-mcpu=cortex-a9 -mfpu=neon-vfpv3 -mfloat-abi=hard -marm`
  flags; run `taskset -c 0 /tmp/membw` with both cores at the performance
  governor.
* QNX build: the QNX 6.6 toolchain (`local/toolchains/qnx660-master`); the
  session-103 binary is `local/work/build103/membw-qnx`.
* Reference PL310 read (if needed): `PREFETCH_CTRL` 0xF60, `POWER_CTRL` 0xF80,
  plus ACTLR (`mrc p15,0,r0,c1,c0,1`) on both OSes.

**Decision table.**
1. Same binary/flags on both OSes, QNX read arm ≈ Linux → **no memory-path
   difference; close 7a-mem** (the 47 ns is already explained).
2. QNX still ~2.7× faster → read reference PL310 `PREFETCH_CTRL`/`POWER_CTRL`
   and ACTLR:
   * `PREFETCH_CTRL` differs → try to reproduce it on Linux; the monitor's
     0x113 write did not stick in session 104, so first find out why (the
     sleep path passes a flag in r2; `_omap_smc1` does not).
   * ACTLR differs → compare A9 bit meanings (Linux sets bits 1/2/3 when L2
     starts).
   * PL310 power control differs → the monitor says "ROM does not support
     power control setting"; treat as informational.
3. Both read arms equal but both slower than the reference's original number →
   suspect the reference's older binary/toolchain; document and close.

**Reference boot (only if needed).**  From session 103: back up hd3 (`tar`
the mounted root), flash `local/work/build103/oracle-set.signed` (shim IFS at
16, the 1917 RCFS at 192, devuser UFS at 16640), boot QNX, read (`/dev/mem` is
allowed there; **never write** EMIF/DMM/DPLL/PL310), then restore
`local/work/build103/restore-linux.signed` (imgpmb10 at 16,
`rootfs-cheip5.img` at 16640) and untar the saved root.  `restore-linux`
restores the **r10** image, so reflash r21 (`0x3C311F04`) afterwards.

## 4. Full TO-DO list (operator-reviewed; updated session 104)

**A. GPU / desktop**
1. Paced Skia flushing — success: live panel, no ≥0.5 s transition freeze.
2. **7a-cheip-gl** glyph reproducer.
3. **7a-browser (Kumo/WebKit)** end-to-end (needs B5).
4. **7a-a2** heavy-redraw/frame-latency measurement; re-measure the
   GPU/UI gain at the new 307.2 MHz SGX clock (session 104).

**B. Kernel / browser unblock**
5. **`CONFIG_USER_NS=y`** is done (session 100); browser opens but is slow.
6. **HW buttons DTS node** — DONE (session 104): `gpio-keys` +
   `twl6030-pwrbutton`, `KEY_POWER/VOLUME*/PLAYPAUSE` verified; the TWL6030
   power-key polarity fix is in patch `0003`.

**C. Cheip-detection gaps**
7. Battery freeze (`smooth_battery` 2%/min + 2220 mAh Nokia profile).
8. Audio through Cheip (no `DAC1 Volume`; asound/UCM vs bare `pbplay`).
9. Accel/rotate (BMA150 is now an IIO device, session 104; verify Cheip's
   auto-rotate end-to-end).
10. Magnetometer calibration (HMC5883L; reference config `-x,-y,z` now in the
    DTS, DSP cal record absent; BMA150 cal is NVRAM `0x282F`).

**D. Sensors/peripherals still missing**
11. Bluetooth controller open (stray H4 `0x30`, trap 250); ship
    l2cap/sco/rfcomm/hidp; LE enable if it exists.
12. Camera front+back, GPS, FM radio; suspend; smooth video.

**E. Wi-Fi**
13. **7a-wifi** NM autoconnect delay/offline tuning (closes <~30 s unattended).
14. Bad-window association soak.

**F. Packaging / upstreaming**
15. **cheip-shell 0.6.42 apk** from branch `playbook-0.6.42`.
16. Device-folder upstream gaps: `install.json`, `site/devices.json`,
    `kernel/*.config`, WM8994 `ucm/`.
17. **7a-port-clean** remainder: `dtbs_check`; **7a-cpu** supply/clamp (G19).
18. **7a-pkg** `pvr-dbmfix` APK.

**G. Kernel/platform debt**
19. **7a-cpu** CPU supply / 1.35 V OPPs + `twl6030_uv_to_vsel` clamp.
20. **7a-affinity** kernel PID-1 affinity fix.
21. **7a-usb** intermittent USB teardown (trap 337).
22. **7a-gem** GEM growth unexplained.
23. **7a-dpms** power-button DPMS binding decision.
24. **7a-mem** memory throughput: the latency gap is a benchmark artifact
    (session 104); the open step is the **sequential-read A/B** (§3).
25. eMMC WRITE-busy stall cause.
26. Touch power/reset GPIOs for cold boots.
27. **Graceful `reboot` is slow** on the loop root (operator: it does reset
    eventually; the UI reboot is quick) — find out why; `reboot -f` also hung
    once (session 104), use SysRq-b.

**H. Reference captures**
28. **DONE (session 103)** — the live TabletOS capture: buttons, BMA150,
    HMC5883L, plus the SGX/clock/EMIF baseline.  Remaining follow-ups: the
    MPU3050 register reads return 0 (why?), `nvram get_record_count`'s two
    numbers, the SGX clkctrl module-state discrepancy, and (session 104) the
    reference PL310 `PREFETCH_CTRL`/`POWER_CTRL` + ACTLR.

**I. Parked (do not start without operator)**
29. BB10 port, PlayBook OS image rebuild, Kumo line, open `powervr_sgx` stack
    (DECISIONS §140).

## 5. What could not be verified

* **The cause of the sequential-read difference** (QNX 0.32–0.44 GB/s vs
  Linux 0.16): the reference was not re-run this session.
* **PL310 `PREFETCH_CTRL`/`POWER_CTRL` and Cortex-A9 ACTLR on the reference**:
  not captured; a reference boot is needed.
* **Whether the cleaned patch series rebuilds identically**: it was dry-run
  against pristine 7.3.3 only (see the caveat in §1).
* **Cheip auto-rotate end-to-end**: the BMA150 IIO device exists; the UI
  toggle was not exercised.
* **The Android Store app end-to-end** (Waydroid still crashes in SwiftShader
  Vulkan).
* **The console intermittent SIGSEGV** (trap 516), the `l3_noc` warning from
  `ti_sysc_idle`, and the quiet-readback hang.
* Carried: 60 fps Skia pacing, `cheip-shell` 0.6.42-r2 apk, NM autoconnect,
  upstream packaging gaps.

## 6. Bench procedure (short)

* SSH `root@172.16.42.1`; the host needs `172.16.42.2/24` on
  `enp8s0f3u1i2`.  ACM is `/dev/ttyACM0`.
* **Reset: `echo b > /proc/sysrq-trigger`** (a plain `reboot -f` hung in
  session 104).  Never `sync` on the eMMC.
* Flash region 0 (from a booted Linux image): start
  `tools/bbusb.py flash --component boot/chainloader/kernel.img --dest-block 0x825 --from-bootrom --password 0000 --apply`
  in the background **immediately before** the reset; the bootrom window is
  60 s.  Check the log tail for `COMPLETE 0x40C0` / `done`.
* Build: see `DEVELOPMENT.md` §3.2.  A config change changes `module_layout`
  → install the matching `/lib/modules/7.3.3` from the apk before rebooting.
* Read media state **read-only** via `python3` on `/dev/mmcblk1` (region 0 at
  `0x8100000 + len - 4` for the CRC; region 1 is 64 MiB at `0x29000000`).

## 7. Safety (unchanged)

Agent never writes RPMB; NVRAM read-only; one variable per boot; no `sync` on
the eMMC; never run the monitor SMC (`/dev/pbseal`, `/dev/pbunseal`, `pbrpmb`)
on CPU 1; never write EMIF/DMM/DPLL registers on the reference (read only);
**never write PL310 registers directly from non-secure Linux** (session 104
wedged the unit).  Read `SAFETY.md` before any write.

## 8. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 105 (absolute; Linux-era 99)

Workspace: this repository (git checkout).  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, SAFETY.md, STATE.md,
docs/sessions/session-104.md and session-103.md, traps 523-532,
DECISIONS 159-160, reports 300/301/263 section 4b, devices/blackberry-playbook/
device.json.

WHERE IT STANDS.  Linux 7.3.3 #22-winchester (r21, crc 0x3C311F04) on
region 0, region 1 3662f262..., hd3 cheip5 with r13 modules + r14
twl4030-pwrbutton.ko, BOOTCTR 0x22, battery Full 100%, WiFi 192.168.0.232, SSH
172.16.42.1.  Session 104: buttons in the DTS and verified (KEY_POWER/
VOLUMEUP/VOLUMEDOWN/PLAYPAUSE); TWL6030 power-key polarity fixed; SGX at
307.2 MHz; BMA150 now an IIO device; and the session-103 47 ns reference
DRAM latency was disproved as QNX's RAND_MAX=32767 shuffle bias (Linux
with the same bias: 50.8/53.9 ns vs 210.7/285.5 uniform).

THE ONE JOB: the sequential-read A/B (QNX 0.32-0.44 GB/s vs Linux 0.16,
0.52 with PLD).  Fix the membw shuffle (explicit xorshift32), run the same
binary on both OSes, and if QNX stays faster read the reference PL310
PREFETCH_CTRL (0xF60), POWER_CTRL (0xF80) and A9 ACTLR.  Decision table:
HANDOFF section 3.

BENCH: SSH root@172.16.42.1 (host 172.16.42.2/24 on enp8s0f3u1i2); reset
with SysRq-b (reboot -f hung); flash region 0 at block 0x825 via
tools/bbusb.py --from-bootrom --password 0000.  Never flash r22
(0xB8A0861E): it wedges the unit with no watchdog recovery.

SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot; no
sync on the eMMC; never run the monitor SMC on CPU 1; never write
EMIF/DMM/DPLL on the reference; never write PL310 registers directly from
Linux.

DO NOT: deploy SLINT_SKIA_NO_FLUSH; re-enable SLINT_SKIA_FORCE_PARTIAL or
SLINT_SKIA_TILE_BANDS; stop tinydm-equivalents/shell without asking;
unbind pvrsrvkm live; use /tmp for build trees; judge Wi-Fi in seconds;
write WDT2 from the chainloader; flip the browser GPU pref (DECISIONS 157).

WRAP-UP: operator decides stop; record bench state from media, write the
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS, verify
tools/docs_audit.py + tools/tests/test_offline.py, commit privately and
publish the snapshot (REPO-MANAGEMENT.md).
```
