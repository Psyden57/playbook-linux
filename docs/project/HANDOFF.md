# Handoff — session 102 (absolute) → session 103

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 103 = Linux-era 97**, written at the
session-102 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 102, one line each:** the GPU/UI performance gap is explained
> (report 300): the SGX runs at **192 MHz** under Linux vs **307.2 MHz** on
> the 1917 reference (DPLL_PER 192 vs 768, M7 ÷2 vs ÷5; the DT's 307.2 MHz
> rate is lost because DPLL_PER is shared with DSS and `pvrsrvkm` never sets
> a rate); per-draw/state cost is still the closed DDK round trip
> (`pvr-gles-bench`: 400 paths 0.115 ms/path = 46.0 ms/frame; batched
> 1.94 ms/frame; fill 13.4 ms); **Cheip Web is CPU-bound and never gets GL**
> (its GPU option gates on `/dev/dri/renderD128` = omapdrm; the SGX is
> `renderD129`; the GPU start failed, `gpu` pref 0, CPU path forced; WebKit's
> single main thread 93–96 % on animated pages, 18 % on loaded google);
> **Tower is the shell's built-in Slint/Skia game on the SGX** (not
> Waydroid/SwiftShader; its ~15 fps is the Skia render/page-flip pacing);
> **Waydroid/Lineage 20 never reaches `sys.boot_completed`** — SurfaceFlinger
> SIGSEGV-loops in SwiftShader Vulkan (`vulkan.pastel.so
> sw::DrawCall::setupSolidTriangles`).  No media/rootfs/kernel change was
> made.

> **THE ONE JOB NEXT: unblock Android (§3b) and verify an Android Store app
> install/launch — the current blocker is the SurfaceFlinger SwiftShader
> Vulkan crash loop; if that needs a decision, the SGX clock experiment
> (§3c) is the tracked hardware-side follow-up.**

## 0. Documents to follow (read these first)

* This repo: `docs/project/STATE.md`, `docs/project/SAFETY.md`,
  `docs/project/ROADMAP.md`, `docs/project/KNOWN-ISSUES.md` (traps 519–522 and
  507–518), `docs/project/DECISIONS.md` §154–157, `docs/sessions/session-102.md`
  (full evidence), report `docs/reports/300-gpu-ui-performance-gap-2026-12-16.md`.
* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`,
  `OTA.md`, `DEVELOPMENT.md`; reference device folder
  `local/work/cheip-os/devices/samsung-jflte/`.
* Device hardware matrix: `devices/blackberry-playbook/device.json` + README
  "Hardware status".
* Kernel build: `docs/project/KERNEL-PORT.md`, `docs/project/DEVELOPMENT.md`
  §3–4; the kernel package in `local/work/nura/pmaports/device/community/
  linux-blackberry-playbook/` (`run-build-linux.sh` in `local/work/build96/`).
  Our divergences from PORTING.md: no fastboot/pmbootstrap-flash (CRC
  chainloader + pre-OS 0xF7 flasher, `flash_method="none"`); the kernel is
  built by pmbootstrap and wrapped by `tools/build_kernel_image.py`.

## 1. Bench state at the session-102 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip` stack; shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, 10 701 612 B = `0xA34B2C`); re-read from `/dev/mmcblk1` read-only this session: image @ raw `0x8100000`, trailer last-4 `d3 8c a2 25` @ raw `0x8B34B28` |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; `/root/modules-7.3.3-{r5,r8,r9}.bak`); `/usr/bin/cheip-shell` `d041e4cc…`; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` `a5d6753f…`; `/usr/libexec/cheip/cheip-helper` `76d08652…`; `/etc/hosts`/`/etc/apk/repositories`/`/etc/cheip/update.json` OTA-blocked; Waydroid Lineage 20 images + init |
| `BOOTCTR_FCTRY` | **`0x31`** read at this boot (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`; dmesg wrapped later in session 102 — no boot since). The previous boot of session 101 wrote `0x1d -> 0x32` PASS.  No reset loop |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | **Full, 100 %, 4.141 V** at the close (was Charging 93 % / 3.815 V at session start) |
| SGX | `pvrsrvkm` 1.17@4948957 (`/proc/pvr/version` `SGX_DDK sgxddk 1.17@4948957 (release) omap_sgx`, `SGX revision = 120`); **clock 192 MHz** (`dpll_per_ck` 192, `dpll_per_m7x2_ck` 192, `l3-gfx-clkctrl:0000:24` `sgx_clk_mux` 192); `renderD129` |
| DRM | `card0`/`renderD128` = **omapdrm**; `card1`/`renderD129` = **pvrsrvkm** (SGX) |
| browser | `~/.local/share/cheip-web/gpu` = **`0`** (CPU path: `GSK_RENDERER=cairo`, `GDK_DISABLE=gl,vulkan`, WebKit `HardwareAccelerationPolicy.NEVER`); operator's browser closed at the close; test pages/scripts in unit `/tmp` (`bench-{page,static,css,empty}.html`, `prof.py`, `sample.py`, `pvr-gles-bench`, `waydroid-session.out`) |
| shell shell settings | `shell.env` = Skia (`linuxkms-skia-opengl`, `MESA_LOADER_DRIVER_OVERRIDE=pvr`, `CHEIP_RENDERER=gpu`, `CHEIP_GL_PROF=1`, `CHEIP_SKIA_FRAME_PROF=1`, `CHEIP_SKIA_GLYPH_KB=256`, `CHEIP_SKIA_NO_SMALL_PATHS=1`); shell data.json prefs `fps=0` is **only the show-FPS overlay**; the cap pref is `frame_rate` (absent ⇒ panel 60 fixed, shell log `fps: fixed 60 (panel 60 Hz)`) |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present (mtime Dec 15 14:31); cfg `gralloc=default, egl=swiftshader`; **no Android app verified**; images from session 100 remain |

**No restore is needed.**  The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8/kernel.img` (`0xC124A125`); r5
`imgpmb5/kernel.img` (`0x8A551A42`); quiet readback
`local/work/kernel-readback-quiet.img` (`0x5BBCD22E`); FemtoVG backups above.
Host: `local/work/build102/pvr-gles-bench` (musl build of
`tools/bench/gpu/pvr-gles-bench.c` using the build99 sysroot).

## 2. What session 102 established (do not re-derive)

* **SGX clock/OPP (report 300 §1).**  Linux live `clk_summary`: `dpll_per_ck`
  192 MHz, `dpll_per_x2_ck` 384, `dpll_per_m7x2_ck` 192, `sgx_clk_mux`
  (`l3-gfx-clkctrl:0000:24`) 192, module fck 192; DSS fck
  (`dpll_per_m5x2_ck`) 96 MHz; `func_96m_fclk` 96 MHz.  Reference 2.1.0.1917:
  DPLL_PER CLKSEL `0x2801` (768 MHz, x2 1536), M7 `0x25` (÷5 = **307.2 MHz**),
  `CM_SGX_SGX_CLKCTRL 0x01000002` bit 24 selects `dpll_per_m7x2` (reports
  185/118/223).  The DT `assigned-clock-rates = 307200000` on `&sgx_module`
  (`omap443x.dtsi`) is lost because `dpll_per` is shared with DSS; the closed
  `pvrsrvkm` never sets a rate (no `clk_set_rate`; `CONFIG_OMAP_SGX_FREQ`
  absent; `SYS_OMAP_HAS_DVFS_FRAMEWORK` is OMAP5/SGX544 only; the shipped
  `pvrsrvkm_omap4_sgx540_120.ko` has no `sgxfreq`; `SYS_SGX_CLOCK_SPEED =
  200000000` is a timing constant).  A 768 MHz DPLL_PER can satisfy DSS at
  M5=16 (96 MHz), `func_96m` at M2=8 (192 → 96) and SGX at M7=5 (307.2), all
  within max-div 31; **reprogramming DPLL_PER live glitches the panel**
  (reports 118/190) — do it only as a one-variable boot image.
* **GLES bench at 192 MHz (`pvr-gles-bench.c`, report 300 §2).**  Surfaceless
  EGL, `MESA_LOADER_DRIVER_OVERRIDE=pvr`, `GL_RENDERER: PowerVR SGX 540`,
  `GLES 2.0 build 1.17@4948957`: femtovg-like 400 antialiased paths ×8 =
  368.3 ms → **0.115 ms/path, 46.0 ms/frame**; batched same 400 quads ×8 =
  15.5 ms → **1.94 ms/frame** (23.7×); fill 20 full-screen quads (12.3 Mpix)
  13.4 ms; control one 12.3 Mpix indexed draw + `glFinish` 46.9 ms (+ readback
  22.4 ms = 69.4 ms); `gpu_sync()` barrier 47.6 ms.  `many`/`batch`/`kick`
  printed 0.0 (barrier subtraction clamps — ignore).  Per-draw/state is a DDK
  round-trip, mostly CPU/driver; the clock is not the whole gap.
* **Cheip Web: CPU-bound; GPU option mis-wired (`report 300 §3`, trap 519).**
  `cheip-web` `gpu_wanted()` requires `/dev/dri/renderD128` exists and
  `CHEIP_WL_GPU=1`; the shell's `wl.rs render_node()` hardcodes
  `/dev/dri/renderD128` for linux-dmabuf v4 feedback.  On the PlayBook
  `renderD128` is **omapdrm**, the SGX is **`renderD129`**.  The GPU start
  failed, the self-fallback wrote `~/.local/share/cheip-web/gpu = 0`, and the
  CPU path forces cairo/no-GL/WebKit `HardwareAccelerationPolicy.NEVER`.  The
  operator confirms the GPU option is "way slower and not even work right"
  (consistent with session 89/90's closed-DDK dmabuf/EGL limits and the
  SGX540 whole-texture `glTexSubImage2D` cost, traps 507/509).
  Profile (shell-launched instance, 12 s samples, % of one core):
  local animated 260-card JS page → WebKit 93.0 % (one thread 92.8), GTK 19.2
  %, shell 18.0 %, cores 72.9/75.2 % busy; CSS-only animation → WebKit 96.1 %,
  GTK 9.6 %, shell 7.5 %, cores 66.8/59.7 %; static 260-card page first 12 s →
  WebKit 27.8 %, GTK 21.7 %, shell 21.2 %, settles to ~0 after (>12 s CPU
  raster); empty page → ~0/0.1/2.8 %, cores 6.8/5.0 %; google.com load →
  WebKit 74.1 %, Network 17.5 %, GTK 12.0 %, shell 10.1 %, cores 83.8/50.6 %,
  steady → WebKit 18.6 %, GTK 17.9 %, shell 14.7 %, Network 3.7 %, cores
  33.8/32.0 %.  Browser has **no GL**; the shell's Skia GL only composites.
* **Tower is the shell's built-in Slint/Skia game on the SGX (report 300 §4).**
  `shell/src/games.rs` (`Tower`), `ui/games.slint` (`TowerApp`/`TowerPiece`),
  `apps.json` `"tower"`; rendered by `SLINT_BACKEND=linuxkms-skia-opengl`,
  `CHEIP_RENDERER=gpu` → Slint Skia Ganesh GLES2 → SGX540.  Not Waydroid, not
  SwiftShader.  `ctl_games.rs` ticks it at 16 ms; partial rendering off.  Its
  ~15 fps is the shell's Skia render/page-flip pacing: the cap pref is
  `frame_rate` (absent ⇒ panel 60 fixed); `FramePacer::defer` min 8.3 ms;
  `skia.rs:183 wait_for_page_flip()` holds a frame to `ceil(render/16.6 ms)`
  vblanks (main render ~16–18.4 ms → 2 vblanks → ~30–32 fps; Tower's render
  ~>33 ms → ~15 fps).  The `data.json` `"fps":"0"` is only the show-FPS
  overlay toggle (trap 522).
* **Waydroid §3b blocked (report 300 §5, trap 521, capture
  `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`).**
  Started via `/usr/libexec/cheip/cheip-helper android start` +
  `waydroid session start` as `playbook`: Session RUNNING / Container RUNNING,
  `/dev/binderfs/binder` (chmod 666), both `renderD128`/`renderD129` exposed.
  **`sys.boot_completed` never 1** (>10 min).  Guest RenderEngine is
  `ANGLE (Google, Vulkan 1.2.0 (SwiftShader Device (LLVM 10.0.0)), SwiftShader
  driver-5.0.0)`; **SurfaceFlinger SIGSEGV-loops** (`signal 0 (SIGSEGV), code 2
  (SEGV_ACCERR)`, `/vendor/lib/hw/vulkan.pastel.so
  sw::DrawCall::setupSolidTriangles+84`; logcat 1976 fatal lines;
  `init.svc.surfaceflinger=restarting`, `zygote=stopping`).  Guest props:
  `ro.hardware.egl=angle`, `ro.hardware.vulkan=pastel`,
  `ro.hardware.gralloc=default`, `gralloc.gbm.device=/dev/dri/renderD128`
  (omapdrm), while `waydroid.cfg`/`waydroid.prop` say `ro.hardware.egl =
  swiftshader` (Waydroid maps SwiftShader → ANGLE over pastel Vulkan).
  Guest `libpsi` trigger write fails EINVAL; host PSI works.  Container and
  session stopped again; **no Android app installed or launched**.
  The guest EGL libs: `/vendor/lib/egl/{libEGL_angle.so, libEGL_mesa.so,
  libGLESv2_angle.so, libGLESv2_mesa.so}`; `vulkan.pastel.so` (SwiftShader),
  `vulkan.freedreno/panfrost/lvp/broadcom.so`; `gralloc.default.so`,
  `gralloc.gbm.so`, `gralloc.minigbm_gbm_mesa.so`.
* **No media/rootfs/kernel change in session 102**; region 0/1 and hd3
  unchanged.

## 3. THE ONE JOB — unblock Android (§3b): find a rendering route that boots, then verify a Store app

**Start state.** `waydroid status`: Session STOPPED, Vendor MAINLINE;
`waydroid-container` service stopped; `/var/lib/cheip/android-soft` present
(so the helper sets `gralloc=default, egl=swiftshader`); Lineage 20 images
(`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B) and
`waydroid.cfg` with the session-100 low-RAM/PSI/LMK properties; kernel r10
has binder IPC+fs, PSI, cgroup pids/cpusets, veth, FUSE, checksum.

**Why it fails (measured, §2).**  The container/binder layer is fine; the guest
reaches SurfaceFlinger but the software GL/Vulkan renderer (ANGLE + SwiftShader
Vulkan `pastel`) SIGSEGVs in `sw::DrawCall::setupSolidTriangles`; SurfaceFlinger
restarts forever and `sys.boot_completed` never becomes 1.  The closed SGX DDK
cannot serve Android's gralloc/EGL in-guest (the dmabuf/EGL export limits of
session 89/90 apply; `ro.hardware.egl=mesa`/`gralloc=gbm` would need gbm/pvr
in the guest, and `gralloc.gbm.device` is `renderD128` = omapdrm).  SwiftShader
is therefore the plausible route and must be made to work, or a different
image/backend used.

**Steps (one variable at a time; record outputs):**

1. Read the exact guest config: `waydroid.cfg` / `waydroid.prop`, guest
   `getprop` (`ro.hardware.egl/vulkan/gralloc`, `gralloc.gbm.device`), and
   identify where `ro.hardware.egl=angle` / `ro.hardware.vulkan=pastel` are
   set (the image/vendor/waydroid init, not the cfg's `swiftshader` string).
2. Try to find a bootable rendering configuration.  Candidate one-variable
   tests (each: edit cfg, `waydroid upgrade --offline` if needed, restart
   container/session, watch `lxc-attach ... getprop sys.boot_completed` and
   `logcat` for SurfaceFlinger):
   * an older Waydroid/Lineage image (e.g. the already-known 17.1 image or a
     different ARM image whose EGL/Vulkan stack does not crash),
   * the image's other EGL/Vulkan paths if present (`libEGL_mesa.so` with
     `ro.hardware.egl=mesa`, or a pure-GLES SwiftShader if the image has one;
     check what `libEGL_angle` vs `libEGL_mesa` need on this guest),
   * if a SwiftShader crash trigger is identified (e.g. RenderEngine solid
     triangle path; SurfaceFlinger properties such as `debug.sf.*` /
     `ro.sf.*`; disable RenderEngine/hwui?), test it as a property change.
   Record which values were changed and the before/after logcat.
3. When `sys.boot_completed=1` and `waydroid status` shows RUNNING + IP:
   confirm `waydroid shell getprop ro.hardware.egl/gralloc`, then install a
   simple app (Store Android tab, or `waydroid app install <apk>`; the
   operator's pending NewPipe is the example).  Record install result,
   `waydroid app list`, any binder/LXC errors, the guest stays running.
4. Launch the app (Store Android tab/launcher): verify it renders on the
   panel, input/IME works, and network reaches the outside.  Capture
   logcat/`waydroid.log`/dmesg (`binder cannot find target node`, surface/EGL
   errors, low-memory kills).  If it launches but the panel is blank, check the
   EGL/gralloc props, `/dev/dri` nodes, and whether it is SwiftShader.
5. Record final `waydroid status`, `BOOTCTR_FCTRY` (from dmesg at boot; note
   dmesg wraps), and any Waydroid state in STATE/HANDOFF.  Stop the
   container/session when done (do not leave a crash-loop burning CPU).

**What each failure means:** binder/container errors → `/dev/binder` →
`/dev/binderfs/binder`, `lsmod`, dmesg binder lines, `waydroid.log`; install
failure → hd3 space and the guest log; blank panel → EGL/gralloc props,
`/dev/dri`, SwiftShader selection; no network → veth/bridge/NAT and the guest
interface; missing IME → the guest input service.  The goal closes
`ROADMAP 7a-waydroid` when a Store Android app installs and opens reliably
(network and IME included).

## 3b. After Android — the SGX clock experiment (tracked hardware-side follow-up)

**Question.**  Linux runs the SGX at **192 MHz** (DPLL_PER 192 MHz, M7 ÷2) vs
the reference's **307.2 MHz** (DPLL_PER 768 MHz, M7 ÷5).  Can a one-variable
boot image run DPLL_PER at 768 MHz with the display at 96 MHz and the SGX at
307.2 MHz, and does `pvr-gles-bench` improve?

**Exact inputs.**  DT/clock change in `omap4-winchester.dts` (or the
`&sgx_module`/`dss` assigned-clock requests): DPLL_PER rate 307 200 000 on
`dpll_per_m7x2_ck` (→ 768 MHz DPLL, x2 1536), DSS `dpll_per_m5x2_ck` =
96 MHz (div 16), `dpll_per_m2x2_ck` = 192 MHz (→ `func_96m` 96), M7 = 5 →
307.2 MHz `sgx_clk_mux`.  Build with pmbootstrap r11 (modules must match;
`run-build-linux.sh`), wrap with `tools/build_kernel_image.py`, install the
r11 module tree, flash region 0 at `0x825` (fallback image r10 ready).

**Safety / risk.**  Reprogramming DPLL_PER live glitches the panel (reports
118/190); this is a boot-image-only experiment.  If the panel does not come
up, fall back to r10 (`0x25A28CD3`).  Do not write RPMB/NVRAM/MCT; no sync on
the eMMC.  **One variable per boot.**

**What each result means.**  If `clk_summary` shows `sgx_clk_mux` 307.2 MHz
with the panel and DSS 96 MHz alive and `pvr-gles-bench` improves fill-bound
work, keep it; if per-path (0.115 ms) is unchanged, the DDK round-trip wall
stands and the clock is not the UI/browser blocker (which report 300 already
shows is CPU-side).  If the panel fails, the shared-DPLL approach is out —
record the failure and restore r10.  A reference-side QNX GLES A/B (the same
`pvr-gles-bench.c` built with the QNX toolchain on the minimal 1917 oracle,
report 207) is still not run; it would settle the DDK-vs-hardware per-draw
question.

## 4. Useful build / capture / bench notes

* Unit access: host `ip addr add 172.16.42.2/24 dev enp8s0f3u1i2` if missing;
  `ssh root@172.16.42.1`; ACM `/dev/ttyACM0` after `pkexec chmod 666
  /dev/ttyACM0` (no QNX door on Linux).
* Flashing (pre-OS `0xF7` loop; region 0 at loader block `0x825`):
  `local/work/flash825.sh <image>` (or `tools/bbusb.py flash --component
  <image> --dest-block 0x825 --from-bootrom --password 0000 --apply`) and
  `busybox reboot -f`; wait for `FLASH_OK`/`COMPLETE 0x40C0`; poll `lsusb`
  (`0fca:0001` bootrom ↔ `0fca:8010` initramfs gadget ↔ `1d6b:0104` Cheip
  gadget) and SSH.  `local/work/flash825.sh` retries up to 12 attempts.
* Kernel rebuild (pmbootstrap path): edit tracked source, rebuild the affected
  initramfs binary if needed, repack `initramfs-root.tar.xz`, copy config,
  bump `pkgrel` and `sha512sums` in the pmaports `APKBUILD`, run
  `pkexec local/work/build96/run-build-linux.sh`, extract the rN apk for
  `boot/vmlinuz` + `boot/dtbs/ti/omap/omap4-winchester.dtb` +
  `lib/modules/7.3.3`, wrap with `ZIMAGE=... DTB=... OUTDIR=local/work/build96/imgpmbN
  python3 tools/build_kernel_image.py`, install modules with a compressed
  stream and flash (see session-101 handoff / DEVELOPMENT §4).
* Counter: `dmesg | grep pbrpmb` reads `BOOTCTR_FCTRY`; `/init` tops up
  automatically when `< 0x1e`; no agent RPMB writes.  Each boot decrements by
  one; dmesg wraps — record it at session start.
* GPU bench: `tools/bench/gpu/pvr-gles-bench.c` built with `. tools/env.sh;
  $MUSL_CC --sysroot=$PWD/local/work/build99/sysroot -O2 -o
  local/work/build102/pvr-gles-bench tools/bench/gpu/pvr-gles-bench.c -lEGL
  -lGLESv2 -lm`; push to unit `/tmp`, run `MESA_LOADER_DRIVER_OVERRIDE=pvr
  timeout 180 /tmp/pvr-gles-bench`.  Do not trust `glFinish` alone; use
  `gpu_sync()` and beware the barrier-subtraction clamp.
* Browser profile: launch Cheip Web **from the shell UI** (not manually — the
  shell only shows windows it opens; manual `cheip-web` gives `wayland:
  browser closed at start`).  Profile pages/scripts are in the unit `/tmp`
  (`bench-*.html`, `prof.py`, `sample.py`); sample `/proc/<pid>/stat`,
  `/proc/stat`, and `/var/log/cheip-shell.log` (`skia-frame`/`skia-prof`).
* Ring/readback tools unchanged (session-101 handoff §4).
* Session-102 artefacts: report 300; capture
  `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`;
  host `local/work/build102/pvr-gles-bench`; unit `/tmp` files above.

## 5. What could not be verified

* **Android Store app install/launch end-to-end** — blocked before install:
  SurfaceFlinger SwiftShader Vulkan crash loop; settle with §3.
* **Reference QNX GLES per-draw cost / same-workload A/B** — not run (unit on
  Linux; the 1917 oracle needs its region-0 flash).
* **SGX clock/OPP fix (DPLL_PER 768 MHz)** — not attempted (boot-image
  experiment; risk to the panel); settle with §3b.
* **Browser GPU path on this board** — not re-tested (node wiring is wrong,
  and the closed DDK's dmabuf/EGL limits apply); the browser stays CPU per
  DECISIONS §157.
* **Tower's exact frame time** — not captured with the operator on the game
  this session; settle by playing it with the shell profiler on
  (`CHEIP_SKIA_FRAME_PROF=1`) and reading `skia-frame`/`skia-prof`.
* **Carried open:** console intermittent SIGSEGV (trap 516); quiet-readback
  image's occasional hang; 60 fps Skia pacing; `cheip-shell` 0.6.42-r2 apk;
  QNX capture (buttons/accel/magnetometer); NM autoconnect; upstream gaps
  (`dtbs_check`, `site/devices.json`, `install.json`, WM8994 `ucm/`); eMMC
  WRITE-busy stall; `7a-cpu`, `7a-affinity`, `7a-usb`, `7a-gem`, `7a-dpms`,
  `7a-mem`.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 103 (absolute; Linux-era 97)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, docs/project/SAFETY.md,
docs/project/STATE.md, docs/sessions/session-102.md, traps 507-522,
DECISIONS 154-157, report 300, and
devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack r10 kernel 7.3.3 #11-winchester (crc
0x25A28CD3) + cheip5 hd3; Linux, Skia OpenGL live (cheip-shell-exp9
d041e4cc); USER_NS + switch_root init; Store Linux installs; OTA hosts pin
narrowed; r10 modules installed (843); BOOTCTR_FCTRY 0x31 read at boot;
battery Full 100% 4.141V; wlan0 connected 192.168.0.232; SSH 172.16.42.1,
ACM /dev/ttyACM0.  Session 102 explained the GPU/UI performance gap (report
300): SGX at 192 MHz Linux vs 307.2 MHz reference (DPLL_PER 192 vs 768, M7
div2 vs div5; DT 307.2 rate lost because dpll_per is shared with DSS;
pvrsrvkm never sets a rate); per-draw/state is a DDK round-trip (400 paths
0.115 ms/path = 46.0 ms/frame; batched 1.94 ms/frame; fill 13.4 ms); Cheip
Web is CPU-bound and never gets GL (GPU option gates on renderD128 =
omapdrm; SGX is renderD129; gpu pref 0; CPU path forced; WebKit main thread
93-96% animated, 18% google idle); Tower is the shell's built-in Slint/Skia
game on the SGX (not Waydroid/SwiftShader), ~15 fps = shell Skia
render/page-flip pacing; shell cap pref is frame_rate (absent = panel 60
fixed), "fps" pref is only the overlay.  Android (§3b) does NOT boot:
Session/Container RUN and binder works, but sys.boot_completed never 1;
SurfaceFlinger SIGSEGV-loops in SwiftShader Vulkan (vulkan.pastel.so
sw::DrawCall::setupSolidTriangles); no Android app verified.  Waydroid at
the close: Session STOPPED, Vendor MAINLINE, /var/lib/cheip/android-soft
present.  No media/rootfs/kernel change in session 102.

THE ONE JOB: unblock Android (§3b) — find a rendering route that boots
(SwiftShader ANGLE/Vulkan crashes SurfaceFlinger; the closed SGX DDK cannot
serve Android gralloc/EGL per sessions 89/90), then verify an Android Store
app installs/launches (network + IME).  Then the tracked follow-up (§3b in
HANDOFF): the SGX clock experiment in a one-variable boot image (DPLL_PER
768 MHz, DSS M5=16 -> 96 MHz, M2=8 -> 192, M7=5 -> 307.2 MHz SGX; DPLL_PER
writes can glitch the panel; fallback r10).

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0 after pkexec chmod 666.
SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot; no
sync on the eMMC; never run the monitor SMC (/dev/pbseal, /dev/pbunseal,
pbrpmb) on CPU 1 — it hangs the unit.

DO NOT: deploy SLINT_SKIA_NO_FLUSH (black panel); re-enable
SLINT_SKIA_FORCE_PARTIAL or SLINT_SKIA_TILE_BANDS (regress shade); stop
tinydm-equivalents/shell without asking; unbind pvrsrvkm live; use /tmp
for build trees; judge Wi-Fi in seconds; write WDT2 from the chainloader;
flip the browser GPU pref until the render-node wiring is fixed (DECISIONS
157); change DPLL_PER on the live unit.

WRAP-UP: operator decides stop; record bench state from media, write
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS,
verify tools/docs_audit.py + tools/tests/test_offline.py, commit
privately and publish snapshot (REPO-MANAGEMENT.md).

Read the document files in full.
```
