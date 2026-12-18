# State history — superseded snapshots

This file preserves the append-only per-session state sections that used to
sit in `docs/project/STATE.md`.  It is evidence, not current state.  Current
state is [`docs/project/STATE.md`](../project/STATE.md).

## Previous states

## Current state — 2026-12-08 (session 95 close: stack restored, Wi-Fi fixed, renderer measured, port split — and the split does not yet boot)

**The split kernel series does NOT boot without `0900`, and that is the top open
item.**  `0001–0006` + `0900` **boots and runs** — that is what is on the unit
(`7.3.3 #2 SMP`, region 0 crc `0xD68C2EF8`, panel correct, desktop up, 0
`PVR_K:(Error)`).  `0001–0006` — and `0001–0009` — **without** `0900` resets 1–2 s
after SMP: panel lights, both Tux, then reset.  `panic=0`, so it is the WDT2
window, not a panic.  Three functional pieces were found inside `0900` and
extracted — **`0007`** XZ decompressor over-read, **`0008`** `ti-sysc`
no-idle-on-init, **`0009`** WDT2 pet timer — and it **still fails**, so `0900`
holds at least one more functional dependency.  **Also:** the tracked config
`kernel/winchester-7.3.3.config` requires `CONFIG_DEBUG_PLAYBOOK_BC=y`, a symbol
**defined only in `0900`**; remove it and kconfig silently falls back to 8250
early printk.  Full record: `docs/sessions/session-95-boot-investigation.md`.
**Next step:** read a failed boot's ring log — the breadcrumb ring **is** readable
from the running kernel (trap 489) — to find the remaining piece.

**The unit is whole, online, and healthy.**  Session 94's `apk del` had purged 215
packages; session 95 **restored them offline** from
`local/work/nura/work/cache_apk_armv7/` and then online, and the recipe's
missing piece is now documented (trap 483): **`dbus-daemon-launch-helper`** —
without it every D-Bus *activation* fails with ENOENT and `wlan0` never leaves
`unavailable`, even with `wpa_supplicant` installed and running.  Verified from a
**cold boot with no manual steps**: `nmcli -t -f RUNNING,STATE general` answers,
the system bus exists, `wlan0` reaches `connected`, DNS resolves, and
`apk update` reaches all four mirrors.  Audio (`aplay -l` shows the WM8994),
Bluetooth, polkit, elogind, chrony and plymouth are installed and start.

**Wi-Fi is now FIXED, and the cause was userspace, not the firmware (trap 487).**
The symptom was an intermittent association failure — NM looping
`authenticating -> disconnected` in ~20 ms and ending in
`failed (reason 'ssid-not-found')` even with the AP listed at signal 97–100.
The cause: **NetworkManager defaulted to `wifi.scan-rand-mac-address=yes`** and
the unit had no `NetworkManager.conf`, so it set a **new Wi-Fi MAC for every
scan**; on `wl12xx` a MAC change is a firmware operation, and the firmware then
tripped **its own watchdog** (`ERROR HW watchdog interrupt received!` → the
`pc: 0xc0011d80` recovery → firmware reload), which killed whatever association
was in flight.  **Fixed with one config file**, deployed and tracked as
`rootfs/cheip/99-playbook-wifi.conf` (`wifi.scan-rand-mac-address=no`,
`wifi.cloned-mac-address=permanent`).  **Measured, five-plus cycles per arm:**
default **2/5 connected, 7 panics**; fixed **11/11 connected, 1 panic**, and a
rescan no longer changes the MAC.  A mid-flight `disconnect`/`up` wedge also
**recovers without `reboot -f`** now.  **RESIDUAL, and a different fault:** a
cold boot can still take **~2 minutes** to associate unattended (four
`authenticating -> disconnected` attempts before one succeeds), and the single
remaining firmware panic on such a boot happens **after** an auth timeout, so it
is a consequence, not the cause — see trap 487.  **Still true:** 5 GHz is
unusable — channels 149–153 are `NO_IR` under `country=00` with no
`regulatory.db` — so only the 2.4 GHz `TeleCentro-AW` (channel 11) associates.

**NEXT (96): finish `7a-port-clean` and decide the renderer on a Ganesh
prototype.**  Brief: this file's open items and `ROADMAP` `7a-port-clean` /
`7a-cheip-renderer`.

**STEP 0 ANSWERED — the GPU cost is per draw/state, so batching is the cure, and
the desktop stays on software until a Ganesh prototype is measured (DECISIONS
§148).**  Session 94's numbers had to be redone: **`glFinish` is not a barrier for
FBO work on this DDK** (12.3 Mpix "finished" in 0.0 ms — trap 486), so every
batched figure was a lower bound in the direction that would have blessed Skia
unexamined.  With a `glReadPixels` barrier, median of 5 runs, same 400 quads and
same VBO:

| arm | per frame | per element |
|---|---|---|
| femtovg's real `concave_fill` sequence | **427 ms** | **0.133 ms/path** |
| batched (one upload, one state set, one indexed draw) | **5.1 ms** | 0.012 ms |
| fill, 12.3 Mpix of blended overdraw | 30–40 ms | — |

`0.133 ms/path × ~2 500 paths ≈ 3 fps` reproduces session 94 from first
principles.  But ~5 ms/frame is a floor for *400 same-paint rects*; a real UI has
many paint classes and text, and Skia still pays C++ prep on a 2-core 1 GHz A9.
**So the next step is a prototype measurement, not a build.**

**STEP 1 DONE — the kernel patch is split by purpose into
`devices/blackberry-playbook/`** (67 files, all assigned, **disjoint**), in the
shape `local/work/cheip-os/docs/PORTING.md` defines: `0001-board-dts`
(+1518/−7), `0002-new-drivers` (+3567/−0), `0003-generic-fixes` (+101/−9),
`0004-display` (+1202/−58), `0005-board-hacks` (+226/−5) and
`0900-debug-instrumentation` (+904/−8, **never ship**).  **The production series
(0001–0005) applies to pristine 7.3.3 with no `0900`** and contains no
`pb_event` reference, and `0900` still layers on top — that required removing 30
lines of `pb_event()` tracing from `0005`, which only `0900` defines and which
had made the production series unbuildable without it.  **Still open:** move
`0005`'s ordinary `pr_debug()` tracing into `0900`; fix the wl12xx recovery loop.

**Bench at the session-95 close — read on the unit after a cold boot.**

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #5 SMP`, `armv7l`)**, `Nura edge`.  **No restore required** |
| region 0 | **`0xD68C2EF8`** — **measured from media at the session-95 close**: `LoadEnd` at image `+0x08` → `0x9F7814` bytes read from raw `0x8100000`; `end-8` magic `0xD7C82D1F`; CRC recomputes to `0xD68C2EF8`; sha256 `ec4dc7a2…`.  This is the `0001–0006` + `0900` build (the split series plus the debug patch) |
| region 1 | **`20a5edd3a791…`** — **measured from media at the session-95 close**: 64 MiB at raw `0x29000000`.  Unchanged (no region-1 write) |
| hd3 | ext4 magic **`53 ef`** at raw `0x49000000 + 1024 + 0x38` (**measured** at the close); root `/dev/loop0` ext4, `LABEL="pmOS_root"`, UUID `aed244ce-021b-4bd8-9031-05c4a56dd213`.  The hd3 **image** sha256 `5d3eac8f…` was not re-read (no media write) |
| `BOOTCTR_FCTRY` | **`0x30`** at the close (`pbrpmb: topup: … = 30000000`, `>= threshold 0x1e, no write`).  The boot experiments took it `0x31 → 0x16`; the image's `/init` then **topped it up** (`writing 0x16 -> 0x32`, `PASS`), which is the self-healing path working.  Health check, not a budget — but a boot loop does spend real units |
| CPU | `nproc` 2 |
| GPU | `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = the closed pvr driver; **0 `PVR_K:(Error)`** through the whole session, including the five bench runs |
| module | **vendor-stock `56eac1ba…`** (unchanged this session — no module swap).  Restore `…ko.keep-s94-gem` (`1b561565…`) before any Kumo work |
| **GLES lib** | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = `5727eaa7…` (the guard); stock `ce00fb37…`.  Unchanged |
| Mesa | `libgbm.so.1.0.0` `3b95d1b8…` (the session-90 patched pair).  Unchanged |
| libdbm | `fb3b3350…` (the patched build).  Unchanged |
| **session** | **Cheip OS** via tinydm — up from a cold boot with no manual steps (`cheip-shell` holding `card0`) |
| renderer | **`linuxkms-software`**, `SLINT_SCALE_FACTOR=1.0`, `SLINT_DRM_FLIP=1`.  **Unchanged** — step 0 says a Ganesh prototype comes first |
| **kernel** | **`7.3.3 #2 SMP Tue Dec 8 21:08:38` — built from the SPLIT SERIES (0001–0006) + `0900`**, region 0 crc **`0xD68C2EF8`**.  **This is the first kernel built from the split, and it boots and runs** (panel correct, desktop up, 0 PVR errors).  It is *not* a production build: it needs `0900` (see the `config` row) |
| **net** | **RESTORED.**  `usb0` `169.254.0.1/16` UP, dropbear; **`wlan0` connected** at `192.168.0.232/24` on **`TeleCentro-AW`** (2.4 GHz, ch 11) with a default route and working DNS; `apk update` reaches 4 mirrors.  **Restored packages:** dbus (+`-openrc`, +`dbus-daemon-launch-helper`), NetworkManager (+wifi/cli/tui/wwan/openrc), wpa_supplicant (+openrc), iproute2\*, util-linux\* (+findmnt/flock/hexdump/lsblk/dmesg/setpriv/shadow/sfdisk/wipefs/partx/cfdisk/fstrim/logger/lscpu/mcookie), chrony, pulseaudio, pipewire, wireplumber, bluez, alsa-utils, polkit, elogind, plymouth, haveged, iio-sensor-proxy, sleep-inhibitor, routewrangler |
| **Wi-Fi** | **FIXED — trap 487.**  The intermittent association failure was NM's `wifi.scan-rand-mac-address=yes` (no `NetworkManager.conf` existed), which set a new MAC per scan; on wl12xx that restarts the firmware, which trips its own watchdog (`pc: 0xc0011d80`) and reloads.  Fixed by `rootfs/cheip/99-playbook-wifi.conf` → `wifi.scan-rand-mac-address=no` + `cloned-mac-address=permanent`.  Measured 2/5 → **11/11** associations.  5 GHz remains unusable (`NO_IR`, `country=00`) |
| removed | `catacomb`, `epitaph`, `tabula` (session 94; APKs in `/root/retired-s94/`).  **Not reverted** |
| rfkill | `/etc/runlevels/default/rfkill` **deleted** — the kernel has **no `CONFIG_RFKILL`**, so no service can satisfy it and `wpa_supplicant`'s `Cannot open RFKILL control device` is expected and harmless |
| panel | `card0-LVDS-1` connected, `1024x600`, `bl_power` 0 |
| battery | `Full`, 100 %, **4.146 V** at the close |

**Device-side changes in session 95:** package installs (the list in the `net`
row, plus `dbus-daemon-launch-helper` from the host cache); the
`/etc/runlevels/default/rfkill` link removed; the NetworkManager connection
profiles given the correct PSK with the 5 GHz profile set `autoconnect no`; and
**`/etc/NetworkManager/conf.d/99-playbook-wifi.conf` added** (the Wi-Fi fix).
**No flash, no module change, no RPMB/NVRAM/MCT write, no renderer change.**

**Superseded — session-94 close, kept below as the record.**

**Superseded — session-94 close: the desktop UI became Cheip OS; software
renderer; GPU measured slower.**  Session 94 did what session 93 directed: built
`cheip-shell` for `armv7-unknown-linux-musleabihf` on the host, ran it
out-of-session, installed it as the tinydm session, and **removed catacomb**
(with `tabula` and `epitaph`, its only clients).  It draws through Slint's
`i-slint-backend-linuxkms` — **direct DRM/KMS, no compositor** — so the
Wayland/`wl_drm`/PRIME client path that carried every fault since session 88 is
not entered.  **That removal purged 215 packages** — see the `net` row above and
trap 483; session 95 restored them.

## Previous state — 2026-12-06 (session 91 close)

Superseded by the session-92 close, which read the DDK source, patched the
zero-handle source sync and deployed it.  Kept because it is the state the
session-92 patch was built against — in particular the **stock** GLES library it
names is the one the patch was made from.

| item | value |
|---|---|
| OS | Linux **`7.3.3` `#5 SMP`**, `Nura edge` — **not** TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash.  Read from media (`dd if=/dev/mmcblk1 bs=1M skip=129 count=10 \| head -c 10450520`): sha256 `70474c01…`, identical to `boot/chainloader/kernel.img` |
| region 1 | sha256 **`20a5edd3…`** — read at `dd bs=1M skip=656 count=64` (raw `0x29000000`) |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G; ext4 magic `53ef` at `0x49000438`, UUID `aed244ce…` |
| `BOOTCTR_FCTRY` | **`0x31`** (`31000000`, `>= threshold 0x1e, no write`) |
| CPU | `nproc` 2, PID 1 affinity mask `3` |
| GPU | `pvrsrvkm` (closed), `card1`/`renderD129`; SGX540 desktop, 8 clients on dev 129, 0 `PVR_K:(Error)`, 0 DSI errors |
| module | patched `pvrsrvkm_omap4_sgx540_120.ko` `1b561565…` (349 288 B); stock as `…ko.stock-0x56e`; working copy `…ko.work-s91` |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; `powervr-open.conf` gone |
| **GLES lib** | **stock** `libGLESv2_PVR_MESA.so.1.17.4948957` **`ce00fb37…`** — this is the file the session-92 patch was made from |
| Mesa | `libgbm.so.1.0.0` `3b95d1b8…`, `libEGL_amber.so.0.0.0` `a041c092…` (the matched pair) |
| libdbm | system copy `fb3b3350…`; the session-90 source fixes in the tree but not deployed |
| net | `usb0` `169.254.0.1/16` UP, dropbear up; `wlan0` **DOWN** |
| panel / battery | `connected`, `bl_power` 0; Full, 100 %, 4.146 V |
| GEM | not read (no `dri/1/gem` on this build); the "8" is the clients count |
| user state | Kumo not running |

## Previous state — 2026-11-30 (session 90 close)

Superseded by the session-91 close, which ran Kumo three times against this
stack and identified the handle defect (a NULL source-sync handle).  Kept
because it is the state the session-91 experiments started from.

| item | value |
|---|---|
| OS | Linux **7.3.3**, `Nura edge` — **not** TabletOS.  **No restore required** |
| region 0 | **`0x02C1DDC2`** — no flash; media read back byte-for-byte, sha256 `70474c01…` |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw (56.5 G, 1.0 G used) |
| `BOOTCTR_FCTRY` | **`0x2a`** (`0x2a >= threshold 0x1e, no write`) |
| GPU | `pvrsrvkm` (closed), `card1`/`renderD129`; SGX540 desktop, 8 clients on dev 129, 0 `PVR_K`/DSI errors |
| module | patched `pvrsrvkm_omap4_sgx540_120.ko` `1b561565…` (349 288 B); stock as `…ko.stock-0x56e` |
| Mesa | `libgbm.so.1.0.0` `3b95d1b8…`, `libEGL_amber.so.0.0.0` `a041c092…` (the matched pair) |
| libdbm | system copy `fb3b3350…`; session-90 source fixes in the tree, not deployed |
| net | `usb0` `169.254.0.1/16` UP, dropbear up; `wlan0` DOWN |
| panel / battery | `On`, `bl_power` 0; Full, 100 %, 4.151 V |
| GEM | 8 objects / 14 725 120 B, largest 2 457 600 B (1.00× a frame) |
| user state | Kumo not running (closed by a swipe, which wedged the SGX — trap 472 — and `reboot -f` cleared it) |

## Previous state — 2026-11-30 (session 90, mid-session — the render node exports)

Superseded by the session-90 close, which adds the Kumo run (page still gray on
a handle-type mismatch) and the post-reboot bench.  Kept because the buffer
numbers below were the session's central measurement.

| item | value |
|---|---|
| region 0 | **`0x02C1DDC2`** — recomputed from `boot/chainloader/kernel.img`: 10 450 520 B, sha256 `70474c01…`, magic `0xD7C82D1F` |
| region 1 | sha256 **`20a5edd3…`** |
| GPU | `pvrsrvkm` closed driver, patched module `1b561565…` |
| **Mesa** | `mesa-pvr-dri-classic` 21.3.9-r1 replaced: `libgbm.so.1.0.0` `3b95d1b8…`, `libEGL_amber.so.0.0.0` `a041c092…` |
| browser | `renderD129` `gbm_bo_create(RENDERING)` → `fd_for_plane0=6 fd=7`, exactly 1.000× at 1024×600 and 1024×515; the whole WebKit surface chain passes 3/3; **Kumo not yet run** |

## Previous state — 2026-11-27 (session 83, first half — the marker)

**THE GPU-SIDE MARKER WAS BUILT AND SUBMITTED, AND IT IS NOT VALIDATED — its
zeros are not evidence, because on this stack every client task that could prove
the store path works is downstream of the same stall.**  Session 83 ran
HANDOFF-83 §0b step 1 as a client-only change (generator + frame tool; no reboot,
no firmware or module change, no media write).  Report: none (the capture is the
record); trap 430.

* **All markers read 0, and so do all four controls** (the state-emit task, the
  clear's vertex task, the pixel-event ptoff task, and a `sa0`-base store in the
  vertex-secondary task), with and without `SGXGEN_NO_STATE`.  A zero from an
  uncontrolled instrument is not evidence (DECISIONS §113), so **the session-82
  question — does the state-copy USSE task run? — stays open.**  [trap 430]
* **Why, measured: the vertex pipe services nothing on this stack.**
  `USE0_SERV_VERTEX`/`USE1_SERV_VERTEX`/`USE0_SERV_PIXEL` read `0x00010000`
  (EMPTY) at idle, 1.0 s into the stall, and after; only `USE0_SERV_EVENT` climbs
  (`0x1067e → 0x106ab → 0x106d7`), and that is the **microkernel's** event
  handler, not a client task (the client pixel-event program runs per 3D tile,
  which never starts).  The state-copy task runs on the vertex heap, so it has no
  independent positive control here.
* **Five instrument defects found and fixed** (each would have made the zero
  dishonest): `st.a.d base,#0` writes `base+4` (ISA.md:1485); the `limm` patch
  must be a read-modify-write (the naive rewrite dropped `skipinv`); the marker
  BO's shmem mapping is **cacheable**, so a bare load read the `memset`'s 0
  (clean+invalidate added); the marker must sit **after** the `phas`; and a
  program using `r` registers needs a nonzero DOUTU temp count
  (PDS.md:301-305).  The `limm` patch is verified word-for-word against
  `sgx-asm` for nine addresses.
* **HANDOFF-83 §0b's premise is wrong:** "point `sa0` at a known client BO" —
  the state block is DMA'd kind 3 into the **primary** attributes (`pa`), and
  `sa0` is the vertex-secondary block's own address.
* **Production is unchanged:** every `usse_*_w[]` the production path uses is
  byte-identical to the pre-session header; the marker is behind
  `SGXGEN_STATE_MARK` and the default render reproduces the baseline stall.
  Device tool `/tmp/powervr_sgx_frame.s83` `3da50fab…`.
* **Next for the marker**, in cost order: (a) a vertex-heap client task that
  provably completes (upstream's CE5310 does; ours stalls) — the only route that
  makes the state task's zero mean what the handoff wants; (b) a
  microkernel-side store, which validates only the readback path; (c) a driver
  debugfs read of the BO from the GPU side, which removes the CPU-coherency
  doubt.  **Do not read a marker zero until one of these is in.**

**Bench at the session-83 close (read on the unit).**  Region 0 `0x02C1DDC2`
(no flash; sha256 `70474c01…`, magic `0xD7C82D1F`, 10 450 520 B); region 1
`20a5edd3…`; hd3 the session-71 rebake, `/dev/loop0` ext4 rw.  **`BOOTCTR_FCTRY
0x2a`** (`0x2a >= threshold 0x1e, no write`).  Live firmware **`kick18ccb`**
(`d4087521…`, 14 760 B) and module **`92e14ad4…`** (4 167 600 B) — both
unchanged this session.  `resets 17` (one per render: each render times out and
the driver restarts the µkernel), `BIF_FAULT 0`; `wlan0` down; `usb0`
`169.254.0.1/16` up and SSH works; battery `Full` 100 %.  The desktop is
**llvmpipe** (DECISIONS §119).  Device tool `/tmp/powervr_sgx_frame.s83`
`3da50fab…`; the pre-session tools (`1177fafd…`, `.loc 68bc15af…`) untouched.
**The clone's driver/generator changes are uncommitted and not in a patch
(DECISIONS §110).**

> **Superseded within session 83 itself.**  This was the session's first-half
> snapshot, written before the session continued into the vendor DDK source.  The
> current state is the session-83 entry in `docs/project/STATE.md`; it carries the
> DMS_CTRL fix (trap 431), the diagnosed page fault, and the corrected bench
> figures.  Kept as written.

## Previous state — 2026-11-26 (session 74)

> **Superseded by session 75**, which measured that the event program is
> entered once and never again, that the timer fires but nothing consumes it,
> and that this session's `1/1 passed` was the driver's own 2 s timeout.  Two
> figures below are withdrawn: `consumed 2..5` and the `0x2204f00f` PDS
> correction.  Kept as written; report 278 is current.

**The open `powervr_sgx` SGX540 microkernel STARTS on silicon and completes a
NULL job; one or two jobs pass per GPU reset, then it stalls.**  Nothing is
published upstream (DECISIONS §110).

**Measured on the unit.**  `powervr_sgx` binds `56000000.gpu` and reports
`open microkernel invfix, interface 1.0, features 0x8`, `EDM init: event status
0xa0000000, BIF int 0x8000` (the trailing `timer` word is a free-running counter
and differs per boot), **`microkernel started`**; its
debugfs agrees — `firmware running: 1`, `hostctl init 0x1`, `uk-lockups 0`,
`BIF_INT_STAT 0x00008000` (`FLUSH_COMPLETE`, **no fault**), `BIF_FAULT 0`.
`card1`/`renderD129` = `powervr_sgx`; `card0`/`renderD128` stay `omapdrm`.
[report 277; `docs/captures/sgx540-ukernel-start-2026-11-26.txt`]

**Starting it needs `edm_init=1`.**  Without it the probe fails 20 ms after
`open microkernel …` (`BIF int 0xc002, fault 0x8779000`, `error -110`); with
`modprobe powervr_sgx edm_init=1` it completes.  That is the driver's documented
§9 single-context launch, now the boot default on hd3
(`/etc/modprobe.d/powervr-sgx-opts.conf`).

**`submit-null-job` goes from `consumed 0` to `1/1 passed`.**  Four SGX545
assumptions in the image were corrected, each gated on the per-core
`SINGLE_CONTEXT` flag, with the SGX545 serial image kept **byte-identical**
(`83b5b0a7…`):

| the image assumed | the SGX540 has |
|---|---|
| client PD in `BIF_DIR_LIST_BASE1` (0xc38), routed via `BIF_BANK0` (0xc78) | neither register exists; one list, `DIR_LIST_BASE0` 0xc84 |
| a HW context's `page_dir` word is a directory address | a **slot** into the driver's PD table at `kernel_code.base + 0xf000` |
| `features = SECURE`, no pdtable patch | `SINGLE_CONTEXT` set, `SECURE` clear, pdtable patch |
| `0x138` masks `0x27`/`0x4b` (SGX545's two groups) | **one** group, bits 0-4 → mask `0x1F` (the decisive fix) |

**Blockers in play, in order:**

1. **The EDM does not dispatch after the init task.**  One or two NULL jobs pass
   immediately after a GPU reset, then none, and a kernel-CCB trace showed not
   one of the microkernel's own stores running even for a *passing* job — while
   the driver still reports `consumed 0` for it.  Separate "does the task run"
   from "does the driver account for it" **before** any further register
   question.  This gates everything.
2. **`0xb14` is `EUR_CR_USE1_SERV_PIXEL`** — a USSE pixel service queue
   (COUNT/EMPTY), not the EDM task-progress register the image treats as its
   keep-alive.  Unfixed.  [DDK 1.8 `sgx540defs.h`]
3. **`sgx540_init_regs`** — not derivable statically; needs a capture from a
   working microkernel boot.
4. **The microkernel register tables** (0x618, 0x62c, 0x694, TA/3D kick …) are
   carried over from the SGX545 as **hypothesis**.
5. **`USE_CODE_BASE` presence on rev 120** — the *unit* is now settled as a K
   fact (shift 8, DM at 24); only "do the registers exist" is open, and it wants
   a write/read-back **inside the driver**.
6. **The DPM/TA/ISP/TSP/PBE/PDS state map** (fact sheet Gap 10).
7. Unchanged from earlier: the **hd3 rebake** must add `wpewebkit` + `kumo`;
   `pvr-dbmfix` needs packaging; the GEM-growth walk; the CPU supply/OPP items;
   the intermittent USB teardown (trap 337); the memory-throughput re-measure;
   and why the first modeset after a boot fails on some boots (trap 377).

**New bench constraint: `/dev/mem` no longer reaches the GPU.**  All windows
return `Errno 13` in the open-driver configuration while `CONFIG_STRICT_DEVMEM`
is off and `IO_STRICT_DEVMEM` is absent from the config; `/proc/iomem` shows
`56000000-56003fff : 56000000.gpu powervr_sgx`.  **The userspace register read
that opened this port is unavailable while the open driver owns the GPU** —
further register evidence must come from inside the driver.  [trap 384]

**A new K source, and a boundary.**  The operator supplied a GPL-2 DDK drop
("Android SGX DDK UM version 1.8", `PVRVERSION_BUILD 869593`, TI OMAP,
`/home/psyden/Pdrive/GFX_Linux_DDK-master`, *outside* the repo) whose
`eurasia/hwdefs/sgx540defs.h` is the **540-specific 3150-line header** our
vendored 1.17 drop lacks, plus the user-mode `srvinit` and the full errata
table.  It is **K** evidence and is summarised in
`docs/reference/sgx540-ddk18-facts.md`.  The same drop's microkernel
specification PDFs are marked **"Strictly Confidential"** and are therefore
**not** usable evidence.

**Bench at the close (session 74)**: Linux `7.3.3 #5 SMP` ARMv7 on hd3, region 0
**`0x02C1DDC2`** (`boot/chainloader/kernel.img`, 10,450,520 B, sha256
`70474c01…`; media trailer `1f2dc8d7 c2ddc102`; carries the corrected
microkernel, `image_crc32 0xc1eebfaf`), region 1 `20a5edd3…`;
`BOOTCTR_FCTRY` **`0x1f`**; root `/dev/loop0` ext4 rw 56.5 G; `nproc` 2, PID 1
affinity `0,1`; battery Full 4.150 V; panel 0 DSI errors; `wlan0`
`192.168.0.231`; SSH `PB_LINK=usb tools/pbssh.sh` works.  Desktop on `swrast`
(the closed DDK blocked by the operator's standing direction — this work is the
open driver).  hd3's `powervr_sgx.ko` is the rebuilt module
`2e138afc…`; `.bak` and the reverted BRN-31620 build are beside it.

## Previous state — 2026-11-26 (session 73)

**The open SGX540 port reached hardware: the driver binds and identifies the
core, and the first microkernel builds.  The next blocker is the microkernel's
list-0 / PD-table path.**  Session 74 gave it that path; the facts below are
that session's own snapshot.

**Measured on the unit (C facts).**  `CORE_ID` id **0x0114**, `CORE_REVISION`
**`0x00010200`** (Rev 120), `DESIGNER_REV_FIELD1/2` **0**, at 0x0020/0x0024;
ti-sysc `rev` **`0x40000000`** / `sysc` **`0x0000003c`**; `BIF_INT_STAT` at idle
`0x00008000` (`FLUSH_COMPLETE`).  Read-only via `/dev/mem` (`CONFIG_STRICT_DEVMEM`
off).  [DECISIONS §109; `docs/captures/sgx540-identity-2026-11-26.txt`]

**The open driver binds and identifies the part on silicon.**  On a flashed
`local/kernel-tree-sgx` boot (copy of `local/kernel-tree`, closed DDK off,
`allow_unisolated=1`) it logged `SGX core id 0x01140000 revision 0x00010200: TI
OMAP4430 (SGX540 1.2.0)` — the exact string the entry was written to produce, so
the `regs` offsets, `core_id` match and `cores[]` lookup are **C**.
[DECISIONS §111; `docs/captures/sgx540-bind-2026-11-26.txt`]

**The microkernel builds, and is rejected for a structural reason.**  It assembles
(`ukernel/cores/sgx540.py`; 3-byte delta from the SGX545 image) and passes all 7
offline tests, with the SGX545 golden hash untouched.  On the unit the driver
**finds** it (from the **initramfs** — the probe runs at t≈0.9 s, before hd3 is
mounted) but rejects it: no `SGX5`/`UKRN` header, and a single-context core also
needs a **`pdtable` patch**.  The image routes TA/3D to **list 1** and assumes
list 0 is `srvinit`'s shared kernel PD, so it is a **two-context `srvinit` image**
— not a one-context `powervr_sgx` one.  [trap 382;
`docs/captures/sgx540-ukernel-2026-11-26.txt`]

**Blockers in play, in order:**

1. **The microkernel's list-0 / PD-table path** — add the `pdtable` patch site and
   load directory list 0 from it; set the single-context feature bits; re-audit
   the ~39 references to `list 1`/`BANK0`/`0xc78`.  This gates everything.
2. **`USE_CODE_BASE` presence on rev 120** (fact sheet Gap 7) — settle inside the
   driver's reset sequence, never by a userspace read (trap 376).
3. **`sgx540_init_regs`** — not derivable statically; needs a capture from a
   working microkernel boot.
4. **The microkernel register tables** (0x618, 0x62c, 0x694, TA/3D kick …) are
   carried over from the SGX545 as **hypothesis** — no GPL header names them.
5. **DPM/TA/ISP/TSP/PBE/PDS state map** (fact sheet Gap 10).
6. Unchanged from earlier sessions: the **hd3 rebake** must add `wpewebkit` +
   `kumo`; `pvr-dbmfix` needs packaging; the GEM-growth walk; the CPU supply/OPP
   items; the intermittent USB teardown (trap 337); the memory-throughput
   re-measure.
7. **Display, not GPU:** why the first modeset after a boot fails on some boots
   (`NO_PACKET_SENT`, `polls=2000` vs a healthy `polls=1`; trap 377).

**Bench at the close (session 73)**: Linux `7.3.3 #111 SMP` on hd3, region 0
**`0xBC5FB130`** (`local/work/kernel-restore-20261126.img`, verified byte-true on
media; `0x3547D613` could not be rebuilt because `CONFIG_LOCALVERSION_AUTO` embeds
`git describe` — keep the image file), region 1 `20a5edd3…`; root `/dev/loop0`
ext4 rw, 56.5 G; `BOOTCTR_FCTRY` **`0x2c`**; `nproc` 2, PID 1 mask `3`;
`pvrsrvkm` owns the GPU, desktop up, backlight on, **0 DSI errors**; battery Full
4.149 V; `wlan0` up `192.168.0.232`; SSH `PB_LINK=usb tools/pbssh.sh` works (no
door — Linux image).  Inert on hd3: `/lib/firmware/powervr_sgx/sgx540_ukernel.bin`
and the five modules (`powervr_sgx`, `drm_exec`, `drm_gpuvm`, `drm_shmem_helper`,
`gpu-sched`).  Reverted: `/etc/modprobe.d/powervr-open.conf`,
`/etc/modules-load.d/powervr_sgx.conf`.

**The session-41 state snapshot** (2026-11-11) is at git commit `6dcef9a` in
`docs/project/STATE.md`; it was replaced by the session-42 state and is not
duplicated here because the commit preserves it verbatim.

**The session-42 state snapshot** (2026-11-12) is at git commit `3ea577e` in
`docs/project/STATE.md`; it was replaced by the session-43 state and is not
duplicated here because the commit preserves it verbatim.

**The session-58 state snapshot** (2026-11-16 — writable grown root, SSH back,
region 0 `0x294F8E36`, kernel `#77`, `BOOTCTR_FCTRY` `0x1B → 0x32`) is at git
commit `00228e4` in `docs/project/STATE.md`; it was replaced by the session-59
state and is not duplicated here because the commit preserves it verbatim.
The full session-58 record is `docs/sessions/session-58.md`.

**The session-61 state snapshot** (2026-11-16 — the ring method and its
`+0x1000` "window", the SMP kernel dying early, the oracle measured dual-core
at 1008 MHz, region 0 `0x433232F1`, `BOOTCTR_FCTRY` `0x31`) is at git commit
`b9a6b20` in `docs/project/STATE.md`; it was replaced by the session-62 state
and is not duplicated here because the commit preserves it verbatim.  Its ring
method section is **superseded** by report 255 (the window was the ring's own
character array at #3840).  The full session-61 record is
`docs/sessions/session-61.md`.

## Previous state — 2026-11-16 (session 60)

> Moved here from `docs/project/STATE.md` at the session-68 wrap-up (it was the
> oldest full snapshot still in the canonical file).

**THE `epitaph` PANEL IS FIXED — IT STARTS, STAYS UP, AND RENDERS ITS TEXT AND
ICONS (r10005).**  Two client bugs, both measured: the lazy renderer built the
4096×4096 glyph atlas before any EGL context existed (GL calls are silent
no-ops, so the texture was undefined; the first `TexSubImage2D` failed with
`GL_INVALID_OPERATION`, invalid texture level 0, and sampling it crashed
softpipe), and the text shader's dual-source
(`GL_EXT_blend_func_extended`/`gl_SecondaryFragColorEXT`) draw segfaults
softpipe even though the extension is advertised and the shader links.  The
local `epitaph` 1.4.0 package (`pkgrel=10005`) creates the rasterizer with the
EGL context, caps the atlas at `GL_MAX_TEXTURE_SIZE`, and uses a single-output
premultiplied shader.  `timeout 6 epitaph` → `RC=143`; the bar shows `Thu. 1`,
`03:20` and the signal/Wi-Fi/battery icons.  [report 251; trap 292 fixed,
traps 303–305; DECISIONS §86]

* **Region 0 = `0x294F8E36`** (unchanged; kernel `7.3.3 #77`).
* **hd3 (media)** = the grown read-write root with the SSH kit (unchanged);
  the flasher-restorable base is still `f7858110…` (625 999 872 B).  The baked
  `blackberry-playbook-root-osk-wvkbd.img` (`07555bde…`) still carries the old
  `epitaph` and does **not** have the udev/polkit rules — rebake before
  flashing if media should match.
* **Region 1 = `49e318bf…`** (fallback, not booted).
* **Bench:** `PB_LINK=usb tools/pbssh.sh`; pace bulk pushes (8 KiB/5 ms).
  `BOOTCTR_FCTRY` read `0x27` at boot (`27000000`, above the `0x1e` threshold,
  no write).
* **Panel:** r10005 installed.  `catacomb` group (gid 111) with `playbook`;
  `/etc/udev/rules.d/66-epitaph.rules` (backlight) and
  `/etc/polkit-1/rules.d/66-epitaph.rules` (Wi-Fi/cellular).  The backlight is
  `root:catacomb`, `-rw-rw-r--`; a write as `playbook` succeeded
  (`BACKLIGHT_WRITE_OK`).
* **Drawer:** 3 sliders (brightness, DPI scale, flashlight) + 4 toggles
  (cellular, Wi-Fi, GPS, orientation).  Volume is not in the 1.4.0 drawer.
* **Apps / Wi-Fi:** `nmcli radio wifi on` (the radio was disabled) makes
  `wlan0` scan ~10 APs; `gorm` with its `10-gorm.rules` lists them (not
  connected).  tzompantli (1.2.0) launches apps — a tap on Foot runs `foot`;
  launch it into a clean workspace (trap 307).  `uinput.ko` is loaded and
  `tools/bench/uitap.py` injects taps (trap 306).
* **Latency:** the ~2 s slider/button delay was the clients' **softpipe**
  rasterizer (2 s drag: epitaph 3.16 s CPU, catacomb 0.16 s; drawer draw
  1.6–2.3 s).  Replaced `/usr/lib/xorg/modules/dri/swrast_dri.so` with Alpine
  3.16's Mesa 21.3.9 gallium build (**llvmpipe**) + `libLLVM-13.so` + the
  `libdrm_amdgpu`/`libdrm_nouveau` sub-libraries; the original is backed up as
  `swrast_dri.so.amber`.  Drawer `render` is now 2.7–6 ms (~4× overall); the
  remaining 420–550 ms is llvmpipe's deferred `swap` (and the first draw pays
  the LLVM JIT).  The compositor still maps `pvr_dri`.  [report 253, traps
  309–311]
* **CPU: one core at 400 MHz.**  The kernel is built **`# CONFIG_SMP is not
  set`** (so `maxcpus=1` is an unknown parameter and the DT's two CPUs are
  capped), and the DTS bootargs also set `maxcpus=1`
  (`kernel/source/omap4-winchester.dts:88`);
  `/sys/devices/system/cpu/online` = `0`, `nproc` = 1.  The debugfs
  `clk_summary` shows `dpll_mpu_ck = 400000000` (BogoMIPS 795.44); there is no
  cpufreq directory and no OPP table (CONFIG_CPU_FREQ/PM_OPP are on).  Thermal:
  `cpu_thermal` 65.0 °C, `bq27541-0` 34.5 °C.  The reference programs
  `DPLL_MPU` and `PRM_VC_*` (report 223), so this is the biggest remaining
  performance lever.  [traps 312/313]
* **GL clients are software.**  `epitaph`/`tzompantli`/`gorm`/`tabula` use
  glutin/EGL and map `swrast_dri` (llvmpipe); only the compositor maps
  `pvr_dri`.  `wvkbd` (cairo), `foot` (pixman) and `netsurf` (CPU) are
  responsive.  A hardware path for Wayland clients is not started.  [trap 314]
* **Local package:** `local/work/nura/pmaports/main/epitaph/` (`pkgrel=10006`,
  `fix-renderer-init.patch`, sha512 `b149772a…`); APK
  `epitaph-1.4.0-r10006.apk`.  The APKBUILD sets a persistent
  `CARGO_TARGET_DIR` for faster rebuilds.  r10006 carries the draw-phase
  timing logs; build without them for the final image.
* **Next:** enable the second core — build **`CONFIG_SMP=y`** (`CONFIG_NR_CPUS=2`)
  and keep `maxcpus=1` for the first boot; the vermagic changes (`SMP`), so
  rebuild **all** modules including `pvrsrvkm_omap4_sgx540_120.ko` and install
  them in `/lib/modules/7.3.3` before the region-0 flash.  Then remove
  `maxcpus=1` and boot the second core.  After that: the MPU OPP/voltage
  (measure the reference's `DPLL_MPU`/`PRM_VC` on the oracle first), then
  shrink/pre-warm the drawer and pursue a hardware GL path for clients.
  Remove the r10006 draw timing and rebake the hd3 image with the fixes.

## Previous state — 2026-11-16 (session 59)

This snapshot (writable, grown root; SSH back; region 0 `0x294F8E36`, kernel
`#77`; the eMMC cache-flush item closed by measurement; wvkbd fixing the OSK
repeat; `BOOTCTR_FCTRY` `0x1B → 0x32`) was replaced by the session-60 state and
is preserved verbatim at git commit `7316dec` in `docs/project/STATE.md`.  The
full session-59 record is `docs/sessions/session-59.md`; its current lines are
reports 249/250 and traps 298/299/300.

## Previous state — 2026-11-16 (session 57)

**THE UI HAS CONTENT AND THE TOUCH MERGE IS FIXED; a position ghost remained.**
`tabula` drew the wallpaper, `foot`/`netsurf`/`xournalpp` ran, and the app set
was baked into hd3.  The repeated-key bug was the driver losing the *release*:
the controller asserts its line for the whole contact and the lift is a rising
edge, so a falling-edge-only IRQ never read it; the fix is falling edge plus a
10 ms poll while a contact is down (kernel `#73`).  Contacts were 36–158 ms and
separate; a slow `hello` typed correctly at 8–33 ms end-to-end latency.  A fast
burst still ghosted the *position* (h,e,h,h instead of h,e,l,l,o), which became
session 58's item.  [report 247; capture `touch-munin-2026-11-16.txt`; traps
296/297]

**The audio log flood and the idle suspend were fixed.**  The McBSP register
dump and the machine driver's per-stream prints went back to `dev_dbg`, and the
PM-QoS remove was guarded (a failed 48 kHz `hw_params` no longer tainted the
kernel).  The initrc no longer suspends: `loginctl suspend` blanked the panel,
dropped USB and WDT2-reset the unit.  [traps 293–295]

**`epitaph` was broken and squeekboard's globe was fixed.**  `epitaph` aborted
(rc 139) after a UPower `GetAll` failure; `gsettings-desktop-schemas` and a
recompiled `gschemas.compiled` stopped the layout switcher from killing
squeekboard.  [trap 292]

* **Region 0 = `0xB9DD91E3`** (`0x967398` B, sha256 `5ac47496…`, kernel `#73`).
* **hd3 = `f7858110…`** (apps + rebuilt audio modules + gsettings + the
  no-suspend initrc), read-only lower.
* **Region 1 = `49e318bf…`** (the fallback, not booted).
* **Bench:** ACM `0fca:8010`, `playbook:~#`; no sshd; `usb0` down after boot;
  `BOOTCTR_FCTRY` `0x25`.
* **Next:** the touch position ghost, then the upload-path profile.

## Previous state — 2026-11-15 (session 56)

**THE SGX540 COMPOSITOR WORKS: catacomb runs on the PowerVR SGX 540.**  The
GPU stack is unchanged; the blocker was smithay's hard requirement for
`GL_EXT_unpack_subimage`, which the GLES2 SGX lacks.  A smithay 0.7.0 patch
(relax the check; per-row/full-row upload fallbacks) lets catacomb 1.5.0
composite on `libGLESv2_PVR_MESA`/`libsrv_um`/`libusc`/`pvr_dri.so` (no
`swrast`).  `squeekboard` is composited and the touch cursor tracks the finger.
[report 246]

**The touch Y axis was inverted and is fixed.**  Measured: physical top →
evdev `Y 577–591`, bottom → `Y 35–51`; `playbook-munin.c` now reports
`panel_h - 1 - munin_map(...)`.  Kernel `#69`.

**Both are baked and flashed:** region 0 **`0xAB899C49`** (kernel `#69`) and
hd3 **`89399744…`** (catacomb r10000).  One bootrom session wrote region 0 +
hd3 v1 (`COMPLETE 0x40C0 -> cmd 0x4006`, `done`); a hd3-only flash wrote the
optimized v2.  The overlay root boots with no eMMC stall; `elogind`/`tinydm`/
`catacomb` run; the DSI HS-clock packets succeed (`irqstatus=0x4 polls=1`).
[report 246]

**Open: performance.**  Tapping OSK keys still drops frames badly; dragging is
better but hitchy.  The v2 full-row partial upload did not remove the
key-press cost.  Next: apps/background (`tabula`, wallpapers, a browser/paint
client) and a profile of the upload path (stride/damage, `glFinish`/fencing).

* **Region 0 = `0xAB899C49`** (`0x9676A0` B, sha256 `c37ee2fe…`, kernel
  `7.3.3 #69`) — the overlay init with `&sgx_module` and the Munin Y fix.
* **hd3 = `89399744…`** (625 999 872 B; the pvr stack + catacomb r10000), the
  read-only lower.
* **Region 1 = `49e318bf…`** (the fallback, not booted).
* **Bench:** ACM `0fca:8010`, `ttyACM0` 0666, `playbook:~#`; **no sshd**;
  **`usb0` is down after boot** (bring it up by hand; the host UFW drops
  inbound, so push host→device with a device `nc` listener).  `BOOTCTR_FCTRY`
  = `0x2c`.
* **Next:** apps/background + the upload-path profile; then the compositor
  polish.

## Previous state — 2026-11-15 (session 55)

**The read-only hd3 + overlayfs root is flashed and booting, and the SGX540
kernel driver builds on 7.3.3 and binds the GPU.**  The packed both-halves
container was written in one bootrom session (`COMPLETE 0x40C0 -> cmd 0x4006`,
`done`); the unit boots `7.3.3 #68` on
`overlay / … lowerdir=/rootfs,upperdir=/overlay/upper,workdir=/overlay/work`
with the lower `EXT4-fs (loop0): … ro without journal`.  **No eMMC stall and no
journal abort.**  `elogind`, `tinydm` and `catacomb` run, `/run/user/10000` and
the catacomb Wayland socket exist, the Munin touch is ready, the backlight is
255, and `wlcore` boots the WLAN firmware.  `/init` took `BOOTCTR_FCTRY`
`0x1d -> 0x32` (`PASS`).  [report 243]

**SGX540 (session 55, reports 244/245): THE GPU WORKS.**  The driver
(`openpvrsgx-devgroup` 7.3, DDK 1.17.4948957) is in the tree and binds
(`pvrsrvkm 56000000.gpu`, `card1`/`renderD129`); the pvrports userspace
(`libglvnd` + `mesa-pvr-dri-classic` 21.3.9 + `sgx-ddk-um` 1.17.4948957, with
`gcompat` and `wayland-libs-server`) initializes it —
`PVR_K: UM DDK-(4948957) and KM DDK-(4948957) match. [ OK ]` — and a headless
EGL/GLES 2.0 context reports **`GL_RENDERER = PowerVR SGX 540`,
`GL_VERSION = OpenGL ES 2.0 build 1.17@4948957`**.  **The stack is baked into
hd3** (image `85b44deb…`): the module autoloads, the `sgx-ddk-um` service runs,
and the EGL probe works on a fresh boot.  **catacomb cannot use it**: smithay
requires `GL_EXT_unpack_subimage`, which the SGX540 GLES2 driver lacks, and
catacomb panics — so the panel is black with the backlight on.  A compatible
compositor (Phosh/phoc or a wlroots DE) is the next step.

* **Region 0 = `0xA8F0F30C`** (`0x967880` B, sha256 `fb9905f3…`, kernel
  `7.3.3 #68`) — the read-only/overlay initramfs **with `&sgx_module` enabled**.
* **hd3 = `85b44deb…`** (the overlay image + the **pvr userspace stack** and the
  347 KB `pvrsrvkm_omap4_sgx540_120.ko`), flashed this session
  (`--component --dest-block 0x4915`).
* **Region 1 = `49e318bf…`** (the BusyBox fallback), intact and not booted.
* **Bench:** the ACM is `0fca:8010`, `ttyACM0` 0666, the Nura `ttyGS0` shell is
  `playbook:~#`; **no sshd**; `usb0` is DOWN on this root.
* **Next:** the SGX **userspace** (`sgx-ddk-um` + `mesa-pvr-dri-classic` +
  `libglvnd` + `gcompat`), a trivial EGL/GLES 2.0 test, then catacomb.  The
  kernel patch re-export (358 driver files) is pending the packaging decision.

## Previous state — 2026-11-14 (session 51)

**THE WL1283 WLAN WORKS: it scans.**  Two findings closed the bring-up in one
session — the `-110` recovery loop was the chip's **ELP** sleep (now CAM), and
the never-completing scan was the **5-sr firmware**: with
`wl128x-fw-4-sr.bin` (`Rev 7.3.5.0.98`) `wlan0` is stable **and**
`iw dev wlan0 scan` returns real results (**17–21 BSS**, both bands, no
errors), verified from flashed media after a reboot.

* **The failing transfer (report 232):** the FW-status read — **CMD53 to
  `0x1efc0`, 84 bytes, byte mode, 256-byte block** — issued from the WL_IRQ
  thread right after `wlcore: firmware booted`.  It fails only once the chip
  has slept, so the transfer is legal and the *state* was the fault.
  Identified with a temporary `dev_err` on the error path only (`wlcore_sdio
  dump=1` changes the timing and hides it — trap 239).
* **The cause and the fix:** ELP.  `power/control = on` (no runtime PM) or
  `sleep_auth = 0` (CAM) is stable; re-enabling ELP at runtime reproduces the
  `-110` in seconds.  Fix: `wl12xx_default_conf.conn.sta_sleep_auth =
  WL1271_PSM_CAM`.
* **The scan was the firmware (report 235):** `5-sr` (`Rev 7.3.10.0.142`)
  boots but **panics on the first scan**; `4-sr` (`Rev 7.3.5.0.98`) scans.  The
  port lowers `wl12xx`'s SR floor to **7.3.5.0** and names 4-sr in
  `WL128X_FW_NAME_SINGLE`; both files stay installed.
* **The board was exonerated (report 234):** stock TabletOS on this unit runs
  `ti0` UP/RUNNING, associated (`192.168.0.212`), on vendor firmware
  `Rev 7.1.4.10.77` with `IPC_EVENT_SCAN_COMPLETE` 6 s after boot.
* **Remaining then:** association, the per-unit NVS, BT, and two open
  questions (5-sr's panic, the ELP wake) — association and the NVS were closed
  in session 52 (report 236).
* Bench: region 0 `0x9712A086` (unchanged), region 1 `f159a221…` (34 modules),
  kernel patch 59 files / 8 713 lines, sha256 `2be9e99c…`.

## Previous state — 2026-11-14 (session 50)

**The WL1283 enumerates and `wlcore` boots the firmware, but the `wlan0`
interface is NOT stable yet.**  The SDIO card comes up, the driver binds, and
firmware `Rev 7.3.10.0.142` boots — then the WL_IRQ handler's SDIO status read
times out (`-110`) and wlcore recovery-loops (report 231 §6).  The enumeration
blocker was the TWL6030 `CLK32KG`; the remaining issue is the status-read path
(firmware/chip match, SDIO block size, or ELP), not calibration.

* **Root cause (report 230):** `CLK32KG` is physical `0xBC`–`0xBE`
  (module-relative `0x8C`; `twl_i2c` adds the `PM_RECEIVER` base `0x30`).  Linux
  booted it `07/01/00` (**OFF**); the reference runs `07/05/55` (ON).  Enabling it
  (`0xBE = 0xE1`) on a fresh boot turns `mmc4: Failed to initialize a
  non-removable card` into `mmc4: new high speed SDIO card at address 0001`
  (`0x0097:0x4076`, two functions).  Permanent fix: **`CONFIG_CLK_TWL=y`** plus an
  enable of `clk32kg` in `clk-twl`'s probe (~1.9 s, before MMC5 at ~3.0 s).
  Earlier address claims (`0x8C` = VAUX3, `0x60` = VCORE3) were wrong —
  KNOWN-ISSUES 3.31.
* **WLAN up (report 231):** mainline `wlcore`/`wl12xx`/`mac80211`/`cfg80211` with
  `wl128x-fw-5-sr.bin` + `wl128x-nvs.bin`, the `ti,wl1283` child
  (`reg = <2>`, WL_IRQ gpio 53 edge-falling), `cap-power-off-card`, and an
  `mmc-pwrseq-simple` that pulses `WL_EN` (low → 50 ms → high → 120 ms) on every
  power cycle (`omap_hsmmc` has no `card_hw_reset`).  Result:
  `wlcore: firmware booted (Rev 7.3.10.0.142)`, `wlan0` appears with
  MAC **`14:74:11:8f:9c:c3`** (the assigned address, patched into the NVS) —
  **but the interface does not stay up**: the WL_IRQ status read times out
  (`-110`) and wlcore recovery-loops (report 231 §6).  `rcS` loads the stack in
  order.
* **Not the cause / negative:** the 38.4 MHz reference clock (the reference INI
  says 38.4; both boot and both loop — reverted to 26), a long host autosuspend
  delay, and `IRQ_TYPE_LEVEL_LOW` (storms at boot and wedges the unit — trap
  238; keep `EDGE_FALLING`).  The unpatched generic NVS loops identically, so the
  recovery is not a calibration symptom.
* **Both session-49 tests were negative (reports 228/229):** BT is silent even
  with `BT_EN` driven and the UART verified (so BT is not a die-liveness oracle),
  and 400/300/200/100 kHz all return `CTO` only (so "slower than 160 µs" is
  dead).  Both experiments were reverted and proven; `omap_hsmmc.c`/`core.c` are
  byte-identical to pristine + the shipped patch.
* **Remaining WL1283 work (not blocking):** the per-unit **calibration** NVS
  from the `hd5` data (report 197) — the MAC is already correct — plus a
  userspace supplicant (`iw`/`wpa_supplicant`), `regulatory.db`, and a Linux
  **BT** bring-up.

**Bench (session 50, measured).**  Unit on our Linux image **`0x9712A086`**
(region 0, `0x939A74` B, kernel `7.3.3` **#60** — the `CLK32KG` fix plus the
`ti,wl1283` child, `cap-power-off-card` and the pwrseq); region 1 =
`local/images/rootfs-region1-wl1283.ext4` (sha256 `88084b78…`, 34 modules +
`ti-connectivity/wl128x-*`, dropbear).  `0fca:8010`, console `pb> `, **ssh on
`169.254.0.1`**.  Battery `Full`, 4.156 V.  No NVRAM/MCT/RPMB write; no restore
needed.

## Previous state — 2026-11-14 (session 49)

**The WL1283 blocker is measured from both sides, the host program is excluded,
and the "silent card" measurement itself was found to be invalid and fixed.**
Session 49 did what DECISIONS §61 prescribes: it booted the minimal 1917 oracle,
loaded the reference's **own** WLAN driver exactly as `/base/scripts/wifi.sh`
does, and watched it **bring the chip up live**; replayed the reference's entire
MMCHS5 program and its WL_EN power-on ordering on Linux (both negative); compared
stock TabletOS at `ti0`-up against our boot (negative); ran a full RE of the
boot path (negative); tested the one clock-domain difference it found
(negative); and then, on the operator's challenge, found that the way "silence"
had been measured since session 33 was wrong.  Corrected, the measurement is a
stronger negative — see the last bullet of this list.

* **The measurement was flawed and is now correct.**  `WL_IRQ` (GPIO2_21) is
  **not** a liveness signal — the oracle's own chip reads `0x08000018`
  (bit 21 = 0) *before* its driver runs and only `0x08200018` after firmware, so
  every "the chip is not up" claim compared our pre-driver state with the
  reference's post-firmware state.  With `PBX`/`PBIRQ` restored (archived at
  `kernel/archive/wl1283/measurement-instrumentation-2026-11-14.patch`) the real
  reading is: at the instant of `CMD52`/`CMD5` the bus is correct
  (`SYSCTL=000e1e07` → `CEN=1`, `ICE=1`, `CLKD=120` = 400 kHz;
  `HCTL=00000b00` → `SDBP=1`, `SDVS=5` = 1.8 V; `CON=00000600`), `STAT=00018000`
  decodes as **`CTO` only** (`CCRC=CEB=CIE=0`, `RSP0=0`, `PSTATE` `CLEV=1`), and
  `CMD0` succeeds.  `CON=0x85` must **not** be copied: its `HR` bit makes the core
  generate a response *instead of* the command and hangs the rescan (trap 233).
  Report 227.

* **The reference works on this unit, live** (not a recollection):
  `sdioAdapt_ConnectBus: Send commands sequence: 0, 5, 3, 7` → firmware download
  → `Firmware running` / `Firmware Version: Rev 7.1.4.10.77` → `ti0`
  **UP,RUNNING**, MAC `14:74:11:8f:9c:c3`, and on the pins WL_EN high **and
  WL_IRQ high** (`GPIO2_DATAIN = 0x08200018`, bit 21 = 1).
* **The reference's load path, which the earlier plan had wrong**: stage
  `firmware.bin` in `/var/ti1283` (the minimal image's `/base` has no firmware
  directory), then `mount -Tio-pkt -o nvram,firmdir=/var/ti1283/
  /lib/dll/devnp-ti1283.so` and **`ifconfig ti0 up`**.  `-o nvram` is what
  supplies the NVS (468 bytes from NVRAM); no `nvs_map.bin` exists anywhere in
  the image.  The driver loads the **firmware before** it touches the bus, so a
  missing file looks exactly like a card that will not enumerate.
* **Our Linux image on the same unit is register-identical apart from one bit**:
  `GPIO2_OE = 0xCE2ECDFF`, `DATAOUT = 0x31413200` (WL_EN high), pads
  `0x07C = 0x00030003`, `0x148/0x14C/0x150 = 0x01180118` — and
  `GPIO2_DATAIN = 0x01000010`, i.e. **WL_IRQ never goes high**, so the chip is
  not up.  Replaying the reference's controller program (`ti,playbook-ref-init`:
  `SYSCONFIG`, `SOFTRESET`, `SRA`, `CAPA|VS18`, `SDBP`, `IE = 0x317f0137`,
  `CON = 0x85`, early DTW) and the reference's EN ordering (driver-owned EN,
  low → 20 ms → high → 120 ms, after the controller is up) both left it
  silent.  **Both experiments were reverted**; the tree is byte-identical to
  pristine + the shipped patch again, per file.
* **The BT half has its own enable, and it is not the WLAN's**: `BT_EN` =
  **gpio 55 = GPIO2_23** (pad `0x4A10007C` bits 31:16), driven low → 50 ms →
  high by `btp-btmgr`, and it is held **low while the WLAN works**.  So it
  explains the silent `HCI_Reset` and nothing about the SDIO card (report 216,
  new `docs/reference/qnx-hwio/gpio-table-winchester.csv`).
* **What is left** is a board line the reference's *boot* asserts and its WLAN
  driver does not, or the chip-side pins (VBAT/TCXO/SLOW_CLK, unmeasurable,
  trap 165).  The next evidence is a **stock-TabletOS** capture at the moment
  `ti0` comes up, diffed against our Linux boot — the oracle cannot stand in
  for it (it needed the firmware and NVS supplied by hand).

**Also this session, from the bench:** leaving MMCHS5 in the reference's
command-phase state **wedges `reboot -f`** (trap 224; `sysrq b` recovers), and
`slay -f io-pkt-v6-hc` on the oracle kills the stack that carries `rndis0`
(trap 221 — it cost a power cycle).

**Bench (session 49, measured).** Unit on our Linux image **`0xBAFD9B3B`**
(region 0, `0x93A384` B, kernel `7.3.3` **#57**, the session-48 tree plus
report 220's GPIO1 pad fix); region 1 = rootfs **`a4e76b18…`** (unchanged).
`0fca:8010`, console `pb> `, **ssh on `169.254.0.1`**.  `BOOTCTR_FCTRY` read
`0x29` at the last boot (`>= threshold 0x1e, no write`).
The oracle is not on media; its `hd3` now carries `/var/ti1283/{firmware.bin,
tiwlan.ini}` (report 217 §2.3 — delete for a clean oracle).

## Previous state — 2026-11-11 (session 39)

**The WM8994 playback path is built and the DAI streams; the codec clock is
the open blocker.**  A board machine driver is up
(`0 [WM8994]: PlayBook_WM8994`), an OSS write reaches the PCM at 48 kHz, and
the DAPM path powers (`PM4=0x0300`, `PM5=0x0303`, `AIF1CLK_ENA=1`,
`DAC1L`/`SPKL`/`HPOUT1L`/`SPKOUTLP` `On`).  But the WM8994's MCLK1 pin does
not clock on this unit, and the chip stops accepting register writes after
boot, so the FLL configuration never reaches it — no audible output yet
(report 200).

* **Machine driver (new).**  `sound/soc/ti/playbook-wm8994.c`: static link
  `40124000.mcbsp` ↔ `wm8994-aif1`, I2S, CPU bit/frame provider; `hw_params`
  gives the McBSP its 12.288 MHz fclk and `CLKGDV` (BCLK = 32 fs), moves
  `AIF1CLK` to MCLK1, configures **FLL1 from BCLK**, then switches `AIF1CLK`
  to FLL1 at 256 fs.  Board DAPM: `Headphone`/`Speaker` ← `HPOUT1*`/`SPKOUT*`.
  `simple-audio-card` cannot do this (its `mclk-fs` passes `clk_id 0`, which
  the WM8994 rejects; trap 150).
* **Stream proven.**  `pbplay` (new) opens `/dev/dsp` S16_LE/2ch/48 kHz:
  `SETFMT`/`CHANNELS`/`SPEED` succeed and the write completes.  The second
  `hw_params` (`SPEED`) needed `AIF1CLK` moved off FLL1 first (the driver
  returns `-EBUSY` while FLL1 is the active SYSCLK).
* **MCLK1 is dead; BCLK works.**  The 1917 FLL1 scheme is MCLK1 at 12.8 MHz
  (`REFCLK_DIV=0`, `FRATIO=0`, `OUTDIV=7`, `N=7`, `K=0xAE14`), but FLL1 never
  locks from MCLK1 (`0x732` bit 5 = 0) although `AUXCLK1 = 0x00020100` and
  CORE pad `0x19c` = `0x0000` (`fref_clk2_out`) are configured.  Relocking
  FLL1 to BCLK locks immediately (`0x732 = 0x6020`).  Trap 151.
* **The write blocker.**  After boot the chip ignores register writes (reads
  still answer).  The driver's regmap cache holds `0224=0c83`, `0220=0001`
  while the chip reads `0c80`, `0000`; because the cache already matches,
  `regmap_update_bits()` skips the write.  `cache_only=N`, the codec is
  runtime-active, and `power/control=on` does not change it; direct
  `i2ctransfer` and plain `component_write` do not stick either.  Trap 152.
* **The rootfs.**  Region 1 = `968d2f20…`
  (`local/images/rootfs-region1-audio-oss.ext4`, 27 modules): adds
  `snd-pcm-oss`/`snd-mixer-oss`, the `pbplay` OSS player, the `pbmix` ALSA
  control tool, and `rcS` mixer setup (`DAC1L/R Mixer AIF1.1`,
  `DAC1 Switch`, output-mixer DAC switches, `SPKL/SPKR DAC1` and output
  switches).
* **MFD quirk.**  `drivers/mfd/wm8994-core.c` `pm_runtime_forbid`s the codec
  on this board (its suspend path issues `SOFTWARE_RESET`); it did not fix the
  write blocker but keeps the part from resetting mid-audio.
* **Image / patch.**  Region 0 = **`0xF97CD9C7`** (`0x9396B4`, kernel `7.3.3`;
  the board DTS `sound` node + `codec_mclk_pins` + codec `clocks`).
  `kernel/patches/0001-playbook-winchester-7.3.3.patch` is **7 773 lines / 53
  files**, sha256 `434d06c3…`, 0 rejects / 53/53 byte-identical.  The previous
  48-file export had omitted `drivers/input/touchscreen/{Kconfig,Makefile}`
  (trap 154); both are now in.
* **Unit:** on our Linux image (region 0/1 above), `BOOTCTR_FCTRY`
  self-replenishing; the 1917 IFS at block `0x825` is the way back.
* **Next:** find what makes the chip ignore writes (a write at the first
  prompt vs after one stream; the DAPM `BIAS_OFF` cycle is the suspect);
  configure the FLL in `.trigger(START)` (the first hook after DAPM power-up);
  or find the real MCLK1 wiring from a board view.

## Previous state — 2026-11-09 (session 38)

**The touch is finished: the calibrated 1024×600 coordinates and the GPIO2_3
edge IRQ are both in the tree and proven on the bench (report 198).  The unit is
on the new Linux image `0x50842767` (region 0 only).**  Item 9 step 5's touch
half is closed; the WM8994 audio half has **started** (codec confirmed, ABE
segment up — report 199).

* **Calibration (report 198).**  The 1917 `/base`
  `etc/system/config/scaling.conf` has `1024x600:mode=calib`:
  raw `x 172→1108` → display `102→922`, raw `y 110→658` → display `60→540`.
  `playbook-munin.c` maps through it (`div_s64`, clamped to 0..1023/0..599) and
  takes the endpoints from `rim,x-calibration`/`rim,y-calibration` +
  `touchscreen-size-x/y`.  A left-edge/top-edge drag reads `X 0..7` (left, Y
  swept) and `X 86→957` at `Y ≈ 0` (top) — correct axes, no swap, no inversion.
* **IRQ.**  `tp_intr=1035` = gpio 35 = GPIO2_3 = CORE pad `0x056`
  (`gpmc_ad11`), mux 3/input/pull/falling (`0x410b`), `IRQ_TYPE_EDGE_FALLING`.
  `devmem 0x4A100056` = `0x410B`; `/proc/interrupts` has
  `110: … 48055000.gpio 3 Edge 1-0065`; the driver logs
  `Munin touchscreen ready (irq 110)` at 3.453 s.  The ~330–380/s rate is the
  controller's active report rate (unbinding the driver freezes it; rebinding
  resumes it); the 20 ms poll remains the fallback.
* **Audio started (report 199).**  The WM8994 answers at I²C4 `0x1a`
  (`i2ctransfer -y 3 w2@0x1a 0x00 0x00 r2` → `0x8994`), but there is **no
  mainline OMAP4+WM8994 machine driver** and `SND_SOC_WM8994` is a hidden
  Kconfig symbol a machine driver must `select`.  The 1917 stack is ABE + McBSP
  (`io-audio -d omap4abe-wm8994 aif=0,secure_capture`); the McBSPs live in
  `l4_abe`, which the board disabled because **WD_TIMER3 (0x40130000) hangs
  ti-sysc**.  **The segment and the machine link are DONE:** the card is
  `0 [WM8994]: simple-card - PlayBook WM8994`,
  `/proc/asound/pcm` = `40124000.mcbsp-wm8994-aif1 … playback 1 : capture 1`.
  The stack is **modules** loaded from `rcS` after the USB gadget (trap 149);
  building it in delayed the gadget and broke self-enumeration.  Seven supplies
  are mapped provisionally (`v1v8`/`v2v1`); the codec's jack IRQs are not
  wired.
* **ABE segment validated (session 38, report 199).**  `omap4-l4-abe.dtsi` now
  labels `wdt3_target`; the board enables `&l4_abe` and disables that target.
  Image **`0x50842767`** booted with `4012208c/4012408c/4012608c` (McBSP1/2/3)
  and the other ABE audio targets probing (`PBS … pm ok`), **WD_TIMER3 absent
  from the probe list**, no hang; uptime 37 s, counter `0x30`.  The machine
  link is done (above).
* **Image:** region-0 **`0x3B2ECFED`** (`0x939780`, kernel `7.3.3`; touch +
  ABE + audio machine link), region 1 = the audio rootfs (`07d4e28b…`, 24
  modules; `local/images/rootfs-region1-audio.ext4`), flashed both regions in
  one bootrom session; the base patch is **48 files / 7 530 lines /
  `9089ef49…`**.  The unit is **on this Linux image**; the 1917 IFS is the way
  back (`local/work/ifs-shim-sealed.ifs`, block `0x825`).  The previous
  ABE-only image `0x50842767` rebuilds from commit `12d20b3`, the touch-only
  `0x82FC0D35` from `7ced600` (the `.img` is gitignored); the saved fallbacks
  remain `0xE36C679A` and `0x04AF1433`.
* **Docs:** report **198**; `DECISIONS.md` §47; `ROADMAP.md` item 9 step 5;
  `KNOWN-ISSUES.md` (trap 33 wording); `SAFETY.md`/`STATE.md`/`HANDOFF.md`
  budget wording (the counter is self-replenishing).
* **Bench note:** `tools/pbssh.sh` logs in as **root** (`uid:0`); the earlier
  failures were the door-hold key upload not yet done.  The script's
  "1917 only accepts devuser" comment was wrong and is corrected.
* **Next:** the WM8994 audio half (codec-ID at I²C4 `0x1a`, then the
  McBSP/l4_abe machine link), or the WL1283 chip-side measurements.

## Previous state — 2026-11-09 (session 37)

**The session-36 direction is done: the WL1283 code is archived out of the
active tree and patch (Task 1), the board DTS is re-derived from 2.1.0.1917
(Task 2, report 195), and the minimal 1917-truth `&mmc5` host was booted
(Task 3) — **CMD5 is still negative** (report 196), so the DT model is not the
missing piece.  The per-unit **WLAN calibration was found in the QNX `hd5`
partition** (report 197).  The unit ends on **TabletOS 2.1.0.1917** (region 0 =
the 1917 IFS, `ti0` UP, `BOOTCTR_FCTRY = 0x32`); the Linux Task-3 image
`0x0DC36A11` is the way back.**

* **Archive:** `kernel/archive/wl1283/wl1283-instrumentation-7.3.3.patch`
  (517 lines) + `README.md`.  It is the exact diff `clean tree → pre-archive
  snapshot` for six files and **round-trips** (applied to a copy of the tree,
  all six files reproduce byte-for-byte).  It carries the SDIO CMD5
  `arg=0x00ffff00` quirk (`sdio.c`, `host.h`), `pb_sdio_ocr_quirk`,
  `pb_init_hz`, `pb_enable_fref_clk2`, `pb_wl1283_reset_pulse`, the
  `PBCMD`/`PBCLK`/`PBD`/`PBOCR`/`PBVOLT` prints, the `480d5000` PBGPIO dump,
  and the DTS `vwl1283`/`sdmmc5_pins`/`fref*`/`wl1283_ctrl_pins`/
  `wl1283-en-hog`/`&mmc5` nodes.
* **Scope (operator, session 37):** named WL1283 code only.  The general eMMC
  bring-up prints (`PBM`/`PBINI`/`PBSIO`/`PBX`/`PBREQ`/`PBIRQ` and `pb_event`)
  stay; KERNEL-PORT §7.2's full PB* prune is still a separate change.
* **Base patch:** `kernel/patches/0001-playbook-winchester-7.3.3.patch` is
  **7 305 lines / 46 files (36 modified + 10 new)**, sha256 `d0d00009…`,
  **0 rejects and 46/46 byte-identical** against pristine 7.3.3.  `sdio.c` and
  `host.h` are pristine again, so they left the patch.
* **DTS:** the re-derived minimal `&mmc5` (report 195 §3.4) is now in the tree
  and **enabled** (`status = "okay"`): `sdmmc5_pins`, `wl1283_ctrl_pins`
  (WL_EN pad `0x07c`), `wl1283-en-hog` (gpio 22), `vmmc-supply = <&vwl1283>`
  (1.8 V OCR window), 4-bit, `non-removable`, `ti,non-removable`, `no-sd`,
  `no-mmc`, `max-frequency = <24000000>`; WL_IRQ `0x07a` stays in
  `bridge_pins`.  It probes and **fails CMD5** (report 196).  `kernel/source/`
  and `local/kernel-tree/` are identical.
* **Build:** clean (`make zImage modules`, no warnings); the 1917-truth
  `&mmc5` image is **`0x0DC36A11`** (`0x91A514` bytes, kernel `7.3.3 #24`),
  flashed **region 0 only** (588 frames, `COMPLETE`).  The earlier
  WL1283-free build `0x05819994` (mmc5 disabled) is superseded.
* **Task 3 result (report 196):** `mmc4` (480d5000) probes with
  `f_max=24000000` but 400 kHz init; `sdio_reset`(CMD52) → `go_idle`(CMD0) →
  `attach_sdio`(CMD5) → **`attach_sdio no` at 2.829 s**, `Failed to initialize
  a non-removable card` at 2.831 s; no voltage warning, so the failure is at
  CMD5.  eMMC (`mmcblk1` MCGAFA 59.4 GiB), the Munin touch (`event0`, boot
  `0xb0`), bma150 and the loop-root are all healthy.  Log
  `local/logs/boot-0x0DC36A11-1917mmc5.log`.  **The redo reproduced the old
  state.**  `devmem` confirms the DT model is applied and 1917-identical
  (`0x148/14C/150 = 0x0118`, `0x07C = 0x0003`, `0x07A = 0x410B`) with
  `GPIO2_DATAOUT = 0x31413200` (WL_EN high) but `DATAIN = 0x01000010`
  (WL_IRQ bit21 = 0): the chip is not up (report 188, reconfirmed).
* **Media / unit:** region 0 = **the 1917 IFS** (`ifs-shim-sealed.ifs`,
  restored for the calibration check; TabletOS 2.1.0.1917 is running, `ti0`
  UP with 40+ scans, MAC `14:74:11:8f:9c:c3`, `BOOTCTR_FCTRY = 0x32`), region 1
  = the 7.3.3 charger rootfs (`ba275807…`, 17 modules).  The Linux Task-3
  image is `0x0DC36A11` (reflash region 0 to return).  The known-good
  `0xE36C679A` / touch `0x04AF1433` remain.
* **New lead (operator) — CHECKED (report 197):**  QNX `hd5` (512 KiB) is the
  **factory/calibration partition**: unit serials + 2011-04 factory timestamps,
  a 19 118-byte **TI WL128x radio-parameters INI** (TxPower, XTAL trim, TX BiP
  reference, FEM/trace insertion loss, 2.4/5 GHz TXPD tables) and a 44 405-byte
  binary calibration blob; `hd4` is the MCT header, `hd6` empty.  The assigned
  WLAN MAC is in NVRAM `deviceinfo` (`1474118f9cc3`).  Extracted to
  `local/work/1917/calib/`.  This is the NVS/calibration source for the
  post-enumeration `wl12xx` path; it cannot fix CMD5.
* **Next (operator's call):** (a) build `wl128x-nvs.bin` from the hd5
  calibration (report 197) for the post-enumeration path; (b) VBAT/TCXO/SLOW_CLK
  + MMC5_CLK/CMD/DAT0 (needs a board view or logic analyser); (c) the WM8994
  codec-ID experiment (HANDOFF §0d).  Session note
  `docs/sessions/session-37.md`; reports 195/196/197; DECISIONS §46.
* **Task 2 (the 1917-truth DTS audit) is written up:** report **195**.  Node by
  node with provenance classes, and the `&mmc5` re-derivation (pads `0x148`–
  `0x152` = mux 0/pull-up, WL_EN `0x07c` mux 3, WL_IRQ `0x07a` mux 3 input,
  4-bit, 24 MHz, no host rail, VIO 1.8 V, no `ti,dual-volt`, no pwrseq), each
  cited to the 1917 `/base`/`pidin`/`devnp-ti1283.so`.  The header is corrected
  (no longer 2.0.0.4869) and two stale comments fixed (I²C1 = `0x48070000`;
  I²C3 is not the touch bus).  The re-derived `&mmc5` (report 195 §3.4) is now
  in the tree and enabled (Task 3).  Patch re-exported after the comment
  edits: 46 files, 7 305 lines, sha256 `d0d00009…`, 0 rejects / 46/46 identical.
* **The 1917 `/base` was mounted read-only this session** (`bb10mt qnx6 mount`
  of `local/work/rcfs-1917.rcfs`) and the pad/GPIO tables, `graphics.conf`,
  `tiwlan_winchester.ini` and `board.tdf` read directly; the 1917
  `devnp-ti1283.so` matches `local/work/qnx-libs` (`a5fd35de…`).  gpio 53/54
  confirmed; report 189's `gpio_config` field labels corrected (KNOWN-ISSUES
  §3.22).  **Persistent extracts** (operator suggestion): `local/work/1917/base`
  (the whole `/base`, 333 MB) and `local/work/1917/ifs`
  (`proc/boot/startup-playbook` extracted, sha256 `bc7d3a41…`) — no remount
  needed next time.  startup-playbook's Winchester GPIO table (image
  `0x80122750`) is byte-identical to the hwio `gpio_config` (gpio 53
  input/falling, gpio 54 output/low).

## Previous state — 2026-11-08 (session 36)

**Item 9 step 5 has started, and the touch bus is solved.  The Cypress touch is
on OMAP I²C2 `0x48072000` — QNX `/dev/i2c1`, Linux `i2c-1` — at slave `0x65`,
because the board's `graphics.conf` selects `driver = munin` and
`libmtouch-munin` opens `/dev/i2c1`.  The Linux bus was dead for a second,
independent reason: our DTS enabled `&i2c2` but never muxed its pads, which sat
in safe mode (`0x4A100126`/`0x4A100128` = `0x011F`).  Writing them to `0x0110`
(mux 0, input, pull-up) made `0x65` ACK immediately.  The fix is in the DTS
(`i2c2_pins`), and the **Munin driver works**: the test image `0x04AF1433` is
on media, the controller boots to app mode and `input0` reports touches.**

* **Bus resolution (report 193).**  `graphics.conf` (1917 `/base`,
  `usr/lib/graphics/omap4430/graphics.conf`) has
  `begin mtouch / driver = munin / options =
  i2c_lib=i2c-resmgr-client,tp_intr=1035,i2c_slave=0x65`.  The Munin library
  carries `/dev/i2c1` (Pegasus has `/dev/i2c2`); QNX `pidin ar` maps
  `/dev/i2c1` to `0x48072000` and report 176's scan found `0x65` there.  Live
  Linux: `i2c-0` = `0x48070000`, **`i2c-1` = `0x48072000`**, `i2c-2` =
  `0x48060000`, `i2c-3` = `0x48350000`.  The old "scan `-r 2`/`-r 3`" plan was
  aimed at the wrong adapters.  The `touch-bus-i2c2-vs-i2c3` contradiction is
  resolved.
* **Root cause of the dead bus (trap 138).**  `0x4A100126` (i2c2_scl) and
  `0x4A100128` (i2c2_sda) read `0x011F` = mux 7 safe mode, versus `0x0110` on
  the working I²C1 pads.  The symptom was a **timeout** (`Connection timed
  out`), not a NAK (`Remote I/O error`), and a whole-bus `i2cdetect -y -r 1`
  blocked the console.  One 16-bit `devmem` write per pad to `0x0110` fixed it:
  `i2cdetect -y -r 1 0x65 0x65` showed `65` and
  `i2ctransfer -y 1 w1@0x65 0x00 r1` returned `0x00`.  This is startup-playbook
  board-pad setup that our chainloader never runs (same class as trap 135).
* **Munin wiring** (`winchester_tp_init` `0x9120`, `winchester_tp_reset`
  `0x90a0`): GPIO1 `0x4A310000` and GPIO4 `0x48059000` are mapped; reset =
  **GPIO4_8** (CLEARDATAOUT/SETDATAOUT `0x100`, then released after the power
  pulse), power = **GPIO1_14** (`0x4000`, low 500 ms → high 500 ms).  Live both
  were already output-high (`GPIO1_DATAOUT = 0x00006044`,
  `GPIO4_DATAOUT = 0x90000120`), and the part answered from the pad mux alone —
  no reset pulse was required.  `tp_intr = 1035` = GPIO2_3 by the QNX
  `1000 + gpio` convention (inferred).
* **Touch protocol decoded (report 194, DECISIONS §45).**  The chip boots into
  its **Munin bootloader**, not an app: live `reg1 = 0x09` (bit3 = bootloader,
  bit0 = just-reset) and the 21-byte block is `status 0x09, bootloader ID 0xB0
  (Pegasus), ver 0x05, app start 0x900, checksum 0xB72F, app version 0x020A,
  silicon 0x0586, build 0x3B`.  The vendor boot is `reg0=0x81` → read 21 bytes
  at `reg1` → `reg0=0x80` (start app) → `reg0=0x02` → `reg 0x1D=1` →
  `reg 0x1F=1`.  Run live in this order, the app came up (status `0x10`) and
  the report at `reg1` is **18 bytes**: a status byte + four 4-byte contacts,
  `X=b0|((b2&0x0F)<<8)`, `Y=b1|((b2&0xF0)<<4)`, `b3`=down, `0xFFF`=no contact
  (all four sentinels with no finger).  **No firmware upload is needed:** the
  chip's app/build match `Pegasus_50.hex` (= `Pegasus2_50.hex`; D4_A is older).
  **Decision: a new small input driver, not `cyttsp_core`/`cyttsp5`.**
* **DTS change:** an `i2c2_pins` group (`OMAP4_IOPAD(0x126, 0x0110)` /
  `(0x128, 0x0110)`) and `pinctrl-0 = <&i2c2_pins>` on `&i2c2`; `&i2c3` is
  left enabled-and-unmuxed (empty, one variable).  Copied to
  `local/kernel-tree`; the DTB builds.  The 7.3.3 patch now includes the
  `i2c2_pins` change and the Munin driver: **7 620 lines / 48 files**, sha256
  `28e48f56…`, applied to pristine 7.3.3 with 0 rejects and 48/48 files
  byte-identical (trap 139: the tree walk otherwise includes build-generated
  sources).
* **Test image `0x04AF1433`** (`0x91A8C4` bytes; the touch driver) was flashed
  to **region 0 only** and booted; it **enumerates by itself (26 s)** and the
  driver boots the controller.  The earlier bus test `0x307615B3` and the two
  intermediate driver images (`0x86024669`, `0x31AD9A77`) are superseded.  The
  known-good baseline remains `0xE36C679A`; this test image is the current
  media (region 1 unchanged).
* **Unit:** region 0 = **`0x04AF1433`**, region 1 = the 7.3.3 charger rootfs
  (`ba275807…`, 17 modules); the 1917 IFS is not on media.
  `BOOTCTR_FCTRY = 0x2b` (three test boots; the boot-time top-up saw
  `0x2b >= 0x1e`, no write).  Pack Full (100 %, 4.156 V).
* **The Munin driver WORKS.**  `drivers/input/touchscreen/playbook-munin.c`
  (input multitouch, 1-byte register I2C, the `0x81 → 0x80 → 0x02 → 0x1D/0x1F`
  boot, the 18-byte report, a 20 ms poll pending the IRQ pad) plus the DTS
  `touchscreen@65` node and `CONFIG_TOUCHSCREEN_PLAYBOOK_MUNIN=y`.  On image
  **`0x04AF1433`** (`0x91A8C4` bytes, on media): `input0` registers at
  2.379 s, the boot work logs `Munin bootloader id 0xb0 … app 0x020a build
  0x3b` at 2.958 s, `ready` at 3.259 s, and touching the panel produces
  `event0` (`ABS_MT_SLOT`, `ABS_MT_POSITION_X/Y`, `ABS_X/Y`, SYN).  The
  **probe must not block** (trap 141): the boot runs in a delayed work, or the
  USB gadget misses its connect.  The 7.3.3 patch is **7 620 lines / 48
  files**, sha256 `28e48f56…`, 0 rejects and 48/48 byte-identical.
* **Next:** the WM8994 audio half of step 5, plus the touch axis
  calibration/orientation and the IRQ pad.  Report **194**, traps
  **138/139/140/141**, decisions **§44/§45**.

## Previous state — 2026-11-08 (session 35)

**S1, S2, S3 and H1 are all done; the WL1283 software surface is now
exhausted.**  S1: `startup-playbook` is the source of the QNX-only GPIO outputs
(report 192).  S3: on the live 1917 every one of the eight QNX-only lines
(GPIO1 0/4/15/18/28/31, GPIO2 5/7) released to input leaves `ti0`
UP/RUNNING and `DATAIN` bit21 = 1 — **all negative** (trap 136).  S2: both-OS
reads show **`CLK32KG`'s state is `0x05` = ON in both** (group/transition differ,
the known non-switching difference); `0xB0`–`0xB2` is **REGEN2** (display rail);
`0xBC`–`0xBE` is an unnamed non-regulator resource, not `CLK32KG`.  **H1 is
negative:** image `0x29784F48` sent CMD0 → CMD5 only at 24 MHz with arg
`0x00FFFF00` and the card still timed out (`err=-110`; `HCTL=0x00000b00`,
`CAPA=0x04e10080`) — the host sequence is not the difference either (trap 137).
The test image was replaced by the known-good `0xE36C679A`; region 1 unchanged;
`BOOTCTR_FCTRY = 0x2f` (two bench boots), pack Full 4.152 V; the source hunks
were reverted, so the tree/patch are at the `0xE36C679A` baseline.  Report
**192** has the evidence.

* **Answer to HANDOFF §1.4 / report 191 §1.3:** startup-playbook configures the
  board pads and GPIOs from runtime-selected tables (`FUN_8010ccf4` / `FUN_8010cb9c`;
  20-byte pad records, 32-byte GPIO records with `+4` direction, `+8` level,
  `+0xc` detect, `+0x14/+0x15` rev, `+0x16` phase).  The Winchester GPIO table is
  at image `0x80122750` (75 records); variants at `0x80127250` (66) and
  `0x80128d64` (43).  The `151/152` and `151/163` strings are the other boards.
* **The QNX-only outputs are `gpio 0/4/15/18/28/31` and `37/39`, all
  output-low**; `gpio 54` is output-low (the driver raises it later) and
  `gpio 53` is input/falling/pull.  This *confirms* report 191 §1.1: the OE
  difference is real and is a startup action.
* **WDT2:** startup writes `WLDR = 0xFFE2B400` through the `WSPR`
  stop/start and `WWPS` polling — the same 58.6 s policy as decision §38.
* **S3 (live 1917, one boot) — all eight negative.**  Baseline
  `GPIO1_OE=0x6ffb1faa`, `GPIO2_OE=0xce3ecd5f`, `DATAIN=0x08201018` (bit21=1).
  `gpio31` (`gpio_wk31`, WKUP `0x4A31E058` mux 3) was checked in detail: with
  the pad input buffer enabled `DATAIN` bit31 = 0, the OE write to input
  (`0xeffb1faa`) stuck at +1/+2 s (no re-drive), the pin stayed low (external
  pull-down).  The other seven flips likewise left `ti0` RUNNING, `DATAIN`
  bit21 = 1 and `wifi_power::on`; each restored.  **None is the WLAN
  enable/reset/power** (trap 136).
* **S2 (both OSes) — `CLK32KG` APP-ON in both; `0xB0` is REGEN2; `0xBC`
  unnamed.**  `0x8C/0x8D/0x8E` = `CFG_GRP`/`CFG_TRANS`/`CFG_STATE`: QNX
  `01/05/05`, Linux `07/05/55`; `CFG_TRANS` (`0x8D`) is identical, `CFG_STATE`
  (`0x8E`) has APP bits = ON in both (the differing bits are CON/MOD), and
  `CFG_GRP` differs (report 180's known difference, labels corrected).  `0xB0`–`0xB2` = REGEN2 (QNX `00/01/00`, GPIO-controlled on
  DVT3+; Linux `07/05/55`); REGEN1/2 are the display/panel rails.  `0xBC`–`0xBE`
  = QNX `07/05/55`, Linux `07/01/00` — an unnamed non-regulator resource, not
  `CLK32KG` (raw captures `docs/captures/twl6030-{linux,qnx}-2026-11-08.txt`).
* **H1 (image `0x29784F48`) — negative.**  Four hunks: `MMC_CAP2_NO_SDIO_RESET
  (1<<30)`, skip `sdio_reset()` when set, `480d5000` gets
  `NO_SDIO_RESET|NO_SD|NO_MMC` (never `NO_SDIO`), and
  `init_hz=24000000`/`sdio_ocr_quirk=1`.  Trace: `sdio_reset skipped` →
  `go_idle` → `CLKD=2 actual=24000000` → `op=0 err=0` → `attach_sdio` →
  `op=5 arg=00ffff00 err=-110 resp0=0` → `attach_sdio no`; no CMD8/CMD55/CMD1.
  `HCTL=0x00000b00` (SDVS18|SDBP), `CAPA=0x04e10080` → H2 verified.  Reverted;
  log `local/logs/boot-H1-0x29784F48.log`.
* **Next:** only the chip-side measurements remain (VBAT/TCXO/SLOW_CLK,
  MMC5_CLK/CMD/DAT0) — a board view or logic analyser.  Do not repeat traps
  116–137.

## Previous state — 2026-11-08 (session 34)

**The QNX-side WL1283 RE is complete and names no WLAN rail, clock or extra
pad.  The operator has kept the item open (session 34) and asked for a
fresh-eyes dossier (report 190) plus two external reviews (report 191).  The
reviews found a real GPIO OE difference (QNX-only outputs), the unaudited QNX
`startup-playbook` binary and the TWL `CLK32KG` lead, and corrected the
SDVS/`vmmc` reasoning.  The unit is back on the known-good Linux image
`0xE36C679A` and charging.**

* **Every HANDOFF §1.4 target is read (report 189).**  `hw_info_pps` publishes
  only `/pps/services/hw_info/inventory`, built at runtime from
  `confstr(_CS_MACHINE)`, `/dev/hd0` devctls, `/proc` and ALSA; it has **no
  WLAN node and no HWI library**, and there is no static hwinfo database in
  the 1917 trees.  The `WLAN` node is in the **syspage**, and the live dump is
  `WLAN_EN_GPIO=54,WLAN_INT_GPIO=53` with an empty `location` tag — no rail,
  clock or second enable.
* **The board pad/GPIO database contains only the six known lines.**
  `hwio-config-winchester.so` (`pad_config` 248 × 20 B, `gpio_config`
  72 × 32 B; resolver in `hwio-omap4.so`): sdmmc5 pads at mux 0 (signals
  `0x52`–`0x57`), WL_IRQ `0x07A` mux 3/signal `0x59`, WL_EN `0x07C`
  mux 3/signal `0x58`, 0x07E mux 3/signal `0x5D`, FREF2_OUT `0x19C` mux 0,
  and WKUP `0x4A31E058` **mux 3 on both halves**.  GPIO 53 is
  input/pull/falling, GPIO 54 output/no-pull; no other GPIO maps to a WLAN
  signal.
* **`devb-mmcsd-winchester` has a powerman client but only `-power on/off`.**
  It requests no voltage, clock rate or bus power; its init sets
  `SDBP = 1`/`SDVS18`, enables `CM2_L3INIT` MMC1/2 module clocks and clears
  `PRM_L3INIT` `LOSTCONTEXT`, but writes no CM divider/DPLL and touches no
  regulator.  Its base constants are MMC1/MMC2 only; the WL1283 is on MMC5
  (owned by `devnp-ti1283.so`).
* **`devpm-omap4.so` registers only `iva_opp`.**  No `system/power/dev`
  literal, no MMCHS5/`CM_L4PER_HSMMC5` write and no WLAN rail; the
  `sdmmc5_*`/`gpmc_*` names are mmap-only globals, never read, and the OSWR
  wake table (Winchester2) uses the WL_IRQ pad only on OSWR entry/exit.
* **The WLAN `.ini` clock/power fields are firmware-time:** `TCXO_Clk = 1`
  (26 MHz), `STRFRefClock = 2` (38.4 MHz wired-OR), settling 5 ms each,
  `ClockValidOnWakeup = 0`, `TCXO_LDO_Voltage = 0` (2.5 V internal LDO),
  `Platform_configuration = 2` (4 mA SDIO drive, no level shifter/EEPROM).
* **The live 1917 boot confirmed the chip works on QNX:** `/pps/services/
  wifi/status` has `wifi_power::on`, `wifi_interface::ti0`, MAC
  `14:74:11:8f:9c:c3` and 40+ scan results; `ifconfig ti0` is UP/RUNNING;
  `sloginfo` shows `TIWLAN SDIO probe WAS CALLED`, `SDIO clock ... 24Mhz`,
  `sdioAdapt_ConnectBus: Send commands sequence: 0, 5, 3, 7`.
* **The operator's Linux RPMB top-up test succeeded** (the boot-time
  `pbrpmb topup` wrote once at/below the threshold and the value read back);
  the 1917 boot then topped `BOOTCTR_FCTRY` to `0x32`, and the restored Linux
  boot reads **`0x31`** (`0x31 >= threshold 0x1e, no write`).
* **Media:** region 0 = **`0xE36C679A`** (the known-good 7.3.3 image with the
  ISL9519 charger and the 58.6 s WDT2 policy, restored after the QNX read);
  region 1 = `rootfs-region1-7.3.3-charger.ext4` (`ba275807…`, 17 modules).
  The 1917 IFS is **not** on media.  Pack **Full, 4.126 V, +265 mA,
  `Charging`** (ISL9519 `STATUS=Charging`, 640 mA / 4208 mV / 384 mA).
* **The 7.3.3 patch is 7 258 lines / 47 files**, sha256 `e7b7fc2e…`, and
  reproduces the tree byte-for-byte; config `kernel/winchester-7.3.3.config`
  (`CONFIG_CHARGER_ISL9519=y`, `CONFIG_KERNEL_XZ=y`).
* **Next: the operator has kept the item open (session 34).**  Report **190**
  is the fresh-eyes dossier; report **191** records two external reviews and
  the verified corrections.  The next work is, in order: (1) audit the QNX
  **`startup-playbook`** binary (GPIO1/GPIO2/TWL/`CLK32KG` init — it never runs
  under our chainloader); (2) decode the TWL **`0xBC`–`0xBE`** (`CLK32KG`)
  group/transition/state and the other 9 differences; (3) bisect the
  **QNX-only GPIO outputs** on the live 1917 (GPIO1 bits 0/4/15/18/28/31,
  GPIO2 bits 5/7) one at a time; (4) run **H1**, the exact QNX sequence —
  CMD0 → CMD5 only, no CMD52 *and no CMD8*, 24 MHz, CMD5 arg `0x00FFFF00`
  (this needs the session-33 `NO_SDIO_RESET` quirk re-added; **do not set
  `MMC_CAP2_NO_SDIO`**).  **H2 is corrected:** MMC5 has no `ti,dual-volt`, so
  the 3.3 V `vmmc` is an OCR advertisement only; do not blindly revert it —
  verify `HCTL = 0x00000B00` and `CAPA` VS18.  Do not repeat traps 116–120,
  124, 126–134.

## Previous state — 2026-11-08 (session 33)

**The last software layer is closed: the QNX `winchester` power-manager preset
does not switch a WLAN rail or clock, and the chip-side electrical comparison
found no missing board rail.  The chip is alive under QNX (it drives WL_IRQ
high) and not under Linux with the same pads, WL_EN, VIO and command sequence.
The 200 ms MMC5 settle and the CMD52 skip are both negative.  The remaining
difference is at the chip's non-exposed power/clock pins or in OMAP HSMMC
sampling; a schematic/board view or logic analyser is required.**

* **The powerman `winchester` preset has no WLAN rail** (report 187).  Its
  WLAN authorities only gate the standby shutdown/OSWR decision; the
  `ldo_vaux1`/`ldo_vaux3` strings are the display/backlight rails (VAUX3 →
  LM3532, REGEN1/2 → panel).  `devpm-omap4.so` is the PRCM/voltage/DVFS
  plugin, and `winchester_phy_ctrl` is the **USB** PHY.
* **The chip is up under QNX, not under Linux.**  On the bare board with the
  1917 IFS, `ti0` is UP/RUNNING and `GPIO2_DATAIN = 0x08221018` (WL_IRQ bit 21
  = 1).  Under our image with `GPIO2_DATAOUT = 0x31413200` (WL_EN high),
  `DATAIN = 0x01000010` (bit 21 = 0).  `ifconfig ti0 down` on QNX drops both;
  the rightmost front pad follows the IRQ (1.8 V ↔ 0 V) and is the only
  accessible chip-alive indicator.  WL_EN is not brought out.
* **The electrical points match otherwise:** all WLAN pads read as QNX
  (`0x078 = 0x410B4103`, `0x07A = 0x0003410B`, `0x07C = 0x00030003`,
  `0x148/14C/150 = 0x01180118`), VIO is 1.8 V, and the Linux regulator set is
  V1V8/VCXIO/VDAC 1.8 V, VUSB 3.3 V, V2V1/VANA 2.1 V, VAUX1/2/3 2.8 V,
  VMMC/VPP/VUSIM off.  No 3.3 V **chip** rail is exposed; the ~4.7 V point is
  a resistor on the VBUS side.
* **The 200 ms MMC5 post-power-on settle is negative** (image `0x0B38612D`,
  DTB-only `post-power-on-delay-ms = <200>` on `&mmc5`): the clock runs ~400 ms
  before the first command, and CMD52/CMD8/CMD5 still time out (`err=-110`);
  the IRQ stays low.
* **Skipping the SDIO reset is negative** (image `0xAC98BCAD`): QNX's sequence
  is CMD0 → CMD5; Linux sends CMD52 first.  `MMC_CAP2_NO_SDIO_RESET` (bit 30)
  on the `480d5000` host gives CMD0 → CMD8 → CMD5, and CMD5 still times out.
* **The USB re-enumeration regression is the session-32 WL_EN reset pulse.**
  The gadget bound but the host missed the connect; a warm-reboot A/B isolates
  it: `0x90BDE221` (FREF off, pulse on) fails, `0x0353A241` (FREF off, pulse
  off) enumerates by itself in 14 s (gadget configured at 5.28 s).  The FREF2
  enable is excluded and the session-33 MMC changes are not involved.  Both
  experiments are negative for CMD5 and are removed from the tree; the
  `soft_connect` toggle remains a proven fallback (trap 130).
* **The unit is on the final session-33 image `0x0353A241`** (the session-32
  tree with the FREF2 enable and the WL_EN pulse removed; the session-33 MMC
  experiments reverted), saved as
  `local/images/kernel-0x0353A241-final.img` (0x91A434); it enumerates by
  itself on a warm reboot.  Region 1 is
  unchanged (the 7.3.3 charger rootfs).  The known-good image remains
  **`0xE36C679A`**; the 1917 IFS is **not** on media.  `BOOTCTR_FCTRY = 0x27`;
  pack **Full: 100 %, 4.155 V, +5 mA**.  The device is reassembled.
* **The 7.3.3 patch is re-exported:** **7 258 lines / 47 files**, sha256
  `e7b7fc2e…`, 0 rejects and 47/47 files byte-identical against pristine
  7.3.3.
* **Next is the operator's call:** if the WL1283 is formally stopped, item 9
  step 5 (WM8994 audio + CY8CTMA3 touch, report 176) follows.  The WLAN hunt
  needs a schematic/board view or a logic analyser; do not re-run the closed
  experiments (traps 116–120, 124, 126–129).

## Previous state — 2026-11-08 (session 32)

**The WL1283's SoC-side comparison is exhausted: the `FREF_CLK2_REQ` input is
not used by the reference, the one real difference (the `fref_clk2_out`
generator) has been reproduced on Linux, and the chip still does not answer
CMD5.  The remaining gap is at the chip's TCXO/power/reset and needs the
electrical measurement report 184 recommended.**

* **The fresh QNX capture (1917, WLAN up):** `0x4A31E058 = 0x000B0003` — pad0
  **mux 3 = `gpio_wk31`**, input buffer off; the second opinion's mux 1
  (`fref_clk2_req`) is **not selected**.  `0x4A10019C = 0x41000000` (pad0
  `fref_clk2_out`), `0x4A30A314 = 0x00020100` (SCRM AUXCLK1: SYS_CLK/3 =
  **12.8 MHz**, enabled).  Linux had the pad in safe mode and AUXCLK1 = 0.
* **The FREF2 output is validly not causal.**  Images `0xF521AB06` (pad mux +
  gate) and `0x18D49C22` (`AUXCLK1 = 0x00020100`, 12.8 MHz) both booted, but
  the enable was a `late_initcall` (level 7) — **after** the `omap_hsmmc`
  device-init probe (level 6), so the clock was not on for CMD5.  Image
  `0xF38CF87E` moves the enable into `omap_hsmmc_probe()` before
  `mmc_add_host()`; `PLAYBOOK: fref_clk2_out 12800000 Hz enable=0` prints at
  2.567 s, and the card still times out.  The negative is now valid.
* **The WL_EN reset pulse is also negative.**  Image `0xAF4FC103` drives
  GPIO2_22 low for 500 ms and high again in `omap_hsmmc_probe()` before
  `mmc_add_host()` (the reference's `hPlatform_hardResetTnetw`); CMD52/CMD8/
  CMD5 still time out.
* **The QNX SDIO protocol differs and was tested; the software audit settles
  the Linux side.**  QNX enumerates at **24 MHz** (CLKD=2) with **CMD5 arg
  `0x00FFFF00`** (static RE of `devnp-ti1283.so`; no 400 kHz phase).  Linux's
  default is **one try at 400 kHz** (`f_min = f_init = ios.clock = 400000`,
  `CLKD = 120`, actual 400 kHz) with the sequence **CMD52 → CMD0 → CMD8 →
  CMD5(arg 0)**; every command times out except CMD0.  A runtime 24 MHz
  attempt (`SYSCTL=0x000e0087`) and a host quirk with arg `0x00FFFF00` also
  fail.  The card is silent from CMD52 onward — it never responds to any
  command (report 186).
* **The BT driver is not the missing enable:** `devc-seromap-winbt`'s
  `gpio3_base` is GPIO4 (`0x48059000`); its automatic line is GPIO4 bit 28
  (force RTS) high, which Linux matches; its `gpio_set_output` line is GPIO2
  bit 23 (BT_EN), low in both captures.  It enables only the UART2 CM clock
  and touches no PMIC/regulator.
* **The remaining candidate is the 26 MHz TCXO / chip power / reset**
  (`tiwlan_winchester.ini: TCXO_Clk = 1`; `wl128x_boot_clk()` selects it
  unless the HW reports FREF or the TCXO is 16.368/32.736).  The Motorola
  148603 guide says the TCXO is powered from the chip's **internal 1.8 V**:
  VBAT 3.3 V, VIO 1.8 V, WL_EN active high, WL_IRQ active low, SLOW_CLK
  32.768 kHz.  The QNX WLAN driver does not configure or gate any of them.
  **Next: multimeter VBAT/VIO/WL_EN/WL_IRQ/SLOW_CLK at the chip.**  The
  boot-time WL_EN reset pulse was already tested (negative, image
  `0xAF4FC103`).  No logic analyser is available, so the waveform comparison
  is out.
* **The unit is on the session-32 test image `0xAF4FC103`** (FREF enable +
  WL_EN reset pulse in the MMC5 probe, 3.3 V OCR, `PBCMD` trace; the CMD5
  quirk is default-off); the known-good image remains **`0xE36C679A`**.
  Region 1 is unchanged (the 7.3.3 charger rootfs).  The 1917 IFS is **not**
  on media.  `BOOTCTR_FCTRY = 0x2A` (TabletOS topped it to `0x32`; eight Linux
  boots).  Pack **100 %, 4.149 V, `Full`**.
* **The test image boots and charges**, but it is not a "known good": it
  carries the FREF enable, the WL_EN reset pulse, the 3.3 V dummy OCR window,
  the `PBCMD` trace and the (default-off) CMD5 quirk.  Revert to `0xE36C679A`
  for a clean regression.

## Previous state — 2026-11-08 (session 31)

**The board's charger is an Intersil ISL9519 at I²C1 `0x48070000`, slave
`0x09` — not the TWL6030 BCI.  A minimal Linux driver charges the pack at
~0.4 A from a host USB port (`CONFIG_CHARGER_ISL9519=y`).  The kernel also
reprograms WDT2 to the reference's 58.6 s window and pets it every 10 s
(image **`0xE36C679A`**).  Region 0 holds that image; region 1 the 7.3.3
charger rootfs.**

* **The charger, measured on the running 1917 (report 183):** ISL9519
  VendorID `0xFE = 0x0049` ('I'), DeviceID `0xFF = 0x0003`;
  `0x14 = 0x0280` (charge current **640 mA**), `0x15 = 0x1070` (max system
  voltage **4208 mV**), `0x3F = 0x0180` (input current limit **384 mA**),
  `0x44 = 0x0000` (control).  The `/pps/services/power/charger` values match
  exactly (`ChargeCurrent 640`, `MaxSystemVoltage 4208`,
  `InputCurrentLimit 384`, `ChargingState CC`, source `USB HOST`).  RIM's
  `/base/bin/battery_win` drives it (`isl_9519_init`).
* **The TWL6030 BCI is not used by the stock OS:** MAIN_CHARGE still holds the
  bootloader's reset values (`CONTROLLER_CTRL1 = 0x00`, `VOREG = 0x02`,
  `VICHRG = 0x04`, `CINLIMIT = 0x01`); QNX only writes
  `CONTROLLER_INT_MASK = 0xDC` for VBUS/VAC detection.  The session-31 BCI
  probe fix (`0x306E3DA5`, battery-profile node) is correct but cannot charge
  this pack.
* **The pack is healthy:** QNX says **SoC 7 %, 3.683 V, `StateOfHealth 90`,
  `StateOfBattery::OK`**; it charged on the dock.  Linux's `HEALTH=Dead` was
  the gauge's SOC-final flag at 2 %, not a pack fault.
* **Why 1917 does not appear to charge from a PC port:** its host-port input
  limit is **384 mA** while `InputCurrentMonitor` reads **430 mA**, so the
  gauge sits at `AverageCurrent = -16 mA` and the icon stays "not charging".
  The operator remembers 2.0.0.4869 charging from a PC port — a different
  input-limit policy.
* **A minimal ISL9519 driver works (report 183 §3):** `drivers/power/supply/
  isl9519.c` (built-in, `CONFIG_CHARGER_ISL9519=y`, DTS `charger@9` under
  `&i2c1`) verifies VendorID/DeviceID, writes `0x3E`, `0x15`, `0x14`, `0x3F`
  in RIM's order with the **masked field** steps (`0x14`/`0x3F` 128 mA/LSB,
  `0x15` 16 mV/LSB, `0x3E` 256 mV/LSB), and refreshes every 5 s for the part's
  175 s watchdog.  Measured: **BQ27541 `CURRENT_NOW` +358 → +397 mA**,
  `STATUS=Charging`, `VOLTAGE_NOW` 3.775 → 3.794 V, capacity 8 → 9 %;
  register read-back `0x14=0x0280`, `0x15=0x1070`, `0x3E=0x0D00`,
  `0x3F=0x0180`.
* **WDT2 is now the reference's 58.6 s window, petted every 10 s.**  The
  kernel reprograms `WLDR = 0xFFE2B400` at the late initcall via the `WSPR`
  stop/start sequence, polling **`WWPS`** after each write (the TRM requires
  it; fixed delays silently dropped half the sequence), and falls back to the
  2 s pet if the readback does not match.  Verified on image `0xE36C679A` by
  sampling `WCRR`: it reloads every **~10 s**, and the unit is alive past
  275 s.  The expected `PLAYBOOK WDT` dmesg line does not appear on 7.3.3
  (an unexplained printk anomaly — verify by registers).  Trap 115,
  decision §38.
* **Counter:** **`0x2D`** on the current boot (`0x30` → three WDT-test boots).
  Pack now **13 %, 3.842 V, +393 mA, `Charging`**.
* **Patch:** `kernel/patches/0001-playbook-winchester-7.3.3.patch` is now
  **7 103 lines / 45 files** (36 modified + 9 new), sha256 `26babb10…`,
  re-exported from the tree and verified 0 rejects / 0 mismatches.  Config:
  `kernel/winchester-7.3.3.config` includes **`CONFIG_CHARGER_ISL9519=y`**
  (copied to `kernel/patches/winchester-7.3.3.config`).
* **Media state:** region 0 = **`0xE36C679A`** (our Linux image with the
  ISL9519 driver and the 58.6 s WDT2 policy, flashed this session); region 1 =
  `rootfs-region1-7.3.3-charger.ext4` (`ba275807…`, 17 modules).  The 1917 IFS
  is **not** on media; restore it with `local/work/ifs-shim-sealed.ifs` at
  block `0x825`.  Region 0 is the only region that changed in the return trip.
* **WL1283 (step 4): the FREF route is tested and closed.**  Session 31 muxed
  the FREF pad and forced `CM_DIV_M5_DPLL_PER` to the reference's `0x329` with
  WL_EN high; MMC5 still did not answer CMD5 and UART2 HCI still got nothing.
  The write also **changes the DSS clock** (`dpll_per_m5x2_ck` is the DSS
  parent) and glitched the panel; `0x204` recovers it, and the cause was
  isolated command-by-command (trap 116, report 180 §8).  **Do not retry it.**
  The WL1283 now needs the chip datasheet/schematic or a bus capture
  (report 180 §6).
* **Audio/touch (step 5) is untouched.**

## Previous state — 2026-11-07 (session 30)

**The patch set is ported to Linux 7.3.3 and the unit boots it: region-0
`0x0F6AC47F` + region-1 `rootfs-region1-7.3.3.ext4` (`0b3b83e8…`, 15 modules).
Panel clean (operator-confirmed), eMMC and the ext4 root work, and the CM3217
reads 26–30 lux on the new base.  The unit is powered off and docked on the
rapid charger at session end (pack was 2.817 V / 0 %).**

* **The port (ROADMAP item 10) is CLOSED.**  Base = **upstream 7.3.3** (current
  pmaports still has `linux-postmarketos-stable` at 7.3.3-r0 with
  `arch="all !armhf !s390x"`, so the package is not buildable for our SoC).
  `local/kernel-tree` is 7.3.3; `local/kernel-tree-6.15.11` is a byte-exact copy
  of the old working tree; `local/pristine/linux-6.15.11` and the 6.15.11 patch
  are untouched.  Full log: `KERNEL-PORT.md` §7, decision `DECISIONS.md` §33.
* **Patch:** `kernel/patches/0001-playbook-winchester-7.3.3.patch` — **6 648
  lines / 42 files**, applied to pristine 7.3.3 targets with **0 rejects** and
  all 42 files byte-identical to the tree.  It includes the prepared (untested)
  TWL6030 charger node + `twl6030.dtsi` label; the last **tested** image remains
  `0x0F6AC47F`.  Config:
  `kernel/winchester-7.3.3.config` (sha256 `7e0aa261…`).
* **The 6.15.11 patch was incomplete** (trap 106): it omitted `cm3217.c`,
  `leds-fan5702.c`, `pbmon-pair.h`, `pbmon-page.h` and their Kconfig/Makefile
  lines because the export recipe derives its file list from itself.  The 7.3.3
  export fixes this; do not use the old recipe.
* **A real driver bug was found and fixed** (trap 107): `cm3217_remove()` did
  `i2c_get_clientdata()` without probe ever calling `i2c_set_clientdata()`, so
  deleting/unbinding the client oopsed and killed the shell.  Verified fixed by
  an unbind/bind cycle on 7.3.3 (shell survives, lux 30).
* **Image:** region-0 **`0x0F6AC47F`**, 0x91AB20 bytes
  (`local/images/kernel-0x0F6AC47F-7.3.3.img`, sha256 `fcddda8d…`).  The zImage
  is **XZ**-compressed (6 568 696 B); with gzip the assembled chainloader image
  (2.88 MB sealed-IFS base + zImage + DTB) was **0xB8ABB4**, over the
  `0xB00000` region-0 IFS slot, and the builder refused it.
* **Peripherals on 7.3.3:** all 15 modules load — BMA150 (`input0`), HMC5843L,
  MPU3050 (die ID `0E9E`), TMP103 (`hwmon0`), BQ27541
  (`/sys/class/power_supply/bq27541-0`), FAN5702 (`playbook:{red,green,blue}:status`),
  and **CM3217 auto-probes `3-0010`** (IIO `cm3217`, 26–30 lux lights-off).
* **Media state: our Linux image is in region 0 — the 1917 IFS is NOT on
  media** (the same as session 29 end).  `BOOTCTR_FCTRY` read **`0x2E`** at the
  final planned boot, then the unit **warm-reset on its own** (12:50:17, power
  brownout — see below) and the post-reset boot read **`0x2D`**.  `pbrpmb topup`
  saw `>= threshold 0x1e, no write` both times.  Restore 1917
  with `tools/bbusb.py flash --component local/work/ifs-shim-sealed.ifs
  --dest-block 0x825 --from-bootrom --password 0000 --apply` and re-read the
  counter.
* **BATTERY CRITICAL at session end: 2.817 V, capacity 0 %, `Critical`,
  Discharging** (BQ27541; it read 3.153 V / 71 % eleven minutes earlier).  The
  12:50 reset is a power brownout, not a software fault (trap 108).  **Charge
  with the proper charger before any further bench work**; every boot at this
  level can also spend a counter unit.
* **The TWL6030 charger was never instantiated** (found at session end): the
  board DTS had no `charger` child and `twl6030_charger.ko` was not in the
  rootfs, so nothing configured the BCI.  A fix is **prepared but not
  flashed**: image **`0x91AF34DF`**
  (`local/images/kernel-0x91AF34DF-charger.img`, sha256 `7d4b9187…`) + rootfs
  **`ba275807…`** (`local/images/rootfs-region1-7.3.3-charger.ext4`,
  17 modules).  Test it before any other bench work.
* **Next work (operator order, session 30 end): step 0 charger test, then
  step 4 (resume the WL1283 — the FREF reference-clock parent), then step 5**
  (WM8994 audio + Cypress CY8CTMA3 touch).  `hd3`, BB10 and the PlayBook OS
  image work remain parked by the operator.

## Previous state — 2026-11-06 (session 29)

**The WL1283's bus and board lines are measured (MMC5, WL_EN GPIO2_22, WL_IRQ
GPIO2_21) and `&mmc5` probes, but the card still does not answer CMD5.  The unit
was restored to PlayBook OS 2.1.0.1917 and `BOOTCTR_FCTRY = 0x32` verified.**

* **Report 176's "mmc1" was wrong.**  The TI WL1283 combo is on **OMAP MMC5
  (`0x480D5000`)**.  `pidin mem` on TabletOS shows io-pkt's `devnp-ti1283.so`
  holding `/dev/mem 0x480d5000` (8 KiB) and `pidin irq` shows it attaching QNX
  vector `0x5b` = **GIC SPI 59 = `mmc5`**; the `sdmmc5` pads (`0x148`–`0x152`)
  read `0x0118` on the reference while every `sdmmc1`/`sdmmc3` pad is `0x000f`
  (safe mode).  Trap 97, report 180 §1.
* **WL_EN = gpio 54 = GPIO2_22** (pad `gpmc_nwp` `0x07c`, active high, 120 ms
  before the chip is touched) and **WL_IRQ = gpio 53 = GPIO2_21** (pad
  `gpmc_ncs3` `0x07a`, input, falling, active low).  From `devnp-ti1283.so`
  **and** the live GPIO diff against report 118: the reference's
  `GPIO2_DATAOUT` is `0x31413200` vs `0x31013200` — bit 22 is the only output
  that changes when the WLAN driver runs.  The old DTS drove GPIO2_21 low as an
  output; that hog is gone and GPIO2_22 now has an output-high hog.
* **`&mmc5` works as a host**: 4-bit, `sdmmc5_pins` `0x0118`, a 1.8 V fixed
  `vmmc` window (for `ocr_avail`), `HCTL=0x00000b00` (identical to QNX),
  `CAPA=0x04e10080`, functional clock 48 MHz.  **The card never answers CMD5**
  (`attach_sdio no` → `mmc4: Failed to initialize a non-removable card`).
* **Eliminated, with evidence** (report 180 §4): the enable line (at boot and
  re-pulsed at runtime), the pads (full padconf diff), the IRQ pin, **every
  TWL6030 rail and `CLK32KG`** (register-for-register identical `CFG_STATE` to
  QNX), the OCR window (1.8 V and 3.3 V) and a full power cycle.  The chip is
  **alive**: TabletOS's own `wpa_supplicant_ti` logs `CTRL-EVENT-SCAN-RESULTS`
  after the restore.
* **Corrected the same session: `CON` is not a difference.**  QNX's
  `0x000E0080` goes to `MMCHS_SYSCTL` (`CLKD = 2`, `DTO = 14`), not to `CON`;
  `CON` is only `&= ~OD` in both, and our `HCTL` is byte-identical to QNX's.
  Also eliminated since: a 12 MHz init clock (new `omap_hsmmc.init_hz` knob),
  WL_EN driven by a regulator at MMC power-up, `ti,no-reset-on-init` on
  `gpio2_target`, and 5 s of EN settling.  **What is left** needs the WL1283's
  power-up requirements (datasheet/schematic) or a bus capture; a cheap next
  probe is UART2/HCI (the combo's BT core) to split "not powered" from "SDIO
  path broken".  The whole clock/power-manager space (`CM_PER`, `CM2`, `PRM`)
  has now been diffed too and matches in the *safe* direction — the reference
  idles in `HW_AUTO` while our boot holds more domains awake — so no clock is
  missing (trap 101 also closes the "read MMCHS5 on QNX" route: only io-pkt
  can).  **Two of this session's own probes were bugs and are now
  traps**: 99 (a GPIO walk one bank past GPIO6 reset-looped the unit) and 100
  (a register dump inside `omap_hsmmc_set_ios` faulted on a runtime rebind and
  killed the console) — both fixed and both verified.  Trap 98, report 180 §6.
* **Working image:** region-0 **`0xFC32F008`**
  (`local/images/kernel-0xFC32F008-cm3217.img`) with the region-1 root
  `local/images/rootfs-region1.ext4` (sha256 `0faeadff…`, 16 modules,
  including `cm3217.ko`).  The kernel patch was **re-exported** (5 703 lines /
  34 files).  **This image is on media** — region 0 holds it, not the 1917 IFS.
* **The CM3217 works (report 182) and is the step-2 close:** `cm3217.ko` binds
  `3-0010`, `in_illuminance_input` = **32–37 lux with the room lights off, 191
  with them on**.  No settle delay (poll for the first nonzero pair); the part
  must be left in its idle state (`0x60`→0x11, `0x27`→0x10) or the panel's own
  automatic brightness wedges (trap 104).
* **Method worth reusing (DECISIONS §30):** a peripheral's bus is identified from
  the reference OS's own `pidin mem`/`pidin irq`, read-only, before any DT work.
* **The CM3217 WORKS (report 182) — ROADMAP item 9 step 2 is complete.**
  `cm3217.ko` probes `3-0010` (`capella,cm3217`) and
  `in_illuminance_input` reads **32-37 lux with the room lights off and 191 with
  them on**, stable and repeatable.  Two facts were the whole problem:
  **there is no settle delay** (data is valid the instant `0x26` is written —
  every wait from 1 ms to 200 ms reads 0, so the driver polls for the first
  nonzero pair), and the part **must be returned to its idle state**
  (`0x60`->0x11, `0x27`->0x10) or the panel's own automatic brightness wedges.
  Earlier QNX-side readings were artefacts of racing RIM's driver on the same
  bus (trap 103).

## Previous state — 2026-11-06 (session 28)

**ROADMAP item 5 is CLOSED: the region-1 root is a real BusyBox userland and the
unit boots to a shell on it, with modules loadable.  The unit was restored to
PlayBook OS 2.1.0.1917 and `BOOTCTR_FCTRY = 0x32` verified.**

* **The real userland is on media.**  `local/images/rootfs-region1.ext4` (64 MiB
  ext4, no journal, sha256 `e1ec2bf3…`) carries BusyBox 1.36.1 (static, 401
  applet links), `/sbin/init` (BusyBox init), `/etc/inittab`, `rcS`/`profile`,
  the bring-up console as `/bin/pbconsole`, `pbrpmb`, and a test module under
  `/lib/modules/6.15.11`.  It was written at raw `0x29000000` (loader block
  `0x2915`) through the pre-OS `0xF7` loop.
* **The initramfs hands PID 1 to it.**  `rootfs_boot()` mounts region 1
  **read-write** (our own ext4, `DECISIONS.md` §18), bind-mounts /dev, /proc and
  /sys into it, chroots, and execs `/sbin/init`.  BusyBox init starts `sh -l` on
  `/dev/ttyGS0`; `PS1='pb> '` keeps `tools/pbcon.py` working.  If there is no
  `/sbin/init` the old console comes up, so a bad root never costs the debug
  channel.
* **Measured:** `/dev/loop0 on / type ext4 (rw)`; `uname -a` = `6.15.11`;
  `insmod`/`modprobe pbhello` load and `dmesg` logs `pbhello: loaded`; the
  boot-time top-up saw `0x30 >= threshold 0x1e, no write`.
* **Recovery verified:** the sealed 1917 IFS was flashed from the Linux image
  (489 frames), TabletOS booted, `/base` mounted, `BOOTCTR_FCTRY` reads `0x32`.
* **The working images:** `local/images/kernel-0xAEDF68D0-rootuserland.img`
  (region 0, CRC `0xAEDF68D0`) and the region-1 image above.  Region 0 on media
  is now the restored 1917 IFS; re-flash the kernel image to return to Linux.
* **New focus (operator): the device's own peripherals.**  Report 176 is the
  inventory.  The sensor cluster is on **OMAP I²C4 `0x48350000`**, which the
  board DTS currently **disables** (it enables `&i2c3` = `0x48060000`, which QNX
  never instantiates): BMA150 accel `0x38`, HMC5883L mag `0x1E`, MPU3050 gyro
  `0x68`, CM3217 light `0x10`, FAN5702 LED `0x36`.  The BQ27541 gauge (`0x55`),
  TMP103 (`0x77`) and LM3532 (`0x38`) are on I²C1; the WM8994 codec is on I²C4
  `0x1a`; the TI WL1283 combo (WiFi/BT/GPS+AGPS) is SDIO/UART on `mmc1`.  Most
  mainline drivers exist but are disabled; FAN5702, NCP5623, the Cypress
  CY8CTMA3 touch and the OMAP4+WM8994 machine glue are real work.  The `hd3`
  repurpose is **parked**.
* **The sensor bus and the three motion sensors are WORKING (report 177).**
  `&i2c4` (`0x48350000`, Linux `i2c-3`) is enabled and carries `3-0038`
  (BMA150), `3-001e` (HMC5883L) and `3-0068` (MPU3050).  BMA150 is `input0`
  with live `EV_ABS` on `/dev/input/event0`; HMC5883L and MPU3050 are IIO
  devices with live raw values (MPU die ID `0E9E`).  The **working image** is
  region-0 `0x3E479F6F` + region-1 `local/images/rootfs-region1.ext4` sha256
  `6aa322bd…`; region 0 on media is now the restored 1917 IFS, so re-flash both
  with `tools/bbusb.py` to return to Linux.  The `=m` IIO module closure (`industrialio`,
  `industrialio-triggered-buffer`, `kfifo_buf`, `i2c-mux`, `evdev`) and the
  BMA150 `of_match` table are part of it (traps 91/94).  `tools/bbusb.py` is
  now the flasher and both regions flash in one bootrom session
  (`DECISIONS.md` §29).
* **Step 2 is part-done (report 178).**  The **BQ27541 fuel gauge** works
  (`/sys/class/power_supply/bq27541-0`: capacity 100 %, 4.093 V, 28.8 °C,
  5.307 Ah full / 5.400 Ah design, cycle count 5, Li-ion, TI), and the
  **TMP103** works (`hwmon0` name `tmp103`, `temp1_input=37000`); the TMP103
  needs the `hwmon` module (`CONFIG_HWMON=m`).  The **CM3217 light sensor is
  open**: 0x10/0x11 on I²C4 ACK but read all-zero, and the mainline `cm32181`
  accepts only IDs 0x18/0x81/0x82 — it needs the QNX `ls-cm3217` RE (trap 95).
  Working image: region-0 `0x1D9159E0` + rootfs `c689ca9e…` (14 modules).
* **Step 3 (report 179): the FAN5702 status LED works.**  `drivers/leds/
  leds-fan5702.c` (compatible `fairchild,fan5702`) probes `3-0036`; the three
  channels appear as `playbook:…:{red,green,blue}:status` and the `brightness`
  writes turn them on/off.  **EN = GPIO1_13 (pad `0x1b0`)**, which boots in
  safe mode; the driver's pinctrl + `enable-gpios` pulse is what makes the chip
  answer (raw I2C was `ENXIO` before).  The protocol is in the external
  `LED-RE.md` and `led-fan5702.so`: `GENERAL 0x10` bits 1/2/3 = R/G/B,
  `0x20 = 0`, `0x30/0x40/0x50 = 0x36`.  Working image: region-0
  `0xB759C3A2` + rootfs `0a55a170…` (15 modules).

## Previous state — 2026-11-06 (session 27)

**The RPMB block transform is reproduced and the factory counter was topped up
FROM LINUX (`0x2E -> 0x32`, verified).  The unit is back on PlayBook OS
2.1.0.1917 with the counter at `0x32`.**

* **The monitor transform is solved** (report 175).  `pbmon` runs the
  bootloader's two-stage sequence — `0x33` → `0x2F` (**cipher**, 224 in/out,
  `dir 1` seals) → `0x33` → `0x2E` (**digest**, 224 → 32, tag gate) — with:
  * digest key = `seed[0:16]` (`page+0x440`, proven offline and on the device);
  * cipher key = the `0x33` preload `page+0x20` (`86 78 7c 2a…`), **16 bytes**;
  * **no `0x31(id 1)`** — the bootloader's own `0x31` call changes the plaintext
    and breaks it; `id 0` or no call both work (trap 89).
  Seal and unseal both reproduce the device's bytes exactly (`ct=OK tag=OK` on
  the captured block-0x3B pair; `seal(P) == block` on live 0x43).
* **The store reads from Linux**: 512/512 frames authenticate, **107 blocks
  carry a valid tag and all 107 unseal**, 405 are unused.
  **`BOOTCTR_FCTRY` is at block `0x3A`, name offset 196, len 4**; the value read
  `0x2B` after the session's seven factory boots.
* **The raw RPMB relay is the wire view** — reverse the 256-byte data field
  before the monitor (trap 86).
* **Item 4 (brightness) is CLOSED**: `write /sys/class/backlight/backlight/
  brightness 64` sets LM3532 register `0x74` to `0x40` (read back with `bl rd
  0x74`; `0xFF` at 255), and the panel visibly follows.  The LED classdev's
  `EBUSY` is `led-backlight` owning it, which is correct.
* **The CRNG now has a seeding path**: the SoC RNG is firewalled, so the CRNG
  never initialises by itself (`entropy_avail` 18, no `crng init done`).  The
  console's new **`entropy <hex>`** command credits host bytes
  (`RNDADDENTROPY`, root) — measured `credited 256 bits` → `crng init done` —
  and `pbrpmb` now takes its nonce from `/dev/random` and warns loudly if it
  cannot.  **Do this before any RPMB write** (trap 87).
* **The top-up was performed from Linux (item 6 CLOSED).**  The operator ran
  the prepared `pbrpmb write 0x3a yes`: unseal, patch 4 bytes to `0x32`,
  re-seal, verify the seal round-trip, one type-3 frame, result read, and a
  read-back that unsealed the block and printed `32 00 00 00`.  A read-only
  scan afterwards still showed 512/512 frames authenticating and 107/107
  blocks unsealing.  An agent still never writes RPMB (`SAFETY.md` §6).
* **The top-up is now automatic at boot**: `/init` runs `pbrpmb topup 0x1E`
  after the console is up, and writes `0x32` only when the value is inside
  `1..0x32` and below the threshold (one sealed frame, one read-back, never a
  loop; the outcome is one `pbrpmb: topup:` line in `kmsg`).  Measured at
  `0x30`: `>= threshold 0x1e, no write`.  The record is looked for at block
  `0x3A` then scanned `0..0x7F`, so a re-tiled store does not disable it.
* **The region-0 IFS is COMPRESSED and boots.**  `local/work/ifs1917-compressed.ifs`
  (3 466 232 B, sha256 `f14db207…`, `os_type` 6, CRC verified) is the shipping
  1917 IFS + our `rfs_validator` shim, spliced into the stock NRV2B stream by
  `tools/bb10_ifs.py splice` and resealed.  It booted on the factory path
  (217 frames) with `/base` mounted.  The uncompressed
  `local/work/ifs-shim-sealed.ifs` (`b52195bb…`, 7 900 548 B) is the
  independently booting alternative; both are in the tree.
* **Bench (end of session):** TabletOS 2.1.0.1917 up from the compressed IFS
  (`/dev/hd1t179 on /base`), door up with **root ssh** (`tools/pbssh.sh`, no
  `PB_USER`), **`BOOTCTR_FCTRY = 0x32`** — the bootloader read and decremented
  the very record that was written from Linux, and `startup.sh` topped it back.
  The restore-boot is the IFS verification (the read-back hash rule is
  dropped).
* **Next / the one open work item:** `ROADMAP.md` item 5 — a real userland in
  the region-1 root, then the `hd3` cut-over.  **There is no current blocker**:
  items 4 and 6 are closed, the counter repairs itself at boot, and the region-0
  slot now has a working compression path if the Linux image needs the room.
  Item 7 (packaging) is untouched.

## Previous state — 2026-11-04 (session 26)

**The unit is back on PlayBook OS 2.1.0.1917 and stable.**  Session 26 restored
the working set at the start (the full 1917 way back, 67,498 frames), ran the
chainloader probe series for `ROADMAP.md` item 6, hit a mount-probe reset loop,
and restored the unit again.  Final state:

* **OS:** QNX 6.6, 2.1.0.1917; `/dev/hd1t179 on /base type qnx6`; door up
  (devuser).
* **region-0 IFS:** the **1917 IFS** (`local/work/ifs-shim-sealed.ifs`, sha256
  `b52195bbf85b7618f9860ad73aebbae65932443b63335f57053020402b771861`), block
  `0x825`.  (`local/images/ifs0.sealed.bin` is the 2.0.0.4869 IFS and is the
  wrong asset for this RCFS — trap 84.)
* **`BOOTCTR_FCTRY = 0x32`.**  The mode-3 mount probe reset-looped and the
  wrong-IFS restore added to it; the counter reached `0x28`, then the TabletOS
  boot's `startup.sh` wrote `0x32` back (`bootctr: wrote 0x32, readback ok
  (was '(')`).
* **region-1 Linux root** is unchanged (raw `0x29000000`); no writes this
  session.

**Item-6 findings (report 173) — the important part.**

* **The address base was wrong.**  The bootloader's arm9000 section is loaded at
  `0x80000000` from media file `0x9000`, so every *code* address in reports
  150/151 is `0x9000` too high (data literals are correct).  The "wipe-table
  anomaly" was this error; the table is valid.  Trap 82 / correction 3.18.
* **The bootloader wipes its RPMB state before the OS jump.**  The tail wipe
  covers `[0x80025E78, 0x800517C4)`, including the store state and catalogue.
  A chainloader selector call therefore returns `0` ("absent").
* **The tail disables the CM2 L4SEC crypto clocks** (`0x8000F184`); the
  chainloader re-enabled them (`0x8000F108` returned 1).
* **Calling the bootloader's selector works; calling its mount hangs.**  The
  mount (`0x800082DC`) reset-looped the unit.  The "reuse the bootloader's
  writer from the chainloader" route is not viable as delivered.

**The single current blocker:** the two-stage `0x2E`+`0x2F` transform is not
implemented in `pbmon`.  The frame/block keys are fixed (`probe` prints
`KEY PINNED`, `blockscan` 512/512 MAC-ok) but the unseal still has 0 hits:
`pbmon` does only `0x2F`, preloaded with the wrong key (`page+0x20` instead of
`page+0x60`), and the 224-byte interface lacks the 32-byte tag (report 174).

**Next:** implement the two-stage `pbmon` transform (report 174 §5).  The
frame key and block key were corrected to the reference's (report 174): `probe`
prints `KEY PINNED` and `blockscan` reads/MAC-verifies **512/512** blocks (was
0/512), but the unseal still gets 0 hits because `pbmon` calls only `0x2F`.
The bootloader's transform is `0x2E` (key `page+0x20`, IV `frame+0x10`) → tag
check → `0x2F` (key `page+0x60`); the unseal needs the 32-byte tag in its
interface.  Both domains (5 and 4) give 0 hits, so the domain is not the
variable.  The unit is restored and the counter is `0x32`.

**Bench:** unit on 2.1.0.1917 (`0fca:8012`), door `169.254.0.1`
(`tools/door-hold.sh`; start it with `setsid`, and do not use `pgrep -af
door-hold` — it matches itself, trap 32), `PB_USER=devuser`.  The 1917 OS has
no root SSH; `pkexec chmod 666 /dev/ttyACM0` is the documented console step.
The USB/flash tools still run as the user, never `pkexec`.

## Previous state — 2026-11-03/04 (session 25)

**The unit is held in the bootrom/ramloader with the first BB10 test set on
media.**  Session 25 built and flashed a BB10 10.3.03.2049 set for the PlayBook
(`BB10-PORT.md` §4b/§4c, **`BB10-IMAGE-GUIDE.md`**):

* **IFS** — our rebuilt, compressed 10.3 IFS with the `*Winchester*` branch, the
  winchester driver set, the SGX540 stack at `proc/boot/gfx4430`, and the
  `rfs_rcfs_shim`; 8,555,080 B, `VERIFIED (CRC path)`, sha256 `50e1c04a…`;
* **`/base`** — the 10.3 RCFS with the deckard blocklist writer neutered, the
  seed `autorun::0`, and the startup hook; sha256 `88711f9e…`;
* **UFS** — the 10.3 `.0.4.ufs` with `autorun::0`, sha256 `8bc7c13f…`.

**The image verified on the loader, but BB10 did not run.**  `bbusb.py info`
reports `boot_mode = factory` and `factory_count = 45` (it was 50): the CRC path
accepted the image and the loader jumped five times, so the
container/IFS/RCFS chain is sound and the stall is inside BB10 (kernel/board
support for the OMAP4430).  There was no splash and no USB; the unit re-entered
the bootrom on each reset.  **It is now held in the ramloader (`0fca:8001`)**,
where nothing drains — `bbusb.py info --keep-loader` was the last action.

**The way back is packed and verified, NOT flashed**:
`local/work/back-1917.signed`, 1,104,544,336 B — our 1917 IFS + the edited 1917
RCFS + the vendor `.5.ufs` with `autorun::0`.  Flashing it from the ramloader
(no `--from-bootrom`) restores TabletOS, and its boot tops `BOOTCTR_FCTRY` back
to `0x32`.

**The factory budget is 45 (`0x2D`).**  Only a TabletOS boot refills it; every
successful boot spends one, and a reset-looping image can spend several per
minute.  The operator's `/accounts/devuser/startup.sh` is not on the BB10 UFS,
so nothing on this set tops it up.

**Next:** flash the 1917 way back to stabilise the unit and refill the counter,
then **resume the Linux work** (`HANDOFF.md` is the Linux kickoff).  **The BB10
port and the PlayBook OS image (IFS/RCFS) work are parked by the operator**
(session 25 end): their documents stay (`BB10-PORT.md`,
`BB10-IMAGE-GUIDE.md`, `IFS-REBUILD.md`, `IMAGE-REBUILD-GUIDE.md`) but are not
the current work.  The ordered Linux work is `ROADMAP.md`: item 6 (the factory
top-up) is the blocker, then item 4 (brightness), item 5 (real userland and the
hd3 cut-over) and item 7 (packaging).

**Bench:** unit in the ramloader, `lsusb` = `0fca:8001`; the device password is
`0000` (sent once, never retried).  The door/`devuser` path is unavailable
until a TabletOS set is restored.  The region-1 Linux root is still in place
(it starts at raw `0x29000000`, above the BB10 UFS writes).

**Persistent blockers:** the **Linux `BOOTCTR_FCTRY` top-up** (the monitor's
`0x2F` transform is not reproduced, reports 148/156, so only QNX's `/dev/rpmb`
writes it — an agent never does), and the **BB10 OS compatibility** shown by
this trial.


## Older image inventory

## Last known-good image

**The session-32 test image is `0xAF4FC103`** (0x91A23C bytes; the build that
produced `boot/chainloader/kernel.img`) — the `0xE36C679A` base plus the
`AUXCLK1` FREF2 enable **inside the MMC5 probe**, the WL_EN 0/500 ms/1 reset
pulse, the (default-off) MMC5 CMD5 quirk, the 3.3 V dummy OCR window, the
`PBCMD` command trace and the computed CLKD/actual print.  It boots and
charges; it is **not** a known-good baseline (reports 185/186).  The previous
test images were `0x9471F6C9` (audit), `0xF38CF87E` (FREF before probe) and
`0xE6F77A9B`.

**The media currently holds the 1917 IFS** (`local/work/ifs-shim-sealed.ifs`,
sha256 `b52195bb…`), flashed region 0 only for the session-37 calibration check;
TabletOS 2.1.0.1917 is running.  The Linux Task-3 image `0x0DC36A11` and the
known-good region-0 image below return to Linux (block `0x825`).

**The known-good image is `0xE36C679A` on the 7.3.3 base**
(`local/images/kernel-0xE36C679A-wdt58s.img`, sha256 `bdbaf5fc…`, 0x91A748
bytes) — the
`0x0F6AC47F` feature set plus the battery-profile DTS node, the ISL9519
charger driver/config, and the WDT2 58.6 s/10 s pet policy.  It boots to the
region-1 userland, the BCI and ISL9519 probe, **the pack charges at ~0.4 A**,
and WDT2 reloads every ~10 s in the 58.6 s window.  The region-1 root for it
is the charger rootfs `local/images/rootfs-region1-7.3.3-charger.ext4`
(`ba275807…`, 17 modules).

**The previous session-31 image is `0xA0B75C43`**
(`local/images/kernel-0xA0B75C43-isl9519.img`, sha256 `a608a579…`, 0x91A1F0
bytes) — the charger driver without the WDT2 change.

**The earlier intermediate is `0x306E3DA5`**
(`local/images/kernel-0x306E3DA5-battery-profile.img`, sha256 `b42f9272…`,
0x91AC14 bytes) — the battery-profile node only; the BCI probes, charging was
still unresolved.

**The last full-regression image is `0x0F6AC47F` on the 7.3.3 base**
(`local/images/kernel-0x0F6AC47F-7.3.3.img`, sha256 `fcddda8d…`, 0x91AB20
bytes) with the region-1 root
`local/images/rootfs-region1-7.3.3.ext4` (sha256 `0b3b83e8…`, 15 modules,
`/lib/modules/7.3.3`).  It boots to the BusyBox userland, panel clean, eMMC and
the ext4 root working, and the CM3217 auto-probing.  It was built from
`local/kernel-tree` (7.3.3) + `kernel/winchester-7.3.3.config`; the patch is
`kernel/patches/0001-playbook-winchester-7.3.3.patch`.

**The previous known-good image is `0xFC32F008` on 6.15.11**
(`local/images/kernel-0xFC32F008-cm3217.img`, session 29: the session-28 feature
set + `&mmc5` for the WL1283 + the WLAN enable hog + the FREF/TWL WKUP pinctrl
+ the `PBD:`/`PBGPIO:` dumps + the CM3217) with the region-1 root
`local/images/rootfs-region1.ext4` (sha256 `0faeadff…`, 16 modules).
Session 29's intermediate images were `0x74FA74A3` (mmc5 only), `0xA7D3BC13`
(+enable/IRQ wiring), `0x0005424F` (+dump), `0x4949969A` (3.3 V, reverted) and
`0x224A189E` (FREF/TWL pinctrl); all superseded.
Session 30's intermediate 7.3.3 images were `0x83E1A570` (first 7.3.3 boot,
DTS without the CM3217 node) and one rootfs-only flash; both superseded.
**`0x0D1DA0D3` remains the clean pre-userland fallback.**  Session 19's images
(`0x87FD6EED`, `0x9CE309CF`, `0xFCCE507A`, `0x65599D90`, `0xC462AE22`,
`0x771355C0`, `0x94640F82`, `0x853C5323`, `0x96FC5CA9`) are RPMB/monitor
diagnostics; the last, `0x96FC5CA9`, is saved as
`local/images/kernel-0x96FC5CA9-pbmon12.img`, and the earlier ones were
overwritten in `boot/chainloader/kernel.img` (rebuild from the source + patch).
Do not boot `0xFCCE507A` (auto selftest).  None of the session-19 images is a
"last known good" for normal use.

**`0x0D1DA0D3`** — `local/images/kernel-0x0D1DA0D3-noirqerr.img` (session 18).
The `0xFB3A9F5D` userspace (region-1 root mount, `pbrpmb`) with the boot-log
fixes: `pb_probe` gates the DSI/bridge read probes (default off, so **0 DSI CIO
errors**), `pb_reg` is a driver-group attribute (no duplicate/WARN/taint), and
the DSS clock mismatch WARN is fixed with the real 96 MHz rate recorded.
Verified: `boot-20261030-084331.log` has 0 CIO errors, 0 duplicate, 0
Tainted/WARNING, `fck 96000000`, fbcon up, region-1 root mounted (report 142).
**This is the image to build from.**

**`0xFB3A9F5D`** — `local/images/kernel-0xFB3A9F5D-rootfs.img` (session 18).
The `0xFC77CD47` kernel/DTB plus an initramfs whose `/init` loop-mounts the
region-1 ext4 root read-only at raw `0x29000000`, runs `/rootfs/init`, and a
console `rootfs` command; 11 166 136 bytes.  Verified on the bench: ext4 mounted
read-only without a journal, `PB-ROOTFS: /init is running from the region-1 ext4
image (Linux 6.15.11)`, `blk sumb 0x29000000 33554432` = `c2e78e1f09b50208`
(host FNV), boot log `local/logs/boot-20261030-063824.log`.  **This is the image
to build from for the region-1 root.**  Its root is
`local/images/rootfs-region1.ext4` (32 MiB, sha256 `0b87c29f…`, no journal);
rebuild it with `tools/build_rootfs.py` and write it with
`tools/pre_os_ifs_flash.py --payload … --dest-raw 0x29000000` (report 140).

**`0xFC77CD47`** — `local/images/kernel-0xFC77CD47-qnx6read.img` (session 17,
end).  The `0xEB617C60` kernel plus `CONFIG_QNX6FS_FS=y` and the console's
`qnx6` command; 11 164 248 bytes.  Verified on the bench: mounted hd3 read-only
at the corrected offset and exposed the reseed (report 138).  Note the image's
`qnx6` default is still the old `0x48F00000`, so mount with `qnx6 49000000`; the
source default is fixed for the next build.

**`0xEB617C60`** — `local/images/kernel-0xEB617C60-mmcwrite.img` (session 17).
The `0xC07AB9FA` kernel/DTB plus the console's `sink` and `blkwr` commands and
the MMC trace behind `/sys/module/omap_hsmmc/parameters/trace` (default off);
11 159 480 bytes.  Verified on the bench: byte-exact O_DIRECT write read-back in
region 1, and the request shape / throughput in report 136.

**`0xC07AB9FA`** — `local/images/kernel-0xC07AB9FA-emmcproof.img` (session 16).
The `0x8C146805` kernel and DTB plus the console's read-only `blk`/`grep`
commands and the corrected banner text; 11 152 064 bytes.  Verified on the bench:
byte-exact eMMC read-back and a green panel.

**`0x8C146805`** — `local/images/kernel-0x8C146805-portable.img`.  **The first
image with a correct display, built from the portable (moved) workspace.**  It
carries everything: the bridge delivery fix (VC0/HS null packet), the DSI block
matched to the reference, `PPI_TX_RX_TA = 0x00040006` (reliable bridge reads),
the corrected LVDS porches (`VP_HTIM1 = 0x00780001`, `VP_HTIM2 = 0x00760400`),
the **Hitachi TCON table sent by `/init` at bring-up**, the **DSS
functional/core clock raised from 48 to 96 MHz**, the reference's
`VDAC`/`VANA` rails, pads `0x078`/`0x07A`, the `pb_reg` hook with `t`/`u`/`d`/`v`,
PID 1 without the 180 s auto-reboot, and `CONFIG_OMAP2_DSS_DEBUGFS`. <!-- audit-ok: image description, historical -->
Verified on the bench: solid clean magenta, and `pb dss: … -> 96000000`.

`0x068C867F` is the *same source* built before `CONFIG_INITRAMFS_SOURCE` became
repo-relative; the only difference is the config string embedded by
`CONFIG_IKCONFIG`, which changes the CRC (and the image size by 8 bytes).  It is
the image that first showed a correct display.

Image CRC convention: `zlib.crc32(image[0:-4])`, stored in the container's last
word by `tools/build_kernel_image.py`.  A rebuild that prints the same CRC as
the previous one has almost certainly **failed to link** — check the build
output (trap 39).

**Do not reuse:** `0x5E40C5C1` (two lanes + sync-pulse video mode: no display at
all), `0xB9A1BC4F` (two lanes), `0x3B04298E` (LM3532 without VAUX3 — it wedges
the I²C bus and resets the unit).


# History

Everything below this divider records what was true earlier.  It is kept for the
evidence and the trail, **not** as current state.

## Session recaps (20–23)

**Session 23 (documentation and publication; no bench).**  The docs audit in
report 167 was executed and the canonical set corrected; the public GitHub
snapshot was built and pushed (`REPO-MANAGEMENT.md`); the earlier-phase document
tree and `SECURITY.md` were deleted; the per-doc session stamps were dropped.
The IFS writer (`tools/ifs_build.py`) was not started.  No USB/device access;
the unit state above is unchanged from the last measurement.

**Session 20 snapshot and the incident (2026-10-31).**  Session 20 performed the
first Linux RPMB write (a captured genuine `BOOTCTR_FCTRY = 0x32` block, with a
verified frame MAC; the device accepted it), and the spare stopped booting and
no longer enumerated on either Linux or Windows.  Report **149**.  The red
**1-2-2** blink is error code **`0x5B`** ("NV-record / RPMB subsystem unusable"),
emitted bit-serially to a FAN5702 LED driver; the SoC does **not** reset and the
loader never brings up a usable USB device (report 153).  The chain is written
down stage by stage in `docs/project/BOOT-CHAIN.md`.

**Session 21 (read-only, report 155).**  The surviving reference (`0x50175127`)
was re-read per `BOOT-CHAIN.md` §5 and every value matched: `BOOTCTR_FCTRY`
**absent**; IFS sha256 **`75be24e8…`** over exactly `0x2BFE10` bytes; `os_type`
**4** at media `0x100100`; CRC **`0x8D46FB4A`**; `end-8` **`0xD7C82D1F`**;
NVRAM `0x2040` **absent** (the loader substitutes `2`), `0x2801` **A=0/B=10**.
The vendor `PB-4869-root.0.3.ifs` and `.0.0.mbr` in
`$BB10MT/` were **byte-identical** to the live IFS/MBR.  **No
writes were performed.**

**Session 21 recapture (report 156).**  A read-only `cat
/dev/rpmb/bgroupcrt_dat` produced a **same-boot pair** for block `0x3B`: P at
page `0xbf0e7000+0x700`, C at frame `0xbfb8e000+0xE4`.  **Both MACs verify** with
the reference's own CID seed and frame key — the block HMAC over the logical
view, the frame MAC over the wire view with a big-endian tail — so the **`0x2E`
oracle is answered**.  The `0x2F` unseal still does **not** match standard
AES/DES with the visible keys (36 162 AES trials).  Files in
`docs/reports/data/session21-capture/`.

**Session 21 trustzone attempt (report 157).**  The proposed
`trustzone-omap4` raw SMC pass-through (devctl **`0xC0280501`**) was tested.  The
resmgr starts and standard devctls work, but the `0x5001` pass-through
**segfaults in libc** (`libc+0x91f8`) on a clean boot; the stock binary, a
bypass patch and a `msg_max_size` patch all fail.  The boot-time `random`
driver's devctl crashes it too.  **The trustzone shortcut is unavailable; the
arm gate remains.**  Tool kept: `tools/qnx-tzsmc.c`.

**Session 21 armed-state measurement (report 160) — superseded for region 0.**
Session 21 found the reference **record-armed but carrying the stock `os_type` 4
image**; on 2026-11-01
the operator **flashed the sealed `os_type` 6 IFS**, so the unit is now **armed
AND sealed**.  The pre-flash facts, for the record: `BOOTCTR_FCTRY` present,
size 4, **`32 00 00 00`** — observed on 2026-11-01 as `50 → 49 → 47 → 49 → 50`.
The falls came from boots into the IFS (operator: reached the splash screen,
then powered off) — not from loader/`info` sessions, which do not consume it.
The rises are the OS top-up.  The **pre-flash** region-0 IFS was sha256
**`75be24e8…`** over exactly `0x2BFE10`, `os_type` **4**, CRC **`0x8D46FB4A`**,
magic `0xC3D0E193`, model `0x06001A06`, `end-8` `0xD7C82D1F` — i.e. **not
CRC-sealed**, which is why it could not boot on the factory path.

**CFP corroboration (report 161, raw dumps in `docs/reports/data/cfp-2026-11-01/`).**
RIM's own tool, run by the operator from Windows, prints the same state from the
loader side: `Boot Mode: Factory (Remaining boot count: 50)`, `Boot OS Count
383,0,0 (Region0,Region1,Max)` / `3,0,0 (Version,Requested Region,Actual Region)`,
`Security: Enabled`, `External MCT/HWV: Enabled`, and **`OS Version: 2.0.0.4869
DEV` in region 0**.  CFP also shows sectors 5-260 of the user area are
**permanently write protected** (MCT/MFG/bootrom), and `ENH_SIZE_MULT = 8`
against `MAX_ENH_SIZE_MULT = 0x72E` — the `hd3` headroom.  CFP is the only
correct `info` for this unit; `bb10mt info` is mostly wrong (operator).

**Static RE of the tooling (reports 162-164, three subagent tracks).**  CFP's
eight unidentified `info` reads are all resolved and confirmed against LDR_01's
dispatcher (`0x8011737C`): `0xBD/0xBE` HW override, `0xBF/0xD9` DRAM, `0xE1/0xC8`
installer metrics, `0xB2/0xC8` DSP metrics (**a stub — always zeros**),
`0xD8/0xC8` OS metrics, `0xE9/0xFB` NVRAM `0x2074`, `0xDB/0xCB` vendor ID,
`0xB5/0xD3` CSD/ExtCSD.  **`RESETQNXOSREGION` is loader op `0xE8 {u32 4}` =
delete NVRAM record `0x2074`** — the same 24-byte record flash `COMPLETE` writes
and `0xE9` reads, so the Windows-only recovery now has an in-tree equivalent
(`tools/bbusb.py reset-osregion`, dry run by default; verify by read-back
because the device returns `0x2E` on both paths).  `0x39` is **not** an MCT
partition type (it is the CREAD opcode), which closes the bb10mt path-2
question.  **One tool now**: `tools/bbusb.py` with subcommands `info`, `flash`,
`reset-osregion`, `boot-mode`, `reset-loader` and `pack`/`unpack`/`split`/`parse`;
offline tests in `tools/tests/test_offline.py` (87 checks, stub device, no USB).

**Session 20's reports** are **147** (the monitor's address view is **identity**
and its reachable DRAM excludes `0xBF040000`: the `0xFF05` refusal was a garbage
command page, not a caller rejection) and **148** (the monitor now serves the
whole seal ABI — all four services return 0 — but the `0x2F` transform does not
reproduce the device's block-0x43 pair with any key/framing/ABI variant tried,
including 512 blocks × 6 framings × 5 keys and 10 560 offline AES combinations).

**Session 19's reports** (the key/seal baseline) are **143** (the RPMB frame key
is **pinned** — read from the live `rpmb-omap4` page with metadata + a physical
read after a `/proc/pid/as` read reset the unit; the block key is `seed[0:16]`)
and **144** (**the 224-byte RPMB record block is encrypted on media by the secure
monitor** — the unseal is `smc` service `0x2F`, and a plaintext block patch is
invalid, which blocks the Linux top-up as written in report 141).

**Session 18's reports** are **139** (a region-1 write was misrouted into region
0 because the loader uses the region-relative V1 `qcfp` record; the sealed IFS
and the RCFS head were restored and verified), **140** (**a Linux root is in
media region 1**: 32 MiB ext4 at raw `0x29000000`, written through the pre-OS
`0xF7` loop, read back byte-exactly, mounted read-only from `/init`, and its
`/init` ran), **141** (**the Linux RPMB key material is normal-world and the read
path works** — its "top-up is feasible" verdict is now qualified by 144), and
**142** (**the boot log is clean**: the DSI CIO errors and the DSS clock warning
are fixed).

**Session 17's reports** are **136** — the Linux eMMC **write path is healthy**
(256 KiB `CMD25`s at 5.5–7.0 MB/s with tracing off); the old 17–32 KB/s was the
writer's tiny buffered writes plus per-request `printk` to the **fbcon** console,
and the ACM console link itself is only ~134 KB/s and drops bytes when blasted
(trap 49 replaced) — **137** (superseded on its causal claim) — and **138**: **a
smaller hd3 filesystem is reformatted and reseeded at boot**; the FS-level shrink
is dead and the partition must change (MCT).

**Session 16's reports** remain **134** (eMMC reads byte-exact under the DSS
clock regime; the MCT/loader block numbers are not raw offsets) and **135** (the
hd3 shrink was attempted, made the unit boot as new, and was reverted; the UFS
was restored with `bb10mt`).

## The display milestone is met

**The panel works.**  On `0x8C146805` it shows solid white, solid red and the
kernel console as legible text, stable, with no bands or noise (operator,
report 133 §4).

Three defects had to be fixed, each necessary, each found by comparing against
the reference rather than by reasoning about it:

1. **Bridge delivery** (session 14): the DSI HS clock was never started.  Fixed
   with the reference's VC0/HS null packet (report 131).
2. **Bridge video configuration + panel TCON** (session 15): our `VP_HTIM1/2`
   had the LVDS porches in the reserved top byte (HBP = HFP = 0), and the
   Hitachi TCON table was only ever sent by hand.  Fixed porches
   (`0x00780001`/`0x00760400`) plus the table sent at bring-up (reports 132,
   133).
3. **The DISPC core clock** (session 15): the DSS functional clock was left at
   48 MHz by the boot chain while the pixel clock is 50.4 MHz.  Raised to 96 MHz
   in `dss_probe()`, matching the reference's 100.8 MHz regime (report 133).

Two things that misled earlier sessions should not be reused: `LANESTATUS0` and
`SYSSTAT` read 0 on a **working** display (report 132 §4), and the session-13
"partial live image" was never ours (report 129 §5).

## Session-18 blocker text (kept for the trail)

**The region-1 root path works and the boot log is clean; the remaining blockers
are the Linux RPMB top-up and a real userland.  `hd3` can then be repurposed
without an MCT edit.**

1. **Solved: bulk data and a bootable root in region 1.**  A 32 MiB ext4 root
   reached region 1 through the pre-OS `0xF7` loop (2055 frames), read back
   byte-exactly on the media and from Linux, mounted **read-only** through a
   loop, and its `/init` ran (report 140).  The eMMC write path itself was
   already known healthy (256 KiB `CMD25`s at 5.5–7.0 MB/s, report 136); the
   missing pieces were a transport and a root, and both now exist.  The loader
   container detail that bit us — the region-relative **V1 `qcfp`** record — is
   trap 55 / report 139.  From Linux the eMMC is accessed read-only by
   `blk`/`rootfs` today; **writable eMMC for our own data is now allowed**
   (`DECISIONS.md` §18).
2. **The ACM console is not a bulk transport.**  It drains at ~134 KB/s and
   **drops bytes** when the host blasts (16 MiB lost ~768 KiB; a 1 MiB blast
   never completed), so `recv` cannot carry a rootfs image and its old transfer
   did not read back correctly.  Bulk images must go through the pre-OS `0xF7`
   loop or QNX/`bb10mt`; a faster userspace transport (RNDIS/ECM, USB mass
   storage) is the real fix for the nura direction.  (Report 136 §3.3/§3.4.)
3. **The hd3 shrink is not an FS-level operation** (report 138; supersedes the
   `pps`-race reading of report 137 and report 135 §2).  A 1 GiB QNX6 FS built
   from the **UFS factory tree** and written to hd3 booted to setup; the
   read-only inspection showed the boot had **reformatted hd3 to 58 GB and
   reseeded it from `/base`** (`num_blocks` 15,273,980, inodes 238,656,
   `/.rootfs.os.version` = 2.0.0.4869, `var/pps` without `system@`).  So
   `rootfs.sh`'s format+seed path ran: the smaller FS was not accepted as the
   seeded R/W root (QNX can mount a smaller FS — the rejection is in the
   boot/root-selection path, not `fs-qnx6`).  The base seed is unprovisioned,
   hence setup.  **A smaller hd3 root needs an MCT/partition change
   (operator-only); do not retry an FS-only shrink.**

---

## Session 45 snapshot (superseded by the session-46 working audio)

Region 0 `0x58F85337` (kernel #40), region 1 `6d92428e…`.  E5 solved the audio
transport: McBSP2 the bit/frame provider, codec AIF1 slave, FLL1 from our
BCLK, 48 096 frames/s; the codec still decoded nothing.  The data ball was
believed to be `abe_mcbsp1_dx` (E6) and the ABE question was open; the
proposed next test was the corrected two-engine build with `mcbsp1`.  Full
detail: report 212 and `docs/sessions/session-45.md`.

## Session 46, the ABE feasibility state (superseded by the working audio)

The ABE serial port is a firmware data path; the McBSP clocks are CM1_ABE/McBSP
hardware that mainline drives; the reference's playback port is a
codec-master slave; the ABE bring-up was cancelled (report 213, DECISIONS
§58).  The next test was the corrected two-engine build with
`mcbsp1_pins` `clkx`/`fsx` = `0x0100`.  The bench then found the codec is on
**McBSP3** and the two-link design works in stereo: image `0xF8BADFF3`
(kernel #42), rootfs `c0719d28…`; report 214 and
`docs/sessions/session-46.md` are current.

## Session 46 final snapshot (superseded by the session-47 speaker path)

Region 0 `0xF8BADFF3` (kernel `7.3.3` #42, `0x93993C` B; the McBSP3 two-link
card), region 1 `c0719d28…` (27 modules).  Audio was working **on headphones
only**: the WM8994's AIF1 on McBSP3, the card two ASoC links (`mcbsp2 +
wm8994-aif1` clocks, `mcbsp3 + wm8994-aif2` data), the `XPHASE` guard fixing
the right channel, `XCR2 = 0x8041`, the ABE not needed.  The speaker path was
the one open experiment (the codec's speaker controls read routed; the guess
was a board-level `spk`/`hp` gate).  Patch 54 files / 8,440 lines, sha256
`fd2774fb…`.  That guess was wrong in detail — see report 215, DECISIONS §60,
`docs/sessions/session-47.md`.

## Session 47 final snapshot (superseded by the session-48 work)

Region 0 `0xAD85DF0F` (kernel `7.3.3` #44, `0x939D3C` B — the speaker path:
line outputs, `spk`/`boost` GPIOs, `disp-en-12-hog` removed), region 1
`0342ab06…` (27 modules).  **Audio was complete on headphones AND speakers**,
and the session-45 `pcm:`/`live N:` diagnostics were still in the tree; retiring
them was the next, small task.  The WL1283 was reopened under the
reference-first rule (DECISIONS §61).  Patch 54 files / 8,584 lines, sha256
`93a7a8ce…` — but that export was **missing `sound/soc/ti/omap-mcbsp-priv.h`**
and was therefore not buildable from pristine: see trap 211 and
`docs/sessions/session-48.md`.

## 2026-11-14 — session 48 snapshot (RNDIS/dropbear and the audio re-verification)

Moved from `project/STATE.md` at the session-50 wrap-up.  Current state is in
`project/STATE.md`; this is the superseded snapshot.

**The unit has an ssh shell over USB.**  The gadget now carries an **RNDIS**
network function alongside the CDC-ACM console, `usb0` comes up at
`169.254.0.1/16` from the region-1 `rcS`, and **dropbear** (key-only, static
ARM, 968 KB stripped) listens there: `tools/pbssh.sh 'cmd'` runs a command and
`tools/pbssh.sh` with no arguments gives an interactive `root@playbook:~#`.
Measured **2.3 MB/s** host→device, against the ACM
link's 134 KB/s that drops bytes under load (trap 51) — this is the difference
between a debug channel and a usable one.  The ACM console is unchanged and
still bound, so it remains the fallback.  DECISIONS §62.

* **RNDIS, not CDC-ECM**, because Windows has an in-box RNDIS driver and no
  in-box ECM class driver, and because **the reference firmware itself
  presents RNDIS** (`0fca:8012`, "RIM Network Device") — the path this
  project's TabletOS bench has used since session 20.
* **The host side needed one change**: the composite gadget's network
  interface is `enp8s0f3u1i2`, not the `enp8s0f3u1` the `pb-rndis`
  NetworkManager profile was pinned to; rebinding it (`nmcli connection modify
  pb-rndis connection.interface-name enp8s0f3u1i2`) brought the link up with
  the address it already had.
* **`tools/pbssh.sh` now serves both OSes.**  `PB_LINK=usb` (the default when
  nothing answers on the door's qconn 9090) omits the legacy
  algorithm options that the 2014 QNX sshd needs and dropbear does not.
  `PB_LINK=door` keeps the old behaviour.

**Also this session: the audio diagnostics were retired** — the machine
driver's `pcm:` DMA-ring readback and `omap-mcbsp`'s `live N:` dump are out of
the tree — and **the kernel patch gained a file every export since session 41
had missed**: `sound/soc/ti/omap-mcbsp-priv.h` declares the
`active_rate`/`active_width` fields `omap-mcbsp.c` reads, so the patch could
not compile from pristine.  The export is **56 files / 8 583 lines**, sha256
`455b45d8…`, verified 0 rejects / 56/56 byte-identical (session-49 export, trap
211).

**Re-verified after both changes (operator, DAC1 volume 40, tones a few
seconds each):**

* **Speakers** — `repair: jack out (speaker)` → `done, FLL1 locked`; both PCMs
  `RUNNING`; `XCR2 = 0x8041`; `spk` out **lo** and `boost` out **hi** during
  the stream, `spk` back **hi** after; the data link wrote its full byte count.
* **Headphones** (jack in) — `repair: jack in (headphone)` → `done, FLL1 locked`;
  both PCMs `RUNNING`; **`spk` stays high** (amp off), the correct state for
  the headphone route; the data link wrote its full 770 048 bytes; the
  operator heard the tone **in both ears**.
* **The audio path is unchanged** — session 46's two ASoC links (`mcbsp2 +
  wm8994-aif1` clocks, `mcbsp3 + wm8994-aif2` data), the codec as the AIF1
  slave with FLL1 locked from our BCLK, the `omap-mcbsp` channel-layout guard
  keeping `XCR2 = 0x8041`, and no ABE (DECISIONS §58/§59).  The speaker route
  is session 47's (line outputs, `spk` active low, GPIO1_15 high).

**Bench (session 48, measured).** Unit on our Linux image **`0x12C8C320`**
(region 0, `0x939D24` B, kernel `7.3.3` **#45** — the RNDIS/dropbear
initramfs); region 1 = rootfs **`a4e76b18…`** (67,108,864 B, 27 modules,
dropbear + host keys + `authorized_keys`).  `0fca:8010`, console `pb> ` on
`ttyACM0`, and **ssh on `169.254.0.1` over `enp8s0f3u1i2`**.  `BOOTCTR_FCTRY`
read **0x28** at the last boot (`0x28 >= threshold 0x1e, no write`).  The oracle is
not on media; flash `local/work/ifs-shim-sealed.ifs` at `0x825` to boot it.  To
stock TabletOS, flash **two components**: `local/work/ifs-shim-sealed.ifs` at
block `0x825` and `local/work/rcfs-1917.rcfs` at `0x8D5` — `wayback.signed`
will not boot this armed unit (its IFS is `os_type` 4 and its RCFS has no root
hook; trap 226).

**The magic-`pkexec` rule still holds.**  A flash re-enumerates the ACM gadget
and the tty comes back `root:uucp 0660`; `tools/99-playbook-cdc-acm.rules`
makes it `0666` automatically, and `pkexec chmod 666 /dev/ttyACM0` remains the
documented manual path — wait for the operator rather than inventing a
workaround.

* **The kernel patch was re-exported (session 49)**: **56 files / 8 583 lines**,
  sha256 `455b45d8…`, 0 rejects / 56/56 byte-identical.  It adds the report-220
  board-DTS GPIO1 pad fix and `arch/arm/Kconfig.debug`, which the tree walk
  showed had been missing from **every** export since session 30 (trap 211 class:
  a byte-compare cannot see a file absent from both sides).
* **`DXR`/`DRR` are not readable data registers on this silicon** — they return
  constants (`0` / `0xc8318118`) regardless of traffic.  Report 205 §5l's
  "`DXR = 0` means empty" is withdrawn; `XBUFFSTAT` is the register that
  answers the question.
* **No boot regressions:** codec revision D, McBSP2/McBSP3, the two-link sound
  card, the touch, the display, the ACM gadget and the charger all come up on
  the final image.

## Session 53 snapshot (2026-11-15)

**Focus has moved: item 7a — a real root on hd3, then SGX540** (operator,
session 53).  Bluetooth was parked mid-way with its blocker located.

**THE WL1283's BT CORE WORKS — and loading its service pack makes `hci0`
register with mgmt for the first time.**  Driven over UART2 as H4 it answers
`HCI_Reset`, reports itself (`hci ver 6`, `lmp ver 6`, `mfr 0x002b` = TI, i.e.
Bluetooth 4.0) and **runs a complete BR/EDR inquiry that finds a nearby
device** (`f0:a3:b2:bb:d1:00`, class `0x011c00`), reproducibly.

* **The service pack loads and it is what unblocks the kernel (report 238).**
  `local/work/1917/base/lib/firmware/bluetooth/WL1283.bts` replays **315/315**
  commands over H4 and moves the LMP subversion `0x2b0f` → **`0x2b33`**, exactly
  what the file's own header declares (`Quattro … TI_P6_15.51`).  Measured with a
  negative control on the same attach: **without** the pack
  `MGMT_OP_READ_INDEX_LIST` returns **0 controllers**; **with** it, **1**, and
  `MGMT_OP_READ_INFO` then gives BD_ADDR `8e:e4:3c:22:61:00`.  Session 52's
  "`hci0` exists, use mgmt to power it" was unreachable — `hci0` was never in
  mgmt's index list.  It is now.
* **Why it was unreachable (report 238 §0, trap 249).**  `0x201c` is
  `HCI_LE_Read_Supported_States`, **not** a benign TI vendor op (report 237 §4 is
  wrong).  A bare ROM answers it **Command Disallowed `0x0c`** with only 5
  payload bytes where 9 are needed, so `hci_cc_func()` rejects it, the LE init
  stage aborts, `hci0` never opens, and mgmt reports zero controllers.  The pack
  fixes the **length** (11 → 12 bytes) and that is enough to register.
* **The remaining blocker is a stray `0x30` byte (trap 250).**  A temporary
  instrument in `h4_recv()` shows it in **6 of 6** runs: the last init reply
  arrives complete, then ~200 ms later a **single `0x30`** arrives and is
  (correctly) rejected as not-an-H4-type (`-EILSEQ`), leaving `SET_POWERED` at
  `0x05` (`-ETIMEDOUT`).  **Which side emits it is not yet known** — it never
  appears when the same sequence is driven from userspace, so a host-side origin
  is favoured.  Excluded by measurement: alignment/padding, chip idle-sleep,
  leftover bytes, UART line errors (`LSR = 0x60`), truncated long replies, and
  **hardware flow control** (an A/B on a clean boot registers the controller with
  `CRTSCTS` on *and* off — `hci_uart_set_flow_control()` is never called by H4).
* **LE is refused by the controller, but that does not prove the silicon cannot
  do it** (`0x0c` with a plausible payload, `Write_LE_Host_Support` = `0x11`, LE
  feature page all zeros).  The reference's own stack is **BR/EDR-only** (no LE
  opcodes, no LE Meta event, no SMP/ATT/GATT), which reflects the vendor never
  shipping an LE stack on this 2011 tablet — the chip itself reports **HCI 4.0 /
  LMP 4.0** with the LE-supported feature bit.  So: no enable sequence is known,
  and impossibility is **not** demonstrated.
* **The BT-firmware contradiction is settled** in favour of the reference's
  `WL1283.bts`: its header says `Compatibility: Quattro, 6.0.15 ROM`, while
  linux-firmware's `TIInit_*.bts` say `BL6450, WL1271/3 2.0 ROM` — a different,
  older family.  **The `wl128x-fw-4-sr/5-sr.bin` files are WLAN-core firmware**
  (`request_firmware()` in `wlcore/main.c`) and have nothing to do with BT — the
  BT core's firmware is the `.bts` pack.
* **Ship `l2cap`/`sco`/`rfcomm`/`hidp` before expecting HID.**  They are modules
  and none are in the region-1 rootfs yet (only `bluetooth`, `hci_uart`, `btbcm`
  and their crypto deps are).

**The next phase is scoped (report 239, ROADMAP item 7a).**  hd3 (62.86 GiB)
will hold a **flasher-restorable ext4 image** — the operator's decision, so a
broken root is recoverable from the bootrom.  The loader's allow-list already
includes MCT type `0x1C` and `bbusb.py` encodes the extent, so the existing flash
loop works.  Because `analyze_blocks()` skips `0xFF` runs and not zeros, a sparse
image's holes are **not** skipped, so image size is set by the transfer budget
(1 GiB = 1.59 % of hd3).  The userspace is **Nura** (postmarketOS renamed
2026-09-27) with **Catacomb** or **Sxmo-dwm**; the PlayBook is not a supported
device, so it needs a new port modelled on `device-samsung-espresso7` (OMAP4430,
TWL6030).  The structural difference is that the PlayBook's kernel must remain
the CRC-sealed chainloader image, not a `heimdall-bootimg`, so the Nura kernel
package never flashes — see report 239 §4.  **SGX540** has no mainline driver
(nothing binds `ti,omap4430-gpu`); the route is `pvrports`'
`linux-openpvrsgx` (`CONFIG_SGX_OMAP=m`) plus proprietary `sgx-ddk-um`, both
targeting the same SoC family.

**The WLAN still associates (session 52).**  The blocker was the missing
`ccm`/`ctr` crypto modules (`ieee80211_key_alloc()` needs a `ccm(aes)` AEAD;
without it the PTK install is `-ENOENT`, which wpa_supplicant reports as
`WRONG_KEY`).  `wpa_state=COMPLETED`, WPA2-PSK/CCMP on 5785 MHz at −41 dBm,
DHCP **192.168.0.212**.  A 5 GHz AP needs `iw reg set <CC>` (the world domain
marks 5735–5835 MHz `PASSIVE-SCAN`).  Wi-Fi is 1×1 HT20 (72 Mbit/s) — **do not
advertise HT40** (trap 247).  The USB RNDIS link now uses MUSB's DMA
(RX 6.3 / TX 4.1 MB/s raw, ssh 2.3).

**Bench (session 53, measured).**  Unit on our Linux image **`0xDD66D8C3`**
(`0x939E4C` B, kernel `7.3.3`; CRC recomputed and matching this session);
region 1 = `local/images/rootfs-region1-wl1283-bt.ext4` (**`49e318bf…`**,
**43 modules**).  `0fca:8010`, console `pb> `, **ssh on `169.254.0.1`**.
Kernel patch: **61 files / 8 762 lines**, sha256 `20556c5f…` (unchanged — no DTS
or driver edit; the one kernel instrument was reverted and proven byte-identical
to pristine).  `BOOTCTR_FCTRY` reads **`0x22`** (`dmesg | grep pbrpmb`), above
the `0x1e` threshold, so `/init` did not write; `0x23` at session start, one unit
spent by the single reboot.  No flash, no NVRAM/MCT/RPMB write; nothing added to
the UFS.  **No restore required.**

## Session 54 snapshot (2026-11-15, replaced by the session-55 state)

**The read-only hd3 + overlayfs root is implemented and built; the unit is
still on the old `0x060B25F2` image + the dirty hd3 — the flash has not run.**
The operator stopped before it.  The host has the new `0xE85217E5` region-0
image (`0x9662A4` B, sha256 `fbeb6df0…`), the edited hd3 image
(`blackberry-playbook-root-overlay.img`, sha256 `1f14915f…`) and the packed
both-halves container (`both-0xE85217E5-overlay.signed`, 635 961 936 B, sha256
`c3ed1f61…`; parse CRC `0x493FA440 OK`).

* **The initramfs** mounts hd3 read-only (`LO_FLAGS_READ_ONLY`, `MS_RDONLY` +
  `noload`) and overlays a 256 MiB tmpfs upper on `/newroot`; the
  `/dev`/`/proc`/`/sys` binds and the `lstat` hand-off are on the overlay.
  [report 242 §1]
* **The hd3 image edits:** the root `/etc/fstab` line removed, the `tty1` getty
  removed, the `ti-connectivity` WLAN firmware added, the 43 modules replaced;
  the kernel/module vermagic matches (`7.3.3 mod_unload modversions ARMv6
  p2v8`); `e2fsck -fn` exit 0.  [report 242 §3]
* **The container** packs the region 0 at `16,0` and the hd3 at `16640,0` (the
  loader block minus `0x815`).  [report 242 §4]
* **Media unchanged:** region 0 `0x060B25F2`; region 1 `49e318bf…` (the
  fallback, not booted); hd3 the dirty Nura root (the journal aborted); the
  pristine host hd3 `076bafcf…`.  `BOOTCTR_FCTRY` `0x1e` (the same boot; no
  reboot).  The unit is on the Nura read-only root; the ACM `0fca:8010`,
  `ttyACM0` 0666; **no sshd**; the `ttyGS0` shell was busy at wrap-up.
* **Next:** flash the container in one bootrom session
  (`bbusb.py flash --signed … --from-bootrom --password 0000 --apply`, then
  `pbcon.py 'reboot -f'`), boot the overlay root and check the DE/WLAN.  The
  flash is destructive but flasher-restorable; region 1 stays intact.  [report
  242 §5; HANDOFF]

## Previous state — 2026-11-25 (session 71)

**The hd3 rebake is done: the GPU result, the pitch fix, the ARMv7 modules and
the desktop permissions are now in the flasher-restorable image, which has been
flashed and validated.**  Report 272; DECISIONS §105; traps 356–359.  The
recorded session-70 delta was **incomplete in three ways**, each found by
reading the image instead of the notes:

* **The image's module set was ARMv6** (flat 44-module
  `/lib/modules/7.3.3/kernel/`, vermagic `ARMv6 p2v8`) while the kernel is
  ARMv7 SMP; a flash without replacing it would fail every `modprobe`
  (`pvrsrvkm`, WLAN, BT).  **Trap 356.**
* **The catacomb APK's `/etc/catacomb/initrc` is the wrong file.**
  `/etc/catacomb/initrc` is owned by `postmarketos-ui-catacomb`, and the APK
  carries the upstream default (`squeekboard`/`swayidle`, md5 `f829d28d…`), not
  the bench pvr variant (`00fdff84…`); `apk --upgrade` would file-conflict and
  clobber it.  **Trap 357.**
* **The session-70 permissions set was absent** from the image and the live
  root, so the bar could not change brightness or enable Wi-Fi and there was no
  swap.  **Trap 358** records the `udevadm trigger` `--action=add` bug.

**The image:** `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img`,
**sha256 `5d3eac8f…`**, 625,999,872 B, `e2fsck -fn` clean, UUID unchanged, no
`/etc/pb-grown`.  Base is the untouched `07555bde…`; the first (GPU-only) rebake
is kept as `…-20261125-preperm.img` (`9b656d36…`).  Delta, all verified in the
image: `catacomb 1.5.0-r10003` (+ DB/world pins), `epitaph 1.4.0-r10008`, the
inittab affinity line, the pitch shim + wrapper + `Exec=`, the live **842-module
ARMv7** tree, and the permissions (polkit rule `root:polkitd` 0640, backlight
udev rule, `/etc/deviceinfo` `lzo-rle`, `playbook` in `video`).

**How:** `tools/rebake_hd3.py` (called by `tools/rebake-hd3.sh`) applies the
delta **file by file** — loop mount as root, `debugfs` as a normal user — and
splices the package records from `local/work/rebake-ref/`.  It needs no host
`apk`, and it checks the initrc md5, versions, module vermagic, `modules.dep`
and the permissions before printing the hash.

**Flashed** at block `0x4915` (`COMPLETE`, 626,065,440 B, ~4 min).  **The
flasher then reset with `reboot -f` is enough** — a warm reset runs the
bootrom; no physical power cycle is needed.

* **First boot** grew the root to 62.5 G, then wedged the DSI at boot+37 s
  (`Failed to set dsi_if_enable to 0`, `NO PACKET_SENT`) after the eMMC
  `Card stuck being busy`; black panel, backlight on, compositor alive.  The
  likely trigger is the **power-button release binding**, which toggles DPMS
  (trap-353 class).  A `reboot -f` cleared it; **the second boot had 0 DSI
  errors** and was responsive.
* **Acceptance on the flashed image:** `apk list -I` shows r10003/r10008; the
  inittab line; initrc md5 `00fdff84…`; `pvrsrvkm`/`wlcore` loaded with
  vermagic `7.3.3 SMP … ARMv7 p2v8`; `nproc` 2 / PID 1 mask 3; the root at
  56.5 G; the panel `connected` with **0 DSI errors**; catacomb/epitaph/tabula
  map `pvr_dri` **and** `dbmfix.so`; the largest GEM object **2,457,600 B**;
  **8/8** re-rendering pvr clients clean at a flat **20.66 MiB** pinned.
  `BOOTCTR_FCTRY` `0x31 → 0x30 → 0x2f`.  **Trap 349 does not reproduce.**
* **Permissions measured after the flash, from the image alone:** the backlight
  node is `root:video 0664`, `playbook` writes brightness, `nmcli radio wifi
  off/on` succeeds, and `postmarketos-zram-swap` activates **1489 MB lzo-rle**.
  `gorm` launches and scans ≈10 APs, and the operator joined
  `TeleCentro-AW-5G` — `wlan0` has DHCP `192.168.0.231`, the gateway and
  `1.1.1.1` ping, and DNS resolves.  **The Wi-Fi icon is connection-state-driven,
  not radio-state-driven** (it does not change on a bare radio toggle, and it
  did change on association — trap 359; an earlier "refresh defect" reading is
  withdrawn).
* **The browser project is built (reports 273/274).**  The API gate passes
  statically (the fork's `WPEGestureController`/`WPEView` symbols match Kumo's
  bindings).  **WPE WebKit 2.54.3** from the fork (official WPE tarball + the six
  commits as patches; `-DPORT=WPE`, `ENABLE_WPE_PLATFORM=ON`, legacy libwpe and
  the built-in backends OFF because Kumo supplies its own `WPEDisplay`) is
  `wpewebkit-2.54.3-r1000.apk` (34 MB, sha256 `032e5121…`); **Kumo 1.10.0** is
  `kumo-1.10.0-r1000.apk` (2.6 MB, sha256 `b312ecfb…`).  Both are **installed on
  the live root** (`kumo --version` runs); the **GUI experiment is next
  session**.  They are **not in the flashed hd3 image** — the next rebake must
  include them.  The build fixes are traps 360–364.
* **Bench at the close:** region 0 trailer `1f 2d c8 d7 13 d6 47 35` = CRC
  **`0x3547D613`** (measured from `/dev/mmcblk1`); region 1 sha256
  **`20a5edd3…`** (64 MiB at `0x29000000`, measured); hd3 live ext4 (`/dev/loop0`
  magic `53 ef`), 56.5 G, the flashed image `5d3eac8f…`; `BOOTCTR_FCTRY`
  **`0x2f`**; `nproc` 2, PID 1 mask 3.  The 5 h boot had **1 transient DSI
  error** (t=1911 s, null packets sent after 1 poll — not the `NO_PACKET_SENT`
  wedge).  GEM: **84 objects, 166 MiB total, 25.6 MiB pinned**, largest 9.7 MB;
  the six 9.7 MB objects are mostly unpinned (at least four).  Reboot before the
  Kumo test.

## Previous state — 2026-11-26 (session 75)

**The event program was entered once and never again; the timer fired but
nothing consumed it; and the `1/1 passed` was the driver's own 2 s timeout.**
Superseded by session 76, which found *why* nothing consumed it (the interrupt
never reached the CPU: the OCP wrapper's gate) and fixed four defects around it.
The session-75 body below is kept because its measurements still stand.

**Measured, one firmware swap and one reboot.**  The session-74 kernel-CCB trace
could not tell "the event never reached `kick`" from "`kick` ran and found the
CCB empty", because every word it wrote read 0; so this session counted
**entries** — control-block words **0x3d** (`kick` entries) and **0x3e**
(empty-CCB exits), free words read through the existing `ctlblk` debugfs node
(no `/dev/mem`, trap 384).  Over a whole 2 s job window, sampling every 150 ms,
**all eight words 0x38-0x3f stayed 0**.  The kernel ring held the command the
whole time (`ccb wo 1 ro 0`) while the microkernel's own read of the same ring
was `0/0` (`UK_CCBLOG`), and **six back-to-back jobs cost six GPU resets**.  So
the doorbell never opened and `kick` never ran.
[report 278; `docs/captures/sgx540-ukernel-kick-counter-2026-11-26.txt`]

**The `1/1 passed` was never a completion.**  The two passing runs took
**2016806** and **2020499** µs against `job_timeout_ms = 2000`: the test's
syncobj is bound to **`drm_sched`'s** `s_fence->finished`, which
`pvrsgx_timedout_job()` finishes via `drm_sched_start(sched, 0)` with `errno = 0`
and no error bit, and `drm_syncobj_array_wait_timeout()` returns 0 as soon as
the fence is signalled without ever inspecting the error — so the 2 s expiry
prints `ok`.  The context is then marked `GUILTY`, which is why the next run on
it reads `0/1`.  **Do not read the uAPI suite's pass column as evidence about
the microkernel in this configuration** (trap 388).

**Two session-74 figures corrected.**  `consumed 2..5` measured nothing:
`pvrsgx_fw_start()` calls `pvrsgx_ccb_reset()`, which sets
`ccb_reset_seq := ccb_issued`, so an idle ring reports `consumed == issued` (the
idle boot read `issued 1 consumed 1`) — read `wo`/`ro`, not `consumed` (trap
389).  And the boot ran build **`ccb2`**, not `invfix`: the file on hd3 had been
swapped after that boot's module load, and the firmware is read only at module
load, so `dmesg | grep 'open microkernel'` is the only truth about what ran
(trap 390).

**The EDM timer fires, and nothing consumes it.**  A **dynamic** tick counter
(`UK_TICKLOG`, a 32-bit value split across free control-block words 0x2c/0x2d)
read **0 after twelve seconds idle** (trap 394 explains why the static `ctlblk`
word could never have shown this).  But the register itself is alive:
`EUR_CR_EVENT_TIMER` (0x0acc) reads **`0x010228fe`** with `ENABLE` b24 set, and
five samples 2 s apart all sit inside `0..0x04B000` — the counter runs and
reloads at ~1 kHz.  `EVENT_STATUS` b29 (TIMER) is **latched and never
acknowledged**, and IRQ 147 has never asserted.  So the event is being raised and
the event program is not being entered.  (The earlier "the period is 1000× too
long" reading was **wrong** — it compared a count against a rate; trap 395 is
retracted.)  [report 278 §8; captures
`sgx540-tick-counter-2026-11-26.txt`, `sgx540-dispatch-regs-2026-11-26.txt`]

**The one field that differed is now explained, and it kills a session-74
"correction".**  A per-bit write/read-back sweep (a debugfs node that writes
0x0a58) shows **every bit of `0x2204f00f` sticks except 14**, which returns 0
even when written alone — so `EUR_CR_EVENT_PDS_ENABLE_SW_EVENT_MASK` is **not
implemented in that register** on this silicon (it *is* in `EVENT_HOST_ENABLE`,
0x130 = `0x20004000`).  Therefore session 74's `SGX540_CR_EVENT_PDS_ENABLE_ALL
0x2204f00f` was a **no-op**: the driver's value behaves identically to the
SGX545's `0x2204b00f`.  The other three session-74 corrections stand.  [trap 397;
capture `sgx540-pds-enable-sweep-2026-11-26.txt`]

**So the dispatch picture is now: a PDS source (TIMER) enabled and firing, an
event (`EVENT_STATUS` b29) latched and never cleared, a host IRQ that has never
fired, and an event program never entered.**  The unexamined step between "a
source fires" and "the program is entered" is the PDS exec address itself —
`EVENT_PDS_EXEC` = `0x00804090`, which reads back as written but has never been
shown to point at code this core executes.

**Also settled: the init task really does run.**  Three independent proofs, none
of them the driver's own log line (with `edm_init=1` the *host* writes
`ui32InitStatus`, trap 396): `SC_VERSION` (control block 0x18) = `0x00010000`, a
microkernel-only store; `EVENT_HOST_ENABLE` b29 set (`0x20004000`), ORed in by
`init_set` after the timer write; and `BIF_FAULT 0` throughout.

**The next unit of work: the PDS exec address.**  Every register on the dispatch
side now reads back as written, and the one that did not stick is explained
(bit 14 is absent; trap 397).  What has never been examined is whether
`EVENT_PDS_EXEC` (`0x00804090`) — 22-bit field (b4-25, 64 MiB), `(addr − PDS_EXEC_BASE) >> 4` —
points at code this core will execute: `check_event_pds()` only compares it with
our own derivation.  Then the doorbell: `ccb_write()` writes
`EUR_CR_EVENT_KICK` (0xac8, `NOW` b0) and
`EVENT_KICKER` (0xac4, a **28-bit** address field at shift 4).  Both now read
back as written; `EVENT_KICK` (0xac8) is self-clearing, so a read of it proves
nothing.  The doorbell does **not** depend on the timer, so it is worth reading
in the same boot (a `GETMISCINFO` submit needs no client PD and no timer).
**Two cheaper explanations were checked statically and both are clean**, so do
not re-run them: the init kick using `EVENT_KICK2` while jobs use `EVENT_KICK`
is the vendor's own `MULTI_EVENT_KICK` shape (trap 392; the earlier "sufficient
cause" reading is withdrawn), and the event program's address matches
`srvinit`'s and sits 8 MiB inside `OTHER_PDS_EXEC`'s 22-bit field (trap 393).
All of it is read **from inside the driver** (trap 384), and the timer,
`EVENT_KICKER`, `EVENT_PDS_EXEC/DATA/INFO` already read back correctly — so it is
`EVENT_PDS_ENABLE`'s missing bit and the doorbell that remain.

**Measured on the unit (sessions 74-75).**  `powervr_sgx` binds `56000000.gpu`
and reports
`open microkernel invfix, interface 1.0, features 0x8`, `EDM init: event status
0xa0000000, BIF int 0x8000` (the trailing `timer` word is a free-running counter
and differs per boot), **`microkernel started`**; its
debugfs agrees — `firmware running: 1`, `hostctl init 0x1`, `uk-lockups 0`,
`BIF_INT_STAT 0x00008000` (`FLUSH_COMPLETE`, **no fault**), `BIF_FAULT 0`.
`card1`/`renderD129` = `powervr_sgx`; `card0`/`renderD128` stay `omapdrm`.
[report 277; `docs/captures/sgx540-ukernel-start-2026-11-26.txt`]

**Starting it needs `edm_init=1`.**  Without it the probe fails 20 ms after
`open microkernel …` (`BIF int 0xc002, fault 0x8779000`, `error -110`); with
`modprobe powervr_sgx edm_init=1` it completes.  That is the driver's documented
§9 single-context launch, now the boot default on hd3
(`/etc/modprobe.d/powervr-sgx-opts.conf`).

**Four SGX545 assumptions in the image were corrected** (session 74), each gated
on the per-core `SINGLE_CONTEXT` flag, with the SGX545 serial image kept
**byte-identical** (`83b5b0a7…`).  They are what made the driver accept and start
the image; **none of them made the EDM dispatch** (session 75):

| the image assumed | the SGX540 has |
|---|---|
| client PD in `BIF_DIR_LIST_BASE1` (0xc38), routed via `BIF_BANK0` (0xc78) | neither register exists; one list, `DIR_LIST_BASE0` 0xc84 |
| a HW context's `page_dir` word is a directory address | a **slot** into the driver's PD table at `kernel_code.base + 0xf000` |
| `features = SECURE`, no pdtable patch | `SINGLE_CONTEXT` set, `SECURE` clear, pdtable patch |
| `0x138` masks `0x27`/`0x4b` (SGX545's two groups) | **one** group, bits 0-4 → mask `0x1F` (the decisive fix) |

**Blockers in play, in order:**

1. **The EDM never dispatches after the init task, and the doorbell is why.**
   Measured in session 75, not inferred: `kick`-entry and empty-CCB counters both
   0 through a whole job window, `ccb wo 1 ro 0` on the kernel side against
   `0/0` on the microkernel side, six jobs → six resets.  The next step is
   `EUR_CR_EVENT_KICK` (0xac8) / `EVENT_KICKER` (0xac4, 28-bit) /
   `EVENT_PDS_ENABLE` (0x2204f00f) read back **from inside the driver**.  This
   gates everything; every register table below is downstream of it.
2. **`0xb14` is `EUR_CR_USE1_SERV_PIXEL`** — a USSE pixel service queue
   (COUNT/EMPTY), not the EDM task-progress register the image treats as its
   keep-alive.  Unfixed.  [DDK 1.8 `sgx540defs.h`]
3. **`sgx540_init_regs`** — not derivable statically; needs a capture from a
   working microkernel boot.
4. **The microkernel register tables** (0x618, 0x62c, 0x694, TA/3D kick …) are
   carried over from the SGX545 as **hypothesis**.
5. **`USE_CODE_BASE` presence on rev 120** — the *unit* is now settled as a K
   fact (shift 8, DM at 24); only "do the registers exist" is open, and it wants
   a write/read-back **inside the driver**.
6. **The DPM/TA/ISP/TSP/PBE/PDS state map** (fact sheet Gap 10).
7. Unchanged from earlier: the **hd3 rebake** must add `wpewebkit` + `kumo`;
   `pvr-dbmfix` needs packaging; the GEM-growth walk; the CPU supply/OPP items;
   the intermittent USB teardown (trap 337); the memory-throughput re-measure;
   and why the first modeset after a boot fails on some boots (trap 377).

**New bench constraint: `/dev/mem` no longer reaches the GPU.**  All windows
return `Errno 13` in the open-driver configuration while `CONFIG_STRICT_DEVMEM`
is off and `IO_STRICT_DEVMEM` is absent from the config; `/proc/iomem` shows
`56000000-56003fff : 56000000.gpu powervr_sgx`.  **The userspace register read
that opened this port is unavailable while the open driver owns the GPU** —
further register evidence must come from inside the driver.  [trap 384]

**A new K source, and a boundary.**  The operator supplied a GPL-2 DDK drop
("Android SGX DDK UM version 1.8", `PVRVERSION_BUILD 869593`, TI OMAP,
`/home/psyden/Pdrive/GFX_Linux_DDK-master`, *outside* the repo) whose
`eurasia/hwdefs/sgx540defs.h` is the **540-specific 3150-line header** our
vendored 1.17 drop lacks, plus the user-mode `srvinit` and the full errata
table.  It is **K** evidence and is summarised in
`docs/reference/sgx540-ddk18-facts.md`.  The same drop's microkernel
specification PDFs are marked **"Strictly Confidential"** and are therefore
**not** usable evidence.

**Bench at the close (session 75)**: Linux `7.3.3 #5 SMP` ARMv7 on hd3, region 0
**`0x02C1DDC2`** (`boot/chainloader/kernel.img`, 10,450,520 B, sha256
`70474c01…`; media trailer `1f2dc8d7 c2ddc102`; carries the corrected
microkernel, `image_crc32 0xc1eebfaf`), region 1 `20a5edd3…`;
`BOOTCTR_FCTRY` **`0x2f`**; root `/dev/loop0` ext4 rw 56.5 G; `nproc` 2, PID 1
affinity `0,1`; battery Full 4.130 V; panel 0 DSI errors; `wlan0`
`192.168.0.231/24` (a `10.195.132.240` lease seen mid-session was transient),
`usb0` `169.254.0.1/16`; SSH `PB_LINK=usb tools/pbssh.sh` works.  Desktop on `swrast`
(the closed DDK blocked by the operator's standing direction — this work is the
open driver).  **No flash this session**: the experiment was a firmware *file*
swap on hd3, reverted to `invfix` (md5 `12f12abb…`, proven with `md5sum`), with
the tested build kept beside it as `sgx540_ukernel.bin.kick1` (md5
`229b838c…`) and the previous as `.before-kick1`.  hd3's `powervr_sgx.ko` is
still the session-74 rebuilt module `2e138afc…`; `.bak` and the reverted
BRN-31620 build are beside it.  **`tools/pbscp.sh` cannot push to this root**
(no `scp`, no `sftp-server`) — use `cat FILE | tools/pbssh.sh 'cat > /path'`
(trap 391).

## Previous state — 2026-11-26 (session 76, superseded by the session-78 dispatch fix)

> Moved from STATE.md at the session-78 wrap-up.  Its "dispatch dead after
> the launch" conclusion was the state before `EVENT_PDS_INFO`'s USE_PIPELINE
> bit was fixed (report 281); the entry-count and register facts stand.

## Previous state — 2026-11-26 (session 76)

**The SGX's interrupt now reaches the CPU for the first time in the port's
history, and five more real defects were found and fixed with it — but no job
completes from the microkernel yet.**  Nothing is published upstream
(DECISIONS §110).

**And the session's own central figure was wrong: the entry counter it built was
reading a control-block word the microkernel itself clears.**  So the earlier
"the event program is entered once and never again" — session 75's result and
this session's first three conclusions — is **withdrawn**.  With a sound counter
the event program is fetched **twice** (`entry = 2`, `tick = 1`): one init pass
and one dispatch pass, and the dispatch pass is the timer's.  A PDS-task emit
from the USSE task end then measurably **executes and produces no re-fetch**
(traps 400/402/404).

**The vendor's own SGX540 microkernel — source *and* a prebuilt binary for this
exact part — was also found in the DDK 1.8 drop.**  Its event program is a **PDS
dispatcher over `ir0`/`ir1`** (a different bit map from the
`EUR_CR_EVENT_STATUS` this port polls) whose constants the host patches at load —
which our loader never does.  It is **reference material only**: the operator's
direction is that the open driver compiles its own microkernel (DECISIONS §115).
See `docs/captures/sgx540-vendor-ukernel-source-2026-11-26.txt`.

**The big one: the interrupt was never wired to the CPU.**  The SGX core's
request does not go to the GIC directly on OMAP4 — it enters the `ti,sysc`
target module's **`IRQSTATUS_2` (0xfe38)** and the wrapper forwards it only
while **`IRQENABLE_SET_2` (0xfe44) bit 0** is set.  The DDK's own OMAP4 platform
code enables exactly that pair and maps the **whole 64 KiB** window
(`SYS_OMAP4430_SGX_REGS_SIZE` 0xFFFF, `gpvOCPRegsLinAddr = gsSGXRegsCPUVAddr`);
on Linux it also defines `SGX_OCP_NO_INT_BYPASS`, so `THALIA_INT_BYPASS` is
**not** the path there.  Our driver mapped only **0x4000** (`PVRSGX_REGS_MIN`)
and never touched the wrapper, so `EVENT_STATUS` b31 (MASTER_INTERRUPT) could
sit set forever with irq 147 at **count 0**.  With the gate opened, irq 147 ran
**0 → 100000**.  Userspace cannot do this — a `/dev/mem` write to the wrapper is
an **external abort** (L4 firewall) — so it had to go in the driver.
[fact sheet, "Events and kicks"]

**The interrupt storm it exposed, and its cause in our own microkernel.**  With
the gate open, irq 147 climbed to exactly **100000** — the kernel's unhandled
interrupt limit — and the line was disabled.  Cause: the image's `init_set` ORed
**`EVENT_TIMER` (b29) into `EVENT_HOST_ENABLE`**, so every 1 kHz tick raised a
host interrupt.  But `EVENT_HOST_ENABLE` says *which sources interrupt the host*
— `srvinit` writes **SW_EVENT only** (`0x4000`) and the vendor ISR acks only
SW_EVENT — while **`EVENT_PDS_ENABLE` (0x0a58) is the dispatch mask** and
already carries TIMER (`0x2204b00f`).  The bits belong to different registers.
Removed; `EVENT_HOST_ENABLE` now reads `0x00004000` and no stuck b31.

**Three PDS defects, all in the launch program.**  (1) The single-context
`edm_init` branch assembled a **12-word** data segment into `PVRSGX_FW_PDS0`'s
**0x18-byte** slot, so the program needed words 0..13 while PDS1 — built after
it at **+0x20** — occupies words 8..21 and **overwrote its `DS1[0]` and its
`DOUTU`/`HALT`**.  It still started init because PDS1's `DOUTU` encodes the same
code base and offset, but the task ran with PDS1's inputs.  Now assembled with
`data = 4` so it fits (words 0-2 data, 4 `MOVS`, 5 `HALT`), verified byte-exact
through a new **`pds`** debugfs node.  (2) **`EVENT_PDS_DATA` (0x0a6c) is the
data segment's size in 16-byte units**; it said **3** = 48 bytes for that
24-byte slot.  Now **1**.  (3) **`EUR_CR_PDS` (0x0abc) was never written**;
its `DOUT_TIMEOUT_DISABLE` (b6) left the PDS data-store timeout armed.  Now
`0x40`, as `srvinit` writes it.

**`FIX_HW_BRN_30852`: the PDS must not auto-gate its clock.**  The SGX540's
**rev-120** errata block defines it, commented *"turns off PDS auto clock
gating"*.  `srvinit` writes `CLKGATECTL_PDS_CLKG_ON` where every other unit gets
`_AUTO`, and excludes the PDS bit from the gating poll mask.  The driver set
**every** unit to AUTO: `CLKGATECTL` read `0x000aa6aa` and `CLKGATESTATUS` bit 7
(PDS) read **set** — the PDS was parked.  Now a per-core quirk
(`PVRSGX_QUIRK_BRN_30852`); `CLKGATECTL` reads **`0x000a66aa`**.

**What is still broken, and it is now precisely located.**  With every
host-side input measured correct — `EVENT_PDS_ENABLE` carries TIMER,
`EVENT_PDS_EXEC` resolves **exactly** to the PDS0 buffer, `EUR_CR_PDS`
`DOUT_TIMEOUT_DISABLE` set, PDS clock forced ON, `EVENT_TIMER` cycling at 1 kHz —
the microkernel's dynamic tick counter reads **1** and never advances, and
`EVENT_STATUS` b29 stays latched.  **Clearing b29 through `EVENT_HOST_CLEAR`
does not revive it** (measured with a new `timer_edge` node).  So the fault is
**downstream of everything the host can configure**: the EDM does not re-fetch
the event program.  That is the same class as session 74's "a store at the top
of the event entry faults" — the microkernel task's *admission*, not the host's
setup.

**Measured this session: the event entry is fetched EXACTLY ONCE, and never
again.**  A new unconditional counter at the top of the `event` entry
(`UK_ENTRYLOG=1`, ctlblk word 0x1c, incremented before the `ui32InitStatus`
test) read **1** at uptime 44 s and **1** again at 140 s — 96 s idle, ~96 000
timer periods, no movement — while the tick counter stayed 1 and the
dispatch-pass `EVENT_STATUS` snapshot (word 0x39) stayed **0**.  That second
figure is decisive on its own: the snapshot store sits *after* the init test, so
it has never executed — there has never been a dispatch pass.  **So the program
is not being re-fetched at all**; the "re-dispatched but exits immediately"
candidate is dead, and `kick` counters 0 / `EVENT_STATUS` b29 latched are now
consequences rather than independent findings.  Static reading of the vendor for
contrast: their `EVENT_PDS_EXEC` is derived from the *init* program's PDS memory
(sgxinit.c:3638) and holds the 220-word **dispatcher** that re-enters via
`movs doutu, INPUT_GENERIC_DOUTU0/1/2`, whereas ours is a 4-word launch stub
emitted by the init program with a single `MOVS→DOUTU`.  Next experiment:
re-point that one DOUTU at a separately instrumented label to tell "the core
never fetches the PDS program" from "the stub's DOUTU cannot re-enter".
[capture `docs/captures/sgx540-entry-counter-2026-11-26.txt`]

**WITHDRAWN — see the correction below: the entry counter was on
`CLEANUP_DEFER_CT` (word 0x1c), which `init_set` clears, so every count in this
paragraph is meaningless.**  Kept only so the next session can see what was
believed and why.

**DECISIVE (as it seemed) — WITHDRAWN, the count was read off the wrong word:
"The counter, moved to the program's VERY FIRST instruction, still reads 1."**
`UK_ENTRYFIRST=1` places it after the ctlblk patch and *before* the
`phas`, the init dispatch and anything that can fail; after a reboot it read **1**
twice, 22 s apart.  So this is no longer an inference from where a store sits —
it is a count on the first instruction the program executes.  **It is
nevertheless void**: the counter was on word 0x1c, so the argument that followed
from it ("the program runs exactly once and does not re-run on its own", and
therefore "a PDS program must be re-emitted") is **withdrawn** — see the
correction below, and `entry = 2` on word 0x07.  Kept because the *shape* of the
mistake is instructive.  The re-emit hypothesis it produced was then tested
properly and answered negatively anyway (trap 402).  (`a.end()`'s `nop [end]`
is a real one-shot termination by construction — the open question is not the
stub's contents but whether anything re-emits it.)

**THE CORRECTION, and the corrected measurement.**  The counter constant was
written `0x07 * 4` and used as a **word index**, so it landed on word **0x1c** —
`CLEANUP_DEFER_CT`, which `init_set` clears and the cleanup path writes twice
more.  Caught by the re-emit build booting with the counter at **0** while
`SC_VERSION = 0x10000` proved init had run.  A scan of every ctlblk constant the
core reaches through `r17` then confirmed it: **0x07 is genuinely free, 0x1c is
not**.  With the counter on 0x07 (firmware `fix1`):

    entry(0x07) = **2**    tick(0x2c) = **1**    SC_VERSION = 0x10000

stable over 20 s, and unchanged across eight host kicks.  **So the event program IS fetched twice — one init pass and
one dispatch pass — and the timer path IS reached once.**  "Fetched exactly once,
never again, by any route" is **withdrawn**, along with the inference built on
it.  The hardware observations stand: eight host kicks move `resets` 8 → 16; a
host re-issue of `EVENT_KICK2` does not raise the count; `DMS_CTRL` was
unprogrammed and now matches the vendor.

**ANSWERED, negatively: one PDS-task emit from the USSE task end does NOT
re-fetch the event program.**  `rearm9` puts the vendor's emit on
`tmr_tick_end` — the one dispatch pass that actually runs — and excludes
`init_set`'s site with a per-call-site flag rather than a runtime test (a
runtime `ui32InitStatus` gate was my own bug: the host writes `INIT_COMPLETE`
~20 ms *after* the kick, so it can wrongly exclude the only pass there is).
Measured: the flag goes **1 → 0**, so **the emit executed**, and
`entry=2 tick=1` is unchanged, stable at 85 s.  Control: `fix1`, the same
instrument without `UK_REARM`, also reads `entry=2 tick=1` — same count, emit
the only difference.  So the emit is correctly encodable (byte-identical to the
vendor's), correctly gated, provably fires on the timer task's end, and produces
no re-fetch.  Confirmed on the way: **`init_set`'s task end must not emit** — it
faults the launch (`BIF int 0xe000 fault 0xfef4000`, probe -5, no `card1`).

**The re-emit: placed and gated correctly, and it cannot fire (superseded).**
With the three bugs fixed (operand patches were missing from the `end()` version;
the one-shot was consumed by `init_set`'s own end, which faults the launch —
`BIF int 0xe000 fault 0xfef4000`; and the init gate had the same word/byte unit
bug a third time, `SA_HOSTCTL * 4` reading word 4), the build boots cleanly and:
`entry=2 tick=1 SC_VERSION=0x10000 REARM flag(0x3f)=1 kick=0 empty=0`.  After
**eight host kicks** (`resets` moved, so they reached the core) *nothing* changed
and the flag stayed armed — **so no task end runs at all** in this configuration.
The one dispatch pass is the **timer's**, and `init_set`'s end is the only task
end that ever executes (correctly excluded by the gate).  **Therefore the
re-emit cannot be validated by submitting kicks, and it is not the next step: it
is the step after the first completing job.**  Get one job to complete, then the
armed flag is consumed and the re-emit becomes measurable.

**The re-emit work is at a clean, honest half-way point (superseded above).**  The task-end one-shot
emit now has the right shape and the EDM **starts cleanly** with it (`EDM init:
… BIF int 0x8000`, `microkernel started`, no fault), after two placement bugs
were fixed the hard way — firing inside the init task faulted the launch
(`BIF int 0xe000 fault 0xfef4000`, no `card1`), and a `self.no_rearm` suppression
did not apply where intended.  Measured with it: `entry = 1, tick = 0,
rearm_flag(0x3f) = 0` — read then as "the flag was consumed but the count went
*down* from the baseline's 2".  **Do not carry this forward:** `entry = 1` is
impossible for the corrected instrument (the word reads 2), and the "flag
consumed" reading is contradicted by the later, cleaner measurement on `fix1` —
**eight host kicks leave `rearm_flag` at 1**, i.e. no task end consumed it
(trap 404).  The honest state is: this build's numbers are unexplained and not
trustworthy.

**And nothing re-fetches it, by any route — measured, three ways (also on the
bad word; treat the counts as withdrawn, the `resets` movement and the host
re-arm result as sound).**  A host kick
does not (`resets 8 → 16`, entry still 1), re-issuing the *launch* kick from the
host does not (new `relaunch` debugfs node: 1 before, 1 after, `BIF_INT_STAT`
`FLUSH_COMPLETE`, no fault), and a timer tick cannot even reach a PDS emit placed
inside the entry (`emit1` build — the entry is only reached by the fetch that the
emit was meant to cause, a design error recorded in the capture).  So
`EVENT_KICK2` is a **launch-only** trigger.  **Two possibilities remain, both
PDS-side:** either a PDS program runs once and must be re-emitted by a PDS-level
`emitpds`, or it re-runs and our second fetch lands somewhere that is not the
entry.  Testable without a working emit: move the entry counter to the program's
**very first instruction** — if it climbs, the program does re-run and the fault
is where it re-enters.

**And a host kick does not re-fetch it either — measured, same boot — but the
evidence was overstated.**  As written: "the uAPI suite's eight submits moved
the driver's counters (`resets 8 → 16`, `issued 8 → 16`) so the kicks
**provably reached the core**, and the entry counter stayed 1."  **The middle
clause is withdrawn:** `issued` advances on `pvrsgx_ccb_send()`
(`pvrsgx_ccb.c:93`), host-side, before the doorbell, and `resets` is the
driver's own timer — neither proves the core received a kick.  (The `entry = 1`
is also the superseded reading; the same word reads 2.)  What actually stands:
the count does not move across those kicks, and a host **re-arm** does not move
it either (re-read at the wrap-up on the corrected node).  So **nothing tested
so far re-fetches the PDS event program after the launch** — but whether a kick
reaches the core is precisely what HANDOFF §0b says is still unknown.

*That was written as* "one explanation standing — the launch stub is a one-shot,
so once init has run there is nothing at that address for the core to fetch
again", with the next step "make the PDS program resident".  **Both are now
withdrawn:** the count is 2, not 1, so the program *is* fetched more than once
with no help from us, and a correctly-placed, provably-firing PDS-task emit
produced no additional fetch (trap 402).  So "make it resident" is not
established as the gap; the gap is that nothing yet shows a **kick** reaching
the core at all (HANDOFF §0b).

**`EUR_CR_DMS_CTRL` was never written — a real defect, now fixed, and not the
blocker.**  Added to the `status` dump: it read `0x00208200` (EDM 32 / vertex 32
/ pixel 32, the reset default) where the vendor writes `0x003f8200` — **EDM 63**,
because `FIX_HW_BRN_23632` is in the rev-120 errata and needs "at least 33 EDM
tasks".  Fixed per-core; it now reads the vendor's value.  **The entry counter did
not move** (read then as 1, the superseded figure), so the EDM task count does
not gate the fetch either.  And that is
now the summary of the host side: with `EVENT_PDS_ENABLE`, `EVENT_PDS_EXEC`,
`DATA`, `INFO`, `EUR_CR_PDS`, `CLKGATECTL`, `EVENT_HOST_ENABLE`, the OCP gate and
the DMS counts all confirmed good, the program is still never fetched.  **The
remaining gap is USSE-side task emission** — the vendor emits the PDS task with
`emitpds.tasks.taske` from the USE side, and our design never emits one.  So: do
not keep tuning host registers.  **The encoding IS available** — `sgx-asm`
accepts `emit.t2 r0, r2, r4 [f12 f13 imm=3138]` on stdin with `-b` (as
`ukernel/build.py` calls it) and produces `00800104 fb20b188`, byte-identical to
the vendor's own instruction; my earlier "the toolchain cannot encode it" was my
own wrong invocation, corrected in trap 402.  Next is emitting the PDS task from
our USSE entry.  [trap 401/402; capture
`sgx540-entry-counter-2026-11-26.txt`]

**What the vendor source says the missing piece is — and a prebuilt image that
has it.**  The DDK 1.8 drop ships the SGX540 microkernel as **source and as a
finished binary**, and `services4/srvinit/devices/sgx/eventhandler.pds.asm` is
the program `EVENT_PDS_EXEC` points at: a **PDS dispatcher** that reads the EDM
interrupt registers `ir0`/`ir1`, DOUTUs them into a host attribute block, and
`halt`s — it processes no commands itself.  Two consequences.  (1) The event
bits are **`EURASIA_PDS_IR0_EDM_EVENT_TIMER` = bit 1**, not `EUR_CR_EVENT_STATUS`
bit 29, which is what this port's hand-written entry polls; the vendor's USSE
`EventHandler` also reads `ui32PDSIn0/1` and never polls STATUS for the timer.
(2) Those PDS constants are **patched at load** (`sgxinit.c:2507-2510`,
`PDSUKERNEL_EVENTSSetINPUT_*`; the exact words are in the generated
`eventhandler_pds.h` — IR0 `[17]`, IR1 `[20]`, …), and **our loader patches only
`ctlblk` and `pdtable`**, doing no input routing at all.  The prebuilt vendor
image is `binary2_540_omap4430_android_{debug,release}/…/ukernel.bin` (22 192 B
`cfc577aa…` / 19 984 B `ff69e400…`) with `ukernel_labels.h`'s per-command entry
table (`EVENTHANDLER 0x50`, `TIMER 0x2AD0`, `GETMISCINFO 0xEE0`).  **It is
reference evidence, not a deployment target** (operator direction, session 76:
the open driver compiles its own microkernel — ours can be cleaner, and the
vendor's 2014 blob predates what modern Mesa needs; reading their source is
explicitly fine).  So the work remains ours: what the source adds is the *shape*
of the missing piece — the vendor's event path is a **PDS dispatcher over
`ir0`/`ir1`**, not a poll of `EUR_CR_EVENT_STATUS`.
Extract: `docs/captures/sgx540-vendor-ukernel-source-2026-11-26.txt`;
fact sheet "Events and kicks"; session note addendum 2.

**A misreading I caught before writing it down.**  `submit-null-job-many`
reported *"600 null jobs in 2160 ms"* and printed `ok`, which reads like
dispatch.  It is not: the CCB's `issued` counter moved by **1** across the whole
run and the boot logged **one** timeout for it.  The 600 submits are being
accounted host-side (the driver's noop counter advances on `pvrsgx_ccb_send`,
before anything reaches the microkernel).  **Do not read that test as a GPU
result** — the same trap-388 family as `1/1 passed`.

**Suite position, as recorded at the time: 25/50** subtests (was 0/1 before the
interrupt gate), with `submit-null-job-timeline` and `submit-all-or-nothing`
passing and `submit-null-job` passing **once per context** then failing —
*read then as* "a real dispatch that happens once, matching the tick counter
reading 1".  **Both halves of that are now withdrawn:** the tick was a
`CLEANUP_DEFER_CT` artefact, and the real count is 2.  Re-measure the suite,
do not cite 25/50.

**Bench at the close — SESSION 75, superseded by the session-76 block below;**
region 0 `0x02C1DDC2` (no flash), firmware
`sgx540_ukernel.bin` = **`tick2`** build (md5 `7b44b33a…`), module
`37a329a6…` (all five fixes + the `pds` and `timer_edge` nodes), `resets`
rising once per job, irq 147 delivering when the core raises it.  **Every
change this session was a module or firmware FILE on hd3**, reverted by copying
the `.before-*` copies back.

**Bench at the close (session 76) — read on the unit at the wrap-up, not carried
from an earlier note.**  Region 0 **`0x02C1DDC2`** (media trailer
`1f 2d c8 d7 c2 dd c1 02` at raw `0x8100000 + 10450520 − 8`; **no flash**), the
file `boot/chainloader/kernel.img` 10 450 520 B, sha256 `70474c01…`.  Region 1
**`20a5edd3…`** (64 MiB at raw `0x29000000`, unchanged).  hd3 = the session-71
rebake `5d3eac8f…`, live as `/dev/loop0 on / type ext4 (rw,relatime,nobarrier)`,
56.5 G, 733.6 M used at the close (**889.6 M** at the wrap-up re-read).
**The unit is on Linux, not TabletOS** — no restore is required.  Kernel
`7.3.3`, `Nura edge`.  `BOOTCTR_FCTRY` **`0x25`** at the close
(`dmesg | grep pbrpmb`: `0x25 >= threshold 0x1e, no write` — healthy; the Linux
`/init` tops it up below `0x1e`).  **Two more `reboot -f` followed in the
wrap-up re-read** (a module change), so it is `0x23` by arithmetic and
**unverified** — that boot's `topup` line had wrapped out of `dmesg`.
SSH: dropbear running, `usb0` **`169.254.0.1/16` UP**, `PB_LINK=usb
tools/pbssh.sh` works.  **`wlan0` is DOWN**
(the GPU resets knocked it over — see the caution in the session note).  Battery
Full.  Panel `bl_power` 0, `card0-LVDS-1` connected, **0 DSI errors**.
`card1`/`renderD129` = `powervr_sgx` (`open microkernel fix1`, `EDM init: event
status 0x20000000, BIF int 0x8000`, `microkernel started`, `BIF_FAULT 0`, no
"did not start"); `card0`/`renderD128` = `omapdrm`.

**Device-side files left deployed** (all on hd3, all reversible by `cp`):
`/lib/firmware/powervr_sgx/sgx540_ukernel.bin` = **`f468a71d…`** (`fix1`, the
*corrected* entry instrument, deliberately not the experimental re-emit), with
`…bin.tick2` = `7b44b33a…` (the durable instrumented image),
`…bin.before-hostirq` = `12f12abb…` (`invfix`, the pre-session durable) and the
session's variants `.emit1w`, `.entry1{,w,bak}`, `.first2w`, `.fix1w`,
`.rearm{1,2,5,6,8,9}w`, `.hostirq`, `.kick1`, `.tick1`, `.before-kick1`,
`.session73-raw`.
`/lib/modules/7.3.3/kernel/drivers/gpu/drm/powervr_sgx.ko` = **`94eaea61…`** (the
session's fixes + the `pds`/`timer_edge`/`relaunch` nodes + the DMS/OCP dump
lines; `94eaea61` is the **wrap-up re-read** build — the `relaunch` node's
`ctl[0x1c]` → `ctl[0x07]` index fix, deployed and verified on the unit), with
`.dumpregs-before-ocp` = `9a0ebbe3…` and the intermediates `.ocp`,
`.ocp2`, `.pdsnode`, `.pdsfit`, `.edge`, `.brn30852`, `.pdsstat`, `.pdsdata`,
`.before-dms`, `.dms`, `.dms2`, `.emit`, `.relaunch`, `.rel2`.
`/etc/catacomb/initrc` = **`56888215…`** (the gesture guard;
`initrc.pre-gesture0` is the previous).  Desktop llvmpipe:
`/usr/lib/xorg/modules/dri/swrast_dri.so` and `kms_swrast_dri.so` both
**`1db573b1…`**, `/usr/lib/libLLVM-13.so` **`d1b49590…`**; the softpipe backups
`.amber` are both `d8d69228…`.  `/tmp` also carries the session's one-off scripts
and `powervr_sgx_test` (on the ext4, so they survive a reboot — trap 354).

**Measured on the unit (sessions 74-76).**  `powervr_sgx` binds `56000000.gpu`
and reports `open microkernel <build>, interface 1.0, features 0x8`, `EDM init`,
`microkernel started`; its debugfs agrees — `firmware running: 1`,
`hostctl init 0x1`, `uk-lockups 0`, `BIF_INT_STAT 0x00008000`
(`FLUSH_COMPLETE`, **no fault**), `BIF_FAULT 0`.  `card1`/`renderD129` =
`powervr_sgx`; `card0`/`renderD128` stay `omapdrm`.  **Starting it needs
`edm_init=1`** (the driver's §9 single-context launch, a boot default on hd3).
## Previous state — 2026-11-24 (session 70)

**The GPU buffer waste is fixed and deployed, and trap 349 is closed.**  Two
findings, in order.  (1) The "second buffer fails" symptom was **omapdrm
scan-out capacity**, not a pvr or compositor defect: rendering is the SGX540's
job (`renderD129`) and scan-out is omapdrm's (`renderD128`), which streams
through a fixed **128 MiB TILER aperture** (`0x60000000`, `2^14 × 2^13`) and
pins each buffer into it; when the next does not fit, `tiler_reserve_1d()`
returns `-ENOMEM` → `could not remap: -12 (3)` → `dma_buf_map_attachment
failed: -12` → the client's `CreateImageShared: Failed to create buffer`.
(2) **The capacity was being wasted 8×** by a pitch-alignment bug: `libdbm`
describes a linear buffer as `width = 1, height = <total bytes>, bpp = 8`, and
`omap_gem_dumb_create()` calls `drm_mode_size_dumb(dev, args, SZ_8, 0)`, which
aligns the **pitch to 8 bytes** — a 1-byte row becomes an 8-byte pitch.
[reports 270, 271; trap 349; DECISIONS §104]

* **The fix is deployed on the live root**: `tools/bench/gpu/dbmfix.c`
  (an `LD_PRELOAD` wrapper on `ioctl` that re-expresses the bytes as
  `width=<bytes>, height=1`) installed as `/usr/local/lib/dbmfix.so`, enabled by
  `/usr/local/bin/catacomb-dbmfix`, with `catacomb.desktop` `Exec=` repointed
  (backup `catacomb.desktop.orig`).  No closed binary is modified — `libdbm`
  reaches the kernel through `drmIoctl`'s PLT.
* **Measured after the fix**: idle desktop pinned TILER **59.4 → 14.0 MiB**
  (4 h uptime) and **9.5 MiB** on a fresh boot; **every** GEM object **1.00×**
  (largest 2,457,600 B = one full frame, was 19,660,800); **8/8** re-rendering
  pvr clients clean with occupancy **flat at 20.7 MiB** (before: 3/5 failed,
  climbing 59.4 → 112.3 MiB); **panel operator-confirmed correct twice**.
  **Trap 349 no longer reproduces.**
* **The 10/10 threshold before the fix** (pinned 59.4 → clean, 112.3 → fail) and
  the phoc-vs-catacomb comparison (39.8 vs 59.4 MiB idle; both release client
  buffers 15–17 per run; both advertise `wl_drm.device("/dev/dri/renderD128")`,
  i.e. omapdrm) are in report 270 — they established the mechanism before the
  pitch bug explained the magnitude.
* **Retracted this session** (all four kept in the reports): `-12 (3)` means
  `TILFMT_PAGE`, **not** 32-bit tiling; the 8× is **not** slot rounding (linear
  buffers are reserved 1:1); "prefer LINEAR buffers" therefore fixes nothing
  (they are already linear); and "the DDK asks for height×8 rows" was the right
  answer to the wrong question — the height was **bytes**, not rows (killed by
  logging the ioctl arguments instead of inferring from the size).  Also
  retracted: "catacomb sends zero `wl_buffer.release`" (trap 351).
* **Bench at the close (fresh boot, re-measured)**: region 0 media trailer
  `1f 2d c8 d7 13 d6 47 35` = CRC **`0x3547D613`** (no write); region 1 sha256
  **`20a5edd3…`**; hd3 ext4 magic `0xEF53`, **15 273 984** × 4 KiB blocks, root
  `/dev/loop0` rw; `BOOTCTR_FCTRY` **`0x1e`**; `nproc` 2, PID 1 mask `3`, zero
  DSI errors, panel `connected`, backlight 255, battery Full 4.148 V.
  **No region-0, region-1 or hd3 image write; no patch change.**
* **Owed — the hd3 rebake, which must now also carry the pitch fix.**  The baked
  image is the session-59 state, so a reflash loses the session-69 GPU result
  *and* the shipped-behaviour buffer fix.  `tools/rebake-hd3.sh` applies the
  measured delta (catacomb r10003, epitaph r10008, the inittab affinity line)
  and takes `DBMFIX_SO=` to add the shim + wrapper + `.desktop` edit.  It is
  **verified by dry run and not yet run** (needs root for the loop mount).


## Previous state — 2026-11-24 (session 69)

**The GPU client path is fixed and validated on the panel.**  Session 68 made
Wayland clients *select* the SGX (the `wl_drm` shim); this session found and
fixed the two defects that stopped them from *presenting*, and the desktop now
runs with the clients on the SGX.

* **Defect 1 — catacomb bound imported dma-bufs as incomplete GLES2 NPOT
  textures.**  Smithay's `import_egl_image()` never set `GL_TEXTURE_WRAP_S/T`;
  the default `REPEAT` makes a non-power-of-two texture incomplete, and it
  samples opaque black with no GL error.  Client buffers are NPOT (1024x20,
  1024x585).  wlroots sets `CLAMP_TO_EDGE`, which is why phoc worked.  Fixed in
  `rootfs/catacomb/smithay-eglimage-clamp.patch`, catacomb **r10003**.  Measured
  A/B in `tools/bench/egl/pb-gbmsample.c`: no clamp → `first=(0,0,0,255) nz=0`;
  with clamp → `first=(0,255,0,255) nz=64/64`.  [report 269 §4g, trap 347,
  DECISIONS §102]
* **Defect 2 — epitaph hard-coded GL attribute/uniform indices.**  It passed
  `0/1/2` to `glVertexAttribPointer` and wrote its projection with
  `glUniform4f(0, …)`; the PowerVR linker assigns `a_Position=2, a_UV=1,
  a_Flags=0, u_Projection=1, u_Texture=2`, so the projection was never set
  (glyphs collapsed) and the write to location 0 hit the sampler
  (`GL_INVALID_OPERATION`).  A one-shot framebuffer histogram inside the client
  showed the whole bar as one colour `(24,24,24)`.  Fixed in
  `rootfs/epitaph/bind-attribs.patch`, epitaph **r10008**.  [report 269 §4h,
  trap 348, DECISIONS §103]
* **Validated on the panel (operator):** wallpaper, keyboard and the bar's text
  and icons all render on the SGX, and the UI is responsive — steady-state bar
  draw **1.5–30 ms** (softpipe was 1.6–2.3 s), 1024x585 drawer 97 ms.
  **The desktop now runs with the clients on the SGX**; `/etc/catacomb/initrc`
  is the pvr variant (no `unset`) and the `wl_shm` safe state is retired.
  [report 269 §4i]
* **Bench verified at the close:** region 0 media trailer
  `1f 2d c8 d7 13 d6 47 35` = CRC **`0x3547D613`** (matches
  `boot/chainloader/kernel.img`, 10,448,868 B, sha256 `6ecd068d…`); region 1
  sha256 **`20a5edd3…`** (read fresh, 64 MiB at `0x29000000`); hd3 ext4 magic
  **`0xEF53`**, 15,273,984 blocks; root `/dev/loop0` rw; `BOOTCTR_FCTRY =
  0x22`; `nproc` 2, PID 1 mask 3; SSH up.  **No region-0 change this session.**
* **Installed on the live root:** catacomb `1.5.0-r10003`, epitaph
  `1.4.0-r10008`, `/etc/catacomb/initrc` (pvr, 3168 B), and
  `/usr/share/wayland-sessions/phoc-pb.desktop` (the comparison session).
  **The hd3 baked image still has catacomb r10000, epitaph r10005 and no pvr
  initrc** — a reflash reverts the whole result (trap-343 class); the rebake is
  owed.
* **Open:** trap **349** (a re-rendering pvr client fails on its second buffer
  in 3/5 runs under catacomb, never under phoc — a pvr allocation defect), trap
  **350** (cosmetic pixel glitches on shm/dmabuf clients, prime suspect the
  bring-up-era upload/damage path), a heavy-redraw measurement, and the hd3
  rebake.


## Previous state — 2026-11-23 (session 68)

> **Superseded by session 69** (the block above): session 68 solved the
> *selection* gate and left the clients black; session 69 fixed the two
> presentation defects.  The text below is that session's own snapshot.

**The Wayland-client GPU wall is identified AND broken: it was the missing
`wl_drm` global, and with pvrports' `phoc` a Wayland client gets the SGX.**
Report 269.

* **Why clients were software (measured + source):** Mesa 21.3.9's Wayland EGL
  platform gets its DRM fd **only** through the legacy `wl_drm` protocol
  (`dri2_initialize_wayland_drm()` bails at `dri2_dpy->wl_drm == NULL`,
  `platform_wayland.c:1567`).  **catacomb (Smithay) advertises no `wl_drm`** —
  `WAYLAND_DEBUG=1` shows `wl_shm` and `zwp_linux_dmabuf_v1` but no `wl_drm` —
  so `eglInitialize()` silently retries with `ForceSoftware = TRUE`
  (`eglapi.c:640`) and loads `swrast_dri`; `MESA_LOADER_DRIVER_OVERRIDE` is only
  read by `loader_get_driver_for_fd()`, which that path never reaches.  First
  EGL debug line is `MESA-LOADER: dlopen(…/swrast_dri.so)`, with or without the
  override.  **Smithay has no `wl_drm` implementation at all** (source tree
  checked), so catacomb cannot be fixed by a setting.
* **The GBM/surfaceless path re-confirmed:** `gbmtest2.py` on `renderD129` →
  `EGL 1.4`, 12 window configs, `PowerVR SGX 540`,
  `EGL_MESA_image_dma_buf_export`; surfaceless the same.
* **Stock phoc 0.59 proved the wlroots path**: its DRM backend trained on
  `card0` (omapdrm) and its GLES2 renderer on the SGX (`GL renderer: PowerVR
  SGX 540`), then died at `GL_EXT_unpack_subimage not supported` — the exact
  thing pvrports patches.
* **pvrports' phoc (0.52.rc1, `pkgrel=9992`) built and ran**: it advertises
  `wl_drm`, modesets LVDS-1 at 1024x600, and a **Wayland-EGL client under it
  with `MESA_LOADER_DRIVER_OVERRIDE=pvr` gets `GL_RENDERER = PowerVR SGX 540`
  and maps `pvr_dri`** (12 ES2 configs, dmabuf export); without the override it
  falls back to `swrast`/`softpipe`.  Proof: `local/work/waylandtest.py`.
* **catacomb now serves a PRIME-only `wl_drm`; clients SELECT the SGX but their
  frames do NOT present (open).**  The operator rejected a Phosh desktop (too
  heavy for 1 GB), so the fix went into catacomb: a **PRIME-only `wl_drm`
  global** (`src/protocols/wl_drm.rs`), shipped as catacomb **1.5.0-r10002**
  (`wl-drm-prime.patch`, 432 lines).  The selection works: `global(32,
  "wl_drm", 2)`; `waylandtest.py` → 12 ES2 configs, `PowerVR SGX 540`,
  `pvr_dri`; `epitaph` logs `GL renderer "PowerVR SGX 540"`; the clients'
  linear `AR24` dmabufs (stride 4096, `modifier: Invalid`) import without
  error.  **But a `grim` capture shows only the compositor's chrome — the
  client surfaces are black**, while a `wl_shm` client displays.  Cause not yet
  separated (the client's pvr render not landing in the shared buffer, or a
  black pvr texture sample).  Without the override a client falls back to
  `swrast`.  [report 269 §4c–§4f, DECISIONS §101]
* **Safe operational state:** the compositor (`catacomb`) keeps the SGX;
  `/etc/catacomb/initrc` **unsets `MESA_LOADER_DRIVER_OVERRIDE` for its
  children**, so the clients use `wl_shm`/softpipe and the desktop **displays**
  (wallpaper, status bar, keyboard; verified with `grim`).  Backup
  `/etc/catacomb/initrc.session68-pvr`; the `wl_drm` global stays advertised
  but unused.  The pvr-node bind-mount experiment was reverted (it made the
  clients exit) and the trace env file was removed.
* **Bench:** catacomb `1.5.0-r10002` running on hd3 (the live root; the baked
  image still has r10000 — **a reflash reverts the patch and the initrc**,
  trap-343 class).  pvrports' phoc 0.52.rc1 is installed but unused (its
  `phoc-test.desktop` was removed); tinydm points at `catacomb.desktop`.  A
  host HTTP proxy (`local/work/httpproxy.py`, `169.254.0.2:8080`) served the
  unit's plain-HTTP repositories without host root; WLAN credentials are in the
  gitignored `local/work/wifi.conf`.  The clean reboot read `BOOTCTR_FCTRY =
  0x23`, `nproc` 2, PID 1 mask `3`, battery Full ~4.1 V.
* **Next:** establish whether the pvr dmabuf **client** render lands in the
  shared buffer (a presenting pvr client under a wlroots compositor) or the
  compositor's pvr texture sample is black; then try the wl_drm GEM-name path
  or a compositor-owned copy.  After that: the hd3 rebake with catacomb r10002
  + the initrc change, a heavy GPU workload/latency, then the owed
  CPU/throughput/USB items.  The fully open `powervr_sgx` stack stays on the
  roadmap as the long-term fix (with a current Mesa it needs no `wl_drm`).
* **No region-0 change, no patch change, no kernel/flash work this session.**


## Previous state — 2026-11-23 (session 67)

**The second core was doing no userspace work at all — fixed; the mailbox fault
is fixed too.**  Two findings this session, in order.  First, the mailbox fault
was a TWL6030 comparator lifetime bug: `twl6030_usb_probe()` stored
`&twl->comparator` in the PHY before `ldo_init()`, a deferred `vusb` was
collapsed to `-ENODEV`, the probe failed permanently, devres freed the `twl`,
and `phy->comparator` dangled (report 265).  Then, looking at the live unit,
**PID 1 was affinity-masked to `{0}`**, so every userspace process inherited
`{0}` and `nproc` reported **1** even though `online = 0-1` and
`SMP: Brought up 1 node, 2 CPUs` (report 266).  Only kernel threads had `0-1`.
This is why report 263 §4b's "two cores in parallel" scaled flat — CPU 1 was
never given userspace work.

* **Region 0 = `boot/chainloader/kernel.img`, CRC `0x3547D613`** (10,448,868 B,
  sha256 `6ecd068d…`) — kernel `7.3.3 #109 SMP`, `-march=armv7-a`, no `maxcpus`,
  **stock MUSB mailbox + comparator fix**, DSI-init TCON hook, inert
  `console=ttyGS0`, `panic=0` (trap 335).  Flashed at block `0x825`
  (`COMPLETE 0x40C0 -> cmd 0x4006`, `done`).  The previous `0xC9FEE2D1`
  (`#105`, device-mode-only workaround, `panic=10`) is the known-good fallback
  on the host.
* **The CPU-affinity workaround is on hd3's root, not in the image.**
  `/etc/inittab` carries `::sysinit:/usr/sbin/taskset -p 3 1` **before** the
  OpenRC entries; PID 1 then runs `{0,1}`, `nproc` = 2, and a two-thread busy
  loop spreads load evenly (`cpu0` 2643 / `cpu1` 2622 user ticks).  Backups:
  `/etc/inittab.session67-orig` (OpenRC default) and `/etc/inittab.fixed`.
  Verified 2 boots with it and 3 without.  **Still owed: a kernel-side fix** for
  `sched_init_smp()`'s widening (see report 266 §1).
* **`cpufreq-dt` is bound and scales** (`300000 600000 800000 1008000`,
  `ondemand`); the handoff's "no `cpufreq` policy" was stale.  The CPU **supply**
  is still unattached (no `supply-*` in the OPP debug dirs), and the
  `twl6030_uv_to_vsel: OUT OF RANGE` lines are startup VC init clamped to VSEL
  `0x3A` = 1.35 V — the same voltage the chainloader commands.  SmartReflex MPU
  is present but idle (`autocomp = 0`).  [report 266 §2/§3]
* **Region 1 and hd3 were read back this session, not assumed.**  Region 1
  (64 MiB at raw `0x29000000`) now hashes **sha256 `20a5edd3…`** — drifted from
  the recorded `6f5b8ca7…` (which itself drifted from `49e318bf…`), consistent
  with read-back boots having mounted it rw; it is not booted.  hd3 is still the
  Nura ext4: ext4 magic `0x53EF` at `0x49000438`, `Block count 15273984 × 4096`
  = **62.56 GB** (`df`'s 56.5 G is usable blocks in GiB), mounted
  `/dev/loop0 on / type ext4 (rw,relatime,nobarrier)`.  No 626 MB write this
  session; no restore needed.
* **Region 0 was re-verified on media this session**: its trailer read back from
  `/dev/mmcblk1` at raw `0x8100000 + 10448868 − 8` is `1f 2d c8 d7 13 d6 47 35`
  = CRC **`0x3547D613`**, byte-identical to `boot/chainloader/kernel.img`.
* **`BOOTCTR_FCTRY = 0x24`** at the close (the mailbox validation boots read
  `0x2a → 0x29 → 0x28`; the affinity half's reboots took it to `0x24`, still
  above the `0x1e` top-up threshold).  `/init` tops up below `0x1e`.
* **Patch = 67 files / 9 136 lines**, sha256 `d19adff8…`, 0 rejects / 67/67
  identical; adds `phy-twl6030-usb.c` + `phy-omap-usb2.c`, and `omap2430.c` now
  runs the stock call (mutex kept).  Tree walk (trap 211) clean outside the
  known excluded diagnostics.  `kernel/source/` mirrors refreshed.
* **Bench:** Linux/Nura on hd3; **`PB_LINK=usb tools/pbssh.sh` works** (ping
  0.5 ms).  It appeared broken for most of the session because the **host's
  WireGuard tunnel** blackholed `169.254.0.1` (`ip rule ... lookup 51820` with a
  `default dev utun420` before `lookup main`); with the VPN off it is fine, and
  `ufw allow in/out on enp8s0f3u1i2` is needed too.  [report 267 §1, traps
  341/342]  The VUSB teardown (trap 337) is unchanged and open.
* **hd3's `epitaph` was the broken `r0`** (segfault ~120 ms in, trap 292's
  symptom); `epitaph-1.4.0-r10005` is now installed (trap 343), and it reports
  `softpipe` — the session-60 llvmpipe `swrast_dri.so` is still absent from hd3.
* **The SGX works on the GBM/DRM EGL platform; only the Wayland-client path does
  not select it** (report 267 §3, corrected): `eglGetPlatformDisplay(
  EGL_PLATFORM_GBM_MESA, <renderD129>)` gives `EGL 1.4`, **12 window configs**,
  `GL_RENDERER = PowerVR SGX 540`, and `EGL_MESA_image_dma_buf_export` present.
  A Wayland client with `MESA_LOADER_DRIVER_OVERRIDE=pvr` still gets `swrast`;
  the reason is **not yet established** (an earlier "libEGL only supports
  wayland" claim was a bad grep and is withdrawn — it supports
  wayland/x11/gbm/surfaceless/device).  The kernel side is healthy: `pvrsrvkm`
  is loaded and `catacomb` maps `pvr_dri` + `gbm`.  **Session 68 is dedicated to
  this**; the plan, the seven outside sources and their value are in
  **report 268**.


## Previous state — 2026-11-19 (session 66)

**The mailbox fault's bad indirect transfer is identified; the working image is
back on region 0.**  HANDOFF-65 §0d's one experiment was run: an instrumented
stock-mailbox kernel (winchester early return removed, mutex kept, `panic=0`)
with `PBMBX` `printascii` markers was booted twice on dual-core, and the hung
boot's DRAM ring was recovered through a warm reset + the quiet read-back
image.  **Entry pointers are valid** — `status=4` (`MUSB_VBUS_OFF`), valid
`xceiv`/`otg`, and `otg->set_vbus = 0xc0729b94` = `omap_usb_set_vbus` kernel
text — so the "stale `usb_phy` at entry" branch is ruled out.  Branch markers
show `sv` still valid right before `otg_set_vbus()`, then the Oops:
`PC = 0xc2c05800`, a `kmalloc-1k` slab address, `LR =
omap_musb_set_mailbox+0x1e0`; no `PBMBX prechain`, so it is not the notifier
chain.  Disassembly pins the fault to `omap_usb_set_vbus()`'s tail-call
`phy->comparator->set_vbus`: the TWL6030 `phy_companion` registered into the
`omap-usb2` PHY is stale/corrupt (a PHY-lifecycle fault, one level below
`musb->xceiv`).  [report 264; session-66 note; capture
`docs/captures/musb-mailbox-fault-2026-11-19.txt`]

* **Region 0 = `local/work/kernel-armv7-console-cpu1.img`, CRC `0xC9FEE2D1`**
  (10,450,108 B) — **restored** after the experiment (marker images
  `0xF1AA4568` / `0x405E8997` and the read-back image `0x5BBCD22E` were
  temporary).  The same session-65 ARMv7 `#105 SMP` dual-core image: fast
  chainloader, loud DTB **without `maxcpus`**, DSI-init TCON hook,
  device-mode-only mailbox workaround, inert `console=ttyGS0`.  The operator
  saw the Nura desktop boot cleanly after a few reset cycles; the USB link then
  dropped at ~60 s (the intermittent VUSB teardown, trap 337) while the unit
  kept running.  `boot/chainloader/kernel.img` was reset to this saved file.
* **Region 1 = the BusyBox ext4 `6f5b8ca7…`** at `0x29000000` (unchanged,
  fallback, not booted).  **hd3 = the Nura ext4 `07555bde…`**, grown to 62.5 G
  with the ARMv7 modules (unchanged — no hd3 write this session).
* **`BOOTCTR_FCTRY` not re-read this session** (the USB link was down at the
  close); last known `0x26`.  `panic=0` prevented a trap-335 loop, so no
  counter drain occurred.  Read `dmesg | grep pbrpmb` on the next SSH-capable
  boot as a health check; `/init` tops up below `0x1e`.
* **Bench:** Linux/Nura on hd3, not TabletOS.  dropbear on `169.254.0.1:22`
  when the gadget is up (`PB_LINK=usb tools/pbssh.sh`); at the close the USB
  link had dropped (~60 s after boot) and the panel console is the recovery
  path — a cable replug does not re-enumerate (trap 337).  No persistent
  device-side files were deployed this session (`/tmp/ringdump` and the ring
  dumps were on the temporary read-back image and are gone).
* **Build tree reverted and proven:** `omap2430.c` and the board DTS match
  their pre-experiment backups byte-for-byte, the rebuilt `vmlinux` has zero
  `PBMBX` strings and the DTB bootargs are back to `panic=10`.  No tracked
  driver/DTS change; the export stays **65 files / 9 110 lines**,
  sha256 `6f9bef24…`.  **No restore to TabletOS required.**


## Previous state — 2026-11-18 (session 65)

**The mailbox mutex is not the fix, the kernel is now ARMv7, and hd3 runs the
Nura root.**  Serializing the two `omap_musb_set_mailbox()` callers with a glue
mutex and restoring the stock bind-path call **still panics** on dual-core: the
first dual-core boot of `0x19E24D8F` faulted in `omap_musb_set_mailbox` and
`panic=10` rebooted it ~6 times, draining `BOOTCTR_FCTRY` `0x22 → 0x1c`.  It was
recovered by reflashing `kernel-usbdev-cpu1.img` (`0xC675E206`), whose `/init`
topped `0x1c → 0x32` (`PASS`).  The device-mode-only workaround stays until the
real cause is known (the surviving overflow points at corruption of the
`usb_phy`/`usb_otg`, not just the two-caller race).  [report 263; session-65 note]

* **Region 0 = `local/work/kernel-armv7-console-cpu1.img`, CRC `0xC9FEE2D1`**
  (10,450,108 B) — `#105 SMP`, **`-march=armv7-a`**, fast chainloader, loud DTB
  **without `maxcpus`**, DSI-init TCON hook, device-mode-only mailbox
  workaround.  The only change over `0x158D8A85` is an inert
  `console=ttyGS0,115200` (the gadget tty has no kernel-console path; no
  `console [ttyGS0] enabled`).  Dual-core `online = 0-1`, 1008 MHz; the 6/6
  reboot set was run on `0x158D8A85`, and `0xC9FEE2D1` booted once for the
  **376 s soak with the gadget link alive**.
* **The kernel had been ARMv6K**, not ARMv7: `CONFIG_ARCH_MULTI_V6=y` selected
  `CPU_ARM1176 → CPU_V6K → CPU_32v6`, and `arch/arm/Makefile` lets the v6K
  `-march=armv6k` / `__LINUX_ARM_ARCH__=6` override v7 while `CPU_32v6` is set.
  Disabling `ARCH_MULTI_V6` (OMAP4430 only) gives `-march=armv7-a` and module
  vermagic `ARMv7 p2v8`.  The tracked `kernel/winchester-7.3.3.config` now
  matches the working tree (`CONFIG_SMP=y`, `CONFIG_NR_CPUS=2`, no
  `ARCH_MULTI_V6`).
* **hd3 = the Nura root.**  The BusyBox ext4 that had been flashed there was
  **damaged by power cycles** (`EXT4-fs: This should not happen!! Data will be
  lost`, corrupt inode bitmap) — the rw root is mounted `nobarrier`.  The baked
  Nura image (`local/work/nura/images/blackberry-playbook-root-osk-wvkbd.img`,
  sha256 `07555bde…`, 625,999,872 B) was written at loader block `0x4915`
  (626,065,440 B, `FLASH_OK`).  First boot grew it to 15,273,984 blocks
  (**62.5 GB**), installed dropbear (crng init at 13.1 s, no seed needed) and
  the ttyGS0 root shell.  Its pre-SMP modules were replaced with the ARMv7 set
  (29 MB, `depmod` OK); after that `pvrsrvkm` binds (`Enabling quirks`),
  `catacomb` runs, panel `connected`, backlight 255, `online=0-1`.
* **Region 1 = the BusyBox ext4 `6f5b8ca7…`** at `0x29000000` — the fallback
  root; not booted.  hd3 no longer holds a BusyBox root.
* **`BOOTCTR_FCTRY` = `0x26`** (last boot, `0x26 ≥ 0x1e`, no write).  The panic
  loop drained it `0x22 → 0x1c` and the recovery top-up restored `0x32`.
  Healthy; `/init` tops up below `0x1e`.
* **The USB teardown is intermittent, not an idle timer.**  It killed the link
  at ~30 s on the BusyBox root (with a command every 15 s) and at ~90 s on Nura
  (SSH traffic), but did **not** occur on the final boot: 240 s of continuous
  ACM reads (`cat /dev/kmsg` streamed to the host) followed by 90 s with the
  port closed ended at `uptime 376 s`, link alive, no VUSB message.
  `audio-ldo: disabling` at ~31.8 s is a separate regulator event.  Only
  `twl6030_usb_irq()` disables `usb3v3`; the trigger is still unproven.
* **Bench:** SSH works on Nura — `PB_LINK=usb tools/pbssh.sh 'cmd'` (root,
  key-only, `169.254.0.1:22`); the ttyGS0 shell is `playbook:~#` (not `pb> `,
  trap 274 still applies to `pbcon.py`).  At wrap-up the unit is **up and on
  USB** (uptime 376 s), running the desktop.  Flash: start the flasher, then
  reset/power on; the power-on bootrom is caught reliably.
* **No restore required.**  The way back is the 1917 IFS at block `0x825` plus
  the vendor UFS at `0x4915`; region 1 is intact.


## Previous state — 2026-11-17 (session 64)

**The dual-core wedge is the USB gadget bind, and a targeted MUSB fix makes
dual-core boot reliably.**  The IPI markers (HANDOFF-63 §0a) showed the
TLB-flush IPI is sent, received and serviced — so the "IPI race" reading is
superseded.  Panel diagnostics (a DSI-init TCON hook, report 261) exposed a
real kernel panic in `omap_musb_set_mailbox` from the gadget bind performed by
`/init`; a second mode was a `pbrpmb` hang.  Disabling the gadget entirely gave
no wedge (>100 s), proving the trigger.  The targeted fix — call only
`omap_control_usb_set_mode(USB_MODE_DEVICE)` from `omap2430_musb_enable()` on
winchester, skipping the faulting mailbox — gave **3/3 clean dual-core boots**
(`kernel-usbdev-cpu1.img`, `0xC675E206`).  [report 262; session-64 note]

* **Region 0 = `local/work/kernel-usbdev-cpu1.img`, CRC `0xC675E206`** — `#102
  SMP` zImage, fast chainloader, no-`nosmp` loud DTB, DSI-init TCON hook, MUSB
  device-mode fix.  Dual-core `online = 0-1`, 1008 MHz, root ext4 on hd3.
  Region 1 = the busybox ext4 `6f5b8ca7…` at `0x29000000` (inherited, not
  re-hashed this session); hd3 = the same ext4 at `0x4915`, mounted rw.
* **`BOOTCTR_FCTRY = 0x2c`** at the last boot (`2c000000`, above the `0x1e`
  threshold, no write) — healthy after the session's wedge cycles (read at
  `0x31`, drained to `0x18`, topped to `0x32`, then `0x29`/`0x2d`/`0x2c`).
  Linux `/init` tops it up; no manual write was needed.
* **OS: Linux**, not TabletOS.  dropbear on `169.254.0.1:22` after a
  `pbconsole entropy <hex>` seed (trap 328); ACM `pb> ` is the fallback.  At
  wrap-up the unit is **off USB** after ~32 s idle (`VUSB: disabling`, gadget
  deactivated — idle runtime PM, not a wedge; the unit keeps running with its
  panel console).  Cable replug did not re-enumerate; separate PM matter.
* Device-side files: `/tmp/ringdump` (tmpfs, ephemeral).  **No restore required**;
  the way back to TabletOS is the 1917 IFS at block `0x825`.
* **Bench gotcha:** the ACM wraps at ~80 columns and `echo <hex> > /dev/random`
  credits only ~21 bits per short write; seed with `/bin/pbconsole`'s
  `entropy <hex>` driven via `tools/pbraw.py` (trap 328).  On the read-back
  image the ACM is the bring-up console, so `entropy <hex>` works directly.
* **Ghidra MCP**: the server lacked `GHIDRA_INSTALL_DIR`; `rea doctor` is
  healthy with it set.  This session used the REA CLI + bundled `pyghidra`.

## Current state — 2026-11-17 (session 63)

**TRAP 326 IS A MISDIAGNOSIS — the "SMP-only ext4 mount failure" was a rootfs-
offset difference between two images, not an SMP kernel bug.**  The SMP image
(`kernel-smp-quiet.img`, `#78 SMP`) carries an initramfs with
`ROOTFS_RAW_OFF = 0x49000000` (hd3); the UP read-back image (`#79`) uses
`0x29000000` (region 1).  hd3 held the 1917 vendor UFS (QNX6), so `mount -t ext4`
failed correctly.  Proof: the failing boot's loop capacity changed
`0 → 124583936 → 122191872` sectors — a drop of exactly `0x49000000` bytes;
`qnx6 49000000` mounted hd3 read-only as QNX6; `initramfs/init.c:452` has
`ROOTFS_RAW_OFF = 0x49000000`.  After flashing the region-1 ext4 (`49e318bf…`)
to hd3 at `0x4915`, the **same SMP kernel** mounts `/dev/loop0 on / type ext4`
and boots a full userland.  [report 256; trap 326 corrected]

* **The MPU runs at 1008 MHz via the fast chainloader.**  `boot/chainloader/
  chainloader_kernel.S.in` now commands VDD_MPU = 1.35 V (VC bypass) and programs
  the MPU DPLL to 1008 MHz at entry, before the copy/XZ decompress.  Kernel entry
  is **3.276 s of 7.812 s** (decompression 2.959 s, down from 6.6 s), and the
  clock persists through boot (`dpll_mpu_ck = 1008000000`,
  `CM_CLKSEL = 0x0080D207`).  A runtime `clk_set_rate` measured a **2.54×**
  CPU speedup (13.63 s vs 34.66 s); **1.2 GHz crashes the unit**.  Single-core
  boot is now reliable (3/3 clean reboots).  [report 257 §1–§3; DECISIONS §91]
* **CPU1 works; dual-core boot is flaky, not a cpu1 bug.**  `PBCPU1:` markers
  through `post complete`, `online cpus=02`, `nproc=2` and `twd` interrupts on
  both cores were measured; dual-core 1008 MHz booted cleanly once (`#91`,
  stable >2 min) but a 3-boot set was 1 success / 2 wedges.  The wedge is a
  clean `execve("/init")` hang — a timing/race in the IPI/TLB-flush path
  (traps 329 corrected, 330).  Power is ruled out: MPU rail `0x3A` = 1.35 V,
  battery 97 % / 3.819 V (trap 331).  [report 257 §4–§5]
* **`nosmp` is not a `nr_cpu_ids=1` test** (trap 327): `nr_cpu_ids` stays 2
  (`SLUB: CPUs=2`); a real test needs `CONFIG_NR_CPUS=1` or a DTB with `cpu@1`
  dropped.  **SSH needs an entropy seed** each fresh boot (trap 328): dropbear
  blocks in `wait_for_random_bytes`; `pbconsole entropy <hex>` fixes it.
* **Bench at the wrap-up (verified off the media)**: region 0 =
  `local/work/kernel-fastcl-nosmp.img`, CRC **`0x8B83421F`** (media trailer at
  raw `0x8B10198` = `1f2dc8d7 1f42838b`), cmdline `loglevel=0 nosmp
  clk_ignore_unused panic=10 fw_devlink=permissive`, `possible = 0-1`,
  `online = 0`, 1008 MHz; root `/dev/loop0` ext4 **on hd3** (58.7 M, 42 % used).
  Region 1 = the busybox ext4, sha256 `6f5b8ca7…` (drifted from `49e318bf…`
  from read-back boots mounting it rw).  dropbear on `169.254.0.1:22` after an
  entropy seed; `pb> ` on the ACM; `BOOTCTR_FCTRY = 0x20`.  `/tmp` empty (tmpfs,
  nothing deployed).  No restore required; the way back to TabletOS is the 1917
  IFS at `0x825` + `local/work/ufs-1917-devuser.ufs` (`482e0473…`) at `0x4915`.

## Current state — 2026-11-16 (session 62)

**THE SMP KERNEL NOW BOOTS TO USERSPACE (`possible = 0-1`, `online = 0`) — the
blocker was the loader's 7.8125 s watchdog window, not a hang.**
`+0x1000` never had a writer of its own: it is the ring's own character array at
**character #3840**, the first byte past the old chainloader clear, so every
early-death log was erased by the read-back boot.  The chainloader now **hands
the ring off** (append-only, last two entry headers + timing saved, trap 321) and
`tools/pb_ring.py` decodes it.  With that read: **`rcu_init()` completes** (every
`PBDBG` marker through `rcu_init done`), the earlier stop points (3208/3943/4211
chars) were the watchdog, and the fix was measured and applied:
**kernel entry happened at 7.450 s of 7.812 s (362 ms left)** — chainloader copy
0.825 s + XZ decompression **6.619 s** — while the kernel needs ~0.74 s to reach
its own WDT2 re-program.  A **block copy** in the chainloader (0.83 s → a few
hundred ms) plus a **quiet boot** (`loglevel=0`) buys that time, and the SMP
kernel then boots.  [reports **255**; traps 312 corrected, 315 corrected, 317a
closed, 321–326 added]

* **The remaining SMP blocker is the root mount** (trap 326): the first SMP boot
  fell back to the initramfs console with
  `EXT4-fs (loop0): VFS: Can't find ext4 filesystem`, while the **same**
  region-1 filesystem mounts cleanly on the UP image minutes later
  (`/dev/loop0 on / type ext4 (rw,relatime,nobarrier)`, 58.7 M, 42 % used).  The
  FS is intact; the loop/ext4 bring-up differs under SMP.  Next: `SMP=y` +
  `NR_CPUS=1` and `nosmp`, and a retry/delay in the initramfs loop setup.
* **The instrument** (verified on the bench, byte-exactly):
  `boot/chainloader/chainloader_kernel.S.in` no longer clears the ring; it
  sanitises a garbage header (`index >= 0x7F00` → 0), records `RHND` at `+0xb8`
  with the last two entry headers (`+0xbc..+0xc8`) and the previous boot's
  timing (`+0xcc` pre-jump CRR, `+0xd0` kernel-entry CRR, `+0xd4` entry stamp),
  and copies in eight-word `LDMIA`/`STMIA` bursts.  Chainloader is 852 B.
* **Images this session** (host, gitignored; media holds the read-back):
  * region 0 now = **`local/work/kernel-readback-quiet.img`, CRC `0x5BBCD22E`**
    (10 355 580 B): region-1 kernel `#79`, `earlyprintk` removed from its DT
    `bootargs`, the hand-off + block-copy chainloader.  Boots to a shell.
  * `local/work/kernel-smp-quiet.img` (`0xA2FA490E`) — **the SMP image that
    boots** (plain SMP `#78` zImage + `loglevel=0` DTB + chainloader).
  * `local/work/kernel-smp-loud.img` (`0x3BD64F22`) — same with
    `earlyprintk`/`ignore_loglevel`: expected to work now that the kernel owns
    the watchdog, **not yet booted**.
  * `local/work/kernel-smp-mark62.img` (`0x0A70D405`) — `#86 SMP` with the dense
    `PBDBG` set and the `head.S` CRR stamp; its boot gave the timing above.
  * `local/work/kernel-smp-wdt.img` — **bad**, contains the rejected
    chainloader WDT step (trap 322); do not flash.
  * Re-wrapping a carved `zImage`+DTB reproduces `0x202E9F38`, `0x4F6CC563` and
    the region-1 image **byte-identically**, so chainloader-only changes need no
    kernel build (`local/work/carve/*`, `carve.py`).
* **Do NOT program WDT2 from the chainloader** (trap 322): it wedged the boot
  and left the timer stopped — no USB, no reset, dark panel; recovery was a
  power-button power cycle plus a reflash through the power-on bootrom.
* **Bench at the wrap-up (read on the unit):** the unit runs the read-back image
  (`7.3.3 #79`, UP), root `/dev/loop0` (58.7 M, 42 % used), `pb> ` on the ACM,
  dropbear on `169.254.0.1:22` (`PB_LINK=usb tools/pbssh.sh`); `/tmp` empty
  (tmpfs — re-push the tools).  **`BOOTCTR_FCTRY = 0x28`** (the session's failing
  boots drained it from `0x32`; one normal boot read `0x1d` and wrote `0x32`
  earlier, `PASS`).  Region 1 = the busybox root (intact, mounts, 43 modules
  that still do not match the config — trap 320).  hd3 = the 1917 vendor UFS.
* **Bench laws that cost time this session:** the bootrom can hold **~20 s**
  before the chainloader runs, so a read-back flash armed 10 s after the test
  flash catches the bootrom *before the image under test has run* (trap 323) —
  wait ≥25 s or poll `lsusb`; a **power-off wipes the ring**; and
  `kernel-smp-marks{,2}` are **silent by construction** (trap 324).
* **The tree** carries this session's instruments (they are gitignored and must
  be removed before any patch re-export): the `PBDBG` marker set in
  `local/kernel-tree/init/main.c` (pristine copy at
  `local/work/carve/main.c.session62-orig`) and the WDT2 `CRR` stamp in
  `local/kernel-tree/arch/arm/kernel/head.S`.  `.config` is now
  **`CONFIG_SMP=y`, `CONFIG_NR_CPUS=2`**; the tracked
  `kernel/winchester-7.3.3.config` is still non-SMP (the change is an
  experiment until cpu1 works).


## Previous state — 2026-11-16 (session 61)

The ring method was built and the SMP kernel was found to boot and die early;
**its conclusion ("stops inside `rcu_init()` after the RCU geometry print") is
withdrawn this session** — that was the ring artefact (trap 315/317a).  Also:
the oracle measured **dual-core at 1008 MHz** (`pidin info`), `SMC` from QNX
user space is merely `SIGILL` (privileged instruction, trap 319), the SCU and
every register the SMP path touches read cleanly from non-secure Linux, and
hd3 was given up to the 1917 vendor UFS to get the oracle.  Full snapshot:
`docs/sessions/session-61.md`, report 254.

---

# Moved from docs/project/STATE.md at the session-87 wrap-up
# (snapshots older than session 86)

## Previous state — 2026-11-28 (session 85)

**THE ctlblk STORE OFFSET IS SETTLED (`st.a.d r17, #N` is word N, 0-based), the
reason session 84's trace read zero is found (a GPU reset MEMSETS the control
block), and the trace instrument is RECOVERED.**  HANDOFF-84 §0b's TWELFTH PART
was one boot; it answered the offset question and exposed a measurement trap
that had been hiding the instrument's correctness.

* **`#N` is word N (0-based).**  A probe (`UK_STORE_PROBE=1`) writes the proven
  TICKLOG store verbatim at `#0x37` (`0x22222222`), the same form at `#0x3e`
  (`0x12345678`), and a `0x5a5a5a5a` stamp at `#0x3d`.  Read mid-hang with the
  fault cleared, every store landed at its immediate's word and the neighbours
  stayed 0.  This matches the offline emulator's `[moe]` model
  (`base + off*4`) and the live `0x22222222` at word 0x37.  `ISA.md:1484`'s
  "base + 4·(i+1)" is the **non-`moe`, repeated** form; every store here carries
  `[moe]`, so the 1-based rule does not apply.  **Do not write `#(W−1)`.**
  Trap 443.
* **A GPU reset memsets the control block — that is why session 84 read 0.**
  `fw_start(first=false)`, the path every render reset takes, does
  `memset(fw.data.cpu, 0, …)` and rebuilds (`pvrsgx_fw.c:766`); the ta3dctl block
  is in that arena.  Measured with the probe: the `do_ta` stamp `0x3d` is present
  through the whole stalled job (`gen 0`) and **gone after the reset**
  (`gen 1`); the `event`-entry stamps survive because the event entry re-runs on
  the post-reset init pass.  Session 84 read 0x3d/0x3e after the render, i.e.
  after the reset, so it read a zeroed arena.  **A ctlblk instrument must be read
  MID-HANG, before the reset, or it reads the wipe.**
* **The trace instrument works.**  `UK_ADDRLOG=1 UK_ADDRLOG_REG=0x21c`, read
  mid-hang with the fault cleared, gives word `0x3d = 0x21c` (the register) and
  `0x3e = 0x0c805000` (the value written to `TE_PSGREGION_BASE`), and that equals
  the live `cmd[0x258]` — the TA_TE write is faithful to the command.  Session
  84's "the trace could not be validated" is **withdrawn as an instrument
  failure**; it was a read-timing error.
* **Production byte-identical, reverts proven.**  Rebuilding `kick18ccb`'s recipe
  reproduces `d4087521…`; the SGX545 golden `83b5b0a7…` and `test_emu.py` pass
  with the flags on.  Firmware reverted to `kick18ccb` and named by dmesg.
* **The render wall is UNCHANGED** (session 82's MTE state emit) and the page
  fault still bounds the job at `[0x401000, 0x406000)`; the next step is the
  `do_ta`-site trace of the address the TA computes before its first `stad`, now
  that the instrument and its read phase are known good.

**Continuation in the same session — the wall re-confirmed on a clean 2 s window,
two instrument flaws found, and a 540-vs-545 program lead (traps 444–446).**

* **The wall, re-confirmed with a validated instrument on the full window.**
  `UK_CCBTRACE=1`, fresh boot, page fault cleared (`SGXGEN_MAP_AT=0x400000
  MAP_SIZE=0x6000`; dmesg shows the job running the full 2.04 s), read mid-hang at
  `gen 0`: `do_ta` count **1**, `cmd+0x04 = 0x71` (`BASE | FIRST_KICK |
  INVAL_USE`), `cmd+0x58` ready **1**.  `do_ta` runs once, reads the command, kicks
  the TA, and no `ta_finished` follows — session 81 reproduced cleanly.  So the
  VDM still waits for the MTE state emit and the state-copy USSE task never
  delivers it.
* **`UK_STAGELOG` is clobbered by `kick` re-entry (trap 444).**  `ta_finished`
  ends `ba kick`, and `kick` runs `stage(100)` first, so word 0x3e reads 100
  whatever `do_ta` stamped — reading it as "do_ta never ran" is wrong.  Use
  `UK_CCBTRACE`'s monotonic count (0x35).  The `stage()` docstring (and its false
  1-based note) is corrected in place.
* **The concrete untested lead: the vendor's compiled 540 state-copy program
  (trap 446).**  SGX540 rev-120 defines `FIX_HW_BRN_27330` (`sgxerrata.h`, the
  `#if defined(SGX540)` rev-120 block), so the 540 runs a *different*
  `pds_mte_state_copy` — `{07030203 87040000 90000004 07070203 17000CE0 070B0305
  AF000000}` (unconditional `doutd`, `mov32 temp_USE2, USE2`, `doutu USE0, USE1,
  temp_USE2`) — not our 545-derived `tst;bra;doutd;tst;bra;doutd;doutu`.  The
  `mov32` exists because BRN 27330 says **PDS bank 1 cannot be a source**.  The
  session-82 "client byte-identical to the DDK capture" proof is against a
  **CE5300 = 545** capture.  Client-only, never submitted; the next experiment
  (build it as `SGXGEN_STATE_VEND540`, read the TE wake) — a long shot, since
  session 82 showed no-DOUTD and bare-HALT both stall.
* **Open-stack direction confirmed by the operator** (over re-enabling the closed
  stack): compatibility — the closed 2014 Amber Mesa needs catacomb/apps patched
  per device; the open stack does not, and leaves room to improve performance.

**Second continuation — the vendor's 540-compiled state-copy program is EXCLUDED;
the remaining class is task ADMISSION (trap 446 closed, DECISIONS §131).**

* **Built and measured the last unsubmitted program-content difference.**
  `SGXGEN_STATE_VEND540` emits the vendor's compiled 540 `pds_mte_state_copy`
  verbatim (`07030203 87040000 90000004 07070203 17000CE0 070B0305 AF000000` —
  unconditional `doutd` from DS1 row 0x18, `mov32 ds1[0x30]=ds0[6]`, `doutu
  DS0[4..5], DS1[0x18]`), state block still in ds0[0..5], segment grown to the
  vendor's 4 rows.  Clean boot, fault cleared, one render: **`CLKGATESTATUS
  0x001800f0` (TE asleep), `DPM_PAGE_STATUS 0`, `job timed out` — field-for-field
  the baseline.**  The record's info word `0x12022403` proves it was submitted.
  So the **program body is not the wall**.
* **Two static checks, both clean:** our clear record's info word is
  `0x0e022403` byte-identical to the DDK capture; `SEC_EXEC` (b16) is
  legitimately 0 because the SGX540 defines
  `SGX_FEATURE_SECONDARY_REQUIRES_USE_KICK` (`sgxfeaturedefs.h:263`).
* **Narrowed to one question:** with `do_ta` confirmed running, the program body
  excluded and the record clean, the open question is **whether a USE
  (vertex-pipe) task is ever admitted for the VDM's state record**.  The
  `USE*_SERV_VERTEX` counters read EMPTY through the hang but also under
  `NO_STATE` (TE wakes), so they are not that observable (trap 430).  The next
  experiment needs a µkernel- or driver-side observable of **task admission**,
  not another client program.

## Previous state — 2026-11-27 (session 84)

**THE PAGE FAULT'S WRITER IS BOUNDED AND IS NOT A CLIENT FIELD: it writes a
fixed 5 pages (20 KiB) at general-heap base + 4 MiB, and every candidate
session 83 pointed at is ruled out.**  HANDOFF-84 §0b asked for a sweep of
mapped general-heap ranges; it answered a different question than expected
because the writer's footprint does not move with the client.

* **The handed-over instrument could not answer the question, and that was
  found for free.**  Session 83's `SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE` did not add
  coverage — `bo_alloc` **relocated the tool's own next general allocation** to
  the chosen address, so every point mapped the target *and* unmapped the
  baseline region, and (since it only grows a size) the three smallest
  prescribed sizes were the identical configuration.  Measured with `-n 0`
  (setup only, no render), so no boot was spent on it.  Rebuilt as
  `map_extra_range()`: a separate range is bound and the bump allocator steps
  over it, the layout stays the baseline's (verified case by case), and the tool
  announces `sgxgen: cover <addr> +<len>`.  Tool `/tmp/frame-mapto2`
  `f6b5c81a…`.
* **The writer is bounded, sharply and reproducibly (three clean boots).**
  Coverage at `0x400000`: 4/8/16 KiB → the fault lands at the range **top**
  (`0x402000`/`0x404000`/`0x405000`); 20 KiB → `0x405000`; **24 KiB and above →
  no fault**, `job timed out (… events 0x20000000/0x00000010)`.  So the footprint
  is **`[0x401000, 0x406000)` = 5 pages at general-heap base (`0x1000`) +
  4 MiB**, a **sequential forward** write.
* **It is invariant to the client — the new result.**  Holding coverage at
  4 KiB, the fault stayed `0x00401000` for surface `64x64`, `256x256`,
  `512x512`, for `-k 1` and `-k 2`, and under `NO_PRIM` and `NO_DRAW` — every
  client size that scales with those changes.  So `pages`,
  `tail_pointers_size`, `mt_bytes`, `MTRegionArraySize`, region sizes and
  strides are **not** the base.  `SGXGEN_NO_STATE` alone moves the write to
  `0x0dc00000` = `PDS_EXEC_BASE` exactly, so the base is picked from two field
  classes and the defect is the **offset**.
* **Two exclusions on the way.**  The tool's VDM ring is `0x5000` — the same
  20 KiB — and doubling it did not move the boundary (coincidence; reverted and
  proven).  The live microkernel contains the word `0x00400000` three times as
  **data**, not as `limm` immediates (a `limm` carries its immediate inside one
  word, `ISA.md:1604`); decoding every instruction for `imm == 0x400000` finds
  none, so the 4 MiB is computed at run time.
* **Session 83's second fault (`0x0001f000`, requestor `0x0002`) does not
  reproduce** with the corrected knob — it was the relocating instrument's
  unmapped baseline ring, not a second writer.  That reading is withdrawn.
* **The render wall is UNCHANGED** (session 82's MTE state emit): with the range
  mapped the job fails with the pre-session-83 timeout exactly, and the mid-hang
  register state is field-for-field sessions 79–83's.  The fault is a side
  effect, as session 83 concluded — now with its size known.
* **Next, cheapest first:** (a) add `BIF_FAULT`'s `SB` field (b4-8) to the
  driver's fault message (one line; it is a sub-block selector below the
  requesting master); (b) read `BIF_CTRL` b8-15 (`MMU_BYPASS_*`) mid-hang — the
  fault *is* a mapped-address fault, so a bypass bit for the writing block would
  explain it; (c) decide with the operator whether a 20 KiB out-of-allocation
  write is in scope before the wall.

**Continuation in the same session — the fault masks the wall, and the write
deposits nothing (trap 434).**

* **(a) was done and names nothing:** `sb 0x00` — the sub-block selector does not
  narrow requestor bit 13.  Module `154bc398…`, reverted to `.pre-sb`
  `96368b07…` (file restored and md5-verified).
* **The fault ENDS the job in ~0.07 s; it has been MASKING the 2 s wall.**
  Timed with `/proc/uptime` (the BusyBox `date` has no `%N`): coverage 4 KiB →
  **0.07 s** `page fault`; 24 KiB → **2.05 s** `job timed out`.  **Clear the fault
  before any mid-hang measurement** or the window is 28× shorter than it looks.
  This also explains 79–82: the fault was unreachable until the DMS_CTRL fix got
  the job far enough to make a memory access.
* **With the fault cleared the writer deposits NO data** — the range reads back
  `16384 dwords, 16384 untouched` (pre-filled `0xA5A5A5A5`).  Not evidence per
  trap 430, but directional: it is the shape of a **page-table walk**, not a
  mis-addressed store.
* **`FIX_HW_BRN_31620` checked and NOT implicated** — it is in the 540 rev-120
  block and matches the arithmetic (4 MiB PT range, dummy page at `0x1000`, PDE
  0/PTE 1; the fault is PDE 1/PTE 1), but mapping `0x1000` does not move the fault
  and the successful access deposits nothing.  Unimplemented, **unfalsified** — an
  MMU-writer candidate, not the cause.
* **Two of my own readings retracted:** "mapping `0x1000` makes the render done"
  was a firmware-down fence artefact (`elapsed 0.04 s`, `firmware running: 0` —
  trap 388/389), and the first readback's all-zeros was the instrument
  (`__clear_cache` *cleans*, so the dirty pre-fill was written back over the GPU's
  data; the pre-fill is now flushed before the render).  Tool `/tmp/frame-cover`
  `756ffd30…`.

**Third part — the walk is STRUCTURALLY SOUND (trap 435).**  The driver already
had the instrument: `pvrsgx_dump.c`'s `dump_bif()` translates the faulting address
**in the client directory** and prints PDE + PTE, and it rides the **devcoredump**
(`/sys/class/devcoredump/devcdN/data`).  It had never been read.  Two one-variable
boots:

| configuration | `job's` directory |
|---|---|
| baseline (nothing at `0x401000`; PDE index 1 never created) | `pde 0x00000000 pte 0x00000000` |
| `0x400000` covered (table at PDE 1, one page at PTE 0) | **`pde 0x8ae68001`** `pte 0x00000000` |

* **Baseline: no page table exists at all** for that 4 MiB block, in the client
  *or* the firmware directory — so session 83's "in the general heap, merely
  unallocated" was **too generous**: the heap *range* is declared but no table
  exists inside it.  The GPU faults on the **walk**.
* **With a table present the PDE is valid and the PTE is still empty** — the walk
  is **structurally sound**: a correct lookup that finds an unmapped page, not a
  corrupt directory or a wild pointer.
* **The arithmetic is exact:** `0x401000` = `heap_base (0x1000)` + **4 MiB + 1
  page**, and 4 MiB is exactly **one full page table**.  So the two candidate
  mechanisms are a **PT range shift (22) used as an address shift**, or **a
  ~4 MiB size used as an address** — the §124 class one level down, in the
  addressing.  Not the colour buffer (that is `0x47000`, PDE 0).
* **Next:** a µkernel-side trace of what feeds the walk, or `BIF_CTRL`
  b8-15 (`MMU_BYPASS_*`) mid-hang — does the writing block go through the MMU at
  all?  **Instrument note:** this kernel has no `dismiss` node, the dump is
  consumed by the read, and `devcoredump/disabled` is a one-way kill switch — one
  fault per fresh boot, read in the same pass.
* **Fifth–seventh parts (traps 436/437): the faulting value is computed INSIDE the
  µkernel.**  The timeout-path coredump carries no new 4 MiB (the only
  `0x00400000` is `TE_PSG` `BIT(22)`, a flag).  The convention audit against the
  vendor's *client* builder (`srvclient/…/sgxkick_client.c`) is complete and every
  address the live TA command carries is well-formed (`TE_PSGREGION_BASE
  0x0f025000`, `TE_TPC_BASE 0x0f025050`, `BIF_TA_REQ_BASE 0x08800000`,
  `render_details 0x0f02c000`, `rt_data 0x0f025000`), so nothing in the command can
  produce an address at the general heap's base.
* **A "unique arithmetic fit" was withdrawn as an identity, not evidence:**
  `0x401000 = 0x1000 + ((ta_data_base − pb_base) >> 4)` fits because it is the
  difference of two *fixed heap bases*, which any fixed layout satisfies.  Its
  falsifiable prediction (the fault should move if `pb_base` moves) is recorded so
  the line can be closed.
* **Next:** read `BIF_CTRL` b8-15 (`MMU_BYPASS_*`) mid-hang — one boot, and it
  settles whether the writing block goes through the MMU at all; then diff the
  µkernel's arithmetic for `sTARenderDetails`/`sTARTData`/`uRTDataEntry` and the
  `sBGObjBaseDevAddr` **write** path (`3d.asm:3335-3341`, the one place the µkernel
  writes *through* a client-supplied address).
* **Eighth–ninth parts (traps 438/439): MMU bypass EXCLUDED by measurement, and
  every input to the bg-object write is confirmed correct.**  `BIF_CTRL` reads
  `0x00000000` at idle, 0.5 s, 1.3 s and after (fault cleared) — **no
  `MMU_BYPASS_*` bit is ever set**, `BIF_INT_STAT 0x8000` (`FLUSH_COMPLETE` only),
  so the walk in trap 435 is a genuine page-table walk and the bypass hypothesis
  is closed.  `bg_block` is a valid 3DPARAMS address in the client PD (entry+0x10
  = `09863000`), `cmd+0x08/+0x0c` are proper PDS words, `rd+0x114` is a valid
  address and the PB descriptor comes from `command+0x24` (`0f010000`) — so the
  bg write path is **not** obviously the source, which leaves the `ldad`-site diff
  as the next step.
* **A latent defect worth a deliberate fix (not this fault):** our µkernel computes
  the third bgblock word through an address — `r6 = *(rd+0x114)` (a device
  address), `r7 = *(rd+0x108)` (an unwritten pad, so 0), then `r6 = *(r6 + 4*r7)`.
  It treats a device address as a pointer and an uninitialised field as an index;
  it is only correct today because `pad_108` is zero.  The vendor writes three
  words straight from `aui32SpecObject` (`3d.asm:3321-3342`, the branch our core
  takes).
* **A parse error of mine, recorded:** I read `bg_block` as `0x0f026000` and
  concluded the heap was wrong; that was a byte-offset-vs-word-index bug (I was
  reading `entry_word`).  Second indexing slip this session — parse dumps by word
  index and divide byte offsets by four (trap 116).
* **Tenth–eleventh parts (traps 440/441): the reading route is EXHAUSTED.**  The
  `ldad`-site diff finds no mixed-up field — the three PB descriptors are
  legitimately zero (`sgx_init.use.asm:1126-1127` zeroes them at init), the
  context's `sHWPBDescDevVAddr` is populated and equals the command's `pb_desc`
  (`hwctx+0x18 = 0f010000`), and `page_dir = 1` is a pdtable slot that resolves
  correctly.  And **`0x400000` is a structural constant of the layout** — three
  heaps are exactly 4 MiB (`sync`, `kernel_code`, `kernel_data`) and several base
  pairs differ by exactly that — so arithmetic "fits" are worthless here; this
  session produced four numbers that matched something and three dissolved on
  contact.  `tailptr_bytes` is excluded twice over (it gives `0x400000` at 256×256
  via `0x400 × 4096`, but the fault did not move across sizes).
* **The measurement was built and is NOT VALIDATED (trap 442).**  `UK_ADDRLOG`
  (records the value written to a chosen config register: word 0x3d = register,
  0x3e = value) and `UK_STAGELOG` (milestones 1–6 through `do_ta`) were added to
  `ukernel/ukernel.py`, default off; **production stays byte-identical**
  (`d4087521…`), SGX545 golden `83b5b0a7…` intact, `test_emu.py` all OK.  **Six
  deploys read 0 at 0x3d/0x3e — including a stamp of 100 at the `kick` entry**,
  which demonstrably executes, while word 0x37 `0x22222222` proves ctlblk stores
  land.  So the instrument is unvalidated and its zeros are not evidence (trap 430).
  The open question it exposes: **does `st.a.d r17, #N` write word N or N+1?**
  (`ISA.md:1484` says 1-based; the working TICKLOG site `st.a.d r17, #0x37`
  contradicting that is unresolved.)  Settle it by copying the proven TICKLOG store
  verbatim to a different word before building another ctlblk instrument.

**Bench at the session-84 close (read on the unit).**  Region 0 `0x02C1DDC2`
(no flash; not re-read this session), region 1 `20a5edd3…`; hd3 the session-71
rebake, `/dev/loop0` ext4 rw, 53.2 G free.  **`BOOTCTR_FCTRY 0x21`** at the last
boot (`0x21 >= threshold 0x1e, no write`), self-maintaining through ~20 boots.
Firmware **`kick18ccb`** (`d4087521…`) and module **`96368b07…`** — both
**unchanged this session** (md5 re-read on the unit).  `resets` climbs one per
render in a sweep, so each measurement set started from a fresh boot (a swept
GPU returns empty messages — traps 423/424).  `irq 147` 0; `wlan0` up, `usb0`
`169.254.0.1/16` up; battery `Full` 100 %, 4.151 V; panel `bl_power` 0.
Desktop **llvmpipe** (DECISIONS §119).  Device tools `/tmp/frame-mapto2`
`f6b5c81a…` (the corrected coverage tool), `/tmp/frame-vdm8k` `56a55161…` (the
VDM-ring negative); pre-session `1177fafd…` / `.loc 68bc15af…` untouched.
**The clone's tool changes are uncommitted and not in a patch (DECISIONS
§110).**

## Previous state — 2026-11-27 (session 83)

**A REAL 545-SHAPED PORT BUG WAS FOUND IN THE VENDOR SOURCE AND FIXED, AND THE
RENDER'S FAILURE MOVED FROM A SILENT TIMEOUT TO A SPECIFIC WRITE PAGE FAULT.**
`EUR_CR_DMS_CTRL`'s `MAX_NUM_VERTEX_PARTITIONS` field is at shift 27 in a 5-bit
field on the SGX545 but shift **25** in **3** bits on the SGX540, and the port
sent the SGX545's `10 << 27` (`0x50000000`) for every core — which evaluates to
**zero vertex partitions** on this one.  The pixel half was missing too (render
details +0x6c, which the µkernel ORs into the same register at the 3D/SPM, sat
inside a private pad we never wrote).  Both are now per-core fields with the
vendor's own defaults (SGX540: `4<<25`, `6<<22`).  Trap 431; DECISIONS §124.

* **The fix is on the wire**: the live TA command's cmd+0x14/+0x18 now read
  **`08000000`** (`4 << 25`); before they read `50000000`.
* **Measured effect — the stall moved.**  Before: `job timed out (ccb N,
  consumed N-1, done word 0x0 for 0x1, events 0x0/0x10)` — the signature
  sessions 79–82 chased.  After, reproducibly **3/3** renders: `job page fault at
  0x00401000 (BIF status 0x0000e000, requestor 0x2000, **write**)`.  `0xe000` is
  FAULT | `PF_N_RW` (a write) | `FLUSH_COMPLETE`.
* **The page fault is diagnosed and is a SIDE EFFECT, not the wall.**  It runs
  **with the client PD loaded** (`DIR_LIST_BASE0` ≠ kernel PD in the fault
  message); `0x00401000` is **inside the general heap**
  `[0x00001000, 0x04400000)`, merely *unallocated*; and **mapping that range makes
  the fault vanish and the job revert to the session-79 timeout** — one clean
  boot: baseline faults at `0x00401000` (requestor `0x2000`), 4 KiB at `0x401000`
  moves it to `0x0001f000` (requestor `0x0002`), 1 MiB or 4 MiB at `0x400000`
  leaves **no fault** and `job timed out (… events 0x20000000/0x00000010)`.
  `TA_REQ_BASE 0x08800000`, `3D_REQ_BASE 0`, `ZLS_REQ_BASE 0`,
  `MEM_REQ_STAT 0` — none names it.  So a block writes ~4 MiB into a heap it
  never allocated: a real memory-safety defect, but not the render blocker.
* **The render wall remains session 82's**: the MTE state emit from the
  state-copy USSE task.
* **The marker (trap 430) remains UNVALIDATED** — every marker reads 0 and so did
  all four controls, because the vertex pipe services nothing
  (`USE0_SERV_VERTEX` EMPTY) and the only pipe that runs is the µkernel's event
  handler.  Re-run after the DMS fix, still 0.  **Do not read a marker zero as
  evidence.**
* **Leads closed by reading the vendor code** (no boots): `TE_STATE = 0` is
  correct (the vendor zeroes `ui32TEState[]`); `TE_PSG = 0x01000000` is correct
  (the vendor ORs b24 on every kick — this closes trap 418's open note); the
  `0x618` page-table base `0x09822000` is correct (a byte address); the `0x234`
  OTPM CSM-base write is **excluded by measurement** (`UK_NO284=1`, identical
  fault, reverted).
* **Next, cheapest first:** (1) run `UK_MAP_RANGE`-style sweeps to bound the
  writer's high-water mark, which names the field; (2) name requestor bit 13 (the
  drop gives only the mask); (3) decide with the operator whether the
  out-of-allocation write is in scope before the wall.
* **The kernel-module source IS in the DDK drop**: `eurasia_km/services4/srvkm/
  devices/sgx/` — earlier sessions (and this session's first pass) missed it.

**Bench at the session-83 close (read on the unit).**  Region 0 `0x02C1DDC2`
(no flash; re-verified this session from a **live media read** — size 10 450 520,
magic `0xD7C82D1F`, CRC `0x02C1DDC2`, sha256 `70474c01…`); region 1
`20a5edd3…` (re-hashed live); hd3 the session-71 rebake, `/dev/loop0` ext4 rw
(53.2 G free).  **`BOOTCTR_FCTRY 0x22`** at the last boot (`0x22 >= threshold
0x1e, no write`), self-maintaining through this session's many module/firmware
boots.  Firmware **`kick18ccb`** (`d4087521…`); module **`96368b07…`** (DMS fix +
fault diagnostics), reverts `.pre-dms540` `92e14ad4…`, `.pre-reqlog`
`91729a08…`, `.pre-pdlog` `21833840…`, `.pre-reqbase` `2c191e1a…`.  `resets` one
per render (each faults and resets); `BIF_FAULT` 0 at idle.  `wlan0` **up**
(`192.168.0.231/24`), `usb0` `169.254.0.1/16` up; battery `Full` 4.148 V, 100 %;
panel `bl_power` 0, dpms On.  Desktop **llvmpipe** (DECISIONS §119).  Device
tools `/tmp/powervr_sgx_frame.s83` `3da50fab…`, `/tmp/frame-mapto` `775889e7…`;
pre-session `1177fafd…` / `.loc 68bc15af…` untouched.  **The clone's
driver/generator/µkernel changes are uncommitted and not in a patch
(DECISIONS §110).**

## Previous state — 2026-11-27 (session 82)

**THE WALL IS THE MTE STATE EMIT — AND THE CLIENT STREAM IS NOW PROVEN, so the
wall is the SGX540 µKERNEL's dispatch of the VDM state-copy USSE task.**
`MTE_EMIT` (b17) is the field the VDM waits on and the task never delivers the
emit.  Session 82 ran HANDOFF-82 §0b (the word-level diff of our 28-word VDM
stream against the DDK's own reference frame builder), multiple boots and
renders, no media writes.  Report 283.

* **The diff found one structural difference not previously varied: the VDM
  stream's PDS addresses are `PDSExecBase`-relative, and ours were absolute.**
  On a core without `SGX_FEATURE_EDM_VERTEX_PDSADDR_FULL_RANGE` (the 540) the
  state-record and index-list base fields hold `(program − PDS_EXEC_BASE)>>4`
  (reference `sgx_render_flip_test.c:2488/3142/3017/3064`; client
  `validate.c:387-388/3062-3067`; the clone's `docs/UAPI.md:638`).  Our
  generator already subtracted it for the pixel PDS words *inside* the state
  block (`pds_word()`) but wrote the record headers absolutely.
* **Emitting the relative form changed the stream exactly as predicted and moved
  NOTHING.**  `40e80120 → 400c0120` (state[0] field `0xc0120`, resolving to the
  same `0x0e801200` program), plus the index-list/draw/vsec/terminate fields;
  the timeout signature and whole mid-hang state were field-for-field the
  baseline's (`CLKGATESTATUS 0x001800f0`, TE asleep, `DPM_PAGE_STATUS 0`,
  `0/1`).  Reverted to production-absolute and proved (the default tool emits
  `40e80120 0e022403 80c00003 …` again).  [trap 427]
* **`MTE_EMIT` (b17) is the wall.**  The primary MTE state record (SD b25 |
  MTE_EMIT b17 | USEPIPE_1 | PARTITIONS) stalls; the vertex-secondary record
  (SECONDARY b8 | USEPIPE_ALL, no MTE_EMIT) does not (it survives session 81's
  NO_STATE, where the TE wakes).  One-variable variants, read mid-hang:
  baseline `0x001800f0` (TE asleep); **`MTE_EMIT` cleared `0x001800f8` (TE
  AWAKE)**; `SD` cleared `0x001800f0`; `USEPIPE_ALL` `0x001800f0`; `USEPIPE`=0
  `0x001800f0`.  Reproduced twice each.  ⇒ the VDM waits for the MTE state emit
  from the state-copy task and it never arrives.  [trap 426]
* **The client stream is PROVEN against the DDK's own 540 capture.**  The
  clear's record is `43040e00 0e022403` — info word `0e022403`, identical to
  ours — with the program `tst;bra;doutd ds0[0..1]; tst;bra;doutd ds0[2..3];
  doutu ds0[4..5]`, exactly our `state_block()`; our `emit.t1` (`a0200600
  fb2f4000`) equals the vendor's `BuildEMITMTE`, and `f3_20` IS `EMIT_FREEP`;
  the kernel builds the same TA command (`pvrsgx_render.c`); the upstream tool
  renders on CE5310.  So the stream/command/encodings are correct.  [traps
  426/427; capture "SESSION 82 CONTINUATION"]
* **Two real SGX540 config bugs fixed to the vendor's value — neither moves the
  stall** (trap 428): `EUR_CR_USE_CTRL` (0x0a00) was unset (must be `0x7c000`,
  `srvinit.c:4124`; now live `0x0007c000`); `DMS_CTRL`'s EDM count was 63 (trap
  401 wrongly assumed rev 120 has BRN-23632 — `sgxerrata.h` puts it only in the
  SGX530/SGX531 blocks) and is now 32 (`0x00208200`).  Excluded this round: the
  state-copy `DOUTD`, the USE pipe (0/1/all), the service counters (not VDM-task
  observables).
* **Next (µkernel-side):** the unused rev-120 `FIX_HW_BRN_33181`
  (`IDLETA`/`RESUME_TA`, idle the TA USE core, `usedefs.h:687`); a firmware
  trace of the `do_ta` `cmd+0x14`/`a74` path (trap 429 — `DMS_CTRL` never gets
  the TA field); the frame tool's two-kick layout (kick 0 carries a terminate).
* **Trap 423 is intermittent as recorded**: the first measurement boot drove
  `irq 147` to 100001 and the kernel disabled it; later boots ran renders with
  `irq 147: 0`.  Trap 424 (DMM wedge) not observed this session.

**Bench at the session-82 close (read on the unit).**  Region 0 `0x02C1DDC2`
(no flash; magic `0xD7C82D1F`, sha256 `70474c01…`, 10 450 520 B, verified from
the tracked file); region 1 live `20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`;
hd3 the session-71 rebake, `/dev/loop0` ext4 rw 56.5 G (957.6 M used).
**`BOOTCTR_FCTRY 0x2a`** (`≥ 0x1e, no write`).  Live firmware **`kick18ccb`**
(`d4087521…`, rebuilt byte-identical from source), module **`92e14ad4…`** (the
EDM-32 build: USE_CTRL + service counters + status; backups `.pre-edm32`
`6ca3b4bf…`, `.pre-usectrl` `f54af284…`, `.pre-serv` `4a928e15…` = the
session-81 module); `resets 1`, `BIF_FAULT 0`.  **`wlan0` DOWN** (the GPU resets
took it down), `usb0` `169.254.0.1/16` up and SSH works; battery `Full` 4.149 V;
panel `bl_power 0`, dpms On; desktop **llvmpipe** (DECISIONS §119).  Tools on
the ext4: `/tmp/powervr_sgx_frame` `1177fafd…` (baseline), `.loc` `68bc15af…`
(production default + the `SGXGEN_*` knobs), `.relpds` `ebf463f3…`, `.vend`
`a0d48593…` (the wrong form — do not cite), `.doutd` `d285cd17…`, `.pipe`
`c7ef9997…`, `.v540` `ef49eb03…`.  **The clone's `tools/gen/usse_progs.h` is
regenerated plain (production); the driver source changes are uncommitted and
not in a patch (DECISIONS §110).**

## Previous state — 2026-11-27 (session 81)

**THE ONE EXPERIMENT IS ANSWERED: the µkernel DOES see the TA flags, and
`SGXMKIF_TAFLAGS_LASTKICK` is NOT the wall — it sits downstream of the stall.**
Session 81 ran HANDOFF-81 §0b step 1 (`UK_CCBTRACE=1`, ctlblk word 0x38 at
`do_ta`) over two boots and three render submissions, no media writes.

* **Build 1 (`kick17ccbtrace`, `79bffc34…`) was INVALID** — the handoff's
  "usual flags + `UK_CCBTRACE`" includes `UK_WAITLOG`, which writes
  `0x38 = EVENT_STATUS2` on every timer tick and overwrote the CCBTRACE store;
  the read value was the trap-417 constant `0x10`.  New **trap 422** (a word is
  not free while another instrument writes it).
* **Build 2 (`kick18ccb`, `d4087521…`, `UK_CCBTRACE` without `UK_WAITLOG`)**
  gives a clean measurement: idle `0x38 = 0`; the default **`-k 2`** render
  leaves `do_ta` count 1 and `0x38 =` **`0x00000071`** = `FLAGS_BASE 0x60 |
  FIRST 1 | INVAL_USE 0x10` — **no LASTKICK**; a **`-k 1`** render gives
  **`0x00000073`** (adds `LAST 2`).  `0x39 = 1` (`cmd+0x58` ready) proves the
  µkernel read the command after the host wrote it, so **delivery is clean and
  the µkernel sees LASTKICK when a kick carries it**.
* **Why that excludes it:** with `nkicks = 2`, `last = (k == nkicks-1)` puts
  LASTKICK on **kick 2**, which the µkernel never services because kick 1's TA
  never finishes.  A last-kick branch in `ta_finished` can never run for a TA
  that never finishes.  **Do not add that branch as a fix attempt.**  This also
  corrects HANDOFF-81 §0b's premise that "kick 1 carries LAST".  The stall is
  still inside kick 1's TA execution (TE never starts, `DPM_PAGE_STATUS` 0).

**New: a render submission can storm IRQ 147 and the kernel then disables it
(trap 423) — intermittent.**  Measured on two boots (clock override off and
on): the first render's PB is allocated at `t≈37.0 s` and within ~2.6 s dmesg
prints `irq 147: nobody cared` → `Disabling IRQ #147` (count **100001**).  The
OCP wrapper reads `status_2 = 1` with `EVENT_STATUS = 0` and
`EVENT_HOST_ENABLE = 0x4000`, so it is **not** the trap-396 TIMER shape; the
handler has no OMAP-wrapper clear (its `vdc_ack` is the Intel VDC latch, a
no-op here).  **Not on every render:** the bisection boot ran 13 resets with
`irq 147: 0` and no storm, so a post-storm timeout is not pure GPU evidence
only *when it happens*.  The null family still passed before it
(`600 jobs/91 ms`).

**New: the same render can wedge the DMM/TILER and take the compositor's
scanout with it (trap 424) — the operator's "frames and black fighting".**
It is **intermittent** (absent on the bisection boot, which ran 13 resets with
no `dmm`/pin/plane errors and `irq 147: 0`).  When it happens the window is
`dmm 4e000000.dmm: timed out waiting for done` (37.25 s) → `Disabling IRQ
#147` → `omapdrm: could not pin: -110` → **13× `Failed to setup plane
plane-0`** through t=78 s.  `omap_dmm_tiler.c:438` waits on the PAT engine's
completion and never gets it, so every atomic commit fails; catacomb keeps
drawing on llvmpipe but its flips stop reaching the scanout.  **A reboot
clears it.**  So a healthy panel is no evidence about the GPU either; use the
GPU's registers, not the desktop.

**IDXFIFO pinned ON — also excluded (trap 419).**  Module `4a928e15…` adds a
default-off parameter (`idx_clk_on`) that forces the 540's `CLKGATECTL`
IDXFIFO field ON, the vendor's own `DisableClockGating` shape
(`sgxinit.c:4778-4784`, ON 1 / AUTO 2).  With it on, `CLKGATECTL = 0x000966aa`
and idle `CLKGATESTATUS = 0x001800a0` (b19 set), but a render gives **the same
hang**: `CLKGATESTATUS 0x001800f0`, `TE_SCREEN 0xf007`, `VDM_STREAM 0x42000`,
`MTE_CTRL 0xa2`, `DPM_PAGE_STATUS 0`, `0/1 frames right`.  Reverted and proven:
with `idx_clk_on=N`, `CLKGATECTL` is back to `0x000a66aa` and idle
`CLKGATESTATUS 0x001000a0`.

**The launch-stub comparison is closed (static) and the VDM-stream bisection
localizes the stall to the STATE_LOAD records (trap 425).**  The vendor's
launch (two USE programs; Primary1 one `emitpds.tasks.taske`, Primary2
`IUKP2_PDSExec/Data` + `InitConfigRegisters` + timer) versus our driver-init +
one `kick` is the known structural difference (DECISIONS §115); `KickTA`'s
per-kick path matches ours.  The bisection (one frame-tool build, env-gated
omits) gives: **removing the PRIMs changes nothing; removing the STATE_LOADs
lets the TE clock wake** (`CLKGATESTATUS 0x001800f8`, b3) — so `IDXFIFO`'s
latch is not the draw and the VDM stops in the state loads.  Three real 540
record divergences (`USEPIPE = (1+pipe)<<13`, `PARTITIONS = 1` at b9,
`PDSDMADEPENDENCY` b21) were corrected in variants and **none moves it**; a
HALT-only program also stalls; the data-segment size (4 rows/64 bytes) and the
USE-side variables — `EMITMTE src1 = n` (ours passed 0) and the 545-only
`emit.t3`/`op0xd6` pair — are excluded too.  **Next: diff the whole 28-word
stream against the DDK's own reference frame builder**
(`eurasia/unittests/sgx_render_flip_test/sgx_render_flip_test.c`), which builds
a complete known-good stream with the same codegen, instead of varying fields.

**Bench at the session-81 close (read on the unit).**  Region 0 `0x02C1DDC2`
(no flash; magic `0xD7C82D1F`, sha256 `70474c01…`, 10 450 520 B, re-verified
from the tracked file); region 1 **re-hashed live** =
`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`; hd3 the
session-71 rebake, `/dev/loop0` ext4 rw 56.5 G (941.7 M used).
**`BOOTCTR_FCTRY` read `0x1d` on the first deploy boot and the top-up fired
(`0x1d -> 0x32`, `PASS`, RPMB counter 12659); the wrap-up boot reads `0x30`,
`no write`** — self-maintaining (read at `dmesg | grep pbrpmb`).  Live
firmware **`kick18ccb`** (`d4087521…`, the clean CCBTRACE build); preserved
`.kick17ccbtrace` (`79bffc34…`), `.kick16tail` (`744b072d…`) and `.working` =
kick10 (`3fbbd11b…`).  Live module **`4a928e15…`** (the gated `idx_clk_on`,
**default off and the option reverted**); preserved `.pre-idxfifo` =
`1a2949ab…`, and `.pre-render` = `.working` = `10c6f435…`.  `wlan0` up with a
lease; `usb0` up; desktop **llvmpipe** (measured: catacomb holds only
`card0`/omapdrm and maps `kms_swrast_dri.so` + `libLLVM-13`).  **Operator
symptom, now explained:** the panel alternated between the desktop and black on
two boots where a render was submitted — the render's DMM/TILER wedge (trap
424), reproduced live and cleared by the reboot; **it did not recur on the
bisection boot**, so it is intermittent.  The panel is `dpms On`,
`bl_power 0`.

## Previous state — 2026-11-27 (session 80)

**THE VDM CONTROL STREAM'S RECORD LAYOUT IS WALKED AND EXCLUDED — it is the
third field on the render path to fall to measurement, and the stall did not
move.**  Session 79 read the client's stream as "well-formed but
545-derived"; this session found the vendor's own *client-side* builder in the
GPL-2 DDK 1.8 drop and it splits every record on `#if defined(SGX545)`:
ours emitted the SGX545 values for **three** fields — the index-list header's
b24 `IDXPRES45` (clear here, set by every non-545 builder), the state record's
`PARTITIONS` nibble (2 here, 1 on the 540 — in `validate.c` *and* `srvinit`),
and the draw's word 5 (the same four numbers at different bit positions,
`sgxdefs.h:1124-1155`).  Emitted for real render jobs — the first two together
(4 of the stream's 28 words), then word 5 alone (2 of 28, `0x05800102`, the
540 packing byte-for-byte) — **the timeout signature was identical each time**
(`EVENT_STATUS2 TRIG_TA`, no `TA_FINISHED`, `DPM_PAGE_STATUS 0`).  Both
reverted; the stream is byte-identical to session 79's again.  So the record
layout is a real divergence to fix for correctness and **not** the wall.

**Also done: the `TA_TE` tail is pruned** (firmware `kick16tail` `744b072d…`).
I re-derived the vendor 540 release binary's write set rather than trusting the
note — 92 `str #imm` sites over 41 offsets, none of the SGX545-only tail
(0x2a8, 0x2b0-0x2d4, 0x324, 0x364-0x374, 0x520, 0x74c) among them, and
0x230/0x234 written as `MTE_OTPM_CSM_FLUSH/LOAD_BASE` addresses, not the 545's
`rt_flags`.  `TA_TE` 28 → 16 entries, SGX545 golden byte-identical, 8/8 offline
tests.  One boot: null family intact, and the render's timeout **and** its whole
mid-hang TA/VDM/DPM state are field-for-field session 79's.

**Next: `SGXMKIF_TAFLAGS_LASTKICK` (trap 420) — the best structural suspect
left.**  The operator cleared the whole DDK 1.8 drop as evidence (DECISIONS
§118), and its microkernel spec says the scene becomes renderable **only** on a
kick carrying LASTKICK.  Our µkernel masks `ta_flags` with `#1` (FIRSTKICK only)
and `ta_finished` does none of the last-kick work (`TACOMPLETE`,
`sTARTData = 0`, TPC flush); the vendor tests the flag in seven places
(`ta.asm:425, 892, 1135, 1136, 2841, 2842`).  The kernel *does* deliver it
(`pvrsgx_render.c:806,874-876`).  **First step is a measurement, not a code
change**: build with `UK_CCBTRACE=1` and read ctlblk word 0x38 at `do_ta`.  If
that does not move it, the next discriminator is the **launch stub** — ours is
`[0]=0x0020000f [1]=0x00000002 … [4]=0x07000305 [5]=0xaf000000`, while the
vendor launches with two `emitpds.tasks.taske` instructions
(`sgx_init.use.asm.preproc:4622,4643`).  Traps **416-420**; the capture's
"SESSION 80 CONTINUATION" sections are the record.

**Also found: `IDXFIFO` wakes mid-hang and LATCHES, and it exists only on the
540** (trap 419).  `CLKGATESTATUS` sampled 7× at 0.3 s through the whole hang is
`0x001000a0` at t=0 then `0x001800f0` at t=1…6; the wake set over idle is
{MTE b4, VDM b6, **IDXFIFO b19**}, TE never wakes, and the driver's reset
restores it bit-identically.  IDXFIFO is the index FIFO — the VDM's first read
of a draw — and **the SGX545 header does not mention it once**, so it is the one
unit this 545-derived port was written without.  `USE0_SERV_EVENT` also climbs
through the hang (`0x10bdb` → `0x10c11`) while USE1 idles, i.e. the EDM is alive
and the *render* is what is stuck.

**Two corrections landed in the same session (traps 417/418).**  (1)
**`EVENT_STATUS2 = 0x10` is non-discriminating** — it reads `0x10` on an *idle*
driver and through every path, verified by disassembling our own image (zero
stores to word 70 `EVENT_STATUS2`, seven to word 69 `HOST_CLEAR2`), so
**session 79's "the TA task STARTS" is not supported by that bit**; read it as
"the host delivered the kick and the µkernel consumed it".  What still shows the
VDM running: `CLKGATESTATUS` (VDM/MTE/UCACHEL2/USE0 awake), the VDM/TE
register block, `VDM_CTRL_STREAM_BASE = 0x42000`.  (2) The 540 header **names**
what our code called "unnamed" — `0x200` = `EUR_CR_VDM_START` (and there is no
`VDM_TASK_KICK` on this core, so `VDM_START` *is* the TA kick), `0x428` =
`EUR_CR_ISP_START_RENDER`, `0x694/0x698` = `EUR_CR_DPM_TASK_STATE`/`_CONTROL`
(`CLEAR`=2), `0x684/0x680` = `EUR_CR_DPM_TASK_TA_FREE`/`_3D_FREE` (`LOAD`=1).
Checked against the vendor and **matching**: the `TA_TE` register order, the
17-word `SGXMKIF_TAREGISTERS`, `dpm_load`'s CLEAR write + `0x240` CLEAR-wait,
`dpm_freelist`'s LOAD/ack shape.  The dumped **state-load programs decode clean**
as our own `state_block()` records.  Comments corrected; the wrapped firmware
rebuilds byte-identical (`744b072d…`), so nothing was re-deployed.

**Bench**: region 0 `0x02C1DDC2` (no flash), region 1 `20a5edd3…`, hd3 the
session-71 rebake.  Live firmware **`kick16tail`** (`744b072d…`); preserved
beside it `.kick15pds` (`24322c2a…`), the earlier variants and **`.working` =
kick10 `3fbbd11b…`** as the revert.  Module `1a2949ab…` unchanged
(`.pre-render` = `.working` = `10c6f435…`).  `/tmp/powervr_sgx_frame`
`1177fafd…` (session 79's dump restored + the state-program extension), with
`.old79` and `.s80base` kept.  `BOOTCTR_FCTRY 0x20` (read from
`/var/log/dmesg`: `pbrpmb: topup: … = 20000000`; the live dmesg ring had
wrapped — trap 390).  region 0 re-verified this session from the tracked file:
CRC `0x02C1DDC2`, magic `0xD7C82D1F`, sha256 `70474c01…`, 10 450 520 B;
region 1 re-hashed **live** (64 MiB at raw `0x29000000`) =
`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`.
hd3 is `/dev/loop0` ext4 **rw**, 56.5 G, 935.7 M used.  **`wlan0` UP** with a
DHCP lease (`192.168.0.232/24`) — it re-associated after the GPU resets, just
slowly (an earlier "it will not re-associate" reading in this same session was
premature and is corrected here); `usb0` `169.254.0.1/16` UP, SSH works;
desktop **llvmpipe** (DECISIONS §119), untouched.
**Trap 390 note:** the `open microkernel kick16tail` line had wrapped out of
dmesg by the close, so the live firmware is identified by
`md5sum /lib/firmware/powervr_sgx/sgx540_ukernel.bin` = `744b072d…`.

## Previous state — 2026-11-27 (session 79)

**THE FIRST RENDER JOB WAS SUBMITTED, CONSUMED BY THE MICROKERNEL, AND ITS
PRECISE FAILURE POINT IS MEASURED: the TA task is kicked and STARTS
(`EVENT_STATUS2 TRIG_TA` latches at the driver's timeout) and never finishes —
no TA_FINISHED, and it wrote nothing (no region headers, no tail pointers,
BIF_FAULT 0).**  The render job type is wired (module `85fe59a2…`:
`sgx540_render/ta_kick/transfer` carry the sgx545 command tables verbatim and
`.supported = true`, `pds_row_bytes = 16`; the job-types query now advertises
RENDER + TRANSFER, the suite reads 31/50), the null-job family still passes
(640 µs; 600 jobs/120 ms, resets 0), and THREE SGX545-shaped µkernel bugs were
found and fixed on the way (traps 413/414): the 0x138 invalidate-done masks
(0x1f → per-request 0x03/0x05), the OTPM OP bit 3 (545-only), and the STATUS2
mem-clear wait (545-only, compiled out on the 540).  Four firmware builds
(`kick11wl/kick12inv/kick13inv/kick14otpm`, all gated, SGX545 golden
byte-identical) with UK_WAITLOG naming each stuck wait site; the campaign is
in `docs/captures/sgx540-first-render-2026-11-27.txt`.

**Next: the VDM control-stream record formats and the client state-load
PDS/USE programs against the 540's encodings** (the 0xb14 method on the
stream).  The continuation (boots 6-7) fixed two more µkernel registers from
the vendor binary's write-set diff (the DPM PDS-page threshold is 0x614 on
the 540, not the 545's 0x668; no free-list mode selector — kick15pds
`24322c2a…`), extended the driver's status dump with the TA/VDM/DPM
registers (module `1a2949ab…`), and measured the mid-hang state: the TA
registers are programmed correctly, the VDM/MTE/UCACHEL2/USE0 are clocked
awake, the TE never starts, the DPM allocates zero pages, no BIF fault, and
the vendor's TA register block matches ours field-for-field.  Known-bogus
in our TA_TE tail, unfixed: cmd+0x2a4 (rt_flags) → 0x230
MTE_OTPM_CSM_FLUSH_BASE, and the SGX545-only register tail (0x2a8,
0x2b0-0x2d4, 0x324, 0x364-0x374, 0x520, 0x74c).

**Bench**: region 0 `0x02C1DDC2` (no flash all session), region 1
`20a5edd3…` (re-hashed live at the wrap-up: `dd` 64 MiB at raw
`0x29000000`), hd3 the session-71 rebake, `BOOTCTR_FCTRY 0x21` read fresh at
the wrap-up (`pbrpmb: topup: … = 21000000`, above threshold, no write; the
session's ~10 boots each spent one unit and the top-up fired during the
campaign — self-maintaining as designed).  Live firmware `kick15pds`
(`24322c2a…`, instrument: kick10 flags + UK_WAITLOG + the four fixes),
preserved: `.kick14otpm/.kick13inv/.kick12inv/.kick11wl/.kick10live` and
`.working` = kick10.  Live module `1a2949ab…` (render wiring + the extended
status dump), `.pre-render` = `10c6f435…` (= `.working`, the revert) and
`.predumpregs` = `85fe59a2…`.  `/tmp/powervr_sgx_frame` (`efaefc61…`, with
the VDM-stream dump) + `/tmp/powervr_sgx_test` on the ext4.  `wlan0`
re-associated between boots (the GPU resets take it down); usb0 up.

## Previous state — 2026-11-27 (session 78)

**THE OPEN MICROKERNEL TAKES AND COMPLETES JOBS.**  `null job signalled in
946 µs`, `600 null jobs in 91 ms`, **zero GPU resets** for the whole uAPI
suite, the CCB ring draining (`issued 615 consumed 615`), host interrupts
delivered, the tick counter and entry counters climbing continuously.  **The
fix was ONE BIT: `EVENT_PDS_INFO` (0x0a70) had `USE_PIPELINE = TOGGLE`
(round-robin between the two USE pipes); the vendor's derivation is
`USE_PIPELINE_0`.**  Under round-robin the event tasks alternated pipes and a
stuck pipe blocked the toggle forever — the one-dispatch-then-stuck
signature.  Report **281**; the full campaign (16 boots) is in the capture
`sgx540-kick-entry-counter-2026-11-27.txt`.

**How the one bit was found** (every instrument proven first — DECISIONS
§116): the tick counter needed a **GPU-side seed** (the GPU's initial view of
the control-block tail is not the CPU's zeros — the old counter read
0xffffffff and wrapped to 0; trap 409); "4 fetches" was **double counting**
(trap 410); the negatives were re-run correctly (DMS_AGE no effect; the emit
with the vendor's operand derivation — session 76's negative was garbage
operands; `UK_NO_PHAS` — the vendor's image has no `phas`; the DOUTU
task-control words fixed to `MODE_PERINSTANCE` — kept, no effect alone); the
launch-script diff was completed and **`CACHE_CTRL = 0x0000ffff` — the
vendor's own value — breaks event dispatch entirely** (bisected; trap 411;
not written).

**What still fails**: 30/50 on the uAPI suite — the failures are SGX545-shaped
test expectations (core_id 0x0115, va_bits 32, heap base 0x3e000000; our core
is 0x0114 / 28-bit), so `vm_map` at 32-bit addresses correctly refuses.  The
suite needs its addresses parametrized by `va_bits`.  No render/transfer job
submitted yet — the TA/3D register tables (hypothesis) are the next mountain
toward an actual frame.

**Bench**: region 0 `0x02C1DDC2` (no flash all session), region 1
`20a5edd3…`, hd3 the session-71 rebake.  `BOOTCTR_FCTRY 0x28` (the top-up
fired during the heavy rebooting — self-maintaining).  **The working pair is
preserved AND live**: firmware `sgx540_ukernel.bin.working` = `kick10`
(`3fbbd11b…`), module `powervr_sgx.ko.working` = `10c6f435…`.  Preserved
beside them: `.kick2w/.fix1w/.tick2/.before-hostirq` firmware variants
(**`.kick8w`/`.kick9w` are not on the unit** — corrected session 79) and module
`.pre-doutu a2656c72 / .prelaunch 127a5fad / .pre-loopback be02c71f /
.dmsage be3d4b35 / .predump 801d08a5 / .pre-doorbell 94eaea61`
(hashes corrected session 79 against the unit's md5sums).  `card1` = `powervr_sgx` (`open microkernel
kick10`), desktop llvmpipe, `wlan0` **UP** (re-verified live, session 79: it
has a DHCP lease again — the report-281 "down" reading was mid-session), usb0 up.

## Previous state — 2026-11-27 (session 78, mid-session, before the USE_PIPELINE fix)

The pre-fix snapshot: the dispatch happened exactly once per microkernel life
(the launch's init pass, then the FIRST timer edge); the tick counter had just
been fixed with the GPU-side seed; the launch-script diff was complete with
CACHE_CTRL identified as load-bearing.  Full detail in the capture
`docs/captures/sgx540-kick-entry-counter-2026-11-27.txt` (boots 1-13) and
report 281.  Superseded by the current state above.

## Previous state — 2026-11-27 (session 77)

**HANDOFF §0b is answered, and broader than it asked: the kick entry is never
entered, and NO dispatch source works after the launch — the EDM fetched the
event program twice during launch and never again, for any trigger.**  The
re-instrumented kick counter (control-block word 0x3f, the `kick` entry's first
instruction, mechanically verified free) reads **0 across eight job submits
that each cost a GPU reset**; the timer's b29 stays latched while the entry
stays 2 and the tick counter stays 0; and the session-76 wrap-up's `relaunch`
node already showed re-writing `EVENT_KICK2` itself does not re-fetch.  Report
**280**; traps **406–408**; capture
`docs/captures/sgx540-kick-entry-counter-2026-11-27.txt`.

**Two instrument corrections fell out, both of the trap-403 family:**

* The `UK_ENTRYLOG` STATUS-snapshot store has **never worked** (in `fix1`
  too): it runs `limm r5, #0x39` — bytes — where its own comment says
  "word 0x39 → 0xe4", so the store lands misaligned and word 0x39 has read 0
  in every dump of every build (trap 406; found by disassembling the image).
* **"One init pass and one dispatch pass, and the dispatch pass is the
  timer's" is withdrawn in its second half — there is no dispatch pass.**  The
  `tick(0x2c) = 1` readings of sessions 75–76 are misparse candidates:
  control-block **word 0x2a reads 1** on every boot (writer still unidentified
  — nothing in the image stores there, the driver memsets the block), 0x2a is
  the 3rd word of dump row 6 while 0x2c is the 5th, and a word-index parse
  reads tick = 0 on every session-77 boot.

**The doorbell read-back is not evidence on this silicon (trap 407):** the new
`ccb_write()` sampling (8× after the write) and the launch-kick control both
read all-zero — even the provably-landing launch kick never shows `EVENT_KICK`
NOW in a read-back.  A self-clearing register needs a landing control.

**The complete dispatch-register dump (now in `status`) measured the never-
written ones:** `DMS_AGE = 0` (the vendor's launch writes
`ENABLE | PVRSRV_SGX_MAX_DMS_AGE`; the value is underivable from the DDK 1.8
drop), the **PIXEL event-PDS pair entirely 0** (`0x0a5c/0x0a60/0x0a64`),
`EVENT_PDS_ENABLE2 = 0`, `EVENT_KICK1/KICK3 = 0`.  The next candidates are the
launch-script registers the driver never writes — **`DMS_AGE` first** (a stuck,
never-completed launch task with aging disabled would block every later
dispatch, which is exactly the observed shape), then `PDS_DMS_CTRL2`/
`USE_G0/G1`/`USE_CTRL`/`USE_MOE`/`USE_CODE_BASE`.

**Bench at the close (boot 3, read on the unit):** region 0 **`0x02C1DDC2`**
(no flash this session), region 1 **`20a5edd3…`**, hd3 = the session-71 rebake
`5d3eac8f…` live as `/dev/loop0` ext4 rw.  **`BOOTCTR_FCTRY 0x23`** read fresh
on boot 1; boots 2–3 cost one unit each (0x22/0x21 expected — **not yet
re-read**; read `dmesg | grep pbrpmb` on the next boot).  Kernel `7.3.3`.
`card1`/`renderD129` = `powervr_sgx` running **`open microkernel kick2`**
(`12847879…`, the kick-entry instrument), `EDM init: event status
0x20000000, BIF int 0x8000`, `microkernel started`, `BIF_FAULT 0`;
`card0`/`renderD128` = `omapdrm`.  Module `powervr_sgx.ko` = **`ea10d582…`**
(the kick instrument ride-along: the `doorbell` node, `ccb_write`/launch-kick
sampling, and the six new `status` registers), with `.pre-doorbell`
(`94eaea61…`) and `.predump` (`801d08a5…`) preserved; firmware variants beside
the live file: `.fix1w` `f468a71d…`, `.kick2w` `12847879…`, `.tick2`
`7b44b33a…`, `.before-hostirq` `12f12abb…`.  Desktop llvmpipe; panel
`bl_power` 0; **`wlan0` DOWN** (the GPU resets take it over — the session-76
caution); `usb0` `169.254.0.1/16` up; `/tmp/powervr_sgx_test` on the ext4.

## Previous state — 2026-11-26 (session 76)

**The SGX interrupt reaches the CPU; five defects fixed; the entry counter**
**corrected** (word 0x1c was `CLEANUP_DEFER_CT`; on word 0x07 the program is**
**fetched twice).  Full snapshot moved to
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md); its
"dispatch dead after the launch" conclusion was superseded by report 281
(`EVENT_PDS_INFO`'s `USE_PIPELINE` bit).

## Previous state — 2026-11-26 (session 74)

**The open SGX540 microkernel started and a NULL job printed `1/1 passed`; a
running EDM was the open question.**  Superseded by session 75, which showed that
the `1/1 passed` was the driver's own 2 s timeout, and then by session 76, which
found that the interrupt had never reached the CPU and **corrected session 75's
"entered once and never again"** — the corrected counter reads two fetches.  Full
snapshots:
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
(`## Previous state — 2026-11-26 (session 74)` and `… (session 75)`); its report
is 277, with two figures withdrawn by 278 and one more by 279.

## Previous state — 2026-11-26 (session 73)

**The open SGX540 port reached hardware: the driver binds and identifies the
core, and the first microkernel builds.  The next blocker is the microkernel's
list-0 / PD-table path.**  Superseded by session 74, which gave it that path;
the full snapshot is in
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
(`## Previous state — 2026-11-26 (session 73)`).

## Previous state — 2026-11-26 (session 72)

**The Kumo/WPE WebKit experiment ran and is a proven negative: the engine is on
the SGX, but the PowerVR GBM backend cannot export dmabufs, so the page never
composes.**  Full snapshot in
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
(`## Previous state — 2026-11-26 (session 72)`).

## Previous state — 2026-11-25 (session 71)

Superseded; the full snapshot is in
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
(`## Previous state — 2026-11-25 (session 71)`).

## Previous states

* **sessions 61-70** (2026-11-16 … 2026-11-24) — moved to
  [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md) at the
  session-79 wrap-up (session 61 the ring method and its withdrawal, 62-63
  the SMP bring-up and the fast chainloader, 64-66 the dual-core/MUSB
  campaign, 67 the mailbox fix and the CPU affinity find, 68-69 the GPU
  client path and the TILER/pitch fixes, 70 the desktop on the GPU).
* **session 60** (2026-11-16) — the `epitaph` panel fixed (r10005), the drawer,
  the llvmpipe swap latency, and the one-core 400 MHz state.  The full snapshot
  is in [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
  (`## Previous state — 2026-11-16 (session 60)`).
* **session 59** (2026-11-16) — the root became writable and grew to 56.5 G,
  SSH came back (kernel `#77`, region 0 `0x294F8E36`), the touch position ghost
  was fixed (kernel `#74`), the eMMC cache-flush item was closed by measurement,
  and wvkbd fixed the OSK repeat.  The full snapshot is in
  [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
  (`## Previous state — 2026-11-16 (session 59)`).
* **session 58** (2026-11-16) — the root became writable and grew to 56.5 G,
  SSH came back (kernel `#77`, region 0 `0x294F8E36`), the touch position ghost
  was fixed (kernel `#74`); eMMC flush first isolated.  Full snapshot at git
  commit `00228e4` and `docs/sessions/session-58.md`.
* **session 57** (2026-11-16) — apps/background, the touch release fix (kernel
  `#73`), the audio diagnostics gated and the idle suspend removed; a position
  ghost remained.  The full snapshot is in
  [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
  (`## Previous state — 2026-11-16 (session 57)`).
* **session 56** (2026-11-15) — catacomb runs on the SGX540 (the smithay GLES2
  fallback), the Munin Y axis is fixed, and the SGX driver is vendored; region
  0 `0xAB899C49`, hd3 `89399744…`.  The full snapshot is in
  [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
  (`## Session 56 snapshot`).
* **session 55** (2026-11-15) — the read-only hd3 + overlayfs
  Nura root booted (region 0 `0xA8F0F30C`, hd3 `1fcf0cb0…`), the eMMC stall
  left the boot path, and the SGX540 kernel driver bound
  (`pvrsrvkm 56000000.gpu`) with the pvrports userspace running EGL/GLES 2.0
  (`PowerVR SGX 540`).  The full snapshot is in
  [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md).
* **session 54** (2026-11-15) — pmbootstrap built the Nura root, hd3 was flashed
  at `0x4915` and Nura booted, but the eMMC write stall remounted the root
  read-only; the read-only overlay root was implemented and built (reports
  240–242).  The full snapshot is in
  [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md).
* **session 53** (2026-11-15) — the WL1283 BT core works (a full BR/EDR
  inquiry; the reference's `WL1283.bts` replays 315/315 and makes `hci0`
  register with mgmt), and item 7a (hd3/Nura/SGX) was scoped.  The full
  snapshot is in [`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md)
  (`## Session 53 snapshot`).

The per-session snapshots are in
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md):

* **session 52** (2026-11-15) — the WL1283 WLAN associates (the `ccm`/`ctr`
  modules), the USB link gets its DMA, and the BT core answers HCI (the UART2
  CTS/RTS pads); reports 236/237.
* **session 51** (2026-11-14) — the WL1283 WLAN works: the `-110` loop was the
  chip's ELP sleep (now CAM) and the never-completing scan was the 5-sr
  firmware (4-sr scans); reports 232–235.
* **session 50** (2026-11-14) — the WL1283 enumerates (`CLK32KG`) and firmware
  boots; the interface recovery-looped (reports 230/231).
* **session 49** (2026-11-14) — the blocker measured from both sides, the host
  program excluded, the "silent card" instrument corrected (reports 216–227).
* **session 48 and older** — see the same file.

## Per-subsystem state

| subsystem | state | detail / evidence |
|---|---|---|
| Chainloader image (CRC path) | **working** | 828 B loader at image `+0x800` = `0x80100000`; copies zImage/DTB high, checks the DTB magic `0xEDFE0DD0`, jumps (`r0=0`, `r1=~0`, `r2=DTB`). Report 109 §8.1, 103 §5.2 |
| DRAM / memory map | **working** | 1 GB at `0x80000000`; kernel runs from `0x84000000`-loaded zImage, decompressed to `0x80008000`; DTS comment |
| Kernel self-capture | **working** | DRAM ring at PA `0x88000000` (32 KB) + breadcrumb/event log; `tools/pb_ring.py`, `tools/pb_events.py`. Bootstrap §3 |
| WDT2 | **working — 58.6 s window, 10 s pet (session 31)** | The loader arms `WLDR = 0xFFFC1800` (7.8125 s); the kernel reprograms it to the reference's `0xFFE2B400` (58.6 s) at the late initcall via `WSPR` (`0xAAAA`→`0x5555` stop, write `WLDR`, `0xBBBB`→`0x4444` start), **polling `WWPS`** after each write, and pets every 10 s (`TGR` read→invert→write); fallback 2 s if the readback fails.  Verified on `0xE36C679A` by `WCRR` reload timing (~10 s) and uptime >275 s.  The expected dmesg line is missing on 7.3.3 (printk anomaly).  Report 109 §8.1 + correction; trap 115; decision §38 |
| eMMC (MMC2) | **reads proven; writes healthy — but writers must use large blocks** | `mmcblk1` = MCGAFA 59.4 GiB, `boot0`/`boot1`/`rpmb`; needs the `vemmc` fixed supply for `ocr_avail` (report 109 §9).  Session 16 read a freshly flashed 11 152 064-byte image back **byte-exactly** and matched a pre-flash TabletOS capture (report 134); the MMC2 functional clock is 96 MHz.  Session 17 measured the write path (report 136): the driver has no request-size limit — an O_DIRECT write gives **256 KiB `CMD25`s, 5.5–7.0 MB/s** (4 KiB chunks: 0.93 MB/s), one `CMD13` per request (normal `mmc_blk_card_busy`).  The old 17–32 KB/s was `recv`'s tiny buffered writes plus 4–7 unthrottled `printk`s per request to **fbcon**.  Use ≥64 KiB (ideally 256 KiB–1 MiB) writes with the MMC trace off.  **Session 18: region 1 now holds a bootable Linux root** (32 MiB ext4 at raw `0x29000000`), written through the pre-OS `0xF7` loop (2055 frames) and read back byte-exactly (QNX `dd` and Linux `blk sumb`); it mounts read-only via a loop and its `/init` runs (report 140).  **Session 54 (report 241): the hd3 writable root stalls this path.**  The first ext4 journal/udev write after the 597 MiB bootrom image gives `mmc1: Card stuck being busy! __mmc_poll_for_busy`; the loop write fails, the journal aborts, and ext4 remounts `emergency_ro`.  A later 4 KiB write to scratch hd3 returns `I/O error`; reads are fine.  The region-1 root is **no journal** and stable.  Workaround: read-only hd3 + overlayfs (`CONFIG_OVERLAY_FS=y`); **session 55 (report 243) confirmed it: the overlay boot has no `Card stuck`, no journal abort, the lower `ro without journal` and all writes in the tmpfs upper.**  The eMMC write-latency/cache fix is a separate experiment. |
| USB device + gadget | **working — DMA now actually used (session 52)** | enumerates `0fca:8010`: CDC-ACM (console) + **RNDIS** (network) in one configuration; High Speed (480 Mbps).  **Session 52 (report 236 §7): the RNDIS path had been running MUSB's PIO fallback** — `dma_channel_program()` refuses buffers that are not 4-byte aligned on RTL 2.00 (`MUSB_HWVERS = 0x0800`), and u_ether hands it 2-mod-4 addresses.  Fixed with `musb->g.quirk_avoids_skb_reserve = 1` (RX) and a TX realign in `gether_start_xmit()`: **RX 3.3 → 6.3 MB/s, TX 3.3 → 4.1 MB/s** (raw `nc`).  The RNDIS function's one-frame-per-transfer structure is now the limit; CDC-NCM is the untested next step.  The ACM console is still only ~134 KB/s and **drops bytes when the host blasts** (report 136 §3.3) — do not send multi-MB images through it.  Reports 114, 136, 236 |
| **WL1283 (MMC5)** | **WORKING — associates, leases and passes traffic (session 52); scans (session 51)** | **Session 52 (report 236): the association blocker was the missing `ccm`/`ctr` crypto modules.**  `ieee80211_key_alloc()` allocates a `ccm(aes)` AEAD for every CCMP key; without it the PTK install returns `-ENOENT` and wpa_supplicant mislabels it `WRONG_KEY` (the handshake itself is fine — message 3 decrypts).  `ccm.ko`/`ctr.ko` ship in region 1 and `rcS` modprobes them before the stack: `wpa_state=COMPLETED`, WPA2-CCMP on 5785 MHz at −41 dBm, MCS7/65 Mbit/s, DHCP **192.168.0.212**, gateway and 1.1.1.1 reachable.  A 5 GHz AP needs `iw reg set <CC>` (the world domain marks 5735–5835 MHz `PASSIVE-SCAN`).  The **per-unit NVS** is shipped (`wl128x-nvs-perunit.bin`).  **Session 51 (report 232): the recovery loop was the firmware's ELP sleep.**  The failing transfer is the **FW-status read** — CMD53 to `0x1efc0`, 84 bytes, byte mode, 256-byte block — from the WL_IRQ thread right after `firmware booted`; it fails only once the chip has slept, and the identical read succeeds when it is awake.  Fix: `wl12xx_default_conf.conn.sta_sleep_auth = WL1271_PSM_CAM` (was `ILLEGAL` → ELP).  Verified after a real region-1 flash + reboot: one firmware boot, zero failures, `wlan0` `UP`, debugfs `sleep_auth` 0.  `wl128x-fw-4-sr.bin` is the **shipped** SR firmware (report 235): 5-sr (7.3.10.0.142) boots but panics on the first scan, so `wl12xx`'s floor is lowered to 7.3.5.0 and `WL128X_FW_NAME_SINGLE` names the 4-sr file; both files stay installed.  **WLAN (report 231):** `wlcore`/`wl12xx`/`mac80211`/`cfg80211` + `wl128x-nvs.bin`, the `ti,wl1283` child (`reg = <2>`, WL_IRQ gpio 53), `cap-power-off-card`, and an `mmc-pwrseq-simple` pulsing `WL_EN` (low → 50 ms → high → 120 ms) → firmware `Rev 7.3.5.0.98`, MAC `14:74:11:8f:9c:c3` (the assigned address, patched into the generic NVS; the radio calibration is still default).  **Enumeration (report 230):** the TWL6030 `CLK32KG` 32.768 kHz SLOW_CLK is physical `0xBC`–`0xBE` and was OFF; `CONFIG_CLK_TWL=y` + an enable in `clk-twl`'s probe (~1.9 s, before MMC5 at ~3.0 s) fixes it.  **Remaining (report 235):** the WLAN **associates** and passes traffic (session 52); open and not blocking use are *why* the 5-sr firmware panics on scan (235 §3) and *why* the ELP wake is not honoured (232 §6).  **Session-49/50 negatives (do not repeat):** the reference's MMCHS5 program and WL_EN ordering replayed, the stock-TabletOS diff, the boot-path RE, the clock sweep (reports 217/218/221–229).  The BT half's enable is `BT_EN` = gpio 55 = `GPIO2_23`, held low while the WLAN works (report 216). |
| **WL1283 BT** | **the CORE WORKS — real inquiry; `hci0` now registers with mgmt (session 53)** | UART2 `0x4806C000` = `/dev/ttyS1`, H4 at 115200 8N1; `BT_EN` = gpio 55 = `GPIO2_23` (pad `0x4A10007C` mux 3), pulsed low → 50 ms → high.  **Measured (report 238):** the core answers `HCI_Reset`, reports `hci ver 6` / `lmp ver 6` / `mfr 0x002b` (TI, BT 4.0), and **runs a full BR/EDR inquiry that finds a peer** (`f0:a3:b2:bb:d1:00`, class `0x011c00`), reproducibly.  **The reference's `WL1283.bts` loads 315/315** and moves LMP subversion `0x2b0f` → `0x2b33`; loaded **before** the attach it makes `hci0` **register with mgmt** (0 → 1 controller, negative control both ways) by fixing the `0x201c` reply length.  **Left:** opening the controller — a stray `0x30` byte arrives ~200 ms after the last init reply and the kernel's H4 receiver correctly rejects it as not-an-H4-type (`-EILSEQ` → `Frame reassembly failed (-84)` → `SET_POWERED` `0x05`); the instrumented `h4_recv()` shows it in 6 of 6 runs, but **which side emits it is open** (it never appears from userspace).  Then ship `l2cap`/`sco`/`rfcomm`/`hidp` (not in region 1 yet) and a stack.  **LE is refused by the controller**, though the chip reports BT 4.0 with the LE-supported bit — no known sequence, and impossibility not demonstrated.  The pack survives `HCI_Reset` but not a `BT_EN` power cycle.  Tools in `rootfs/bt/`.  Reports 216/237/238, traps 248–252, DECISIONS §72/§73 |
| **GPIO1 pads / board lines** | **fixed (session 49): three pads were driving GPMC alternate functions** | `0x4A100050` (`gpmc_ad0/1`) and `0x4A100074` (`gpmc_ncs0/1`) were left at mode 0, so pad logic drove GPMC bus lines on a board with no GPMC device while gpiolib could not touch them (trap 228); `0x4A31E058` (GPIO1_31) was unmuxed with its input buffer off.  The DTS now sets mode 3 + pull-down and hogs GPIO1 0/18/28/31 low, so `GPIO1_OE = 0x6FFB1FBA` against the reference's `0x6FFB1FAA` (the missing bit 4 is pad `0x058`'s low half = GPIO2_4, owned by `bridge_pins`, trap 229) and `GPIO1_DATAOUT` is identical.  Image `0x0114FFD3`.  **Not** the WL1283 blocker (card still silent).  Report 220 |
| **Munin touch (CY8CTMA3)** | **FIXED — the position ghost and the lost burst taps are gone (session 58, kernel `#74`)** | I²C2 `0x48072000` = `i2c-1` at `0x65`; `playbook-munin.c` boots the app and maps the 12-bit report through the 1917 `scaling.conf` calib (raw x 172→1108 → 102→922, y 110→658 → 60→540) to 1024×600; IRQ gpio 35 = GPIO2_3 pad `0x056` = `0x410B`, edge-falling, `irq 110` (~174/s idle).  The controller asserts its line for the whole gesture and reuses slots, so the driver re-reads a torn report until the counter parity matches, **keeps polling while the line is asserted (and for 200 ms after the last contact)**, and **holds a new down back one sample when it repeats the slot's previous coordinates within 300 ms**; `irq-gpios` gives it the line level (traps 296/298).  Contacts are separate and fast typing is correct (report 248).  The backspace/enter repeat was squeekboard's, now fixed by wvkbd (trap 299); power/reset GPIO1_14/GPIO4_8 are not driven.  `pb-touchwake.py` wakes a manually blanked panel; auto-blank removed (session 59 — DPMS resume wedges DSI).  Reports 198/247/248/250, DECISIONS §47/§82/§83/§85 |
| **WM8994 audio** | **WORKING — stereo 440 Hz on headphones AND speakers at 48 kHz; diagnostics `dev_dbg` (session 57)** | I²C4 `0x1a` (`0x8994`, revision D); the board machine driver makes `0 [WM8994]: PlayBook_WM8994`.  **Data path (session 46):** the codec's AIF1 is on McBSP3 (the oracle's routing log `AIF 0 Downlink: MM_DL_PORT->MM_EXT_OUT_PORT->MCBSP3`, the live `PCR0 = 0x3`, the PDM pads `0x106/0x108/0x10a/0x10c` = `0x0109/0x0009/0x0109/0x0109`); the card is two ASoC links (`40124000.mcbsp + wm8994-aif1` clocks, `CBC_CFC`; `40126000.mcbsp + wm8994-aif2` data, `CBP_CFP`); the codec is the AIF1 slave, FLL1 locks from our BCLK (`R0x302 = 0x0000`, `R0x732 = 0x6020`, `R0x200 = 0x0011`), no MCLK1; the `omap-mcbsp` channel-layout guard keeps `XCR2 = 0x8041`.  **Speaker (session 47, report 215):** the speakers are on the codec's **line outputs**, so the output stage follows the jack: headphones → HPOUT1 + charge pump (`R0x060 = 0xcc`); jack out → LINEOUT1P/2P (PM3 `0x3cf0`, `R0x01e = 0`, `R0x034/0x035 = 1`, `R0x036 = 0`, `R0x038 = 0x80`, `R0x04c = 0x1f25`, `R0x060 = 0`) with **`spk` (GPIO2_12) driven low** and **GPIO1_15 (the `audio_boost` enable) high**.  **Session 48** removed the `pcm:` ring readback and the `live N:` FIFO dump and re-verified both outputs at DAC1 volume 40: `jack out (speaker)` / `jack in (headphone)`, "done, FLL1 locked", both PCMs `RUNNING`, the full byte count written, `spk` low during the speaker route and high on the headphone route, `boost` high.  Reports 214/215, DECISIONS §59/§60.  **Session 57:** the remaining info-level diagnostics (`omap_mcbsp_dump_reg`, the per-stream `rate/AIF1CLK` and `repair:` lines) are `dev_dbg`, and the PM-QoS remove is guarded, so a failed 48 kHz `hw_params` no longer taints the kernel (trap 294); the 48 kHz rejection itself is open. |
| Userspace (initramfs) | **working, minimal** | `/init` = PID 1, mounts, creates the configfs gadget (**ACM console + RNDIS**, session 48), forks `/console` in the fallback path.  **No auto-reboot since session 15** — PID 1 reboots only on request (the timer spent a `BOOTCTR_FCTRY` unit per iteration).  **Session 28:** after the gadget and the boot-time top-up, `/init` mounts the region-1 ext4 root **read-write**, bind-mounts /dev//proc//sys, chroots and execs `/sbin/init`; with no `/sbin/init` it falls back to the console.  Report 176, session-28 note |
| **USB network + ssh** | **working — commands and interactive sessions (session 48); 2.3 MB/s is the ssh bound, not the USB one** | The gadget carries an **RNDIS** function next to ACM, so the host sees four interfaces and a net device (`enp8s0f3u1i2`, MAC `02:1a:11:00:00:02`); the region-1 `rcS` brings `usb0` up at **`169.254.0.1/16`** and starts **dropbear** listening on `169.254.0.1:22` only.  Key-only auth, host keys shipped, password/PAM/shadow off.  **`tools/pbssh.sh 'cmd'` works**; measured before session 52 at 2.3 MB/s, which is dropbear's cost — the raw path is **6.3 MB/s (host→device) / 4.1 (device→host)** after the session-52 DMA fix, so use raw `nc`/`socat` for bulk copies and ssh for command access.  An **interactive** session works under a real terminal (`script -qec` from this side); an agent's own shell has no tty, so an apparent "closes with no output" is a harness artefact (trap 216).  DECISIONS §62. |
| Userspace (region-1 root) | **working — a real BusyBox userland with ssh, the WLAN stack and the BT stack** | 64 MiB ext4 at raw `0x29000000`; BusyBox 1.36.1 + init + 401 applet links + `pbconsole`/`pbrpmb`/`pbplay`/`pbmix` + `/lib/modules/7.3.3`; boots to `sh -l` on `/dev/ttyGS0` and serves **dropbear on `usb0`**; `insmod`/`modprobe` proven.  Current image: `local/images/rootfs-region1-wl1283-bt.ext4` (sha256 `49e318bf…`, **43 modules** — the sensor/charger/audio set, the wireless stack with **`ccm`/`ctr`**, the seven Bluetooth modules, both wl128x SR firmware files, the per-unit NVS, `iw`, `wpa_*` and the signed `regulatory.db`, session 52).  Earlier: `…-wl1283-final.ext4` (`877c42c3…`, 36 modules), `…-wl1283-assoc.ext4` (`6c2cfb30…`), `…-wl1283-scan.ext4` (`f159a221…`), `…-rndis-ssh.ext4` (`a4e76b18…`) and the plain userland `0xAEDF68D0`. |
| Console | **working** | `help ls cat peek poke kick disp bl i2c i2c16 spi fb kmsg grep blk recv sink blkwr qnx6 rootfs write reboot`; `spi tcon` (low-first) and `spi tconbe` (high-first); `blk info/sum/sumb/rd` is read-only FNV-1a64 over `/dev/mmcblk1` (**`blk info` prints size 0 B — `fstat` bug, see KNOWN-ISSUES**), `grep <substr> <path>` scans any-size text (for `clk_summary`); `sink <len>` measures the link, `blkwr <off> <len> [chunk]` is a timed O_DIRECT write with a deterministic pattern (report 136); `qnx6 [off-hex]` mounts hd3 read-only (report 138); `rootfs [off-hex]` mounts the region-1 ext4 root read-only on `/rootfs` (report 140); argument limit 24.  `pb_reg` op set is now `w a:v` / `r a` / `t a` (16 reads, re-arm) / `u a` (16 reads, no re-arm) / `d from:to` (range dump) / `v` (video liveness).  Every hardware access forks with a bounded wait |
| QNX6 read access (hd3) | **working, read-only** | `CONFIG_QNX6FS_FS=y` + console `qnx6 [off-hex]`: a read-only loop over `/dev/mmcblk1` at raw **`0x49000000`** (superblock `0x49002000`) mounted qnx6 on `/mnt`.  Verified on `0xFC77CD47`; the old `0x48F00000` offset gives `wrong signature (magic)` from the driver.  Report 138 |
| **SGX540 / PowerVR** | **WORKING — catacomb composites on the GPU (session 56)** | The `openpvrsgx-devgroup` 7.3 driver (DDK 1.17.4948957) is in-tree and bound (`pvrsrvkm 56000000.gpu`); `catacomb` 1.5.0 runs with a smithay 0.7.0 GLES2 fallback (`GL_EXT_unpack_subimage` absent → per-row/full-row uploads) and maps `libGLESv2_PVR_MESA`/`libsrv_um`/`libusc`/`pvr_dri.so` (no `swrast`); `squeekboard` composites.  The OSK key-press path still janks (open).  The driver is vendored at `kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz`.  Report 246. |
| DSS / DISPC via omapdrm | **working — and the core clock is now right** | `/dev/dri`, `/dev/fb0`, `card0-LVDS-1` connected+enabled, `LINE_STATUS` advancing (37 lines/ms), GFX overlay scanning the painted buffer.  The DSS functional clock, which is the DISPC's **core** clock, was left at 48 MHz by the boot chain while the pixel clock is 50.4 MHz — that was the last display defect.  `dss_probe()` now asks the PER PLL for the reference's rate and gets **96 MHz**.  **Session 18:** the boot-time `pb` bridge-read probes are behind `pb_probe` (default **off**), so a normal boot has **no DSI CIO errors**; the DSS rate-mismatch WARN is gone and the real rate is recorded (report 142).  Report 133 §2/§3 |
| DSI1 link | **byte-identical to the reference, PLL included** | `DSI_CTRL = 0x00EAEF9D`, `CLK_CTRL = 0xA0346005`, `TIMING1 = 0x79190999`, `TIMING2 = 0x7FFF7FFF`, `VM_TIMING1/2/3`, `CLK_TIMING = 0x00000E0B`, `VM_TIMING7/8`, PHY, PLL `CFG1 = 0x14A5E8BE` / `CFG2 = 0x00056000`.  All re-read live in session 15. Reports 127 §4, 132 §6 |
| TC358764 bridge | **programmed; configuration now identical to a working system** | The whole 353-register map was read from **TabletOS with its display working** (`tools/pbdsi`) and diffed against ours.  After fixing `VP_HTIM1/2` (§ below) only four registers differ, three of them live status/counters.  `IDREG = 0x00006500`, `LV_CFG = 1`, `LV_PHY0 = 0x0004C02D`, `VP_HTIM1 = 0x00780001`, `VP_HTIM2 = 0x00760400`, `VP_VTIM1/2`, `VFUEN` self-clears. Report 132 §2/§5/§6 |
| Bridge **reads** | **reliable — with `PPI_TX_RX_TA = 0x00040006`** | The value is latched by `PPI_STARTPPI (0x0104)`, so it must be right **in `pb_bridge_seq`**.  Boot with `4` → 4/8 at boot, 8/16 sampled; boot with `0x00040006` → 8/8 and 16/16.  Live writes after boot change nothing.  The VC re-arm does not affect the rate. Report 132 §3 |
| Backlight (LM3532 @ `0x38`) | **working** | binds, `bl_power = 0`, brightness 255; gate is `GPIO2_16`. Report 120 |
| Panel TCON (MCSPI4) | **working — sent automatically at bring-up** | The 9-word Hitachi table is sent by `/init` right after the display comes up (high byte first, 450 kHz, 100 ms after words 0/2/last), matching the reference's own order (`winch_lcdctl 0x193c4`).  Without it the panel stays black even with the bridge programmed. Report 133 §3/§7 |
| Panel identity | **Hitachi (definitive)** | on TabletOS: `GPIO6_DATAIN = 0x00010800` (bit 16 = 1), slog `LCD is Hitachi`.  Report 127 §1 |
| **Image on the panel** | **WORKING** | With `0x8C146805` (and the same source as `0x068C867F`) the panel shows a clean, stable image: solid white, solid red, and the kernel console as legible text.  The three necessary fixes were the bridge delivery (VC0/HS null packet), the LVDS porches + TCON table at bring-up, and the DISPC core clock. Report 133 |
| QNX oracle tool | **`tools/qnx-dsiread.c` → `tools/pbdsi`** | Reads any TC358764 register over DSI from a TabletOS user process (generic read request `0x24` on hw VC1, BTA, RX FIFO pop; response is a generic long read, DT `0x1A`).  Read-only.  This is how the reference values in this document were obtained. Report 132 §2 |
| Kernel patch + config | **7.3.3 (session 67 export)** | `kernel/patches/0001-playbook-winchester-7.3.3.patch` is **9 136 lines / 67 files**, sha256 `d19adff8…`, 0 rejects / 67/67 identical against pristine 7.3.3.  Session 67 adds `drivers/usb/phy/phy-twl6030-usb.c` + `drivers/phy/ti/phy-omap-usb2.c` (the comparator lifetime fix) and restores the **stock `omap_musb_set_mailbox()` call** in `omap2430.c` (mutex kept); the board DTS moves to `panic=0`.  Session 65 added `drivers/usb/musb/omap2430.c` (device-mode-only enable + `set_mailbox_lock`), the DSI-init TCON hook in `dsi.c`, and the board DTS without `maxcpus`; the session-62/63/64 markers, the `head.S` `CRR` stamp and the `MINI4x6` font link are not in it.  Session 58 fixes the Munin touch position ghost (`playbook-munin.c`: poll while the line is asserted + the fresh-down confirm; the board DTS gains `irq-gpios`; report 248).  Session 54 makes the `PB*` prints `pr_debug` (config `CONFIG_DYNAMIC_DEBUG=y`, `CONFIG_OVERLAY_FS=y`); the rebuilt image is `0xE84693A1` (built, not flashed).  Session 52 adds `drivers/usb/musb/musb_gadget.c` (the `quirk_avoids_skb_reserve` flag) and `drivers/usb/gadget/function/u_ether.c` (the TX realign); the 40 MHz experiment in `wl12xx/main.c` was reverted and is not in the patch.  Session 51 added `wl12xx/main.c` (CAM + the 4-sr firmware name) and `wl12xx.h` (the SR floor 7.3.5.0).  Session 49 added the report-220 board-DTS GPIO1 pad fix and `arch/arm/Kconfig.debug` (missing from every export since session 30 — the tree walk found it, trap 211 class).  Session 48 retires the two diagnostic blocks and adds `sound/soc/ti/omap-mcbsp-priv.h`, which every export since session 41 had omitted although `omap-mcbsp.c` reads the fields it declares (trap 211 — the patch could not compile from pristine until now).  Session 47 added the speaker path (line-output route, `spk`/`boost` GPIOs, the `disp-en-12-hog` removal); session 46 the `&l4_abe` ABE-refclk assignment, the E5 clock-role change, the McBSP3 two-link card and the `omap-mcbsp` channel-layout guard; session 39 the board machine driver (`sound/soc/ti/playbook-wm8994.c`, Kconfig/Makefile), the `wm8994-core.c` runtime-PM quirk and the board `sound` node/codec clocks, and it restored `drivers/input/touchscreen/{Kconfig,Makefile}`, which the 48-file export had silently omitted (trap 154).  Config: `kernel/winchester-7.3.3.config` (SMP, `CONFIG_NR_CPUS=2`, no `ARCH_MULTI_V6`; includes `CONFIG_CLK_TWL=y`, `CONFIG_CHARGER_ISL9519=y`, `CONFIG_TOUCHSCREEN_PLAYBOOK_MUNIN=y`, `CONFIG_KERNEL_XZ=y`, `CONFIG_SND_PCM_OSS=m`, `CONFIG_SND_MIXER_OSS=m`).  The 6.15.11 patch (`5 703 lines / 34 files`) stays as the bisect reference; it is **incomplete** — it omits `cm3217.c`, `leds-fan5702.c`, `pbmon-pair.h`, `pbmon-page.h` and their Kconfig/Makefile lines (trap 106) |
| **ISL9519 charger** | **WORKING under Linux (session 31)** | I²C1 `0x48070000`, slave `0x09`; VendorID `0x0049`, DeviceID `0x0003`.  `isl9519.c` (built-in, DTS `charger@9`) sets the four registers in RIM's order with the masked fields and refreshes every 5 s.  Measured **+358 → +397 mA**, 3.775 → 3.794 V, capacity 8 → 9 %, `Charging`; still on at 197 s (watchdog).  Registers read back `0x14=0x0280`, `0x15=0x1070`, `0x3E=0x0D00`, `0x3F=0x0180`.  Report 183 |
| TWL6030 BCI | **probes after the session-31 fix; NOT the board's charger** | `twl6030_charger` probes with the `simple-battery` profile and sets `CONTROLLER_CTRL1=0x10`, `VOREG=0x21`, `VICHRG=0x08`, `CINLIMIT=0x09`, but the stock OS leaves the whole block at bootloader reset values — it charges through the ISL9519.  The BCI node/modules are inert; `twl6030_usb` reports `ONLINE=1`, VBUS 4.81–4.91 V |

## Current images

The unit table below is authoritative for what is on media.  The durable record
is the CRC and what it demonstrated, **not** the file.  **Retention rule
(operator, session 70):** keep the **latest dual-core image**, the **last working
single-core image**, the **read-back instrument**, and the **freshest hd3
filesystem** — everything else is rebuildable from the recorded CRC and is
deleted rather than accumulated.  All QNX assets (`*.ifs`, `*.rcfs`, `*.ufs`) are
kept regardless: they are the way back.  `LOCAL-PAYLOAD-INVENTORY.md` records
what was deleted and what remains.

**Only five kernel images are retained** (session-70 cleanup): the current
dual-core `0x3547D613` (in `boot/`, tracked by name), the single-core
`0x8B83421F`, the read-back instrument `0x5BBCD22E`, and the two fallbacks
`0xC9FEE2D1` / `0xC675E206`.  **The table
below is a historical record of what each image demonstrated — most of those
files are no longer on disk.**  A CRC is the durable artefact; the file was
rebuildable and was deleted (`LOCAL-PAYLOAD-INVENTORY.md` §7).

| image | base | role |
|---|---|---|
| `0x3547D613` | 7.3.3 | **current region 0 — ARMv7 dual-core, stock MUSB mailbox** (session 67: 10,448,868 B, `#109 SMP`, `-march=armv7-a`, no `maxcpus`, inert `console=ttyGS0`, **comparator lifetime fix**, `panic=0`; 3/3 clean dual-core boots, gadget bound) |
| `0xC9FEE2D1` | 7.3.3 | session-65 region 0 — `0x9F74BC` B, `#105 SMP`, device-mode-only mailbox workaround, `panic=10` (known-good fallback; 6/6 boots, 376 s soak) |
| `0x158D8A85` | 7.3.3 | session-65 ARMv7 base (`0x9F74A8` B, same kernel/DTB without the console bootarg; 6/6 clean boots) |
| `0x19E24D8F` | 7.3.3 | **rejected** session-65 mutex experiment — stock `omap_musb_set_mailbox` with a glue mutex still panics on dual-core (`panic=10` loop) |
| `0xBEF06B78` | 7.3.3 | session-65 mutex build that booted single-core (DTB still had `maxcpus=1`) |
| `0xC675E206` | 7.3.3 | session-64 dual-core image — the device-mode-only mailbox fix (known-good fallback; used to recover the panic loop) |
| `0x294F8E36` | 7.3.3 | earlier region 0 — read-write root + SSH + grown FS (session 58: `0x9E0980` B, `boot/chainloader/kernel.img` sha256 `f0738625…`, kernel `#77`: mounts hd3 rw, installs dropbear, `barrier=0` + write-through, one-shot `resize2fs`) |
| `0xED58EF36` | 7.3.3 | previous region 0 — the touch position-ghost fix (session 58: `0x967CE0` B, sha256 `c67b75c5…`, kernel `#74`) |
| `0xB9DD91E3` | 7.3.3 | previous region 0 — the touch poll-on-touch fix (session 57: `0x967398` B, `boot/chainloader/kernel.img` sha256 `5ac47496…`, kernel `#73`) |
| `0x23D88CBD` | 7.3.3 | session-57 experiment — both-edge IRQ (no interrupts, touch dead; trap 297; `0x967800` B) |
| `0x373674A4` | 7.3.3 | session-57 experiment — the `PBTS` trace kernel (`0x967AA8` B) |
| `0xA544A731` | 7.3.3 | session-57 first touch fix — the parity re-read (`0x967CB0` B) |
| `0xAB899C49` | 7.3.3 | previous region 0 — the overlay init with `&sgx_module` and the Munin Y fix (session 56: `0x9676A0` B, sha256 `c37ee2fe…`, kernel `#69`; `local/images/kernel-0xAB899C49-touch.img`) |
| `0xA8F0F30C` | 7.3.3 | previous region 0 — the overlay init with `&sgx_module` (session 55: `0x967880` B, sha256 `fb9905f3…`, kernel `#68`; `local/images/kernel-0xA8F0F30C-sgx.img`) |
| `0xE85217E5` | 7.3.3 | previous region 0 — the overlay init without SGX (session 55: `0x9662A4` B, sha256 `fbeb6df0…`; kernel `#67`; `local/images/kernel-0xE85217E5-overlay.img`) |
| `0xE84693A1` | 7.3.3 | **built, NOT flashed** (session 54: the PB prints `pr_debug`/dyndbg, `PBREQ`/`PBIRQ` behind `pb_trace`; `CONFIG_DYNAMIC_DEBUG=y`, `CONFIG_OVERLAY_FS=y`; `0x967A94` B, sha256 `663348d0…`; `local/images/kernel-0xE84693A1-quietpb.img`) |
| `0x060B25F2` | 7.3.3 | previous region 0 (session 54: `ROOTFS_RAW_OFF=0x49000000`, the `lstat` hand-off, read-write root; `0x939D04` B, sha256 `b548ec6c…`) |
| `0x8B709950` | 7.3.3 | session-54 intermediate (`ROOTFS_RAW_OFF=0x49000000` with the old `access()` hand-off; `0x939D5C` B, sha256 `835fa863…`) |
| `0xDD66D8C3` (readback) | 7.3.3 | the session-52 image, read back before the hd3 switch and CRC-verified (`local/images/kernel-0xDD66D8C3-readback.img`, sha256 `06e61587…`) |
| `0xDD66D8C3` | 7.3.3 | session 52 (the UART2 **CTS/RTS pads** — the BT core answers HCI; `0x939E4C` B) — no longer current region 0 |
| `0x50CD2A48` | 7.3.3 | session-52 (the musb HSDMA fix — `quirk_avoids_skb_reserve` + the u_ether TX realign; `0x939E3C` B) |
| `0x5C37F181` | 7.3.3 | session-52 intermediate (the TX realign, with the one-shot `PBDMA` diagnostic still in) |
| `0x5A7F15D8` | 7.3.3 | session-52 intermediate (the RX quirk + the diagnostic) |
| `0x9712A086` | 7.3.3 | previous region 0 (session 50: the CLK32KG fix + the `ti,wl1283` child, `cap-power-off-card` and the pwrseq; kernel `#60`) |
| `0xF64A680D` | 7.3.3 | session-50 intermediate (`+cap-power-off-card`; the second firmware boot still failed) |
| `0x53F7F97B` | 7.3.3 | session-50 intermediate (`+ti,wl1283` child) |
| `0x69CDAC94` | 7.3.3 | session-50 first fix (`CONFIG_CLK_TWL=y` + `clk32kg` enable; the card enumerates) |
| `0x17C2E119` | 7.3.3 | previous region 0 (session 50: the session-49 tree rebuilt after the reverted experiments; kernel `#59`) |
| `0x91E22899` | 7.3.3 | session-50 experiment (the slow-identification-clock test: `f_min=100000` + the archived `PBX`/`PBIRQ`/`PBCMD` trace; kernel `#58`) |
| `0xBAFD9B3B` | 7.3.3 | previous region 0 (session 49: the session-48 tree + report 220's GPIO1 pad fix; kernel `#57`) |
| `0x0114FFD3` | 7.3.3 | session-49 experiment (the GPIO1 pad fix, kernel `#51`) |
| `0x71A79419` | 7.3.3 | session-49 intermediate (the session-48 tree rebuilt after the WL1283 experiments were reverted; kernel `#50`) |
| `0x12C8C320` | 7.3.3 | previous region 0 (session 48: the RNDIS + dropbear initramfs; kernel `#45`) |
| `0xAD85DF0F` | 7.3.3 | previous region 0 (session 47: the speaker path — line outputs, `spk`/`boost` GPIOs, `disp-en-12-hog` removed; kernel `#44`) |
| `0xF8BADFF3` | 7.3.3 | previous region 0 (session 46: McBSP3 two-link card, kernel `#42`) |
| `0xE5E2AEAF` | 7.3.3 | session-47 intermediate (jack-aware speaker state; `spk` still a hog) |
| `0x47ED0450` | 7.3.3 | session-46 experiment: mcbsp1 as the data engine (still stalled; pads input-enabled) |
| `0x58F85337` | 7.3.3 | previous region 0 (session 45: the committed E5 tree; `#40`) |
| `0x5A04ACD9` | 7.3.3 | session-45 E5 restore (`#35`) |
| `0xE5A13DE7`, `0x6AD9E204` | 7.3.3 | session-45 E9 two-link experiments (data port stalls — §14) |
| `0x92458D00` | 7.3.3 | session-45 E5 + the disabled `&mcbsp1` node (experiment, not on media) |
| `0x3DC4508D` | 7.3.3 | session-45 E6 experiment (McBSP1 as the port; codec clock lost) |
| `0xA66B40EF` | 7.3.3 | session-45 E7/E8 (two PCMs; raw clock pokes crashed the SoC — see trap 193) |
| `0x7A5DD941` | 7.3.3 | session-45 E5 as first built (McBSP bit/frame provider, pads back to outputs) |
| `0xB43F169B` | 7.3.3 | previous region 0 (session 44: reference codec-GPIO init — boot-on `audio-ldo` + pulse, hp input) |
| `0x7C56BDC0` | 7.3.3 | previous region 0 (session 44: `CM_ABE_PLL_REF_CLKSEL` = SYS_CLK + DPLL_ABE 98.304 MHz; E1 clock roles) |
| `0x36597040` | 7.3.3 | previous region 0 (session 42: E1 clock roles — codec AIF1 master, McBSP consumer, input pads) |
| `0xB8830701` | 7.3.3 | previous region 0 (session 41: AUXCLK1 DTS fix, McBSP dump) |
| `0xE36C679A` | 7.3.3 | known-good region 0 (WDT2 + ISL9519 charger) |
| `0x0F6AC47F` | 7.3.3 | last full-regression image (sensors, CM3217) |
| `0x0D1DA0D3` | 6.15.11 | clean pre-userland fallback |
| `0x8C146805` | 6.15.11 | first image with a correct display |

Full image history and the older per-image notes are in
[`docs/history/STATE-HISTORY.md`](../history/STATE-HISTORY.md).

Do not boot `0x5E40C5C1` or `0xB9A1BC4F` (two lanes), or `0x3B04298E`
(LM3532 without VAUX3).

## The unit

| item | value |
|---|---|
| working units | **one: the reference (`0x50175127`)**, armed AND sealed.  The spare (`0x50176EC1`, BSN `1063043093`) is **down** with the 1-2-2 blink = error `0x5B` (report 153) and presents no USB.  Two 32 GB units are bricked and parked |
| region-0 IFS on media | **the ARMv7 dual-core image `boot/chainloader/kernel.img`, CRC `0x3547D613`** (10,448,868 B, kernel `7.3.3 #109 SMP`, `-march=armv7-a`, the **stock MUSB mailbox + comparator lifetime fix**, `panic=0`, the DSI-init TCON hook), region 0.  The previous `0xC9FEE2D1` (`#105`, device-mode-only workaround, `panic=10`) is the known-good fallback; the session-65 ARMv7 base is `0x158D8A85`; the session-64 known-good dual-core image is `0xC675E206`; the session-58 read-write/SSH image `0x294F8E36` (`0x9E0980` B, kernel `#77`) remains on the host.  The way back is the 1917 IFS (`local/work/ifs-shim-sealed.ifs`, 7,900,548 B, sha256 `b52195bb…`); the compressed `local/work/ifs1917-compressed.ifs` (sha256 `f14db207…`) is the alternative.  Earlier images (the `0xED58EF36`/`0xB9DD91E3` touch, `0xAB899C49` compositor, `0xE85217E5` overlay, `0x060B25F2`, `0xDD66D8C3`, …) remain on the host.  Earlier Linux images (region 0 only, block `0x825`): `0x23D88CBD`, `0x373674A4`, `0xA544A731`, `0xAB899C49`, `0xA8F0F30C`, `0xE85217E5`, `0xE84693A1`, `0x8B709950`, `0x50CD2A48`, `0x5C37F181`, `0x5A7F15D8`, `0x9712A086`, `0xF64A680D`, `0x53F7F97B`, `0x69CDAC94`, `0x17C2E119`, `0xBAFD9B3B`, `0x91E22899`, `0x12C8C320`, `0xAD85DF0F`, `0xF8BADFF3`, `0x36597040`, `0xB43F169B`, `0xB8830701`, `0xF97CD9C7`, `0x3B2ECFED`, `0x50842767`, `0x82FC0D35`, the Task-3 `0x0DC36A11`, `0x05819994`, the known-good `0xE36C679A`, and the touch `0x04AF1433` |
| region-0 RCFS (`/base`) | **now the full 1917 RCFS at `0xC00000`** (`local/work/rcfs-1917.rcfs`, the modified one with the `/accounts/devuser/startup.sh` hook, sha256 `c4ab6e34…`): session 49 wrote it to recover root on a stock-TabletOS boot, and it sits **outside** the 7.3.3 test image (which ends at `0x9E0980`).  The pruned oracle RCFS is no longer on media — re-flash `local/work/minimal/setB.signed` for the minimal oracle (trap 227).  Not readable as `/base` without the 1917 IFS |
| UFS (`/`) | **not on media** — hd3 has held Linux filesystems since session 63 and now the Nura ext4; the 1917 vendor `.5.ufs` with `autorun::0` (the session-27 set, `local/work/ufs-1917-devuser.ufs`, sha256 `482e0473…`) is on the host as the way back.  The BB10 `.0.4.ufs` is not on media.  (Not re-hashed this session) |
| `/accounts/devuser/startup.sh` | the 1917 UFS carries the operator's script; it last ran during the session-35 S3/S2 TabletOS bench and topped `BOOTCTR_FCTRY` back to `0x32` |
| `BOOTCTR_FCTRY` | **`0x24`** at the session-67 wrap-up (measured on the unit).  The three mailbox validation boots read `0x2a → 0x29 → 0x28`, then the affinity half's four reboots took it to `0x24`; every read was `>= 0x1e, no write`.  (The session-64 panic loop had drained it to `0x1c`; the recovery image topped it to `0x32`.)  Block `0x3a` record@196.  **Read it on Linux with `dmesg \| grep pbrpmb`** (the top-up line carries the 4-byte LE record).  Self-replenishing: `/init` tops up at <`0x1e`, a TabletOS boot writes `0x32` (`SAFETY.md` §2, `DEVELOPMENT.md` §5) |
| region-1 Linux root | **present** at raw `0x29000000` (region-1 +16 MiB, block `0x2915`): 64 MiB ext4, no journal, on-media sha256 **`20a5edd3…`** (re-hashed at the session-67 close; earlier readings `6f5b8ca7…`, then the staged file `49e318bf…` = `local/images/rootfs-region1-wl1283-bt.ext4`, session 52: the WLAN fixes, **`ccm`/`ctr`**, the per-unit NVS, the CAM+4-sr `wl12xx.ko` and the seven Bluetooth modules), **43 modules under `/lib/modules/7.3.3`** (the sensor/charger/audio set plus **`cfg80211`, `mac80211`, `wlcore`, `wlcore_sdio`, `wl12xx`, `libarc4`, `crc7`** and **`bluetooth`, `hci_uart`, `btbcm`, `crc-ccitt`, `ecdh_generic`, `ecc`, `kpp`**), `pbplay`, `pbmix`, **dropbear**, **`/usr/bin/iw`**, **`/usr/sbin/wpa_{supplicant,cli,passphrase}`**, and **`/lib/firmware/ti-connectivity/{wl128x-fw-4-sr.bin,wl128x-fw-5-sr.bin,wl128x-nvs.bin}`** plus the signed **`/lib/firmware/regulatory.db`/`.p7s`**; `rcS` loads the wireless stack and `bluetooth hci_uart`.  Earlier images: `…-wl1283-final.ext4` (`877c42c3…`), `…-wl1283-assoc.ext4` (`6c2cfb30…`), `a148c362…`, `7e067560…`, `88084b78…`, `a4e76b18…` and `0342ab06…`.  The modules in any of them can be checked by extracting them with `debugfs` (trap 163).  **Session 55: not booted.**  The region-0 image is the hd3-pointing `0xA8F0F30C`; it mounts hd3 (Nura) and never touches region 1.  This root remains the fallback; its `rcS`/dropbear/WLAN/BT are unchanged. |
| TabletOS / OS | **NOT running** — the unit is on the **Nura root from hd3** (image `0x3547D613`, `#109 SMP` dual-core ARMv7, `0fca:8010`, console `playbook:~#` on the USB ACM, **sshd: dropbear on `169.254.0.1:22`**, `PB_LINK=usb tools/pbssh.sh` — **this works** (verified at the session-67 close, ping ~0.4 ms); if it times out the cause is the **host** (WireGuard VPN, trap 341; `ufw`, trap 342), not the device; the root is the hd3 ext4 mounted **read-write**, grown to **62.5 G**, with the ARMv7 module set installed).  TabletOS 2.1.0.1917 returns by flashing `local/work/ifs-shim-sealed.ifs` at block `0x825`; its door is also `169.254.0.1`, so use `PB_LINK=door` for `tools/pbssh.sh` there |
| hd3 (MCT `0x1C`, FS at loader block `0x4915` / raw `0x49000000`) | **the media was re-created on 2026-11-18 (session 65)** by flashing the baked Nura image `local/work/nura/images/blackberry-playbook-root-osk-wvkbd.img` (`07555bde…`, 625,999,872 B) at block `0x4915` (626,065,440 B, `FLASH_OK`), because the BusyBox ext4 that had been flashed there in session 63 was **damaged by power cycles** (`EXT4-fs: This should not happen!! Data will be lost`, corrupt inode bitmap).  First boot grew it to **62.5 G** (15,273,984 blocks) and installed dropbear; the ARMv7 module set was then installed over SSH and `depmod` run.  It is a rw ext4 with `barrier=0` + write-through, so power cuts can still damage it — prefer a clean `reboot`.  The flasher-restorable image is now the **session-71 rebake** `local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (sha256 `5d3eac8f…`, 625,999,872 B), which carries the session-69/70 GPU result, the ARMv7 modules and the permissions; the session-59 base (`07555bde…`) is untouched.  Its content is the session-59 state: `tabula` 1.0.2, `epitaph` 1.4.0, `tzompantli` 1.2.0, `gorm` 1.2.1, `swayidle` 1.9.1, `foot` 1.28.0, `grim` 1.5.0, `slurp` 1.5.0, `tremor` 1.1.0, `netsurf` 3.11, `xournalpp` 1.3.8, the pvrports stack (`libglvnd`, `mesa-pvr-dri-classic`, `sgx-ddk-um{,-ti443x,-openrc}`, `gcompat`, `wayland-libs-server`), `MESA_LOADER_DRIVER_OVERRIDE=pvr`, the pvrsrvkm module in `/etc/modules`, wvkbd/DejaVu/pb-touchwake, the icon-theme fix and the no-suspend `/etc/catacomb/initrc`.  **The session-71 rebake** (report 272, DECISIONS §105) applies catacomb `r10003`, epitaph `r10008`, the inittab affinity line, the pitch fix, **the live 842-module ARMv7 tree** (the base had ARMv6 — trap 356) and **the permissions set** (polkit, backlight udev, `/etc/deviceinfo` lzo-rle, `playbook` in `video`).  It leaves the bench pvr `/etc/catacomb/initrc` (md5 `00fdff8481e7c4dde730221ef55d53da`) alone, because the APK's copy is the upstream default (trap 357).  `tools/rebake_hd3.py` does this file by file (root loop mount or `debugfs`) and splices the package DB/world from the live root; `tools/rebake-hd3.sh` is the wrapper.  The llvmpipe `swrast_dri.so`/`libLLVM-13` are still absent and are not part of the working state (the desktop runs on `pvr_dri`).  The pre-pvr images (`1fcf0cb0…`, `1f14915f…`), the pristine `076bafcf…` and the older `f7858110…` remain on the host.  See reports 249/250, 263 §3, 270 and **272**. |
| device-side files | **persistent on hd3 (session 58: the root is writable and grown):** the initramfs installs `/usr/sbin/dropbear`, `/etc/dropbear/*`, `/root/.ssh/authorized_keys`, `/etc/local.d/pb-ssh.start` and `/etc/local.d/pb-grow.start` on first boot, and `/etc/pb-grown` marks the grow.  `/var`, `/home` and `/tmp` are now real directories on the 56.5 G FS, so the DE state and the SSH kit survive a reboot (the state files written before the switch are on the grown FS).  `memdump3`/`memw32`/`pbi2c` are outside the tree: push them (paced) after a reflash (trap 177).  The first-Nura-boot log is `docs/captures/playbook-live-2026-11-15-hd3-nura-boot.txt`.  Session 57's touch tools (`evcap.py`, `keylog.py`, `muninraw`) lived only in `/tmp`; the measured evidence is preserved in the captures.  **Session 59 deployed:** `wvkbd-mobintl` 0.21 (`/usr/sbin/wvkbd-mobintl`), `/usr/share/fonts/dejavu/DejaVuSans{, -Bold}.ttf`, `/usr/bin/pb-touchwake`, `/usr/share/icons/default/index.theme` (`Inherits=Adwaita,hicolor`), `adwaita-icon-theme` + `glycin-svg`, a hicolor netsurf PNG, the edited `/etc/catacomb/initrc` (no swayidle, wvkbd + pb-touchwake), and `playbook` in the `input` group (gid 23).  Tools/daemon sources are tracked in `tools/bench/`; the pmaport edits are under gitignored `local/work/nura/pmaports/`. |

The factory boot budget is **self-maintaining in bench use**: every successful
factory/CRC boot spends one unit, and the booted OS puts it back — our Linux
`/init` runs `pbrpmb topup 0x1E`, and every TabletOS boot tops the record to
`0x32`.  **Since session 15 our images no longer reboot themselves**, so a test
boot costs one unit, is replenished at boot, and stays up until asked; it is not
a reason to avoid an experiment.  The hard hazards remain: `0` and `> 0x32` do
not fall back to the product path — they hard-lock the unit (`SAFETY.md` §2) —
and a failed/half-formed write or a flat pack is still a brick risk.

## Blockers in play

**Session 67 — the open blockers are:** (1) the **CPU voltage/Opp** — `cpufreq-dt`
exists and scales, but the CPU supply is unattached and the VC init clamps to
1.35 V (report 266 §2/§3); (2) the remaining **UI performance** — was measured
with CPU 1 starved of userspace (see the closed item), so it needs re-measuring
before it can be worked; llvmpipe's deferred `swap` (420–550 ms per full-screen
drawer frame) and its first-draw JIT are the known costs; (3) **Kumo** needs a
WPEWebKit/WebKit-fork build (not
packaged, report 247 §4); (4) the **intermittent WRITE-busy stall** — not a
cache flush (report 250 §1), mitigated by `barrier=0` + write-through, but it
still fires during write bursts and can damage the rw ext4 if power is cut
(trap 336); (5) the **intermittent USB teardown** (`VUSB` disabled by the TWL
comparator's IRQ; 30 s, 90 s or not in 6 min — trap 337, contradiction file);
(6) the **memory read throughput** — the EMIF is correctly configured
(400 MHz LPDDR2-800, 32-bit, CL 6, power-down off, L3 200 MHz) and the CPU is
at 1008 MHz, but a userspace benchmark reads only ~0.4–0.6 GB/s — **that was
measured single-core, so it must be redone** (report 263 §4b; open).
**Closed in session 67:** the **mailbox fault** — the bad indirect transfer was
a freed TWL6030 `phy_companion` (a failed `twl6030_usb_probe()` on a deferred
`vusb`), fixed by the comparator lifetime change; the stock
`omap_musb_set_mailbox()` call now runs on dual-core (3/3 clean boots; report
265, trap 339), so OTG host mode is reachable again.  Also **the second core
now takes userspace work** — PID 1 was affinity-masked to `{0}` (report 266,
trap 340); the inittab workaround is in place and verified, with a kernel-side
fix still owed.
**Closed since session 60:** the CPU's second core (dual-core stable with the
workaround), the ARMv6 codegen (now `-march=armv7-a`, trap 334), the
**`epitaph` panel** (r10005 — report 251; trap 292); the panel's
**permissions**; the touch position ghost and lost burst taps (kernel `#74`,
report 248); the backspace/enter repeat (wvkbd, report 250 §2); the app-drawer
icons; the eMMC cache item (closed by measurement, report 250 §1).  **Bench
note:** DPMS wake-by-touch works with pb-touchwake, but repeated DPMS resume
wedges the DSI link (black panel — only a reboot clears it), so auto-blank was
removed and the panel stays lit (report 250 §2a/§2b, traps 289/298/301).

**The audio blocker is closed, speakers included, and the diagnostics are
retired (sessions 47/48, reports 214/215).**
`pbplay`'s 440 Hz tone is audible in both ears on headphones and in both
speakers at 48 kHz ±1 % on the working image (`0xBAFD9B3B` + rootfs
`a4e76b18…`), re-verified after the cleanup at DAC1 volume 40.  The data path
is session 46's (AIF1 on **McBSP3**; two links `mcbsp2 + wm8994-aif1` clocks,
`mcbsp3 + wm8994-aif2` data; the `omap-mcbsp` channel-layout guard fixed the
right channel; the ABE is not needed).  The speakers needed the codec's **line
outputs** (not class-D), `spk` driven **low**, and GPIO1_15 (the `audio_boost`
enable) **high** — all three in the driver/DTS.  **Remaining audio items: none
required** — the optional **MCLK1 probe** (trap 165) stays optional, and the
`audio_boost` net is behaviourally confirmed but not schematic-confirmed.

**The WL1283 WLAN ASSOCIATES and passes traffic (session 52, report 236).**  The
session-51 stability fixes hold (CAM, 4-sr) and the association blocker is gone:
**`ccm.ko`/`ctr.ko` were missing**, so `ieee80211_key_alloc()` could not allocate
the `ccm(aes)` AEAD and the PTK install failed with `-ENOENT` — which
wpa_supplicant reports as `WRONG_KEY`.  They are now in region 1 and loaded by
`rcS`.  Measured: `wpa_state=COMPLETED`, WPA2-PSK/CCMP, 5785 MHz, −41 dBm,
MCS7/65 Mbit/s, DHCP lease 192.168.0.212, gateway and 1.1.1.1 reachable.  The
per-unit NVS ships; the country must be set (`iw reg set <CC>`) for 5 GHz APs
the world domain marks no-IR (trap 245).  **Wi-Fi is at its hardware ceiling**
(1×1 HT20, 72 Mbit/s; TX 2.9 / RX 4.4 MB/s) — 40 MHz is measured harmful
(trap 247).  **Open (not blocking use):** *why* 5-sr panics on scan (report 235
§3), *why* the ELP wake is not honoured (report 232 §6), and the occasional
first-auth timeout that needs a `wpa_cli scan` nudge.  **Next for the combo
chip:** BT (`BT_EN` = gpio 55, UART2), then FM/GPS (§"What is next").

**The per-unit WLAN calibration is in the QNX `hd5`
partition** (report 197, session 50) — a TI WL128x radio-parameters INI + a
binary blob, and the assigned MAC is in NVRAM `deviceinfo`
(`14:74:11:8f:9c:c3`, patched into the generic NVS).  It is the source for
`wl128x-nvs.bin` **after** enumeration; it was never the `-110`.

**The touch is fixed (session 58).**  I²C2 `0x48072000` = `i2c-1` at
`0x65`, `playbook-munin.c`, `input0`/`event0`; the 1917 `scaling.conf`
calibration maps to 1024×600, the GPIO2_3 edge IRQ is `irq 110`, and the Y
inversion is in (kernel `#69`).  The driver re-reads a torn report until the
counter parity matches, keeps sampling while the controller asserts its IRQ
line (plus a 200 ms grace period) and, on a new down that repeats its slot's
previous coordinates within 300 ms, waits one sample and reports the fresh
position (kernel `#74`, report 248).  Contacts are separate and the fast-tap
ghost is gone.  The remaining backspace/enter repeat is squeekboard's, not the
driver (trap 299).  The power/reset lines are still not driven by the driver;
only cold boots need the GPIO pulse.

**Media state: region 0 = `0x3547D613`** (kernel `7.3.3 #109 SMP`,
`-march=armv7-a`, 10,448,868 B, no `maxcpus`, the **stock MUSB mailbox** +
comparator lifetime fix, `panic=0`, the DSI-init TCON hook); region 1 = the
WLAN+BT rootfs, **on-media sha256 `20a5edd3…`** (the staged file
`49e318bf…` is 67,108,864 B: **43 modules** + both `wl128x` SR firmware files
+ the CAM/4-sr `wl12xx.ko` + the per-unit NVS +
`iw`/`wpa_supplicant`/`wpa_cli`/`passphrase` + the signed `regulatory.db`;
`local/images/rootfs-region1-wl1283-bt.ext4`); hd3 = the **Nura** ext4 from
`local/work/nura/images/blackberry-playbook-root-osk-wvkbd.img` (`07555bde…`,
625,999,872 B), mounted read-write and grown to 62.5 G, with the ARMv7 module
set.  The unit is on Linux, not TabletOS.  The way back to TabletOS is the 1917
IFS (`local/work/ifs-shim-sealed.ifs`, block `0x825`); the previous Linux images
`0x158D8A85`, `0xC675E206`, `0x19E24D8F`, `0xBEF06B78`, `0x294F8E36`,
`0xED58EF36`, `0xB9DD91E3`, `0xA544A731`, `0x373674A4`, `0x23D88CBD`,
`0xAB899C49`, `0xA8F0F30C`, `0xF64A680D`, `0x53F7F97B`, `0x69CDAC94`,
`0x17C2E119`, `0xBAFD9B3B`, `0x91E22899`, `0xAD85DF0F`, `0xF8BADFF3`,
`0xE5E2AEAF`, `0x58F85337`, `0x47ED0450`, `0x5A04ACD9`, `0x92458D00`,
`0x7A5DD941`, `0x36597040`, `0xB8830701`, `0xF97CD9C7`, `0x3B2ECFED`,
`0x0DC36A11`, `0xE36C679A` and `0x04AF1433` remain.
NVRAM and the MCT remain unwritable, and an agent never writes RPMB
(`SAFETY.md` §6).

## What is next

0. **THE ACTIVE ITEM FOR SESSION 68 — put the UI on the GPU (operator
   directive; report 268 is the plan).**  Measured: the SGX works on libEGL's
   **GBM/DRM** platform (12 window configs, `PowerVR SGX 540`, dmabuf export),
   and only the **Wayland client** path refuses it.  Session 68: (1) diagnose the
   wayland rejection with `EGL_LOG_LEVEL=debug` (do not patch Mesa before that),
   (2) prove the vendor-supported GBM path with pvrports' `phoc`, (3) decide with
   data, (4) only then weigh the open-stack SGX540 port
   (`The1TrueJoe/powervr_sgx`).
   * **Owed after the GPU — the CPU (session 67, reports 265/266, ROADMAP 7a).**
     Both cores now take userspace work, and the **stock
     `omap_musb_set_mailbox()` call is restored** (the mailbox fault was a freed
     TWL6030 `phy_companion`, report 265).  PID 1 was affinity-masked to `{0}`,
     so all userspace ran on one core (`nproc` = 1); the inittab workaround
     `::sysinit:/usr/sbin/taskset -p 3 1` fixes it (`nproc` = 2, load balanced) —
     a **kernel-side fix in `sched_init_smp()` is still owed** (report 266 §1).
     `cpufreq-dt` **does** exist and scale; what is missing is the CPU
     **supply**, and the `twl6030_uv_to_vsel` warnings are startup VC init
     clamped to 1.35 V (report 266 §2/§3).
   * **Then the MPU OPP:** `cpufreq-dt` is bound and scales
     (`300000 600000 800000 1008000`, `ondemand`), so the old "no cpufreq
     policy" note is stale.  What remains is the CPU **supply** (no
     `supply-*` under `/sys/kernel/debug/opp/cpu0/`, so OPP voltages are not
     applied) and the `twl6030_uv_to_vsel: OUT OF RANGE` lines, which are
     startup VC init (`omap4_mpu_vc_data.on` 1.375 V vs the TWL's 1.31666 V
     ceiling) clamped to VSEL `0x3A` = 1.35 V — the chainloader's own value.
     Decide 1.35 V-for-all-OPPs vs a supply binding; SmartReflex MPU is present
     but idle (`autocomp = 0`).  Thermal-check (trap 312; report 266 §2/§3).
   * **Then re-measure:** the memory-throughput numbers (report 263 §4b) and the
     UI latency were taken with CPU 1 starved of userspace; redo them now that
     both cores take load, then shrink/pre-warm the drawer (the swap) and pursue
     a hardware GL path for Wayland clients (trap 314).  Remove the r10006 draw
     timing and the `PBGL_PROFILE` env before the final image.
   * **Durable (corrected in session 70 by measurement):** the flasher-restorable
     hd3 image needs exactly **three** changes, not the list this item used to
     carry — `catacomb` r10003, `epitaph` r10008, and the inittab affinity line.
     The baked image already has the pvr `/etc/catacomb/initrc`
     (md5 `00fdff8481e7c4dde730221ef55d53da`), the pvr `mesa.sh`, the module, and
     the pvrports stack; **no llvmpipe `swrast_dri.so` or `libLLVM-13` is in the
     shipped state at all** (the desktop runs on `pvr_dri`), and the udev/polkit
     rule directories are **empty**.  `tools/rebake-hd3.sh` applies the three to a
     copy of the base image; it has not been run (needs root).
   * **Apps / Wi-Fi are up:** `nmcli radio wifi on` (the radio was disabled)
     gives `wlan0` a scan; `gorm` with `10-gorm.rules` lists ~10 APs (joining
     an AP is untried), and a cleanly launched `tzompantli` runs apps (an
     injected tap on Foot ran `foot`).  Traps 306–308.
   * the **export is current**: 67 files / 9 136 lines (`d19adff8…`), verified
     0 rejects / 67/67 against pristine 7.3.3 in session 67, with the pvr
     driver vendored; the `local/kernel-tree` still carries the session-62/63/64
     diagnostics (not in the patch).  Re-export after any further kernel change.
   * **Build speed:** the armv7 package builds under qemu-user (`--no-cross`)
     and abuild wipes `$srcdir`; the local APKBUILD now sets a persistent
     `CARGO_TARGET_DIR`.  The native `--cross` path is blocked by a
     host/chroot rustc version mismatch — matching them is the real speedup.
1. **WL1283 — the WLAN ASSOCIATES (session 52, report 236).**  Session 51 fixed
   stability (CAM) and the scan (4-sr); session 52 found the association
   blocker — the **missing `ccm`/`ctr` modules** — and the link now reaches
   `COMPLETED`, takes a DHCP lease and passes traffic.  The per-unit NVS is
   shipped.  **Open, none blocking use:** *why* 5-sr panics on scan (235 §3),
   *why* the ELP wake is not honoured (232 §6), and the occasional first-auth
   timeout (restart the supplicant or nudge a scan).
   **Do not** re-run the session-49/50 negatives, do **not** use
   `IRQ_TYPE_LEVEL_LOW` for WL_IRQ (trap 238), do **not** use
   `wlcore_sdio dump=1` to measure a timing fault (trap 239), do **not**
   switch back to 5-sr (trap 243), and do **not** advertise HT40 (trap 247).
1a. **WL1283 BT — the core WORKS; the controller open is parked (session 53,
    report 238).**  Parked by the operator to move to item 7a; the blocker is
    located, so this is resumable in one experiment.
    (a) **What is proven:** the core answers `HCI_Reset`, reports itself
    (`hci ver 6` / `lmp ver 6` / `mfr 0x002b` = TI, BT 4.0) and **runs a full
    BR/EDR inquiry that finds a peer**, reproducibly.  The reference's
    `WL1283.bts` loads **315/315** and moves LMP subversion `0x2b0f` → `0x2b33`;
    loaded **before** the attach it makes `hci0` **register with mgmt** (0 → 1
    controller, negative control both ways).
    (b) **The one experiment when resumed:** find who emits the stray `0x30` that
    breaks the kernel's H4 receiver.  `MGMT_OP_SET_POWERED` returns `0x05`
    (`-ETIMEDOUT`) after `Frame reassembly failed (-84)` (`-EILSEQ`); an
    instrumented `h4_recv()` shows a single `0x30` arriving ~200 ms after the
    last complete init reply, in 6 of 6 runs.  It never appears from userspace.
    Swap the instrument in with `rmmod btbcm` **then** `hci_uart` (trap 251) and
    log the driver's *writes* too, so a host-side echo is visible.
    Excluded by measurement: alignment/padding, chip idle-sleep, leftover bytes,
    UART line errors (`LSR = 0x60`), truncated long replies, and hardware flow
    control (identical A/B on a clean boot).
    (c) **Then** power, an inquiry through the stack, and HID.  **Ship
    `l2cap`/`sco`/`rfcomm`/`hidp` first** — they are modules and none are in
    region 1 yet.
    (d) **LE is refused by the controller** (`0x0c`, `Write_LE_Host_Support` =
    `0x11`, LE feature page zero), but the chip reports BT 4.0 with the
    LE-supported bit and the reference stack being BR/EDR-only reflects the
    vendor's choices, not the silicon — so no enable sequence is known, and
    impossibility is **not** demonstrated.  **The `wl128x-fw-4-sr/5-sr.bin` files
    are WLAN firmware, not BT** — do not swap them expecting a BT change.
    `BT_EN` = gpio 55, UART2 = `/dev/ttyS1`; tools in `rootfs/bt/`.
    **Do not** re-run the "BT is silent" probes — answered.
    **FM:** mainline had `drivers/media/radio/wl128x` from 2.6.39 to 6.13 and
    removed it; bringing it back means porting that driver forward and whatever
    transport it needs.
    **GPS:** no mainline driver; the operator has a 2024 LKML patch to
    evaluate, and the reference's own GPS path is the fallback.
2. **The WM8994 audio — DONE and the diagnostics retired (sessions 47/48,
   reports 214/215).**  Stereo 440 Hz at 48 kHz on headphones and speakers,
   re-verified at DAC1 volume 40 after the cleanup.  The only items left are
   optional: the **MCLK1 probe** (trap 165) and identifying what the GPIO1_15
   `audio_boost` enable supplies if a schematic appears.  The ABE is not needed
   (DECISIONS §58/§59).
3. **Touch: DONE (session 38, report 198) but down after a cold boot.**  The
   calibration and the IRQ are in the tree and proven; after a cold boot the
   controller does not boot (`0x65` NAKs) until the power/reset GPIOs
   (GPIO1_14/GPIO4_8) are pulsed, which the driver still does not drive.  A
   warm reset keeps it up (session 42).
4. **The `wlcore@2` child is in the DTS** (`ti,wl1283`, `reg = <2>`, WL_IRQ,
   26 MHz ref/TCXO), the stack probes, and the firmware stays up; the only
   remaining node-level item is the **per-unit `wl128x-nvs.bin`** from the `hd5`
   calibration (report 197), to replace the generic NVS.
5. **The unit is on the Nura read-write ext4 root on hd3** (region 0
   `0x3547D613`), grown to 62.5 G — not the old session-58 overlay.  **SSH
   works:** `PB_LINK=usb tools/pbssh.sh` (`169.254.0.1:22`, key-only; the host
   is `169.254.0.2/16` on `enp8s0f3u1i2`).  If it times out the cause is the
   **host** — WireGuard VPN (trap 341) or `ufw` (trap 342) — not the device.
   The `ttyGS0` shell on the USB ACM (`/dev/ttyACM0`, `playbook:~#`) remains the
   fallback; note `tools/pbcon.py` expects `pb> ` and does not drive it
   (trap 274).  To return to TabletOS, flash the 1917 IFS at block `0x825`.
6. **The QNX door** uses `PB_LINK=door tools/pbssh.sh` (qconn on
   `169.254.0.1:9090`, root ssh); the minimal oracle is
   `local/work/minimal/setB.signed`.

## Workspace location

The workspace moved at the end of session 15 from the old checkout (the root
filesystem) to this repository.  Start sessions in the repository root.
Absolute paths were retargeted in `tools/` (`pbssh.sh`, `door-hold.sh`,
`pb_ring.py`, `pb_events.py`), the shipped kernel configs
(`CONFIG_INITRAMFS_SOURCE`) and the canonical docs; historical reports keep their
original wording.

A **fallback copy of the old tree is deliberately kept at `$HOME/playbook-linux`**
until the operator is happy with the move.  It is stale from the moment of the
move — do not work in it, and do not let anything (`CONFIG_INITRAMFS_SOURCE`,
the door scripts) point at it.

**Public snapshot:** `$HOME/SSDdrive/playbook-linux-public` (remote
`git@github.com:Psyden57/playbook-linux.git`).  The private tree is the source
of truth; publish with `tools/publish_public.sh` (see `REPO-MANAGEMENT.md`).

**Both cross-toolchains are inside the workspace** in the gitignored payload:
`local/toolchains/armv7-eabihf` (Buildroot gcc 14.3.0) and
`local/toolchains/qnx660-master` (QNX SDP 6.6).  `. tools/env.sh` exports
`PATH`/`CROSS_COMPILE`/`QNX660`/`QNX_HOST`/`QNX_TARGET`; `tools/env.sh --check`
validates them and prints the versions.

---

---

# Moved from docs/project/STATE.md at the session-88 wrap-up
# (sessions 86-87; session 88 is current)

## Previous state — 2026-11-28 (session 87)


**Bench at the session-87 close (measured).**  Linux **7.3.3** on hd3
(`/dev/loop0` ext4).  Region 0 **`0x02C1DDC2`** (no flash all session; host image
`boot/chainloader/kernel.img`, 10 450 520 B, sha256 `70474c01…`).  Region 1
`20a5edd3…`.  hd3 = the session-71 rebake `5d3eac8f…`.  **`BOOTCTR_FCTRY 0x1f`**
(`pbrpmb: topup: 0x1f >= threshold 0x1e, no write`; record@196 = `1f000000`) —
≈6 counts spent this session, still above the 0x1e threshold so no write occurred.
Firmware **`kick18ccb`** (`d4087521…`), module **`a0a2ad3f…`** (production shape:
the session-87 rebuild with no experiment gates).  GPU bound to `56000000.gpu`,
`resets 0`, `BIF_FAULT 0`.  `usb0` `169.254.0.1/16` UP; `wlan0` `192.168.0.232/24`
UP; dropbear running; catacomb running; panel `dpms On`, `bl_power` 0; omapdrm GEM
**7 700 480 B in 3 objects** (`Total 3 objects, 7700480 bytes`).  **No restore required** — the unit is on Linux and
bootable.  Device-side files deployed this session: the patched `libdbm` (see
below), `catacomb.desktop` `Exec=catacomb`, and the module; all with the prior
copies preserved under `.stock` / `.s87clean` / `.s87attr` / `.prod87` / `.e_ctl` /
`.e_every`.

**The session's shape, in one line per axis.**  The launch-stub axis is **CLOSED by
measurement** (reports 289–291: stage 2 failed the probe, stage 1 does not exist,
stage 3 has no viable construction — the USSE emit does not re-fetch the PDS program
at any cadence).  The vendor µkernel went from "unavailable" to **buildable at 1.8
(byte-identical) and extracted-and-editable at 1.17** (reports 292–295).  The
`libdbm` shim is retired (report 285).  The render wall itself is **unchanged**.



**THE LAUNCH STUB IS NAMED — `EVENT_OTHER_PDS_{EXEC,DATA,INFO}`, a second PDS task
that emits the microkernel's `INITUKERNELPRIMARY1` USE task — and the triple is
CLOSED as a lead: the registers are ones we already write, with our own coherent
values (report 287 withdraws 286's "one bit" experiment).**  This is DECISIONS §118's "largest remaining structural difference" pinned
to specific registers and a specific program.  Report 286.  It came from the
operator's pointer to `codeberg.org/Garnet/sgx540-reversing` (the Galaxy Tab 2 —
same OMAP4430 + SGX540), whose `pds_init` README correctly claims it is "patched
with the address of the main microkernel binary"; its blob turns out to be
**byte-identical to our DDK's `g_pui32PDSUKERNEL_INIT_PRIM1`**, so the repo
contributed the pointer, not new material.

* **The mechanism (`sgxinit.c:4199-4201`).**  The vendor's init script writes the
  triple immediately after `EVENT_KICKER` and before `EVENT_PDS_ENABLE`.  It
  starts the `sgxinit_primary1_pds` program, whose `DOUTU0` is patched with
  `SetUSEExecutionAddress(… GetuKernelProgramINITUKERNELPRIMARY1Offset())` — the
  USE entry address of the microkernel's bulk (`:1866-1899`) — and whose `DATA` is
  that program's data-segment size in 16-byte units (`:3639`, `32>>4 = 2`).  **So
  the event PDS program is not what starts the microkernel; a separate PDS task
  emits the init USE task.**
* **We never write it.**  A grep of `pvrsgx_fw.c`/`pvrsgx_core.c` finds one
  comment and no write, `pvrsgx_core.c` defines no `other_pds_*` field, and the
  live `status` carries no `OTHER_PDS_*` at all.  `EVENT_PIXEL_PDS_*`
  (0x0a5c/0x0a60/0x0a64) also read **all-zero**, so the pixel/secondary PDS class
  is unprogrammed too.
* **The main confound is CLEAN but not decisive:** the idle `status` reads
  `hostctl init 0x1`, so the init task **did** run — via the event path.  So
  `OTHER_PDS` is a difference in *how* init is started, not *whether*, which makes
  it **less** likely to be the wall (the stall is downstream of init) without
  closing it.
* **A real error in our own record was caught and corrected: trap 396 is
  retracted in part.**  It said `EVENT_HOST_ENABLE` b29 (`0x0130 = 0x20004000`)
  proves init ran.  **That is backwards.**  The vendor writes `SW_EVENT` only to
  that register (`:3904,3917`; `SW_EVENT` = `0x4000`), so **`0x4000` is the
  correct value and b29 must be CLEAR**; the `0x20004000` was an artefact of an
  earlier revision of *our own* µkernel that ORed `TIMER` into `HOST_ENABLE` and
  stormed irq 147 to the kernel's limit (`ukernel.py:1070-1080`).  **Use
  `SC_VERSION` (ctlblk 0x18) or `hostctl init`, never b29 of 0x0130.**
* **The static step was done and it CLOSES the line (report 287).**  286 proposed
  setting `DM_EVENT` (`0x1800`) as a one-bit experiment.  **`DM_EVENT` is already
  set in ours:** `0x00013c01 & 0x00001800 = 0x00001800`, so it would have been a
  **no-op** — and the "bit did not move the wall" result would have been true and
  meaningless.  The real difference is **b16 alone** (`ours ^ vendor =
  0x00010000`), bit 3 of `ATTRIBUTE_SIZE`, a *per-program* field.  And our value is
  **impossible** under the vendor's layout (144 B of attributes in a 16 B
  segment), which proves the two names share an offset but not an encoding.  **So:
  `EXEC` we already write, `DATA`/`INFO` are per-program and coherent for ours,
  and the launch-stub rewrite (§118) is the only remaining option — the operator's
  call, not a boot.**  Trap 452: never read a bit out of a hex constant by eye.

**THE 1.17 µKERNEL IS EXTRACTED, AND IT IS A DIFFERENT PROGRAM FROM 1.8 (report
293).**  The 1.17 drop is kernel-module only, so the µkernel cannot be built from
source the way the 1.8 one now can — but it **is** shipped, embedded in the userspace:

* **`/usr/lib/libsrv_init.so.1.17.4948957` at offset `0x121e0`, 19 984 B, md5
  `fb27ce82eaf6b85cdab189c8163ec1b7`**, and its 32-byte header is byte-identical to
  the 1.8 image's.  Found by searching for that header magic — entropy and
  printable-ratio scans both missed it.  Disassembles cleanly (2498 instructions).
* **Measured difference: only `277 / 4996` words (5.5 %) are shared with the 1.8
  build**, first divergence at word 8.  So the **ABI matches** (every `HOST_CTL`
  field agrees — report 292) but the **code does not**: the vendor reworked the
  µkernel substantially between 1.8 and 1.17.  **This is the opposite of what I
  suggested before measuring**, and it partly deflates report 292's new option.
* **The fork is therefore three-way, not two:** (a) 1.8 µkernel + 1.8 `libsrv_um` —
  a coherent pair we can build but do not run; (b) the 1.17 µkernel — extracted **and
  fully editable**: it round-trips exactly through `sgx-disasm` → `sgx-asm -c sgx540
  -b` (all 4996 words identical, report 294), and a one-line edit round-trips to one
  changed word; (c) the open µkernel — still stalled at the state emit.
* **The 1.17 patch points are now MAPPED (report 295) — nine of them.**  Report 294
  said the image had "zero `0xDEADBEEF`"; **that was a search error.**  The sentinel
  is the **`BEEF` family** (`0x000DBEEF`, `0x004DBEEF`, `0x008DBEEF`, `0x024DBEEF`,
  `0x028DBEEF`), stored as the immediate of a `limm` (`fc237150`) — searching the
  source constant finds nothing even in the 1.8 image we build.  Sites in 1.17:
  `+0x1ab0, +0x1ac0, +0x1ac8, +0x1b00, +0x1b10, +0x1bb0, +0x1bc0, +0x4608, +0x4620`
  (`IUKP1_PDSConstSizeSec`…`ELB_PDSDevAddr`).  The 1.8→1.17 delta is **not**
  constant, so they are found by sentinel, not offset.
  `tools/bench/gpu/uk117-patchpoints.py` prints them, 9/9 with matching names on
  both images.  **An edit at one of those words is overwritten at load time and
  measures nothing** (trap 457).
* **By-product worth having:** neither µkernel contains an `emitpds` (0 sites in
  both), so the PDS dispatcher is a separate PDS program in both — consistent with
  reports 290 and trap 455.
* Reproducible: `tools/bench/gpu/extract-uk117-ukernel.sh` (self-checks the md5;
  non-fatal on mismatch, since a userspace update would legitimately carry a new
  µkernel).

**THE VENDOR µKERNEL NOW BUILDS FROM SOURCE AND REPRODUCES THE SHIPPED IMAGE
BYTE-FOR-BYTE (report 292).**  DECISIONS §115 said "the vendor binary is evidence,
never a deployment target"; that reasoning rested on our loader needing a `mkukfw`
manifest the blob lacks, which only applies to **the blob**.  The DDK ships the
complete assembler (`eurasia/tools/intern/useasm`, ~60k lines) and the µkernel's
USE assembly, so it can be **built**.

* **Verified:** assembling `eventhandler.use` + `sgx_init.use` + `sgx_timer.use` +
  `sgx_utils` and linking in the DDK's documented order (`Linux.mk:74-79`,
  `sgx_utils` **last**) gives **`ff69e400d5fd57c1e8afb3a58d1b8c5d`, 19 984 B,
  2498 instructions — zero bytes different** from the shipped `ukernel.bin`.
  Each module's object body is byte-identical too (only the `USEOBJ` timestamp
  differs).
* **Reproducible:** `tools/bench/gpu/build-vendor-ukernel.sh --check` does the
  whole thing from a clean directory.  It carries the five workarounds an "<io.h>"
  shim, the gawk headers, `-DSGX540 -DSGX_CORE_REV=120`, **`-DSUPPORT_SGX540`**
  (without it the tool builds then fails *at the end of a run* with "No default
  target"), and a bison-3.x `YYLLOC_DEFAULT` replacement — plus the `-O0` build,
  because `-O2` segfaults in the post-assembly listing path (upstream bug).
* **What it changes:** the µkernel is now a source artefact we can rebuild, diff,
  patch and emit in our own format.  Questions this project treated as
  unanswerable — "what does the vendor's µkernel do here", "is our image
  behaviourally different because of the µkernel" — become `grep` and a build.
* **What it does not change:** the vendor µkernel is DDK **1.8** and our driver is
  **1.17**, so their interfaces differ and a 1.8 µkernel needs a 1.8 `libsrv_um`
  (source in the drop, unverified).  **The render wall is untouched.**
* **Open decision for the operator:** whether "build the vendor's 1.8 µkernel +
  its 1.8 UM" is a better route to a first frame than the open stack.  That is a
  real fork and should be taken deliberately.

**THE LAUNCH-STUB REWRITE IS SCOPED AND ITS CHEAPEST STAGE IS MEASURED AND CLOSED
(reports 288/289).**  Operator decision: rewrite rather than fall back to the
parked vendor stack.

* **The vendor starts the microkernel in three chained PDS→USE tasks** (report 288):
  host starts the init PDS task (`EVENT_OTHER_PDS_*`), `InituKernelPrimary1`
  emits **two** more (Secondary and Primary2, both with `PDSSEQDEPENDENCY`) and
  ends `phas`/`nop.end`, and **`InituKernelPrimary2` re-points `0x0a68`/`0x0a6c`
  from the GPU side** at the event program (`sgx_init.use.asm:207-230`, patched by
  `sgxinit.c:2813-2821`).  We emit none of that: our whole image has **one**
  `emitpds` (the loopback) and **no store to 0x0a68/0x0a6c** — the three
  substantive differences are no Primary2 emit, no GPU-side re-point, and no
  `PDSSEQDEPENDENCY` chaining.
* **Stage 0 answered:** we write `0x0a6c = 1` and `0x0a70 = 0x00013c01`
  ourselves and deliberately; the values describe **our** 4-word stub.
* **Stage 2 (re-point the parameters from the host) is CLOSED by measurement.**
  Report 288 read the `ATTRIBUTE_SIZE` 9 (144 B) against our 1-unit (16 B) segment
  as incoherent and set it to 1.  **The driver then does not come up at all:**
  `microkernel did not start (EDM launch faulted: BIF int 0xc002 fault 0x7ac0000)`,
  `probe ... failed with error -5`.  So `ATTR = 9` is **required** and `DATA` and
  `ATTRIBUTE_SIZE` are **different quantities** that are not expected to agree
  (trap 453).  Reverted: `a0a2ad3f…` restored, driver bound, zero "did not start",
  `0x0a70` back to `0x00013c01`.
* **Stage 1 DOES NOT EXIST either (report 290).**  `pvrsgx_fw.c:680` already writes
  `cr->event_pds_base` with `event_pds_addr(sdev)`, and that helper performs **the
  same `PDSExecBase` subtraction the vendor does** — so report 286's "we write a raw
  address" was wrong (trap 454: the driver reaches the register through a per-core
  table field, which two name/constant greps missed).  And the debugfs `pds` node
  shows the target is **our PDS0 stub** (6 words), where the vendor's register holds
  a **220-word dispatcher**.  **So the remaining difference is WHO DISPATCHES** —
  PDS in the vendor's design, the µkernel in ours (DECISIONS §132), now visible in
  the launch registers.
* **Stage 3 is CLOSED BY MEASUREMENT (report 291) — the launch-stub/dispatcher
  axis is done.**  The missing mechanism was a USSE-side `emitpds` that re-fetches
  the PDS program.  The record already had a negative (`rearm9`) with one hole: the
  one-shot flag was consumed by the **first** task end at boot, so the emit fired
  once, early, and never on a pass a fetch could follow.  Closed with
  `UK_REARM_EVERY=1` (emit at **every** task end, no flag) against a one-shot
  control, same tree:

  | arm | emits | flag loads | entry | tick |
  |---|---|---|---|---|
  | control `s87ctl` `d25a6f50…` | 7 | 7 | **2** | `0x101` |
  | every `s87every` `6ea3abef…` | 7 | **0** | **2** | `0x101` |

  `tick = 0x101` (~257 passes) proves the emit executed hundreds of times; the
  program was still fetched exactly twice.  Both arms verified in the binary
  (7 `emit.t2` sites, `sgx-disasm`) and both carry the `pds_size`/`pds_addr`
  patches.  **So a USSE-side `emitpds` does not cause a PDS fetch at any cadence**,
  and with the two earlier negatives (emit at `init_set`'s end faults the launch;
  `phas` at every task end regressed) **stage 3 has no viable construction.**
* **The launch-stub / dispatcher axis is therefore CLOSED** — the ninth such axis
  (traps 416, 425, 427, 446, 447, 448, 449, 451–455).  Per the abort condition
  agreed before this work, **the parked vendor stack is now the answer unless the
  operator chooses otherwise.**  The remaining difference from the vendor is
  structural: their `EVENT_PDS_EXEC` points at a 220-word dispatcher that issues
  its own `doutu` per event; ours points at a 6-word stub that hands every event
  to the µkernel.
* **`ATTRIBUTE_SIZE` is load-bearing and not understood:** `1` fails the probe
  (report 289), `9` works, and 9 (144 B = 36 words) is too small to cover the
  control-block words our event handler reads (to `0x3c` = 240 B), so the field is
  not a window over our handler either.  Only "9 is required" is established.
**THE LIBDBM 8× PITCH BUG IS FIXED AT SOURCE, A/B-VALIDATED AND DEPLOYED — the
`LD_PRELOAD` shim is RETIRED.**  `libdbm` asked for `width=1, height=<bytes>,
bpp=8`; omapdrm aligns the scanline pitch to 8, so every buffer was allocated 8×
too large.  Report 271 diagnosed it and we worked around it with an `LD_PRELOAD`
on `ioctl` (`tools/bench/gpu/dbmfix.c`).  maemo-leste publishes the source under
LGPL-2.1, and it **is** the library we ship.  Report 285; DECISIONS §135; trap 450.

* **Deployed the same session with the operator's approval** ("the libdbm patch is
  cleaner").  The patched library (`fb3b3350…`) is installed as
  `/usr/lib/libdbm.so.1.17.4948957` with `.stock` (`9a496937…`) preserved beside it,
  and `catacomb.desktop` `Exec=` is back to the shipped plain `catacomb`
  (`.dbmfix-bak` kept).  **The first build had no SONAME** — upstream gets
  `libdbm.so.1` from libtool and a direct `-shared` link does not, which would have
  let the loader record the *file name*; `build-libdbm.sh` now passes
  `-Wl,-soname,libdbm.so.1`.
* **Verified after a reboot:** **zero** processes preload `dbmfix.so`, catacomb is
  up and maps the patched file, panel `dpms On`, and omapdrm GEM is **7 700 480 B
  in 3 objects — identical to the shim's result.**  That identity is the correct
  outcome, not a null: the shim already achieved 1.00×, and what changes is that the
  fix is now **unconditional** instead of depending on an environment variable
  inherited from catacomb.
* **Owed:** retire `tools/rebake-hd3.sh`'s `DBMFIX_SO=` argument so the next hd3
  rebake does not reintroduce the shim.

* **The fix is `width = size; height = 1`** — one wide 8-bpp scanline, so the
  pitch is already 8-aligned and `size == pitch`.  Upstream has not fixed it
  (last `dbm.c` change `17ba0239c0`, 2025-01-08, a prime-fd flag fix), so this is
  a carried patch.
* **Measured through the library's own `dbm_buffer_create()` against omapdrm,
  reading the kernel's GEM total delta:** 2 457 600 B → **19 660 800 B (8.00×)
  stock** vs **2 457 600 B (1.00×) patched**; the same 8.00× → 1.00× at
  4 096 000 and 1 048 576 B.  Both arms built by
  `tools/bench/gpu/build-libdbm.sh` from committed sources (`dbm_stock.c` is
  byte-identical to upstream, `8270fdf1…`), each pushed with its md5 printed and
  each run with its own library in place.
* **The first A/B attempt was invalid** — the shell had copied the patched
  library before the first run, so both arms read 1.00×.  Caught by printing each
  arm's md5 beside its result (trap 450: an A/B is two runs with the arms
  actually in place).
* **Not deployed, and deliberately.**  The desktop is **llvmpipe**
  (`/usr/lib/dri/` does not exist, no closed `pvrsrvkm` loaded), so nothing renders
  on the SGX — but `libdbm` *is* live: `catacomb`, `tabula` and `epitaph` all map
  `/usr/lib/libdbm.so.1.17.4948957` via `DBMFIX=1
  LD_PRELOAD=/usr/local/lib/dbmfix.so`, launched through
  `/usr/share/wayland-sessions/catacomb.desktop`
  (`Exec=/usr/local/bin/catacomb-dbmfix`).  Live omapdrm GEM is 7 700 480 B in 3
  objects.  So the source patch **replaces a workaround that is currently
  carrying the desktop**; retiring the shim touches the live compositor and is
  the operator's call.
* **Toolchain gotcha, recorded:** `local/toolchains/armv7-eabihf` is **glibc**
  and its output will not load on the musl unit.  Use `MUSL_CC`.
* **Nothing here bears on the render wall** (omapdrm is scan-out); the SGX540
  stall is exactly where session 86 left it.

**Bench at the session-87 open (measured, not assumed).**  `7.3.3`, up 55 min at
the open.  Firmware **`kick18ccb`** (`d4087521…`) and module **`96368b07…`**, both
matching §1.  **`BOOTCTR_FCTRY 0x25`** — `pbrpmb: topup: 0x25 >= threshold 0x1e,
no write`, `record@196 = 25000000`; HANDOFF §1's `0x31` was stale and is
corrected.  `resets 1` on this boot, so any *render* measurement would need a
fresh boot — none was needed here (the harness allocates, it does not render).
`usb0` up; `wlan0` down.  Desktop llvmpipe, measured.  DRM mapping:
`card1`/`renderD129` = pvr, `card0`/`renderD128` = omapdrm, `dri/0/gem` =
omapdrm's record.

## Previous state — 2026-11-28 (session 86)

**THE µKERNEL-INSTRUMENT QUESTION IS DISSOLVED AND THE WALL IS NOW A REGISTER
FACT: THE VDM NEVER LEAVES THE CONTROL STREAM, AND `MTE_EMIT` b17 IS WHAT HOLDS
IT THERE.**  HANDOFF-86 §0b asked whether the VDM's state record ever gets its
USE task *admitted*, as a µkernel instrument.  **No µkernel — ours or the
vendor's — dispatches that task**, so there was no site to instrument; that was
settled statically, then the hardware's own status register answered the
question in four boots.  Trap 447; DECISIONS §132.

* **The premise was wrong, and four sources said so before a boot.**  Our image
  writes `VDM_CTRL_STREAM_BASE` (0x238) from `cmd+0x250`, pulses `VDM_START`
  (0x200), then `lapc` — and **never reads 0x238 back**
  (`grep 'ldr #142'` = 0 hits), so it cannot walk the stream.  The vendor's
  `KickTA` writes the same two registers **unconditionally**
  (`ta.asm:3450`, `:4630`; the guarded copies are inside
  `SGX_FEATURE_VDM_CONTEXT_SWITCH`, which this core does not define).  The DDK
  spec says USSE execution "is triggered by the **SGX PDS hardware component**"
  (`Microkernel.Overview.1.1.5` §5), and the clone's own `docs/PDS.md` agrees.
  So an "admission counter" would have been a store at a site that does not
  exist — trap 430's cost with no possible upside.
* **The instrument that does exist: `EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) STATUS
  b0**, named in `sgx540defs.h:1150` and read by the vendor's own per-core debug
  dump (`sgxinit.c:1073`); the vendor polls it as "wait for VDM to go idle"
  (`ta.asm:3134-3148`, exit on 1).  Read through the driver's `status` node via
  two new per-core fields (module `27d6fedf…`).
* **Validated on this silicon, with the transition seen in real time.**
  Idle **1**; the stalling frame **0** at every sample through the full 2 s in
  **two clean boots**; `SGXGEN_NO_STATE` (stream completes) **1** throughout;
  and `SGXGEN_STATE_NO_MTEEMIT` going **1 → 0** as the stream starts (TE awake,
  `0x001800f8`), then **→ 1** as it finishes.  So session 82's inference is now a
  measured register fact: **the VDM never leaves the control stream in a
  stalling frame, and clearing `MTE_EMIT` b17 is what lets it leave.**
* **What it does not say.**  b0 = 1 is not "the render works": the `NO_MTEEMIT`
  run idles the VDM and still times out, `0/1 frames right`.  And b0 = 0 does
  not separate "still decoding the record" from "blocked on the task that record
  dispatched" — only that the stall is on the **VDM's side of the stream**.
* **Two negatives in the same build.**  `PDS_PC_BASE` (0x0b2c) is **not** a live
  program counter: constant `0x00200e50` across 8 tight idle samples while
  `USE0_SERV_EVENT` climbed `0x1040f → 0x1043a`.  And **USE2/USE3 service
  counters are EMPTY** on all six at idle and through the hang, so "the task ran
  on a pipe the dump never watched" is excluded — no vertex-pipe task is
  serviced on any of the four pipes.
* **The render wall is otherwise unchanged** and the page fault still sits on top
  of it; the client is still proven (session 82), and the excluded set stands.

**Continuation in the same session — the context-store registers are INERT, and
`-k 1` STARVES THE MTE CLOCK (traps 447/448, DECISIONS §133).**

* **`VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344) are excluded, and the A/B is what
  excludes them.**  They carry a state record's own
  `BASEADDR`/`SD`/`USEPIPE`/`MTE_EMIT`/`DATASIZE`, so they were the natural read
  for "which record is the VDM parked in".  Read mid-hang with the fault
  cleared: **zero in idle, in the stalling baseline, and under `NO_STATE`** —
  the last being the arm where the stream completes and the VDM idles.  An
  identical reading across that A/B means no per-record write (trap 447's
  `PDS_PC_BASE` lesson), and the vendor only writes them inside
  `SGX_FEATURE_VDM_CONTEXT_SWITCH`, which this core does not define.  The read
  path was controlled in the same dump (`TE_SCREEN 0xf007`, `MTE_CTRL 0xa2`).
* **`-k 1` puts the MTE clock ASLEEP — a state no earlier session recorded.**
  Every session since 79 treated `CLKGATESTATUS 0x001800f0` as *the* mid-hang
  signature.  Timestamped on-device series, two clean boots per arm: `-k 2` gives
  `0x001800f0` (MTE awake) and `-k 1` gives **`0x001800e0`** — `0xf0 ^ 0xe0 =
  0x10`, bit 4, the MTE clock.  TE asleep and the VDM still in the stream in
  both, same timeout, same `0/1 frames right`.
* **It is a question, not a mechanism.**  "The VDM waits on an MTE acknowledge"
  predicts the baseline arm should work; the baseline has the MTE awake and still
  stalls.  The correlation runs against the causal direction, so it is recorded
  as a new unexplained state, not a lead to build on.
* **Two method flaws found and fixed:** sampling that starts before the tool has
  submitted misses the job window (it needs ~2 s) and nearly produced a false
  "the VDM finishes under `-k 1`"; and one `-k 1` run was taken without the
  fault-clearing knobs, so it ended in 0.07 s and every sample read post-reset.

**Session 87 starts OFF THE BENCH: two upstream artefacts checked (report 284,
REVISED).**  The first version of that report was wrong on both counts and the
operator caught it; corrected and verified:

* **`openpvrsgx` `letux/pvrsrvkm-1.8.869593` ships NOTHING we do not already
  have.**  Our `Pdrive/GFX_Linux_DDK-master` is `PVRVERSION_BUILD 869593`
  (`sgxddk 18 1.8@869593`) — *the same build as the branch name* — and a
  blob-by-blob SHA comparison of its `eurasia_km` against ours is **199 identical,
  0 differing, 2 missing** (`Makefile`, `build_KM.sh`, and our `Makefile` is the
  newer superset of theirs).  The OMAP4 `sysconfig.c` I called a discovery hashes
  `25eb83a3…` on both sides.  **No OMAP4 glue to import; no `SYS_SGX_PDS_TIMER_FREQ`
  to fetch — `sysconfig.h` has it locally as `(1000)`.**  Trap 399 already covers
  its prebuilt `ukernel.bin`.
* **pvrports' TODO "use latest pvr blobs" does not mean they run 1.8.**  Their
  `sgx-ddk-um` APKBUILD is `pkgver=1.17.4948957` on both `master` (`94ea3944`) and
  `edge` (`c7dbb0a0`), and `DECISIONS 77` records that **we deploy exactly the
  `edge` source, `MightyM17/sgx-ddk-um c7dbb0a0… ti443x`**.  The TODO means 1.17 is
  the practical ceiling for the closed UM and newer blobs need shims — the same
  `gcompat`-class problem §78 hit.  **There is no newer-blob stack to adopt.**
* **The one real find survives: `maemo-leste/sgx-ddk-um`'s `dbm/` is source we do
  not have** — the proprietary `libdbm` we shimmed with `LD_PRELOAD` (report 271),
  still carrying the `width=1; height=size; bpp=8` defect.  Patch at source and
  retire `dbmfix.so`.

**Process lesson recorded in the report:** a claim that an upstream "has X" must be
preceded by a check that we do not already have X — the cost was one `md5sum`.

**Bench at the session-86 close.**  Region 0 `0x02C1DDC2` (no flash), region 1
`20a5edd3…`; hd3 the session-71 rebake, `/dev/loop0` ext4 rw (989.9 M used,
53.2 G free).  **`BOOTCTR_FCTRY 0x25`** at the last boot (`0x25 >= threshold
0x1e, no write`).  Firmware **`kick18ccb`** (`d4087521…`, never changed);
module reverted to **`96368b07…`** and proven.  Two instrument builds are kept
on the unit: `powervr_sgx.ko.s86vdmwait` (`27d6fedf…`, the VDM idle bit +
`PDS_PC_BASE` + USE2/USE3) and `powervr_sgx.ko.s86ctx` (`604b1c5b…`, adds
`VDM_CTX_STORE_STATUS/STATE0/STATE1`); pre-session copies `.pre-s86`/`.pre-s86b`
= `96368b07…`.  `resets` climbs one per render, so every measurement set started
from a fresh boot (`resets 0`).  `BIF_FAULT 0` at idle; `usb0`
`169.254.0.1/16` up; **`wlan0` down** (the GPU resets take it down); battery
`Full` 100 %, 4.150 V; panel `bl_power` 0; desktop llvmpipe.  Twelve boots
spent, all clean.

---

## Session 96 close (2026-12-11) — production series boots without 0900; clean pmbootstrap stack built and booted; Wi-Fi association read as "broken"

The production series `0001–0010` (no `0900`) boots; the kernel is a
pmbootstrap source package (`linux-blackberry-playbook` r5); hd3 is a
pmbootstrap `ui=cheip` rootfs (cheip5 content with the NM conf/timeout
applied live). Bench: region 0 crc **`0x8A551A42`** (LoadEnd
`0x80B16654`), region 1 sha256 `fe1037c2d3c144fe…`, hd3 ext4 magic `53ef`,
`BOOTCTR_FCTRY 0x21`, battery `Full` 100 % 4.149 V. Wi-Fi association was
recorded as broken in the clean stack; the session-97 note shows that was a
**5-second measurement window** — it associates after minutes of retries,
and the catacomb hand stack behaves the same. Full record:
`docs/sessions/session-96.md`.

---

## Session 94 close — superseded snapshot moved out of STATE.md at session 100

> **Kept as the record.**  The device-side change list and the renderer
> reasoning are useful history; current state is in
> [`docs/project/STATE.md`](../project/STATE.md).

**Renderer: SOFTWARE — and that is a measurement, not a fallback.**  On the
SGX540 the GL path (FemtoVG) renders this UI at **3 fps** using ~12 % of one core,
i.e. it is *waiting* on the driver; the software renderer of the same scene does
**30 fps** at ~83 %.  Cause, measured (`tools/bench/gpu/pvr-gles-bench.c`):
per-draw-call cost in the closed DDK is ~0.16 ms — 400 draws over a VBO take
63 ms where the same geometry in **one** draw takes 0.1 ms — and fill rate is
fine (12.3 Mpix of blended overdraw in 5 ms).  FemtoVG emits one draw per path
(and two for every antialiased path), so a few hundred elements cost ~0.3 s per
frame.  The GPU path stays available (`SLINT_BACKEND=linuxkms-femtovg`) and a
**batching** GL renderer (Skia, `--features device-skia`) is the way back to the
GPU.  See ROADMAP **7a-cheip-renderer**.

**Bench at the session-94 close — read on the unit that session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3` (`7.3.3 #5 SMP`, `armv7l`)**, `PRETTY_NAME="Nura edge"` — **not** TabletOS |
| region 0 | **`0x02C1DDC2`** — from the image file `boot/chainloader/kernel.img` (10 450 520 B), sha256 **`70474c01…`** |
| region 1 | **`20a5edd3…`** — not re-read in session 94 |
| hd3 | `5d3eac8f…` at `0x4915`, 62.5 G; raw ext4 superblock magic `53 ef` at `0x49000000 + 1024`; root `/dev/loop0` ext4 rw, UUID `aed244ce-021b-4bd8-9031-05c4a56dd213` |
| `BOOTCTR_FCTRY` | **`0x27`** logged at the session-94 start; not readable at the wrap-up (dmesg wrapped) |
| CPU | `nproc` 2 |
| GPU | `56000000.gpu` → `/sys/bus/platform/drivers/pvrsrvkm`; `card0`/`renderD128` = omapdrm, `card1`/`renderD129` = pvr; **0 `PVR_K:(Error)`** |
| module | vendor-stock `56eac1ba…` at the close; GEM build `1b561565…` swapped out for the glyph test; restore `…ko.keep-s94-gem` before any Kumo work |
| GLES lib | **PATCHED** `libGLESv2_PVR_MESA.so.1.17.4948957` = **`5727eaa7…`** (zero-handle guard); stock `ce00fb37…` |
| Mesa | `libgbm.so.1.0.0` **`3b95d1b8…`** |
| libdbm | **`fb3b3350…`** (patched); stock `9a496937…` neutral on the GL glitch |
| session | Cheip OS via tinydm: `/var/lib/tinydm/default-session.desktop` → `cheip.desktop` → `/usr/local/bin/cheip-playbook-session` → `/usr/bin/cheip-shell` |
| renderer | **software** (`linuxkms-software`), `SLINT_SCALE_FACTOR=1.0`, `SLINT_DRM_FLIP=1` |
| removed | `catacomb`, `epitaph`, `tabula`, `postmarketos-ui-catacomb(-openrc)`; APKs in `/root/retired-s94/`; **purged 215 packages** — trap 483 |
| net | `usb0` `169.254.0.1/16` UP, dropbear up; `wlan0` DOWN (NM/dbus/wpa/polkit/elogind/pulse purged — trap 483) |
| panel | `card0-LVDS-1` connected, `1024x600`, `bl_power` 0 |
| battery | Full, 100 %, 4.135 V at the wrap-up |

**Device-side changes in session 94 (no flash, no module change, no
RPMB/NVRAM/MCT write):** `/usr/bin/cheip-shell`;
`/usr/local/bin/cheip-playbook-session`;
`/usr/share/wayland-sessions/cheip.desktop` and the tinydm default-session
link; `/etc/udev/rules.d/99-playbook-tty.rules`; `/etc/init.d/cheip-runtime-dir`;
`/etc/conf.d/tinydm` `AUTOLOGIN_UID=10000`;
`~playbook/.local/share/cheip/data.json` `screen_timeout=5`;
`MESA_LOADER_DRIVER_OVERRIDE=pvr` in `env-wayland.d/60-pvr.sh`.
Deployed binaries: `/usr/bin/cheip-shell` md5
`8124437987d68a1df61035b844fe374f`;
`/usr/local/bin/cheip-playbook-session` md5
`744eb559a6888a7d4b03e90fcfb87d2d`.  The vendor-stock
`pvrsrvkm_omap4_sgx540_120.ko` (`56eac1ba…`) replaced the GEM build for the
glyph test.

**The pvr render node exports — the buffer wall gone; the browser not yet**
(session 90): `gbm_bo_create(GBM_BO_USE_RENDERING)` on `renderD129` returned
`fd_for_plane0=6, gbm_bo_get_fd=7` (1.000×); the full WebKit surface chain
passed 3/3.  Fixes: Mesa `gbm_dri` (`0002-gbm-dumb-buffer-on-render-node.patch`),
`libdbm` (`dbm.c`: pvr driver, `bpp=32 width=bytes/4`, `cpu_access_prepare`
uses `get_primary_fd()`); the DDK userspace `PVRDRIGetDeviceTypeFromFd` type-3
branch is vendor design — don't force it.  `libgbm`/`libEGL_amber` are a
matched pair.  Session 91 deployed the `libGLESv2` sync-info guard
(`5727eaa7…`) and session 92/93 named the remaining `EVENT_OBJECT_WAIT` (73)
fence wedge; captures `kumo-wedge-eventobjectwait-2026-12-08.txt`,
`kumo-srcsync-guard-run-2026-12-07.txt`, etc.  Closing Kumo wedges the GPU
(trap 472).  Session 91's two instrumented modules were reverted.

---

## Session 100 close — superseded snapshot moved out of STATE.md at session 101

> **Kept as the record.**  Current state is in
> [`docs/project/STATE.md`](../project/STATE.md).

# Current state

## Current state — 2026-12-15 (session 100 close: Skia/ALPHA8 live and smooth; USER_NS/browser, Store and Waydroid kernel bring-up; post-flash boot stall top priority)

**The clean stack works. Wi-Fi associates.** r9 on region 0 + the cheip5
rootfs on hd3: NetworkManager takes minutes and retries (firmware
watchdog), while a manual `nmcli con up TeleCentro-AW` after a directed
scan is 1–2 s. Measured `192.168.0.232/24`, `GENERAL.STATE:100`.

**Skia OpenGL is the live renderer and is smooth (session 100).** The
SGX540 DDK's R8 (GL_RED) update/draw penalty (~50 ms/15 ms at 512²) is
removed by enabling Skia's PowerVR54x ALPHA8 fallback on every platform
(`skia-0001-powerpvr54x-alpha8.patch`, `cheip-shell-exp9` md5
`d041e4cc…`); atlas uploads are ~0–0.3 ms. The operator confirmed the
quick-settings shade and Settings app smooth, with the FPS overlay
reading ~32 fps main / 20–28 fps Settings (frame pacing: render ~18 ms
over 16.6 ms + the pacer's half-refresh wait). SmallPathRenderer disabled
(`CHEIP_SKIA_NO_SMALL_PATHS=1`); partial and tile-band rendering off
(both regressed the shade). FemtoVG remains as the backed-up fallback.

**Browser works (slow) after the kernel fix.** `CONFIG_USER_NS=y` alone
was not enough: `current_chrooted()` refused user namespaces because the
initramfs `chroot`ed into hd3. `initramfs/init.c` now uses the switch_root
pattern (`MS_MOVE` root mount to `/` + `chroot(".")`); `unshare -Ur`,
plain and nested bwrap all pass, and the browser opens.

**Store and Waydroid.** The Store Linux tab installs without false
"install failed" (apk exits 2 on two persistent errors; the helper now
decides on `apk info -e`; deployed helper `76d08652…`). The OTA pin was
narrowed so the Android catalog host works (hosts pin removed, OTA apk
repo removed, update manifest pointed at dead localhost). Android tab
works; Waydroid kernel options enabled (binder IPC+fs, PSI, veth, pids/
cpuset cgroups, FUSE, checksum target); Waydroid initialised with
Lineage 20 images (the helper's `response[-1]` bug fixed) and
**session/container are RUNNING** (IP UNKNOWN); an Android app install is
not yet verified.

**Top open issue — post-flash boot stall:** after the r8 and r9 region-0
flashes the unit sat at the two Tux logos with a frozen cursor, USB
absent, then reset itself and booted (three times this session). The
reset loop crossed `BOOTCTR_FCTRY` below `0x1e`; `/init` topped it up to
`0x32` (one sealed write) and this boot logged `0x31`. Cause unknown
(HANDOFF §3).

**Bench at the session-100 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #10-winchester SMP`** (pmbootstrap r9), clean `ui=cheip` stack; Cheip shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x7D4912E9`** — r9 image `local/work/build96/imgpmb9/kernel.img` (sha256 `6f6c6d35…`, `0xA33504` B; media trailer last-4 `e912497d`); **verified from media** |
| region 1 | sha256 **`fe1037c2d3c144fed2980311dc51f018fd05f995c43b7ec1bb13d677aeacb573`** (read from media @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs modified in place: shell exp9, Skia `shell.env`, patched helper, r9 modules (`/lib/modules/7.3.3`, 843; backups `/root/modules-7.3.3-{r5,r8}.bak`), `/etc/hosts` + `/etc/apk/repositories` + `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`); the reset loop crossed below `0x1e` and `/init` topped up to `0x32`, then this boot decremented to `0x31` (the write is inferred from the sequence). dmesg has since wrapped → **UNREAD now**; re-read next boot |
| `wlan0` | **connected** to TeleCentro-AW (`58:90:43:66:e8:77`, ch11/2462), `192.168.0.232/24`, `GENERAL.STATE:100` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`, ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0; never-blank timeout |
| battery | Charging, 35 %, 3.879 V (final read) |
| device files | `/usr/bin/cheip-shell` = `exp9` (`d041e4cc…`; backups `/root/cheip-shell.femtovg-s99.bak` `fe2e9dca…`, `/root/cheip-shell.exp8.bak` `abf2b508…`); `/var/lib/cheip/shell.env` = Skia (`91f75079…`; backup `/root/shell.env.femtovg-s99.bak` `388e35f0…`); `/usr/libexec/cheip/cheip-helper` patched (`76d08652…`; backups `/root/cheip-helper.pre100.bak`, `/root/cheip-helper.pre042.bak`); `/etc/hosts` / `/etc/apk/repositories` backups `/root/hosts.pre100.bak`, `/root/apk-repositories.pre100.bak`; `/etc/cheip/update.json` manifest dead localhost; FPS pref `"fps":"0"`; Waydroid images Lineage 20, session/container were RUNNING (`IP UNKNOWN`), at the final check **Session STOPPED** while an operator `waydroid app install` (NewPipe) was pending (binder `cannot find target node`; no app verified); test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |

**No restore is needed.** The smooth Skia + r9 stack is live. Older
image fallbacks: `local/work/build96/imgpmb8/kernel.img` (`0xC124A125`),
`imgpmb5/kernel.img` (`0x8A551A42`); FemtoVG backups above.

**Next step:** settle the post-flash boot stall (HANDOFF §3, operator's
top priority); then verify Android app install/launch end-to-end;
`cheip-shell` 0.6.42-r2 apk, QNX capture session, NM autoconnect and
upstream gaps remain queued. Wi-Fi/`7a-wifi` secondary.

> **Session 100 update (2026-12-15):** Skia ALPHA8 verified and live;
> USER_NS + switch_root fixes made bwrap/browser work; Store install and
> Android-tab fixes; Waydroid kernel/init bring-up (session/container
> RUNNING); post-flash boot stall tracked. Details:
> `docs/sessions/session-100.md`, traps 509–517, DECISIONS §154–155.

> **Session 99 update (2026-12-14):** the Skia transition freeze was
> root-caused on the unit: the SGX540 DDK charges a **whole-texture-size**
> cost on every `glTexSubImage2D` to an already-drawn texture and on the
> next draw afterwards (512² ~125 ms, 2048² ~1.2 s). Skia's glyph atlas
> (default 2048²) and its **SmallPathAtlas** (hard-coded 2048²) are the
> two culprits. `CHEIP_SKIA_GLYPH_KB=256` (512² glyph page) cut glyph
> uploads from ~850 ms to ~50 ms measured on unit; the SmallPathAtlas
> patch (`CHEIP_SKIA_SMALL_PATH_KB` / `CHEIP_SKIA_NO_SMALL_PATHS`) is
> built into `cheip-shell-exp8` (host `local/work/build99/`, md5
> `abf2b508…`) and still to be deployed/verified on the unit. Also found:
> the shell's rendering notifier makes Slint partial rendering `None`
> (session-98 `use_partial_rendering` was inert); env
> `SLINT_SKIA_FORCE_PARTIAL` keeps it on. Cheip branch
> `playbook-0.6.42` commit `b246eca`. FemtoVG restored live; no flash.
> `BOOTCTR_FCTRY 0x25`; battery 100 %, 4.150 V.

> **Session 98 update (2026-12-12):** the clean stack's GPU was bare
> drivers (gallium mesa, llvmpipe) — the closed pvrports userspace
> (fresh r2 build + mesa-pvr+0002) is installed, `sgx-ddk-um` runs at
> boot, `GL_RENDERER: PowerVR SGX 540` verified cold. FemtoVG is the
> live renderer (laggy, operator dev target). Skia was profiled:
> components cheap (7–27 ms), per-frame `ctx.flush()` 126–2900 ms =
> the freezes; skipping flush = black panel (unsubmitted work).
> Paced-flush fix owed (DECISIONS §152, traps 503–505 + session note).
> Wi-Fi: manual 1–2 s both arms; autoconnect ~100 s+ is NM backoff.
> Browser broken: `CONFIG_USER_NS` unset → bwrap fails (kernel fix owed).
> Cheip rebased to 0.6.42 locally (unpushed). `BOOTCTR_FCTRY 0x26`.

## Session 101 close — superseded snapshot moved out of STATE.md at session 102

## Current state — 2026-12-15 (session 101 close: post-flash boot stall root-caused and fixed — CPU-1 monitor SMC hang; pbrpmb pinned to CPU 0, r10 top-up verified; GPU/UI performance investigation next)

**The post-flash boot stall is solved (session 101).** The hang at the two Tux
logos with a frozen cursor and no USB is the boot-time `/init` → `/pbrpmb`
top-up calling the secure-monitor SMC transform (`/dev/pbunseal`) on CPU 1:
the monitor SMC from CPU 1 freezes the whole non-secure world (no timers/USB;
WDT2 resets it after its 58.6 s window).  The hung r9 ring log ends inside
`/pbrpmb`'s first `read_value` after `random: pbrpmb: uninitialized urandom
read` (1.759796 s; `/init` ran at 1.439 s and WDT2 was already reprogrammed at
0.444 s).  On r7, `pbrpmb blockscan` (MMC read + SMC unseal) succeeds pinned to
CPU 0 and freezes the unit pinned to CPU 1; `counter`/`read` (MMC only) succeed
on both.  QNX pins its monitor users to CPU 0 (`trustzone-omap4` decodes to
`ThreadCtl(RUNMASK, {1})`; `rpmb-omap4` carries the same runmask code), which
is why the reference never hits this.  Fix: `initramfs/rpmb.c`
now calls `sched_setaffinity(0, {0})` at the start of `main()` before any
monitor call.  R10 (`#11-winchester`, crc `0x25A28CD3`) is built with
pmbootstrap, flashed and validated: modules load (0 `disagrees about version`),
the top-up completed on every boot, and the automatic sealed write path was
exercised (`0x1d -> 0x32`, RPMB counter 13112, `PASS`), followed by a boot
reading `0x31 >= threshold 0x1e, no write`.

**The clean stack works (session 100 state).** r10 kernel + `cheip5` rootfs on
hd3; Skia OpenGL on GPU is the live renderer (`cheip-shell-exp9` md5
`d041e4cc…`, ALPHA8 workaround; operator-verified smooth, ~32 fps main /
20–28 fps Settings); `CONFIG_USER_NS=y` + `MS_MOVE` switch_root init makes
bwrap/browser work (slow); Store Linux installs fixed (`apk info -e` helper);
the OTA block was narrowed so the Store Android catalog works; Waydroid
kernel options enabled with Lineage 20 images initialised.

**The GPU/UI performance gap is the next job (operator, session-101 close).**
The SGX540 composites a full frame in 0.4–1.4 ms, but the closed DDK charges
~0.16 ms per draw, the Skia shell is paced at ~32 fps, the browser is very
slow and the SGX core clock/OPP under Linux is unmeasured; the reference UI
runs at 60 fps.  Plan: measure the SGX OPP Linux vs reference, run the same
GLES workload on both if possible, profile Cheip Web (CPU vs GPU), and check
whether the 2D game under Waydroid is GPU or SwiftShader (HANDOFF §3).
**Android verification follows (HANDOFF §3b).** `waydroid status` at the
session-101 close: **Session STOPPED**, Vendor MAINLINE (the images/init from
session 100 remain; `/dev/binder` absent at the wrap-up read).  No Android
Store app has been verified installed/launched yet.  `cheip-shell` 0.6.42-r2
apk, QNX capture (buttons/accel/magnetometer), NM autoconnect, console SIGSEGV
and upstream gaps remain queued.  A quiet-readback-image hang observed by the
operator has no CPU-1 path (`maxcpus=1`) and remains open/low priority.

**Bench at the session-101 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip` stack; shell **Skia `exp9`** (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); modules load cleanly (843 modules) |
| region 0 | crc **`0x25A28CD3`** — r10 image `local/work/build96/imgpmb10/kernel.img` (sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, 10 701 612 B = `0xA34B2C`, LoadEnd `0x80B3432C`, chainloader 1000 B); media trailer last-4 `d3 8c a2 25`; media read-back sha256 equals the host file |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`; changed from session 100's `fe1037c2…` by quiet readback-image boots mounting the region-1 BusyBox root rw) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9, Skia `shell.env`, patched helper, `/etc/hosts` + `/etc/apk/repositories` + `/etc/cheip/update.json`, Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x31` read at this boot** (`pbrpmb: topup: 0x31 >= threshold 0x1e, no write`).  The previous boot read `0x1d`, wrote `0x32` (`RPMB counter 13112`, `PASS`), and the bootloader decremented to `0x31`; the boot before read `0x1e` (no write) |
| `wlan0` | **connected** to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`, ACM `/dev/ttyACM0` present; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | Charging, 93 %, 3.815 V (`POWER_SUPPLY_VOLTAGE_NOW=3815000`, final read) |
| device files | `/usr/bin/cheip-shell` = `exp9` (`d041e4cc…`; backups `/root/cheip-shell.femtovg-s99.bak` `fe2e9dca…`, `/root/cheip-shell.exp8.bak` `abf2b508…`); `/var/lib/cheip/shell.env` = Skia (`91f75079…`; backup `/root/shell.env.femtovg-s99.bak` `388e35f0…`); `/usr/libexec/cheip/cheip-helper` patched (`76d08652…`; backups `/root/cheip-helper.pre100.bak`, `/root/cheip-helper.pre042.bak`); `/etc/hosts` / `/etc/apk/repositories` backups `/root/hosts.pre100.bak`, `/root/apk-repositories.pre100.bak`; `/etc/cheip/update.json` manifest dead localhost; FPS pref `"fps":"0"`; `/tmp/pbrpmb` pinned build md5 `8ecbb2ab83a240242f378b3bdf099055`; `/tmp/ringdump`; test binaries `/tmp/cheip-shell-exp*`, `/tmp/uploadtime*` |
| Waydroid | Lineage 20 images (`system.img` 1 398 947 840 B, `vendor.img` 192 909 312 B; session 100); at the close `waydroid status`: **Session STOPPED**, Vendor MAINLINE; `/dev/binder` absent at the wrap-up read; **no Android app verified installed/launched yet** |

**No restore is needed.** The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8/kernel.img` (`0xC124A125`); r5
`imgpmb5/kernel.img` (`0x8A551A42`); quiet readback
`local/work/kernel-readback-quiet.img` (`0x5BBCD22E`); FemtoVG backups above.

> **Session 101 update (2026-12-15):** post-flash boot stall root-caused to the
> monitor SMC from CPU 1 hanging `/init`'s `pbrpmb` top-up; `pbrpmb` now pins
> itself to CPU 0; r10 built and validated with top-up read + sealed write
> PASS.  Android Store verification deferred to session 102.  Details:
> `docs/sessions/session-101.md`, trap 518, DECISIONS §156,
> `docs/captures/playbook-live-2026-12-15-boot-stall-smc-cpu1.txt`.

## Session 102 mid-session snapshot — superseded at the session-102 wrap-up (memory/storage phase)

## Current state — 2026-12-16 (session 102 close: GPU/UI performance gap measured — SGX 192 vs 307.2 MHz, browser CPU-bound with the GPU option mis-wired to renderD128, Tower is the shell's Skia game; Waydroid blocked in SwiftShader Vulkan)

**The GPU/UI performance gap is explained (session 102, report 300).**
The SGX540 runs at **192 MHz** under Linux (`dpll_per_ck` 192, `dpll_per_m7x2_ck`
192, `l3-gfx-clkctrl:0000:24` `sgx_clk_mux` 192) vs **307.2 MHz** on the 1917
reference (DPLL_PER 768 MHz, M7 ÷5); the DT's 307.2 MHz `&sgx_module` rate is
lost because `dpll_per` is shared with DSS and the closed `pvrsrvkm` never sets
a rate.  The closed DDK's per-draw/state round trip is the renderer wall
(`pvr-gles-bench` at 192 MHz: femtovg-like 400 paths 0.115 ms/path = 46.0
ms/frame; batched 1.94 ms/frame; fill 13.4 ms).  **Cheip Web is CPU-bound and
never gets GL:** its GPU option (and the shell's linux-dmabuf feedback) gates
on `/dev/dri/renderD128`, which is **omapdrm** here (the SGX is `renderD129`);
the GPU start failed and the CPU path forces cairo/no-GL/WebKit
`HardwareAccelerationPolicy.NEVER`.  Profile: WebKit's single main thread
93 % of one core (animated JS page), 96 % (CSS-only), 18 % (google idle); both
cores 73–75 % busy.  **"Tower" is the shell's built-in Slint/Skia game on the
SGX** (not Waydroid/SwiftShader); its ~15 fps is the Skia render/page-flip
pacing (the cap pref is `frame_rate`, absent ⇒ panel 60 fixed; `fps` is the
overlay).  **Waydroid/Android does not boot:** the container/session run and
binder works, but `sys.boot_completed` never becomes 1; SurfaceFlinger
SIGSEGV-loops in SwiftShader Vulkan (`vulkan.pastel.so
sw::DrawCall::setupSolidTriangles`).  No Android app verified.

**Core memory and storage speeds measured (session 102, report 301).**  DRAM
**reads ~0.16 GB/s** (every load form; **~0.5 GB/s** with software prefetch),
**writes ~2 GB/s**, `memcpy` 0.30 GB/s, dependent-load latency **~280 ns** at
64 MiB (204 ns at 4 MiB; L1 ~4 ns, L2 ~23–35 ns), and **no scaling with
1/2/4 pinned threads** (0.16/0.18/0.18 GB/s) → the read path is shared and
serialised.  The x86 host runs the same code at 21 GB/s / 82 ns.  DDR is running
(400 MHz LPDDR2-800; writes prove it), so this is not "DDR off".  eMMC is 8-bit
High-Speed: **~30 MB/s** sequential read, **~870 random 4K IOPS** flat with
queue depth.  **Whether the 1917 reference OS behaves the same is unmeasured**;
it is the next reference session's job (DECISIONS §158).

(The bench table of this snapshot is superseded by the session-102 final
STATE.md: `BOOTCTR_FCTRY` `0x30`, battery Full 100 % 4.147 V, browser `gpu`
pref `1`, and the region-0/region-1 hashes re-read at the close.)

## Current state — 2026-12-16 (session 102 close: GPU/UI gap and core memory/storage speeds measured on Linux; next reference-TabletOS session will compare them)

**The Linux GPU/UI performance gap is explained (session 102, report 300).**
The SGX540 runs at **192 MHz** under Linux (`dpll_per_ck` 192, `dpll_per_m7x2_ck`
192, `l3-gfx-clkctrl:0000:24` `sgx_clk_mux` 192) vs **307.2 MHz** on the 1917
reference (DPLL_PER 768 MHz, M7 ÷5); the DT's 307.2 MHz `&sgx_module` rate is
lost because `dpll_per` is shared with DSS and the closed `pvrsrvkm` never sets
a rate.  The closed DDK's per-draw/state round trip is the renderer wall
(`pvr-gles-bench` at 192 MHz: femtovg-like 400 paths 0.115 ms/path = 46.0
ms/frame; batched 1.94 ms/frame; fill 13.4 ms).  **Cheip Web is CPU-bound and
never gets GL:** its GPU option (and the shell's linux-dmabuf feedback) gates
on `/dev/dri/renderD128`, which is **omapdrm** here (the SGX is `renderD129`);
the GPU start failed and the CPU path forces cairo/no-GL/WebKit
`HardwareAccelerationPolicy.NEVER`.  Profile: WebKit's single main thread
93 % of one core (animated JS page), 96 % (CSS-only), 18 % (google idle); both
cores 73–75 % busy.  **"Tower" is the shell's built-in Slint/Skia game on the
SGX** (not Waydroid/SwiftShader); its ~15 fps is the Skia render/page-flip
pacing (the cap pref is `frame_rate`, absent ⇒ panel 60 fixed; `fps` is the
overlay).  **Waydroid/Android does not boot:** the container/session run and
binder works, but `sys.boot_completed` never becomes 1; SurfaceFlinger
SIGSEGV-loops in SwiftShader Vulkan (`vulkan.pastel.so
sw::DrawCall::setupSolidTriangles`).  No Android app verified.

**Core memory and storage speeds measured (session 102, report 301).**  DRAM
**reads ~0.16 GB/s** (every load form; **~0.5 GB/s** with software prefetch),
**writes ~2 GB/s**, `memcpy` 0.30 GB/s, dependent-load latency **~280 ns** at
64 MiB (204 ns at 4 MiB; L1 ~4 ns, L2 ~23–35 ns), and **no scaling with
1/2/4 pinned threads** (0.16/0.18/0.18 GB/s) → the read path is shared and
serialised.  The x86 host runs the same code at 21 GB/s / 82 ns.  DDR is running
(400 MHz LPDDR2-800; writes prove it), so this is not "DDR off".  eMMC is 8-bit
High-Speed: **~30 MB/s** sequential read, **~870 random 4K IOPS** flat with
queue depth.  **Whether the 1917 reference OS behaves the same is unmeasured**;
it is the next reference session's job (DECISIONS §158).

**No media/rootfs/kernel change was made in session 102.**  The clean stack is
unchanged: r10 kernel + `cheip5` hd3 rootfs; `cheip-shell` Skia `exp9`
(`d041e4cc…`) on `linuxkms-skia-opengl` (GPU, ~32 fps main / 20–28 Settings);
`USER_NS` + switch_root init (bwrap/browser works, slow); Store Linux installs;
OTA hosts pin narrowed; Waydroid Lineage 20 images + init from session 100.
`cheip-shell` 0.6.42-r2 apk, QNX capture (buttons/accel/magnetometer), NM
autoconnect, console SIGSEGV and upstream gaps remain queued.

**Bench at the session-102 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** (re-read from `/dev/mmcblk1` read-only: image at raw `0x8100000`, 10 701 612 B = `0xA34B2C`, sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, trailer last-4 `d3 8c a2 25` at raw `0x8B34B28`) — unchanged from session 101 |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`; unchanged) |
| hd3 | `cheip5` rootfs: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` (`a5d6753f…`); patched helper (`76d08652…`); `/etc/hosts`/`/etc/apk/repositories`/`/etc/cheip/update.json`; Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x30`** read at this boot (`0x31` at the session's first boot; the operator rebooted host+tablet and this boot read `0x30`; each boot decrements, `/init` tops up below `0x1e`) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel | connected, `bl_power` 0, brightness 255/255 |
| battery | **Full, 100 %, 4.147 V** at the close |
| SGX/DRM | `pvrsrvkm` 1.17@4948957 (`/proc/pvr/version` `SGX_DDK sgxddk 1.17@4948957 (release) omap_sgx`, `SGX revision = 120`); **clock 192 MHz** (`dpll_per_ck` 192, `sgx_clk_mux` 192); `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = **pvrsrvkm** |
| memory | `ddrphy_ck` 400 MHz, `l3-emif-clkctrl` 400, L3 `l3_div_ck` 200; reads ~0.16 GB/s, writes ~2 GB/s, latency ~280 ns, no thread scaling |
| storage | eMMC `mmcblk1` (MCGAFA 59.4 GiB), 8-bit High-Speed 52 MHz: ~30 MB/s sequential read, ~870 random 4K IOPS |
| browser | operator's Cheip Web closed at the close; `~/.local/share/cheip-web/gpu` = `1` (operator toggled the GPU option; it was `0`, the CPU fallback, earlier); test pages/scripts only in unit `/tmp` (`bench-*.html`, `prof.py`, `sample.py`, `pvr-gles-bench`, `membw`, `pmu`, `pmutest`) |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present; cfg `gralloc=default, egl=swiftshader`; **no Android app verified** |
| device files | `/usr/bin/cheip-shell` = `d041e4cc7710a59c1aad68de04e13039`; `/var/lib/cheip/shell.env` = `91f750797bdc3d16288708e351608246`; `/usr/bin/cheip-web` = `a5d6753f2006ae3509ef62e75c5f4e2c`; helper = `76d08652949b08b65703fe7574929525`; `/tmp/pbrpmb` pinned (`8ecbb2ab…`); `/tmp/ringdump`; shell data.json `tower_best` 17, `fps=0` (overlay), no `frame_rate` |

**No restore is needed.**  The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`); r5 `imgpmb5`
(`0x8A551A42`); quiet readback `local/work/kernel-readback-quiet.img`
(`0x5BBCD22E`); FemtoVG backups above.

**Next step (operator direction, session-102 close): when the unit next runs the
1917 reference TabletOS, run the memory/storage probes and read the SGX clock on
it first** (DECISIONS §158): `tools/bench/membw.c` (reads, latency, thread
scaling), the eMMC throughput/IOPS, and `sgx_clk_mux`.  If the reference reads
like Linux, the memory anomaly is platform-intrinsic and the "RAM is broken"
question closes; if it reads at GB/s, the memory-path configuration is the fix
target (and the EMIF/L3/DMM registers can be read live there).  After that:
the SGX clock experiment (DPLL_PER 768 MHz in a one-variable boot image), the
Android rendering route (SwiftShader Vulkan crashes SurfaceFlinger), and the
browser renderD128→renderD129 wiring (DECISIONS §157), plus the carried queue.


---

# Current state

## Current state — 2026-12-16 (session 103 close: the 1917 reference A/B measured — DRAM latency ~47 ns vs Linux ~280 ns on identical EMIF registers, SGX 307.2 MHz confirmed; buttons/sensors/graphics captured; Linux restored)

**The reference A/B is done (session 103).**  The 1917 TabletOS oracle ran the
same probes as Linux, and the memory anomaly is **not** platform-intrinsic:

* **SGX clock confirmed.**  Live `CM_CLKSEL_DPLL_PER = 0x2801` (768 MHz),
  `CM_DIV_M7_DPLL_PER = 0x25` (÷5 = **307.2 MHz**), `CM_SGX_SGX_CLKCTRL =
  0x01070000` (bit 24 selects `dpll_per_m7x2`; module state reads disabled/idle
  even under GLES load).  `CM_CLKSEL_DPLL_CORE = 0x7D05` (800 MHz).
* **DDR configuration is identical.**  EMIF1/EMIF2 read exactly report 263
  §4b's Linux values (`SDRAM_CONFIG 0x80001AB9`, `REFRESH 0x00000618`,
  `TIM1 0x10EB0662`, `PWR_MGMT 0`, `L3_CONFIG 0x070700FF`), both EMIFs the same;
  DMM `LISA_MAP_0 = 0x80640300`.
* **Yet the reference is much faster.**  Same `tools/bench/membw.c` at
  1008 MHz: reference 64 MiB reads **0.32–0.44 GB/s** with dependent-load
  latency **~47 ns** (4M and 64M); Linux **0.16 GB/s** with **197/292 ns**.
  Thread scaling reference 0.40/0.46/0.47 GB/s (1/2/4) vs Linux flat 0.16.
  The Linux ladder steps up exactly at the L2/512-entry-TLB boundary; QNX
  documents variable page sizes (fewer TLB misses), and the PL310 latency/AUX
  registers also differ (`0x000`/`0x111`/`AUX 0x1E070000` vs the DTS
  `<3 3 3>` / `AUX 0x7E470000`).  **Fix target: the Linux memory-path
  configuration, not the DDR.**
* **eMMC** is the same class: reference sequential **22.8–26.9 MB/s**, random
  4 KiB **812–822 IOPS** at 1/2/4 threads; Linux ~30 MB/s and ~870 IOPS.

**Reference captures also done (session 103).**
* **Buttons:** `winchester-avcontrols` reads GPIO1: live `IRQENABLE_SET_0 =
  0x00700000`, `OE` bits 20–22 inputs, active-low; operator press test:
  **GPIO1_20 = volume down, GPIO1_21 = play/pause, GPIO1_22 = volume up**
  (`/pps/system/buttons/status` `bid_minus`/`bid_playpause`/`bid_plus`).  The
  **power button is the TWL6030 PMIC PWRON interrupt**, handled by
  `battery_win` (no GPIO change; it woke the panel).  Linux already has
  `CONFIG_INPUT_TWL4030_PWRBUTTON=m` with a `ti,twl6030-pwrbutton`
  compatible; a `gpio-keys` node is needed for the three GPIO buttons.
  **Not implemented yet.**
* **Sensors:** `sensor_config.xml` (Winchester rev 0): BMA150 `0x38`,
  orientation `x,y,z`, gpio 34; MPU3050 `0x68`, `x,y,z`, gpio 50; HMC5883L
  `0x1E`, **`-x,-y,z`**, gpio 59.  I²C ACK + registers captured (BMA150 chip ID
  `0x02`, HMC5883L ID `H43`), live `/dev/sensor/*` samples, and the BMA150
  calibration NVRAM record **`0x282F`** (matrix + offsets, matching slog);
  the DSP record **`0x2831` is absent**.
* **Graphics:** QNX Screen owns the 1024x600@60 display; the navigator is a
  **GLES2 SGX client** (`GL_RENDERER PowerVR SGX 540`, DDK **1.7@788837**).
  Ported `pvr-gles-bench`: femtovg 400 AA paths **0.073 ms/path = 29.1
  ms/frame** (Linux 0.115 / 46.0), batched 3.27 ms/frame (Linux 1.94), fill
  25.0 ms (Linux 13.4), barrier 21.0 ms (Linux 47.6).

**The r10 Linux image is restored and the unit is on it.**  hd3 was backed up
to the host, replaced by the 1917 UFS for the reference boot, then restored
(base `cheip5` image + the saved session-102 file set).  Region 0 and region 1
were never rewritten by the restore and re-read unchanged.

**Bench at the session-103 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #11-winchester SMP`** (pmbootstrap r10, Alpine gcc 15.2), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU); 843 modules |
| region 0 | crc **`0x25A28CD3`** (re-read from `/dev/mmcblk1` read-only: image at raw `0x8100000`, 10 701 612 B = `0xA34B2C`, sha256 `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3`, trailer last-4 `d3 8c a2 25` at raw `0x8B34B28`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (64 MiB @ raw `0x29000000`) |
| hd3 | `cheip5` rootfs restored with the session-102 file set: r10 modules `/lib/modules/7.3.3` (843; backups `/root/modules-7.3.3-{r5,r8,r9}.bak`); shell exp9; `/var/lib/cheip/shell.env` (`91f75079…`); `/usr/bin/cheip-web` (`a5d6753f…`); patched helper (`76d08652…`); `/etc/hosts`/`/etc/apk/repositories`/`/etc/cheip/update.json`; Waydroid init + Lineage 20 images |
| `BOOTCTR_FCTRY` | **`0x30`** read at the close boot (`/init` tops up below `0x1e`; the reference's own startup script topped `0x2F → 0x32` during the oracle boot) |
| `wlan0` | connected to TeleCentro-AW, `192.168.0.232/24` |
| net | **SSH `172.16.42.1`** (`enp8s0f3u1i2` has `172.16.42.2/24`), gadget `1d6b:0104`; no QNX door (Linux) |
| panel / touch | panel connected; `/dev/input/event0` `PlayBook Munin Touch` (irq 118) |
| battery | **Full, 100 %**, 4.055 V at the close read |
| SGX/DRM | `pvrsrvkm` 1.17@4948957 (`SGX revision = 120`); **clock 192 MHz** (`dpll_per_ck` 192, `sgx_clk_mux` 192); `card0`/`renderD128` = **omapdrm**, `card1`/`renderD129` = **pvrsrvkm** |
| memory | `ddrphy_ck` 400 MHz, L3 200; reads ~0.16 GB/s, latency ~197–292 ns, no thread scaling (the reference measures 0.32–0.44 GB/s, ~47 ns) |
| storage | eMMC 8-bit High-Speed 52 MHz: ~30 MB/s sequential read, ~870 random 4K IOPS |
| Waydroid | **Session STOPPED**, Vendor MAINLINE; `/var/lib/cheip/android-soft` present; **no Android app verified** |

**No restore is needed.**  The unit is on the r10 + Skia stack and boots.
Fallbacks: r9 `local/work/build96/imgpmb9/kernel.img` (`0x7D4912E9`) with
`/root/modules-7.3.3-r9.bak`; r8 `imgpmb8` (`0xC124A125`); r5 `imgpmb5`
(`0x8A551A42`); quiet readback `local/work/kernel-readback-quiet.img`
(`0x5BBCD22E`).
The hd3 pre-session backup is `local/work/build103/hd3-root-baseline.tar.gz`
(2 221 278 634 B, sha256 `2a1e4499…`), restored over `rootfs-cheip5.img`.

**Next step (operator direction, session-103 close):** the next session
**implements the hardware buttons** (the `gpio-keys` node for GPIO1_20/21/22 +
the `twl6030-pwrbutton` child), **fixes the SGX clock** (DPLL_PER 768 MHz in a
one-variable boot image), **brings up the sensors** from the captured reference
config/calibration, and **looks into the memory fix** (the Linux memory-path
configuration behind the ~47 vs ~280 ns gap).  Detailed handoff in
`HANDOFF.md`.

## Current state — 2026-12-17 (session 104 close: buttons in the DTS, SGX 307.2 MHz, BMA150 IIO, and the DRAM "latency anomaly" disproved as a QNX `rand()` benchmark artifact)

**The memory "latency anomaly" is a benchmark artifact (session 104).**  QNX's
`stdlib.h` defines `RAND_MAX = 32767`, so `membw.c`'s Fisher-Yates shuffle is
biased for `i > 32767`; on Linux (`RAND_MAX` 2^31-1) it is uniform.  The same
chain builder run on Linux with the QNX-style bias measures **50.8 ns at 4 MiB
and 53.9 ns at 64 MiB** versus **210.7 / 285.5 ns** uniform
(`tools/bench/chasebias.c`) — the reference's 47.2 ns reproduces on Linux
hardware, so session 103's latency conclusion is withdrawn.  EMIF/DDR/L3
register equality still stands.

**Hardware buttons are implemented and verified (session 104).**  `gpio-keys`
on GPIO1_20/21/22 (active-low; `KEY_VOLUMEDOWN`, `KEY_PLAYPAUSE`,
`KEY_VOLUMEUP`) and `ti,twl6030-pwrbutton` under `&twl`.  Operator press tests
captured all four `KEY_*` events.  The mainline TWL6030 power-key polarity was
inverted (the status bit is active-low), leaving `KEY_POWER` stuck down and
making volume-down act as a chord (screenshot); fixed in patch `0003`.

**SGX now runs at 307.2 MHz (session 104).**  A board quirk sets DPLL_PER
768 MHz with M5=16 (DSS 96), M2=8 (func_96m 96) and M7=5 (SGX 307.2); the panel
stayed up.  `pvr-gles-bench` stays noisy (best ~0.092–0.10 ms/path vs 0.115 at
192 MHz); the per-draw wall remains.

**BMA150 is an IIO device now (session 104).**  `CONFIG_BMA180=m`
(`CONFIG_INPUT_BMA150` off) binds at `3-0038`, exposing
`in_accel_{x,y,z}_raw` for Cheip's auto-rotate, with fixed always-on supplies.
HMC5883L carries the reference's `-x,-y,z` mount matrix, MPU3050 identity.

**No media/rootfs change was made beyond the kernel image and modules.**
region 1 is unchanged; hd3 modules are the r13 tree plus r14's
`twl4030-pwrbutton.ko`.

**Bench at the session-104 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #24-winchester SMP`**, clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x655B2CCA`** (r23 image `0xA33BF0` B; media trailer `ca 2c 5b 65`; sha256 `730785cbcdd9af9a446e3f98700597ac9257a70b3d150fdce41b6f62cf7f3606`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (unchanged) |
| hd3 | `cheip5`; modules = r13 tree + r14 `twl4030-pwrbutton.ko`; backup `/root/modules-7.3.3-r12.bak` |
| `BOOTCTR_FCTRY` | **`0x21`** at the last boot (`/init` tops up below `0x1e`) |
| `wlan0` | connected `192.168.0.232/24` |
| net | **SSH `172.16.42.1`**, gadget `1d6b:0104`; ACM `/dev/ttyACM0` |
| panel / touch | panel connected; `PlayBook Munin Touch` = `event0` |
| battery | Full, 100 %, 3.92 V at the close |
| SGX/DRM | `dpll_per_ck` 768, `sgx_clk_mux` **307.2 MHz**; `pvrsrvkm` 1.17@4948957 |
| memory | `ddrphy_ck` 400, L3 200; 4 MiB chase ~201 ns kernel / ~203 ns user (fair shuffle); no thread scaling |
| storage | eMMC 8-bit HS 52 MHz: ~30 MB/s sequential, ~870 random 4K IOPS |
| buttons | `gpio-keys` event1 (`KEY_VOLUMEDOWN/PLAYPAUSE/VOLUMEUP`), `twl4030_pwrbutton` event2 (`KEY_POWER`) |
| sensors | `bma150` IIO (`-45, 1, 233`, scale 0.002452), `mpu3050`, `hmc5883l` (`-x,-y,z`), `cm3217` |

**No restore is needed.**  The unit is on the r23 Linux image and boots.
Fallbacks (gitignored): `local/work/build104/r23/kernel.img` (`0x655B2CCA`,
current), r21 `0x3C311F04`, r20 `0xF0BC74AF`, r19 `0x214AE209`, r18
`0x609A85B8`, r16 `0x90D7E705`, r15 `0x31ED58E4`, r14 `0x3D374560`, r13
`0x6FCB616C`, r12 `0x35930518`, r11 `0xE7BCDFF2`, and `kernel-r10-prev.img`
(`0x25A28CD3`).

**Next step:** see `HANDOFF.md` §3.  The one open memory experiment is the
sequential-read A/B (QNX 0.32–0.44 GB/s vs Linux 0.16 GB/s without PLD, 0.52
with), which needs a reference boot to read PL310 `PREFETCH_CTRL`/`POWER_CTRL`
and Cortex-A9 ACTLR, or one binary run on both OSes.
