# Handoff — session 102 (absolute) → session 103

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 103 = Linux-era 97**, written at the
session-102 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 102, one line each:** the GPU/UI performance gap is explained
> (report 300): SGX **192 MHz** on Linux vs **307.2 MHz** on the reference;
> per-draw/state is the closed DDK round trip; **Cheip Web is CPU-bound** and
> never gets GL (its GPU option and the shell's dmabuf feedback gate on
> `renderD128` = omapdrm, the SGX is `renderD129`); **Tower is the shell's
> Slint/Skia game on the SGX** (not Waydroid/SwiftShader); **Waydroid/Android
> never reaches `sys.boot_completed`** (SurfaceFlinger SIGSEGV-loops in
> SwiftShader Vulkan).  Then the operator asked for core memory/storage
> speeds (report 301): **DRAM reads ~0.16 GB/s at ~280 ns latency, shared and
> non-scaling; writes ~2 GB/s; eMMC 8-bit HS ~30 MB/s and ~870 random 4K
> IOPS.**  No media/rootfs/kernel change.

> **THE ONE JOB NEXT (operator, session-102 close): flash the 1917 reference
> TabletOS and measure the same things there first** (memory read bandwidth,
> dependent-load latency, thread scaling, eMMC throughput/IOPS, and the live
> SGX clock) so the Linux numbers have a reference counterpart.  Then restore
> the r10 Linux image.  See §3.

## 0. Documents to follow (read these first)

* This repo: `docs/project/STATE.md`, `docs/project/SAFETY.md`,
  `docs/project/ROADMAP.md`, `docs/project/KNOWN-ISSUES.md` (traps 507–526),
  `docs/project/DECISIONS.md` §154–158, `docs/sessions/session-102.md` (full
  evidence), reports `docs/reports/300-gpu-ui-performance-gap-2026-12-16.md`
  and `301-memory-and-storage-speed-2026-12-16.md`, and `docs/reports/263`
  §4b (the first memory measurement).
* Reference-oracle background: report `207` (minimal 1917 oracle), report `208`
  (oracle register reads; `memdump3`/`memw32` live in `/accounts/devuser/bin`),
  report `118` §7.2 / `185` §1 / `223` (DPLL_PER reference values), report
  `106` (CM setup).
* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`, `OTA.md`,
  `DEVELOPMENT.md`; reference device folder
  `local/work/cheip-os/devices/samsung-jflte/`.
* Device hardware matrix: `devices/blackberry-playbook/device.json` + README
  "Hardware status".
* Kernel build: `docs/project/KERNEL-PORT.md`, `docs/project/DEVELOPMENT.md`
  §3–4; the kernel package `local/work/nura/pmaports/device/community/
  linux-blackberry-playbook/` (`run-build-linux.sh` in `local/work/build96/`).
  Our divergences from PORTING.md: no fastboot/pmbootstrap-flash (CRC
  chainloader + pre-OS `0xF7` flasher, `flash_method="none"`); the kernel is
  built by pmbootstrap and wrapped by `tools/build_kernel_image.py`.

## 1. Bench state at the session-102 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, 10 701 612 B = `0xA34B2C`); re-read from `/dev/mmcblk1` read-only: image @ raw `0x8100000`, trailer last-4 `d3 8c a2 25` @ raw `0x8B34B28` |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; `/root/modules-7.3.3-{r5,r8,r9}.bak`); `/usr/bin/cheip-shell` `d041e4cc…`; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` `a5d6753f…`; helper `76d08652…`; OTA-blocked hosts/apk/update.json; Waydroid Lineage 20 images + init |
| `BOOTCTR_FCTRY` | **`0x30`** read at this boot (`0x31` at the session's first boot; the operator rebooted host+tablet). Each boot decrements; `/init` tops up below `0x1e`; TabletOS's `startup.sh` writes `0x32`. Health check, not a budget |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | **Full, 100 %, 4.147 V** at the close |
| SGX/DRM | `pvrsrvkm` 1.17@4948957; **clock 192 MHz** (`dpll_per_ck` 192, `sgx_clk_mux` 192); `card0`/`renderD128` = omapdrm, `card1`/`renderD129` = pvrsrvkm |
| memory | `ddrphy_ck` 400 MHz, L3 200; reads ~0.16 GB/s, writes ~2 GB/s, latency ~280 ns, no thread scaling |
| storage | eMMC 8-bit HS 52 MHz: ~30 MB/s sequential read, ~870 random 4K IOPS |
| browser | Cheip Web closed; `~/.local/share/cheip-web/gpu` = `1` (operator toggled the GPU option; `0` = the CPU fallback was in force earlier) |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present; cfg `gralloc=default, egl=swiftshader`; no Android app verified |

**No restore is needed.**  Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img`
(`0x7D4912E9`) with `/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`);
r5 `imgpmb5` (`0x8A551A42`); quiet readback
`local/work/kernel-readback-quiet.img` (`0x5BBCD22E`); FemtoVG backups on hd3.

## 2. What session 102 established (do not re-derive)

* **SGX clock/OPP (report 300 §1).**  Linux `sgx_clk_mux` 192 MHz (DPLL_PER
  192, M7 ÷2) vs reference DPLL_PER 768 MHz, M7 ÷5 = 307.2 MHz (reports
  185/118/223).  The DT's 307.2 MHz `&sgx_module` rate is lost because
  `dpll_per` is shared with DSS (96 MHz); `pvrsrvkm` never sets an SGX rate
  (no `clk_set_rate`, no `sgxfreq` for omap4; `SYS_SGX_CLOCK_SPEED` is only a
  timing constant).  A 768 MHz DPLL_PER can serve DSS at M5=16 (96 MHz),
  `func_96m` at M2=8 and SGX at M7=5 (307.2), all within max-div 31; but
  reprogramming DPLL_PER live glitches the panel (reports 118/190).
* **GLES bench at 192 MHz (report 300 §2).**  `pvr-gles-bench.c`: femtovg-like
  400 paths 0.115 ms/path = 46.0 ms/frame; batched 400 quads 1.94 ms/frame
  (23.7×); fill 20 full-screen quads 13.4 ms; barrier 47.6 ms.  Per-draw/state
  is a DDK round trip, mostly CPU/driver; the 1.6× clock is not the whole gap.
* **Browser (report 300 §3, trap 519).**  `cheip-web` `gpu_wanted()` and the
  shell's `wl.rs render_node()` both use `/dev/dri/renderD128`; on the PlayBook
  that is omapdrm and the SGX is `renderD129`.  The GPU start fails, the
  self-fallback writes `gpu = 0`, and the CPU path forces cairo/no-GL/WebKit
  `HardwareAccelerationPolicy.NEVER`.  The operator confirms GPU mode is
  "way slower and not even work right" (consistent with the closed DDK's
  dmabuf/EGL limits, sessions 89/90, and the SGX540 whole-texture
  `glTexSubImage2D`, traps 507/509).  Profile: WebKit main thread 93 % (JS
  animated page), 96 % (CSS-only), 18 % (google idle); GTK 10–20 %, shell
  10–20 %; both cores 73–75 % busy.  Empty page ~0.
* **Tower (report 300 §4).**  The shell's built-in game (`games.rs`,
  `games.slint`, `apps.json`), drawn by Slint Skia Ganesh GLES2 on the SGX540.
  Not Waydroid, not SwiftShader.  Its ~15 fps is the Skia render/page-flip
  pacing: cap pref `frame_rate` (absent ⇒ panel 60 fixed; `fps` is the overlay
  toggle, trap 522); `skia.rs:183 wait_for_page_flip()` holds a frame to
  `ceil(render/16.6 ms)` vblanks (main render ~16–18.4 ms → ~30–32 fps;
  Tower's render >33 ms → ~15 fps).
* **Android (§3b, report 300 §5, trap 521).**  Container/session RUN and
  `/dev/binderfs/binder` works, but `sys.boot_completed` never becomes 1.
  The guest RenderEngine is `ANGLE (Google, Vulkan 1.2.0 (SwiftShader Device
  (LLVM 10.0.0)), SwiftShader driver-5.0.0)` and **SurfaceFlinger SIGSEGV-loops**
  (`SEGV_ACCERR`, `/vendor/lib/hw/vulkan.pastel.so
  sw::DrawCall::setupSolidTriangles+84`; logcat 1976 fatal lines;
  `init.svc.surfaceflinger=restarting`, `zygote=stopping`).  Guest props:
  `ro.hardware.egl=angle`, `ro.hardware.vulkan=pastel`,
  `ro.hardware.gralloc=default`, `gralloc.gbm.device=/dev/dri/renderD128`
  (omapdrm); `waydroid.cfg`/`waydroid.prop` say `ro.hardware.egl=swiftshader`
  (Waydroid maps SwiftShader to ANGLE over the pastel Vulkan).  Guest `libpsi`
  trigger write fails EINVAL (host PSI works).  Capture
  `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`.
  Attempts to switch the guest EGL to Mesa were silently rewritten by
  `cheip-helper android start` (it regenerates the props from the cfg/base
  prop), so changing the renderer needs the helper/base prop to agree; the
  container/session were stopped again and the cfg is back to the original
  state (backups `/root/waydroid*.pre102`, `/root/waydroid.cfg.lvp-test`).
* **Memory (report 301).**  Sequential reads from DRAM: **0.16 GB/s** for
  every load form (C, LDRD, NEON, `LDMIA`, 12 NEON quads); **~0.5 GB/s** with
  software prefetch (saturates by 128 B); **writes ~2 GB/s**; `memcpy`
  0.30 GB/s.  Dependent-load latency **280 ns at 64 MiB**, 204 ns at 4 MiB,
  L1 ~4 ns, L2 ~23–35 ns.  Threads pinned to both CPUs: **1/2/4 = 0.16/0.18/
  0.18 GB/s** → shared, serialised read path.  The x86 host runs the same code
  at 21 GB/s / 82 ns, so the probe is sound.  DDR is running (400 MHz
  LPDDR2-800; writes prove it).  `/dev/mem` reads RAM but refuses MMIO on r10
  (`STRICT_DEVMEM`/`IO_STRICT_DEVMEM`, trap 525); the A9 PMU opens but reads 0
  (trap 526).  No THP in the kernel (every 4 KiB page is a TLB entry).
* **Storage (report 301 §3, trap 524).**  eMMC `mmcblk1` (MCGAFA 59.4 GiB) at
  8-bit High-Speed 52 MHz: raw cold read **30 MB/s** (O_DIRECT 28–38 MB/s),
  O_DIRECT write **61.6 MB/s**, **random 4K reads ~870 IOPS (3.5 MB/s) at 1, 2
  and 4 threads** (no queue-depth gain).  The `mmc1: Card stuck being busy`
  WRITE stall + a lost async write still appear.

## 3. THE ONE JOB — the 1917 reference TabletOS measurements

**Operator direction (session-102 close):** when the unit next runs the
reference TabletOS, measure the memory/storage baseline and the SGX clock on
it first (DECISIONS §158), then restore the Linux image.

**Why.**  Linux reads DRAM at ~0.16 GB/s with ~280 ns latency while writes hit
~2 GB/s; the DDR configuration comes from the shared bootloader, so the
reference is expected to behave the same — but that is unproven.  This single
A/B answers whether the "RAM is broken" finding is platform-intrinsic or a
fixable memory-path misconfiguration.

**Steps.**

1. **Get to the reference:** flash the 1917 IFS at loader block `0x825` with
   the pre-OS `0xF7` loop (`local/work/flash825.sh <image>`; the sealed
   compressed `local/work/ifs1917-compressed.ifs`, or the minimal oracle from
   report 207), then boot.  Wait for the QNX door (`tools/QCL.py` to
   `169.254.0.1:9090`, or `PB_LINK=door tools/pbssh.sh`).  Keep the r10 image
   `local/work/build96/imgpmb10/kernel.img` ready to restore.
2. **Build the memory probe for QNX.**  `tools/bench/membw.c` is Linux/POSIX:
   add an `#ifdef __QNX__` for `sched_setaffinity` → `ThreadCtl(_NTO_TCTL_RUNMASK,
   …)` (or drop the pinning), skip the `/sys/.../cpufreq` read, and compile with
   the QNX toolchain (`local/toolchains/qnx660-master`,
   `arm-unknown-nto-qnx6.6.0eabi-gcc`; `. tools/env.sh` sets
   `QNX_HOST`/`QNX_TARGET`).  Keep the asm/NEON arms (same Cortex-A9).
3. **Run on the reference:** the memory table (read/ldrd/neon/8st/asm/12-quad
   at 16K…64M), the prefetch sweep, the thread scaling, the latency ladder,
   and `dd` for eMMC sequential/random (or a small QNX read loop for IOPS).
   Record everything.
4. **Read the SGX clock live:** `memdump3 4A00814C 4` (CM_CLKSEL_DPLL_PER),
   `memdump3 4A008164 4` (CM_DIV_M7_DPLL_PER), `memdump3 4A009220 4`
   (CM_SGX_SGX_CLKCTRL) with the `memdump3`/`memw32` in
   `/accounts/devuser/bin` (report 208).  Also `memdump3 4A00412C 4`
   (CM_CLKSEL_DPLL_CORE) and `4A004100`/`4A008100` (divider/mux) if the memory
   comparison needs the L3/DDR path.  This is a **read**, never a write.
5. **Optionally read the EMIF/DMM registers on the reference** (the reason
   for the flash): `memdump3 4C000008 0x40` (EMIF1 config/timings),
   `memdump3 4D000008 0x40` (EMIF2), `memdump3 4E000040 0x8` (DMM LISA maps).
   Compare with report 263 §4b's Linux values (`SDRAM_CONFIG 0x80001AB9`,
   `REFRESH 0x00000618`, `TIM1 0x10EB0662`, `PWR_MGMT 0`, `L3_CONFIG 0x070700FF`).
   Do not write them.
6. **Restore:** flash `local/work/build96/imgpmb10/kernel.img` at `0x825`,
   boot, and verify SSH + the media hashes in STATE.  Record the results in the
   session note and update report 301 / STATE / ROADMAP (7a-mem).

**What each result means.**
* Reference reads ~0.16 GB/s and ~280 ns too → the anomaly is a platform
  characteristic.  Close the "RAM is broken" question (record it in report
  301/STATE), and explain the reference's 60 fps by cache locality and the
  DISPC overlay composition rather than memory bandwidth.
* Reference reads several GB/s / much lower latency → the SoC memory-path
  configuration is a real difference.  Compare the EMIF/DMM/L3 registers read
  in step 5 with Linux's and pursue the difference (a boot-time EMIF/L3/DMM
  setting would be a real speed fix for everything).
* The SGX clock on the reference (`sgx_clk_mux`) is the missing live number for
  report 300 §1; record it.

## 4. Useful build / capture / bench notes

* Unit access: host `ip addr add 172.16.42.2/24 dev enp8s0f3u1i2` if missing;
  `ssh root@172.16.42.1`; the QNX door when on TabletOS:
  `PB_LINK=door tools/pbssh.sh 'cmd'` / `tools/QCL.py exec '…'`.
* Flashing: `local/work/flash825.sh <image>` (pre-OS `0xF7` loop; region 0 at
  loader block `0x825`) + `busybox reboot -f`; wait `FLASH_OK`/`COMPLETE
  0x40C0`; poll `lsusb` (`0fca:0001` ↔ `0fca:8010` ↔ `1d6b:0104`).  The way
  back to TabletOS is the sealed 1917 IFS; the way to Linux is imgpmb10.
* Memory probe: `. tools/env.sh; $MUSL_CC --sysroot=$PWD/local/work/build99/sysroot
  -mcpu=cortex-a9 -mfpu=neon-vfpv3 -mfloat-abi=hard -marm -O2 -pthread -o
  local/work/build102/membw tools/bench/membw.c`; push to `/tmp` on the unit;
  `taskset -c 0 /tmp/membw` (the thread-scaling arm lifts the mask itself and
  pins threads to CPU0/CPU1).  A QNX build needs the QNX toolchain (step 2).
* The PMU is unusable from userspace in r10 (trap 526); use timing probes.
* `/dev/mem` on r10: RAM reads work, MMIO returns `EFAULT` (trap 525) — the
  register reads must be done on the reference or from kernel code.
* Counter: `dmesg | grep pbrpmb` reads `BOOTCTR_FCTRY`; `/init` tops up below
  `0x1e`; no agent RPMB writes.
* Session-102 artefacts: reports 300/301; capture
  `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`;
  `tools/bench/membw.c`, `tools/bench/pmu.c`; host
  `local/work/build102/{pvr-gles-bench,membw,membw-host,pmu,pmutest}`.

## 5. What could not be verified

* **The reference memory/storage/SGX-clock baseline** — the one job above.
* **Android Store app install/launch end-to-end** — blocked before install:
  SurfaceFlinger SwiftShader Vulkan crash loop; the rendering route must be
  settled first.
* **Browser GPU path on this board** — the node wiring is wrong and the
  closed DDK's dmabuf/EGL limits apply; the browser stays CPU per DECISIONS
  §157.
* **Tower's exact frame time** — mechanism documented, not captured with the
  profiler on the game this session.
* **Carried open:** console intermittent SIGSEGV (trap 516); quiet-readback
  image hang; 60 fps Skia pacing; `cheip-shell` 0.6.42-r2 apk; QNX capture
  (buttons/accel/magnetometer); NM autoconnect; upstream gaps (`dtbs_check`,
  `site/devices.json`, `install.json`, WM8994 `ucm/`); eMMC WRITE-busy stall;
  `7a-cpu`, `7a-affinity`, `7a-usb`, `7a-gem`, `7a-dpms`.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 103 (absolute; Linux-era 97)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, docs/project/SAFETY.md,
docs/project/STATE.md, docs/sessions/session-102.md, traps 507-526,
DECISIONS 154-158, reports 300, 301 and 263 section 4b, and
devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack r10 kernel 7.3.3 #11-winchester (crc
0x25A28CD3) + cheip5 hd3; Linux, Skia OpenGL live (cheip-shell-exp9
d041e4cc); USER_NS + switch_root init; Store Linux installs; OTA hosts pin
narrowed; r10 modules installed (843); BOOTCTR_FCTRY 0x30 read at the last
boot; battery Full 100% 4.147V; wlan0 connected 192.168.0.232; SSH
172.16.42.1, ACM /dev/ttyACM0.  Session 102 explained the GPU/UI gap (report
300: SGX 192 MHz Linux vs 307.2 MHz reference; per-draw DDK round-trip;
Cheip Web CPU-bound with the GPU option keyed to renderD128=omapdrm instead
of renderD129; Tower is the shell's Slint/Skia game on the SGX, not
Waydroid/SwiftShader; Android fails to boot in SwiftShader Vulkan) and
measured core memory/storage (report 301: DRAM reads ~0.16 GB/s at ~280 ns
latency, shared and non-scaling; writes ~2 GB/s; eMMC 8-bit HS ~30 MB/s and
~870 random 4K IOPS).  No media/rootfs/kernel change in session 102.
Waydroid at the close: Session STOPPED, Vendor MAINLINE, android-soft
present.

THE ONE JOB (operator direction): flash the 1917 reference TabletOS
(oracle) and measure the same things there first, then restore the r10
Linux image:
 - the memory probe (tools/bench/membw.c; build a QNX variant with the QNX
   toolchain local/toolchains/qnx660-master) — read bandwidth, latency
   ladder, thread scaling;
 - eMMC sequential and random throughput (dd / a small QNX read loop);
 - the live SGX clock: memdump3 4A00814C 4 (DPLL_PER CLKSEL),
   4A008164 4 (M7 divider), 4A009220 4 (CM_SGX_SGX_CLKCTRL) using the
   memdump3/memw32 in /accounts/devuser/bin;
 - optionally the EMIF/DMM registers (4C000008, 4D000008, 4E000040) to
   compare with report 263 section 4b; READ only.
What each result means: if the reference also reads ~0.16 GB/s, the memory
anomaly is platform-intrinsic and the "RAM is broken" question closes; if
it reads GB/s, the SoC memory-path configuration is the fix target.  Then
restore imgpmb10 and verify SSH + the media hashes.

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0 after pkexec chmod 666; QNX door:
PB_LINK=door tools/pbssh.sh / tools/QCL.py.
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
