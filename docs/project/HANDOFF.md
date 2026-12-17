# Handoff — session 103 (absolute) → session 104

Self-contained. **A paste-ready kickoff prompt is at the end (§7).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 104 = Linux-era 98**, written at the
session-103 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 103, one line each:** the 1917 reference A/B was run: **SGX
> 307.2 MHz confirmed** (DPLL_PER `0x2801` 768 MHz, M7 `0x25` ÷5), **EMIF/DDR
> registers identical to Linux**, but the reference reads **0.32–0.44 GB/s with
> ~47 ns** DRAM latency vs Linux **0.16 GB/s / ~280–292 ns** (same source, 1008
> MHz) → the memory anomaly is a **Linux memory-path configuration** issue, not
> the DDR; eMMC same class (ref 22.8–26.9 MB/s, 812–822 4K IOPS); reference GLES
> DDK is **1.7@788837** (femtovg 0.073 ms/path vs Linux 0.115); **buttons
> mapped** (GPIO1_20/21/22 = vol−/playpause/vol+, power = TWL6030 PMIC via
> `battery_win`); sensors captured (BMA150 `0x38`, HMC5883L `0x1E` `-x,-y,z`,
> MPU3050 `0x68`, BMA150 cal NVRAM `0x282F`, DSP `0x2831` absent).  Linux was
> restored and verified.

> **THE ONE JOB NEXT (operator, session-103 close): four threads, in this
> order of concreteness:** (1) **implement the hardware buttons** in the board
> DTS from the captured evidence; (2) **fix the SGX clock** (DPLL_PER 768 MHz in
> a one-variable boot image); (3) **bring up the sensors** from the reference
> config/calibration; (4) **look into the memory fix** (the Linux memory-path
> configuration behind the ~47 vs ~280 ns gap).  See §3 and the full list §4.

## 0. Documents to follow (read these first)

* This repo: `docs/project/STATE.md`, `docs/project/SAFETY.md`,
  `docs/project/ROADMAP.md`, `docs/project/KNOWN-ISSUES.md` (traps 507–526 and
  the new session-103 traps), `docs/project/DECISIONS.md` §157–159,
  `docs/sessions/session-103.md` (full evidence), reports `300`, `301` and
  `263` §4b.
* Reference-oracle background: report `207` (minimal 1917 oracle), report `208`
  (oracle register reads), report `185`/`118`/`223` (DPLL_PER), report `106`
  (CM setup).
* The 1917 reference material: `docs/reference/startup-playbook/` (GPIO table),
  `docs/reference/qnx-hwio/` (GPIO/pad tables), and the local `/base` extraction
  helpers (`bb10mt qnx6 mount`).
* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`; reference
  device folder `local/work/cheip-os/devices/samsung-jflte/`.
* Device hardware matrix: `devices/blackberry-playbook/device.json` + README
  "Hardware status".
* Kernel build/flash: `docs/project/KERNEL-PORT.md`, `docs/project/
  DEVELOPMENT.md` §3–4; the kernel package `local/work/nura/pmaports/device/
  community/linux-blackberry-playbook/`.

## 1. Bench state at the session-103 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111f…`, 10 701 612 B); media trailer `d3 8c a2 25` @ raw `0x8B34B28` |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`) |
| hd3 | `cheip5` rootfs restored with the session-102 file set (see STATE); pre-session backup `local/work/build103/hd3-root-baseline.tar.gz` (2 221 278 634 B, sha256 `2a1e4499…`) |
| `BOOTCTR_FCTRY` | **`0x30`** at the close (`/init` tops up below `0x1e`) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net / console | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; ACM `/dev/ttyACM0`; no QNX door (Linux) |
| panel / touch | panel connected; `/dev/input/event0` `PlayBook Munin Touch` |
| battery | **Full, 100 %**, 4.055 V |
| SGX/DRM | `pvrsrvkm` 1.17@4948957; clock **192 MHz**; `renderD128` omapdrm, `renderD129` pvrsrvkm |
| memory | Linux reads ~0.16 GB/s, latency ~197–292 ns (the reference: 0.32–0.44 GB/s, ~47 ns) |
| storage | eMMC 8-bit HS: ~30 MB/s, ~870 4K IOPS (reference: 22.8–26.9 MB/s, 812–822 IOPS) |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; no Android app verified |

**No restore is needed.**  Fallbacks: r9 `imgpmb9/kernel.img` (`0x7D4912E9`)
with `/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`); r5 `imgpmb5`
(`0x8A551A42`); quiet readback `local/work/kernel-readback-quiet.img`
(`0x5BBCD22E`).

**To run the 1917 reference again** (this is how session 103 did it; the hd3
rootfs is overwritten by the UFS and must be restored):
1. Back up hd3 (`tar` the mounted root to the host) if it may have changed.
2. Pack and flash `oracle-set.signed` (shim IFS at 16, the latest modified
   1917 RCFS at 192, the devuser UFS at 16640), reboot the running OS into the
   bootrom window.
3. Boot QNX, then restore with `restore-linux.signed` (imgpmb10 at 16,
   `rootfs-cheip5.img` at 16640) and untar the saved root over it.
`local/work/build103/` holds both signed containers and the backup.

## 2. What session 103 established (do not re-derive)

* **SGX clock.**  Reference DPLL_PER 768 MHz, M7 ÷5 = 307.2 MHz;
  `CM_SGX_SGX_CLKCTRL = 0x01070000` (bit 24 = M7 mux; module disabled/idle in
  the read, unchanged under load).  Linux is 192 MHz (DPLL_PER 192, M7 ÷2).
* **DDR/EMIF is identical** between reference and Linux (report 263 §4b's exact
  values); DMM `LISA_MAP_0 = 0x80640300`; DPLL_CORE 800 MHz.
* **Memory A/B.**  Reference 64 MiB read 0.32–0.44 GB/s, chase 47.2 ns at 4M
  and 64M, thread scaling 0.40/0.46/0.47; Linux 0.16 GB/s, chase 197.3/291.8 ns,
  flat threads.  Linux's jump is at the L2/512-entry-TLB boundary; QNX
  documents variable page sizes; PL310 latency/AUX differ (`0x000/0x111/
  0x1E070000` vs `<3 3 3>`/`0x7E470000`).
* **eMMC.**  Reference sequential 22.8–26.9 MB/s (1 GiB runs; ~23.1 MB/s at
  8 GiB); 4K random 812–822 IOPS flat (final run 821.5/816.0/812.5 at 1/2/4
  threads).  The QNX probe needs `_FILE_OFFSET_BITS=64` (`off_t` is 32-bit by
  default).
* **Graphics.**  QNX Screen owns the display (1024x600@60, `graphics.conf`
  `gpu-string = SGX540rev120`, `usage = pvr2d gles2 rotation`); the navigator is
  GLES2 on the SGX with DDK **1.7@788837** (EGL 1.4 build 1.7@788837); its
  per-path cost is 0.073 ms (Linux 0.115), batched 3.27 ms/frame (Linux 1.94),
  fill 25.0 ms (Linux 13.4), barrier 21.0 ms (Linux 47.6).
* **Buttons.**  GPIO1_20 = vol−, GPIO1_21 = play/pause, GPIO1_22 = vol+,
  active-low, both-edge, debounced, via `winchester-avcontrols`; the power
  button is the TWL6030 PMIC PWRON interrupt handled by `battery_win`.
* **Sensors.**  `/base/etc/system/config/sensor_config.xml` (Winchester rev 0):
  BMA150 `0x38` (x,y,z; gpio 34), MPU3050 `0x68` (x,y,z; gpio 50), HMC5883L
  `0x1E` (**-x,-y,z**; gpio 59).  BMA150 calibration in NVRAM **`0x282F`**;
  DSP record `0x2831` absent.
* **Reference DDK is older** than Linux's: 1.7@788837 vs 1.17@4948957.

## 3. THE ONE JOB(S) — the operator's four threads

### 3a. Implement the hardware buttons (concrete, do this first)

**Evidence (session 103):** GPIO1_20/21/22 are the three buttons (active-low,
both-edge, pads `0x4A1001C0` lo/hi and `0x4A1001C4` lo, mux 3, no internal pull
on the reference; the reference's `startup-playbook` rows 41–43).  The power
button is the TWL6030 PMIC PWRON IRQ.

**Change (proposal, verify against the board DTS conventions first):**
* `&omap4_pmx_core`: a pin group for the three lines
  (`OMAP4_IOPAD(0x1C0, PIN_INPUT | MUX_MODE3)`,
  `OMAP4_IOPAD(0x1C2, PIN_INPUT | MUX_MODE3)`,
  `OMAP4_IOPAD(0x1C4, PIN_INPUT | MUX_MODE3)`), no pull-up per the reference.
* A `gpio-keys` node:
  `linux,code = <KEY_VOLUMEDOWN>` on `&gpio1 20 GPIO_ACTIVE_LOW`,
  `<KEY_PLAYPAUSE>` on `&gpio1 21 GPIO_ACTIVE_LOW`,
  `<KEY_VOLUMEUP>` on `&gpio1 22 GPIO_ACTIVE_LOW`.
  (Check whether the board's gpio numbering uses `&gpio1` 0-based lines; the
  reference's global 20/21/22 = GPIO1_20/21/22.)
* Under `&twl`: `pwrbutton { compatible = "ti,twl6030-pwrbutton";
  interrupts = <0>; };` (the Epson OMAP4 board is the upstream example;
  `CONFIG_INPUT_TWL4030_PWRBUTTON=m` is already set).
* Ship the modules (`gpio-keys` is `CONFIG_KEYBOARD_GPIO`; pwrbutton), rebuild,
  flash region 0, boot, press each button and read
  `/dev/input/by-path/*event*` (`evtest` or a small reader) for
  `KEY_VOLUMEUP/DOWN/PLAYPAUSE/POWER`.

**What each result means:** all four events appear → the DTS is right; a
GPIO button missing → check the pad mux and the active level first (the
reference idles high); power missing → the TWL6030 IRQ child is not
instantiated or the PMIC IRQ mask needs the driver's manual unmask.

### 3b. Fix the SGX clock (one-variable boot image)

Change DPLL_PER to 768 MHz: M5 = 16 (DSS 96 MHz), M2 = 8 (func_96m 96 MHz),
M7 = 5 (SGX 307.2 MHz).  Verify `clk_summary` (`dpll_per_ck` 768, `sgx_clk_mux`
307.2), the panel still lives (DPLL_PER writes can glitch the panel — reports
118/190), then re-run `pvr-gles-bench`.  Keep the fallback image ready.  The
memory A/B shows the reference's per-path time is 1.58× Linux's, matching the
1.6× clock ratio, so expect ~0.073 ms/path if the panel survives.

### 3c. Sensors from the reference evidence

The board DTS already has (or should have) the I²C4 sensor nodes.  Compare with
the reference: BMA150 `0x38` with IRQ gpio 34 (GPIO2_2), HMC5883L `0x1E` with
`-x,-y,z` orientation and IRQ gpio 59 (GPIO2_27), MPU3050 `0x68` with IRQ gpio
50 (GPIO2_18).  The clean stack currently lacks the BMA150 device (device.json
"auto-rotate needs in_accel_x_raw"); find out whether the node, the module
closure (`evdev`, IIO core) or the driver config is missing.  The BMA150
calibration record `0x282F` is in NVRAM (read-only) and could seed a userspace
calibration; the DSP record `0x2831` does not exist.

### 3d. Look into the memory fix

Candidates, one variable per boot, each measured with `tools/bench/membw.c`:
1. PL310 TAG/DATA latency in the board DTS (currently `<3 3 3>`; the reference
   reads `0x000`/`0x111`).  The DTS comment warns QNX's 1-cycle config was a
   suspect in earlier wedges, so this is a careful one-variable experiment
   with the fallback image.
2. A large-page / THP experiment (the kernel has no THP today; QNX's variable
   page sizes are the reference's likely advantage).
3. Re-read EMIF/L3/DMM on Linux from kernel code (trap 525 blocks `/dev/mem`)
   if a register-level difference is suspected.  The reference values are
   already captured and identical.

## 4. Full TO-DO list (operator-reviewed; updated session 103)

**A. GPU / desktop**
1. Paced Skia flushing — success: live panel, no ≥0.5 s transition freeze.
2. **7a-cheip-gl** glyph reproducer.
3. **7a-browser (Kumo/WebKit)** end-to-end (needs B5).
4. **7a-a2** heavy-redraw/frame-latency measurement.

**B. Kernel / browser unblock**
5. **`CONFIG_USER_NS=y`** is done (session 100); browser opens but is slow.
6. **HW buttons DTS node** — evidence captured (session 103, §3a); implement
   `gpio-keys` + `twl6030-pwrbutton`, verify `KEY_POWER/VOLUME*/PLAYPAUSE`.

**C. Cheip-detection gaps**
7. Battery freeze (`smooth_battery` 2%/min + 2220 mAh Nokia profile).
8. Audio through Cheip (no `DAC1 Volume`; asound/UCM vs bare `pbplay`).
9. Accel/rotate (BMA150 `3-0038` unbound on the clean stack; the reference has
   it at `0x38` with IRQ gpio 34).
10. Magnetometer calibration (HMC5883L; reference config `-x,-y,z`, DSP cal
    record absent; BMA150 cal is NVRAM `0x282F`).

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
24. **7a-mem** memory throughput: the reference A/B is now measured
    (session 103); the open step is the **Linux memory-path fix** (§3d).
25. eMMC WRITE-busy stall cause.
26. Touch power/reset GPIOs for cold boots.
27. **Graceful `reboot` is slow** on the loop root (operator: it does reset
    eventually; the UI reboot is quick) — find out why.

**H. Reference captures**
28. **DONE (session 103)** — the live TabletOS capture: buttons, BMA150,
    HMC5883L, plus the SGX/clock/EMIF baseline.  Remaining follow-ups: the
    MPU3050 register reads return 0 (why?), `nvram get_record_count`'s two
    numbers, and the SGX clkctrl module-state discrepancy.

**I. Parked (do not start without operator)**
29. BB10 port, PlayBook OS image rebuild, Kumo line, open `powervr_sgx` stack
    (DECISIONS §140).

## 5. What could not be verified

* **The cause** of the memory latency/bandwidth gap (TLB/page size vs PL310
  latency vs another A9 setting) — measured, not yet isolated.
* **`CM_SGX_SGX_CLKCTRL` module state**: it reads disabled even while GLES runs;
  the mux bit and the DPLL dividers are the confirmed part.
* **The MPU3050's I²C data reads** return 0 while the QNX gyro device is live.
* **The Android Store app end-to-end** (Waydroid still cannot boot: SwiftShader
  Vulkan SurfaceFlinger crash).
* **The console intermittent SIGSEGV** (trap 516) and the quiet-readback hang.
* Carried: 60 fps Skia pacing, `cheip-shell` 0.6.42-r2 apk, NM autoconnect,
  upstream gaps.

## 6. Artefacts from session 103

* Captures: `docs/captures/playbook-live-2026-12-16-qnx-{clocks-and-memory,
  gles-sensors-and-buttons,platform-and-storage}.txt`.
* Tools (tracked): `tools/bench/membw.c` (QNX portability), `tools/bench/
  qnx_disk.c`, `tools/bench/qnx_sensor.c`.
* Host builds (gitignored): `local/work/build103/` (`membw-qnx`, `membw-linux`,
  `qnx_disk`, `qnx_sensor`, `qnx_btnmon`, `qnx_egltest`, `qnx_gles_bench`,
  `oracle-set.signed`, `restore-linux.signed`, `hd3-root-baseline.tar.gz` +
  its manifest).

## 7. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 104 (absolute; Linux-era 98)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, docs/project/SAFETY.md,
docs/project/STATE.md, docs/sessions/session-103.md, traps 507-526 and the
session-103 traps, DECISIONS 157-159, reports 300, 301 and 263 section 4b,
and devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack r10 kernel 7.3.3 #11-winchester (crc
0x25A28CD3) + cheip5 hd3; Linux, Skia OpenGL live (cheip-shell-exp9
d041e4cc); USER_NS + switch_root init; Store Linux installs; OTA hosts pin
narrowed; r10 modules installed (843); BOOTCTR_FCTRY 0x30 at the last boot;
battery Full 100%; wlan0 connected 192.168.0.232; SSH 172.16.42.1, ACM
/dev/ttyACM0; touch /dev/input/event0.  Session 103 ran the 1917 reference
A/B: SGX 307.2 MHz confirmed (DPLL_PER 0x2801, M7 0x25), EMIF/DDR registers
identical to Linux, but the reference reads 0.32-0.44 GB/s at ~47 ns DRAM
latency vs Linux 0.16 GB/s at ~197-292 ns (same membw source, 1008 MHz) ->
the memory anomaly is a Linux memory-path configuration, not the DDR; eMMC
same class (ref 22.8-26.9 MB/s, 812-822 4K IOPS); reference GLES DDK is
1.7@788837; buttons mapped (GPIO1_20/21/22 = vol-/playpause/vol+, power =
TWL6030 PMIC via battery_win); sensors captured (BMA150 0x38, HMC5883L
0x1E -x,-y,z, MPU3050 0x68, BMA150 cal NVRAM 0x282F, DSP 0x2831 absent).
Linux restored and verified (region 0 0x25A28CD3, region 1 3662f262...).

THE ONE JOB(S) (operator direction): (1) implement the hardware buttons in
the board DTS (gpio-keys for GPIO1_20/21/22 active-low + a
ti,twl6030-pwrbutton child under &twl), build, flash, verify KEY_* events;
(2) fix the SGX clock in a one-variable boot image (DPLL_PER 768 MHz, M5=16,
M2=8, M7=5 -> SGX 307.2 MHz) and re-run pvr-gles-bench; (3) bring up the
sensors from the reference config/calibration; (4) look into the memory fix
(PL310 latency vs large pages, one variable per boot, measured with
tools/bench/membw.c).  Exact inputs and decision tables: HANDOFF section 3.

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0; the QNX reference procedure is in
HANDOFF section 1 (back up hd3, flash oracle-set.signed, later restore).
SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot; no
sync on the eMMC; never run the monitor SMC (/dev/pbseal, /dev/pbunseal,
pbrpmb) on CPU 1 — it hangs the unit.

DO NOT: deploy SLINT_SKIA_NO_FLUSH (black panel); re-enable
SLINT_SKIA_FORCE_PARTIAL or SLINT_SKIA_TILE_BANDS (regress shade); stop
tinydm-equivalents/shell without asking; unbind pvrsrvkm live; use /tmp
for build trees; judge Wi-Fi in seconds; write WDT2 from the chainloader;
write EMIF/DMM/DPLL registers on the reference (read only); flip the
browser GPU pref until the render-node wiring is fixed (DECISIONS 157).

WRAP-UP: operator decides stop; record bench state from media, write
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS,
verify tools/docs_audit.py + tools/tests/test_offline.py, commit
privately and publish snapshot (REPO-MANAGEMENT.md).

Read the document files in full.
```
