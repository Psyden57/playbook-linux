# Session 102 (absolute) — GPU/UI performance gap measured: SGX 192 vs 307.2 MHz, browser CPU-bound (GPU option mis-wired to renderD128), Tower is the shell's Skia game; Waydroid fails to boot in SwiftShader Vulkan

> Numbering: absolute 102 = Linux-era 96 (see `NUMBERING.md`).

Date: 2026-12-16
Unit state at the end: **Linux** clean stack, unchanged media — region 0 r10
`7.3.3 #11-winchester SMP` (crc **`0x25A28CD3`**, image sha256
`7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, 10 701 612 B);
region 1 sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`**
(64 MiB @ raw `0x29000000`, both read from `/dev/mmcblk1` read-only this
session); `cheip5` hd3 rootfs (shell Skia `exp9` md5 `d041e4cc…`, shell.env
`91f75079…`, cheip-web `a5d6753f…`, helper `76d08652…`, 843 modules);
`BOOTCTR_FCTRY` **`0x30`** at the close (read at boot; `0x31` at the session's
first boot, then the operator rebooted host+tablet and this boot read `0x30`;
each boot decrements, the Linux `/init` tops up below `0x1e`); wlan0
`192.168.0.232/24`; battery Full 100 % 4.147 V at the close; SSH
`172.16.42.1`.  Waydroid at the close: **Session STOPPED**, Vendor MAINLINE,
`/var/lib/cheip/android-soft` present.  The browser `gpu` pref was `1` at the
close (the operator had toggled the GPU option; it had been `0`, the CPU
fallback, earlier).  No restore is required; **no media write**.

## Goal of this session

HANDOFF §3: explain the Linux GPU/UI performance gap — measure the SGX
clock/OPP Linux vs the 1917 reference, run the same GLES workload on both if
possible, profile Cheip Web (CPU vs GPU), and check whether the 2D game "Tower"
is on the GPU or SwiftShader.  Then HANDOFF §3b (Android Store verification)
after the GPU question.  The operator then asked to investigate core things
(RAM and storage speeds) because an earlier session had found the RAM slower
than it should be; that became the session's second phase (report 301).  The
operator stopped at the close; no code/rootfs/kernel/image change was made.

## Confirmed (measured, read in a file, or seen on the bench)

* **SGX clock under Linux = 192 MHz, reference = 307.2 MHz.**  Live
  `/sys/kernel/debug/clk/clk_summary`: `dpll_per_ck` 192 000 000,
  `dpll_per_x2_ck` 384 000 000, `dpll_per_m7x2_ck` 192 000 000,
  `l3-gfx-clkctrl:0000:24` (`sgx_clk_mux`) 192 000 000,
  `l3-gfx-clkctrl:0000:0` (5600fe00.target-module fck) 192 000 000;
  `dpll_per_m5x2_ck` (DSS fck) 96 000 000; `func_96m_fclk` 96 000 000.
  Reference 2.1.0.1917: DPLL_PER `CLKSEL = 0x2801` (768 MHz, x2 1536),
  `CM_DIV_M7_DPLL_PER = 0x25` (÷5 → 307.2 MHz), `CM_SGX_SGX_CLKCTRL = 0x01000002`
  (bit 24 selects `dpll_per_m7x2`).  (`clk_summary` live; register values
  reports 185 §1, 118 §7.2, 223 §3, 106; report 300 §1.)
* **The vendor `pvrsrvkm` never sets the SGX rate.**  No `clk_set_rate` in the
  OMAP system code; `CONFIG_OMAP_SGX_FREQ` is absent and
  `SYS_OMAP_HAS_DVFS_FRAMEWORK` is OMAP5/SGX544-only in the Makefile; the
  shipped `pvrsrvkm_omap4_sgx540_120.ko` has no `sgxfreq` strings
  (`/lib/modules/7.3.3/...`; source in
  `local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`).
  `SYS_SGX_CLOCK_SPEED = 200000000` (`sysconfig-am4.h`) is a timing constant,
  not the clock.  The DT asks 307.2 MHz (`omap443x.dtsi` `&sgx_module`
  assigned-clock-rates) but `dpll_per` is shared with DSS; the clock framework
  settled DPLL_PER at 192 MHz.  (Report 300 §1.)
* **`/proc/pvr` exists and shows the DDK:** `version` = `SGX_DDK sgxddk
  1.17@4948957 (release) omap_sgx`, `SGX revision = 120`; `nodes` and `queue`
  are readable.  The shipped driver `pvrsrvkm_omap4_sgx540_120` binds
  `56000000.gpu` (minor 1, `renderD129`), the reference DDK is the same
  1.17@4948957.  (`/proc/pvr/*`; `dmesg` `PVR_K: UM DDK-(4948957) and KM
  DDK-(4948957) match. [ OK ]`.)
* **GLES workload at 192 MHz** (`tools/bench/gpu/pvr-gles-bench.c`, built with
  the musl toolchain + build99 sysroot; `GL_RENDERER: PowerVR SGX 540`,
  `OpenGL ES 2.0 build 1.17@4948957`, `MESA_LOADER_DRIVER_OVERRIDE=pvr`,
  surfaceless): femtovg-like 400 antialiased paths × 8 = **368.3 ms**
  (**0.115 ms/path**, **46.0 ms/frame**); batched same 400 quads × 8 =
  **15.5 ms** (**1.94 ms/frame**, 23.7× cheaper); fill 20 full-screen quads
  (12.3 Mpix) 13.4 ms; control one 12.3 Mpix indexed draw + `glFinish` 46.9 ms
  (+ readback 22.4 ms = 69.4 ms); `gpu_sync()` barrier 47.6 ms.  The
  `many`/`batch`/`kick` arms printed 0.0 ms (barrier subtraction clamps) —
  not usable; compare with session-95's 0.133 ms/path and 5.1 ms batched.
  (Report 300 §2; `local/work/build102/pvr-gles-bench`.)
* **Cheip Web's GPU option is mis-wired on the PlayBook.**  Live:
  `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = **pvrsrvkm**.
  `cheip-web` `gpu_wanted()` gates on `/dev/dri/renderD128` existing (true) and
  `CHEIP_WL_GPU=1`; the shell's `wl.rs render_node()` hardcodes
  `/dev/dri/renderD128` for linux-dmabuf v4 feedback.  After a failed GPU
  start, `~/.local/share/cheip-web/gpu` was `0` (the self-fallback); the CPU
  path sets `GSK_RENDERER=cairo`, `GDK_DISABLE=gl,vulkan`, WebKit
  `HardwareAccelerationPolicy.NEVER`.  The operator observed that the GPU
  option is "way slower and not even work right" (operator, this session).
  (Source: `local/work/cheip-os/system/cheip-web/cheip-web`,
  `shell/src/wl.rs`, `shell/src/ctl_wl.rs`; `/sys/class/drm/*/device/driver`,
  `/dev/dri/by-path/`; report 300 §3.)
* **Browser profile (shell-launched instance, CPU path), 12 s samples, % of
  one core (`/proc/<pid>/stat`, `/proc/stat`, HZ 100):**
  * local animated 260-card JS page: WebKitWebProcess **93.0 %** (main thread
    92.8 %), cheip-web/GTK 19.2 % (main 18.8 %), shell 18.0 %; cpu0/cpu1
    72.9/75.2 % busy.
  * CSS-only animation (same DOM, no JS): WebKit **96.1 %** (main 95 %),
    cheip-web 9.6 %, shell 7.5 %; cores 66.8/59.7 %.
  * static 260-card page, first 12 s after load: WebKit 27.8 %, GTK 21.7 %,
    shell 21.2 %; settles to ~0 ~12 s later (i.e. CPU raster takes >12 s).
  * empty page: WebKit ~0, GTK 0.1 %, shell 2.8 %, cores 6.8/5.0 % busy.
  * google.com: title at 4.3 s while still loading; during load WebKit 74.1 %
    (new web process), Network 17.5 %, GTK 12.0 %, shell 10.1 %, cores
    83.8/50.6 %; steady after load WebKit 18.6 % (main 17 %), GTK 17.9 %
    (main 16 %), shell 14.7 %, Network 3.7 %, cores 33.8/32.0 %.
  (Report 300 §3; operator opened the browser at the session's request; the
  profile pages and scripts are in the unit's `/tmp`.)
* **Tower is the shell's built-in game, rendered on the GPU.**  `shell/src/games.rs`
  (`Tower`), `shell/ui/games.slint` (`TowerApp`/`TowerPiece`), `apps.json`
  `"tower"`; the shell's `SLINT_BACKEND=linuxkms-skia-opengl`,
  `CHEIP_RENDERER=gpu` draws it through Slint Skia Ganesh GLES2 on the
  SGX540.  It is **not** Waydroid and **not** SwiftShader.  (`ctl_games.rs`
  ticks it at 16 ms and updates `tower_cur`; partial rendering off.)
  (Report 300 §4.)
* **Frame pacing:** the shell's cap is the panel 60 fixed (`frame_rate` pref
  absent; shell log `fps: fixed 60 (panel 60 Hz)`; the `data.json`
  `"fps":"0"` is the *show-FPS overlay* pref, not the cap).  `FramePacer::defer`
  minimum at 60 is 16.6 − 8.3 = 8.3 ms; `skia.rs:183` calls
  `wait_for_page_flip()` before presenting.  A frame is held to
  `ceil(render/16.6 ms)` vblanks; main render ~16–18.4 ms just over 16.6 →
  2 vblanks → ~30–32 fps.  Tower's ~15 fps is the same pipeline with a render
  ~>33 ms (16 ms tick does not bound the rate).  (`display.rs`,
  `renderer/skia.rs`, `drmoutput.rs`, `ctl_wl.rs`; trap 510.)
* **Waydroid** (HANDOFF §3b) was started via
  `/usr/libexec/cheip/cheip-helper android start` + `waydroid session start`
  as `playbook`: Session RUNNING, Container RUNNING, `/dev/binderfs/binder`
  mounted and `/dev/binder` symlink (chmod 666), `/dev/dri/renderD128` and
  `renderD129` exposed.  **`sys.boot_completed` never became 1** (>10 min;
  Guest IP UNKNOWN).  Guest RenderEngine: `ANGLE (Google, Vulkan 1.2.0
  (SwiftShader Device (LLVM 10.0.0)), SwiftShader driver-5.0.0)`.  SurfaceFlinger
  loops with `signal 0 (SIGSEGV), code 2 (SEGV_ACCERR), fault addr --------`
  in `/vendor/lib/hw/vulkan.pastel.so` (`sw::DrawCall::setupSolidTriangles+84`);
  logcat has **1976** lines matching `F DEBUG|Fatal signal`;
  `init.svc.surfaceflinger=restarting`, `zygote=stopping`.  Guest props:
  `ro.hardware.egl=angle`, `ro.hardware.vulkan=pastel`,
  `ro.hardware.gralloc=default`, `gralloc.gbm.device=/dev/dri/renderD128`
  (omapdrm), while `waydroid.cfg`/`waydroid.prop` say
  `ro.hardware.egl=swiftshader`.  Capture:
  `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`; report
  300 §5.
* **Host PSI works; the guest's PSI trigger does not.**  `/proc/pressure/memory`
  readable (some avg10 ~52 while Android was crash-looping); guest `libpsi`
  logs `/proc/pressure/memory write failed for psi stall type 'some'; errno=22`
  and `LowMemDetector: Failed to register psi trigger`.  (Capture.)
* **Media state re-read from `/dev/mmcblk1` read-only this session:** region-0
  image at raw `0x8100000`, length `0xA34B2C` = 10 701 612 B, sha256
  `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, last 4
  bytes `d3 8c a2 25` (u32le `0x25a28cd3`) at raw `0x8B34B28`; region-1 64 MiB
  @ raw `0x29000000` sha256 `3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`
  — unchanged from the session-101 close.  (`/dev/mmcblk1` read via python3
  O_RDONLY; no writes.)

## Inferred (reasoning from evidence, not directly measured)

* **The browser's slowness is the CPU rasteriser, not the GPU.**  The browser
  has no GL context at all (CPU path forced); its single WebKit main thread
  saturates one core on 260 animated elements even with CSS-only animation
  (paint/composite), and google.com stays ~18 % WebKit + ~18 % GTK while idle.
  The GPU only runs the shell's compositing.  Strength: high (profile +
  source).
* **The GPU option being "slower / broke" is the wrong-node wiring plus the
  closed DDK's dmabuf/EGL limits.**  The shell advertises omapdrm (renderD128)
  as the dmabuf main device; the SGX is renderD129; the closed DDK cannot
  export EGL images (SIGSEGV) / gbm dmabufs (was −1 before the patch), and the
  SGX540's `glTexSubImage2D` to already-drawn textures is whole-texture-cost
  (traps 507/509), which is what GPU-accelerated WebKit tile uploads hit.
  Strength: moderate-high (wiring measured; failure mode matches the operator
  and the session-89/90 probes; the GPU browser was not re-tested this session).
* **The SGX clock is a real but partial part of the gap.**  192 vs 307.2 MHz
  is 1.6×; per-draw/state cost is a DDK round trip (not arithmetic), the
  browser never uses the GPU, and the shell is vblank-paced.  Raising the clock
  will help fill-bound work (the SGX composite already 0.4–1.4 ms) but not the
  per-draw wall.  Strength: high for the clock and the per-draw split;
  moderate for "rotating DPLL_PER is safe with the display" (not tested).
* **The reference's 60 fps is structural**, not just clock: RIM `winmgr`/
  `displayHAL` + DISPC GFX overlay composition (no per-layer GPU draw), native
  compiled apps, 307.2 MHz SGX.  The Linux shell redraws full Skia frames; the
  browser is a full web engine on the CPU.  Strength: high (docs + profile).

## Dead ends and wrong assumptions (valuable — do not skip)

* **"The SGX clock is the single root cause."**  No: the per-draw/state cost is
  the closed DDK round-trip (0.115 ms/path) and isn't fill-bound; the browser
  has no GL; the shell is paced by page-flip.  Clock 192 vs 307.2 is real
  (62.5 %) but cannot explain 15 vs 60 fps alone.
* **"The 2D game Tower is an Android app (SwiftShader?)"** (HANDOFF's
  hypothesis).  Disproved: Tower is the Cheip shell's built-in game
  (`games.rs`/`games.slint`/`apps.json`), drawn by the shell's Skia OpenGL on
  the SGX.  Waydroid is unrelated (and currently cannot boot).
* **"Launching cheip-web by hand is equivalent to the shell's browser."**  No:
  the shell only shows windows it opens through its UI (`app_open`/`app_id`);
  a manually launched `cheip-web` is added to the window map but not shown, and
  when the shell's app-open tries to launch it again the second process exits
  quickly → `wayland: browser closed at start` and the UI returns to the menu
  (operator saw this when they switched to the background window).  Killed the
  manual instance; the operator opened the browser normally for the profile.
* **"Changing the browser GPU switch is a quick fix."**  Not on this stack: it
  is gated on the omapdrm node (`renderD128`) and the closed DDK cannot export
  the dmabufs WebKit/GTK need; the SGX's whole-texture update cost also works
  against GPU page-tile updates.  The operator's own A/B found GPU slower.
* **"Waydroid's SwiftShader fallback is the working Android path."**  No: with
  `/var/lib/cheip/android-soft` present the helper sets
  `gralloc=default, egl=swiftshader`, the guest runs ANGLE over SwiftShader
  Vulkan (`pastel`), and **SurfaceFlinger SIGSEVEs in
  `sw::DrawCall::setupSolidTriangles` in a continuous restart loop** — Android
  never reaches `sys.boot_completed`.  The binder/container/cgroup prerequisites
  are satisfied; the failure is inside the software GL/Vulkan renderer.
* **"The previous session's GPU-path Android attempt (session 100) failed for
  a different reason."**  Session 100 started the container at 14:21 and the
  helper's 10-minute GPU watchdog touched `android-soft` at 14:31 (waydroid.log)
  — the same "no boot" outcome; now the crash is identified as SurfaceFlinger
  in SwiftShader Vulkan.
* **`/dev/mem` from the unit** is refused (`EPERM` on mmap) — no raw register
  reads this session; the clock-framework rate plus the recorded register
  captures were used.
* **`pvr-gles-bench` `many`/`batch`/`kick` printed 0.0 ms** because the
  measured `gpu_sync()` barrier (47.6 ms) exceeded those arms' raw times and
  the subtraction clamps — do not read 0.0 as "free".

## Unknown / open questions

* **Can DPLL_PER run at 768 MHz with the display at 96 MHz (`dpll_per_m5x2`
  ÷16) and SGX at 307.2 MHz (M7 ÷5) — and keep the panel alive?**  Settle with
  a single-variable boot image (DT/clock change): verify `clk_summary`,
  panel/DSS, then re-run `pvr-gles-bench`.  Risk: DPLL_PER reprogramming
  glitches the panel (reports 118/190); do it as one boot experiment with the
  fallback image ready.
* **Reference-side per-draw cost (the QNX/QNX-1917 A/B).**  Not measured: the
  unit was on Linux and the 1917 oracle needs its own region-0 image.  Settle
  by building the same GLES2 client with the QNX toolchain (`local/toolchains/
  qnx660-master`) and running it on the minimal 1917 oracle (report 207).
* **Would a browser GPU path work at all on the closed DDK (renderD129)?**
  The dmabuf export path has known failures (session 89/90); the render node
  wiring (renderD128 vs renderD129) should be fixed before judging it, and
  WebKit's tile uploads must avoid the whole-texture `glTexSubImage2D` cost.
  Settle with a small GPU-enabled browser test after a node-aware change
  (or keep the browser CPU by decision).
* **Android on the PlayBook:** which Android rendering route can boot?  The
  current SwiftShader/ANGLE Vulkan crashes SurfaceFlinger.  Candidates: a
  different EGL/Vulkan backend (e.g. v3 `swiftshader` GLES or a guest Mesa/GL
  route) or an older Lineage image; if the closed DDK cannot serve Android's
  gralloc/EGL (no dmabuf export), SwiftShader is the only path and must be
  fixed/worked around.  No Android app verified.
* **Tower's exact ~15 fps render time** was not captured with the operator on
  the game this session (the focus was the browser); its mechanism is the
  documented Skia page-flip/pacer path.  Settle by playing Tower for 10 s with
  the shell profiler (`CHEIP_SKIA_FRAME_PROF=1`, already on) and reading
  `skia-frame`/`skia-prof` lines.
* **Quiet-readback-image hang** (carried from session 101) remains open.
* **Memory/storage, phase 2 (report 301):** sequential DRAM reads **0.16 GB/s**
  (all load forms; **~0.5 GB/s** with software prefetch), **writes ~2 GB/s**,
  dependent-load latency **~280 ns** at 64 MiB (204 at 4 MiB; L1 ~4, L2 ~23–35),
  `memcpy` 0.30 GB/s, and **no scaling with 1/2/4 pinned threads**
  (0.16/0.18/0.18 GB/s).  The x86 host runs the same code at 21 GB/s / 82 ns.
  DDR is running (400 MHz LPDDR2-800; writes prove it).  eMMC is 8-bit
  High-Speed: ~30 MB/s sequential read, ~870 random 4K IOPS flat with queue
  depth.  **Whether the 1917 reference OS reads the same is the open
  question** (next reference session); `/dev/mem` refuses MMIO on r10 and the
  A9 PMU reads 0.

## Superseded / uncertain

* **Session-101/session-100 "the browser is slow because WebKit/GPU"** — now
  split: the browser is CPU-bound (no GL; GPU option mis-wired and the closed
  DDK's dmabuf limits), while the SGX is at 192 vs 307.2 MHz.
* **HANDOFF §3's hypothesis that the 2D game runs under Waydroid/SwiftShader**
  — superseded: Tower is the shell's Skia game on the SGX.
* **Session-100 "Waydroid session/container RUNNING"** did not mean Android
  booted: this session measured `sys.boot_completed` never 1 and the
  SurfaceFlinger SwiftShader crash loop.
* **The `data.json` `"fps":"0"` pref** is the show-FPS overlay option, not the
  frame-rate cap; the cap pref is `frame_rate` (absent → panel 60 fixed).
  (This resolves the ambiguity in STATE/HANDOFF wording from session 100.)

## Artefacts produced

* Reports: `docs/reports/300-gpu-ui-performance-gap-2026-12-16.md`,
  `docs/reports/301-memory-and-storage-speed-2026-12-16.md`.
* Capture: `docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`
  (+ `docs/captures/README.md` entry).
* Session note: `docs/sessions/session-102.md`.
* Tools (tracked): `tools/bench/membw.c` (the memory/storage probe),
  `tools/bench/pmu.c` (the PMU probe that failed).
* Unit `/tmp` (volatile, not tracked): `/tmp/pvr-gles-bench` (built from
  `tools/bench/gpu/pvr-gles-bench.c`), `/tmp/membw`, `/tmp/pmu`, `/tmp/pmutest`,
  `/tmp/bench-{page,static,css,empty}.html`, `/tmp/prof.py`, `/tmp/sample.py`,
  `/tmp/waydroid-session.out`.
* Host gitignored: `local/work/build102/{pvr-gles-bench,membw,membw-host,pmu,pmutest}`.
* No code, rootfs, DT, module, image or media change.  No RPMB/NVRAM write;
  Waydroid started/stopped; manual test browser killed; operator's browser
  later closed by the operator; shell untouched.  The eMMC bench file
  `/var/tmp/iobench.dat` was removed.
