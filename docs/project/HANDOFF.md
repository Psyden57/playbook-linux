# Handoff — session 99 (absolute) → session 100

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 100 = Linux-era 94**, written at
the session-99 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 99, one line each:** the Skia transition freeze is the
> SGX540 DDK's **whole-texture-size** cost on `glTexSubImage2D` to an
> already-drawn texture plus the first draw afterwards (update + draw:
> 512² ~125 ms, 2048² ~1.2 s) — the two offenders are Skia's glyph
> atlas (default 2048²) and its hard-coded 2048² `SmallPathAtlas`;
> `CHEIP_SKIA_GLYPH_KB=256` cut glyph uploads from ~850 ms to ~50 ms on
> unit; the SmallPathAtlas patch is built into `cheip-shell-exp8` but
> **not yet verified**; the shell's rendering notifier was also found
> to disable Slint partial rendering (`SLINT_SKIA_FORCE_PARTIAL`
> re-enables it).

> **THE ONE JOB NEXT: deploy `cheip-shell-exp8` with the small atlases
> and verify the shade/app-open transition with the operator.** Success
> = live panel and no ≥0.5 s freeze; then choose the atlas size and test
> forced partial rendering.

## 0. Documents to follow (read these first)

* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`,
  `docs/OTA.md`, `docs/DEVELOPMENT.md`; reference device folder
  `local/work/cheip-os/devices/samsung-jflte/`.
* This repo: `docs/project/SAFETY.md` (before any write),
  `docs/project/STATE.md`, `docs/sessions/session-99.md` (full evidence),
  traps **503–508**, DECISIONS **§152–153**. Device hardware matrix:
  `devices/blackberry-playbook/device.json` + README "Hardware status".

Our divergences from PORTING.md (documented in the device README): no
fastboot/pmbootstrap-flash (CRC chainloader + pre-OS 0xF7 flasher,
`flash_method="none"`), kernel built by pmbootstrap but wrapped by
`tools/build_kernel_image.py`, initramfs embedded at kernel build time.

## 1. Bench state at the session-99 close (measured)

| item | value |
|---|---|
| region 0 | crc **`0x8A551A42`** (r5 kernel `7.3.3 #6-winchester SMP`; carried from session-98/STATE — no flash this session) |
| region 1 | **`fe1037c2…`** (carried from session-98/STATE — no flash this session) |
| hd3 | `cheip5` rootfs + session-98 apk installs (carried from session-98/STATE — unchanged); way back `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (`5d3eac8f…`) |
| `BOOTCTR_FCTRY` | **`0x25`** (`pbrpmb: topup: 0x25 >= threshold 0x1e, no write`, session-99 boot; `/init` tops up below `0x1e`) |
| OS/session | **Linux**, clean Cheip stack; shell **FemtoVG `fe2e9dca…`** live on `linuxkms-femtovg` (GPU); `shell.env` restored from session-99 backups. Skia experiment binary not deployed |
| GPU | closed pvrports stack (`GL_RENDERER: PowerVR SGX 540`, 0 PVR_K errors); `sgx-ddk-um` service started |
| `wlan0` | connected to `TeleCentro-AW` (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24`, `GENERAL.STATE:100` |
| console | **SSH `172.16.42.1`** (host adds `172.16.42.2/24` to `enp8s0f3u1i2`); dropbear via `cheip-remote`; ACM `/dev/ttyACM0` present |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Full, 100 %, `POWER_SUPPLY_VOLTAGE_NOW=4151000` (4.151 V) |
| device files | `/usr/bin/cheip-shell` = FemtoVG `fe2e9dca…` (backup `/root/cheip-shell.femtovg-s99.bak`); `/var/lib/cheip/shell.env` = FemtoVG (backup `/root/shell.env.femtovg-s99.bak`); `/root/cheip-helper.pre042.bak`; `/root/gpu-backup-s98/`; `/etc/hosts` OTA pin; AW NM profile; cheip-device r3; SSH keys; `/tmp/cheip-shell-exp*` and `/tmp/uploadtime*` test binaries |

(Values marked "carried" were taken from session-98/STATE, not re-measured this session; no flash or media write occurred.)

**No restore is needed.** Unit is on Linux with FemtoVG live.
Session-99 host experiment binaries are under `local/work/build99/`
(gitignored).

## 2. What session 99 established (do not re-derive)

* **The flush cost is inside the SGX540 DDK, not Skia CPU.** Steady idle
  frames flush 2–8 ms; transition frames 1.2–3.9 s with
  `glTexSubImage2D` ~850–960 ms per call (1–2/frame) and slow
  `glDrawElements` calls (the first draw after an upload; e.g. 6- and
  150-index draws at ~305–320 ms each; first boot 39 calls/618 ms).
  First boot also compiles 14 shaders (~150 ms). `glFinish` 0.0 ms in
  sync mode; thread CPU ≈ render time.
* **The DDK rule (unit microbenchmarks `uploadtime*.c`; size scaling in
  `uploadtime7-12.c`):** fresh
  uploads are fast even at 2048² (27–41 ms); **updating a texture that
  has already been drawn from** costs proportional to the whole texture
  (512² 64 ms, 1024² 317 ms, 2048² 917 ms); **the first draw after the
  upload** adds 60/133/309 ms (even at a 32×32 viewport; whole-texture
  cost). Fresh FBO first draws are cheap (1024² 6.6 ms). Cost is
  independent of offset, `GL_UNPACK_ROW_LENGTH` (observed `rl=0 al=1`),
  drawn area and resource cache (96 MiB did not help). Fix = **shrink
  the update textures**, not defer/re-batch `ctx.flush()`.
* **The two 2048² GL_R8 (0x8229) textures:** Skia's glyph atlas (default
  glyph budget 8 MiB → 2048×2048 A8 page) and Skia's `SmallPathAtlas`
  (`SmallPathAtlasMgr.cpp` hard-codes `kMaxAtlasTextureBytes =
  2048*2048`, independent of the glyph budget; animated rounded
  tiles/icons update it every frame).
* **Glyph budget works:** `CHEIP_SKIA_GLYPH_KB=256` → 512×512 A8 glyph
  page; measured on unit glyph uploads dropped ~850–960 ms → **47–55 ms**
  (remaining boot slowness was the still-2048² SmallPathAtlas).
* **Partial rendering was never active in the shell:** `ctl_wl.rs`
  always installs a rendering notifier (app frame pacing), and Slint's
  `partial_rendering_state()` returns `None` when
  `has_rendering_notifier` is set. `SLINT_SKIA_PARTIAL_RENDERING=log`
  printed no `repainting`; session 98's `use_partial_rendering()=true`
  was inert. `SLINT_SKIA_FORCE_PARTIAL=1` keeps partial rendering on with
  the notifier (unverified on unit).
* **Subpixel toggle did not stop uploads:** `SLINT_SKIA_SUBPIXEL_OFF=1`
  still uploaded per frame during the shade animation (elided tile
  labels change with animated width → new glyphs).
* **Instrumentation / switches live on `local/work/cheip-os` branch
  `playbook-0.6.42` commit `b246eca`:** GL profiler `glprof.rs`
  (`CHEIP_GL_PROF`, `CHEIP_GL_TRACE`, `CHEIP_GL_PROF_ALWAYS`), glyph
  budget (`CHEIP_SKIA_GLYPH_KB`), `SLINT_SKIA_FORCE_PARTIAL`,
  `SLINT_SKIA_SUBPIXEL_OFF`, banded renderer (`SLINT_SKIA_TILE_BANDS`,
  `SLINT_SKIA_TILE_MIN_PCT`), `SLINT_SKIA_FLUSH=flush|submit|sync`,
  row-repack wrapper (`CHEIP_GL_ROWREPACK`, never triggered in the
  session-99 traces; observed `rl=0 al=1`).
* **Skia patch host-side (cargo-registry build patch, saved
  `local/work/build99/skia-smallpath-env.patch`):**
  `CHEIP_SKIA_SMALL_PATH_KB` overrides the SmallPathAtlas bytes;
  `CHEIP_SKIA_NO_SMALL_PATHS` / `CHEIP_SKIA_NO_ATLAS_PATHS` skip those
  path renderers. Skia builds into `target/.../out/skia/libskia.a` but
  its objects are **bundled in `target/.../deps/libskia_bindings-*.rlib`**
  (backup `.bak-s99`) — patch the source, `ninja -C out/skia skia` with
  a cross wrapper PATH, replace the two rlib members (`ar d`/`ar rcs`),
  relink. `cheip-shell-exp8` (host, md5
  `abf2b508ad0bab7e0edd295192d4bedf`) has the three env strings and is
  ready to deploy; not yet tested on unit.

## 3. THE ONE JOB — verify the atlas shrink on the unit

**Inputs.** Binary `local/work/build99/cheip-shell-exp8` (md5
`abf2b508ad0bab7e0edd295192d4bedf`). Back up/deploy as session 98 did:
copy over ssh (`cat > /tmp/...`; the unit has no sftp-server), back up
`/usr/bin/cheip-shell` and `/var/lib/cheip/shell.env`, install the
binary, write `shell.env`:

```
SLINT_BACKEND=linuxkms-skia-opengl
export SLINT_BACKEND
MESA_LOADER_DRIVER_OVERRIDE=pvr
export MESA_LOADER_DRIVER_OVERRIDE
CHEIP_RENDERER=gpu
export CHEIP_RENDERER
SLINT_SCALE_FACTOR=1.0
export SLINT_SCALE_FACTOR
SLINT_DRM_FLIP=1
export SLINT_DRM_FLIP
CHEIP_SKIA_GLYPH_KB=256
export CHEIP_SKIA_GLYPH_KB
CHEIP_SKIA_SMALL_PATH_KB=512
export CHEIP_SKIA_SMALL_PATH_KB
CHEIP_GL_PROF=1
export CHEIP_GL_PROF
CHEIP_SKIA_FRAME_PROF=1
export CHEIP_SKIA_FRAME_PROF
```

`rc-service cheip-shell restart`; read `/var/log/cheip-shell.log` from the
latest `Using Skia OpenGL renderer` line and
`/run/user/10000/cheip-frames.txt`. `CHEIP_SKIA_SMALL_PATH_KB` mapping:
<512 KiB (e.g. 256) → 512² A8; 512 KiB → 1024×512; 1024 KiB → 1024².
Ask the operator to pull quick settings fully down and open an app.

**What each result means:**

* TEXLOG shows `storage ... ifmt=0x8229` for the SmallPathAtlas at
  1024×512 (or 512²) and uploads `sub ...` expected ≤~160 ms; frames
  have no ≥0.5 s `skia-frame` stall and the panel stays live → success.
  Try `CHEIP_SKIA_SMALL_PATH_KB=256`, then `CHEIP_SKIA_NO_SMALL_PATHS=1`,
  to pick the best; then test `SLINT_SKIA_FORCE_PARTIAL=1` (with and
  without `SLINT_SKIA_TILE_BANDS=8`), and make the Skia patch part of the
  reproducible build before calling Skia the standing renderer (operator
  decision).
* Still ~850–960 ms uploads on a `2048x2048` texture → read the TEXLOG
  `tex=...` line and trace; identify the remaining 2048² atlas (glyph
  budget env mis-read, a second atlas type) and shrink it.
* Uploads fast (~50–160 ms) but a draw still ~305 ms → check
  `glprof`/trace: it is the first draw after a texture upload; verify
  the uploaded texture's dimensions; if it is a 1024/2048 layer or
  path atlas, apply the same shrink or disable that renderer.
* Panel black/garbled or shell crashes → restore FemtoVG immediately
  (`/root/cheip-shell.femtovg-s99.bak`, `/root/shell.env.femtovg-s99.bak`,
  `rc-service cheip-shell restart`) and record the failure.
* Forced partial breaks rendering/clip → keep `SLINT_SKIA_FORCE_PARTIAL`
  off; the atlas shrink alone is the path.

## 3b. Full TO-DO list (carried from session 98, updated)

**A. GPU / desktop**
1. **Atlas shrink verification** (§3) — success: live panel, no ≥0.5 s
   transition freeze; then choose atlas size, make patch reproducible,
   test forced partial + tiling.
2. **7a-cheip-gl** glyph reproducer — lockscreen sequence on fresh GL
   boot, repeated A/B.
3. **7a-browser (Kumo/WebKit)** — run end-to-end on Cheip stack. Needs B5.
4. **7a-a2** heavy-redraw/frame-latency measurement (fps overlay +
   `/run/user/10000/cheip-frames.txt`).

**B. Kernel / browser unblock**
5. **`CONFIG_USER_NS=y`** (`kernel/winchester-7.3.3.config`) → rebuild +
   flash region 0 → verify bwrap → browser opens.
6. **HW buttons DTS node** — QNX live capture (C-session) for
   GPIOs/matrix, then `ti,twl4030-keypad`/`omap4-keypad`/`gpio-keys`
   node; verify `KEY_POWER/VOLUME*` reach Cheip `keys.rs` (trap 377).

**C. Cheip-detection gaps**
7. Battery freeze (`smooth_battery` 2%/min + 2220 mAh Nokia profile over
   bq27541+isl9519).
8. Audio through Cheip (no `DAC1 Volume`; asound/UCM vs bare `pbplay`).
9. Accel/rotate (BMA150 `3-0038` unbound; no IIO accel).
10. Magnetometer calibration (HMC5883L raw-only; capture in QNX session).

**D. Sensors/peripherals still missing**
11. Bluetooth controller open (no `hci0`; stray H4 `0x30`, trap 250).
12. Camera front+back, GPS, FM radio; suspend; smooth video.

**E. Wi-Fi**
13. **7a-wifi** NM autoconnect delay/offline tuning (manual 1–2 s;
    unattended 101 s/timeout = backoff; trap 504).
14. Bad-window association soak.

**F. Packaging / upstreaming**
15. **cheip-shell 0.6.42 apk** from branch `playbook-0.6.42` (now
    includes commit `b246eca`; root pmbootstrap; deploy, keep OTA pin).
16. Device-folder upstream gaps: `install.json` (0xF7/CRC),
    `site/devices.json` (`0fca:8010/8012`), `kernel/*.config`,
    WM8994 `ucm/`. PR = `devices/blackberry-playbook/` + site only.
17. **7a-port-clean** remainder: `dtbs_check` (~273 pre-existing lines);
    **7a-cpu** supply/clamp (G19).
18. **7a-pkg** `pvr-dbmfix` APK for libdbm pitch fix.

**G. Kernel/platform debt**
19. **7a-cpu** CPU supply / 1.35V OPPs + `twl6030_uv_to_vsel` clamp.
20. **7a-affinity** kernel PID-1 affinity fix.
21. **7a-usb** intermittent USB teardown (trap 337).
22. **7a-gem** GEM growth unexplained.
23. **7a-dpms** power-button DPMS binding decision.
24. **7a-mem** memory throughput re-measure.
25. eMMC WRITE-busy stall cause.
26. Touch power/reset GPIOs for cold boots.

**H. Planned QNX reflash session (operator-gated flash)**
27. Live TabletOS capture: buttons (process/GPIOs), BMA150 accel
    ACK/registers, HMC5883L calibration → DTS/drivers from evidence.

**I. Parked (do not start without operator)**
28. BB10 port, PlayBook OS image rebuild, Kumo line, open `powervr_sgx`
    stack (DECISIONS §140).

**Also pending from session 98:** `cheip-shell` 0.6.42-r2 apk,
`CONFIG_USER_NS=y` kernel rebuild+flash (browser/bwrap), NM
autoconnect, upstream gaps, QNX capture session.

## 4. Useful local extracts

* Cheip clone: `local/work/cheip-os`, branch `playbook-0.6.42` head
  `b246eca` (unpushed) — `glprof.rs` + env switches in
  `shell/vendor/i-slint-renderer-skia-1.19.1/`, backend
  `opengl_surface.rs`, `itemrenderer.rs`, `lib.rs`.
* Build: `local/work/build96/build-shell-skia.sh` (needs
  `local/work/bin/ninja` on PATH for Skia; sysroot in
  `/tmp/cheipbuild`, currently a symlink to `local/work/build99` —
  recreate that symlink if `/tmp` was wiped); sysroot and target cache
  live in `local/work/cheip-os/shell/target/`.
* Skia patch: `local/work/build99/skia-smallpath-env.patch` is a
  `diff -u` against the `.orig-cheip` backups in the cargo-registry
  source (`~/.cargo/registry/src/index.crates.io-*/skia-bindings-0.157.0/skia/`);
  ready-to-copy patched files `SmallPathAtlasMgr.cpp.cheip`,
  `PathRendererChain.cpp.cheip`. Rebuild via
  `PATH=local/work/build99/skiabin:local/work/bin:$PATH ninja -C <out/skia> skia`
  (`skiabin/{clang,clang++}` are the cross wrappers; they resolve through
  `/tmp/cheipbuild/wrap`). Rebuilt objects are in
  `local/work/cheip-os/shell/target/armv7-unknown-linux-musleabihf/release/build/skia-bindings-2895b00de66f498c/out/skia/obj/src/gpu/ganesh/`
  (`ops/gpu.SmallPathAtlasMgr.o`, `gpu.PathRendererChain.o`); rlib
  `target/.../release/deps/libskia_bindings-46d849f8d4f80db0.rlib`
  (backup `.bak-s99`) carries the patched objects in `exp8`.
* Experiments/microbenchmarks: `local/work/build99/uploadtime.c` and
  `uploadtime2..12.c` (+ compiled binaries), `cheip-shell-exp8` (md5
  `abf2b508…`), logs `build-exp*.log`, earlier binaries
  `cheip-shell-{base,probe,exp,exp2,exp4,exp5,exp6,exp7}`.
* Unit backups: `/root/cheip-shell.femtovg-s99.bak`,
  `/root/shell.env.femtovg-s99.bak`, older session-98 backups.

## 5. What could not be verified

* **SmallPathAtlas shrink end-to-end** (and the best atlas size /
  `NO_SMALL_PATHS`): *settle with* §3 deploy + operator shade/app test.
* **Forced partial rendering with the notifier** (`SLINT_SKIA_FORCE_PARTIAL`):
  *settle with* §3, check clip correctness and frame stats.
* **Banded progressive renderer** (`SLINT_SKIA_TILE_BANDS`): built but
  never exercised (blocked by partial `None`); test after forcing partial
  or as fallback.
* **0.6.42 shell on unit + r2 apk**: root pmbootstrap build + deploy.
* **Browser after USER_NS fix**: needs kernel rebuild+flash.
* **Glyph reproducer / lockscreen A/B**: on fresh GPU boot.
* **Bad-window association**: soak.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 100 (absolute; Linux-era 94)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, SAFETY.md, STATE.md,
docs/sessions/session-99.md, traps 503-508, DECISIONS 152-153, and
devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack (r5 0x8A551A42, cheip5 hd3), Linux, FemtoVG
live. BOOTCTR 0x25; battery full; wlan0 connected; SSH 172.16.42.1.
Session 99 root-caused the Skia transition freeze to the SGX540 DDK's
whole-texture cost on glTexSubImage2D to already-drawn textures plus the
first draw afterwards (update + draw: 512² ~125 ms, 1024² ~450 ms, 2048²
~1.2 s). Skia's glyph atlas
and its hard-coded 2048² SmallPathAtlas were the two 2048² R8 textures.
CHEIP_SKIA_GLYPH_KB=256 cut glyph uploads 850 ms -> 50 ms; the
SmallPathAtlas patch (CHEIP_SKIA_SMALL_PATH_KB, CHEIP_SKIA_NO_SMALL_PATHS)
is built into host local/work/build99/cheip-shell-exp8 (md5 abf2b508…),
not yet verified. Partial rendering was disabled by the shell's rendering
notifier (SLINT_SKIA_FORCE_PARTIAL re-enables; untested).

THE ONE JOB: deploy cheip-shell-exp8 (backup FemtoVG /usr/bin/cheip-shell
and shell.env first) with SLINT_BACKEND=linuxkms-skia-opengl,
CHEIP_SKIA_GLYPH_KB=256, CHEIP_SKIA_SMALL_PATH_KB=512 (then 256 /
CHEIP_SKIA_NO_SMALL_PATHS=1), CHEIP_GL_PROF=1, CHEIP_SKIA_FRAME_PROF=1;
operator shade/app transition test; success = live panel, no >=0.5 s
freeze in skia-frame log, /run/user/10000/cheip-frames.txt.  Decision
table and restore commands in HANDOFF §3.  Then test
SLINT_SKIA_FORCE_PARTIAL=1.  Also queued: CONFIG_USER_NS=y kernel,
cheip-shell 0.6.42-r2 apk, QNX capture, NM autoconnect, upstream gaps.

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0 after pkexec chmod 666.
SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot.

DO NOT: deploy SLINT_SKIA_NO_FLUSH (black panel); stop
tinydm-equivalents without asking; unbind pvrsrvkm live; use /tmp for
build trees; judge Wi-Fi in seconds.

WRAP-UP: operator decides stop; record bench state from media, write
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS,
verify tools/docs_audit.py + tools/tests/test_offline.py, commit
privately and publish snapshot (REPO-MANAGEMENT.md).

Read the document files in full.
```
