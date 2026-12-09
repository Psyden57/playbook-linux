# Handoff — session 95 (absolute) → session 96

Self-contained.  **A paste-ready kickoff prompt is at the end (§6).**
Numbering: the reports call the Linux-era sessions "session 1…N", i.e. absolute
`N+6` — this handoff is for **absolute 96 = Linux-era 90**, written at the
session-95 close.  See `docs/sessions/NUMBERING.md`.

> **SESSION 95, one line each:** the purged system stack is **restored** and the
> unit is online; **Wi-Fi is fixed** (NetworkManager's per-scan MAC
> randomisation, not the firmware); the renderer question is **re-measured with a
> barrier that works** and a Ganesh prototype is the next step; the 67-file
> kernel patch is **split by purpose with DT bindings**; and **the production
> subset of that split does not boot** — that is the blocking item.
>
> **THE ONE JOB NEXT: find the remaining functional hunk in `0900` by reading a
> failed boot's breadcrumb ring.**  §3 is the exact procedure, and trap 489 says
> why it now needs no readback image.  Everything else here is background.

## 0. The job, and where it stands

**Goal.**  A clean, upstream **Linux 7.3.3** on a **BlackBerry PlayBook**
(OMAP4430 ES2.2 "winchester", secure device), booting our chainloader image in
media region 0 with an initramfs that hands PID 1 to a real root on **hd3**,
with a GPU-accelerated desktop (compositor **and** clients), and a modern
browser.  Linux, the root, the display, the peripherals, SSH and a desktop are
**done**; the desktop is **Cheip OS** on the **software** renderer.

**Where it stands (session 95 close).**

* **The unit is healthy** and runs `7.3.3 #2 SMP` from region 0 crc
  **`0xD68C2EF8`** — the split series `0001–0006` **plus** `0900`.  Panel
  correct, desktop up, Cheip holding `card0`, 0 `PVR_K:(Error)`, Wi-Fi connected.
* **`0001–0006` without `0900` does not boot.**  Panel lights, both Tux appear,
  then reset in 1–2 s, looping.  `panic=0` is in the bootargs, so this is
  **WDT2** (loader window 7.812 s, `WLDR = 0xfffc1800` @ 32.768 kHz), not a
  panic.  `0001–0009` (with the three extracted functional pieces) still fails.
* **So `0900` holds at least one more functional hunk** than the three already
  found, and the tracked config additionally requires `CONFIG_DEBUG_PLAYBOOK_BC`,
  a symbol only `0900` defines.

The open work, in order: **`7a-port-boot` (below)**, the **board DT
`dtbs_check`** cleanup, the **Ganesh prototype** (`7a-cheip-renderer`), the
**cold-boot Wi-Fi delay** (`7a-wifi`), the **glyph defect** (`7a-cheip-gl`, needs
a reproducer), then the from-scratch rebuild.

## 1. Bench state at the session-95 close (measured on the unit)

| item | value |
|---|---|
| OS | **Linux `7.3.3 #2 SMP Tue Dec 8 21:08:38`** `armv7l` — built from the split series + `0900` **as it was before the functional hunks were extracted**.  The same *code* is now `0001–0009` + the stripped `0900`; only the patch split changed, so a rebuild today gives the same behaviour, not the same bytes.  Do not try to reproduce this image byte-for-byte from the current patches — use the saved binary. |
| region 0 | **`0xD68C2EF8`** — measured from media: `LoadEnd` at `+0x08` → `0x9F7814` bytes from raw `0x8100000`; `end-8` magic `0xD7C82D1F`; CRC recomputes.  sha256 `ec4dc7a2…` |
| region 1 | **`20a5edd3a791…`** — measured, 64 MiB at raw `0x29000000`.  Unchanged |
| hd3 | ext4 magic **`53 ef`** at raw `0x49000000 + 1024 + 0x38`; root `/dev/loop0` ext4, `LABEL="pmOS_root"`, UUID `aed244ce-021b-4bd8-9031-05c4a56dd213` |
| `BOOTCTR_FCTRY` | **`0x30`**.  The experiments took it `0x31 → 0x16`; `/init` then **topped it up** (`0x16 -> 0x32`, `PASS`).  Health check, not a budget — but a boot loop does spend units |
| CPU | `nproc` 2 |
| GPU | `card0`/`renderD128` = **omapdrm** (scanout, `card0-LVDS-1`, 1024x600); `card1`/`renderD129` = the **closed `pvrsrvkm`**; **0 `PVR_K:(Error)`** |
| module | **vendor-stock `56eac1ba…`**; `…ko.keep-s94-gem` = `1b561565…` beside it.  **Restore the GEM build before any Kumo work** |
| libraries | `libGLESv2_PVR_MESA` **`5727eaa7…`** (guard), `libdbm` **`fb3b3350…`** (patched), `libgbm` **`3b95d1b8…`** |
| session | **Cheip OS** via tinydm; `cheip-shell` holding `card0` |
| renderer | **`linuxkms-software`**, `SLINT_SCALE_FACTOR=1.0`, `SLINT_DRM_FLIP=1` |
| net | `usb0` `169.254.0.1/16` UP, dropbear; **`wlan0` connected** on `TeleCentro-AW` (2.4 GHz, ch 11), DNS working, `apk update` reaches 4 mirrors |
| Wi-Fi | **FIXED** — trap 487.  `rootfs/cheip/99-playbook-wifi.conf`; 2/5 → **11/11** associations.  5 GHz still unusable (`NO_IR`, `country=00`) |
| deployed | `cheip-shell` `81244379…`, launcher `744eb559…`, `99-playbook-wifi.conf` `0649d3f0…` |
| panel / battery | `card0-LVDS-1` connected, `bl_power` 0; `Full`, 100 %, 4.156 V |
| **way back** | **two images, both saved and hash-verified:** `local/work/region0-wayback/kernel-running-0x02C1DDC2.img` (sha256 `70474c01…`, the *pre-session* build) and **`kernel-0xD68C2EF8-split+0900.img`** (sha256 `ec4dc7a2…`, the build on the unit now, verified byte-identical to media).  Restore either with `--dest-block 0x825` |

**No restore is needed.**  The unit boots and runs; leave it on what is there.

## 2. What session 95 established (do not re-derive)

### The stack restore, and the package the recipe missed

**`dbus-daemon-launch-helper`** — its own package — is what blocks Wi-Fi when
missing: without it every D-Bus *activation* fails with ENOENT while
`wpa_supplicant` itself is fine.  Also: the OpenRC service is
**`networkmanager`** (lowercase), `apk`'s trailing `1 error` is the mkinitfs
trigger and is harmless, and `rfkill`'s runlevel link had to be **deleted**
because `CONFIG_RFKILL` is not in the kernel.  **Trap 483.**

### Wi-Fi: it was NetworkManager, not the firmware

NM defaulted to `wifi.scan-rand-mac-address=yes` with no `NetworkManager.conf`
present, so it set a **new MAC for every scan**; on `wl12xx` that restarts the
firmware, which trips its own watchdog (`pc 0xc0011d80`) and reloads, killing the
association.  Fixed by `rootfs/cheip/99-playbook-wifi.conf`: **2/5 → 11/11**.
**Trap 487.**  Rejected as causes, do not retry: `powersave=disable` (no effect)
and the PSK (always correct).  **Residual:** a cold boot can still take ~2 min to
associate — `ROADMAP 7a-wifi`, a *different* fault.

### The renderer: batching is the cure, and Skia needs a prototype

**`glFinish` is not a barrier for FBO work on this DDK** (trap 486) — session 94's
batched numbers were lower bounds.  Re-measured with a readback barrier: femtovg
**0.133 ms/path**, the same geometry batched **0.0126 ms/element**, `≈3 fps` at
2 500 paths.  **The next step is a Ganesh prototype, not a build** (DECISIONS
§148).

### The split

`devices/blackberry-playbook/kernel/` is canonical — **ten patches** (`0001`–`0009`
plus `0900`) and four DT bindings that validate clean — with
`kernel/patches/7.3.3-series/` as **symlinks** to it and the monolith archived at
`kernel/archive/monolith/`.  The folder passes Cheip's `tools/device_check.py`.
**All ten apply in order to pristine 7.3.3 with 0 rejects**, and `0900` also
applies alone (verified against `local/pristine/linux-7.3.3.tar.xz` — see the
warning in §4).  **Do not regenerate `0005` from the original patch**: that
reintroduces the `pb_event` dependency (`DECISIONS §149`).

## 3. THE NEXT EXPERIMENT — read a failed boot's ring (one flash, no guessing)

**Why it will work:** the breadcrumb ring is readable from the running kernel.
`CONFIG_DEVMEM=y` and **no** `CONFIG_STRICT_DEVMEM`, so `/dev/mem` works.
Session 95 **verified** this: a dump of `0x90000000` returned 32 768 bytes with
`RHND` (`0x444e4852`) at `+0xB8` and live console text in the stream.  **Trap
489** has the layout and the gotchas.

**Inputs.**
* `local/work/ringdump` — an ARM static binary (already pushed to `/tmp/ringdump`
  on the unit during session 95).
* The candidate image: `/tmp/img9/kernel.img`, crc **`0x69E1949D`**, i.e.
  `0001–0009` with **no `0900`**.  If `/tmp` is gone, rebuild it: apply `0001`–`0009`
  to **a tree extracted from `local/pristine/linux-7.3.3.tar.xz`** (the
  `local/pristine/linux-7.3.3/` directory is lazily patched — trap 491), extract
  `kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz` into
  `drivers/gpu/drm/` and apply
  `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch`, configure from
  `kernel/winchester-7.3.3.config` with `DEBUG_LL` / `DEBUG_PLAYBOOK_BC` /
  `EARLY_PRINTK` **off**, `make zImage` +
  `make ti/omap/omap4-winchester.dtb`, then
  `OUTDIR=/tmp/imgN python3 tools/build_kernel_image.py`.
  **Use `OUTDIR=`** — the builder ignores `argv` and overwrites
  `boot/chainloader/kernel.img` (trap 488).
* A copy of the **current working image**, to restore afterwards.

**Steps.**
1. **The working image is already saved** — `local/work/region0-wayback/
   kernel-0xD68C2EF8-split+0900.img`, sha256 `ec4dc7a2…`, verified
   byte-identical to media at the session-95 close.  Nothing to extract; just do
   not overwrite it.
2. Flash the candidate to block `0x825`, then `reboot -f` **within ~2 s** (start
   the flasher first, then reboot, or the unit sits in the bootrom and never
   boots — this is what wasted session 95's attempt).  Let it reset **at least
   twice**; the ring accumulates and the prev/prevprev headers delimit the boots.
3. Flash the **working** image back and let it boot, then:
   ```sh
   cat local/work/ringdump | tools/pbssh.sh 'cat > /tmp/ringdump && chmod +x /tmp/ringdump'
   tools/pbssh.sh '/tmp/ringdump 90000000 8000 /tmp/ring.bin'
   tools/pbssh.sh 'cat /tmp/ring.bin' > /tmp/ring.bin
   ```
   Convert to the `"%08x: %08x"` word listing `pb_ring.py` wants, then
   `python3 tools/pb_ring.py decode /tmp/ring.txt --boot prev` (and `prevprev`).
   **`pb_ring.py dump` shells out to the QNX `memdump3` and does not work against
   our Linux image** — run `ringdump` directly.
4. The failed boot's last `pb_event` code names the hunk.  Look it up in `0900`.

**What each result means.**
* **Last code in the GIC block** — after the WDT hunks were extracted, what
  remains there is `pb_state_init` (`pb_event_init` + the CM1/CM2/MPU_PRM/
  SYNC32K/WDT2 `ioremap`s), `pb_state_tick`, `pb_gic_census`, `pb_secure_prep`
  and `pb_smc_tick`.  If the last code is one of those, the missing piece is an
  **ordering** dependency at `gic_of_init` time, not a driver: the likely fix is
  to move the `pb_state_init` mapping/kick into `0009` so it happens at the same
  point without the trace patch.  (`pb_wdt_*` are `0009`'s now, not `0900`'s.)
* **Last code is `0x8000`/`0x8100`/`0x8200`** (initcall level markers) → the
  failure is *after* the GIC probe and the answer is in initcall order, not the
  watchdog; look at what probes immediately after.
* **Last code somewhere unexpected** (mm, initcall, mmc) → that hunk is
  functional; extract it into its own production patch exactly as
  `0007`/`0008`/`0009` were done, and re-test.
* **The prev segment is empty** → the boot reset before writing anything, which
  puts the fault earlier than the kernel.  Compare the decompressor stage against
  the working image before going further.

**Cost:** one flash out, one flash back, both images verified, way back in hand.

## 4. Useful local extracts

* **The split's home:** `devices/blackberry-playbook/` — README (totals, the
  `pb_event` story, "THE DISQUALIFIER"), `device.json`, ten patches,
  `kernel/bindings/` (four validated YAML bindings).
* **The deep boot record:** `docs/sessions/session-95-boot-investigation.md` —
  what was ruled out and how, plus the ring-readback procedure.
* **The bench:** `tools/bench/gpu/pvr-gles-bench.c` and that directory's
  `README.md` ("Session 95 — the renderer decision, measured (and why glFinish
  lies here)").  Build with
  `/tmp/cheipbuild/wrap/cc-armv7 -O2 -o /tmp/pvr-gles-bench tools/bench/gpu/pvr-gles-bench.c -lEGL -lGLESv2 -lm`,
  run as root with `MESA_LOADER_DRIVER_OVERRIDE=pvr`.
* **The restore:** trap 483; `tools/bench/push-apk95.sh`; the host cache
  `local/work/nura/work/cache_apk_armv7/` (945 files, 817 MB).
* **The pristine tree — read this before any "applies to pristine" test.**
  `local/pristine/linux-7.3.3/` is **NOT pristine**: it is a patched working tree
  (it has `PlayBook` markers in `drivers/irqchip/irq-gic.c`), and it is
  gitignored, so `git status` there proves nothing.  Session 95 ran a whole set of
  "applies to pristine" checks against it and they were meaningless.  **Extract
  the real thing** from `local/pristine/linux-7.3.3.tar.xz` (162 MB) —
  `grep -c PlayBook <tree>/drivers/irqchip/irq-gic.c` must be **0** before you
  trust a result.  It needs ~2 GB, and `/tmp` is a 7.8 GB tmpfs that fills after
  two such trees: extract one at a time and delete it.
* **Parked Kumo line:** `docs/parked/KUMO-LINE.md`.  Never close or kill Kumo
  (trap 472); do not re-test the WPE permutations or `WPE_DRM_DEVICE=/dev/dri/card1`.

## 5. What could not be verified

* **Which remaining `0900` hunk is functional.**  *Settle with:* §3.
* **Whether a `DEBUG_LL`-only build's different failure mode (no panel at all) is
  a second, separate missing piece.**  *Settle with:* the ring, same run.
* **Whether the board DT `dtbs_check` failures block anything.**  ~273 lines,
  none from the new bindings.  *Settle with:* the DT cleanup.
* **Whether a Ganesh prototype meets the 16 ms budget.**  *Settle with:* the
  prototype.
* **The `7a-wifi` cold-boot association delay.**  *Settle with:* supplicant/NM
  start ordering, `bgscan` tuning, or a firm reason the firmware needs longer.
* **Whether the glyph defect reproduces on a forced full redraw** (trap 485).
* **The `SGXKickTA: TA went out of Mem` anomaly** did **not** appear in five
  runs (0 `PVR_K:(Error)`); not reproducible on this workload, not blocking.

## 6. Paste-ready kickoff prompt

```
PlayBook (OMAP4430 "winchester") — session 96 (absolute; Linux-era 90)

Workspace: this repository — a git checkout.  Map: docs/README.md.

THE ONE JOB: find the remaining functional hunk in
devices/blackberry-playbook/kernel/0900-debug-instrumentation.patch, so the
production series 0001-0009 boots WITHOUT it.  Read HANDOFF.md §3 first: it is
one experiment, its exact inputs, and what each result means.  Do not re-derive
the diagnosis; session 95 measured it.

WHERE IT STANDS.  The unit is healthy, running 7.3.3 #2 SMP from region 0 crc
0xD68C2EF8 (the split series 0001-0006 PLUS 0900): panel correct, desktop up,
Wi-Fi connected, 0 PVR_K errors, BOOTCTR_FCTRY 0x30.  The system stack is
restored and Wi-Fi is FIXED (it was NetworkManager's per-scan MAC randomisation,
trap 487).  What does NOT work: 0001-0009 WITHOUT 0900 resets
1-2 s after SMP — panel lights, both Tux, then reset, looping.  panic=0 is in the
bootargs, so that is WDT2 (loader window 7.812 s, WLDR 0xfffc1800), not a panic.
Three functional pieces were already extracted from 0900 — 0007 (XZ decompressor
over-read), 0008 (ti-sysc no-idle-on-init), 0009 (WDT2 pet timer) — and it STILL
fails, so at least one more functional hunk is in there.

TEST AGAINST A REAL PRISTINE TREE.  local/pristine/linux-7.3.3/ is NOT pristine
(it is a patched working tree, and it is gitignored so `git status` there reports
the wrong repo).  Extract local/pristine/linux-7.3.3.tar.xz and confirm
`grep -c PlayBook drivers/irqchip/irq-gic.c` is 0 before trusting any
patch-applicability result — trap 491.  As of now all ten patches apply in order
to a real pristine tree with 0 rejects, and 0900 also applies alone.

HOW TO FIND IT — the breadcrumb ring is readable from the running kernel, so the
read needs no readback image (trap 489):
    cat local/work/ringdump | tools/pbssh.sh 'cat > /tmp/ringdump && chmod +x /tmp/ringdump'
    tools/pbssh.sh '/tmp/ringdump 90000000 8000 /tmp/ring.bin'
    tools/pbssh.sh 'cat /tmp/ring.bin' > /tmp/ring.bin
Layout is tools/pb_ring.py's docstring: +0x80 count, +0x84 index, +0xB8 "RHND",
+0xBC/+0xC0 prev, +0xC4/+0xC8 prevprev, +0x100 the stream.  The chainloader does
not clear it, so a FAILED boot's log survives as --boot prev from the next
successful boot.  pb_ring.py decode wants a "%08x: %08x" word listing, not the
binary, and pb_ring.py dump shells out to QNX memdump3 so it does not work
against our Linux image — run ringdump directly.

BEFORE ANY FLASH: the working image is already saved twice in
local/work/region0-wayback/ — kernel-0xD68C2EF8-split+0900.img (sha256
ec4dc7a2..., what runs now, verified against media) and
kernel-running-0x02C1DDC2.img (sha256 70474c01..., the pre-session build).  Do not
overwrite them.  Then flash the candidate (0001-0009, no 0900; /tmp/img9
crc 0x69E1949D if /tmp survived, else rebuild per HANDOFF §3), let it reset
TWICE, flash the working image back, boot, dump the ring, decode --boot
prev/prevprev.

TRAPS ADDED THIS SESSION, read before touching the unit:
  488 — tools/build_kernel_image.py ignores argv; ANY argument builds and
        overwrites boot/chainloader/kernel.img.  Use OUTDIR= for test images.
  489 — the ring is readable via /dev/mem (above), with two gotchas.
  490 — a kernel that "builds" may not have rebuilt the files you changed: check
        .o newer than source, and never test buildability by hand-invoking an
        object target.

DO NOT: re-derive the Wi-Fi diagnosis (fixed, trap 487); build device-skia before
a Ganesh prototype number exists (DECISIONS 148); redo the Cheip install or the
catacomb removal; stop tinydm without asking (trap 353); start the bare-7.3.3 +
fresh-postmarketOS cycle (flash cycle, needs operator approval); or A/B the glyph
defect without a deterministic reproducer (trap 485).

BENCH: usb0 169.254.0.1/16 (PB_LINK=usb tools/pbssh.sh; if it times out check
the cable, the host VPN (341) and ufw (342) first).  nproc 2; panel bl_power 0.
Kernel printk goes to the panel; use reboot -f and confirm a fresh uptime; ask
the operator for visual checks; do not screenshot.  An agent never writes RPMB;
NVRAM read-only.  Revert experiments and prove the revert; look up every external
fact; do not call sync (300); /tmp is on the ext4 (354).  There is NO RAM-boot
path.

SAFETY: read SAFETY.md first.  One variable per boot; never unbind pvrsrvkm live
(383).  Flash region 0 only when only it changed; both regions in one bootrom
session only when both changed.  Start the flasher, then reset with reboot -f
within ~2 s, or the unit sits in the bootrom.

WRAP-UP: only the operator decides when the session stops; then record the bench
state, write the session note, update the canonical docs (STATE, HANDOFF,
ROADMAP, KNOWN-ISSUES, DECISIONS), verify with tools/docs_audit.py and
tools/tests/test_offline.py, commit privately and publish the snapshot
(docs/project/REPO-MANAGEMENT.md).

Read the document files in full, to be thorough and not miss anything important.
```
