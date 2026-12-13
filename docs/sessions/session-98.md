# Session 98 (absolute) — Wi-Fi A/B answered; GPU bare-drivers found and pvrports installed; Skia profiled (flush = freezes, no-flush = black panel); 0.6.42 rebase; hardware matrix corrected

> Numbering: absolute 98 = Linux-era 92 (see `NUMBERING.md`).

Date / span: 2026-12-12
Unit state at the end: **Linux** clean stack — region 0 r5 kernel
(`7.3.3 #6-winchester`, crc `0x8A551A42` recomputed from
`local/work/build96/imgpmb5/kernel.img` this session, LoadEnd
`0x80B16654`, magic `0xD7C82D1F`) + `cheip5` hd3 rootfs (no flash this
session; media unchanged since session 97) + session-98 apk installs;
FemtoVG shell (`fe2e9dca…`) live on the GPU; `wlan0` connected
(TeleCentro-AW, `192.168.0.232`); `BOOTCTR_FCTRY 0x26` (live at wrap-up
boot); battery Full 100 %, 4.127 V. SSH `172.16.42.1` (host must add
`172.16.42.2/24` to `enp8s0f3u1i2`). **No restore required.**

## Goal of this session

HANDOFF §3 (session 97): make Wi-Fi discovery/association reliable
(full-band vs directed scan A/B), finish the `cheip-shell` 0.6.34-r2 apk
+ version pin, audit the device folder against Cheip `PORTING.md`, and
get GPU graphics working well. The operator added: hardware-buttons
tracking, from-scratch pvrports builds, Skia fix attempt, Cheip 0.6.42
update.

## Confirmed (measured, read in a file, or seen on the bench)

* **Wi-Fi manual association is 1–2 s in both arms; unattended
  autoconnect delay is NM backoff, not the channel/radio** [unit
  `/tmp/wifi_ab3.log` + `/tmp/wifi_soak2.log` (wiped on reboot; values
  quoted here): 6/6 cold connects from verified `GENERAL.STATE 30` in
  1–2 s (3 full-band, 3 ch11-pinned, 0 FW watchdogs, real
  `authenticated → Association completed` in dmesg each time); soak:
  full-band autoconnect 101 s, pinned timeout 194 s with no auth
  attempt in dmesg, manual `connection up` instant after]. Directed-scan
  policy **not** adopted. Trap 504.
* **0.6.40 origin settled** [upstream
  `packaging/postmarketos-ui-cheip/postmarketos-ui-cheip.post-install`
  adds the OTA repo `https://cheipstudio-cmyk.github.io/cheip-os/ota/stable`
  at install; rootfs apk then selected newest `cheip-shell`]. Pin stands:
  A9 0.6.34-r2 binary (`fe2e9dca…`, verified on-unit `md5sum` this
  session) + `/etc/hosts` OTA pin. The r2 **apk** still needs a root
  pmbootstrap build (queued; binary unaffected).
* **The clean stack's GPU was bare drivers (trap 503)** [live unit:
  `pvrsrvkm` bound, `renderD129` present, but `apk info` showed only
  gallium mesa — no `libGLESv2_PVR_MESA`, no `libEGL_amber`, no
  `pvr_dri.so`; bench reported `GL_RENDERER: llvmpipe`]. Loose-file
  swaps of amber libs do **not** wire it (glvnd keeps gallium).
* **Closed pvrports stack installed twice and cold-verified** [first
  from `local/work/apks-pvr/` (r1), then operator-built from scratch
  r2 (`sgx-ddk-um*-1.17.4948957-r2.apk`, `mesa-pvr-dri-classic-21.3.9-r1`
  with our 0002 patch, built 18:49–18:50); `apk add --allow-untrusted`;
  `GL_RENDERER: PowerVR SGX 540`; `pvrclear PASS`; `UM/KM DDK match
  [ OK ]`; 0 `PVR_K:(Error)`; survives cold reboot (measured session
  close boot)]. Pins byte-identical to pvrports upstream
  (https://gitlab.com/pvrports/pvrports) except our 0002 gbm patch.
  Device package `depends=` now carries the set (espresso7 pattern);
  duplicate `wl128x-fw-{4,5}-sr.bin` dropped (byte-identical to upstream
  linux-firmware, md5-verified) — only per-unit `wl128x-nvs.bin` stays.
* **Operator drove FemtoVG on the clean stack: works, laggy/choppy,
  believed lockscreen glyph damage** [operator observation; log
  `backend linuxkms-femtovg, renderer GPU`, 0 PVR errors]. Reproduces
  session 95; 7a-cheip-gl is not catacomb-specific. DECISIONS §152.
* **Skia idle spin root-caused and fixed:** `FramePacer::defer()`
  returned “draw now” at fixed-60/60Hz, so the animation re-arm looped
  at full CPU [measured: Skia main thread state R, `wchan=0`,
  436–1021 ticks/10–15s idle → after enforcing panel interval in
  `defer()`: 8–12 ticks/10s, state S in epoll]. Fix in
  `display.rs`, committed on local branch `playbook-0.6.42`.
* **Skia transition freezes root-caused to `ctx.flush()`:** sub-timings
  added to `render_components_to_canvas` measured **components draw
  7–27 ms** vs **flush 126–900 ms avg, worst 2867 ms** [shell log
  `skia-prof:` lines; frame stats `render 31–678 ms, cpu ≈ render,
  blocked only ~20 ms`]. Skipping flush (`SLINT_SKIA_NO_FLUSH=1`)
  collapses frames to **render 14.2 ms, worst 26.4 ms, blocked 0.5 ms**
  [frame stats] — **but the panel goes black** (operator observed
  twice, incl. after reboot): Ganesh work is never submitted without
  the flush on this stack, `swap_buffers` alone does not submit it.
  **Do not redeploy no-flush.** Final state reverted to FemtoVG
  (`fe2e9dca…`, verified live; backups `/root/cheip-shell.femtovg-s98.bak`,
  `/root/shell.env.femtovg-s98.bak`).
* **Partial rendering helps steady-state only:** enabling
  `use_partial_rendering=true` for OpenGL dropped steady frames to
  render 12.5 ms / worst 24 ms [frame stats], but transition (full-dirty)
  frames still spiked to seconds via flush. Both fixes together are
  needed; neither alone suffices.
* **Browser exits at start: `CONFIG_USER_NS` unset** [unit
  `/run/user/10000/cheip-app-browser.log`: `bwrap: Creating new
  namespace failed` → dbus-proxy fails → browser dies; shell logs
  `browser closed at start` + spurious `kill -6396` (dead group);
  `zcat /proc/config.gz`: `# CONFIG_USER_NS is not set`, `unshare
  --user` → EINVAL]. Fix: enable `CONFIG_USER_NS=y` (kernel rebuild +
  flash, operator-gated) — also unblocks other bwrap apps.
* **Hardware matrix corrected** [live session-98 audit + operator
  bare-Linux record]: kernel-works = display, touch, USB, backlight,
  status LED, Wi-Fi (flaky), audio speakers+headphones, charging
  (ISL9519+TWL6030), gyroscope (MPU3050 live IIO), light/temp/cpufreq,
  GPU hardware. **Missing:** magnetometer in usable form (HMC5883L
  reads raw but uncalibrated), Bluetooth (no `hci0`), cameras, GPS, FM,
  modem, suspend, `gpu-ui`, smooth video, **accelerometer** (BMA150
  node `3-0038` exists, **no driver bound** — only input/misc
  `bma150.ko` joystick driver present, no IIO accel; Cheip rotate needs
  `in_accel_x_raw`), **hardware buttons** (power/vol/play-pause: no
  input device; `omap4-keypad` probe fails -22 rows/cols unspecified,
  no DTS keypad/gpio-keys node; trap 377). Cheip-detection gaps
  (kernel ok, shell wrong): battery freeze (`smooth_battery` 2%/min +
  2220 mAh Nokia profile over bq27541+isl9519), audio-through-Cheip
  (card enumerates, no `DAC1 Volume`, asound/UCM unverified),
  rotate (no accel). Full matrix in `devices/blackberry-playbook/device.json`.
* **Cheip updated to 0.6.42 locally** [branch `playbook-0.6.42`, commits
  `590a342` (rebase: wifi-retry in Rust root path + `cheip-helper`,
  pacer, stats to `$XDG_RUNTIME_DIR`, gbmdisplay stencil restore),
  `dbb9ab9` (partial rendering), `cdc316f` (sub-timings), `dfe90e5`
  (no-flush toggle); **not pushed**]. Upstream backend diff 0.6.34→0.6.42
  is small and contains no pacing fix.
* **Region 0 CRC recomputed this session:** `0x8A551A42`, LoadEnd
  `0x80B16654`, magic `0xD7C82D1F` [host Python reparse of
  `local/work/build96/imgpmb5/kernel.img`, match=True]. Region 1/hd3
  unchanged (no flash this session).

## Inferred (reasoning from evidence, not directly measured)

* Manual-connect speed while AP healthy says little about session 97's
  1–5 min window (AP-visibility dependent, trap 502). Strength: moderate.
* FemtoVG steadiness vs Skia freezes is a frame-cost difference, not a
  pacing difference: same pacer/present path, FemtoVG partial frames
  are cheap, Ganesh full-dirty + flush are not. Strength: high
  (sub-timings measured components vs flush separately).
* No-flush black panel = unsubmitted Ganesh work (stats record renders
  that never present). Strength: high (operator saw black twice with
  healthy stats; FemtoVG revert restores panelplugins immediately).

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Directed scan will fix association." Killed by:** 6/6 manual
  connects 1–2s both arms; unattended delay shows *zero* auth attempts.
* **"Loose-file amber swaps wire the GPU." Killed by:** glvnd kept
  selecting gallium; bench stayed llvmpipe until apk set replaced mesa.
* **"A 64×64 FBO bench is representative." Killed by:** barrier elides
  (1.6ms vs 40ms); fill control exposed it (trap 505 class).
* **"Skia is smooth because other devices are." Killed by:** other
  devices run Skia-*mdp* (not plain-KMS opengl) and the Lumia path
  differs; plain-KMS Skia here flushes per frame at 126–2900ms.
* **"Pacer fix alone fixes Skia." Killed by:** after fix, transition
  frames still 300–678ms CPU — pacer can't defer when one frame
  exceeds the interval; flush was the cost.
* **"No-flush is the fix." Killed by:** black panel (twice) despite
  perfect stats — renders recorded, never submitted.
* **"is `hci` sensor/accel works because module loads / IIO files
  exist." Killed by:** BMA150 node with no driver bound; HMC5883L raw
  counts without calibration; no `hci0` despite `bluetooth` module.

## Unknown / open questions

* **Paced flush for Skia** (flush every N frames / defer sync without
  black panel): *settle with* Ganesh submit analysis + one transition
  test each variant. *Session 99 candidate.*
* **Bad-window association** (AP vanishing): soak during a bad window.
* **`cheip-shell` r2 apk** (0.6.42-based now): root pmbootstrap build.
* **Buttons/accel/magnetometer in QNX:** live TabletOS `pidin` +
  sensor reads during the planned reflash session (next session per
  operator: buttons + magnetometer + accel capture together).
* **Glyph reproducer** on GL: lockscreen fresh-boot sequence, then A/B.
* **`CONFIG_USER_NS=y`** kernel rebuild/flash (browser + bwrap apps).

## Superseded / uncertain

* HANDOFF §3 directed-scan hypothesis — superseded by trap 504.
* "Clean-stack GPU works" (gallium era) — superseded by trap 503.
* DECISIONS §148 “stay on software” — operator-overridden: GPU is the
  dev target (FemtoVG live; Skia pending paced-flush fix).

## Artefacts produced

* Device: `device.json` (10 works / 11 missing, kernel-vs-Cheip split),
  README hardware-status section, APKBUILD firmware dedup (r3 sources),
  pmaports `device-blackberry-playbook` GPU `depends=`.
* Cheip clone branch `playbook-0.6.42` (4 commits, unpushed): wifi retry
  (Rust+helper), pacer panel-interval, frame stats, stencil restore,
  partial rendering, sub-timings, no-flush toggle (default OFF).
* Builds (host `/tmp/cheipbuild/`): skia 0.6.34 variants (rejected),
  skia 0.6.42 (`31fbd5bd…`), skia6 partial (`5ff6014c…`), skia7 prof
  (`cc2792ef…`), skia8 no-flush (`a306dd39…`) — deploy only via
  `/usr/bin/cheip-shell` swap with backups; unit backups in
  `/root/gpu-backup-s98/`, `/root/cheip-shell.femtovg-s98.bak`.
* Apks: fresh pvrports r2 set + mesa-pvr in
  `local/work/nura/work/packages/edge/armv7/` (installed on unit).
* Runner: `local/work/build96/run-build-pvrports.sh` (gitignored local/).
