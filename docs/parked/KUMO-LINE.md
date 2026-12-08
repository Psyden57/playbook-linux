# PARKED — the Kumo / WebKit line and the open `powervr_sgx` stack (moved out of HANDOFF, session 94 close)

Archived from `docs/project/HANDOFF.md` §0b and §0d at the session-94 close, at
the operator's direction, so the next session's brief opens on live work instead
of parked history.  **Nothing here is current work.**  Both lines are PARKED
(DECISIONS §140 and §145) and neither is session 95's job.

Kept in `docs/` rather than `local/` on purpose: `local/` is gitignored and does
not survive a fresh clone, and the open-stack history this points at is already
archived there (`local/open_powervr_sgx/`, reports 276–297, sessions 73–88).
This file is the durable pointer to it.

**References that still say "HANDOFF §0b" or "HANDOFF §0d" resolve here.**

---

## 0b. What the open stack established — do NOT re-derive, and do not restart it casually

The whole account is in `local/open_powervr_sgx/` (reports 276–297, sessions
73–88, `canonical/DECISIONS-107-139.md`).  The four facts that matter:

1. **The VDM never leaves the control stream in a stalling frame** —
   `VDM_WAIT_FOR_KICK` (0x0348) b0 = 0 through the full 2 s, two clean boots; 1
   at idle and 1 throughout under `SGXGEN_NO_STATE`.
2. **`MTE_EMIT` b17 is what holds it there.**  Clearing it wakes the TE; clearing
   `SD` or setting `USEPIPE_ALL` does not.  The state-copy USSE task never emits.
3. **The client is proven** against the DDK's own 540 capture — so the wall is
   µkernel-side, not the stream.
4. **Nine axes closed**, ending with the launch-stub/dispatcher rewrite (three
   stages, three negatives) and the vendor-µkernel control (a launch-contract
   project — reports 296/297).

**To restart it** you would build the PDS dispatch layer: `DOUTD`/`DOUTA` in the
assembler, a real PDS program region, a routed entry offset, and the
vendor-contract secondary-attribute DMA whose numbers are derived in
`canonical/DECISIONS-107-139.md` (32 words = one chunk; `DOUTD` control
`0x01E0001F`, sideband `0x01800800`).  Multi-session, no frame guarantee.  **Do
not drift into this; it is a decision.**

---

## 0d. THE PARKED KUMO LINE — the wedge is named: `EVENT_OBJECT_WAIT` (id 73), with the kick NEVER refused

**PARKED — this is the record, not a task** (§0e of the old handoff is the
session-94 history).  The buffer gate is passed, the source-sync guard is
installed, and the remaining wedge is named.  Do not redo the Mesa/libdbm work,
the unpark, or the guard patch.  Verify in four commands — **and note the module
line: a reader after session 94 will see `56eac1ba…` (vendor stock), NOT the
`1b561565…` below, because session 94 swapped it for the glyph test; restore
`…ko.keep-s94-gem` before any Kumo work**:

```sh
readlink /sys/bus/platform/devices/56000000.gpu/driver   # .../drivers/pvrsrvkm
md5sum /lib/modules/7.3.3/kernel/drivers/gpu/drm/pvrsgx/1.17.4948957/\
eurasia_km/pvrsrvkm_omap4_sgx540_120.ko                   # 1b561565… (GEM build)
md5sum /usr/lib/libgbm.so.1.0.0                           # 3b95d1b8… (patched)
md5sum /usr/lib/libGLESv2_PVR_MESA.so.1.17.4948957        # 5727eaa7… (GUARDED)
```

**The path in one line.**  Session 91: the web process kicks with
`ui32NumSrcSyncs = 1` and `ahSrcKernelSyncInfo[0] = 0` → `e=149`.  Session 92:
read the source, patched the **unvalidated sync-info handle** in the DDK
userspace (the guard), deployed it, and **the handle error is gone**.  Session
93: named the remaining fault.

**What session 93 established (capture
`kumo-wedge-eventobjectwait-2026-12-08.txt`, and its two addenda):**

1. **The command is `PVRSRV_BRIDGE_EVENT_OBJECT_WAIT` (index 73).**  The
   compositor stops there and the desktop/page freeze; 0 `PVR_K:(Error)`, 0
   `HWRecoveryResetSGX`, 0 DSI errors, every DRM handle still held.
2. **The `SGX_DOKICK` (90) is NEVER refused.**  A boot-time post-return logger
   in `catacomb` (the live probe reads mid-flight, i.e. the previous call's OUT —
   trap 479) recorded **every kick with `eError=0 (OK)`** on every instrumented
   run.  The wait itself returns both `eError=0 (OK)` and
   **`eError=9 (PVRSRV_ERROR_TIMEOUT)`**; the timeouts are the fence never
   advancing, measured directly.  (The earlier `INVALID_DEVICE=6` reading on a
   kick was a mid-flight artifact and is **withdrawn**.)
3. **The wedge has THREE states, and identically-armed boots produce different
   ones.**  Tell them apart by CPU ticks and `grep 147 /proc/interrupts`, **not**
   `wchan` (the blocked and storm forms both report `LinuxEventObjectWait`):
   * healthy (no Kumo) — idle-blocked, IRQ 147 ~13/s;
   * **blocked fence** — `state=S`, 0 % CPU, **IRQ 147 0/s**, waits return
     `TIMEOUT`, last kick ~150 s earlier, no new kick;
   * **interrupt storm** — `state=R`, ~49 % CPU, **IRQ 147 13 000–26 000/s**,
     waits return `OK` instantly (the MISR signals the global event object on
     every interrupt, so the wait never blocks).  Trap-423/424 class in the
     *sustained* form — the kernel did **not** disable IRQ 147 here.
4. **The `0xb`/EAGAIN is NOT a bridge return.**  `BridgedDispatchKM` forces
   `err = 0` for a completed dispatch and puts the failure in the OUT `eError`;
   every instrumented call returned `ret=0`.  `-EAGAIN` occurs in exactly one
   place in the KM — `PVRMMap` (`mmap.c:1156`), the `.mmap` fop.
   `/proc/PID/syscall` prints arguments only (`fs/proc/base.c:673`).  Enum 11 is
   `INVALID_SWAPINTERVAL`, not RETRY (24).

**THE PARKED NEXT STEP (when the line resumes) — ONE boot: instrument the
*target* of a successful kick.**  The kick returns OK but the fence the
compositor waits on is not advanced, so the fault is on the **consume/target**
side, not a rejected submit.  First `grep 147 /proc/interrupts` to know which
state you inherited, then add a
**pid-gated `PVR_DPF` in `SGXDoKickBW`** printing `hDevCookie` and the
`sCCBKick` target handles, paired with a `PVR_DPF` in `LinuxEventObjectWait`
printing `(handle, timestamp, timeout)` to show that same object never
advancing.  Gate both (trap 476).  `SGXScheduleCCBCommandKM`
(`sgxutils.c:662`) can still return `PVRSRV_ERROR_RETRY` (24) internally —
worth logging even though the bridge-level `eError` is 0.

**Two things NOT to do.**  Do not re-run the WPE `WPE_*` permutations (report 275
§1.2–§1.4).  Do not spend a run on `WPE_DRM_DEVICE=/dev/dri/card1` — the web
process selects the main device's *render* node, and `card1`/`renderD129` are the
same device.

**Tools built in session 93** (all in `tools/bench/gpu/`, results in that
directory's `README.md`): `pvr-bridge-probe.py` (decode the in-flight
`PVRSRV_BRIDGE_PACKAGE` for a pid), `pvr-bridge-ids.sh` +
`pvr-bridge-ids-eval.py` (id → name from the module's own preprocessor),
`pvrbridgelog.c` (post-return `ioctl` logger), `pvrclear.c` (a controllable
healthy GL client, `RESULT: PASS`).

**Telling the three states apart** (all end in `reboot -f`, all 0 `PVR_K`/DSI):
**not by `wchan`** — the blocked and the storm form both report
`LinuxEventObjectWait`, and `wchan` reads `0` only in a *fourth*, unrecorded
case.  Use the thread's state and **`grep 147 /proc/interrupts`**: `state=S`,
0 CPU, IRQ 0/s is the blocked fence; `state=R`, ~49 % of a core, IRQ
13 000–26 000/s is the storm.  `/proc/PID/syscall` shows *which* syscall (54 =
ioctl) but **never a return code**.

**Instrument hygiene, learned the hard way (trap 476).**  The `handle.c`
instrument printed on the hottest path in the driver with `ignore_loglevel` on
the cmdline, and one boot took minutes to answer SSH with a black panel.  Gate
such prints on a PID or a counter — an unconditional `PVR_DPF` there is not safe
to boot with.

**Reboot reliability (new, trap 479).**  A `reboot -f` backgrounded inside an
ssh command can die with the session and **silently not reboot**.  Use
`nohup sh -c "sleep 2; reboot -f"` and **confirm a fresh `uptime`**; the spent
`BOOTCTR_FCTRY` unit is the cross-check.

**NEVER CLOSE OR KILL KUMO** (trap 472): a swipe-away wedged the GPU in a
non-converging `HWRecoveryResetSGX` loop (`SGXInitialise` fails 24, and the
omap4 build has no recovery limit, so there is no panic escape); only
`reboot -f` clears it.
