# Session 99 (absolute) — Skia transition freeze root-caused to SGX540 whole-texture DDK cost (glyph + SmallPath atlases); partial rendering found disabled by the rendering notifier

> Numbering: absolute 99 = Linux-era 93 (see `NUMBERING.md`).

Date: 2026-12-14
Unit state at the end: **Linux** clean stack — region 0 r5 kernel
(`7.3.3 #6-winchester`, crc `0x8A551A42`; unchanged, no flash this
session) + region 1 (`fe1037c2…`, unchanged) + `cheip5` hd3 rootfs;
`/usr/bin/cheip-shell` restored to FemtoVG (`fe2e9dca…`) and
`/var/lib/cheip/shell.env` restored from the session-99 backups
dispositioned below; `wlan0` connected (TeleCentro-AW, `192.168.0.232`,
`GENERAL.STATE:100`); `BOOTCTR_FCTRY 0x25` (live
`dmesg | grep pbrpmb`); battery Full 100 %, 4.151 V. SSH `172.16.42.1`.
**No restore required.**

### Bench state at the session-99 close (measured)

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #6-winchester SMP`, armv7l)**, clean `ui=cheip`; shell FemtoVG `fe2e9dca…` live (`linuxkms-femtovg`, GPU) |
| region 0 / region 1 | **unchanged, no flash this session** — region 0 crc `0x8A551A42`, region 1 sha256 `fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573` (values carried from session 98/STATE; media not rewritten) |
| hd3 | `cheip5` rootfs, sha256 `ce71f4fe4b917d4c…` at block `0x4915` (unchanged) |
| `BOOTCTR_FCTRY` | **`0x25`** (`pbrpmb: topup: 0x25 >= threshold 0x1e, no write`, boot log read this session) |
| `wlan0` | connected to TeleCentro-AW (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24`, `GENERAL.STATE:100` |
| net / console | SSH `172.16.42.1` (dropbear via `cheip-remote`); host interface `enp8s0f3u1i2` has `172.16.42.2/24`; ACM `/dev/ttyACM0` present |
| battery | Full, 100 %, `POWER_SUPPLY_VOLTAGE_NOW=4151000` µV (4.151 V) |
| device files | `/usr/bin/cheip-shell` = FemtoVG `fe2e9dca…` (restored; backup `/root/cheip-shell.femtovg-s99.bak`); `/var/lib/cheip/shell.env` = FemtoVG (restored; backup `/root/shell.env.femtovg-s99.bak`); test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` left in unit `/tmp` (test only) |

## Goal of this session

HANDOFF §3 (session 98): paced Skia flushing — the transition freezes
measured at per-frame `ctx.flush()` 126–2900 ms (components only
7–27 ms). Also carry the session-98 queue: `CONFIG_USER_NS=y` kernel,
0.6.42-r2 apk, QNX capture, NM autoconnect, upstream gaps.

## Confirmed (measured on the unit or in host microbenchmarks)

* **Flush breakdown by GL call (unit, `CHEIP_GL_PROF`/`CHEIP_SKIA_FRAME_PROF`):
  the cost is inside the SGX540 DDK's `glTexSubImage2D` and one/some
  `glDrawElements` calls, not Skia CPU.** Steady idle frames flush in
  2–8 ms (glDrawElements ~0.5 ms total, 6 calls). Transition frames
  (boot, quick-settings shade pull) flush 1.2–3.9 s, with
  `glTexSubImage2D` at **~850–960 ms per call (1–2 calls/frame)** and
  `glDrawElements` at **~305–320 ms for a single 6-index draw**; first
  boot also compiles 14 shaders (150 ms total). `glFinish` is 0.0 ms in
  sync flush mode; thread CPU ≈ render time (the DDK burns/blocks in
  those calls). `GL_RENDERER: PowerVR SGX 540` throughout, 0 PVR_K
  errors.
* **The slow uploads target 2048×2048 GL_R8 (0x8229) textures with
  `fmt=GL_RED`, `rl=0`, `al=1`** (TEXLOG with texture metadata).
  A 28×15 patch into a 2048² texture costs ~850 ms. Two such R8
  textures are in use: the **glyph atlas** (Skia's default glyph budget
  8 MiB → 2048×2048 A8 page) and Skia's **`SmallPathAtlas`**, which
  hard-codes `kMaxAtlasTextureBytes = 2048*2048` in
  `src/gpu/ganesh/ops/SmallPathAtlasMgr.cpp` (independent of the glyph
  budget).
* **Host microbenchmarks on the unit pin the driver rule
  (`local/work/build99/uploadtime*.c`):**
  * A fresh `glTexSubImage2D` is fast even at 2048² (27–41 ms).
  * Updating a texture **that has already been drawn from** costs
    proportionally to the **whole texture size**, not the patch or the
    drawn area: 512² → 64 ms, 1024² → 317 ms, 2048² → 917 ms.
  * The **first draw after such an upload** also costs proportionally
    to texture size: 512² → 60 ms, 1024² → 133 ms, 2048² → 309 ms —
    even when the viewport is 32×32 (whole-texture driver cost).
  * Fresh FBO/render-target first draws are cheap (1024² 6.6 ms,
    2048² 23.6 ms), so it is the texture upload/use path.
  * Not GL_UNPACK_ROW_LENGTH and not the upload offset: a row-repack GL
    workaround was built and never triggered (`rl=0 al=1` observed).
    Resource cache size (96 MiB) did not help.
* **Glyph atlas budget works:** `CHEIP_SKIA_GLYPH_KB=256` (256 KiB →
  Skia picks a **512×512 A8** glyph page) cut glyph-atlas uploads from
  ~850–960 ms to **47–55 ms** on the unit (boot frames).
* **Slint partial rendering was never actually active in the shell:**
  `src/ctl_wl.rs` always installs a rendering notifier (for app frame
  pacing); Slint's `SkiaRenderer::partial_rendering_state()` returns
  `None` whenever `has_rendering_notifier` is set. Consequences:
  `dirty_pct` is the 100 % fallback, `SLINT_SKIA_PARTIAL_RENDERING=log`
  emits no `repainting` lines, and session 98's
  `use_partial_rendering()=true` (`dbb9ab9`) was inert with the shell.
  Added env `SLINT_SKIA_FORCE_PARTIAL` to keep partial rendering on with
  the notifier (not yet exercised on the unit).
* **Subpixel positioning is not the sole cause:** `SLINT_SKIA_SUBPIXEL_OFF=1`
  did not stop per-frame glyph-atlas uploads during the shade animation
  (tile width animation reflows/elides labels, so different glyphs
  appear each frame).
* **All instrumentation and candidate fixes are env-gated on the host
  shell branch (`local/work/cheip-os`, branch `playbook-0.6.42`, commit
  `b246eca`):** GL profiler (`glprof.rs`), `CHEIP_SKIA_GLYPH_KB`,
  `SLINT_SKIA_FORCE_PARTIAL`, `SLINT_SKIA_SUBPIXEL_OFF`,
  `SLINT_SKIA_TILE_BANDS`/`SLINT_SKIA_TILE_MIN_PCT` (banded progressive
  renderer, off by default), `SLINT_SKIA_FLUSH=flush|submit|sync`, and
  the row-repack GL wrapper (`CHEIP_GL_ROWREPACK`).
* **Skia SmallPathAtlas patch prepared host-side** (cargo-registry build
  patch, saved as `local/work/build99/skia-smallpath-env.patch`):
  `CHEIP_SKIA_SMALL_PATH_KB` overrides the 2048² `kMaxAtlasTextureBytes`
  and `CHEIP_SKIA_NO_SMALL_PATHS` / `CHEIP_SKIA_NO_ATLAS_PATHS` skip
  those path renderers. Skia is built from source into
  `target/.../out/skia/libskia.a`, but the objects are **bundled into
  `libskia_bindings-*.rlib`** (backup `.bak-s99`) — replacing the two
  objects inside the rlib and relinking is the quick test path. The
  patched shell `cheip-shell-exp8` (host `local/work/build99/`, md5
  `abf2b508ad0bab7e0edd295192d4bedf`; binary has the three env
  strings) was built and contains the knobs, but was **not deployed or
  operator-verified** before the session close.

## Inferred (reasoning from evidence, not directly measured)

* The transition freezes are a **texture-size-proportional SGX540 DDK
  penalty** paid on every atlas update to an already-used texture and on
  the next draw that samples it. Shrinking both atlases (glyph 512²
  proven, SmallPath 512²/1024×512 planned) should cut each update from
  ~1.2 s to ~125–230 ms; combined with forced partial rendering (only
  changed rects redrawn / fewer atlas updates), transitions should no
  longer freeze ≥0.5 s. Strength: high for the mechanism (microbench +
  unit TEXLOG agree); unverified end-to-end for the SmallPath patch.
* Skia's source itself carries an Android-only workaround
  (`fDisallowR8ForPowerVRSGX54x`, Flutter: `glTexSubImage2D` for GL_RED
  much slower than GL_ALPHA on PowerVR SGX54x) — same family of driver
  defect; our measurements show the cost is whole-texture on update/use
  rather than GL_RED-alone in a fresh texture.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Row length / strided GL_RED upload is the slow path."** Killed by
  `ps` tracing: slow uploads have `rl=0 al=1`; standalone tight upload
  into 2048² R8 is 0 ms; row-repack wrapper never triggered.
* **"Resource cache pressure evicts the texture."** Killed by
  `CHEIP_SKIA_CACHE_MB=96`: same 850–890 ms uploads.
* **"Subpixel positioning causes the new glyphs."** Killed by
  `SLINT_SKIA_SUBPIXEL_OFF=1`: animation frames still upload new glyphs
  (elided tile labels change with width).
* **"Tiled flush works as written."** Not yet exercised: the first
  implementation sat inside Slint's partial-rendering branch, which is
  disabled by the shell's notifier; keep the decision outside or set
  `SLINT_SKIA_FORCE_PARTIAL=1`.
* **"`use_partial_rendering()=true` was active."** Killed by reading
  `partial_rendering_state()` + `ctl_wl.rs`: notifier disables it.

## Unknown / open questions

* **SmallPathAtlas shrink end-to-end on the unit** (and whether pooling
  churn at 512² needs 1024×512 vs disabling small paths): *settle with*
  deploy `CHEIP_SKIA_SMALL_PATH_KB=256/512` or
  `CHEIP_SKIA_NO_SMALL_PATHS=1`, operator shade-pull test, frame stats.
* **Forced partial rendering** (`SLINT_SKIA_FORCE_PARTIAL=1`) with the
  notifier: correctness of the notifier's after-clear flush + dirty
  clip, and steady-state gain.
* **Tiled progressive renderer** once partial is meaningful or when
  full-dirty frames remain.
* Session-98 queue unchanged: `CONFIG_USER_NS=y` kernel, 0.6.42-r2 apk,
  QNX capture (buttons/accel/magnetometer), NM autoconnect, upstream
  gaps; browser dead without USER_NS.

## Superseded / uncertain

* Session-98 claim that partial rendering helped steady state: the
  notifier makes `partial_rendering_state()` return `None` in the shell,
  so that change was not in effect (steady cheap frames were normal
  full-redraw frames with no atlas update; the expensive frames were
  atlas updates).
* Session-98 "paced flushing" framing: the fix is not deferring
  `ctx.flush()` sync but avoiding large-texture DDK update/first-use
  costs (smaller Skia atlases, and only redraw/update what changed).

## Artefacts produced

* Host: `local/work/cheip-os` branch `playbook-0.6.42` commit `b246eca`
  (GL profiler + env switches + tiled renderer + glyph budget/force
  partial/subpixel toggles).
* Host: `local/work/build99/cheip-shell-exp8` (md5
  `abf2b508ad0bab7e0edd295192d4bedf`, patched-Skia knobs present, not
  deployed); earlier binaries `cheip-shell-{base,probe,exp,exp2,exp4,exp5,exp6,exp7}`;
  `build-*.log`.
* Host: `local/work/build99/skia-smallpath-env.patch`,
  `SmallPathAtlasMgr.cpp.cheip`, `PathRendererChain.cpp.cheip`
  (cargo-registry Skia patch); `local/work/build99/uploadtime*.c`
  microbenchmarks; experiment binaries `cheip-shell-base`,
  `-probe`, `-exp{,2,4,5,6,7,8}`; logs `build-*.log`.
* Unit: `/usr/bin/cheip-shell` restored to FemtoVG (`fe2e9dca…`,
  backup `/root/cheip-shell.femtovg-s99.bak`); `/var/lib/cheip/shell.env`
  restored (backup `/root/shell.env.femtovg-s99.bak`); test binaries in
  `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` (test only, not deployed).
* No flash, no NVRAM/RPMB/MCT write.
