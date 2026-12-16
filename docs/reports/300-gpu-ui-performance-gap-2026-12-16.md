# 300 — The Linux GPU/UI performance gap: SGX clock 192 vs 307.2 MHz, browser CPU-bound on WebKit/Skia CPU raster with the GPU option mis-wired to renderD128, Tower is the shell's Skia game

**Session 102 (absolute; Linux-era 96).  2026-12-16.**
Status: bench measurements + source reads on the live unit (`7.3.3 #11-winchester`).
No media write: region 0 crc `0x25A28CD3` (sha256 `7d07111f…`) and region 1
sha256 `3662f262…` were unchanged at the close.  Waydroid was started and
stopped for the §3b check (report/session note).

## 0. Answer

The gap is not one thing:

1. **The SGX runs at 192 MHz on Linux vs 307.2 MHz on the reference** (62.5 %).
   The DT asks for 307.2 MHz (`omap443x.dtsi` `&sgx_module`), but DPLL_PER is
   shared with the display and the clock framework settled it at 192 MHz
   (`dpll_per_ck` 192, `dpll_per_x2` 384, M7 ÷2 = 192).  The vendor
   `pvrsrvkm` never sets an SGX rate.
2. **Per-draw/state cost is still the renderer wall and is not a fill-rate
   problem.**  At 192 MHz a femtovg-like 400-path frame is **46.0 ms**
   (0.115 ms/path, 3 draws + 2 uniform uploads + ~12 state changes per path);
   the same 400 quads batched into one indexed draw are **1.94 ms/frame**
   (23.7× cheaper).  That cost is the closed DDK's round-trip overhead (CPU /
   driver), so raising the GPU clock helps the fill-bound part, not the
   per-draw wall.
3. **Cheip Web is CPU-bound in WebKit's single main thread and never uses the
   GPU.**  The "Faster scrolling (GPU)" path is keyed to `/dev/dri/renderD128`
   in both `cheip-web` and the shell's linux-dmabuf feedback, but on the
   PlayBook `renderD128` is **omapdrm**; the SGX is **`renderD129`**.  The GPU
   start fails, `cheip-web` writes its `gpu` pref `0` and forces the CPU path
   (`GSK_RENDERER=cairo`, `GDK_DISABLE=gl,vulkan`, WebKit
   `HardwareAccelerationPolicy.NEVER`).  Measured: 260-card animated local page
   WebKit 93 % of one core (one thread), CSS-only animation 96 % (paint/
   composite alone), google.com load 74 % then steady 18 %; both cores
   ~73–75 % busy while WebKit is pegged.  The operator's own observation is
   that the GPU option is "way slower and not even work right", consistent
   with the closed DDK's dmabuf/EGL limits (sessions 89/90) and the SGX540
   whole-texture `glTexSubImage2D` cost (traps 507/509).
4. **"Tower" is the shell's built-in game (Slint → Skia OpenGL → SGX540), not
   Waydroid and not SwiftShader.**  `shell/src/games.rs` + `ui/games.slint` +
   `apps.json` `"tower"`, rendered by `SLINT_BACKEND=linuxkms-skia-opengl` with
   `CHEIP_RENDERER=gpu`.  Its ~15 fps is the shell's Skia frame/vblank pacing
   (16 ms tick, partial rendering off, render over the 16.6 ms vblank), the
   same mechanism as the shell's ~32 fps main / 20–28 fps Settings.

## 1. SGX clock / OPP — Linux vs the 1917 reference

**Linux (live, this boot).**  `/sys/kernel/debug/clk/clk_summary`:

| clock | rate |
|---|---|
| `dpll_per_ck` | **192 000 000** |
| `dpll_per_x2_ck` | 384 000 000 |
| `dpll_per_m7x2_ck` | **192 000 000** (÷2 of x2) |
| `l3-gfx-clkctrl:0000:24` (`sgx_clk_mux`) | **192 000 000** |
| `l3-gfx-clkctrl:0000:0` (`5600fe00.target-module` fck) | 192 000 000 |
| `dpll_per_m5x2_ck` (DSS fck) | 96 000 000 |
| `dpll_per_m2x2_ck` (→ `func_96m_fclk`) | 192 000 000 (÷2 = 96 MHz) |

`dpll_per_m7x2_ck` is the SGX functional-clock parent; the mux parent is
`dpll_per_m7x2_ck` (the DT's `assigned-clock-parents`).  The DPLL_PER
`CM_CLKSEL_DPLL_PER = 0x0000C326` (MULT 195, DIV 38 ⇒ 38.4 MHz × 195 / 39 =
192 MHz) is the value in report 185/118.  Userspace `/dev/mem` register reads
were refused this session (`EPERM` on mmap), so the live rate is the clock
framework's (the authoritative number) and the register value is cited from
the earlier captures.

**Reference 2.1.0.1917 QNX.**  DPLL_PER `CM_CLKSEL_DPLL_PER = 0x00002801`
(MULT 40, DIV 1 ⇒ 38.4 × 40 / 2 = **768 MHz**; x2 = 1536 MHz);
`CM_DIV_M7_DPLL_PER = 0x00000025` (÷5) ⇒ `dpll_per_m7x2 = 307.2 MHz`;
`CM_SGX_SGX_CLKCTRL = 0x01000002` (bit 24 = 1 ⇒ selects `dpll_per_m7x2`).
Reports 185 §1, 118 §7.2, 223 §3, 106.  **307.2 MHz is the OMAP4430 SGX OPP**
(the mainline `omap443x.dtsi` itself says "Use dpll_per for sgx at 307.2MHz
like droid4 stock v3.0.8 Android kernel").

**Why Linux is at 192 MHz.**  The DT `assigned-clock-rates = <0>,
<307200000>` on `&sgx_module` asks for 307.2 MHz, but `dpll_per` is shared:
DSS uses `dpll_per_m5x2_ck` at 96 MHz and `func_96m` comes from
`dpll_per_m2x2`.  The clock framework re-chose DPLL_PER = 192 MHz (x2 = 384,
M7 ÷2, M5 ÷4, M2 ÷2) and the SGX request was lost.  The vendor driver does not
re-assert it: the OMAP4 sgx540 build has **no clock-rate call** (no
`clk_set_rate` in the OMAP system code; `CONFIG_OMAP_SGX_FREQ` is not set and
`SYS_OMAP_HAS_DVFS_FRAMEWORK` is only for the SGX544/OMAP5; the shipped
`pvrsrvkm_omap4_sgx540_120.ko` has no `sgxfreq` strings; `SYS_SGX_CLOCK_SPEED
= 200000000` in `sysconfig-am4.h` is only the timing constant handed to the
µkernel, not the real clock).

**Feasible fix (not attempted this session).**  With DPLL_PER = 768 MHz
(x2 = 1536), the same dividers can satisfy every consumer, all within the
31 max-div: M5 = 16 → 96 MHz (DSS), M2 = 8 → 192 → `func_96m` 96 MHz,
M7 = 5 → 307.2 MHz (SGX) — the reference's shape.  The SGX rate must be
re-applied after DSS probes (or dpll_per pinned to ≥768).  **Changing DPLL_PER
live is known to glitch the panel** (reports 118 §7.2, 190); test in a
single-variable boot image and verify the panel and the 96 MHz DSS clock.

## 2. Same GLES workload (Linux) — QNX A/B not run

`tools/bench/gpu/pvr-gles-bench.c` built with the musl toolchain + the
build99 sysroot and run on the unit with `MESA_LOADER_DRIVER_OVERRIDE=pvr`,
surfaceless EGL (`GL_RENDERER: PowerVR SGX 540`, `OpenGL ES 2.0 build
1.17@4948957`), at the live 192 MHz:

| arm | time |
|---|---|
| femtovg-like 400 antialiased paths × 8 (stencil+fill+cover, 2× uniform uploads, ~12 state changes per path) | **368.3 ms** → **0.115 ms/path**, **46.0 ms/frame** |
| batched: same 400 quads, one state set + one indexed draw × 8 | **15.5 ms** → **1.94 ms/frame** (23.7× cheaper) |
| fill: 20 full-screen layered quads (12.3 Mpix blended) | 13.4 ms |
| control: same 12.3 Mpix in ONE indexed draw + `glFinish` | 46.9 ms; + 1-pixel readback 22.4 ms = 69.4 ms |
| `gpu_sync()` barrier on a settled FBO | 47.6 ms |

The `many`/`batch`/`kick` arms printed 0.0 ms because their raw time was less
than the measured 47.6 ms barrier and the subtraction clamps at zero — not a
measurement; session-95's barrier-corrected medians were 0.133 ms/path and
5.1 ms batched (same order).  **Fill is cheap; per-path state/uniform/draw
overhead dominates and is the DDK round-trip (mostly CPU/driver), so the 1.6×
clock difference cannot explain the whole gap.**

**Not measured:** the same client on the QNX 1917 reference.  The unit was
running Linux (the 1917 oracle needs its own region-0 image/flash), so the
reference-side per-draw number is still unknown; the reference clock is from
the recorded live captures (reports 185/118/223).

## 3. Cheip Web: CPU-bound, GPU option mis-wired

**Wiring defect.**  Live: `card0`/`renderD128` = omapdrm;
`card1`/`renderD129` = pvrsrvkm (SGX).  `cheip-web` `gpu_wanted()` gates on
`/dev/dri/renderD128` existing (true — it is omapdrm) and `CHEIP_WL_GPU=1`;
the shell's `wl.rs render_node()` also hardcodes `/dev/dri/renderD128` for
linux-dmabuf v4 feedback.  When the GPU start failed, `cheip-web`'s
self-fallback wrote `~/.local/share/cheip-web/gpu = 0` and the CPU path sets
`GSK_RENDERER=cairo`, `GDK_DISABLE=gl,vulkan`,
`HardwareAccelerationPolicy.NEVER`.  The operator reports the GPU option as
"way slower and not even work right"; this matches the closed DDK's
dmabuf/EGL limits (session 89/90: `eglExportDMABUFImageMESA` SIGSEGV, gbm
export −1 before the gbm_dri patch) and the SGX540 whole-texture
`glTexSubImage2D` cost when updating already-drawn textures (traps 507/509).

**Profile of the shell-launched instance (CPU path), 12 s samples, % of one
core, `/proc/<pid>/stat` + `/proc/stat`, HZ 100:**

| page / phase | WebKitWebProcess | cheip-web (GTK) | shell | cpu0 / cpu1 busy |
|---|---|---|---|---|
| local animated 260-card page (JS `setInterval` 16 ms + moving circle) | **93.0** (main thread 92.8) | 19.2 (main 18.8) | 18.0 | 72.9 / 75.2 % |
| CSS-only animation, same DOM, no JS | **96.1** (main 95) | 9.6 | 7.5 | 66.8 / 59.7 % |
| static 260-card page (first 12 s after load) | 27.8 | 21.7 | 21.2 | 40.0 / 42.5 % |
| same, settled | ~0 | ~0 | ~3 | ~5 % |
| empty page | ~0 | 0.1 | 2.8 | 6.8 / 5.0 % |
| google.com during load | 74.1 (new web process) | 12.0 | 10.1 | 83.8 / 50.6 % |
| google.com steady after load | 18.6 (main 17) | 17.9 (main 16) | 14.7 | 33.8 / 32.0 % |

- **GPU use by the browser: none** (its GL is forced off).  The shell's Skia
  frame telemetry while compositing the browser: render 8.6–37 ms, present
  0.3–1.8 ms; `skia-prof` components 2–12 ms, flush 3–17 ms with spikes
  34–127 ms.  The GPU is doing shell compositing only, not the browser's
  layout/paint.
- **CPU work:** the single WebKit main thread is the wall.  A CSS-only
  animation (no JS) also pegs it at 95 %, so **paint/composite of ~260 animated
  elements alone saturates one Cortex-A9 core**.  A static 260-card page takes
  >12 s of CPU raster before settling.  google.com is still ~18 % WebKit +
  ~18 % GTK + ~15 % shell when loaded and idle.
- **Layout/paint/JS split** (qualitative): CSS animation 95 % is style/paint/
  composite; the JS page adds ~same (93 %) because WebKit's single main thread
  does both; a `static` page settles to 0 once rasterised.  The browser is a
  CPU renderer problem (GTK cairo + WebKit Skia CPU raster), not a GPU one.

## 4. The 2D game "Tower" is on the GPU (the shell's Skia), not SwiftShader

- **Identity:** the shell's built-in game — `shell/src/games.rs` (`Tower`),
  `shell/ui/games.slint` (`TowerApp` / `TowerPiece`), `apps.json` `"tower"`.
  It is **not** an Android app.
- **Renderer:** the shell runs `SLINT_BACKEND=linuxkms-skia-opengl`,
  `CHEIP_RENDERER=gpu`; Slint's Skia Ganesh GLES2 backend draws it on the
  PowerVR SGX 540.  (Not Waydroid; the Waydroid path is separate and currently
  does not boot — §5.)
- **Why ~15 fps:** `ctl_games.rs` ticks Tower at 16 ms and updates
  `tower_cur`; partial rendering is off, so each tick redraws the shell.
  The shell's frame rate is set by `skia.rs:183 wait_for_page_flip()` + the
  FramePacer (default cap = panel 60 Hz; `fps: fixed 60` in the shell log; the
  `data.json` `"fps":"0"` is the *show-FPS overlay* pref, not the cap — the cap
  key is `frame_rate`, absent ⇒ 60).  The pacer's minimum interval at 60 is
  16.6 − 8.3 = 8.3 ms, but the **pre-present page-flip wait** makes the period
  `ceil(render / 16.6 ms)` vblanks.  Main screen render ~16–18.4 ms just over
  16.6 → 2 vblanks → **~30–32 fps** (observed).  Tower's ~15 fps is the same
  path with a render ~>33 ms (3 vblanks) — the visible rate is the render/
  page-flip time, not the 16 ms tick.  Getting 60 fps needs the shell render
  under 16.6 ms (or dirty-region drawing; forced partial and tile bands both
  regressed the shade — trap 510).

## 5. §3b (brief) — Android does not boot: SurfaceFlinger SwiftShader crash loop

Waydroid was started and verified past the binder/container stage:
`waydroid status` Session RUNNING / Container RUNNING, `/dev/binderfs/binder`
(chmod 666), both `/dev/dri/renderD128` (omapdrm) and `renderD129` (pvr)
exposed.  **`sys.boot_completed` never became 1** (>10 min).  The guest's
RenderEngine reports `ANGLE (Google, Vulkan 1.2.0 (SwiftShader Device
(LLVM 10.0.0)), SwiftShader driver-5.0.0)` and SurfaceFlinger SIGSEGVs in a
continuous restart loop (`signal 0 (SIGSEGV), SEGV_ACCERR`;
`/vendor/lib/hw/vulkan.pastel.so sw::DrawCall::setupSolidTriangles`; logcat
1976 fatal lines; `init.svc.surfaceflinger = restarting`, `zygote = stopping`).
Guest props: `ro.hardware.egl=angle`, `ro.hardware.vulkan=pastel`,
`ro.hardware.gralloc=default`, `gralloc.gbm.device=/dev/dri/renderD128`
(omapdrm), `ro.hardware.egl=swiftshader` in the cfg/waydroid.prop (Waydroid
maps SwiftShader to ANGLE over the pastel Vulkan).  Host PSI works
(`/proc/pressure/memory` readable), but the guest `libpsi` write fails EINVAL.
No Android app was installed or launched.  Session and container were stopped
again.  Details: `docs/sessions/session-102.md`, capture
`docs/captures/playbook-live-2026-12-16-waydroid-swiftshader-crash.txt`.

## 6. What the reference does natively that we do not

- **Reference QNX:** RIM `winmgr`/`displayHAL` with the DISPC GFX overlay
  scanning buffers (composition needs no GPU draw per layer — reports 118/124);
  SGX at **307.2 MHz**; native compiled apps; 60 fps UI.
- **Linux/Cheip:** the shell redraws the full frame through Skia GL and is
  paced by the DRM page flip (~32 fps main when render ~18 ms); the browser is
  a full web engine + GTK cairo + WebKit Skia CPU raster on a 1 GHz Cortex-A9
  with no GPU path; the game is the shell's Skia redraw.  The SGX itself
  renders fine (composite 0.4–1.4 ms, fill cheap) but the closed DDK charges
  ~0.1 ms per draw/state, and the browser/Android cannot use the GPU through
  the closed stack's dmabuf/EGL limits.

## 7. Dead ends / what was not proven

- The SGX clock is **not** the single cause: per-draw is round-trip-bound, the
  browser never uses GL, and the shell is vblank-paced — raising the clock
  alone won't close the gap.
- The QNX reference GLES A/B was **not run** (no reference attached; the unit
  is on Linux) — the reference per-draw cost remains unmeasured.
- The browser GPU path was **not re-enabled** this session (the `gpu` pref
  stays `0`); the wrong-node wiring and the operator's observation are the
  evidence.
- Launching `cheip-web` by hand (outside the shell's UI) makes the shell add a
  window it does not show and log `wayland: browser closed at start` when a
  second `cheip-web` exits — a test artifact; use the shell's own browser
  icon (it launches the instance as the shell user with bwrap).
- `pvr-gles-bench`'s `many`/`batch`/`kick` arms read 0.0 ms on this run due to
  the barrier subtraction; use the femtovg/batched arms or the session-95
  medians.
- `SYS_SGX_CLOCK_SPEED = 200000000` is a timing constant, not the running
  clock; `SGX_CLK_CORE_DIV5` appears only in the Makefile flags (no `.c/.h`
  use in the omap4 source).

## Evidence / artefacts

Live reads on `root@172.16.42.1` (this boot): `clk_summary`; `/proc/pvr/*`;
`/proc/device-tree`/`/sys/class/drm`; `/sys/kernel/module` (modules);
`/proc/<pid>/stat`; `/proc/stat`; shell log `/var/log/cheip-shell.log`
(`skia-frame`/`skia-prof`/`skia-glprof`, `fps: fixed 60`); `/proc/pressure/*`.
Sources: `local/work/cheip-os/shell/src/ctl_wl.rs`, `wl.rs`, `ctl_games.rs`,
`ui/games.slint`, `ctl_settings.rs`, `vendor/i-slint-backend-linuxkms-1.19.1/`
(`display.rs` FramePacer, `renderer/skia.rs`, `drmoutput.rs`);
`system/cheip-web/cheip-web`; `system/cheip-helper`;
`local/kernel-tree/drivers/gpu/drm/pvrsgx/1.17.4948957/eurasia_km/`
(omap system code, Makefile, `sysconfig-am4.h`);
`arch/arm/boot/dts/ti/omap/omap443x.dtsi`, `omap4-winchester.dts`,
`omap44xx-clocks.dtsi`; `drivers/gpu/drm/omapdrm/dss/dss.c`.
Tools: `local/work/build102/pvr-gles-bench` (built from
`tools/bench/gpu/pvr-gles-bench.c` with `MUSL_CC` + the build99 sysroot).
Related: reports 185, 118, 223, 106, 134, 190; traps 507–510; sessions 89,
90, 95; session-102 note.
