# Session 96 (absolute) — production series boots without 0900; clean pmbootstrap Cheip stack built and booted (Wi-Fi association still broken there)

> Numbering: absolute 96 = Linux-era 90 (see `NUMBERING.md`).

Date: 2026-12-10/11
Unit state at the end: Linux (clean Cheip stack) on region 0 crc `0x8A551A42`
(pmbootstrap-built r5 kernel, `7.3.3 #6-winchester SMP`), hd3 = pmbootstrap
`ui=cheip` rootfs (cheip5 image, live-applied NM/timeout fixes on top),
`BOOTCTR_FCTRY = 0x21`, ACM shell on the Cheip gadget (ttyGS1), no SSH
(`--no-sshd`; usb0 NCM carrier down after NM was stopped for diagnosis —
reboot or `ip link set usb0 up` restores it). No restore needed.

## Goal of this session

The inherited one job (HANDOFF §3): find the remaining functional hunk in
`0900-debug-instrumentation.patch` so the production series boots without it.
Done = `0001-0009` (then `0010`) boots on the unit with no `0900`.
Mid-session the operator widened the goal: a **full clean Cheip OS** built
the pmbootstrap way (per cheip-os `docs/PORTING.md`), not hand-repaired
leftovers. That became the second half of the session.

## Confirmed (measured, read in a file, or seen on the bench)

* **The production series now boots without `0900`.** 0001–0010 (new `0010`
  below) built from a genuinely pristine tree booted to the Cheip UI on the
  unit [candidate H, region-0 crc `0x1EB25E3C`, sha256 `abca5081…`,
  `local/work/build96/img17/kernel.img`, operator saw lockscreen].
* **`0010-debug-ll-backend.patch` is real production content extracted from
  `0900`** (session 96): `DEBUG_PLAYBOOK_BC` Kconfig + `omap4bc.S` +
  `uncompress.h` putc + `head.S` early ring maps (without the backend the
  tracked config silently selects UART1-8250 earlyprintk — the documented
  disqualifier); `mm/vmalloc.c` `EXPORT_SYMBOL(__vmalloc_node_range_noprof)`
  (the modular PVR driver calls it); `omap-mcbsp-priv.h`
  `active_rate/active_width` fields (**`0003` uses them but does not declare
  them** — production without 0900 could not compile `omap-mcbsp.c` at all;
  found by grepping the applied tree, `sound/soc/ti/omap-mcbsp-priv.h` had
  no `active_rate` after 0001–0009).
* **The WDT2 "pet" never petted.** Mainline `omap_wdt.c` (read in-tree):
  WSPR(0x48) disable = `0xAAAA/0x5555`, enable = `0xBBBB/0x4444`, each
  WWPS-polled; WTGR(0x30) write reloads the counter. The old `pb_wdt_kick()`
  wrote the *poll-less disable* sequence believing it reloaded. The working
  kernel survived because its final kick landed a disable at ~0.4 s: **WDT2
  has been disabled since late_initcall on the working kernel all along**;
  its "pet every 10 s" re-disabled a stopped watchdog. (File:
  `drivers/watchdog/omap_wdt.c:92-113` in pristine 7.3.3.)
* **WSPR enable resumes the counter; only WTGR reloads it.** Candidates
  B/D/E/F/G all died ~1 s of wall time after the Tuxes (operator) despite
  kick/reprogram/pet variants; adding an immediate WTGR kick after enable
  (candidate H) boots. Bootloader window arithmetic fails for every
  no-kick variant and fits "resume remaining ~2 s at late_initcall"
  (artefact: candidate ring tails ending mid-printk at 0.772 s kernel-ts,
  `session-95-boot-investigation.md` timings re-read).
* New `0009`: polled disable at `gic_of_init` (fail-safe bridge), then at
  late_initcall: disable → WLDR `0xffe2b400` → enable → **immediate WTGR
  kick** → pet WTGR every 10 s (2 s if WLDR readback fails). Any failure
  before the enable leaves WDT2 off (= candidate C, which also boots).
  File: `devices/blackberry-playbook/kernel/0009-wdt2-pet-timer.patch`
  (regenerated mechanically from the flashed source; applies to pristine).
* **Stripped `0900` still applies on top of 0001–0010** with 0 rejects
  (verified on a fresh pristine extract; needed a trailing-blank-context
  fix in the async.c hunk and `pb_wdt_probe();` as *context* in the
  `gic_cnt` hunk). Production total now 0001–0010 (~50 files); debug total
  unchanged in capability.
* **The pmbootstrap kernel package now builds from source**: pristine
  7.3.3 + 0001–0010 + config + pvrsgx vendor drop, via
  `pmaports device/community/linux-blackberry-playbook` (rewritten from
  prebuilt-tarball wrapper to source APKBUILD, layout unchanged). r5
  (pkgrel 5, composite.h guard) boots the clean rootfs [ring + SSH-less
  ACM `uname` = `7.3.3 #6-winchester SMP`].
* **genksyms CRC flip pinpointed**: adding `0900`'s
  `#include <linux/pb_event.h>` to `drivers/base/power/runtime.c` *alone*
  (calls removed) flips `__pm_runtime_resume` CRC `0xa7ec91ee` →
  `0xde911a5e` (the working kernel's value). Reproduced by hand-running
  `genksyms` on preprocessed `runtime.c` both ways. Consequence: hd3's
  pre-existing modules cannot load on any instrumentation-free kernel —
  modules must be rebuilt per kernel (normal; do **not** keep pb_event.h
  to chase CRCs).
* **Clean-rootfs kernel oops found and fixed**: NULL deref in
  `dev_driver_string()` via `__dynamic_dev_dbg` ← `eth_open` (u_ether)
  when `ip link set up` runs before gadget bind (`dev->gadget == NULL`,
  DBG macro formed `&(NULL)->dev` = 0x48). Enabled by
  `CONFIG_USB_GADGET_DEBUG=y` + `DYNAMIC_DEBUG`. Fixed in `0003`:
  NULL-guard all five composite.h messaging macros (r5 kernel). Evidence:
  `cheip-kmsg.log` oops (`Unable to handle kernel NULL pointer dereference
  at virtual address 00000080`, PC `dev_driver_string+0x0`) + source read
  (`include/linux/usb/composite.h:624`, `u_ether.c:634`). After r5: USB
  gadget enumerates and stays up (operator + `lsusb 1d6b:0104`).
* **Cheip shell crash-loop has two stacked causes, both fixed**:
  (1) `cheip-session` picks `linuxkms-*-mdp` when `/dev/dri/renderD128`
  exists (omapdrm does) — the mdp backend pokes MSM registers; forced
  `linuxkms-software` via device `shell.env` (jflte precedent).
  (2) The pmbootstrap-built shell SIGILLed after first render
  (`EXIT=132`, live ACM run): upstream APKBUILD armv7 RUSTFLAGS =
  `cortex-a7 +vfp4` (Lumia 735 tuning) emits `vfma`/`vrint` (2143 hits in
  stripped binary) — illegal on OMAP4430 Cortex-A9/VFPv3. Fixed locally:
  `cortex-a9 +neon` (no vfp4). After rebuild: `fps: fixed 60`, lockscreen
  up (operator saw UI; log stable at 3 starts).
* **Clean rootfs boots to the Cheip lockscreen** [operator visual],
  shell stable (`/var/log/cheip-shell.log`: backend linuxkms-software,
  60 fps fixed, libinput touch flowing).
* **`local/pristine/linux-7.3.3/` was contaminated** (4 `PlayBook` markers
  in `irq-gic.c`, mtime Dec 8 23:18) — re-extracted from the tarball at
  operator's prompt; verified `grep -c PlayBook … = 0`.
* End-of-session bench state measured from media: region 0 LoadEnd
  `0x80B16654` (= r5 image end), region 1 (64 MiB @ raw `0x29000000`)
  sha256 `fe1037c2d3c144fe…`, hd3 ext4 magic `53ef`, `BOOTCTR_FCTRY
  0x21` [ACM python reads of `/dev/mmcblk1`].

## Inferred (reasoning from evidence, not directly measured)

* **Why B (identical reprogram to the working kernel) died while the
  working kernel lives**: its trailing poll-less disable landed there and
  raced in candidates (timing/layout sensitive). Evidence: candidate
  deaths are deterministic per build (B/D/E/F/G all die ~same wall time;
  C's polled disable always lands). Strength: moderate — the resume-vs-
  reload mechanism is proven by H booting; the race specifics are inferred.
* **The early `pb_wdt_probe` kick in the monolith was also a disable**,
  i.e. the working kernel has run with WDT2 disabled since ~0.4 s of every
  boot (not petted). Strength: high (register semantics read from mainline
  `omap_wdt.c`; the disable sequence is byte-identical).
* **Wi-Fi association failure in the clean stack is *not* the MAC
  randomisation** (conf applied live; MAC stable across scans and connect
  attempts, `14:74:11:8f:9c:c3`). Auth to the correct BSSID
  (`58:90:43:66:e8:77`) times out after 3 tries in ~33 ms, scans take
  1–3 min for a 2 m AP, and the firmware watchdog fires spontaneously
  (counts 1–6 per boot). Strength: the *symptoms* are measured; the cause
  is unisolated (see Unknown).
* **Region 1 content changed between the session-95 close table
  (`20a5edd3…`) and now (`fe1037c2…`)** with no region-1 write in this
  session's flash logs (only `0x825`/`0x4915` writes found). Likely a
  session-95-late flash after that table was written. Strength: low —
  recorded, not resolved (see Superseded).

## Dead ends and wrong assumptions

* **"No early kick before late_initcall" as the whole story (candidate
  B).** B added the gic-init kick + retained reprogram/pet and still died
  at 4.3 s (kernel-ts) mid-module-loads. Killed by: ring `prev` via quiet
  readback ending after wlcore CRC errors, no panic. The kick was a
  disable (wrong register semantics), and even a correct-semantics
  variant (G: polled disable + reprogram + WTGR *pet*) died — the missing
  piece was the WTGR reload *immediately after enable*.
* **"DEBUG_LL backend alone explains the reset" (candidate A + 0010).**
  A (0001–0010, backend present, DEBUG_LL ring live) still reset-looped;
  its ring tail ends mid-printk at 0.772 s in `omap_hsmmc` probe. The
  backend was necessary (config trap) but not sufficient — WDT2 resume
  semantics were the other half. Killed by: hand-editing the backend into
  the candidate and flashing it (bootloop, ring readback).
* **`pb_state_init` mappings as the missing piece (candidate F).**
  Adding its four ioremaps (CM1/CM2/MPU_PRM/SYNC32K) changed nothing —
  F bootlooped identically. Killed by: F flash + operator observation.
* **"Just build in /tmp and flash the candidate per HANDOFF §3."** The
  prescribed DEBUG_LL-off candidate writes nothing to the ring (empty
  `prev` proves only "died early"); the backend-live candidate was the
  informative experiment. Also: my first ring read used the *verbose*
  restore boot, whose 58K-char log wrapped the 32.5K ring and destroyed
  the candidate's segment head — use the silent readback image when the
  segment head matters (operator's method).
* **Shell "did not start" = missing service.** The service was started
  and respawning; the real causes were the mdp backend selection and
  then SIGILL. Killed by: running `cheip-session` manually on ACM
  (`Illegal instruction, EXIT=132`) after fixing the backend env.
* **NVS variant as the Wi-Fi cause.** Swapping
  `wl128x-nvs.bin` (firmware-nvs `547e62d7…` → firmware `9a7b8418…`) on
  the running rootfs + reboot changed nothing (MAC identical
  `14:74:11:8f:9c:c3` either way — NVRAM deviceinfo MAC, per report
  197); auth still instant-timeout. Killed by: A/B on device.
* **Flash via `nohup … &` + shell timeout.** The 60 s tool timeout killed
  the tracked-session flasher mid-stream on the 1.5 GB container (group
  SIGTERM; log lost to buffering). Killed the session's first both-
  regions attempt; relaunched as a tracked background task. Also wasted
  a bootrom window polling `lsusb` instead of flashing immediately
  (operator correction, noted).

## Unknown / open questions

* **Why association fails in the clean stack** (auth TX instantly
  rejected, slow scans, spontaneous FW watchdog, all on r5 kernel +
  clean rootfs; hand stack worked). *Settle with:* module-swap bisect
  (host-gcc wlcore/wl12xx/mac80211 .ko onto clean rootfs via ACM/scp)
  or a dyndbg capture of the wlcore TX rejection reason with NM stopped
  and wpa killed (attempted; wpa orphan contention muddied it).
* **Whether the Alpine-gcc kernel build is the delta** (vs userspace
  NM/wpa versions — same NM 1.58.1 in cache as hand rootfs).
  *Settle with:* host-toolchain kernel (img17) + clean rootfs reached
  the auth test — but H+clean froze at the lockscreen twice (ACM dead,
  shell unresponsive) for a separate, undiagnosed reason. *Settle with:*
  reproduce H freeze via ring (quiet capture after H boot, no power
  cycle) or skip H entirely and bisect modules (above).
* **The pre-printk death of the first pmbootstrap image (r2)** — ring
  `prev` was 50 chars ("Uncompressing Linux… done") while the same
  image once froze at the logo. Empty-initramfs (proven offline in
  r2/r3: 512 B cpio) explains a logo freeze that never resets (panic=0
  + petted WDT2); the 50-char variant remains unexplained (sequences
  muddled by operator power-offs wiping DRAM). *Settle with:* only if
  it recurs — r4/r5 boot reliably.
* **Region 1 hash discrepancy** (`fe1037c2…` now vs `20a5edd3…` in
  STATE session-95 close). *Settle with:* operator memory or a
  session-95-late flash log; recorded as measured-now.
* **Ganesh prototype** (ROADMAP 7a-cheip-renderer) — unchanged, still
  the renderer's open question. Software renderer stands meanwhile.
* **Cold-boot Wi-Fi delay** (~2 min to associate unattended, hand
  stack) — still open (ROADMAP 7a-wifi); clean stack currently doesn't
  associate at all, which masks it.

## Superseded / uncertain

* **`0009`'s original claim** ("reprograms to 58.6 s and pets every 10 s";
  "well inside 7.8 s"): wrong on both counts — the "pet" was a poll-less
  disable, and the loader window has only ~2 s left at kernel entry.
  Current statement: `0009-wdt2-pet-timer.patch` header (session 96
  rewrite) + trap 493.
* **STATE session-95 region-1 value** (`20a5edd3…`): superseded by the
  session-96 media measurement (`fe1037c2…`, method identical). Cause
  unknown; see Unknown.
* **HANDOFF §3's candidate prescription** (0001–0009, DEBUG_LL off):
  superseded as an experiment design — a DEBUG_LL-off candidate's ring
  is empty by construction. The informative candidate carries the
  backend. (HANDOFF rewritten accordingly.)

## Artefacts produced

* `devices/blackberry-playbook/kernel/0010-debug-ll-backend.patch` (new;
  backend + vmalloc export + McBSP fields from 0900).
* `devices/blackberry-playbook/kernel/0009-wdt2-pet-timer.patch`
  (rewritten: polled disable at gic init, WTGR reload after enable).
* `devices/blackberry-playbook/kernel/0003-generic-fixes.patch`
  (+composite.h NULL-guards; header counts updated).
* `devices/blackberry-playbook/kernel/0900-debug-instrumentation.patch`
  (stripped of the 0010 hunks; still applies on top, verified).
* `devices/blackberry-playbook/APKBUILD` + `files/` (shell.env,
  99-playbook-wifi.conf, playbook-acm-getty.start,
  playbook-screen-timeout.start, ti-connectivity/ firmware) —
  `cheip-device-blackberry-playbook` package (jflte shape); copies in
  pmaports `main/cheip-device-blackberry-playbook/`.
* pmaports (gitignored): `linux-blackberry-playbook` source-build
  APKBUILD (r5), `main/cheip-shell` (0.6.34-r1, A9 flags),
  `main/postmarketos-ui-cheip` (0.6.34), `main/cheip-app-calculator`
  (staged, unbuilt — needs prebuilt calc binary), `config/
  pmbootstrap-cheip.cfg`, runner scripts in `local/work/build96/`.
* Local cheip clone commit `291d3de` (gbmdisplay stencil fix) — was
  uncommitted since session 91; committed this session.
* Images (workspace `local/work/build96/` + wayback folder):
  `img17/kernel.img` crc `0x1EB25E3C` (host-built prod proof, also
  saved as `region0-wayback/kernel-0x1EB25E3C-prod-0010.img`),
  `imgpmb5/kernel.img` crc `0x8A551A42` (**currently on region 0**),
  `imgpmb4` crc `0xC0034D81` (first pmbootstrap boot), rootfs images
  `rootfs-cheip3.img`, `rootfs-cheip4.img`, `rootfs-cheip5.img`
  (sha256 `ce71f4fe…`, carries cheip-device r2: NM conf + timeout
  script baked — **not yet flashed**; live-applied equivalents are on
  the running rootfs).
* `local/pristine/linux-7.3.3/` re-extracted pristine (operator prompt;
  trap 491 updated).
* Build tree moved `/tmp/v96` → `local/work/build96/` (operator:
  build in workspace; `-j12`).
