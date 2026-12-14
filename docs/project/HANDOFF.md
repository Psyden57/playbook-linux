# Handoff — session 98 (absolute) → session 99

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 99 = Linux-era 93**, written at the
session-98 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 98, one line each:** manual Wi-Fi connects are 1–2 s in both
> scan arms (unattended autoconnect is NM backoff, trap 504); the clean
> stack's GPU was **bare drivers** (gallium/llvmpipe) and is now the full
> pvrports closed stack, verified `PowerVR SGX 540` cold; the operator
> drove FemtoVG — laggy/choppy with lockscreen glyph damage — and the
> GPU renderer stays live as the development target (DECISIONS §152);
> the 0.6.40 drift was the OTA repo added by `postmarketos-ui-cheip`.

> **THE ONE JOB NEXT: paced Skia flushing** — `ctx.flush()` costs
> 126–2900 ms/frame on this DDK (the freezes); skipping it = black
> panel (unsubmitted work). Defer/batch the flush (submit without
> per-frame sync) and re-measure transitions. Plus, in the planned
> QNX reflash session: buttons/accel/magnetometer live capture.
> Kernel: `CONFIG_USER_NS=y` (browser/bwrap). Secondary: NM
> autoconnect delay, `cheip-shell` r2 apk, upstream gaps.

## 0. Documents to follow (read these first)

* Cheip upstream porting docs: `local/work/cheip-os/docs/PORTING.md`,
  `docs/OTA.md`, `docs/DEVELOPMENT.md`; reference device folder
  `local/work/cheip-os/devices/samsung-jflte/`.
* This repo: `docs/project/SAFETY.md` (before any write),
  `docs/project/STATE.md`, `docs/sessions/session-98.md` (full evidence),
  traps **503–505**, DECISIONS **§152**. Device hardware matrix:
  `devices/blackberry-playbook/device.json` + README "Hardware status".

Our divergences from PORTING.md (documented in the device README): no
fastboot/pmbootstrap-flash (CRC chainloader + pre-OS 0xF7 flasher,
`flash_method="none"`), kernel built by pmbootstrap but wrapped by
`tools/build_kernel_image.py`, initramfs embedded at kernel build time.

## 1. Bench state at the session-98 close (measured)

| item | value |
|---|---|
| region 0 | **crc `0x8A551A42`** — r5 kernel (`7.3.3 #6-winchester SMP`); unchanged |
| region 1 | **`fe1037c2…`** (64 MiB @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs + session-98 apk installs (see below); way back `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (`5d3eac8f…`) |
| `BOOTCTR_FCTRY` | **`0x26`** (`pbrpmb: topup: 0x26 >= threshold 0x1e, no write`, wrap-up boot) |
| OS/session | **Linux**, clean Cheip stack; shell patched 0.6.34 (`fe2e9dca…`, A9) on **linuxkms-femtovg (GPU)** — laggy dev target. Skia builds exist host-side only; **do not deploy no-flush** (black panel). Cheip 0.6.42 rebase is branch `playbook-0.6.42` in the local clone (unpushed, needs r2 apk) |
| GPU | **closed pvrports stack installed (fresh r2 builds)**: `libglvnd-1.6.0-r2`, `mesa-pvr-dri-classic-21.3.9-r1` (+0002), `sgx-ddk-um/-openrc/-ti443x-1.17.4948957-r2`; `sgx-ddk-um` service started; `GL_RENDERER: PowerVR SGX 540`, 0 `PVR_K:(Error)` cold |
| `wlan0` | **connected** to `TeleCentro-AW` (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24` |
| console | **SSH `172.16.42.1`** (host adds `172.16.42.2/24` to `enp8s0f3u1i2`); dropbear launched by `cheip-remote`; ACM shell `/dev/ttyACM0` fallback |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Full, 100 %, ~4.13 V (4.153 V at session-98 close; 4.136 V live check) |

**No restore is needed.** Device-side session-98 installs/backups:
`/usr/bin/cheip-shell` = FemtoVG `fe2e9dca…` (backups
`/root/cheip-shell.femtovg-s98.bak`, `/root/cheip-shell-0.6.40-r0.bin`),
`/usr/libexec/cheip/cheip-helper` = 0.6.42-rebased helper (backup
`/root/cheip-helper.pre042.bak`), `/var/lib/cheip/shell.env` = FemtoVG
(backup `/root/shell.env.femtovg-s98.bak`; software backup
`/root/shell.env.software-s98.bak` — revert only on operator request),
`/root/gpu-backup-s98/` (gallium lib backups), Skia test binaries in
unit `/tmp/cheip-shell-skia*` (do not deploy no-flush), `/tmp/pvrbench3`,
`/tmp/pvrclear` (unit /tmp; wiped on reboot).

## 2. What session 98 established (do not re-derive)

* **Manual association is 1–2 s; autoconnect delay is NM backoff**
  (101 s / 194 s timeout unattended, no auth in dmesg). Directed scan
  does not discriminate. Judge connects from verified state 30, never
  by substring or cached `iw scan` (trap 504).
* **Bare-driver GPU trap (503):** kernel bound ≠ userspace. The fix is
  the pvrports apk set, installed as apks; loose-file swaps lose to
  glvnd. Pins byte-identical to upstream except our 0002.
* **Operator GPU verdict:** FemtoVG works, laggy/choppy, lockscreen
  glyph damage believed present — 7a-cheip-gl is not catacomb-specific.
  GPU renderer is the dev target; do not revert to software unasked.
* **Skia profiled (DECISIONS §152 addendum):** idle spin fixed by the
  pacer; components draw 7–27 ms; per-frame `ctx.flush()` 126–2900 ms =
  transition freezes; skipping flush = black panel (unsubmitted work).
  Partial rendering helps steady-state only. FemtoVG stays live.
* **Browser dead:** `CONFIG_USER_NS` unset → bwrap fails → exits at
  start (`browser closed at start` in log). Kernel config fix owed.
* **0.6.40 settled:** OTA repo added by `postmarketos-ui-cheip`
  post-install; pin our A9 binary + `/etc/hosts` OTA pin. Live shell
  is still the 0.6.34 FemtoVG build (`fe2e9dca…`); the 0.6.42 Skia
  rebase is unpushed branch `playbook-0.6.42` (host builds only).
* **Hardware matrix** is in `device.json` — kernel-works vs
  Cheip-detects kept apart (operator correction). Magnetometer and
  Bluetooth are **missing** (uncalibrated/unused; no `hci0`); accel has
  no IIO device on this stack. BT core loads, controller open blocked
  (trap 250); no camera/GPS/FM driver.

## 3. THE NEXT JOB — paced Skia flushing (one variable)

**Measured (session 98):** components draw 7–27 ms; `ctx.flush()`
126–2900 ms/frame = the freezes; skipping flush = black panel
(Ganesh never submits). **Experiment:** defer/batch the flush in
`render_components_to_canvas` (e.g. flush every N frames, or
`flushAndSubmit` with deferred completion if skia-safe exposes it),
keep partial rendering on. Inputs: branch `playbook-0.6.42` head
(`dfe90e5`, sub-timings in log), unit on FemtoVG now. Metrics:
frame stats (`render/present/worst/cpu/blocked/interval` in
`/run/user/10000/cheip-frames.txt`), operator transition test
(shade/app-open), panel-black check. Success = transitions with no
≥0.5s freeze and a live panel; then Skia becomes the standing renderer.

**Cheip-detection gaps (kernel works, shell wrong — see device.json):**
1. Battery freeze: `smooth_battery` 2 %/min + 2220 mAh Nokia profile over
   bq27541 + isl9519 gauges. Fix the gauge source/profile for PlayBook.
2. Audio through Cheip: card enumerates, no `DAC1 Volume`, asound/UCM
   unverified. Compare bare-Linux `pbplay` vs Cheip playback.
3. Accel/rotate: no `in_accel_x_raw` device on the clean stack (no
   BMA150 registered; only gyro+mag). Establish whether the accel chip
   is present/probeable before touching rotate.
4. Hardware buttons (power/vol/play-pause): MISSING in kernel too —
   `omap4-keypad` probe fails (-22, rows/cols unspecified), no DTS
   keypad/gpio-keys node; Cheip `keys.rs` is ready but sees no device
   (trap 377). Find button GPIOs in the 1917 reference, add the node.

**Also pending:** `CONFIG_USER_NS=y` kernel rebuild+flash (browser/
bwrap dead without it; line in `kernel/winchester-7.3.3.config`);
`cheip-shell` 0.6.42-r2 apk (root build, branch `playbook-0.6.42`);
NM autoconnect delay (`7a-wifi`); upstream gaps (`install.json`,
`site/devices.json` `0fca:8010/8012`, `dtbs_check`); QNX reflash
session for buttons/accel/magnetometer live capture.

**Cost:** bench runs only; no flash needed.

## 3b. Full TO-DO list (operator-reviewed, session 98 close)

One job at a time (§3 first). Items cross-ref ROADMAP ids.

**A. GPU / desktop**
1. Paced Skia flushing (§3) — success: live panel, no ≥0.5s transition freeze.
2. **7a-cheip-gl** glyph reproducer — lockscreen sequence on fresh GL boot, repeated A/B, frame capture if readback added.
3. **7a-browser (Kumo/WebKit)** — render target fixed (session 90); run end-to-end on Cheip stack. Needs B5 first.
4. **7a-a2** heavy-redraw/frame-latency measurement (fps overlay + `/run/user/10000/cheip-frames.txt`).

**B. Kernel / browser unblock**
5. **`CONFIG_USER_NS=y`** (`kernel/winchester-7.3.3.config`) → rebuild + flash region 0 → verify bwrap → browser opens. Currently `# CONFIG_USER_NS is not set`; bwrap fails, browser exits at start.
6. **HW buttons DTS node** — live QNX capture (C-session below) for GPIOs/matrix, then `ti,twl4030-keypad`/`omap4-keypad`/`gpio-keys` node + keymap; verify `KEY_POWER/VOLUME*` reach Cheip `keys.rs` (trap 377).

**C. Cheip-detection gaps** (kernel works, shell wrong — detail in §3)
7. Battery freeze (`smooth_battery` 2%/min + 2220mAh Nokia profile).
8. Audio through Cheip (no `DAC1 Volume`; asound/UCM vs bare `pbplay`).
9. Accel/rotate (BMA150 `3-0038` unbound; no IIO accel).
10. Magnetometer calibration (HMC5883L raw-only; capture in QNX session).

**D. Sensors/peripherals still missing**
11. Bluetooth controller open (no `hci0`; stray H4 `0x30`, trap 250) → ship l2cap/sco/rfcomm/hidp; LE enable if exists.
12. Camera front+back, GPS, FM radio; suspend; smooth video. (FM = forward-port removed `wl128x`; GPS = LKML patch or reference path.)

**E. Wi-Fi**
13. **7a-wifi** NM autoconnect delay/offline tuning (manual 1–2s settled; unattended 101s/timeout = backoff). Closes <~30s unattended.
14. Bad-window association soak (AP vanishing; session-97 1–5min window, unmeasured since).

**F. Packaging / upstreaming**
15. **cheip-shell 0.6.42 apk** from branch `playbook-0.6.42` (root pmbootstrap; pmaports still 0.6.34-r2 — update tarball/patches); deploy, keep OTA pin.
16. Device-folder upstream gaps: `install.json` (0xF7/CRC), `site/devices.json` entry (`0fca:8010/8012`), `kernel/*.config` in-folder, WM8994 `ucm/`. PR = `devices/blackberry-playbook/` + site only.
17. **7a-port-clean** remainder: `dtbs_check` (~273 pre-existing lines); **7a-cpu** supply/clamp (see G19).
18. **7a-pkg** `pvr-dbmfix` APK for libdbm pitch fix (currently loose `.so`).

**G. Kernel/platform debt (ROADMAP carried)**
19. **7a-cpu** CPU supply / 1.35V OPPs + `twl6030_uv_to_vsel` clamp.
20. **7a-affinity** kernel PID-1 affinity fix (replace inittab line).
21. **7a-usb** intermittent USB teardown (trap 337) — capture before drop.
22. **7a-gem** GEM growth unexplained (84 obj/166MiB @5h vs 8/14.7MiB fresh).
23. **7a-dpms** power-button DPMS binding decision (neutralise in next image?).
24. **7a-mem** memory throughput re-measure (old figure single-core).
25. eMMC WRITE-busy stall cause (no CMD6; `barrier=0` workaround stands).
26. Touch power/reset GPIOs for cold boots (GPIO1_14/GPIO4_8 nicety).

**H. Planned QNX reflash session (operator-gated flash)**
27. Live TabletOS capture: buttons (which process/GPIOs), BMA150 accel
    ACK/registers, HMC5883L calibration — then DTS/drivers from evidence.

**I. Parked (operator-decided; do not start without say-so)**
28. BB10 port, PlayBook OS image rebuild, Kumo line, open `powervr_sgx` stack (DECISIONS §140).

## 4. Useful local extracts

* Device folder: `devices/blackberry-playbook/` — README (hardware
  matrix), `device.json`, APKBUILD (firmware deduped session 98),
  `kernel/0001–0010 + 0900`, `bindings/`.
* pvrports: upstream `https://gitlab.com/pvrports/pvrports` (pins in
  `local/work/nura/pmaports/main/{mesa-pvr-dri-classic,sgx-ddk-um}`);
  fresh r2 apks in `local/work/nura/work/packages/edge/armv7/`
  (installed on unit); older `local/work/apks-pvr/` r1 set is fallback.
* Cheip clone: branch `playbook-0.6.42` (commits `958bd1e` rebase,
  `dbb9ab9` partial, `cdc316f` sub-timings, `dfe90e5` no-flush toggle);
  build via `local/work/build96/build-shell-skia.sh` (needs
  `local/work/bin/ninja` on PATH; sysroot in `/tmp/cheipbuild/`).
* Device package GPU deps: `device/community/device-blackberry-playbook`
  `depends=` now includes the pvr set (espresso7 pattern).

## 5. What could not be verified

* **Paced flush** (submit without per-frame sync, live panel):
  *Settle with:* §3 variants + operator transition test.
* **Bad-window association** (AP vanishing): *Settle with:* soak then.
* **0.6.42 shell on unit** (FemtoVG build from new branch + apk):
  *Settle with:* root pmbootstrap build + deploy.
* **Glyph reproducer**: lockscreen on a fresh GPU boot, then A/B.
* **Browser after USER_NS fix**: needs kernel rebuild+flash first.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 99 (absolute; Linux-era 93)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md, SAFETY.md, STATE.md,
docs/sessions/session-98.md, traps 503-505, DECISIONS 152, and
devices/blackberry-playbook/device.json (hardware matrix).

WHERE IT STANDS. Clean stack (r5 0x8A551A42, cheip5 hd3). Wi-Fi manual
connects 1-2 s; unattended autoconnect ~100 s+ (NM backoff, trap 504).
GPU: closed pvrports userspace installed and cold-verified
(GL_RENDERER PowerVR SGX 540, 0 PVR_K errors); shell LIVE on
linuxkms-femtovg as the dev target — operator-verified laggy/choppy
with lockscreen glyph damage. Do NOT revert to software unasked.
BOOTCTR 0x26; battery full.

THE ONE JOB (HANDOFF §3): paced Skia flushing. Components draw is
7-27ms; per-frame ctx.flush() is 126-2900ms = the freezes; skipping
flush = black panel. Defer/batch flush, keep partial rendering,
measure transitions (frame stats in /run/user/10000/cheip-frames.txt).
Unit is on FemtoVG now. Also: CONFIG_USER_NS=y kernel (browser dead
without it), cheip-shell 0.6.42-r2 apk, QNX capture session
(buttons/accel/magnetometer), NM autoconnect, upstream gaps.

BENCH: SSH root@172.16.42.1 (host adds 172.16.42.2/24 to
enp8s0f3u1i2 first); ACM /dev/ttyACM0 after pkexec chmod 666.
SAFETY: agent never writes RPMB; NVRAM read-only; one variable/boot.

TRAPS 503-505: bound pvrsrvkm without userspace = llvmpipe (check
GL_RENDERER); autoconnect != association (verify state 30, exact
match); dlopen GL from libGLESv2.so.2 not eglGetProcAddress on amber.

DO NOT: deploy SLINT_SKIA_NO_FLUSH (black panel); stop
tinydm-equivalents without asking; unbind pvrsrvkm live; use /tmp for
build trees; judge Wi-Fi in seconds.

WRAP-UP: operator decides stop; record bench state from media, write
session note, update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS,
verify tools/docs_audit.py + tools/tests/test_offline.py, commit
privately and publish snapshot (REPO-MANAGEMENT.md).

Read the document files in full.
```
