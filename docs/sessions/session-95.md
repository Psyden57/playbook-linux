# Session 95 (absolute; Linux-era 89) — the system stack restored, Wi-Fi fixed, the renderer re-measured, the port split — and the split does not yet boot

> Numbering: absolute `95` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 89**
> (`absolute = Linux-era + 6`).  Continues session 94.
>
> This note is one session, written at its close.  The deeper record of the boot
> failure is `docs/sessions/session-95-boot-investigation.md`.

Date: 2026-12-08.  Unit state at the end: **Linux `7.3.3 #2 SMP`** from region 0
crc **`0xD68C2EF8`** (the split series `0001–0006` **plus** `0900`); region 1
`20a5edd3…`; hd3 intact; `BOOTCTR_FCTRY = 0x30`; Cheip OS is the session; Wi-Fi
connected; **0 `PVR_K:(Error)`**.

## Goal of this session

The brief was: get the desktop rendering on the GPU smoothly, and make the port
clean enough to upstream — **but restore the purged system stack first**.
Three steps in order: (0a) restore the 215 packages; (0) decide the renderer with
one measurement before paying for a Skia build; (1) inventory the 67-file kernel
patch by purpose before any from-scratch rebuild.  The glyph defect (step 3) was
not to be attempted without a deterministic reproducer.

## Confirmed (measured, read in a file, or seen on the bench)

### Step 0a — the stack restored, and the package the recipe did not name

* **`dbus-daemon-launch-helper` is what actually blocked Wi-Fi.**  With `dbus` +
  `dbus-openrc` installed and started, the system bus exists
  (`/run/dbus/system_bus_socket`) and `nmcli` answers, but `wlan0` stays
  `unavailable`.  `logread` gave the reason: `Activated service
  'fi.w1.wpa_supplicant1' failed: Failed to execute program …: No such file or
  directory` — while `/sbin/wpa_supplicant` exists and runs.  D-Bus activates
  services through `<servicehelper>/usr/libexec/dbus-daemon-launch-helper`, a
  **separate package** (item 8/215 of the purge).  Installing it (19 726 B,
  setuid root, group `messagebus`) and restarting NM moved `wlan0` from
  `unavailable` to `connected`.  [trap 483, rewritten]
* **The purge is restored** — offline from `local/work/nura/work/cache_apk_armv7/`
  (20 packages, 5.5 MiB: the dbus, NetworkManager, wpa_supplicant and util-linux
  closures), then online (chrony, audio, Bluetooth, polkit, elogind, plymouth,
  haveged, iio-sensor-proxy, sleep-inhibitor, routewrangler).  Verified from a
  **cold boot with no manual steps**: `nmcli -t -f RUNNING,STATE general` →
  `running:connected`; `wlan0` `connected`; DNS resolves; `apk update` reaches
  **all four mirrors, 34 292 packages**; `aplay -l` lists `card 0: WM8994`.
* **The OpenRC service is `networkmanager`, lowercase.**  `rc-service
  NetworkManager` → “service does not exist”, though the binary and the D-Bus
  name are `NetworkManager`.  [trap 483]
* **`apk`'s trailing `1 error` is the `postmarketos-mkinitfs` trigger** — it runs
  `boot-deploy`, finds no kernel in `/boot` (this unit boots from region 0), and
  exits 1.  It prints with nothing to do, pre-dates the purge, and is harmless.
  [trap 483]
* **`/etc/runlevels/default/rfkill` was deleted:** the kernel has
  `# CONFIG_RFKILL is not set`, so there is no rfkill class and no
  `/dev/rfkill`.  `wpa_supplicant`'s `Cannot open RFKILL control device` is
  therefore expected.

### Wi-Fi — the intermittent failure was NetworkManager, not the firmware

* **Cause.**  NM's default is `wifi.scan-rand-mac-address=yes`, and the unit had
  **no `/etc/NetworkManager/NetworkManager.conf`**, so NM set a **new Wi-Fi MAC
  for every scan** (`set-hw-addr: set MAC address to 66:B0:B9:DD:BF:8D
  (scanning)`).  On `wl12xx` a MAC change is a firmware operation, and the
  firmware then tripped **its own watchdog** (`wlcore: ERROR HW watchdog
  interrupt received!` → `Hardware recovery … pc: 0xc0011d80` → reload), which
  killed whatever association was in flight.  [trap 487]
* **Fix, one tracked file** — `rootfs/cheip/99-playbook-wifi.conf`
  (`wifi.scan-rand-mac-address=no`, `wifi.cloned-mac-address=permanent`).
  **Measured, five-plus cycles per arm: default 2/5 connected with 7 firmware
  panics; fixed 11/11 connected with 1 panic**, and a rescan no longer changes
  the MAC (`14:74:11:8F:9C:C3` before and after).  Verified across a reboot.
* **Rejected as causes, so they are not re-tried:**
  `802-11-wireless.powersave=disable` changed nothing (2/5 with powersave off;
  5/5 later with it back at `default` and only the MAC fix in place), and the PSK
  was always right — a hand-run `wpa_supplicant` completes the full 4-way
  handshake.
* **Still true and separate:** **5 GHz is unusable** — channels 149–153 are
  `NO_IR` under `country=00` and there is no `regulatory.db` in
  `/lib/firmware` — so only the 2.4 GHz `TeleCentro-AW` (channel 11) associates.
* **Residual, a different fault:** a cold boot can still take **~2 min** to
  associate unattended (four `authenticating -> disconnected` before one lands),
  and the one remaining panic on such a boot happens **after** an auth timeout —
  a consequence, not the cause.  [ROADMAP `7a-wifi`]

### Step 0 — the renderer question, re-measured (session 94's numbers were wrong)

* **`glFinish` is not a barrier for FBO work on this DDK.**  The bench control arm
  — 12.3 Mpix of blended fill, which costs 30–40 ms as 20 separate draws —
  reported **0.0 ms** as one indexed draw followed by `glFinish`.  12.3 Mpix
  cannot complete in zero time.  A 1-pixel `glReadPixels` forces completion and
  gives ~77 ms for the same work (readback itself ~28 ms).  [trap 486]
* **Re-measured with a readback barrier**, barrier cost timed separately (~33 ms)
  and amortised over 8 repetitions per arm; median of 5 runs; same 400 quads and
  same VBO:

  | arm | per frame (400 elements) | per element |
  |---|---|---|
  | femtovg's real `concave_fill` sequence | **427 ms** | **0.133 ms/path** |
  | batched (one upload, one state set, one indexed draw) | **5.1 ms** | 0.012 ms |
  | fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

  `0.133 ms/path × ~2 500 paths ≈ 3 fps` reproduces session 94 from first
  principles.
* **Conclusion:** the cost is per draw/state, so **batching is the cure** — but
  5 ms is a floor for *400 same-paint rects*; a real UI has many paint classes
  plus text, and Skia pays C++ prep on a 2-core 1 GHz A9.  **The next step is a
  Ganesh prototype, not a build.**  [DECISIONS §148, ROADMAP `7a-cheip-renderer`]
* **The session-94 `SGXKickTA: TA went out of Mem` anomaly did not appear** in
  any of the five runs (0 `PVR_K:(Error)` throughout).

### Step 1 — the port split, and the boot failure that follows it

* **The 67-file patch is split into `devices/blackberry-playbook/kernel/`**,
  canonical there, with `kernel/patches/7.3.3-series/` as **symlinks** to it and
  the monolith archived at `kernel/archive/monolith/`.  The folder passes
  Cheip's own `tools/device_check.py`.  All 67 files assigned, assignments
  **disjoint**.
* **Four DT bindings added** (`rim,playbook-munin`, `capella,cm3217`,
  `fairchild,fan5702`, `intersil,isl9519`) — the original patch contained
  **zero** (no `Documentation/devicetree/bindings` hunk, no `.yaml`).  Validated
  with `dt-doc-validate` and `dt-validate` against the real board DTB in a full
  bindings tree: **all four clean, and the four board nodes report no errors**.
  This found the touchscreen calibration is **four** u32 cells, and that
  **`rim,` and `blackberry,` were not registered vendor prefixes** — hence
  `0006-vendor-prefixes.patch`.
* **`0001–0006` + `0900` BOOTS AND RUNS**: `7.3.3 #2 SMP Tue Dec 8 21:08:38`,
  panel correct, desktop up, `cheip-shell` holding `card0`, 0 `PVR_K:(Error)`,
  touch and audio present.  [operator: “Desktop is up and looks right”]  **This
  is the first kernel built from the split series.**
* **`0001–0006` — and `0001–0009` — WITHOUT `0900` DOES NOT BOOT.**  Three
  functional pieces were found inside `0900` and extracted into their own
  patches: **`0007`** the XZ decompressor over-read (`_edata` instead of
  `input_data_end`), **`0008`** the `ti-sysc` `SYSC_QUIRK_NO_IDLE_ON_INIT`
  workaround, **`0009`** the WDT2 pet timer.  **With all three it still fails**,
  so `0900` holds at least one more functional dependency that reading has not
  found.  [detail: `docs/sessions/session-95-boot-investigation.md`]
* **The tracked config requires `0900`:** `kernel/winchester-7.3.3.config` carries
  `CONFIG_DEBUG_PLAYBOOK_BC=y`, **defined only in `0900`**.  Without `0900`
  kconfig drops the symbol silently, `DEBUG_LL_INCLUDE` resolves to
  `debug/8250.S`, and `DEBUG_OMAP2UART1=y` aims early printk at up to UART1
  `0x4806a000` — a target the board DTS does not enable (only `&uart2` is).
* **The breadcrumb ring is readable from the running kernel** — a capability, not
  a hypothesis: `/dev/mem` exists, `CONFIG_DEVMEM=y`, no `STRICT_DEVMEM`;
  `/tmp/ringdump 90000000 8000 /tmp/ring.bin` returned 32 768 bytes with `RHND`
  (`0x444e4852`) at `+0xB8` and console text in the stream.

## Inferred (reasoning from evidence, not directly measured)

* **The 1–2 s reset is the WDT2 window.**  Strength: strong.  The working kernel
  prints `PLAYBOOK WDT: ldr fffc1800->ffe2b400 (58.6 s window), pet 10s` at
  t=0.40 s; the loader's `0xfffc1800` is 7.812 s at 32.768 kHz and nothing in
  mainline pets WDT2.  The failing build showed panel + both Tux then a reset,
  consistent with `panic=0` (so not a panic) with SMP complete.  **But `0009`
  alone did not fix it**, so another functional piece is also missing, or the
  ordering relative to `gic_of_init` matters.
* **`pb_state_init()` is the most likely remaining functional piece.**  Strength:
  moderate.  It is the only code in `0900` that maps WDT2 (`ioremap(0x4a314000)`)
  and it runs from the GIC probe, where `pb_wdt_probe()` (the early kick) is also
  called.  `0009` re-maps WDT2 independently, but not at that point in boot.
* **`DEBUG_LL` changes the failure mode.**  Strength: strong (observed).
  `DEBUG_LL=n` → “no panel, fails fast”; `DEBUG_LL=y` → “panel lights, dies after
  SMP”.  So early printk is *involved*, though it is not the whole story.
* **The wl12xx panic and the NM auth failure were one fault.**  Strength: strong
  — the recoveries clustered on the failed associations, and a connect attempt
  made while the device was healthy produced **zero** new recoveries.

## Dead ends and wrong assumptions (valuable — do not skip)

* **“Install `dbus` and start it, and NetworkManager will work.”**  Wrong — the
  D-Bus *servicehelper* is a separate package, and its absence produces an ENOENT
  naming the *service*.  Cost about an hour chasing `wpa_supplicant` paths that
  were fine all along.
* **“`rc-update add NetworkManager default`.”**  The brief and trap 483 both say
  this; the service is `networkmanager`.  Both were wrong.
* **“`apk`'s `1 error` means the install failed.”**  It is the mkinitfs trigger,
  and it prints with nothing to do.  The same phrase was skimmed in session 94.
* **“The `glFinish` timings were fine because they reproduced.”**  They
  reproduced because the same wrong barrier was used twice.  Reproduction proves
  the *measurement*, not the *instrument*; the instrument needed a control whose
  answer was computable independently (the known fill rate).
* **“The split is done once the files are assigned.”**  Not while a production
  patch depends on a symbol only the debug patch defines.
* **“`DEBUG_LL=n` will not compile.”**  Wrong, and it was **my own error**: I
  forced `arch/arm/kernel/debug.o` by hand, but
  `obj-$(CONFIG_DEBUG_LL) += debug.o` means the Makefile never builds it with
  `DEBUG_LL=n`, and the include is `#if defined(CONFIG_DEBUG_LL)`-guarded.  A
  full build with `DEBUG_LL=n` succeeds.
* **“A build that reports success is a build.”**  Wrong twice: a config edit left
  a stale `arch/arm/kernel/debug.o`, so `make` reused an old object; and one
  zImage was assembled from that stale tree.  **Two of the flashes in this
  session tested builds that were not builds.**
* **“The SSID is not in the scan, so it must be a hidden AP.”**  Twice the scan
  contained the SSID at signal 97–100 while activation said `ssid-not-found`.
  NM's message describes *its* match, not the RF.
* **“A radio off/on or an NM restart clears a stuck activation.”**  It did not;
  only `reboot -f` did — before the MAC fix.
* **“The unit was parked in the bootrom.”**  That was the operator holding it in
  an info request to stop a loop.  A stable `0fca:0001` is not a fact about the
  unit.
* **“Restore region 0 from `boot/chainloader/kernel.img`.”**  I overwrote that
  file by accident (trap 488) and had to read the running image back off media.
  The recovery is documented and repeatable.
* **“The 2-second reset means `/init` ran.”**  The operator raised this because
  `BOOTCTR_FCTRY` rose between boots.  It did not: the rise was `/init` topping
  up a *successful* boot (`0x16 -> 0x32, PASS`), not evidence about the failing
  image.
* **“Early printk to UART1 hangs the boot.”**  A plausible theory with a real
  mechanism (UART1 is absent from the board DTS), but **not the cause**: a
  `DEBUG_LL=n` build fails too, and differently.
* **“Applies to pristine 7.3.3 — verified.”**  Said repeatedly, in commits and in
  the docs.  **Current:** the reference tree used was
  `local/pristine/linux-7.3.3/`, which is **not pristine** — it is a patched
  working tree (`grep -c PlayBook …/irq-gic.c` = 4) and it is gitignored, so
  `git status` there reports the enclosing repo.  Every applicability check in
  this session was therefore invalid, and the one that mattered — does `0900`
  still apply on top of `0009`? — was answered wrongly (it did not).  Both were
  re-tested against `local/pristine/linux-7.3.3.tar.xz` and now hold: **all ten
  patches apply in order with 0 rejects**, and `0900` applies alone.
  [traps 491/492]
* **“`0900` is now trace-only and stacks on `0009`.”**  Only after a second fix:
  it still carried the whole WDT2 block and two redundant includes, so the two
  patches collided.  Fixed in `601bcda`; verified in both orders.

## Unknown / open questions

* **Which of `0900`'s remaining pieces is functionally required.**
  *Settle with:* the breadcrumb ring.  It **is** readable from the running kernel
  (see Confirmed).  The chainloader does not clear the ring, so a failed boot's
  log persists and can be read from the next successful boot as `--boot prev`.
  **The procedure was set up but not completed** — the flash+reboot timing landed
  in the bootrom instead of booting, so prev/prevprev came back equal and there
  was no failed-boot segment to read.
* **Whether the board DT `dtbs_check` failures block anything.**  ~273 lines,
  **none from the four new bindings** — all pre-existing (`simple-pm-bus`
  nodenames, `clock-output-names` without `#clock-cells`, several `ti,abb-v2`
  properties, the upstream `toshiba,tc358764` binding wanting three supplies the
  board does not model, `panel-lvds` with no panel compatible).  *Settle with:*
  the DT cleanup, a larger job than the split.
* **Whether a Ganesh prototype meets 16 ms.**  *Settle with:* the prototype.
* **Whether the cleaned patch boots from a bare 7.3.3 + fresh postmarketOS.**
  *Settle with:* that flash cycle, operator-approved.
* **The `7a-wifi` cold-boot association delay.**  *Settle with:* supplicant/NM
  start ordering, `bgscan` tuning, or a firm reason the firmware needs longer.
* **Whether the glyph defect reproduces on a forced full redraw.**  Unchanged
  from session 94 (trap 485); not attempted here.

## Superseded / uncertain

* **“The production series builds, so it is proven.”**  I wrote this in the
  README and ROADMAP.  **Current:** it builds and **does not boot**; the tracked
  config requires a symbol `0900` defines.  [README “THE DISQUALIFIER”, ROADMAP]
* **“The wl12xx firmware panics at `pc 0xc0011d80` and that is the Wi-Fi bug.”**
  Current: that PC is the firmware's watchdog firing after NM restarts it via a
  MAC change; the bug was NM's `scan-rand-mac-address`.  [trap 487]
* **“Only `reboot -f` clears a wedged activation.”**  Current: with the MAC fix
  it recovers; a mid-flight `disconnect`/`up` recovered without a reboot.
* **“`0900` is pure instrumentation and can simply be dropped.”**  Current: it
  also held the XZ decompressor fix, the `ti-sysc` no-idle workaround and the
  WDT2 pet timer — all now extracted (0007/0008/0009) — **and at least one more
  functional piece not yet identified.**

## Not attempted, deliberately

* **Step 3, the glyph/icon defect** — intermittent, every session-94 A/B was one
  run per arm, and there is still no deterministic reproducer (trap 485).
* **The Skia build** — step 0's gate says measure a prototype first.
* **The from-scratch bare-7.3.3 + fresh-postmarketOS cycle** — the right way to
  *prove* the cleaned patch boots, but a flash cycle needing operator approval
  (`SAFETY.md`, trap 353).  It is the item after the split is fixed.

## Artefacts produced

* **`devices/blackberry-playbook/`** — `README.md` (the split, the bindings, and
  “THE DISQUALIFIER”), `device.json`, nine numbered patches
  (`0001-board-dts`, `0002-new-drivers`, `0003-generic-fixes`, `0004-display`,
  `0005-board-hacks`, `0006-vendor-prefixes`, `0007-decompressor-xz-lookahead`,
  `0008-ti-sysc-no-idle-on-init`, `0009-wdt2-pet-timer`), `0900-debug-instrumentation`
  (stripped of its functional parts), and `kernel/bindings/` with four validated
  YAML bindings.
* **`kernel/patches/7.3.3-series/`** — symlinks to the canonical copies.
  **`kernel/archive/monolith/0001-playbook-winchester-7.3.3-monolith.patch`** —
  the original 67-file patch, archived not deleted.
* **`rootfs/cheip/99-playbook-wifi.conf`** — the Wi-Fi fix, deployed, md5
  `0649d3f0e81b57da337b98b486ca244e`.
* **`tools/bench/gpu/pvr-gles-bench.c`** — the two step-0 arms, the control arm,
  `gpu_sync()`, and the barrier calibration; five runs in that directory's
  `README.md` under “Session 95 — the renderer decision, measured (and why
  glFinish lies here)”.
* **`tools/bench/push-apk95.sh`** — pushes an `.apk` to `/tmp/apk95/` over usb0
  with an md5 round-trip (the unit has no `sftp-server`, trap 391).
* **`docs/sessions/session-95-boot-investigation.md`** — the deep record of the
  boot failure: what was ruled out, how, and the ring-readback procedure.
* **`local/work/region0-wayback/kernel-running-0x02C1DDC2.img`** — the running
  image before this session's experiments, sha256 `70474c01…`, CRC `0x02C1DDC2`.
* **Images built and flashed** (all in `/tmp`, gitignored): `imgfull`
  **`0xD68C2EF8`** — `0001–0006` + `0900`, the one now on media and running;
  `imgtest` `0x0072A5C9`, `imgprod` `0x1B2AE273`, `imgprod2` `0xD2A58949`,
  `imgtest7` `0x623D02F2`, `img9` `0x69E1949D`, `imgdbg` `0xFCE5FC87`.
* **No RPMB / NVRAM / MCT write.**  `BOOTCTR_FCTRY` was spent by booting, and the
  image's own `/init` topped it up (`0x16 -> 0x32`, `PASS`).

## Bench at the close (measured on the unit)

| item | value |
|---|---|
| OS | Linux **`7.3.3 #2 SMP Tue Dec 8 21:08:38`** `armv7l` — built from the split series + `0900` |
| region 0 | **`0xD68C2EF8`** — measured from media (`LoadEnd` at `+0x08` → `0x9F7814` bytes; `end-8` magic `0xD7C82D1F`; CRC recomputes), sha256 `ec4dc7a2…` |
| region 1 | **`20a5edd3a791…`** — measured: 64 MiB at raw `0x29000000` |
| hd3 | ext4 magic **`53 ef`** at raw `0x49000000 + 1024 + 0x38`; root `/dev/loop0` ext4, `LABEL="pmOS_root"`, UUID `aed244ce-021b-4bd8-9031-05c4a56dd213` |
| `BOOTCTR_FCTRY` | **`0x30`** (`pbrpmb: topup: … = 30000000`, `>= threshold 0x1e, no write`).  It fell to `0x16` during the boot experiments and the image's `/init` **topped it up** (`writing 0x16 -> 0x32`, `PASS`) |
| usb0 / ssh | `169.254.0.1/16` **UP**; dropbear running |
| wlan0 | **`connected`** — `TeleCentro-AW`, 2.4 GHz ch 11 |
| session | **Cheip OS** via tinydm; `cheip-shell` running |
| panel | `card0-LVDS-1` **`connected`**, `bl_power` **0** |
| GPU | **0 `PVR_K:(Error)`**; module `pvrsrvkm_omap4_sgx540_120.ko` = **`56eac1ba…`** (vendor stock); `…ko.keep-s94-gem` = `1b561565…` beside it |
| libraries | `libGLESv2_PVR_MESA` **`5727eaa7…`** (guard), `libdbm` **`fb3b3350…`** (patched), `libgbm` **`3b95d1b8…`** |
| deployed | `cheip-shell` `81244379…`, launcher `744eb559…`, `99-playbook-wifi.conf` `0649d3f0…` |
| battery | `Full`, 100 %, **4.156 V** |
