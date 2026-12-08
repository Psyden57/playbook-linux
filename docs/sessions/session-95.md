# Session 95 (absolute; Linux-era 89) — plan: GPU rendering, from the bottom up

> **A PLAN, not a record of bench work.**  Written at the session-94 close, at
> the operator's direction, and numbered as the next session.  The session-94
> record is `docs/sessions/session-94.md`.  Read `NUMBERING.md` first.

Date: 2026-12-08.  Nothing here has been executed.

## The job

Get the desktop **rendering on the GPU, smoothly**, and in a way that can be
**upstreamed**.  The operator's opening: *"going back to bare Linux 7.3.3 and
starting postmarketOS again from scratch would also help with getting this port
clean and upstreamed."*

Two things are therefore in scope that were not in session 94:

1. **Speed on the GPU.**  Session 94 measured the software renderer at **30 fps**
   and the FemtoVG GL path at **3 fps** (`STATE.md`, `ROADMAP 7a-cheip-renderer`,
   trap 485a).  The GPU is not slow — fill rate is excellent — the closed DDK
   charges **~0.16 ms per draw call** and FemtoVG emits one draw per path.
2. **A clean port.**  The current kernel patch is **67 files, +7546/−84**, and a
   large part of it is bring-up instrumentation (`pb_event` checkpoints in
   `mm/`, `init/`, `kernel/async.c`, `base/power/runtime.c`, `gpio-omap.c`,
   `ti-sysc.c`, `do_mounts.c`, `main.c`, `head.S`/`compressed/*`) plus one-off
   experiments.  That cannot be sent upstream as it stands.

## Read first

`docs/project/STATE.md` (session-94 close), `docs/sessions/session-94.md`,
`ROADMAP.md` `7a-restore` (first), `7a-cheip-renderer`, `7a-cheip-gl` and
`7a-port-clean`, `KNOWN-ISSUES.md` traps 483/485/485a, `DECISIONS.md` §146/§147,
and — the target shape — `local/work/cheip-os/docs/PORTING.md` (read in session
94; it defines the per-device layout `devices/<codename>/kernel/*.patch`,
`device.json`, and the bring-up order display → touch → USB → battery → Wi-Fi →
**GPU** → …).  The parked Kumo/open-stack material is in
`docs/parked/KUMO-LINE.md` — not needed for this session.

## Step 0a — RESTORE THE SYSTEM STACK FIRST (found at the session-94 close)

**This comes before everything else in this document.**  The catacomb removal in
session 94 ran `apk del postmarketos-ui-catacomb …` and **purged 215 packages**,
because that UI package was the dependency hub for the whole Nura system stack.
Gone: `networkmanager` (+ wifi/cli/tui/wwan), `wpa_supplicant`, **`dbus`**,
`polkit`, `elogind`, `pipewire` (×6), `pulseaudio` (×6), `alsa-utils`/`-ucm-conf`,
`bluez`, `plymouth`, and basics such as `dmesg`, `lsblk`, `findmnt`, `flock`,
`hexdump`, `ifupdown-ng-*`.  On the unit that means **no Wi-Fi** (Cheip's Wi-Fi
page drives `nmcli`, which does not exist, and there is no system D-Bus), **no
audio**, no Bluetooth, no boot splash, and **no DNS** — so it cannot repair
itself online.  Display, touch, the session and `usb0`/ssh are unaffected.

**Why it is first:** a Wi-Fi-less unit cannot fetch a build dependency, and a
half-system cannot be offered as a clean port.  Everything below assumes a
working system.

**How.**  Offline, from the host cache `local/work/nura/work/cache_apk_armv7/`
(every purged version is there; the unit's own list is `/var/log/apk.log`,
`grep Purging`, 224 lines).  Push and `apk add --allow-untrusted` in closures —
**dbus + dbus-openrc first**, then `networkmanager` +
`networkmanager-wifi`/`-openrc`, `wpa_supplicant` + `wpa_supplicant-openrc`
(**not `iw`** — never installed, not purged) — then `rc-update add dbus default`, `rc-update add NetworkManager default`,
start them, and confirm with `nmcli dev wifi list`.  Restore audio/Bluetooth/
plymouth the same way afterwards if wanted.  **Full recipe: trap 483.**

**Verify before moving on:** `nmcli -t -f RUNNING,STATE general`, a non-empty
`nmcli dev wifi list`, and `wlan0` reaching `state UP`.

## Step 0 — decide the renderer question with one measurement, not a build

**Do this after step 0a, and before any build; it decides whether the rest of
the GPU work is worth it.**

The claim to test: a **batching** GL renderer fixes the 3 fps.  Before building
`device-skia` (heavy: skia-safe, clang, libstdc++ for armv7), prove the premise —
that Skia's per-draw cost is not the same wall.

* Cheap precursor: the **SGX is a TBDR**.  On PowerVR the usual trick is to
  render a frame into an FBO/texture and blit once, because per-draw cost stays
  but per-kick cost drops.  Test whether FemtoVG's cost is per *kick* or per
  *state change* by timing `glDrawArrays` with (a) no state change between
  draws, (b) femtovg's actual per-draw sequence (2×16 uniform uploads + 6 state
  changes).  `tools/bench/gpu/pvr-gles-bench.c` already has the skeleton; case
  (a) is the 63 ms/400 result.
* Also chase the anomaly the benchmark printed:
  **`PVR:(Error): SGXKickTA: TA went out of Mem and SPM occurred`** on a trivial
  workload.  TA memory exhaustion per kick is a plausible cause of a fixed
  per-kick cost, and it is a *concrete* lead, unlike "the driver is slow".
* **Gate:** if a realistic batching-style draw sequence is still ~0.16 ms/draw,
  the GPU cannot be made smooth through GL on this DDK and the answer is to keep
  the software renderer and say so in the docs.  Record the number either way.

## Step 1 — the clean base (the operator's suggestion)

The point is a port that can be offered upstream, and a tree where a GPU
regression is attributable.  In order:

1. **Inventory the current patch by purpose.**  `kernel/patches/0001-...7.3.3.patch`
   has ~67 files.  Split it into (a) **board description** (the DTS is the real
   upstream vehicle), (b) **new drivers** (`playbook-munin`, `playbook-wm8994`,
   `isl9519`, `cm3217`, `leds-fan5702`, `pbmon`), (c) **upstream-driver fixes**
   that are generic and submittable (`u_ether` alignment, `omap2430` mailbox
   mutex, `phy-twl6030-usb` comparator lifetime, `wl12xx` CAM/firmware floor),
   and (d) **bring-up instrumentation** (`pb_event`/`pr_debug` checkpoints) and
   board hacks (`omap4-common.c` DRAM barrier off, `clk-twl.c` clk32kg enable,
   `twl-core.c` watchdog reload).
   **Deliverable:** the line counts per class, and a `devices/blackberry-playbook/`
   layout that mirrors Cheip's `PORTING.md` — even if the final home of the
   patch is this repository, the shape should be the one upstream expects.
2. **Drop class (d) from the production patch** and keep it in a separate,
   clearly-marked debug patch.  Everything that was only needed to *find* a bug
   must not ship in the thing being upstreamed.
3. Only then consider whether a **bare 7.3.3 + fresh postmarketOS** rebuild is
   needed to prove the cleaned patch boots.  That is a flash cycle; per
   `SAFETY.md` and trap 353, plan it as a deliberate, operator-approved step, and
   keep the current hd3 image (`5d3eac8f…`) as the way back.

**Do not** rebuild from scratch before step 1's inventory: the information about
which hunks are essential lives in the tree as it is now.

## Step 2 — the GPU, bottom up (after step 0 says it is worth it)

Follow the bring-up order in `PORTING.md`, not the UI: a renderer problem is only
diagnosable once the display stack below it is boring.

1. **Display**: is `omapdrm` doing plain dumb-buffer scanout with no
   overdraw on every flip?  Confirm `SLINT_DRM_FLIP=1` behaviour, the pitch, and
   that a flip is one commit (`/sys/kernel/debug/dri/0/framebuffer`).
2. **GPU driver**: `card1`/`renderD129` with the closed DDK.  Check the TA memory
   limit (`SGXKickTA: TA went out of Mem`) and whether a larger TA/parameter heap
   removes the SPM transition.
3. **Mesa**: `pvr_dri` allocations and whether the GL path's GBM buffers are the
   same dumb buffers the software path uses.
4. **Renderer**: only now compare FemtoVG against Skia with the step-0 number in
   hand.

## Step 3 — the glyph/icon defect, properly

`ROADMAP 7a-cheip-gl` is **open and intermittent**: seen damaged at
`SLINT_SCALE_FACTOR` 1.0, 1.5 and 2.0, on separate runs.  Every A/B in session 94
was a single run per arm, which cannot settle an intermittent artifact
(trap 485).  **Do not A/B it again until there is a deterministic reproducer.**
The lead worth trying: force a full redraw of the lock screen immediately after
boot (or a rotation, which re-renders everything) and see whether damage appears
every time — an artifact that appears only on *incremental* redraw points at
damage tracking, not at AA.

## The rules that still apply

* `SAFETY.md` before any write; one variable per boot; ask before flashing; the
  agent never writes RPMB/NVRAM/MCT.
* **Ask before stopping `tinydm`** (trap 353); a compositor switch over a live
  DSI link can wedge the panel, so one switch per boot where possible.
* **Do not treat a single run as evidence** (trap 473 / 485).  The session-94
  GPU numbers are the exception to distrust — they are repeated and large
  (3 vs 30 fps, 63 ms vs 0.1 ms).
* A measurement taken while another client holds DRM master is meaningless
  (trap 481).

## State inherited

Cheip OS is the session (software renderer, 30 fps), catacomb removed, the Mesa
and libdbm patches live, GLES guard deployed, 0 `PVR_K:(Error)`.  Full table in
`STATE.md`.  **The unit is on the vendor-stock `pvrsrvkm`** at the close —
restore `…ko.keep-s94-gem` (`1b561565…`) before any Kumo work.
**And 215 packages are missing — see step 0a.**
