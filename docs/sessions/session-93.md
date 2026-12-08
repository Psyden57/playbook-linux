# Session 93 (absolute; Linux-era 87) — the wedge names itself: `EVENT_OBJECT_WAIT` on a fence that is never signalled, not a bridge command returning EAGAIN

> Numbering: absolute `93` (the project's chronological scheme — see
> `NUMBERING.md`); the reports call this **Linux-era 87**
> (`absolute = Linux-era + 6`).  Continues session 92, whose guard removed the
> handle error and left a "busy bridge retry in `PVRSRV_BRIDGE_PACKAGE` with
> EAGAIN" as the next question.

Date: 2026-12-08.  Unit state at the end: **Linux 7.3.3** on hd3, region 0
`0x02C1DDC2` (no flash), `BOOTCTR_FCTRY` **`0x28`**, GPU bound to the closed
`pvrsrvkm`, the **GLES driver patched** (`5727eaa7…`), desktop on the SGX540,
Kumo not running, `wlan0` **DOWN** (DHCP — read it every time).

## Goal of this session

HANDOFF §0d: **name the bridge command that returns EAGAIN.**  Catacomb was
recorded spinning in `ioctl` `0x401c6440` = `DRM_IOWR(DRM_COMMAND_BASE+0,
PVRSRV_BRIDGE_PACKAGE)` returning `0xb` (EAGAIN); the step was to read the
28-byte `PVRSRV_BRIDGE_PACKAGE` at the argument pointer `/proc/PID/syscall`
reports and take its `ui32BridgeID`, then compare with a healthy client.

**That goal was superseded mid-session by the operator.**  The direction is:
**park the Kumo/SGX line and switch the desktop UI from `catacomb` to Cheip OS**
(`cheipstudio-cmyk/cheip-os`).  The last part of this session was spent reading
that project and writing the next session's brief — **report 299**, ROADMAP
**7a-cheip**, DECISIONS **§145**, HANDOFF **§0e**.  The Kumo findings below
remain valid and are recorded for when the line is resumed; they are simply no
longer what the next session does.

**Cheip OS, from its own tree (not recalled):** GPL-3.0, Rust + Slint 1.19,
mainline Linux + Nura/postmarketOS, packaged as `cheip-shell` +
`postmarketos-ui-cheip`, cross-built for `armv7-unknown-linux-musleabihf`.  It
draws through Slint's `i-slint-backend-linuxkms` — **direct DRM/KMS, no
compositor** — with FemtoVG then software fallbacks, which is why it is expected
to avoid the entire Wayland/`wl_drm`/PRIME fault this project has chased since
session 88.  **It is not msm8x26-only** (a first reading of the README is
misleading): `devices/` holds the Galaxy S4 (APQ8064, *plain KMS*, and its own
note says the Lumia MDP backends write registers that SoC lacks), the Yoga Tab 3
(MSM8909 on the stock msm8916 kernel) and the Motorola Backflip (**ARMv6, no
NEON, 256 MB, no KMS, no GPU** — and the shell runs).

## Confirmed (measured, read in a file, or seen on the bench)

* **The inherited stack was the session-92 state.**  The four HANDOFF §0d
  identities all matched at session start and at the close: driver `pvrsrvkm`;
  module `1b561565…`; `libgbm.so.1.0.0` `3b95d1b8…`;
  `libGLESv2_PVR_MESA.so.1.17.4948957` **`5727eaa7…`** (the guard).
* **The bridge ioctl request is one command; the specific command is in the
  package.**  `sPVRDrmIoctls[]` registers `PVRSRVBridgeDispatchKM` at
  `DRM_IOCTL_PVR_SRVKM = DRM_IOWR(DRM_COMMAND_BASE + 0, PVRSRV_BRIDGE_PACKAGE)`
  (`pvr_drm.c:518`, `pvr_drm.h:157`), and the UM writes
  `PVRSRV_IOWR(index) = _IOWR('g', index, 28)` into `ui32BridgeID`; the KM takes
  `_IOC_NR` (`PVRSRV_GET_BRIDGE_ID(X) == _IOC_NR(X)`,
  `bridged_pvr_bridge.h:53`).  So the ioctl number names no command — the
  package at offset 0 does.  **The encode is `_IOW` on the unit
  (`0x401c6440`), not `_IOWR` as the KM header spells it** — measured with an
  `LD_PRELOAD` logger on a real client; both are the same `nr = 0x40`, `size 28`
  command.
* **The bridge ioctl cannot return a positive `0xb`.**  `BridgedDispatchKM`
  (`bridged_pvr_bridge.c:4907`) stores the handler's result in the OUT struct's
  `eError` and then sets `err = 0` (line **5050**) before `return err`; a
  **negative** value is returned only for a pre-dispatch rejection (bad pointer,
  bad services handle, init not done).  A **positive** value is impossible.
  Measured on a healthy GL client: **1081 bridge ioctls, every one `ret=0`**,
  and `eError = 0` in all of them.
* **`-EAGAIN` exists in exactly one place in the whole pvrsgx KM:**
  `PVRMMap`, `mmap.c:1156` — the `.mmap` file operation, not the ioctl.
* **`0xb` is not the enum's "retry".**  `PVRSRV_ERROR` (`include4/servicesext.h`,
  counted from 0): 3 `INVALID_PARAMS`, 9 `TIMEOUT`, **11
  `INVALID_SWAPINTERVAL`**, 16 `CMD_TOO_BIG`, 17 `DEVICE_REGISTER_FAILED`,
  **24 `RETRY`**, 149 `HANDLE_INDEX_OUT_OF_RANGE`, 150 `HANDLE_NOT_ALLOCATED`,
  151 `HANDLE_TYPE_MISMATCH`.  There is no `EAGAIN` ordinal.
* **`/proc/PID/syscall` cannot show a return code.**  This kernel's
  `proc_pid_syscall` (`fs/proc/base.c:673`) prints `nr sp ip` and the arguments
  only.  The session-92 capture's "return 0xb" was therefore not read from that
  file.
* **The wedge reproduced, in its BLOCKED form.**  Kumo launched against the host
  page (169.254.0.2:8000, fetched: host httpd `GET /` 304 at 02:06:09), then:
  `catacomb` **blocked** in `LinuxEventObjectWait` (`state=S`, `wchan` a
  pathname, **0** CPU ticks over 3 s and again over 4 s); all six
  kumo/WPE processes frozen (`poll_schedule_timeout`, ticks identical across a
  sample); `PVR_K:(Error)` **0**, `HWRecoveryResetSGX` **0**, DSI errors **0**;
  every client's DRM handle still held (18 rows in `dri/1/clients`) — a stalled
  fence, not a leak.  **This is the pre-guard blocked-fence form, not the
  session-92 spin** (`wchan` 0, 39 % of a core).  `reboot -f` cleared it.
* **THE ANSWER: the command it is blocked in is `PVRSRV_BRIDGE_EVENT_OBJECT_WAIT`
  (index 73).**  Decoded from the in-flight `PVRSRV_BRIDGE_PACKAGE`
  (`ui32BridgeID = 0xc01c6749`), stable over eight reads; `hParamIn` 4 bytes
  (`hOSEventKM`), `hParamOut` 8 bytes (`PVRSRV_BRIDGE_RETURN`), and the OUT
  `eError` = **9 (`PVRSRV_ERROR_TIMEOUT`)** from the previous completed wait.
  The handler `PVRSRVEventObjectWaitBW` (`bridged_pvr_bridge.c:3822`) calls
  `OSEventObjectWaitKM` → `LinuxEventObjectWait(handle, EVENT_OBJECT_TIMEOUT_MS)`
  (`osfunc.c:3212`; timeout 100 ms or 2000 ms, `osfunc.c:138/140`), which wakes
  on an event-object timestamp change and returns `TIMEOUT` when the timestamp
  never advances (`event.c:379`).  So the compositor is **retrying a wait on a
  GPU fence that is never signalled** — the fence its next kick was to advance.
  Capture: `docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt`.
* **The kick that precedes the block.**  The live probe caught `SGX_DOKICK`
  (id 90) `eError=0(OK)` twice, then `eError=6(INVALID_DEVICE)` twice, then no
  further kick and the block.  **A mid-flight `eError` read is not
  authoritative** (the handler may not have written OUT yet), so "the kick was
  refused" is **not proven**; what is proven is that after those kicks catacomb
  issued no further kick and blocked.
* **THE INSTRUMENTED RESULT (a further boot, post-return logger in the
  compositor).**  Started `catacomb` through a reversible wrapper that preloads
  `pvrbridgelog-file.so`, which reads each call's OUT **after** `ioctl()`
  returns.  Two identically-armed boots produced two different states:
  - **blocked fence:** `state=S`, **0** CPU over 4 s, **IRQ 147 0/s**; the wait
    returned `eError=0` 1385 times and **`eError=9 (TIMEOUT)` 1255 times**; the
    last `SGX_DOKICK` was 166 s earlier and **no new kick was issued**; 1509
    timed-out waits since it; web processes frozen, `epitaph` at `render=2`.
  - **interrupt storm:** `state=R`, **~49 %** of a core, **IRQ 147
    13 000–26 000/s**; `EVENT_OBJECT_WAIT` returned `eError=0` **every** time
    (the MISR signals the global event object on every interrupt, so the wait
    never blocks); 100 797 waits after the last kick.  Trap-423/424 class, in
    the *sustained* form — the kernel did **not** disable IRQ 147.
  **In both, `SGX_DOKICK` was never refused** — every kick `eError=0 (OK)`.  So
  the earlier `INVALID_DEVICE=6` on a kick was a mid-flight read and is
  **withdrawn**: the fence is not advanced by a kick that **succeeded**.
* **The A/B for the storm (same boot as the blocked form).**  Idle (no Kumo):
  IRQ 147 **13/s**, catacomb ~0 % CPU.  After Kumo in the storm boot: 13k–26k/s,
  49 % CPU.  After Kumo in the blocked boot: 0/s, 0 % CPU.  So the storm is
  **intermittent**, not a consequence of the wedge path — do not generalise
  either form from one run.
* **A controllable healthy arm now exists.**  `tools/bench/gpu/pvrclear.c` (a
  surfaceless-EGL GL client, `RESULT: PASS` on the installed stack) made **1081**
  bridge calls under the logger (2162 log lines; each call prints two), all
  `ret=0`.
* **The deployed libdbm is the PATCHED build, and the retired `LD_PRELOAD` shim
  is not a regression (found while inspecting the environment).**  The live
  `catacomb` maps **no** `dbmfix.so` and tinydm launched plain `Exec: catacomb`
  from `/usr/share/wayland-sessions/catacomb.desktop` (rewritten 2026-11-29
  01:35, before this session) — which *looks* like the pitch fix being off
  (every buffer 8×, report 271).  It is not: `libdbm.so.1.17.4948957` is
  **`fb3b3350…` (17 980 B)**, the **patched** library, with the vendor stock as
  `.stock` (`9a496937…`, 15 040 B); the deployed A/B tool
  `/tmp/dbmtest/dbmcheck` reports **every allocation 1.00×** (2 457 600 B →
  2 457 600 B `[OK]`).  The fix is in the library now, unconditionally, and the
  shim is retired by design (`docs/history/STATE-HISTORY.md`, session 285,
  operator-approved).  **This corrects HANDOFF §4 and §1, which called
  `fb3b3350…` "stock, fixes not deployed"** — fixed in this session.

## Inferred (reasoning from evidence, not directly measured)

* **The `0xb`/EAGAIN in the session-92 record is not a bridge return and does
  not reproduce.**  Strength: strong.  The ioctl cannot return it (source), a
  healthy client never does (measured), and the blocked form this boot does not.
  It is most likely an `errno`/tooling artefact of the session-92 capture.
* **The "busy retry with EAGAIN" and this "blocked fence" are the same fault at
  two different waits** — a fence that is never signalled, once with the
  compositor spinning (a spin-wait path) and once sleeping in the event object.
  Strength: moderate.  Both leave `PVR_K:(Error)` 0 and both end in `reboot -f`.
* **`SGXScheduleCCBCommandKM` is the plausible upstream cause** of "the kick did
  not advance the fence": it can return `PVRSRV_ERROR_RETRY` (24)
  (`sgxutils.c:662`, and `PVRSRVPowerLock` returns RETRY when the system power
  state is `>= D2`, `power.c:204`), which `SGXDoKickBW` copies into `eError`.
  Strength: moderate, not measured — the next instrument must read the kick's
  OUT after the call returns.

## Dead ends and wrong assumptions (valuable — do not skip)

* **"A bridge command returns EAGAIN and that is the thing to name."**  The
  premise is wrong on the KM source: a completed dispatch returns 0, the failure
  is `eError`, and no bridge handler returns EAGAIN.  The measurable question is
  "which command is the thread inside, and what is its `eError`" — that is what
  the tools now answer.
* **"`0xb` is the enum's RETRY = 24."**  No — 11 and 24 are different ordinals
  and 11 is `INVALID_SWAPINTERVAL`.  Reading a small hex/errno by eye is trap 473
  again; the enum was counted from the header.
* **"`DRM_IOWR`."**  The KM header spells it `_IOWR`, but the unit's UM encodes
  `_IOW` (`0x401c6440`).  Both have `nr = 0x40` and `size = 28`, so the probe
  accepts either; a match on the full 32-bit word would have missed the live
  call.
* **"The session-92 spin reproduces."**  It did not on this boot — the wedge was
  the blocked form.  The two forms are real and alternate; a single run does not
  pick one (trap 473's one-shot rule).
* **"The `eError` on an in-flight package is the result."**  No — it is the
  previous completed call's OUT.  The in-flight read names the **command**; only
  a post-return read names the **result**.
* **"A full mock of the id table from the `#define` chain."**  Rejected during
  the build: `pvr_bridge.h`/`sgx_bridge.h` carry `#if` ABI forks and
  `TRANSFER_QUEUE`/`SGX_FEATURE_2D_HARDWARE`/`PDUMP` gates, so the table must
  come from the module's own `gcc -E -dM` (trap 452).  The first drafts read the
  chain by eye and were wrong (`SGX_DOKICK` would have been mis-numbered).
* **"The pitch fix has been reverted, so every buffer is 8× and Kumo wedges from
  TILER pressure."**  My own first reading, and it was wrong.  The evidence
  looked strong — no process maps `dbmfix.so`, `catacomb.desktop` says plain
  `Exec=catacomb`, and `.dbmfix-bak` shows it once said otherwise.  But the
  `LD_PRELOAD` shim was **retired on purpose** when the fix moved into `libdbm`
  at source (session 285, operator-approved); the installed library is the
  patched `fb3b3350…` (17 980 B) and `/tmp/dbmtest/dbmcheck` measures **1.00×**
  on every allocation.  What was actually wrong was the **docs**, which called
  `fb3b3350…` "stock, fixes not deployed" (trap 479's last sub-point).  The tell
  I should have reached for first: a deployed A/B tool that reads the kernel's
  own GEM size settles it in one command, where file mtimes and an absence of
  preloads do not.

## Unknown / open questions

* **Did catacomb's kick get refused, and with what code?**  *Settle with:* an
  `LD_PRELOAD` `ioctl` logger in the client (it reads OUT after the call), or a
  `SGXDoKickBW` `PVR_DPF` gated on the compositor's pid.  A boot-time preload is
  needed — it cannot be injected into a running `catacomb`.
* **Which event object is stuck, and which producer must signal it.**  *Settle
  with:* a PID-gated `PVR_DPF` in `LinuxEventObjectWait` printing `(handle,
  timestamp, timeout)`; the same object timing out forever names the fence, and
  then the kick that owns it.
* **Whether the spin and the blocked fence are one fault or two.**  *Settle
  with:* a run that captures both forms plus the pre-block kicks.
* **Whether the guard alone is enough once the fence is fixed, or the consumer
  (`SGXKickTA`) also needs clamping** (carried from session 92) — reachable only
  behind this fault.

## Superseded / uncertain

* **"The wedge is a busy retry in `PVRSRV_BRIDGE_PACKAGE` with EAGAIN, and the
  next step is to name that command"** (HANDOFF-92 §0d, STATE, ROADMAP).  The
  command is now named — `EVENT_OBJECT_WAIT`, `eError = TIMEOUT` — and the EAGAIN
  is not a bridge return.  Current: this note and the capture.
* **"The wedge victim and form vary"** (STATE) still holds: this run was the
  blocked form; session 92's was the spin.  Do not assume either from a single
  run.
* **"The browser is the last open item, so the GPU line continues."**  Superseded
  by the operator's mid-session direction: **the Kumo/SGX line is parked and the
  desktop UI moves to Cheip OS** (report 299, DECISIONS §145, ROADMAP 7a-cheip).
  The GPU work above is correct and kept for when the line resumes; it is not
  the next session's job.
* **"Cheip OS is an msm8x26 project."**  My own first reading of its README, and
  wrong: `devices/` holds an APQ8064 Galaxy S4, an MSM8909 Yoga Tab 3 and an
  **ARMv6** Motorola Backflip with **no KMS and no GPU** at all.  Its shell has
  no device checks by rule.

## Artefacts produced

* **`tools/bench/gpu/pvr-bridge-probe.py`** — decodes the in-flight
  `PVRSRV_BRIDGE_PACKAGE` for a pid (or `--all`), names the index via `--ids`,
  prints the OUT `eError`.
* **`tools/bench/gpu/pvr-bridge-ids.sh` + `pvr-bridge-ids-eval.py`** — the
  index → name table from the module's own preprocessor (`gcc -E -dM` with the
  shipped `-D/-I`), so the `#if` gates are the build's, not read by eye.
* **`tools/bench/gpu/pvrbridgelog.c`** — `LD_PRELOAD` `ioctl` logger that
  prints the request, the package id, the ioctl **return** and the post-call
  `eError` (the control arm).
* **`tools/bench/gpu/pvrclear.c`** — a controllable surfaceless-EGL GL client
  (the healthy arm), `RESULT: PASS`.
* **`docs/captures/kumo-wedge-eventobjectwait-2026-12-08.txt`** — the wedge
  capture: the ids, the decode, the event-object code path, and what it rules
  out.
* **`tools/bench/gpu/README.md`** — a session-93 section for the four tools and
  the bridge-return correction.
* **No device-side file changed**: no flash, no module change, no RPMB/NVRAM/MCT
  write.  **Four `reboot -f`** — one clean boot for the first wedge capture, the
  instrumented boot, the A/B boot and the closing boot; `BOOTCTR_FCTRY`
  `0x2c → 0x28`.  (Two early `reboot -f` attempts did **not** take — `uptime`
  kept climbing — because a backgrounded `reboot` inside an ssh command can die
  with the session; the working form is `nohup sh -c "sleep 2; reboot -f"` and
  must be confirmed by a fresh uptime.)

## Artefacts produced (route change, after the operator's direction)

* **`docs/reports/299-cheip-os-ui-route-2026-12-08.md`** — the next session's
  brief: what Cheip OS is (read from its tree), its four device ports and what
  they prove, why the linuxkms path avoids the whole Wayland fault, the honest
  risks and the ordered plan.
* **`docs/project/DECISIONS.md` §145** — the UI switch, and why it is not a
  reversal of §140.
* **`docs/project/ROADMAP.md` 7a-cheip** — the open item and its close test.
* **`docs/project/HANDOFF.md` §0e** and the rewritten §6 kickoff prompt.
* **`docs/project/STATE.md`** — the park, at the top.
* **No bench time and nothing written to the unit for any of this**: it is host
  research only.

## Bench at the close (read on the unit, fresh boot)

| item | value |
|---|---|
| OS | Linux `7.3.3 #5 SMP` `armv7l`, `Nura edge`; uptime 122 s at the read |
| region 0 / 1 / hd3 | **not re-read this session** — no flash and no media write; `0x02C1DDC2` / `20a5edd3…` / `5d3eac8f…` stand as session-92 read them |
| `BOOTCTR_FCTRY` | **`0x28`** (`pbrpmb: topup: 0x28 >= threshold 0x1e, no write`) |
| GPU | `56000000.gpu` → `pvrsrvkm`; `card1`/`renderD129`, `card0`/`renderD128`; 0 `PVR_K:(Error)` |
| module | `1b561565…`; `libgbm` `3b95d1b8…`; `libGLESv2_PVR_MESA` **`5727eaa7…`** (guarded) |
| desktop | SGX540; `catacomb` 1562 in `do_epoll_wait`, `tabula`, `epitaph`, `elogind` present |
| net | `usb0` `169.254.0.1/16` UP; dropbear up; **`wlan0` DOWN** this boot — read it every time |
| panel / battery | `bl_power` 0; `Full`, 100 %, **4.151 V** |
