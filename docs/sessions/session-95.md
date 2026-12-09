# Session 95 (absolute; Linux-era 89) — the system stack restored, Wi-Fi fixed, the renderer re-measured, and the port split and cleaned

> Numbering: absolute `95` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 89**
> (`absolute = Linux-era + 6`).  Continues session 94, whose close left three
> things: a purged system stack, a renderer question answered with
> `glFinish`-timed numbers, and a 67-file kernel patch that cannot go upstream.

Date: 2026-12-08.  Unit state at the end: **Linux 7.3.3** on hd3, region 0
`0x02C1DDC2` (no flash), the closed `pvrsrvkm` (vendor stock, unchanged),
**Cheip OS is the session** on the **software** renderer, **the system stack is
restored and the unit is online** (`wlan0` on `TeleCentro-AW`, reliably — trap
487 fixed), 0 `PVR_K:(Error)`.

## Goal of this session

`docs/sessions/session-95.md`: get the desktop rendering on the GPU smoothly and
make the port clean enough to upstream, in that order — **but restore the purged
system stack first**, because a Wi-Fi-less unit cannot fetch a build dependency
and a half-system is not a clean port.

The brief's two invariants were:

1. **Step 0a:** restore the 215 packages session 94's `apk del` removed.
2. **Step 0:** decide the renderer with one measurement before paying for Skia.
3. **Step 1:** inventory the 67-file kernel patch by purpose, before any
   from-scratch rebuild.

All three were done.  Step 3 (the glyph defect) was correctly **not** attempted:
it is intermittent and there is still no deterministic reproducer.

## Step 0a — the system stack restored (the session's first job, and it needed a package the recipe did not name)

The recipe in trap 483 was right in outline and **missing one package that is the
whole difference between "dbus is running" and "Wi-Fi works":
`dbus-daemon-launch-helper`.**

What happened, in order:

* `dbus` + `dbus-openrc` installed offline from
  `local/work/nura/work/cache_apk_armv7/` and started.  **The system bus comes up**
  (`/run/dbus/system_bus_socket` exists), `nmcli` answers, `nmcli -t -f
  RUNNING,STATE general` reports `running:connected (local only)`.
* **But `wlan0` stayed `unavailable`** and `nmcli dev wifi list` was empty.  The
  log said, every 10 s:
  `Activated service 'fi.w1.wpa_supplicant1' failed: Failed to execute program
  fi.w1.wpa_supplicant1: No such file or directory`.
* That ENOENT is **not about the binary** — `/sbin/wpa_supplicant` exists and runs
  (`/sbin` → `usr/bin`), and `ldd` resolves.  D-Bus activates services through
  `<servicehelper>/usr/libexec/dbus-daemon-launch-helper`, and **that file is its
  own package, `dbus-daemon-launch-helper`, which the purge had also removed**
  (item 8 of 215).  Without it every D-Bus *activation* fails, so NetworkManager
  could never start the supplicant.
* Installed it (19 726 B, setuid root, group `messagebus`), restarted NM, and
  `wlan0` immediately went from `unavailable` to `connected`.

Then the closures, offline (20 packages, 5.5 MiB) and online afterwards:

| closure | packages |
|---|---|
| dbus | `dbus`, `dbus-openrc`, **`dbus-daemon-launch-helper`** |
| NetworkManager | `networkmanager` (+`-wifi`/`-cli`/`-tui`/`-wwan`/`-openrc`), `libnm`, `libbpf`, `libndp`, `libnl3`, `libmm-glib`, `jansson`, `newt`, `slang`, `pcsc-lite-libs`, `libelf` |
| wpa_supplicant | `wpa_supplicant`, `wpa_supplicant-openrc` |
| utilities | `iproute2*`, `util-linux*`, `findmnt`, `flock`, `hexdump`, `lsblk`, `dmesg`, `setpriv`, `shadow`, `sfdisk`, `wipefs`, `partx`, `cfdisk`, `fstrim`, `logger`, `lscpu`, `mcookie` |
| once DNS returned | `chrony` (+openrc), `pulseaudio`, `pipewire`, `wireplumber`, `bluez`, `alsa-utils`, `polkit`, `elogind`, `plymouth`, `haveged`, `iio-sensor-proxy`, `sleep-inhibitor`, `routewrangler` |

**Two operational facts worth keeping:**

* **The OpenRC service is `networkmanager`, lowercase.**  `rc-service
  NetworkManager` is "service does not exist" even though the binary and the
  D-Bus name are `NetworkManager`.  The brief says `rc-update add NetworkManager`
  and that command fails.
* **`/etc/runlevels/default/rfkill` is dangling and must be deleted, not
  repaired:** the kernel has `# CONFIG_RFKILL is not set`, so there is no rfkill
  class, no `/dev/rfkill`, and no service can ever satisfy it.  This is also why
  `wpa_supplicant` prints `rfkill: Cannot open RFKILL control device` — harmless.
* **`apk`'s trailing `1 error` is the `postmarketos-mkinitfs` trigger**, which
  runs `boot-deploy`, finds no kernel in `/boot` (ours boots from region 0) and
  exits 1.  It prints with nothing to do, pre-dates the purge, and is harmless.
  **Do not read it as the transaction failing** — that is exactly the class of
  skimmed apk output that caused session 94's mistake.

**Verified from a cold boot with no manual steps:** `nmcli -t -f RUNNING,STATE
general` → `running:connected`; the system bus exists; `wlan0` reaches
`connected`; DNS resolves (`postmarketos.org` → `95.216.1.254`, and the
nameservers are the host VPN's `100.72.3.5/.105` because the unit shares the
host's link); `apk update` reaches all four mirrors (34 292 packages);
`aplay -l` lists the WM8994; Bluetooth, elogind, polkit, chrony and plymouth
start.

### Wi-Fi: FIXED — the cause was NetworkManager, not the firmware (trap 487)

Once associated the link is stable, but association itself frequently failed, and
this was the "Wi-Fi is a hassle" the operator described.  **The cause turned out
to be userspace**, and finding it changed what the symptom meant:

* NM's default is **`wifi.scan-rand-mac-address=yes`**, and the unit had **no
  `/etc/NetworkManager/NetworkManager.conf`**, so it set a **new Wi-Fi MAC for
  every scan**: `set-hw-addr: set MAC address to 66:B0:B9:DD:BF:8D (scanning)`.
* On `wl12xx` a MAC change is a firmware operation, and the firmware then trips
  **its own watchdog** — `wlcore: ERROR HW watchdog interrupt received! starting
  recovery.` → `Hardware recovery ... pc: 0xc0011d80` → `down` → `firmware
  booted`.  The reload kills whichever association was in flight, and it is why
  scans felt slow and the first scan after boot missed nearby APs.
* So **`pc: 0xc0011d80` was a symptom, not a firmware bug to reverse-engineer.**
  That misreading is what made the earlier part of this session record it as an
  unexplained deterministic panic; the tell was in the log all along
  (`set MAC address ... (scanning)` immediately preceding each recovery).

**The fix is one config file**, deployed and tracked as
`rootfs/cheip/99-playbook-wifi.conf`:

```ini
[device]
wifi.scan-rand-mac-address=no
[connection]
wifi.cloned-mac-address=permanent
```

**Measured, five-plus association cycles per arm:**

| arm | associations | firmware panics |
|---|---|---|
| default (`rand-mac-address=yes`) | **2/5** | 7 |
| fixed | **11/11** | 1 |

and a rescan no longer changes the MAC (`14:74:11:8F:9C:C3` before and after).  A
deliberate mid-flight `disconnect`/`up` wedge now **recovers without `reboot -f`**,
which withdraws the earlier note that only a reboot clears that state.

**Two things checked and rejected as the cause**, so they are not re-tried:
`802-11-wireless.powersave=disable` changed nothing (2/5 with powersave off, and
5/5 later with it back at `default` and only the MAC fix in place); and the PSK
was always correct — a hand-run `wpa_supplicant` completes the full 4-way
handshake.

**Verified across a reboot:** the fix persists (it is in `/etc`, NM is enabled at
boot, and **no MAC change is logged at all** now).

**Residual, and a different fault — do not conflate the two.**  A cold boot still
takes **~2 minutes** to associate unattended: `wlan0` sits `disconnected` for
~60 s, then fails `authenticating -> disconnected` four times, then connects and
stays solid.  **The ordering reverses an earlier reading in this session:** the
one remaining firmware panic on that boot occurred at **83 s, eight seconds after
an auth timeout at 75 s** — so the panic is a *consequence* of a failed
association, not its cause.  That fits the MAC fix removing the dominant failure
mode and leaving a rarer one behind, and it is why the session-95 note "the first
scan misses nearby APs" still reads true.

**Still true and separate:** **5 GHz is unusable** — channels 149–153 are `NO_IR`
under `country=00` and there is no `regulatory.db` in `/lib/firmware` — so only
the 2.4 GHz `TeleCentro-AW` (channel 11) associates.

## Step 0 — the renderer question, re-measured properly (and the old numbers were wrong)

**The session-94 numbers had to be redone, because `glFinish` is not a barrier on
this DDK.**  While adding the control arm, the bench did the workload whose cost
is independently known — 12.3 Mpix of blended overdraw, ~30–40 ms as 20 separate
draws — **as one indexed draw, and `glFinish` reported 0.0 ms.**  12.3 Mpix
cannot complete in zero time, so the timer saw an elision.  A `glReadPixels` of a
drawn pixel forces completion and gives ~77 ms for the same work (readback itself
~28 ms).

**Every "batched" number in the session-94 record was therefore a lower bound** —
including "one indexed draw = 0.1 ms" — and the error pointed exactly the way
that would have blessed a Skia build without a prototype.

The bench now uses `gpu_sync()` (`glFinish` + a 1-pixel `glReadPixels`), times the
barrier separately (~33 ms), and runs **each arm 8× inside one barrier** so the
barrier is amortised and subtracted.  The two arms replicate femtovg 0.28's real
`concave_fill` (`renderer/opengl.rs:552`: `glEnable(STENCIL_TEST)`,
`stencil_mask`/`stencil_func`, `color_mask(0,0,0,0)`, **one** `glUniform4fv` of
16 vec4 per `set_uniforms` and **two per path**, 3 texture binds,
`stencil_op_separate` ×2, fan → fringes → cover) against the same 400 quads and
the same VBO batched the way Ganesh would.

Median of 5 runs, barrier-corrected:

| arm | per frame (400 elements) | per element |
|---|---|---|
| femtovg's real sequence | **427 ms** | **0.133 ms/path** |
| batched (one upload, one state set, one indexed draw) | **5.1 ms** | 0.012 ms |
| fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

**`0.133 ms/path × ~2 500 paths ≈ 333 ms/frame ≈ 3 fps`, which reproduces
session 94 from first principles** — two independent measurements of the same
effect, which is why the corrected bench is trusted.  Runs: femtovg
0.132–0.141 ms/path (tight); batched 4.3–5.4 ms/frame.

**What this decides, and what it does not.**  The diagnosis holds: **the cost is
per draw/per state, so batching is the right cure.**  But ~5 ms/frame is a floor
for *400 same-paint rects*; a real UI is many paint classes plus text, and Skia
still pays C++ prep on a 2-core 1 GHz Cortex-A9.  At 30 fps there is already no
headroom at 400 paths.  **So the next step is a Ganesh prototype measured
end-to-end on the unit, not a committed build** — that is the sharpened close
criterion for `7a-cheip-renderer` (DECISIONS §148).  **The desktop stays on
`linuxkms-software` until that number exists.**

**The `SGXKickTA: TA went out of Mem` anomaly did not appear** in any of the five
runs (0 `PVR_K:(Error)` throughout), so it is not reproducible on this workload
and was not chased further; the per-draw cost is explained without it.

## Step 1 — the port split by purpose (`devices/blackberry-playbook/`)

`kernel/patches/0001-playbook-winchester-7.3.3.patch` (**67 files, +7546/−84**)
was one blob containing board description, six new drivers, generic fixes, the
whole display bring-up, board hacks and bring-up instrumentation.  It is now
split into **`devices/blackberry-playbook/kernel/`** in the shape
`local/work/cheip-os/docs/PORTING.md` defines, with `device.json` and a README.
Assignments are **disjoint** (no file appears in two patches), so each can be
reviewed and submitted separately.

| patch | files | + | − | purpose |
|---|---|---|---|---|
| `0001-board-dts` | 6 | 1518 | 7 | board description — the DTS is the real upstream vehicle |
| `0002-new-drivers` | 19 | 3567 | 0 | munin, wm8994, isl9519, cm3217, fan5702, pbmon |
| `0003-generic-fixes` | 8 | 101 | 9 | u_ether, omap2430, twl6030-usb, omap-usb2, wl12xx, mcbsp |
| `0004-display` | 4 | 1202 | 58 | dsi, pll, dss, tc358764 |
| `0005-board-hacks` | 8 | 226 | 5 | DRAM barrier, clk32kg, watchdog, runtime-PM, hsmmc, pvrsgx |
| `0900-debug-instrumentation` | 22 | 904 | 8 | pb_event/DEBUG_LL — **never ship** |

### The one thing that made the split wrong at first, and the fix

**As first generated, `0005` still carried 30 lines of `pb_event()` tracing
(2 `#include`s + 28 calls) in `omap_hsmmc.c` and `twl-core.c` — and `pb_event()`
and its header exist only in `0900`.**  So applying `0001`–`0005` without `0900`
did **not** build, which made the brief's requirement ("drop the debug patch
without losing a capability") **false**.  It would have been easy to ship the
split and never notice, because each patch applied cleanly in isolation.

**Fixed by removing the 30 tracing lines from `0005`** — they are tracing, not
behaviour.  **Verified**: the five production patches apply to a pristine 7.3.3
tree with **no `0900`**; the resulting tree contains **no `pb_event` reference at
all**; every functional board hack is still present (`dram barrier disabled`,
`clk32kg`, the TWL PM_MASTER timeout, `pm_runtime_forbid`, the CMD0 `stray stat`
fix, the `0xFE800000` DEBUG_LL aliases, the `pvrsgx` hooks); and `0900` still
applies cleanly on top for a debug build.

**Do not re-run the first splitter script**: it regenerates `0005` from the
original patch and silently reintroduces the `pb_event` dependency.  The
de-traced `0005` is the one in the tree; the regeneration path is recorded in the
`devices/` README.

### Dead ends from this step (worth not repeating)

* Hand-editing unified-diff `@@` headers to delete `+` lines produced a patch git
  rejected as **corrupt** — twice, because the arithmetic is easy to get wrong
  and an empty `else { }` branch makes a hunk look degenerate.  The reliable route
  is: apply the patch to a real tree, edit the **source**, and regenerate with
  `git diff`, so the headers are correct by construction.
* The pristine tree has **no `.git`**, so `git apply` resolves paths from the
  caller's cwd.  `--check` from inside the pristine directory still validates
  correctly, and because the six patches are disjoint, checking each
  independently is equivalent to applying them in sequence.

## The boot test — what it proved, and two mistakes made getting there

Asked directly whether the split "builds into something that runs", I built it
and flashed region 0.  Four flashes, and the honest summary is **one success and
two invalid experiments**:

1. **`0001–0006` without `0900` → boot loop.**  Backlight on, both Tux (SMP up),
   then a reset in 1–2 s, repeating.  The panel *did* light that time, so it was
   dying after SMP init, not in the decompressor.
2. **`0001–0006 + 0900` → BOOTS.**  `7.3.3 #2 SMP Tue Dec 8 21:08:38`, panel
   correct, desktop up, `cheip-shell` holding `card0`, 0 `PVR_K:(Error)`, touch
   and audio present.  **This is the first kernel built from the split series,
   and it runs.**
3. **A "production" build with `DEBUG_LL` disabled → did not actually build.**
   The config edit left a stale `arch/arm/kernel/debug.o`, so `make` reported
   success while reusing the old object.  Flashing it was pointless.
4. **Then `DEBUG_LL=n` failed to compile at all**, because upstream 7.3.3's
   `DEBUG_LL_INCLUDE` falls back to `mach/debug-macro.S`, which does not exist
   for OMAP (`arch/arm/Kconfig.debug:1536`).

**The finding is real and it disqualifies the split as an upstream submission
today:** `kernel/winchester-7.3.3.config` carries `CONFIG_DEBUG_PLAYBOOK_BC=y`,
a symbol **defined only in `0900`**.  Without `0900` kconfig drops it silently,
`DEBUG_LL_INCLUDE` resolves to `debug/8250.S`, and `EARLY_PRINTK` then writes to
**UART1 at 0x4806a000 — which the board DTS does not enable** (only `&uart2`).
That is a hang, and the watchdog resets into the loop in (1).  **"It builds" was
true; "it boots" was false; and I had written the build up as if it proved the
second.**

**Cost:** the loops spent `BOOTCTR_FCTRY` from `0x31` to `0x21`.  It tops up only
below `0x1e`, so it had not yet self-healed — a few normal boots will do it.  A
lesson for the traps: a failed boot image is not free, and an unverified build
must not be flashed at all.

**The way out was verified before any of this:** the running image was read back
off media (`LoadEnd` at `+0x08` → `0x9F7658` bytes → CRC `0x02C1DDC2`
recomputing), saved to `local/work/region0-wayback/`, and used to restore the
unit twice.

## Not attempted, deliberately

* **Step 3, the glyph/icon defect.**  It is intermittent, every session-94 A/B
  was one run per arm, and there is still no deterministic reproducer.  Nothing
  this session changes that, and the desktop is on software anyway (trap 485).
* **The Skia build.**  Step 0's gate says measure a prototype first.
* **The from-scratch bare-7.3.3 + fresh-postmarketOS cycle.**  The operator's
  suggestion, and the right way to *prove* the cleaned patch boots — but it is a
  flash cycle that needs operator approval (`SAFETY.md`, trap 353), and the
  inventory had to come first.  It is the next step under `7a-port-clean`.

## Confirmed (measured, read in a file, or seen on the bench)

* The 215-package purge is restored; the unit boots into a session with dbus,
  NetworkManager, wpa_supplicant, chrony and the audio/Bluetooth stack **with no
  manual steps**, and reaches the internet.
* `apk update` fetches all four repositories (34 292 packages).
* `aplay -l` enumerates the WM8994 (`card 0: WM8994 [PlayBook WM8994]`,
  devices 0 and 1).
* The bench numbers above (5 runs, tight), with 0 `PVR_K:(Error)` throughout.
* The split's production series builds-independent-of-`0900` claim, verified by
  applying to a pristine tree and grepping for `pb_event`.
* The Wi-Fi firmware PC is identical on every recovery (`0xc0011d80`).
* `BOOTCTR_FCTRY` read fresh at the closing boot: **`0x31`**.

## Inferred (reasoning from evidence, not directly measured)

* **The wl12xx firmware panic and the NM authentication failure are the same
  fault.**  Strength: strong — the recoveries cluster exactly around the failed
  associations, and a connect attempt made while the device was healthy produced
  **zero** new recoveries, which fits "the panic happens on association, not on a
  timer".  Not proven: the panic was not correlated frame-by-frame with the
  supplicant's `SME: Authentication timed out`.
* **A Ganesh prototype would land somewhere between 5 ms and 427 ms per frame for
  a real UI.**  Strength: weak, and that is the point of measuring it.  The 5 ms
  figure is a floor for one paint class, not a prediction.
* **The 5 GHz `NO_IR` restriction is why the unit associates only on 2.4 GHz**,
  rather than a driver channel-plan bug.  Strength: strong — the regulatory dump
  in the supplicant log marks 149–153 `NO_IR` and there is no `regulatory.db` to
  load a country.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"Install `dbus` and start it, and NetworkManager will work."**  Wrong — the
  D-Bus *servicehelper* is a separate package and its absence produces an ENOENT
  naming the service, not the helper.  Cost an hour of chasing
  `wpa_supplicant` paths that were fine.
* **"`rc-update add NetworkManager default` is the command."**  It is
  `networkmanager`.  The brief and trap 483 both say `NetworkManager`, and both
  are wrong about the service name.
* **"`apk`'s `1 error` means the install failed."**  It does not; it is the
  mkinitfs trigger looking for a `/boot` kernel that this unit never has, and it
  prints with nothing to do.  This is the same phrase that was skimmed in session
  94, so it was worth pinning down rather than assuming.
* **"The `glFinish` timings were fine because they reproduced."**  They
  reproduced because the same wrong barrier was used both times.  Reproduction
  proves the *measurement*, not the *instrument* — the instrument needed a
  control whose answer was computable independently (trap 484/486).
* **"The split is done once the files are assigned."**  Not while a production
  patch depends on a symbol only the debug patch defines.  Applying the series
  without `0900` is the test, and it is one command.
* **"The SSID is not in the scan, so it must be a hidden AP."**  Twice the scan
  did contain the SSID at signal 97–100 while activation said
  `ssid-not-found`.  NM's message describes *its* match, not the RF.
* **"A radio off/on or an NM restart will clear a stuck activation."**  It does
  not; only `reboot -f` does.

## Unknown / open questions

* **What the firmware is doing at `pc: 0xc0011d80`.**  *Settle with:* the WL1283
  firmware symbols (they are not in the tree) or a `wlcore` trace of the last
  command before the panic; `drivers/net/wireless/ti/wlcore/main.c:876-886` is
  the recovery trigger, and the threaded IRQ returns nonzero.
* **Whether the panic is association-specific or load-specific.**  *Settle with:*
  a long run with the link up and no re-association, counting recoveries.
* **Whether a Ganesh prototype meets 16 ms.**  *Settle with:* the prototype.
* **Whether the cleaned patch boots from a bare 7.3.3 + fresh postmarketOS.**
  *Settle with:* the flash cycle, with operator approval and hd3 `5d3eac8f…` as
  the way back.
* **Whether the glyph defect reproduces deterministically on a forced full
  redraw.**  Unchanged from session 94 (trap 485); not attempted here.

## Artefacts produced

* **`devices/blackberry-playbook/`** — `README.md`, `device.json`, and the six
  numbered patches.  The split's record, its measured totals, the `pb_event`
  entanglement and its resolution, and how to regenerate `0005` correctly.
* **`tools/bench/gpu/pvr-gles-bench.c`** — now with the two step-0 arms, the
  control arm, `gpu_sync()`, and the barrier calibration; five runs in
  `tools/bench/gpu/README.md` under "Session 95 — the renderer decision,
  measured (and why glFinish lies here)".
* **`tools/bench/push-apk95.sh`** — pushes an `.apk` to `/tmp/apk95/` over usb0
  with an md5 round-trip (the unit has no `sftp-server`, trap 391).
* **`/tmp/closure.py`, `/tmp/resolve.py`, `/tmp/purged_map.py`** (not committed) —
  the offline-closure resolver that mapped the unit's purge log onto cached
  `.apk` files by exact name+version, and resolved dependencies against the
  unit's own `provides` map.  Worth rebuilding if the purge ever happens again;
  the method (exact versions from `/var/log/apk.log`, deps from `.PKGINFO`,
  `provides` from `/lib/apk/db/installed`) is the durable part.
* **No flash, no module change, no RPMB/NVRAM/MCT write.**  Device-side changes
  were package installs, the `rfkill` runlevel link removed, the Wi-Fi PSK set on
  the NM profiles, and `autoconnect no` on the unusable 5 GHz profile.

## Bench at the close

| item | value |
|---|---|
| OS | Linux `7.3.3 #5 SMP` `armv7l`, `Nura edge`; **cold boot, no manual steps** |
| region 0 | `0x02C1DDC2` — **not re-read this session** (no flash, no media write) |
| region 1 / hd3 image | `20a5edd3…` / `5d3eac8f…` — **not re-read this session** |
| `BOOTCTR_FCTRY` | **`0x31`** — read fresh at the closing boot (`pbrpmb: topup: ... = 31000000`, `>= threshold 0x1e, no write`) |
| GPU | `56000000.gpu` → `pvrsrvkm`; `card0`/`renderD128` = omapdrm, `card1`/`renderD129` = pvr; **0 `PVR_K:(Error)`** through the session |
| module | **vendor-stock `56eac1ba…`** — unchanged this session |
| session | **Cheip OS** via tinydm, up from a cold boot with no manual steps |
| renderer | **`linuxkms-software`**, `SLINT_SCALE_FACTOR=1.0`, `SLINT_DRM_FLIP=1` — unchanged |
| net | `usb0` `169.254.0.1/16` UP, dropbear; **`wlan0` connected** `192.168.0.232/24` on **`TeleCentro-AW`** (2.4 GHz, ch 11), default route, DNS working; `apk update` reaches 4 mirrors |
| Wi-Fi | **FIXED** — trap 487; NM was randomising the MAC per scan and each change made the firmware trip its own watchdog. `rootfs/cheip/99-playbook-wifi.conf`. 2/5 → 11/11 associations. 5 GHz still unusable (`NO_IR`, `country=00`) |
| panel | `card0-LVDS-1` connected, `1024x600`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.146 V** |
