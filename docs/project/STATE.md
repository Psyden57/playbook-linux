# Current state

## Current state — 2026-11-29 (session 88)

**Bench at the session-88 close (measured).**  Linux **7.3.3** (`Linux 7.3.3
armv7l`, `PRETTY_NAME="Nura edge"`) on hd3, root `/dev/loop0 on / type ext4
(rw,relatime,nobarrier)`, uptime 21.9 h.  Region 0 **`0x02C1DDC2`** — no flash,
and **recomputed this session** from `boot/chainloader/kernel.img` (10 450 520 B,
sha256 `70474c01…`, magic `0xD7C82D1F`; `zlib.crc32(img[:-4])` = `0x02C1DDC2` =
the file's own `end-4` field).  Region 1 `20a5edd3…`.  hd3 = the session-71
rebake `5d3eac8f…`.  Firmware **`kick18ccb`** (`d4087521…`), module
**`a0a2ad3f…`**, GPU bound to `56000000.gpu`, `resets 0`, `BIF_FAULT 0`.
`usb0` `169.254.0.1/16` UP; **`wlan0` UP on `192.168.0.232/24`** (DHCP — it
changed twice this session, so read it); dropbear running (2); `catacomb`
running; panel `bl_power` 0, `card0-LVDS-1` `connected`; battery `Full` 100 %,
4.152 V.  **`BOOTCTR_FCTRY` was NOT re-read this session**: the boot's `pbrpmb`
line had scrolled out of dmesg (21.9 h uptime, ring wrapped), so the last
measurement remains session 87's **`0x1f`** — read it fresh next session.  **No
restore required** — the unit is as session 87 left it; **no** firmware, module,
flash, media or RPMB write this session.  Device-side files deployed: **none**.

**THE OPEN `powervr_sgx` STACK IS PARKED AND ARCHIVED; THE CLOSED STACK IS THE
ACTIVE GRAPHICS ROUTE AGAIN (DECISIONS §140, operator).**  Sessions 72/73–88 were
spent on the open port and it did not produce a frame; its remaining path is a
launch-contract project with no guarantee, while the closed stack renders today.

* **What moved:** sessions 73–88, reports **276–297**, the 15 `sgx540-*`
  captures, the 5 `sgx540-*` contradiction files, and the two SGX540 reference
  factsheets → `local/open_powervr_sgx/` (gitignored, with its own README and the
  removed canonical sections in `canonical/`).  **~1 MB of prose left the
  tracked tree**: KNOWN-ISSUES 6478 → 5173 lines, DECISIONS 5636 → 4620,
  ROADMAP 1184 → 309, HANDOFF 613 → 457.
* **Every removed section keeps its NUMBER and title** as a two-line stub
  pointing at the archive, so `trap 447` or `§132` in an old note still resolves.
  **Kept in full** because they are not open-stack findings: §107 (the browser's
  GBM gap), §119 (measure the renderer, never `map_files`), §135, §134, §136,
  §113, §116, §114, §126, and traps 449/450/452/453/456/458/459/460.
* **The code stays tracked** (`rootfs/powervr-sgx/`, `tools/bench/gpu/`, the
  vendored DDK), so the work is reproducible if resumed.
* **Why it was parked, in four facts** (all closed by measurement): the VDM never
  leaves the control stream in a stalling frame (`VDM_WAIT_FOR_KICK` b0 = 0
  throughout); **`MTE_EMIT` b17 holds it there**; the client is proven against
  the DDK's own 540 capture, so the wall is µkernel-side; and nine explanation
  axes were closed, ending with the launch-stub rewrite (three stages, three
  negatives).  Session 88 showed the vendor-µkernel control is also a project:
  our loader rejects the image's patch form **and** our launch has no PDS-input
  routing (`DOUTD`/`DOUTA`) to feed it — **both designs need a PDS-level dispatch
  layer this port does not have** (reports 296/297).

**WHAT IS ACTIVE NOW — the closed stack, and the browser as the first
measurement.**  `pvrsrvkm_omap4_sgx540_120` binds and catacomb composites on the
SGX (sessions 55/56, validated on the panel); the closed userspace is installed
on the root.  **It is parked by ONE thing: `/etc/modprobe.d/powervr-open.conf`'s
`install pvrsrvkm_omap4_sgx540_120 /bin/false`.**  `/etc/modules` already
requests the module and `modprobe -n -v` prints exactly that override.  **No
flash is needed** — verified by taking the module's modversions against a module
that loads today: `module_layout` is identical (`0x4b198d2a`) and **77/77**
shared versioned symbols agree, so the installed closed module is ABI-identical
to the running kernel.  `CONFIG_SGX` is **not** a built-in core the module links
against; it is only the Makefile switch that *builds* `pvrsrvkm_*.ko`
(`always-y += pvr`), so a kernel without it runs the module fine.  **Unparking =
delete that one file and reboot**; rollback is rewriting it.  **Both outcomes pay:** renders → desktop and
browser path live, the µkernel project optional; fails → the vendor route closes
with data instead of assumption.

* **The browser is the real gap, and it is not the render wall.**  Report 275
  proved WPE's blocker is `gbm_bo_get_fd_for_plane()` returning −1 — a
  **userspace GBM capability**.  The closed stack's own tree exports PRIME
  handles, which is why the desktop works there; upstream Mesa has no pvr GBM
  backend and pvrports' source is not held.  **netsurf is explicitly not a
  substitute** (operator: modern pages do not load) — the requirement is
  WebKit/Kumo.
