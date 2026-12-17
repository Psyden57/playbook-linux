# `CM_SGX_SGX_CLKCTRL`: `0x01000002` (old capture) vs `0x01070000` (live, session 103)

**Status: open.**

## The conflicting claims

* **Old captures (reports 185 §1, 118 §7.2, 223 §3; quoted in report 300 §1 and
  DECISIONS §157):** `CM_SGX_SGX_CLKCTRL = 0x01000002` — bit 24 = 1 (the
  `dpll_per_m7x2` mux) and MODULEMODE bits [1:0] = 2, IDLEST bits [17:16] = 0
  (i.e. the SGX module enabled and functional).
* **Session 103, live on the 1917 reference TabletOS:**
  `memdump3 4A009220 4` reads `0x01070000` (bit 24 = 1; MODULEMODE = 0;
  IDLEST = 3 with bit 18 set), repeated 8 times while a GLES workload rendered
  back-to-back, and once with the UI idle.  It never read `0x01000002`.
  (`docs/captures/playbook-live-2026-12-16-qnx-clocks-and-memory.txt`.)

## What each has going for it

* The old value comes from earlier live oracle sessions (reports 118/185/223),
  so it was presumably read the same way (`memdump3`), but the report text does
  not record the exact moment or what was running.
* The new value is a direct, repeated read this session, with the mux bit and
  the DPLL_PER/M7 dividers independently confirmed (`0x2801`, `0x25` → 307.2
  MHz), and a `PowerVR SGX 540` GLES context proven live on the same boot
  (`GL_RENDERER` from the navigator and from our own EGL test).

## What is uncertain

* Whether MODULEMODE = 0 / IDLEST = 3 really means the SGX is powered off, or
  whether the PlayBook's SGX driver controls its clock/power through another
  register or a secure-monitor path, leaving this one at a stale value.
* Whether the old capture was taken in a different state (e.g., during a
  GLES app, a different OS build, or after a bootloader-programmed state that
  the running QNX later changed).

## What would settle it

Read the register at the same moment as a known-active SGX draw with the
driver instrumented, or find the SGX driver's clock/power calls (the QNX
`pvrsrv.so`/`pvrsrvinit.so` in `/base/usr/lib/graphics/omap4430/`), and read
the SGX power domain status through the PRCM.  The DPLL/dividers are not in
dispute either way.
