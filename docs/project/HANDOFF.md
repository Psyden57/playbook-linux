# Handoff — session 95 (absolute) → session 96

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 96 = Linux-era 90**, written at the
session-95 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 95 RESULT: the unit is whole and online again, the renderer question
> is measured with a barrier that actually works, and the 67-file kernel patch is
> split by purpose into `devices/blackberry-playbook/` and builds without the
> debug patch.**
>
> **Done:** the 215 packages session 94 purged are **restored** offline from the
> host cache and then online; the unit boots into the Cheip session with dbus,
> NetworkManager, wpa_supplicant, chrony and audio with **no manual steps**, and
> has internet.  The renderer question was re-measured — session 94's numbers
> were `glFinish`-timed and `glFinish` **does not wait for FBO work** on this DDK
> — and answered: **0.133 ms/path for femtovg, 0.0126 ms/element batched**, i.e.
> batching is the cure, and a Ganesh prototype is the next step (not a build).
> The port is split into six patches, all 67 files assigned and **disjoint**; the
> production series (0001–0005) **applies with no `0900`, contains no `pb_`
> reference, and builds a zImage** from pristine 7.3.3.  Records:
> `docs/sessions/session-95.md`, DECISIONS §148, traps 483/486/487.
>
> **WI-FI IS FIXED — and it was userspace, not the firmware (trap 487).**  The
> intermittent association failure (`authenticating -> disconnected` in ~20 ms →
> `ssid-not-found` at signal 97–100) was **NetworkManager randomising the Wi-Fi
> MAC for every scan** — its default, since the unit had no
> `NetworkManager.conf`.  On `wl12xx` a MAC change restarts the firmware, which
> then trips **its own watchdog** (`ERROR HW watchdog interrupt received!` →
> `pc: 0xc0011d80` → reload); the reload killed the association.  Fixed by
> `rootfs/cheip/99-playbook-wifi.conf` (**`wifi.scan-rand-mac-address=no`**,
> `cloned-mac-address=permanent`), deployed: **2/5 → 11/11 associations**, and a
> wedged activation now recovers **without** `reboot -f`.  **5 GHz remains
> unusable** (channels 149–153 are `NO_IR` under `country=00`, no
> `regulatory.db`), so only the 2.4 GHz AP associates.  **Residual, different
> fault:** a cold boot still takes **~2 minutes** to associate unattended (four
> auth attempts), and the one remaining panic comes *after* an auth timeout — so
> it is a consequence.  Do not re-open the MAC question; see trap 487.

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  Linux, the root, the display, the peripherals, SSH, and a desktop are
**done**; the desktop is **Cheip OS** on the **software** renderer.

**Where it stands (session 95 close).**  Everything the project had is working
again, and the two open engineering items are now *sharply* defined:

1. **The renderer.**  The measurement says the GPU cost is per draw/state and
   batching fixes it, but the batched floor is a floor for *one paint class*.
   **Decide it with a Ganesh prototype** (`7a-cheip-renderer`).
2. **The port.**  Split and building without the debug patch.  **Two tasks
   remain before submission** (`7a-port-clean`): move `0005`'s ordinary
   `pr_debug()` tracing into `0900`, and fix the wl12xx recovery loop.

Plus the two carried items: the **intermittent glyph/icon defect** (`7a-cheip-gl`,
needs a reproducer, trap 485).

## 0a. What session 95 did, in the order it matters

### The system stack is restored, and the recipe was missing one package

`dbus` + `dbus-openrc` alone are **not** enough: the system bus comes up and
`nmcli` answers, but `wlan0` stays `unavailable` because every D-Bus
*activation* fails.  The missing package is **`dbus-daemon-launch-helper`** (its
own package, item 8/215 — it provides
`/usr/libexec/dbus-daemon-launch-helper`, the `<servicehelper>` in
`system.conf`).  The error names the *service*, not the helper:
`Activated service 'fi.w1.wpa_supplicant1' failed: Failed to execute program ...
No such file or directory`, while `/sbin/wpa_supplicant` runs fine.

**Two more things that will bite a reader of the old recipe (both in trap 483):**
the OpenRC service is **`networkmanager`, lowercase** (`rc-service
NetworkManager` does not exist); and **`apk`'s trailing `1 error` is the
`postmarketos-mkinitfs` trigger** failing to find a `/boot` kernel — it prints
with nothing to do and is harmless, and it is the same phrase that was skimmed in
session 94.  `/etc/runlevels/default/rfkill` is deleted: the kernel has **no
`CONFIG_RFKILL`**, so it can never resolve.

### The renderer question, re-measured properly

**`glFinish` is not a barrier for FBO work on this DDK** (trap 486): 12.3 Mpix of
fill that costs 30–40 ms as 20 draws "finished" in **0.0 ms** as one indexed draw.
So every batched number in the session-94 record was a **lower bound**, in the
direction that would have blessed Skia unexamined.  With a `glReadPixels`
barrier, barrier-time measured and amortised over 8 repetitions, median of 5
runs, over the same 400 quads and same VBO:

| arm | per frame | per element |
|---|---|---|
| femtovg's real `concave_fill` | **427 ms** | **0.133 ms/path** |
| batched (one upload, one state set, one indexed draw) | **5.1 ms** | 0.012 ms |
| fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

`0.133 ms/path × ~2 500 paths ≈ 3 fps`, reproducing session 94 from first
principles.  **Diagnosis: per draw/state, so batching is the cure.**  But 5 ms is
400 same-paint rects; a real UI is many paint classes plus text, and Skia pays
C++ prep on a 2-core 1 GHz A9.  **The next step is a Ganesh prototype measured
end-to-end, not a build** — DECISIONS §148, `tools/bench/gpu/README.md`.

### The port is split by purpose

`devices/blackberry-playbook/` now holds `0001-board-dts`, `0002-new-drivers`,
`0003-generic-fixes`, `0004-display`, `0005-board-hacks` and
`0900-debug-instrumentation`, plus `device.json` and a README.  **67 files, all
assigned, assignments disjoint.**  See that directory's README for the totals and
the reasoning.

**The hard part, and the one thing not to undo:** `0005` originally carried 30
lines of `pb_event()` tracing that only `0900` defines, so the production series
**did not build** without the debug patch.  Those lines were removed (tracing,
not behaviour), and it is **verified** that `0001`–`0005` apply to pristine 7.3.3
with no `0900`, contain no `pb_event`, keep every functional board hack, and
still accept `0900` on top.  **Do not regenerate `0005` from the original patch**
without repeating that check.

## 1. Bench state at the session-95 close (read on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3` `#5 SMP`**, `Nura edge`.  Booted cold, **no manual steps** |
| region 0 | **`0x02C1DDC2`** — **not re-read this session** (no flash, no media write) |
| region 1 | **`20a5edd3…`** — **not re-read this session** |
| hd3 | **`5d3eac8f…`** at `0x4915`, 62.5 G — **not re-read this session** |
| `BOOTCTR_FCTRY` | **`0x31`**, read fresh at the closing boot (`pbrpmb: topup: ... = 31000000`, `>= threshold 0x1e, no write`).  Health check, not a budget |
| CPU | `nproc` 2 |
| GPU | **`card0`/`renderD128` = `omapdrm`** (scanout, `card0-LVDS-1`, 1024x600), **`card1`/`renderD129` = the CLOSED `pvrsrvkm`**.  `56000000.gpu` → `pvrsrvkm`; **0 `PVR_K:(Error)`** all session |
| **module** | **vendor-stock `56eac1ba…`** — unchanged this session.  **Restore `…ko.keep-s94-gem` (`1b561565…`) before any Kumo work** |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa7…`** (the guard); stock `ce00fb37…`.  Unchanged |
| Mesa | `libgbm.so.1.0.0` **`3b95d1b8…`** (session-90 patched pair).  Unchanged |
| libdbm | **`fb3b3350…`** (patched).  Unchanged |
| **session** | **Cheip OS** via tinydm — up from a cold boot with no manual steps; `cheip-shell` holds `card0` as master |
| **renderer** | **`SLINT_BACKEND=linuxkms-software`**, `SLINT_DRM_FLIP=1`, `SLINT_SCALE_FACTOR=1.0` — **30 fps**.  Unchanged; step 0 says a prototype comes first |
| **net** | **RESTORED AND ONLINE.**  `usb0` `169.254.0.1/16` UP, dropbear; **`wlan0` connected `192.168.0.232/24` on `TeleCentro-AW`** (2.4 GHz, ch 11), default route, DNS working; `apk update` reaches **4 mirrors** (34 292 packages).  **PSK is on the NM profiles** (`TeleCentro-AW`, and `-5G` is set `autoconnect no` because it cannot work) |
| **Wi-Fi** | **FIXED — trap 487.**  NM was setting a new MAC per scan (`scan-rand-mac-address=yes`, no `NetworkManager.conf`); on wl12xx that restarts the firmware, which trips its own watchdog (`pc: 0xc0011d80`) and reloads, killing the association.  Fixed via `rootfs/cheip/99-playbook-wifi.conf`; 2/5 → **11/11** associations.  5 GHz remains unusable (`NO_IR`, `country=00`) |
| audio | `aplay -l` → `card 0: WM8994 [PlayBook WM8994]`, devices 0 and 1 |
| **removed** | `catacomb`, `epitaph`, `tabula` (session 94; APKs in `/root/retired-s94/`).  **Not reverted** |
| panel | `card0-LVDS-1` `connected`, `1024x600`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.146 V** |
| host | `tools/bench/gpu/` (now with `gpu_sync()` and the step-0 arms; results in its `README.md`); `tools/bench/push-apk95.sh`; `devices/blackberry-playbook/`; `local/work/cheip-os/` (GPL checkout, gitignored); `local/work/nura/` (PMOS chroot + the APK cache); trees `local/kernel-tree` (closed), `local/pristine/linux-7.3.3` (no `.git`) |

## 2. Working rules

* Read `docs/project/SAFETY.md` before any write.  One variable per boot.  An
  agent never writes RPMB; NVRAM read-only.
* **Do not call `sync`** (trap 300).  `/tmp` is on the ext4 (trap 354).
* **Do not stop `tinydm` without asking** (trap 353).  The GPU bench does not
  need it stopped — it is a surfaceless EGL context (trap 481 is about measuring
  under *another* client's DRM master, which the bench avoids).
* **A single run is not evidence** (traps 473/485) — and a *reproduced* run is
  not evidence that the *instrument* is right (trap 486).
* **Check the control before believing a number** (trap 484): if an arm reports
  less than physics allows, the tool is wrong.
* **Revert experiments and prove the revert.**  Look up every external fact.
* Kernel printk goes to the panel; use `reboot -f` and confirm a fresh uptime.
  Ask the operator for visual checks; do not screenshot.
* **`apk`'s trailing `1 error` is expected** (mkinitfs trigger, no `/boot`
  kernel) — but *read the list it prints* (trap 483).
* **Read `/var/log/apk.log` after any `apk del`.**  It names every package.

## 3. The open work, in the order the next session should take it

**A. Decide the renderer with a Ganesh prototype (`7a-cheip-renderer`).**  Step
0's number is in hand: 0.133 ms/path for femtovg, 0.0126 ms/element batched.  The
prototype is "draw a realistic element set through Skia and time it end-to-end on
the unit" — under ~16 ms and it is worth building `device-skia`; otherwise the
software renderer is the answer and the GL route is closed on this DDK.  **Do not
start the `device-skia` build before that number exists.**

**B. Finish `7a-port-clean`.**  The cleanup itself is **done**: `0005` is
functional only (all PB tracing removed, `omap_hsmmc.c` +141/−5 → +26/−3) and the
production series **is proven to build** — pristine 7.3.3 + 0001–0005, no `0900`,
yields a zImage (7 462 920 B, against the running 7 472 136 B) and the board DTB.
What remains is the same item seen from the other end:

   1. **Boot it.**  The build proves it links, not that it runs.  Building
      `boot/chainloader/kernel.img` from the cleaned series and flashing region 0
      is the proof — **a flash cycle**: `SAFETY.md`, trap 353, **ask the
      operator**, keep hd3 `5d3eac8f…` as the way back.  Note the one behaviour
      change this cleanup made, so a difference is not mistaken for a regression:
      `device_link_add()` is now a real statement in the `omap_hsmmc` probe path
      (it used to be an argument inside a `pr_debug()`, so its side effect only
      happened with debug output on).
   2. Nothing else — the wl12xx item that used to be listed here turned out to be
      **NetworkManager, not the driver** (trap 487), and is fixed.

**C. The glyph/icon defect (`7a-cheip-gl`).**  Still needs a **deterministic
reproducer** before any A/B (trap 485).  The lead worth trying: force a full
redraw immediately after boot (or a rotation, which re-renders everything) and see
whether damage appears **every time** — that separates damage tracking from AA.
Moot for the desktop while it runs software.

**D. Only then the from-scratch rebuild.**  Bare Linux 7.3.3 + a fresh
postmarketOS is the operator's suggestion and the right way to *prove* the cleaned
patch boots — but it is a flash cycle: `SAFETY.md`, trap 353, **ask the operator**,
and keep hd3 `5d3eac8f…` as the way back.  Do it **after** A–C, not instead of
them.

## 4. Useful local extracts

* **The split's home:** `devices/blackberry-playbook/` (README has the totals,
  the `pb_event` story, and how to regenerate `0005` correctly).
* **The bench:** `tools/bench/gpu/pvr-gles-bench.c` and that directory's
  `README.md` ("Session 95 — the renderer decision, measured (and why glFinish
  lies here)").  Build with
  `/tmp/cheipbuild/wrap/cc-armv7 -O2 -o /tmp/pvr-gles-bench \
   tools/bench/gpu/pvr-gles-bench.c -lEGL -lGLESv2 -lm`
  and run as root with `MESA_LOADER_DRIVER_OVERRIDE=pvr`.
* **The restore:** trap 483 (the recipe, the missing helper, the red herrings),
  `tools/bench/push-apk95.sh`, and the host cache
  `local/work/nura/work/cache_apk_armv7/` (945 files, 817 MB).
* **The pristine tree** is `local/pristine/linux-7.3.3` and has **no `.git`** —
  `git apply --check <patch>` from inside it still validates, and because the six
  patches are disjoint, independent checks equal a sequential apply.
* **For the closed GPU route:** `kernel/vendor/` (the vendored DDK, the GEM
  patch, the build recipe) and `local/kernel-tree` (the tree that builds it).
* **The parked Kumo line:** `docs/parked/KUMO-LINE.md`.  Not on the critical
  path.  Two rules survive: never close or kill Kumo (trap 472), and do not
  re-test the WPE permutations or `WPE_DRM_DEVICE=/dev/dri/card1`.

## 5. What could not be verified

Each item names what would settle it.

* **Whether the Wi-Fi firmware panic and the NM authentication failure are the
  same fault.**  The recoveries cluster around the failed associations and a
  connect attempt while healthy produced zero new recoveries, which fits — but
  they were not correlated frame-by-frame.  *Settle with:* a `wlcore` trace of
  the last command before `pc: 0xc0011d80`.
* **Whether a Ganesh prototype meets the 16 ms frame budget.**  *Settle with:*
  the prototype.
* **Whether the cleaned patch boots from a bare 7.3.3 + fresh postmarketOS.**
  *Settle with:* the flash cycle, operator-approved.
* **Whether the glyph defect reproduces on a forced full redraw.**  Unchanged
  from session 94.
* **The `SGXKickTA: TA went out of Mem and SPM occurred` anomaly** the brief
  flagged did **not** appear in five runs (0 `PVR_K:(Error)`), so it is not
  reproducible on this workload and was not chased.  It remains unexplained but
  is not blocking: the per-draw cost is accounted for without it.
* **Region 1 and hd3's image hashes** were not re-read (no flash, no media
  write); the numbers above are session-94 readings.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 96 (absolute; Linux-era 90)

Workspace: this repository — a git checkout.  Map: docs/README.md.

THE JOB THIS SESSION: decide the renderer with a Ganesh prototype, and finish
the port cleanup.  Both are sharply defined by session 95; do not re-derive
them.

  WHERE IT STANDS.  The unit is whole and ONLINE (session 95 restored the 215
  packages session 94's apk del purged — dbus + dbus-daemon-launch-helper,
  NetworkManager, wpa_supplicant, chrony, audio, Bluetooth, plymouth).  Cheip OS
  is the session on the SOFTWARE renderer (30 fps).  Wi-Fi is FIXED: the
  intermittent association failure was NetworkManager randomising the MAC per
  scan, which restarted the WL1283 firmware (trap 487) — 2/5 -> 11/11 with
  rootfs/cheip/99-playbook-wifi.conf.  5 GHz is unusable (NO_IR, country=00).

  TASK A — THE RENDERER, WITH ONE PROTOTYPE.  Session 95 re-measured the
  renderer question with a barrier that works (glFinish is NOT a barrier for FBO
  work on this DDK — trap 486).  Barrier-corrected, median of 5 runs, same 400
  quads and same VBO: femtovg's real concave_fill sequence 427 ms/frame
  (0.133 ms/path); the same geometry batched 5.1 ms/frame (0.0126 ms/element);
  fill 12.3 Mpix in 30-40 ms.  That reproduces session 94's 3 fps from first
  principles, and says the cost is per draw/state, so batching is the cure.
  BUT 5 ms is a floor for 400 SAME-PAINT rects; a real UI is many paint classes
  plus text, and Skia pays C++ prep on a 2-core 1 GHz A9.  SO: time a realistic
  element set through Skia/Ganesh end-to-end on the unit.  Under ~16 ms -> build
  --features device-skia; if not -> keep software and close 7a-cheip-renderer as
  answered.  DECISIONS 148, tools/bench/gpu/README.md.

  TASK B — 7a-port-clean IS CLEANED; BOOT IT TO PROVE IT.  Session 95 split the
  67-file patch into devices/blackberry-playbook/ (six numbered patches, all
  disjoint, device.json, README) and then made 0005 FUNCTIONAL ONLY: every PB
  trace went, omap_hsmmc.c from +141/-5 to +26/-3.  The production series
  0001-0005 now APPLIES WITH NO 0900, contains no pb_ reference, and BUILDS a
  zImage (7 462 920 B vs the running 7 472 136 B) plus the board DTB from
  pristine 7.3.3.  What it has not proven is that it BOOTS.  So: build
  boot/chainloader/kernel.img from it and flash region 0 — a flash cycle, so
  SAFETY.md, trap 353, ASK THE OPERATOR, hd3 5d3eac8f... as the way back.  One
  behaviour change to expect: device_link_add() in the omap_hsmmc probe path is
  now a real statement (it used to be an argument inside a pr_debug(), so it only
  ran with debug on).  DO NOT regenerate 0005 from the original patch without
  re-running the apply/no-pb_/build checks.

  TASK C — THE GLYPH DEFECT IS STILL INTERMITTENT (7a-cheip-gl).  Do NOT A/B it
  without a deterministic reproducer (trap 485).  Lead: force a full redraw
  right after boot (or a rotation) and see whether damage appears every time.

  DO NOT: rebuild device-skia before the prototype number exists; redo the
  restore or the Cheip install; revert the catacomb removal; stop tinydm without
  asking (trap 353); or start the bare-7.3.3 + fresh-postmarketOS cycle (a flash
  cycle: SAFETY.md, trap 353, ask the operator, hd3 5d3eac8f... is the way back).

THE UNIT RIGHT NOW: Linux 7.3.3 #5 SMP on hd3; Cheip OS is the session
(linuxkms-software, SLINT_DRM_FLIP=1, SLINT_SCALE_FACTOR=1.0); catacomb/
tabula/epitaph uninstalled (APKs in /root/retired-s94/); libGLESv2_PVR_MESA
5727eaa7... (guard), libdbm fb3b3350..., libgbm 3b95d1b8..., 0 PVR_K:(Error).
THE KERNEL MODULE IS VENDOR-STOCK 56eac1ba... : restore ...ko.keep-s94-gem
(1b561565...) before any Kumo work.  region 0 0x02C1DDC2, region 1 20a5edd3...,
hd3 5d3eac8f... were NOT re-read in session 95 (no flash).  BOOTCTR_FCTRY 0x31
at the closing boot.  usb0 169.254.0.1/16 UP + dropbear; wlan0 connected
192.168.0.232/24 on TeleCentro-AW (2.4 GHz) with DNS and 4 apk mirrors.
Panel bl_power 0; battery Full 4.146 V.

BENCH: usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh; if it times out check
the cable, the host VPN (341) and ufw (342) first).  nproc 2.  Kernel printk
goes to the panel; use reboot -f and confirm a fresh uptime; ask the operator
for visual checks; do not screenshot.  An agent never writes RPMB; NVRAM
read-only.  Revert experiments and prove the revert; look up every external
fact; do not call sync (300); /tmp is on the ext4 (354).  There is NO RAM-boot
path.  Wi-Fi is fixed (trap 487); 5 GHz is still unusable, so use the 2.4 GHz
TeleCentro-AW.

SAFETY: read SAFETY.md first.  One variable per boot; never unbind pvrsrvkm live
(383).  Flash region 0 only when only it changed; both regions in one bootrom
session only when both changed.  Start the flasher, then reset with reboot -f.

WRAP-UP: only the operator decides when the session stops; then record the bench
state, write the session note, update the canonical docs (STATE, HANDOFF,
ROADMAP, KNOWN-ISSUES, DECISIONS), verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
