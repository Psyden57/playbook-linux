# Handoff — session 96 (absolute) → session 97

Self-contained. **A paste-ready kickoff prompt is at the end (§6).**
Numbering: reports call Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 97 = Linux-era 91**, written at the
session-96 close. See `docs/sessions/NUMBERING.md`.

> **SESSION 96, one line each:** the production series **boots without
> `0900`** (new `0010` + rewritten `0009` — WSPR enable *resumes*, WTGR
> reloads, and the old "pet" was a poll-less disable); the kernel is now a
> **pmbootstrap source package**; a **clean pmbootstrap Cheip rootfs**
> boots to the lockscreen; and **Wi-Fi association is broken in the clean
> stack** (auth TX instantly rejected) — that is the blocking item.

> **THE ONE JOB NEXT: isolate why association fails in the clean stack.**
> §3 is the exact experiment. Everything else here is background.

## 0. Documents to follow (read these first)

Cheip upstream's porting docs — the device folder and build approach must
follow them so `devices/blackberry-playbook/` can be upstreamed like the
other ports:

* **Cheip OS `docs/PORTING.md`** (read in full this session):
  `local/work/cheip-os/docs/PORTING.md` (local clone) or
  https://github.com/cheipstudio-cmyk/cheip-os/blob/main/docs/PORTING.md
  — parts table (boot/kernel/DT/firmware/audio/deviceinfo/status),
  step-by-step (1 plain postmarketOS, 2 hardware order, 3 add Cheip OS via
  `scripts/pmaports-cheip.sh`, 4 `device.json` + `device_check.py`,
  5 PR), and the agent rules at the end.
* `docs/OTA.md` (same repo) — common vs per-device parts, channels.
* `docs/PORT-WITH-CLAUDE.md` — the beginner walkthrough of the same loop.
* `docs/DEVELOPMENT.md` (same repo) — repo layout, releases.
* Reference device folder: `local/work/cheip-os/devices/samsung-jflte/`
  (APKBUILD + `files/` incl. `shell.env`, kernel APKBUILD with
  `pmb:cross-native` + `pmb:kconfigcheck-community`) — the model for our
  `cheip-device-blackberry-playbook` package.
* This repo: `docs/project/SAFETY.md` (before any write),
  `docs/project/STATE.md` (current state), `docs/sessions/session-96.md`
  (full evidence), traps 493–496, DECISIONS §150.

Our divergences from PORTING.md, all documented in the device README:
no fastboot/pmbootstrap-flash (CRC chainloader + pre-OS 0xF7 flasher,
`flash_method="none"`), kernel built by pmbootstrap but wrapped by
`tools/build_kernel_image.py`, initramfs embedded at kernel build time.

## 1. Bench state at the session-96 close (measured)

| item | value |
|---|---|
| region 0 | **crc `0x8A551A42`** — pmbootstrap r5 kernel (`7.3.3 #6-winchester SMP`); LoadEnd `0x80B16654` read from media. File: `local/work/build96/imgpmb5/kernel.img` |
| region 1 | **`fe1037c2d3c144fe…`** (64 MiB @ raw `0x29000000`, measured) — differs from session-95's `20a5edd3…`; cause unknown (no region-1 write in session-96 flash logs) |
| hd3 | pmbootstrap `ui=cheip` rootfs (**cheip4** image content + live-applied NM conf/timeout; the cheip5 image `ce71f4fe…` with those baked in is built but **not yet flashed**); ext4 magic `53ef`. Way back: `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (`5d3eac8f…`) at `0x4915` |
| `BOOTCTR_FCTRY` | **`0x21`** (health check; image `/init` tops up below `0x1e`) |
| OS/session | **Linux, Cheip OS lockscreen up** (software renderer, 60 fps fixed). Shell stable (no crash loop since A9 rebuild) |
| modules | r5-built set loads clean (0 CRC disagrees): pvrsrvkm, wlcore_sdio, mcbsp ✓. Working-kernel set backed up on-device `/root/modbackup66/` |
| Wi-Fi | **BROKEN in clean stack** — see §3. Scans work (slow, 1–3 min); auth always times out; FW watchdog counts accumulate |
| console | **ACM autologin shell on ttyGS1** (host `/dev/ttyACM0`, prompt `playbook:~#`); **no SSH** (`--no-sshd` install; NCM `usb0` carrier currently DOWN — `ip link set usb0 up` or reboot; a manual dropbear once bound to 169.254.0.1 died with its boot). **NM and wpa_supplicant were stopped for Wi-Fi diagnosis and left stopped** — `rc-service networkmanager start` restores them. pbcon's prompt matcher doesn't recognise `playbook:~#` — drive ACM with pbraw/short python writes |
| panel | connected, `bl_power` 0; screen timeout set never-blank live (`prefs.screen_timeout=5`) |
| battery | Full, 100 %, 4.149 V |

**No restore is needed.** The unit runs the clean stack. If you must
return to the hand stack: flash `local/work/region0-wayback/
kernel-0xD68C2EF8-split+0900.img` (region 0) **and** restore modules
(`/root/modbackup66/working-7.3.3` → `/lib/modules/7.3.3`) **and** the
Nov-25 hd3 image — or simply leave the clean stack (recommended).

## 2. What session 96 established (do not re-derive)

### The one job: production boots without 0900

* `0010-debug-ll-backend` (from `0900`): DEBUG_LL backend the tracked
  config selects, `__vmalloc_node_range_noprof` export, McBSP fields
  `0003` uses but never declared. Without the backend, config silently
  falls back to dead-UART1 earlyprintk.
* `0009` rewritten (trap 493): WSPR enable **resumes**, WTGR **reloads**;
  polled disable at `gic_of_init` bridges the loader window; immediate
  WTGR kick after enable. The old "pet" was a poll-less *disable* — the
  working kernel therefore runs with WDT2 off since late_initcall
  (inferred from mainline register semantics; see session-96 note).
* `0900` stripped accordingly; still applies on top (verified). 0003
  gained composite.h NULL-guards (trap: u_ether eth_open oops when
  dyndbg fires pre-bind).
* Kernel is now a **pmbootstrap source package** (r5). Trap 495
  (busybox-find empty cpio) bit twice — **verify embedded initramfs
  offline before flashing**.

### Clean Cheip rootfs via pmbootstrap

* `pmbootstrap-cheip.cfg` (ui=cheip, kernel=none) +
  `install --zap --split --no-sshd --no-firewall --no-recommends
  --password playbook` (mirror `local/work/nura/run-install-catacomb.sh`;
  run as root via pkexec — work dir is root-owned).
* Cheip packages copied into pmaports `main/` (cheip-shell 0.6.34-r1
  with the A9 RUSTFLAGS deviation, postmarketos-ui-cheip 0.6.34,
  cheip-app-calculator staged-unbuilt). sha512sums = source files only.
* `cheip-device-blackberry-playbook` (jflte shape, canonical in
  `devices/blackberry-playbook/{APKBUILD,files/}`): shell.env
  (software renderer), 99-playbook-wifi.conf (trap 487), WL1283 firmware,
  ACM getty script, never-blank timeout script.
* The shell SIGILLed pre-fix (upstream A7/VFPv4 RUSTFLAGS on our A9);
  with A9 flags it runs (60 fps fixed). Renderer stays **software**
  until a Ganesh prototype number exists (DECISIONS §148) — do not
  build device-skia yet.

### Wi-Fi: broken in clean stack, root cause unisolated

Measured: firmware loads, scans succeed (slowly), auth to the correct
BSSID times out in ~33 ms (3 tries), FW watchdog fires spontaneously
(counts climb per boot), MAC stable (trap-487 conf live+baked), both
NVS variants A/B'd (no change), regulatory fine (ch11 TX allowed,
20 dBm), NM 1.58.1 matches the hand-cache apk (wpa_supplicant version
not compared). Hand stack
(working kernel + hand rootfs) associated 11/11. Prime suspect:
Alpine-gcc codegen in the pmbootstrap kernel build. The host-built
kernel (img17) + clean rootfs froze twice at the lockscreen with dead
ACM (undiagnosed; possibly module CRC or input) — do not assume it
tests the compiler cleanly.

## 3. THE NEXT EXPERIMENT — isolate the association failure (one variable per boot)

**Question:** kernel-build delta (Alpine gcc) or userspace delta
(NM/wpa config/version) breaks wl12xx association TX?

**Inputs.**
* Current clean stack (r5 kernel on region 0, clean rootfs on hd3) —
  boots and gives an ACM shell. No flash needed to start.
* Host-built modules already stripped:
  `local/work/build96/hostmods/{wlcore,wl12xx,wlcore_sdio}.ko`
  (Buildroot-gcc; CRCs *expected* compatible — source/config
  preprocessing identical, host-side `__pm_runtime_resume 0xa7ec91ee`
  measured; r5-side value inferred, not directly measured — if the
  swap fails CRC, that assumption itself is the finding).
* ACM helper pattern (pbcon's matcher fails on `playbook:~#`; use short
  python writes; long inputs garble — keep commands short).

**Steps.**
1. ACM shell: `rc-service networkmanager stop` (frees the driver;
   note it can hang ~90 s — Ctrl-C after), then `kill` any orphaned
   `wpa_supplicant`. `iw dev wlan0 scan` timing (baseline: ~90 s).
2. Swap **only** the three wl modules: backup
   `/lib/modules/7.3.3/kernel/drivers/net/wireless/ti/...`,
   transfer hostmods in (ACM base64 in chunks + md5 verify, like the
   NVS transfer in session 96; or start dropbear bound to usb0's
   169.254.0.1 and scp — dropbear host key already generated at
   `/etc/dropbear/` on hd3), `depmod -a 7.3.3`.
3. `iw dev wlan0 connect TeleCentro-AW 2412 58:90:43:66:e8:77` (2412 =
   ch11; open-auth attempt — tests mgmt TX/RX without any PSK), watch
   dmesg auth lines; also try the UI connect path with NM restarted
   (operator enters the PSK there; failed attempts do not persist
   profiles, verified).

**What each result means.**
* **Auth succeeds with host modules** → Alpine-gcc codegen in wlcore/
  mac80211 is the delta. Next: bisect flags (replay pmbootstrap build
  of just those modules with host gcc flags, or document the compiler
  requirement in the kernel APKBUILD and build with the in-tree
  toolchain as a documented deviation).
* **Auth still instant-timeouts** → delta is elsewhere (kernel core
  config/codegen outside wl, or userspace). Next: dyndbg capture of the
  wlcore TX rejection (`file tx.c +p` etc. with NM *and* wpa stopped),
  or A/B wpa_supplicant versions (cache has the hand-era apk).
* **Modules fail CRC / won't load** → my CRC-compat assumption is
  wrong (genksyms is *not* fully compiler-independent here — itself a
  finding); fall back to whole-kernel A/B via offline-verified images
  only, and diagnose the H-kernel lockscreen freeze via quiet-readback
  ring capture (no power cycle — warm reset preserves the ring).

**Cost:** one module swap + reboot; no flash unless step 3 needs it.
**Recovery:** r5 modules backed up in step 2; r5 kernel image at
`local/work/build96/imgpmb5/kernel.img`; working stack way-back in §1.

## 4. Useful local extracts

* Device folder (canonical): `devices/blackberry-playbook/` — README,
  device.json, APKBUILD + files/, kernel/0001–0010 + stripped 0900,
  bindings/. Passes `device_check.py`. `kernel/patches/7.3.3-series/`
  symlinks mirror it (0010 symlink added session 96).
* Build trees (workspace, per operator): `local/work/build96/
  linux-7.3.3` (host-gcc tree, H lineage), `local/work/build96/
  imgpmb5/` (r5 wrap), rootfs images cheip3/4/5.
* pmbootstrap: vendored at `local/work/nura/pmbootstrap/` (3.12.1),
  config `local/work/nura/config/pmbootstrap-cheip.cfg`, runner
  scripts `local/work/build96/run-build-linux.sh`,
  `run-build-cheip.sh`, `run-install-cheip.sh` (all pkexec/root).
* Cheip clone: `local/work/cheip-os/` — note local commit `291d3de`
  (gbmdisplay stencil fix) on top of upstream `6cf43cc`.
* Ring reads: quiet image `local/work/kernel-readback-quiet.img`
  (silent; dump after flashing it, decode `--boot prev`). Verbose
  boots wrap the 32.5K ring — use quiet when the segment head matters.
  **Never power-cycle between failure and quiet flash if you need the
  ring** (cold DRAM wipes it); warm reboot (ACM `reboot -f`) preserves.
* Pristine tree: `local/pristine/linux-7.3.3/` was re-extracted clean
  in session 96 (still: trust only tarball extracts, verify
  `grep -c PlayBook … = 0`).

## 5. What could not be verified

* **Why association fails in the clean stack.** *Settle with:* §3.
* **Why the host-built kernel (img17) freezes the clean rootfs at the
  lockscreen** (ACM dead too). *Settle with:* ring capture of an H boot
  (quiet flash after warm reboot into bootrom, no power cycle).
* **Why pmbootstrap r2 once died pre-printk** (50-char ring) while r4+
  boots. Empty-initramfs proven for r2/r3 offline; the 50-char variant
  unexplained (power-off muddied sequences). Revisit only if it recurs.
* **Region 1 hash change** (`20a5edd3…` → `fe1037c2…`) with no
  region-1 write in session-96 logs. *Settle with:* operator memory or
  a session-95-late flash log.
* **Ganesh prototype** meets 16 ms? (ROADMAP 7a-cheip-renderer —
  unchanged; software renderer stands.)
* **Board DT dtbs_check** (~273 pre-existing lines, none from our
  bindings). *Settle with:* the DT cleanup item.
* **Cold-boot association delay** on the hand stack (~2 min unattended,
  7a-wifi) — masked by the clean-stack failure until §3 resolves.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 97 (absolute; Linux-era 91)

Workspace: this repository — a git checkout.  Map: docs/README.md.
Read first: docs/project/HANDOFF.md (this file's source), SAFETY.md,
STATE.md, docs/sessions/session-96.md, and Cheip OS docs/PORTING.md
(local/work/cheip-os/docs/PORTING.md) — follow that guide's shape for
the device folder so the port can go upstream like the other devices.

WHERE IT STANDS. The production series 0001-0010 boots WITHOUT 0900
(0010 backend extracted; 0009 rewritten — WSPR enable resumes, WTGR
reloads, the old "pet" was a poll-less disable; traps 493-496,
DECISIONS 150). The kernel is a pmbootstrap SOURCE package
(linux-blackberry-playbook r5, region 0 crc 0x8A551A42) and hd3 runs a
clean pmbootstrap ui=cheip rootfs: Cheip lockscreen UP on the software
renderer (60 fps fixed), device fixes in cheip-device-blackberry-
playbook (shell.env, NM MAC conf, WL1283 firmware, ACM getty,
never-blank timeout). BOOTCTR_FCTRY 0x21. No restore needed.

THE ONE BLOCKER: Wi-Fi does not associate in the clean stack. Scans
work (slowly, 1-3 min); auth to the correct BSSID
58:90:43:66:e8:77 times out after 3 tries in ~33 ms; the firmware
watchdog fires spontaneously (counts climb per boot). Ruled out:
MAC randomisation (conf live+baked, MAC stable 14:74:11:8f:9c:c3),
both NVS variants (A/B'd, no change), regulatory (country 00, ch11
TX allowed 20 dBm), NM version (same 1.58.1 as hand stack). The hand
stack (working kernel) associated 11/11.

THE EXPERIMENT (HANDOFF §3, one variable): module-swap bisect.
Host-gcc wlcore/wl12xx/wlcore_sdio .ko files are stripped at
local/work/build96/hostmods/ (CRCs expected compatible: identical
source/config preprocessing; host-side 0xa7ec91ee measured). ACM
shell is the dev channel (no sshd; pbcon's matcher fails
on playbook:~# prompts — drive /dev/ttyACM0 with short python writes,
or start dropbear bound to 169.254.0.1). Stop NM (can hang ~90 s),
kill orphaned wpa_supplicant, swap the three modules (backup first),
depmod, then iw connect TeleCentro-AW 2412
58:90:43:66:e8:77 and watch dmesg. Auth works -> Alpine-gcc codegen
is the delta (then find the TU/flag). Auth still instant-timeouts ->
delta is elsewhere (dyndbg the wlcore TX rejection with NM+wpa down,
or A/B wpa_supplicant versions). Recovery: r5 modules backed up
on-device in /root/modbackup66/; r5 kernel image at
local/work/build96/imgpmb5/kernel.img.

BENCH: unit on Linux (clean stack). ACM: /dev/ttyACM0 after
pkexec chmod 666 (host ttyACM0 maps to guest ttyGS1). Kernel printk
goes to the panel; ask the operator for visual checks; do not
screenshot. Long flashes (hd3 1.5G) MUST run as tracked background
tasks, never nohup+foreground (tool timeout kills the group).
SAFETY: read SAFETY.md first. An agent never writes RPMB; NVRAM
read-only. One variable per boot. Revert experiments and prove it.

TRAPS FROM SESSION 96 (read KNOWN-ISSUES 491-496 before touching
anything): pristine dir re-extracted clean (verify grep -c
PlayBook = 0); busybox find packs an empty initramfs in pmbootstrap
builds (verify offline before flashing); hand-written patch hunks
fail on counts - generate mechanically; verbose boots wrap the ring
(use silent readback for prev segments; never power-cycle before
capturing a failed boot's ring); pbcon can't match playbook:~#.

DO NOT: re-derive trap 487 (MAC fix is in); build device-skia before
a Ganesh prototype number (DECISIONS 148); stop tinydm-equivalents
without asking; unbind pvrsrvkm live (383); use /tmp for build trees
(workspace local/work/build96/); build with -j2 (host has 12 cores).

WRAP-UP: only the operator decides when the session stops; then
record bench state (measured from media), write the session note,
update STATE/HANDOFF/ROADMAP/KNOWN-ISSUES/DECISIONS, verify with
tools/docs_audit.py + tools/tests/test_offline.py, commit privately
and publish the snapshot (docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
