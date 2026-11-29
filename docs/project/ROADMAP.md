# Roadmap

Open work only; closed and parked item history is archived in
[`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md).  Each open
item states the evidence that would close it.  Completed *steps* are kept inline
only where an open item's sequence needs them (item 7a), marked "Done (session N)".

Current focus: **item 7a — put the UI on the GPU.  DONE (sessions 68–70).**
The clients run on the SGX and the desktop is responsive; the buffer waste that
made it fragile is fixed.  Three defects were root-caused and fixed: the
compositor bound imported dma-bufs as incomplete GLES2 NPOT textures (catacomb
`smithay-eglimage-clamp.patch`, r10003); the panel client hard-coded GL
attribute/uniform indexes the PowerVR linker assigns differently (epitaph
`bind-attribs.patch`, r10008); and **the vendor allocator asked omapdrm for a
1-pixel-wide buffer**, so omapdrm's 8-byte pitch alignment inflated every
allocation 8× (report 271, deployed as an `LD_PRELOAD` shim — idle desktop
59.4 → 9.5 MiB pinned, every GEM object 1.00×, trap 349 gone).
**The durability rebake is built, flashed and validated (session 71):**
`local/work/nura/images/blackberry-playbook-root-gpu-20261125.img` (sha256
`5d3eac8f…`) applies catacomb r10003, epitaph r10008, the inittab affinity line,
the pitch shim, **the live ARMv7 module tree** (the base carried ARMv6 — trap
356) and **the permissions set** (trap 358), leaving the hand-tuned
`/etc/catacomb/initrc` alone (trap 357).  The first GPU-only rebake is
`…-preperm.img` (`9b656d36…`).  `tools/rebake-hd3.sh`/`tools/rebake_hd3.py`
reproduce it, as root (loop mount) or a normal user (debugfs).
**The browser stack is built and installed on the live root (session 71):**
WPE WebKit 2.54.3 from the fork (official WPE tarball + six patches) and Kumo
1.10.0 (reports 273/274).  Next: the **Kumo GUI experiment on the panel** (RSS,
first render, touch zoom, touch context menu), then include both packages in the
next hd3 rebake.  After that: a heavy-redraw measurement, trap 350 (cosmetic
glitches), and packaging the shim as a `pvr-dbmfix` APK.
The SGX540 works (kernel driver + pvrports userspace; EGL/GLES 2.0 on
`PowerVR SGX 540`), catacomb serves a **PRIME-only `wl_drm`**, and the clients
run on the SGX.  The two presentation defects are fixed and installed on the
live root: the imported dma-buf is bound with `CLAMP_TO_EDGE`
(`rootfs/catacomb/smithay-eglimage-clamp.patch`, catacomb `1.5.0-r10003`,
trap 347, report 269 §4g) and epitaph binds its GL locations explicitly
(`rootfs/epitaph/bind-attribs.patch`, r10008, trap 348, report 269 §4h).
**Long-term route:** keep the fully open `powervr_sgx` stack in view.  The unit runs
**dual-core ARMv7 at 1008 MHz** with `cpufreq-dt` bound (OPPs 300/600/800/1008
MHz; the only gap is the unattached CPU supply), on region 0 `0x3547D613`; hd3
holds the Nura root, **writable, grown to 62.5 G**, with **SSH working**
(`PB_LINK=usb tools/pbssh.sh`).  Session 67 fixed the **MUSB mailbox fault** (a
freed TWL6030 `phy_companion` — report 265) and found that the **second core
was taking no userspace work** (PID 1 affinity-masked to CPU0 — report 266).
Closed by earlier sessions: the eMMC cache-flush item (no cache, trap 300), the
OSK repeat (wvkbd), touch-to-wake DPMS, and the `epitaph` panel (r10005).  The
region-1 BusyBox root stays the fallback.
The audio goal is closed (reports 214/215), and the **WL1283's WLAN associates
and passes traffic**.  On the same chip, **BT's core works** (real inquiry;
`hci0` registers with mgmt) with the controller-open blocked on a stray byte,
then FM and GPS.

## 7. Packaging (postmarketOS-style)

The intended end state: a reproducible artefact that builds the kernel from the
patch + config, produces the chainloader image, and installs onto the device —
the shape postmarketOS uses (a device package + a kernel package + an installer).
Nothing about tooling, licence or distribution has been decided
(`DECISIONS.md` §Open policy decisions); this item records the target, not a plan.

**Closes when:** a clean checkout plus documented host prerequisites reproduces
the image byte-for-byte (same CRC) and installs it on a unit without manual
steps.

## 7a. A real root on hd3, then SGX540 — **active (operator, session 53)**

**THE ACTIVE ITEM FOR SESSION 87 (operator direction): report 284, REVISED.**  The
first version of that survey was wrong on both of its findings and the operator
caught it; the corrected position is byte-verified.

* **(7a-stack-b) CLOSED — `openpvrsgx` `letux/pvrsrvkm-1.8.869593` ships nothing we
  do not already have.**  Our `Pdrive/GFX_Linux_DDK-master` *is*
  `PVRVERSION_BUILD 869593` (`sgxddk 18 1.8@869593`), and a git-blob SHA-1
  comparison of letux's `eurasia_km` against ours is **199 identical, 0 differing,
  2 missing** (`Makefile`, `build_KM.sh` — and our `Makefile` in the 1.17 tree is
  the newer superset of theirs).  `omap4/sysconfig.c` is
  `25eb83a3cf8c3eabc8feaecaf4b8e05f` on both sides.  No glue to import, no
  `SYS_SGX_PDS_TIMER_FREQ` to fetch (local `sysconfig.h` has `(1000)`), no µkernel
  build (the branch has no `eurasia/` tree), and its prebuilt `ukernel.bin` is
  already ruled out by trap 399.  **Do not re-open.**
* **(7a-stack-a) `maemo-leste/sgx-ddk-um` — the `dbm/` deliverable is DONE
  (report 285), the deploy is OPEN.**  The source patch is written, built for the
  unit's musl root, and A/B-validated through the library's own
  `dbm_buffer_create()` against omapdrm: **stock 8.00× → patched 1.00×** at
  2 457 600 / 4 096 000 / 1 048 576 B.  Upstream has not fixed it (last `dbm.c`
  change 2025-01-08), so it is a carried patch, vendored at
  `kernel/vendor/dbm-1.17.4948957/` with the unpatched file beside it as the
  control.  **Still open — the deploy, and it is the operator's call because it
  touches the live compositor:** ship the patched `libdbm` (keeping `.stock`),
  repoint `catacomb.desktop` `Exec=` from `catacomb-dbmfix` to plain `catacomb`,
  keep `dbmfix.so` on disk one boot as the revert, and confirm on the panel that
  the desktop composites and pinned TILER is flat (session-70's 59.4 → 9.5 MiB).
  Then edit `tools/rebake-hd3.sh`'s `DBMFIX_SO=` path.  **Closes when** the
  desktop runs with no `LD_PRELOAD`, verified on the panel and by GEM.
  pvrports' `sgx-ddk-um` is `pkgver=1.17.4948957` on `master` (`94ea3944`) and
  `edge` (`c7dbb0a0`), and DECISIONS §77 records we deploy **exactly the `edge`
  source**; the TODO "use latest pvr blobs, need to create shims for" means 1.17 is
  the ceiling for the closed UM, not that they run 1.8.  **No newer-blob stack
  exists to adopt.**
* **(7a-stack-c) the microkernel question, put honestly to the operator.**  No
  surveyed upstream builds an open µkernel.  Ours is hand-written (`12f12abb…`,
  16 640 B); the only alternative in hand is the 2014 vendor `ukernel.bin`
  (`ff69e400…`), already ruled out.  State the options and their costs.

**Goal, in the operator's order:** move off the 64 MiB BusyBox root in region 1
onto **hd3 (62.86 GiB)**, then get **SGX540 / OpenGL ES 2.0** hardware
acceleration working so a real DE (Catacomb or Sxmo-dwm) can run.  This is item
7's intent made concrete, and it reopens what `## Out of scope` used to list.

**Established by measurement (session 53):**

* **No large transfer is needed.**  hd3 is MCT type `0x1C`, blocks
  `0x4905–0xFFFFF` = **62.86 GiB**; a 2 GiB seed image is 3.18 % of it.  The
  pre-OS loader's allow-list already includes `0x1C`, and `bbusb.py` encodes the
  extent (`'0x1C FS Fixed': (0x4905, 0xFFFFF)`), so both routes below use paths
  the project already trusts.
* **hd3's contents, read live:** a DOS MBR at `0x49000000` carrying a QNX v1.2b
  boot sector, and the QNX6 superblock at **`0x49002000`** — matching report
  138's corrected offset.
* **In-place filesystem creation works on the device now.**  Rehearsed
  non-destructively: `losetup -f -o OFS` → `mkfs.ext2 -F -b 4096` → mount →
  write → unmount.  `losetup -o` exists, and `initramfs/init.c` already mounts
  region 1 through `LOOP_SET_STATUS64` + `lo_offset`.
* **Device tool gap:** busybox has `mke2fs` but **no `offset=`** and **no
  `resize2fs`**.  The first is covered by `losetup -o`; the second is why the
  image is built on the host rather than grown on the device.

**Established by measurement (session 54, report 240):**

* **pmbootstrap builds the rootfs without owning the kernel, but its install
  pipeline is not kernel-agnostic.**  A `device-blackberry-playbook` port with
  `flash_method="none"` and no kernel dependency installs `postmarketos-base`
  and the device package, then `create_device_rootfs()` runs `mkinitfs`, which
  requires exactly one `/usr/share/kernel/*/kernel.release`; with none it fails
  with `only one kernel release/flavor is supported, found: []`.
* **A Nura `linux-*` package can wrap our 7.3.3 tree.**  The artifact package
  `linux-blackberry-playbook` installs `/boot/vmlinuz`, the DTB,
  `/usr/share/kernel/winchester/kernel.release`, and `/lib/modules/7.3.3`
  (43 modules + `modules.dep`); `mkinitfs`/`boot-deploy` then complete.  A
  production port would use `--envkernel`/the pristine tarball; the layout is
  the same.
* **`--split` produces the root image we need:** a 597 MiB bare ext4
  (`pmOS_root`), Nura catacomb, **464 packages**, `/sbin/init` → BusyBox init →
  OpenRC, `tinydm` → `catacomb.desktop`, 7.3.3 modules.  The 512 MiB boot image
  is unused by our chainloader.
* **Two host-side fixes are required:** remove the `/etc/fstab` `/boot` UUID
  line (`tinydm` needs `localmount`, and there is no boot partition) and add
  `ttyGS0::respawn:/bin/sh -l` for the ACM console.
* **The hd3 flash plan passes the gate:** loader blocks `0x4905..0x6E54` inside
  MCT `0x1C`.  The region-0 image with `ROOTFS_RAW_OFF = 0x49000000` is
  `0x939D5C` B, CRC `0x8B709950`; the kernel patch is unchanged.

**Established by measurement (session 54, report 241):**

* **hd3's filesystem starts at loader block `0x4915`** (the MCT entry `0x4905`
  has a 1 MiB prefix); the loader gate rejects `0x4905` (`0xF7 -> cmd 0x15
  data 03`, nothing written).  The flash wrote 626 065 440 B and verified sha256
  `076bafcf…` byte-exact.
* **Nura boots from hd3** (7.3.3, Nura edge, OpenRC, the display and the Munin
  touch) once the pre-chroot check uses `lstat` (the absolute `/sbin/init ->
  /bin/busybox` symlink); image `0x060B25F2`.
* **The first ext4 journal/udev write stalls the eMMC** (`mmc1: Card stuck being
  busy! __mmc_poll_for_busy`), aborts the journal and remounts read-only;
  `tinydm`/`catacomb` cannot get a libseat session.  The region-1 no-journal
  root is stable; the read-only hd3 + overlayfs is the workaround.
* **The Nura root lacks the WLAN firmware** (`wl128x-fw-4-sr.bin` `-2`); add
  `local/work/firmware-nvs`.
* **The `PB*` prints are now `pr_debug`** (dyndbg), `PBREQ`/`PBIRQ` behind
  `pb_trace`; `CONFIG_DYNAMIC_DEBUG=y`, `CONFIG_OVERLAY_FS=y`; patch 63 files /
  8 998 lines (sha256 `48c14a41…`), image `0xE84693A1` (built, not flashed).

**The design decision (operator, session 53): hd3 holds a flasher-restorable
ext4 image, not an in-place mkfs.**  A known-good Linux image that the bootrom
flasher can put back is worth more than an in-place filesystem, because it is
what makes a broken root recoverable without needing a working Linux on the
device.  So the primary route is **(B) build the image on the host, flash it
with `bbusb.py`** — the same loop the project already trusts — and treat
image size as a policy choice rather than a constraint.

**Size is a policy choice, and the transfer is what sets it.**  `analyze_blocks()`
skips runs of **`0xFF`**, not `0x00`, so a sparse (zero-filled) ext4 does **not**
have its holes skipped: a fully expanded 62.86 GiB image would send all 62.86 GiB
over the bootrom link.  Practical sizes therefore:

| seed | flasher sends | covers |
|---|---|---|
| 1 GiB | 1 GiB | 1.59 % of hd3 |
| 2 GiB | 2 GiB | 3.18 % |
| 4 GiB | 4 GiB | 6.36 % |

Grow by building a larger image and flashing it over the seed (the gate accepts
any run inside `0x1C`), rather than by `resize2fs` — which busybox does not have.
The invariant is that hd3 **always** holds a flasher-restorable ext4 image.

The in-place mkfs route (A) is **not** preferred for that reason, though it is
proven to work on the device (`losetup -f -o OFS` → `mkfs.ext2` → mount) and
remains useful for the *populate* step, and as a way to test a filesystem
without touching the media.  There is no `resize2fs` on the device, which is the
other reason to prefer building images on the host.

**Mechanism change is one constant.**  `initramfs/init.c`'s
`ROOTFS_RAW_OFF` moves from `0x29000000` (region 1) to `0x49000000` (hd3); the
initramfs already falls back to the bring-up console when the root will not
mount, so a bad hd3 costs a boot, not a brick.  **Region 1 stays intact as the
fallback** through every step.

**SGX.**  Mainline 7.3.3 has **no** SGX/PVR driver (`ti,omap4430-gpu` /
`img,powervr-sgx540` are bound by nothing), though the DTS target-module, the
GFX power domain and the L3_GFX clock all exist upstream.  The route is
`gitlab.com/pvrports/pvrports`: `linux-openpvrsgx` (kernel driver, its
`config-openpvrsgx.armv7` sets `CONFIG_SGX=y`, `CONFIG_SGX_OMAP=m`,
`CONFIG_SGX_DRM=y`) plus `non-free/sgx-ddk-um` (TI userspace,
**licence=proprietary**).  Its reference devices are the Samsung espresso
(OMAP4430, TWL6030) — the same SoC family as this unit.  Its driver targets
6.1, so a rebase to 7.3.3 is expected work.  **Blobs stay gitignored in
`local/`**, like the QNX dumps and the TI TRM.

**Safety.**  The operator has the UFS images, so **no hd3 backup is required** —
a reflash restores TabletOS.  Writing hd3 destroys the QNX userland on media
until then; region 1 and the sealed IFS are the way back, and the MCT/NVRAM/RPMB
are untouched throughout (`SAFETY.md` §6).

**Open decision that gates the writes:** which userspace goes on hd3 —
**Nura (formerly postmarketOS, renamed 2026-09-27)** or **our own minimal root,
grown**?

**Decided (operator, session 53): Nura, with Catacomb or Sxmo-dwm as the DE.**
Research notes, all from primary sources (`nura.eco`, `docs.nura.eco`,
`wiki.nura.eco`) — the rename is seven weeks old, so **search "Nura", not
"postmarketOS"**, and note that most of the ecosystem's URLs and package names
still say `postmarketos`/`pmaports`:

* **Both interfaces exist and fit.**  Catacomb is described as a *lightweight
  interface optimised for low-end hardware with limited battery*; Sxmo is
  selectable as `sxmo-de-dwm` (`pmbootstrap config ui sxmo-de-dwm`).  Either is a
  sane target for 1 GB RAM / SGX540.
* **The PlayBook is NOT a supported device** — a search for a PlayBook/winchester
  port finds only this project — so this is a **new device port**.
* **The OMAP4430 reference port is `device-samsung-espresso7`** (Galaxy Tab 2,
  same SoC family and TWL6030), and it is the model to copy.  Its
  `deviceinfo` shows the shape: `deviceinfo_arch="armv7"`,
  `deviceinfo_dtb="omap4-samsung-espresso7"`, `deviceinfo_append_dtb="true"`,
  `deviceinfo_drm="true"`, `deviceinfo_chassis="tablet"`, and
  `depends="postmarketos-base linux-openpvrsgx mkbootimg"`.
* **The one structural difference is how the kernel gets on the device.**  The
  espresso port uses `deviceinfo_flash_method="heimdall-bootimg"` (a Samsung
  download-mode boot image at fixed offsets).  The PlayBook has **no such
  path**: its kernel must be the **CRC-sealed chainloader image** that
  `tools/build_kernel_image.py` produces and that the pre-OS `0xF7` flasher
  writes to region 0, block `0x825`.  So the Nura **kernel package** here is not
  what flashes — our chainloader is — and the device port must be built around
  that.  That is the single biggest piece of integration work, and it is
  **already solved**: the chainloader boots a zImage + DTB and the initramfs
  hands PID 1 to a rootfs.  What is missing is only that the *rootfs* comes from
  Nura instead of our BusyBox tree.
* **The rootfs can be produced without flashing.**  `pmbootstrap install` builds
  through `pmb.install.blockdevice.create(sector_size, size_boot, size_root,
  split)`, which creates image files (with `split` for separate boot/root) rather
  than requiring a device.  So the flow is: `pmbootstrap install` → take the
  **root** image → flash it to hd3 with `bbusb.py` → the chainloader's initramfs
  mounts hd3 as `/`.  That keeps the operator's "always flashable" property and
  needs **no** bootloader cooperation.
* **Kernel packaging.**  Nura expects a `linux-*` package providing the kernel;
  ours is the 7.3.3 tree + `kernel/patches/` + `winchester-7.3.3.config`.  The
  package can wrap exactly that (`envkernel.sh` exists for out-of-tree kernel
  work) — the image it produces must then be wrapped by
  `build_kernel_image.py` rather than used as a boot.img.  Worth confirming
  against a real `pmbootstrap init` run before committing to the packaging.

**Sequence** — each step independently verifiable, and hd3 stays in a state the
flasher can replace at every point:

1. **Scaffold the Nura device port** with `pmbootstrap init` + `pmbootstrap
   aportgen`, modelled on `device-samsung-espresso7`: codename
   `blackberry-playbook`, `arch=armv7`, `dtb=omap4-winchester` (ours),
   `chassis=tablet`, `drm=true`.  Determine the kernel-package story (§above)
   against a real init run.  *No device writes.*  **Done (session 54):** the
   scaffold is `device/community/device-blackberry-playbook`.
2. **`pmbootstrap install`** with `ui=catacomb` (or `sxmo-de-dwm`), configured to
   produce **image files** (`split`), not a flash.  Verify by loop-mounting the
   root image on the host and checking `/sbin/init`, the DE and the kernel
   modules match 7.3.3.  **Done (session 54, report 240):** the root image is
   597 MiB, Nura catacomb, and the kernel is the `linux-blackberry-playbook`
   artifact package.
3. **Done (session 54, report 241) — flash the root image to hd3 at `0x4915`**
   (not `0x4905`: the MCT entry has a 1 MiB prefix; the loader gate rejected
   `0x4905`).  The write was 626 065 440 B and the device-side sha256 was
   `076bafcf…`, equal to the host image.
4. **Done (session 54) — re-point `ROOTFS_RAW_OFF` to `0x49000000`, flash region
   0, boot.**  The `lstat` hand-off fix is needed (the Nura `/sbin/init` is an
   absolute symlink); image `0x060B25F2` boots Nura from hd3.
4a. **Done (session 55, report 243) — the read-only hd3 + overlayfs root is
   flashed and booting.**  The packed container was written in one bootrom
   session (`COMPLETE 0x40C0 -> cmd 0x4006`, `done`) and the unit booted
   `7.3.3 #67` on `overlay / … lowerdir=/rootfs,upperdir=/overlay/upper` with
   the lower `ro without journal`: **no eMMC stall, no journal abort**, and the
   image's top-up took `BOOTCTR_FCTRY` `0x1d -> 0x32`.  `elogind`, `tinydm` and
   `catacomb` start, `/run/user/10000` and the catacomb Wayland socket exist,
   the touch is ready, the backlight is on, and `wlcore` boots the WLAN firmware.
   The DE draws only its empty bar because the GL renderer fails
   (`ZINK: failed to load libvulkan.so.1`) — the remaining blocker is the GPU.
   A writable eMMC root is a separate experiment; the region-1 root is the
   fallback.
5. **SGX540 — THE COMPOSITOR WORKS; apps and background are in (sessions
   56/57, reports 246/247); performance and the touch ghost are the
   remainder.**  catacomb 1.5.0-r10000 runs on the SGX540 with a smithay 0.7.0
   GLES2 fallback and maps `libGLESv2_PVR_MESA`/`libsrv_um`/`libusc`/
   `pvr_dri.so`; `squeekboard` is composited.  The app set (`tabula` +
   wallpaper, `foot`, `netsurf`, `xournalpp`, `tzompantli`, `gorm`, `grim`,
   `slurp`, `tremor`, `swayidle`) and `gsettings-desktop-schemas` are baked into
   hd3 (`f7858110…`); region 0 is `0x294F8E36` (kernel `#77`).  **Done:** the
   touch position ghost is fixed (report 248), the root is **writable, grown to
   56.5 G, with SSH back** (report 249), and session 59 closed the eMMC-cache
   item by measurement (no cache → no flush), fixed the OSK repeat by installing
   wvkbd on catacomb 1.5.0 (no UI upgrade), and made touch wake a DPMS-blanked
   panel (report 250).  **Session 60 fixed the `epitaph` panel** (report 251):
   the lazy renderer built the glyph atlas before the EGL context, and
   softpipe's advertised dual-source text draw segfaults; r10005 creates the
   rasterizer with the context, caps the atlas, and uses a single-output
   premultiplied shader — the bar renders its text and icons, and the panel's
   udev/polkit rules + `catacomb` group are installed.  **The ~2 s interaction
   latency was the client's softpipe rasterizer** (a 2 s drag: epitaph 3.16 s
   CPU vs catacomb 0.16 s).  Replacing `swrast_dri.so` with Alpine's Mesa
   21.3.9 llvmpipe build (+ `libLLVM-13`, libdrm sub-libs) drops the drawer
   `render` to 2.7–6 ms (report 253); the remaining 420–550 ms is llvmpipe's
   deferred `swap` and its first-draw JIT.  **At the time (session 60) the unit
   ran one core at 400 MHz** (`maxcpus=1` in the DTS, `dpll_mpu_ck = 400 MHz`,
   no cpufreq/OPP), while the reference programs `DPLL_MPU`/`PRM_VC` for 1.0 GHz
   dual-core (report 223) — then the biggest lever, since addressed (dual-core
   1008 MHz, `cpufreq-dt`; see the end of this item).  **Session 61 built (a); session
   62 fixed the instrument, found the real blocker and got the SMP kernel to
   userspace:** the stop points that looked like a nondeterministic hang
   (3208/3943/4211 characters) were the **loader's 7.8125 s WDT2 window**
   expiring mid-init — measured with a `CRR` sample in `head.S`: kernel entry at
   **7.450 s of 7.812 s (362 ms left)**, chainloader copy 0.825 s + XZ
   decompression **6.619 s**, while the kernel needs ~0.74 s to reach its own
   WDT2 re-program.  A **block copy** in the chainloader (`LDMIA`/`STMIA` ×8)
   plus a quiet boot (`loglevel=0`) buys that time and the SMP kernel **boots to
   userspace** (`possible = 0-1`, `online = 0`, image `0xA2FA490E`).  Along the
   way the ring became trustworthy: `+0x1000` was never a printk window (it is
   the ring's character array at #3840, the first byte past the old chainloader
   clear) and the chainloader now **hands the ring off** (append-only,
   prev/prevprev headers + timing, trap 321; report 255); with that read
   **`rcu_init()` completes**.  The SCU and every register the SMP path touches
   are accessible from non-secure Linux (`SCU_CONFIG = 1` = 2 cores,
   `SCU_CTRL = 0x531`), SMC is merely privileged, and the reference is measured
   **dual-core at 1008 MHz**.  **Session 63 withdrew trap 326:** the "SMP-only
   root-mount failure" was a rootfs-offset artefact — the SMP image's initramfs
   pointed at hd3 (`0x49000000`, then the QNX6 UFS), the UP one at region 1
   (`0x29000000`, ext4).  Flashing the region-1 ext4 (`49e318bf…`) to hd3 at
   `0x4915` makes the same SMP kernel mount `/dev/loop0 on / type ext4` and boot
   a full userland with dropbear (after an entropy seed, trap 328); hd3 is now
   the ext4 bench root, with region 1 + the sealed IFS/RCFS + the UFS image the
   way back.  `nosmp` is not a `nr_cpu_ids=1` test (trap 327).  **Session 63
   continued:** the fast chainloader (VC 1.35 V + MPU DPLL 1008 MHz at entry)
   makes single-core 1008 MHz reliable (kernel entry 3.276 s of 7.812 s, 2.54×
   CPU speedup; 1.2 GHz crashes — rejected, report 257).  CPU1 brings up fine
   (`online cpus=02`, `twd` on both cores) and dual-core 1008 MHz booted once
   cleanly, but is ~1 success / 2 wedges — a clean `execve` hang from an
   IPI/TLB-flush race (trap 330), not power (VSEL 0x3A, 97 % battery, trap 331)
   nor the watchdog; trap 329 corrected.  **Session 64 resolved the dual-core wedge:** it is the USB gadget bind from
   initramfs `/init` (`musb_start` → `omap2430_musb_enable` →
   `omap_musb_set_mailbox`), not an IPI race (reports 258–262; trap 333).  The
   reference core-up/PMIC order and `cpu_startnext` were decompiled (reports
   259/260) and an SMC-0x108 replica was tested and rejected.  Panel diagnostics
   (DSI-init TCON hook, report 261) exposed a real kernel panic.  A targeted
   MUSB device-mode fix (`kernel-usbdev-cpu1.img`, `0xC675E206`, report 262)
   gave 3/3 clean dual-core boots with the gadget up and `pbrpmb` OK.
    **Session 65:** the dual-core soak passed — 6/6 clean boots and a 376 s run
    with the gadget link alive on the **ARMv7** image — and hd3 is the Nura root
    again.  Restoring the stock mailbox with both callers serialized by a mutex
    **still panics**, so the device-mode-only workaround stays.  **Session 66
    identified the bad indirect transfer (report 264, trap 338):** with `PBMBX`
    markers and `panic=0`, the ring shows valid entry pointers (`status=4`,
    `otg->set_vbus = 0xc0729b94` = `omap_usb_set_vbus` text) and the Oops at
    `PC = 0xc2c05800` (a slab), `LR = omap_musb_set_mailbox+0x1e0` — the fault is
    `omap_usb_set_vbus()`'s tail call `phy->comparator->set_vbus`, a stale
    TWL6030 `phy_companion`; not the notifier chain and not a wild pointer at
    entry.  **Session 67 closed it (report 265, trap 339):** the comparator was
    a freed `devm` TWL6030 `twl` — `twl6030_usb_probe()` registered it in the
    PHY before `twl6030_usb_ldo_init()`, and a deferred `vusb` regulator was
    collapsed to `-ENODEV`, so the probe failed permanently and devres freed the
    object while `phy->comparator` dangled.  The fix (propagate `PTR_ERR()`,
    clear the comparator with a devm action, `usb_put_phy()`) and the restored
    stock call gave **3/3 clean dual-core boots** on `0x3547D613`.  **Later in
    session 67 the second core turned out to be doing no userspace work at all**
    (report 266, trap 340): PID 1 was affinity-masked to `{0}`, so every
    userspace process inherited `{0}` and `nproc` was 1 even with `online=0-1`.
    The inittab workaround (`::sysinit:/usr/sbin/taskset -p 3 1`) fixes it
    (`nproc` 2, load spread evenly, 2 boots with it and 3 without); a kernel-side
    fix in `sched_init_smp()` is owed.  `cpufreq-dt` **does** exist and scale, so
    the old "no cpufreq policy" note was stale.  **Session 67 opened the GPU
    question and sessions 68–69 own it (report 268 is the plan, report 267 the
    measurement).  **Sessions 68–69 result:** the selection gate was the missing
    `wl_drm` (catacomb now serves a PRIME-only one, report 269 §4c–§4e); the
    presentation defect was **GLES2 NPOT texture completeness** — the imported
    dma-buf texture kept the default `REPEAT` wrap, so it sampled opaque black
    (report 269 §4g, trap 347, DECISIONS §102).  The fix
    (`rootfs/catacomb/smithay-eglimage-clamp.patch`, catacomb `pkgrel=10003`)
    is written and verified in build order; it needs the root-owned
    pmbootstrap build.**  Measured: a Wayland client gets `swrast_dri`/`softpipe`
    even with `MESA_LOADER_DRIVER_OVERRIDE=pvr`, while the **GBM/DRM** platform
    *does* reach the SGX (12 window configs, `PowerVR SGX 540`,
    `EGL_MESA_image_dma_buf_export`); the compositor (`catacomb`) already uses
    that path.  **`libEGL_amber` is not wayland-only** — it advertises wayland,
    x11, gbm, surfaceless and device (an earlier revision of this item said
    otherwise; that came from a bad anchored `grep`, trap 344).  **Why** Mesa's
    wayland platform refuses `pvr_dri` is the open question, and the first thing
    session 68 measures.  Order: (1) diagnose that rejection
    (`EGL_LOG_LEVEL=debug`, no Mesa patch before it); (2) prove the
    vendor-supported GBM path with pvrports' `phoc` (its supported UIs are Phosh
    and Plasma-Mobile, **not** catacomb); (3) decide with data; (4) only then
    weigh the open-stack SGX540 port (`The1TrueJoe/powervr_sgx` lists SGX540 as
    wanted; `Garnet/sgx540-reversing` has the ISA/PDS work).  **Not** more
    software-rendering tuning.  **Done (session 70): the GPU work is closed** —
    trap 349 was the OMAP4 TILER scan-out aperture filling (report 270), and the
    8× that filled it was a **pitch-alignment bug in the vendor allocator**
    (report 271), now fixed and deployed.  See "Current focus".  **Next:**
    (a) **the hd3 rebake — built, flashed and validated (session 71)** — it
    carries catacomb r10003, epitaph r10008, the inittab affinity line, the pitch
    fix, **the live ARMv7 module tree** and **the permissions set**
    (`tools/rebake-hd3.sh`, `tools/rebake_hd3.py`; traps 356–358); (a0) **the
    Kumo GUI experiment — RUN, NEGATIVE (session 72)** — WPE WebKit 2.54.3
    (fork) and Kumo 1.10.0 are installed, and Kumo launches, draws its window
    and loads the page with the engine on the SGX (`pvr_dri` mapped), but the
    web content never composes: the **PowerVR GBM backend cannot export dmabufs**
    (`gbm_bo_get_fd_for_plane` = `-1`; `gbm_bo_create` SCANOUT on the pvr node
    fails), so WebKit's `AcceleratedSurface` cannot create the page buffer
    (`Failed to extract DMA-buf attributes`).  This is a capability gap, not a
    setting — `WPE_DRM_DEVICE`/`WPE_BUFFER_FORMAT` do not help, and a WebKit
    PRIME fallback is proven impossible (`tools/bench/gpu/gbmprime.c`: the pvr
    GBM exposes neither a fd nor a GEM handle).  Fix direction: a Mesa/GBM pvr
    backend that exports dmabufs, or the open `powervr_sgx` (SGX540 still
    wanted).  Report **275**, DECISIONS §107, traps 365–367; the packages must
    still be added to the next rebake; the **open route is scoped in report 276**
    — the SGX540 port needs the 28-bit / single-context / no-`USE_CODE_BASE`
    work plus OMAP4 glue, not just a table entry; start with the fact sheet and
    a "New SGX core" issue;
    (a1) **the SGX540 identity is measured (session 73) and the open tree already
    carries the 28-bit core class** — `CORE_ID` id **0x0114**, `CORE_REVISION`
    **0x00010200** (Rev 120), module `rev` **0x40000000**,
    `tools/bench/gpu/sgxcoreid.py` + `docs/captures/sgx540-identity-2026-11-26.txt`,
    **C** facts in `docs/reference/sgx540-factsheet.md`, DECISIONS §109, the
    session-73 addendum to report 276.  Three corrections to report 276's scoping:
    the upstream core check accepts **28 bits** and **one dir list** (not ≥32/≥2);
    the SGX530 is a **complete** 28-bit family entry with `allow_unisolated`; and
    the 540's `USE_CODE_BASE` is **24-bit/DM-at-24** (not the 545's 25-bit/25).
    The closed stack stays in service throughout;
    (a1b) **the entry is now written and unit-tested, and nothing is published**
    (session 73; DECISIONS §110 — no issue, no PR until the core runs on the
    unit).  `rootfs/powervr-sgx/0001-sgx540-core-entry.patch` carries
    `sgx540_regs`, a 28-bit `sgx540_heaps` taken from the DDK's own
    `sgxconfig.h` 28-bit block, `sgx540_init_regs`, `pvrsgx_cmd_core_sgx540`, the
    `cores[]` entry and the `of_device_id` row; it compiles 23/23 objects on the
    real 7.3.3 tree with zero warnings, the driver's `powervr_sgx_core` KUnit
    suite passes **8/8** (with a verified negative control) and the heaps pass
    `tools/bench/gpu/sgx540-heaps-check.py`.  Two header differences are
    load-bearing: the 540 gates **IDXFIFO and TA** too (`GENMASK(19,0)`) and its
    `BIF_INT_STAT` has no fault-type field.
    (a1c) **the driver BINDS and IDENTIFIES the core on hardware (session 73)** —
    it logs `SGX core id 0x01140000 revision 0x00010200: TI OMAP4430 (SGX540
    1.2.0)`, so the entry is validated on silicon, and the `allow_unisolated` guard
    behaves as designed.  Route: a **copy** of `local/kernel-tree`
    (`local/kernel-tree-sgx`, `mrproper` first) with the closed DDK off
    (DECISIONS §111); the GPU firmware goes in the **initramfs** (trap 380); the
    closed DDK is blocked with a modprobe.d `install … /bin/false` (trap 381), and
    never by a live unbind (it oopses).
    (a1d) **the SGX540 microkernel builds but is a `srvinit` image** — `3-byte`
    delta from the SGX545 image, all 7 offline tests pass, SGX545 golden hash
    intact; the driver rejects it because a one-context core needs a **`pdtable`
    patch and a list-0 load**, and the image routes TA/3D to **list 1** (trap 382).
    **Resolved in session 74** — see (a1e).
    (a1e) **the SGX540 microkernel STARTS on silicon and completes a NULL job
    (session 74).**  `open microkernel invfix, interface 1.0, features 0x8` →
    `EDM init: event status 0xa0000000, BIF int 0x8000` → `microkernel started`,
    with the driver's debugfs agreeing (`firmware running: 1`, `uk-lockups 0`,
    `BIF_FAULT 0`); `submit-null-job` went from a universal `consumed 0` timeout
    to **`1/1 passed`**.  Four SGX545 assumptions were corrected
    (`rootfs/powervr-sgx/0002-sgx540-one-context-list0.patch`), each gated on the
    per-core `SINGLE_CONTEXT` flag with the SGX545 serial image kept
    byte-identical (DECISIONS §112), and the driver needs `edm_init=1` (its §9
    single-context launch).  Then a kick, then
    the register tables (hypothesis), `sgx540_init_regs`, `USE_CODE_BASE`
    existence (the unit is settled: shift 8, DM at 24), and Mesa;
    (a1f) **HANDOFF-74 §0b is ANSWERED: the EDM is never re-dispatched, and the
    "passing" job was the driver's own timeout (session 75).**
    `rootfs/powervr-sgx/0003-sgx540-kick-counter.patch` counts `kick` entries and
    empty-CCB exits in control-block words 0x3d/0x3e; over a whole job window
    **both stayed 0**, the kernel ring held the command (`ccb wo 1 ro 0`) while
    the microkernel read `0/0`, and six back-to-back jobs cost **six** resets.
    The two `1/1 passed` runs read **2016806** and **2020499** µs against
    `job_timeout_ms = 2000`: `pvrsgx_timedout_job()` signals the fences with
    `-ETIME`, but the test's syncobj is bound to `drm_sched`'s
    `s_fence->finished`, which `drm_sched_start(sched, 0)` finishes **without**
    an error, and `drm_syncobj_array_wait_timeout()` never inspects the error —
    so the wait returns 0 at the 2 s expiry.  Two handoff figures are corrected:
    **`consumed` is an artefact after a reset** (`pvrsgx_ccb_reset()` sets
    `reset_seq = issued`, so `consumed == issued`; the idle boot reads
    `issued 1 consumed 1`), and the boot ran **`ccb2`**, not `invfix`.
    [capture `docs/captures/sgx540-ukernel-kick-counter-2026-11-26.txt`,
    report 278]  **The next session's unit is the doorbell
    (`EUR_CR_EVENT_KICK` 0xac8 / `EVENT_KICKER` 0xac4, 28-bit) and
    `EVENT_PDS_ENABLE` (`0x2204f00f`), read from inside the driver** (trap 384).
    Two cheaper explanations were cleared statically and must not be re-run: the
    differing init/job kick offsets are the vendor's own `MULTI_EVENT_KICK`
    behaviour (trap 392), and the event program's address matches `srvinit`'s
    derivation (trap 393).  **Then measured, three boots: the timer fires,
    nothing consumes it, and one PDS bit does not stick.**  A dynamic counter
    (`UK_TICKLOG`; a static `ctlblk` word can never show a 1 kHz event, trap 394)
    read 0 over 12 s, yet `EUR_CR_EVENT_TIMER` is alive — `0x010228fe`, `ENABLE`
    set, cycling inside its period — so the driver's period is right and my
    "1000×" claim is retracted (trap 395).  `EVENT_STATUS` b29 stays latched and
    IRQ 147 never fires.  Of the whole dispatch configuration exactly one field is
    not what the driver wrote: **`EVENT_PDS_ENABLE` reads `0x2204b00f` where it
    writes `0x2204f00f`** — bit 14 `SW_EVENT`, stable across reads.  **A per-bit
    sweep then settled it: bit 14 is absent from that register on this silicon**
    (every other bit sticks; bit 14 returns 0 when written alone), so session
    74's `SGX540_CR_EVENT_PDS_ENABLE_ALL 0x2204f00f` was a **no-op** — the one
    session-74 "correction" that measured nothing, and the fact sheet's first
    **C** fact to contradict a **K** one (trap 397).  The other three stand.  The
    init task *does* run (`SC_VERSION`, `EVENT_HOST_ENABLE` b29 — not the
    "microkernel started" line, which the host writes under `edm_init=1`, trap
    396).  Next: whether `EVENT_PDS_EXEC` (`0x00804090`, 22-bit/64 MiB field) points at
    code this core executes, then the doorbell.
    Then one interaction to make the EDM dispatch at all, and the aim after that
    is a frame.
    (a3) **The vendor's SGX540 microkernel is in the DDK 1.8 drop as source AND
    as a prebuilt binary — it is REFERENCE, we still write our own (operator,
    session 76).**  Operator direction: the open driver compiles its own
    microkernel, because ours can be cleaner and the vendor's 2014 blob predates
    what modern Mesa needs; reading their source is explicitly fine.  So the
    vendor image is evidence, not a deployment target.  `services4/srvinit/
    devices/sgx/eventhandler.pds.asm` is the program `EVENT_PDS_EXEC` points at,
    and it is a
    **PDS dispatcher**: `movs douta, ir0, INPUT_IR0_PA_DEST`, branch on the bits,
    `movs doutu` into the USSE EventHandler.  Its event bit map is **not**
    `EUR_CR_EVENT_STATUS`: `EURASIA_PDS_IR0_EDM_EVENT_TIMER` is **bit 1**
    (`hwdefs/sgxdefs.h:3270`) against this port's bit-29 poll.  The constants are
    patched by the host at load (`sgxinit.c:2507-2510`); the generated
    `eventhandler_pds.h` names the words (IR0 `[17]`, IR1 `[20]`, timestamp
    `[16]`, DOUTU1 `[1]/[5]/[9]/[13]`, DOUTU2 `[29]`, generic DOUTU0 `[12]`,
    3D `[0]`, TA `[4]`, SPM `[8]`; segment 144 B) — and **our loader patches
    only `ctlblk` and `pdtable`**, so no PDS-input routing exists.  The drop also
    carries a **finished vendor image**,
    `binary2_540_omap4430_android_{debug,release}/…/ukernel/ukernel.bin`
    (22 192 B `cfc577aa…` / 19 984 B `ff69e400…`), with `ukernel_labels.h`'s
    per-command entry table (`EVENTHANDLER 0x50`, `TIMER 0x2AD0`,
    `GETMISCINFO 0xEE0`) and 2D/3D/SPM/TA splits; it disassembles as SGX540 code
    with `local/work/sgxasm/sgx-disasm -c sgx540`.  It is **not** to be deployed
    — but it is the cross-check our own image is measured against (and it
    already cleared one suspicion: rev 120 defines no `FIX_HW_BRN_29104`, so the
    vendor also ends a task with a bare `mov.end` and no `phas`, as ours does).
    Extract: `docs/captures/sgx540-vendor-ukernel-source-2026-11-26.txt`;
    trap 399; DECISIONS §115.
    (a4) **SOLVED (session 78, report 281): the dispatch pipeline is ALIVE —
    the open microkernel takes and completes jobs.**  `null job signalled in
    946 µs`, `600 null jobs in 91 ms`, **zero GPU resets** for the whole uAPI
    suite, the CCB ring draining (`issued 615 consumed 615`), host interrupts
    delivered.  **The fix was ONE BIT: `EVENT_PDS_INFO` (0x0a70) had
    `USE_PIPELINE = TOGGLE` (round-robin between the two USE pipes); the
    vendor's derivation is `USE_PIPELINE_0`.**  Under round-robin the event
    tasks alternated pipes and a stuck pipe blocked the toggle forever — the
    one-dispatch-then-stuck signature sessions 74-77 chased.  The campaign
    that found it (16 boots, `sgx540-kick-entry-counter-2026-11-27.txt`): the
    instruments made trustworthy (the tick counter's GPU-side seed — the GPU's
    initial view of the control-block tail is not the CPU's zeros, trap 409;
    the double-counting ENTRYFIRST+ENTRYLOG emit, trap 410), the negatives
    re-run correctly (DMS_AGE no effect; the emit with the vendor's operand
    derivation — session 76's negative was garbage operands), the complete
    vendor launch-script diff (`CACHE_CTRL` load-bearing — **the vendor's own
    value breaks dispatch on our stack**, trap 411 + contradiction file), and
    the DOUTU task-control words to `MODE_PERINSTANCE`.
    **The 20 remaining suite failures are SGX545-shaped test expectations**
    (core_id 0x0115, va_bits 32, heap 0x3e000000 vs our 0x0114/28-bit).
    **Next (HANDOFF-79 §0b, the operator's directive): a REAL RENDER JOB** —
    wire the render job type for the `sgx540` entry (only the NULL job is
    advertised; the SGX545's render path exists upstream), submit one minimal
    TA+3D frame, and watch the µkernel's own markers (`kick` 0x3f, the
    WAIT_LOG stage bytes, `ta3dctl`'s TA/3D words).  The TA/3D register
    tables are the carried-over hypothesis — the 0xb14 discovery is the
    precedent for checking each against sgx540defs.h.  Then Mesa.
    (a4b) **THE FIRST RENDER JOB (session 79, report pending): submitted,
    consumed, and its failure point measured — the TA task STARTS and never
    finishes.**  The render job type is wired (module `85fe59a2…`:
    `pvrsgx_cmd_defs.c`'s `sgx540_render/ta_kick/transfer` carry the sgx545
    command tables verbatim, `.supported = true`, `pds_row_bytes = 16`;
    the job-types query advertises RENDER + TRANSFER, the suite reads 31/50),
    the null family is intact, and `powervr_sgx_frame` (built from
    `drm/tests/powervr_sgx_frame.c` + `tools/gen/sgxgen.c -DSGXGEN_DRM`) has
    submitted real TA+3D jobs.  Four gated firmware builds with UK_WAITLOG
    (`kick11wl`→`kick14otpm`) found and fixed THREE SGX545-shaped µkernel
    bugs on the way (traps 413/414): the 0x138 invalidate-done masks
    (per-request 0x03/0x05 — each done bit belongs to one request register),
    the OTPM OP bit 3 (545-only; the 540 writes CSM_INV = 1), and the STATUS2
    mem-clear wait (545-only, compiled out — the 540's OTPM done is
    EVENT_STATUS b20, already waited).  On `kick14otpm` the render no longer
    hangs in any wait: the µkernel consumes the kick, completes every
    invalidate/load, and kicks the TA — **`EVENT_STATUS2 TRIG_TA` (b4)
    latches at the timeout** — but TA_FINISHED never comes and the TA wrote
    nothing (no region headers, BIF_FAULT 0).  **Continued the same session
    (boots 6-7):** the vendor 540 binary's register-write set was diffed
    against ours — two more µkernel fixes (the DPM PDS-page threshold is
    **0x614** on the 540, not the 545's 0x668; the 540 has **no free-list
    mode selector**, 0x664 is the 545's DPM_CONTEXT_PB_BASE — kick15pds) —
    and the driver's status dump now carries the TA/VDM/DPM registers
    (module `1a2949ab…`).  Mid-hang state: the TA registers are programmed
    correctly (TE_SCREEN/MTILE exact for 256x256, thresholds right, the free
    list loaded, VDM_CTRL_STREAM_BASE = the client's stream, which dumps as
    well-formed), the **VDM/MTE/UCACHEL2/USE0 are clocked awake, the TE never
    starts, the DPM allocates zero pages, no BIF fault**.  The vendor's TA
    register block matches ours field-for-field (SGXMKIF_TAREGISTERS); its
    invalidate ack (0x140 ← 2, DSC_INV0-only) matches the BRN_31474 shape we
    adopted.  Found in OUR TA_TE tail, unfixed: cmd+0x2a4 (rt_flags) maps to
    0x230 MTE_OTPM_CSM_FLUSH_BASE (the vendor uses 0x230/0x234 as
    addresses), and a tail of SGX545-only registers (0x2a8, 0x2b0-0x2d4,
    0x324, 0x364-0x374, 0x520, 0x74c) the 540 build never writes.
    **Next: `SGXMKIF_TAFLAGS_LASTKICK` (session 80, trap 420).**  The state-load
    program *content* was checked in session 80 and decodes clean (our own
    `state_block()` records), so that is closed.  The operator cleared the whole
    DDK 1.8 drop as evidence (DECISIONS §118) and its microkernel spec
    (`SGX Services Microkernel.Overview.1.1.5` §6.2.3) says the scene becomes
    renderable **only** on a kick carrying `LASTKICK`; §6.2.4 then starts the 3D
    from that run list.  Our µkernel masks `ta_flags` with `#1` (FIRSTKICK only)
    and `ta_finished` does none of the last-kick work; the vendor tests the flag
    in seven places (`ta.asm:425, 892, 1135, 1136, 2841, 2842`).  The kernel
    *does* deliver it (`pvrsgx_render.c:806,874-876`).  First step is a
    **measurement** (`UK_CCBTRACE=1`, ctlblk word 0x38), not a code change.
    (a4c) **THE STREAM'S RECORD LAYOUT IS WALKED AND EXCLUDED (session 80).**
    The vendor's own *client-side* builder (GPL-2 DDK 1.8,
    `eurasiacon/opengles2/{validate,clear,scissor,accum}.c` and
    `sgxdefs.h:1124-1155`) splits every record on `#if defined(SGX545)`, and
    our generator emitted the 545 value for **three** fields: the index-list
    header's b24 `IDXPRES45`, the state record's `PARTITIONS` nibble (1 on the
    540, 2 on the 545 — `validate.c` *and* `srvinit`), and the draw's word 5
    (the same four numbers at different bit positions).  Emitted for real
    renders — first two together (4 of 28 words), then word 5 alone (2 of 28,
    `0x05800102`, the 540 packing byte-for-byte) — the timeout signature was
    **identical both times**, so the record layout is a real divergence to fix
    for correctness and **not** the wall.  The **`TA_TE` tail is pruned**
    (firmware `kick16tail` `744b072d…`): re-derived the vendor 540 release
    binary's write set (92 `str #imm` over 41 offsets; none of the SGX545-only
    tail in it, 0x230/0x234 written as `MTE_OTPM_CSM_FLUSH/LOAD_BASE`
    addresses), 28 → 16 entries, SGX545 golden byte-identical, 8/8 offline
    tests, one boot with the mid-hang state field-for-field session 79's.
    **Next: the state-load PDS/USE programs** (now dumpable — the five STATE
    records name five real programs, `vdm_state[0/8/10/18/23]`) against the
    540's USSE/PDS encoding, or the VDM↔USE handshake.  Traps 416/417;
    capture `sgx540-first-render-2026-11-27.txt`.
    (a4d) **`LASTKICK` is EXCLUDED by measurement (session 81)** — and it is
    downstream of the stall, so a `ta_finished` branch cannot fix it.  Build 1
    (`kick17ccbtrace`, `79bffc34…`) was **invalid**: `UK_WAITLOG` and
    `UK_CCBTRACE` both write ctlblk word 0x38, so the read was
    `EVENT_STATUS2`'s constant `0x10` (trap 422).  Build 2 (`kick18ccb`,
    `d4087521…`, `UK_CCBTRACE` alone): idle `0x38 = 0`; the default two-kick
    render leaves `0x38 = 0x00000071` (`BASE 0x60 | FIRST 1 | INVAL_USE 0x10`)
    — **kick 1 carries no LASTKICK**; a one-kick render gives `0x00000073`
    (`+LAST 2`), with `cmd+0x58` ready = 1.  So the µkernel reads the flags
    word correctly and **sees LASTKICK when a kick carries it**; with
    `nkicks = 2`, LASTKICK is on **kick 2**, which the µkernel never services
    because kick 1's TA never finishes.  The handoff's "kick 1 carries LAST"
    is corrected.  Also measured, new: **a render submission storms IRQ 147
    to 100 001 and the kernel disables it** (trap 423; the OCP wrapper latches
    with `EVENT_STATUS = 0`, and the handler has no OMAP-wrapper clear) —
    reboot before any measurement that needs SGX interrupts.
    **`IDXFIFO` pinned ON is ALSO a non-fixer (session 81).**  Module
    `4a928e15…` adds a default-off `idx_clk_on` that forces the 540's
    `CLKGATECTL` IDXFIFO field ON — the vendor's own `DisableClockGating` shape
    (`sgxinit.c:4778-4784`, ON 1 / AUTO 2).  With it on, `CLKGATECTL =
    0x000966aa` and idle `CLKGATESTATUS = 0x001800a0` (b19 set), but the render's
    hang is field-for-field unchanged (`CLKGATESTATUS 0x001800f0`, `TE_SCREEN
    0xf007`, `VDM_STREAM 0x42000`, `DPM_PAGE_STATUS 0`, `0/1 frames right`).
    Reverted and proven: `idx_clk_on=N`, `CLKGATECTL 0x000a66aa`, idle
    `CLKGATESTATUS 0x001000a0`.
    **And a render submission wedges the DMM/TILER, which breaks the
    compositor's scanout** — `dmm 4e000000.dmm: timed out waiting for done` →
    IRQ 147 storm → `omapdrm: could not pin: -110` → 13× `Failed to setup
    plane plane-0`, so the panel alternates between frames and black (trap 424).
    **Plan a reboot after any render experiment**, and do not read a
    post-render desktop as a witness.
    **The launch-stub comparison is DONE (static, session 81) and yields no
    one-variable test.**  The vendor's launch is two USE programs (Primary1 =
    one `emitpds.tasks.taske`; Primary2 = `IUKP2_PDSExec/Data`,
    `InitConfigRegisters`, `ui32InitStatus`, timer) versus our driver-side init
    + one `kick` — the known structural difference (DECISIONS §115).  The
    per-kick path matches (`KickTA` copies the 17 `sTARegs` words into
    `TE_AA…BIF_TA_REQ_BASE` then pulses `VDM_START`); `TE_TPC`/GSG/
    `MTE_MULTISAMPLECTL` are 545-or-feature gated and absent from the 540
    binary's write set.  `USEPIPE = 7` is `USEPIPE_ALL`; the b26 MADD wait+ack
    is implemented; the pixel event-PDS pair is 0 only because `do_3d` has not
    run (spec §6.2.3/§6.2.4).
    **THE VDM-STREAM BISECTION IS DONE (session 81) AND LOCALIZES THE STALL TO
    THE STATE_LOAD RECORDS.**  With env-gated generator knobs in one tool
    build: removing the PRIMs changes nothing; removing the STATE_LOADs lets
    the **TE clock wake** (`CLKGATESTATUS 0x001800f8`, b3) — the PRIMs reach
    the TE.  So b19 (`IDXFIFO`) latches with no PRIM at all and is not the
    draw's index fetch, and the baseline VDM stops in the state loads before
    the draw.  Three real 540 divergences in our record were corrected in
    variants — `USEPIPE = (1+pipe)<<13` (ours added the counter to the word and
    corrupted the attribute size), `PARTITIONS = 1` (b9, ours 2 at b10), and
    `PDSDMADEPENDENCY` (b21) — **none moves the stall**; a HALT-only state
    program also stalls, and the **data-segment size is excluded** too
    (`STATE_SEG4`, a padded 4-row/64-byte segment, alone and combined).  The
    USE-side variables are excluded against the DDK's own generator:
    `EMITMTE src1 = n` (ours passed 0) and dropping the 545-only
    `emit.t3`/`op0xd6` pair both stall identically.  **Next: stop varying
    fields — diff the whole 28-word stream against the DDK's own reference
    frame builder**, `eurasia/unittests/sgx_render_flip_test/
    sgx_render_flip_test.c`, which builds a complete known-good stream with the
    same codegen on this DDK.  Traps 419/420/422/423/424/**425**;
    capture `sgx540-first-render-2026-11-27.txt`, "SESSION 81".
    (a4e) **THE STREAM DIFF IS ANSWERED: the wall is `MTE_EMIT` (b17), not the
    record's address or fields (session 82, report 283).**  The DDK reference
    builder made every VDM PDS address `PDSExecBase`-relative; ours were
    absolute.  Emitting the relative form changed the stream byte-for-byte
    (`40e80120`→`400c0120`, resolving to the same program) and left the stall
    field-for-field identical, so it is a real divergence and **not the wall**
    (trap 427; production stays absolute, `SGXGEN_REL_PDS` opts in).  A
    one-variable bisection of the primary state record then localized it: the
    primary record (SD | MTE_EMIT | USEPIPE_1 | PARTITIONS) stalls, the
    vertex-secondary record (SECONDARY | USEPIPE_ALL, **no** MTE_EMIT) does not;
    **clearing `MTE_EMIT` b17 wakes the TE (`CLKGATESTATUS 0x001800f8`), while
    clearing `SD` or setting `USEPIPE_ALL` does not** (reproduced twice each).
    So the VDM waits for the MTE state emit from the state-copy task and it
    never arrives (trap 426).  **The client stream is now PROVEN against the
    DDK's own 540 capture** (`43040e00 0e022403`, byte-identical; our `emit.t1`
    equals the vendor's `BuildEMITMTE`, `f3_20` = `EMIT_FREEP`; the kernel builds
    the same TA command; the upstream tool renders on CE5310) — so the wall is
    **µkernel-side**, the dispatch of the VDM state-copy USSE task.  Two config
    bugs were fixed to the vendor's value and **neither moves it**: `USE_CTRL`
    (0x0a00 = `0x7c000`, was unset) and `DMS_CTRL` EDM 63→32 (`0x00208200`;
    BRN-23632 is SGX530-only, trap 401 corrected — trap 428).  Excluded this
    round: the state-copy `DOUTD`, the USE pipe (0/1/all), the service counters
    (not VDM-task observables).  **Next (µkernel-side):** (1) the unused rev-120
    `FIX_HW_BRN_33181` (`IDLETA`/`RESUME_TA`, idle the TA USE core,
    `usedefs.h:687`); (2) a firmware trace of the `do_ta` `cmd+0x14`/`a74` path
    (trap 429 — `DMS_CTRL` never gets the TA field); (3) the frame tool's
    two-kick layout (kick 0 carries a terminate the CE5310 form does not).  Do
    **not** re-run the excluded record-field variants (traps 416/425), the PDS
    address (trap 427), the state-copy `DOUTD`/pipe/`USE_CTRL`/EDM-32 (all
    measured, none moves it); the DMM/IRQ-147 races are intermittent (traps
    423/424).  Capture `sgx540-first-render-2026-11-27.txt`, "SESSION 82" +
    "SESSION 82 CONTINUATION"; tools `.loc` `68bc15af…`, `.doutd` `d285cd17…`,
    `.pipe` `c7ef9997…`; modules `6ca3b4bf…`/`92e14ad4…`.
    (a4g) **A 545-SHAPED BUG FIXED IN THE VENDOR SOURCE; the render wall is
    UNCHANGED (session 83).**  `EUR_CR_DMS_CTRL`'s `MAX_NUM_VERTEX_PARTITIONS` is
    per-core — shift 27 / 5 bits on the SGX545, shift **25** / **3** bits on the
    SGX540 — and the port sent `10 << 27` (`0x50000000`) for every core, i.e.
    **0 vertex partitions** here.  The pixel half was missing too
    (`HWRENDERDETAILS.ui32NumPixelPartitions`, which the µkernel ORs into the same
    register at the 3D/SPM, sat in an unwritten pad).  Both are now per-core
    fields on `struct pvrsgx_cmd_core`, the live command reads `08000000`, and the
    failure changed from `job timed out` to `job page fault at 0x00401000 (…
    write)`.  **That fault is a SIDE EFFECT, now diagnosed:** it runs with the
    client PD loaded, the address is inside the general heap but unallocated, and
    **mapping 1 MiB at `0x400000` removes it and restores the session-79
    timeout** — so the render wall is still session 82's MTE state emit
    (trap 431/432; DECISIONS §124).
    **Open sub-item — bound the faulting writer (one boot, no rebuild):** map
    growing general-heap ranges at `0x400000` with `/tmp/frame-mapto`
    (`SGXGEN_MAP_AT`/`SGXGEN_MAP_SIZE`) and find the size at which the fault stops
    and the job reverts to `job timed out`; match that size against `pages`,
    `tail_pointers_size`, `mt_bytes`, `MTRegionArraySize`, region sizes and
    strides.  Recipe and outcome meanings: HANDOFF §0b.  An out-of-allocation
    write is a real memory-safety defect even though it is not the blocker —
    operator's call whether it precedes the wall.
    (a4f) **THE GPU-SIDE MARKER IS BUILT AND SUBMITTED, AND IT IS NOT VALIDATED
    (session 83)** — so the session-82 question (does the state-copy USSE task
    run?) is still open.  Four marker programs (`state_emit_12_mark`,
    `clear_vs_mark`, `pe_ptoff_mark`, `empty_v_mark`), `SGXGEN_STATE_MARK=1` in
    `tools/gen/sgxgen.c`, one `H_GENERAL` BO, a `limm` patched at load (verified
    against `sgx-asm`), cache clean+invalidate on the readback.  **Every marker
    read 0, and so did all four controls**, with and without `NO_STATE`.
    Measured reason: the **vertex pipe services nothing** on this stack
    (`USE0/1_SERV_VERTEX`, `USE0_SERV_PIXEL` EMPTY at idle/mid-hang/after), the
    state task runs on the vertex heap, and the only pipe that services tasks
    (`USE0_SERV_EVENT`) is the **microkernel's** event handler — the client
    pixel-event program runs per 3D tile, which never starts.  So no client task
    class can positively control the marker in a stalling frame (trap 430;
    DECISIONS §123).  **Also corrected:** the handoff's "point `sa0` at a client
    BO" — kind-3 DMA lands in `pa`, and `sa0` is the vertex-secondary block's
    self-address.  **Next, in cost order:** (a) get a vertex-heap client task to
    complete (upstream's CE5310 does; ours stalls) — the only route that makes the
    state task's zero meaningful; (b) a microkernel-side store (validates the
    readback path only); (c) a driver debugfs read of the BO from the GPU side.
    **Do not read a marker zero until one is in.**  Production unchanged (every
    production program byte-identical; the default render reproduces the stall).
    Capture "SESSION 83"; tool `3da50fab…`.
    (a4h) **THE PAGE FAULT'S WRITER IS BOUNDED, AND IT IS NOT A CLIENT FIELD
    (session 84).**  The writer covers **`[0x401000, 0x406000)` — 5 pages,
    20 KiB, at general-heap base (`0x1000`) + 4 MiB** — and it is a
    **sequential forward** write.  Measured on three clean boots (`resets 0`) by
    mapping growing ranges at `0x400000`: 4/8/16 KiB land the fault at the range
    **top** (`0x402000`/`0x404000`/`0x405000`), 20 KiB at `0x405000`, and
    **24 KiB clears it** and reverts the job to `job timed out (… events
    0x20000000/0x00000010)` — the session-79 signature, so this fault is a side
    effect and **the render wall is unchanged** (session 82's MTE state emit).
    **The footprint does not move with the client**: surface
    `64x64`/`256x256`/`512x512`, `-k 1`/`-k 2`, `NO_PRIM` and `NO_DRAW` all leave
    it at `0x00401000`, so `pages`, `tail_pointers_size`, `mt_bytes`,
    `MTRegionArraySize`, region sizes and strides — the candidates session 83
    named — are **ruled out** as the base.  `SGXGEN_NO_STATE` alone moves the
    write to `0x0dc00000` = `PDS_EXEC_BASE` exactly, so the base is picked from
    two field classes and the **offset** is the defect.  **The instrument had to
    be fixed first, and it cost no boot:** session 83's `SGXGEN_MAP_AT`/
    `SGXGEN_MAP_SIZE` did not add coverage, it **relocated the tool's own next
    general allocation** (so every point also unmapped the baseline region, and
    the three smallest prescribed sizes were the identical configuration — found
    with `-n 0`, no render).  Rebuilt as `map_extra_range()`: the layout stays
    the baseline's and the tool announces `sgxgen: cover <addr> +<len>`.
    **Consequence: session 83's second fault (`0x0001f000`, requestor `0x0002`)
    does not reproduce** — it was that tool's unmapped baseline ring, not a
    second writer (trap 432's "two different blocks" reading is withdrawn).  Also
    excluded: the tool's VDM ring is `0x5000` (the same 20 KiB) and doubling it
    does not move the boundary; and the `0x00400000` words in the microkernel
    image are **data**, not `limm` immediates (a `limm` carries its immediate
    inside one word, `ISA.md:1604` — decoding every instruction finds none).
    **Next, cheapest first:** (a) add `BIF_FAULT`'s `SB` field (b4-8,
    `sgx540defs.h:2828`) to the fault message — a sub-block selector below the
    requesting master, which the 14-bit requestor mask lacks; (b) read
    `BIF_CTRL` b8-15 (`MMU_BYPASS_*`) mid-hang — the fault *is* a mapped-address
    fault, so a bypass bit would be a different mechanism; (c) then decide with
    the operator whether a 20 KiB out-of-allocation write is in scope before the
    render wall.  Trap 433; DECISIONS §125; capture "SESSION 84"; tool
    `/tmp/frame-mapto2` `f6b5c81a…` (and `/tmp/frame-mapto` `775889e7…` is
    superseded — its layouts must not be cited).
    **Continuation in the same session (trap 434):** the page fault **ENDS the
    job in ~0.07 s** (coverage 4 KiB) while the timeout takes **2.05 s** (coverage
    24 KiB) — so the fault has been **MASKING the 2 s wall**, and any mid-hang
    measurement must clear it first or sample a window 28× too short.  With the
    fault cleared the writer **deposits no data** (the coverage range reads back
    `16384 dwords, 16384 untouched`, pre-filled `0xA5A5A5A5`) — *directional*
    (a page-table walk, not a mis-addressed store) but **not evidence** (trap 430:
    no validated GPU store into a client BO exists on this stack).  `BIF_FAULT`'s
    `SB` field names nothing (`sb 0x00`; module `154bc398…`, reverted to
    `.pre-sb` `96368b07…`).  `FIX_HW_BRN_31620` is **checked and not
    implicated**: it is in the 540 rev-120 block and its constants match the
    fault's arithmetic (4 MiB PT range `SHIFT 22`; dummy page at `0x1000` in every
    directory, PDE 0/PTE 1; the fault `0x401000` is PDE 1/PTE 1), but mapping
    `0x1000` does not move the fault and the successful access deposits nothing —
    unimplemented and **unfalsified**, an MMU-writer candidate, not the cause.
    Two readings of mine retracted: "mapping `0x1000` makes the render done" was a
    firmware-down fence artefact, and the first readback's all-zeros was the
    instrument (`__clear_cache` *cleans*).  **Next: `BIF_CTRL` b8-15
    (`MMU_BYPASS_*`) mid-hang** — the cheapest thing left.  Tool
    `/tmp/frame-cover` `756ffd30…`.
    **Fifth–seventh parts (traps 436/437):** the timeout-path coredump carries no
    new 4 MiB (the only `0x00400000` is `TE_PSG` `BIT(22)`), and the convention
    audit against the vendor's *client* builder
    (`srvclient/…/sgxkick_client.c`) is complete — `aui32SpecObject` is a straight
    copy, `ui32NumPixelPartitions` a shifted count, `ui32TEState` zeroed by the
    client, `sHWRTDataDevAddr` a `base + offsetof + sel*size`.  **Every address the
    live TA command carries is well-formed**, so the bad value is computed
    **inside the µkernel**.  A "unique arithmetic fit"
    (`0x401000 = 0x1000 + ((ta_data_base − pb_base) >> 4)`) was **withdrawn as an
    identity** — it is the difference of two fixed heap bases, which any fixed
    layout satisfies; its falsifiable prediction (the fault moves if `pb_base`
    moves) is recorded.  **Next:** (1) `BIF_CTRL` b8-15 mid-hang, which settles
    whether the writing block goes through the MMU at all; (2) diff the µkernel's
    arithmetic for `sTARenderDetails`/`sTARTData`/`uRTDataEntry` and the
    `sBGObjBaseDevAddr` **write** path (`3d.asm:3335-3341`) — the one place the
    µkernel writes *through* a client-supplied address.
    **Eighth–ninth parts (traps 438/439):** MMU bypass **EXCLUDED** — `BIF_CTRL`
    is `0x00000000` at idle, 0.5 s, 1.3 s and after (fault cleared), so no
    `MMU_BYPASS_*` bit is ever set and the trap-435 walk is genuine.  `bg_block`
    and every other input to the bg-object write is confirmed correct
    (`09863000`, 3DPARAMS in the VM's own `drm_mm`; `cmd+0x08/+0x0c` proper PDS
    words; `rd+0x114` valid; PB descriptor `command+0x24` = `0f010000`), which
    weakens that path as the source.  A **latent defect** is recorded there (our
    µkernel dereferences `rd+0x114` as a pointer and uses the unwritten
    `rd+0x108` as an index — correct only because the pad is zero); fix
    deliberately, not mid-bisect.  **Next:** the `ldad`-site diff in
    `ta.asm`/`3d.asm` (`sTAHWPBDesc` vs `s3DHWPBDesc`, `sTARenderContext` vs
    `sTARenderDetails`), then one `UK_CCBTRACE` build storing the TA's computed
    address, then `FIX_HW_BRN_33181`.
    **Tenth–eleventh parts (traps 440/441): the READING ROUTE IS EXHAUSTED.**  The
    `ldad`-site diff finds no mixed-up field (the three PB descriptors are zeroed
    at init by the vendor itself, `sgx_init.use.asm:1126-1127`; the context's
    `sHWPBDescDevVAddr` is populated and equals the command's `pb_desc`;
    `page_dir = 1` is a pdtable slot that resolves correctly).  And `0x400000` is
    a **structural constant** of this layout — three heaps are exactly 4 MiB and
    several base pairs differ by exactly that — so arithmetic fits are worthless
    (four numbers matched something this session; three dissolved).  **The next
    step must be a measurement:** a `UK_CCBTRACE`-style build storing the address
    the TA computes immediately before its first `stad`, read mid-hang (one word,
    one instrument — trap 422), then `FIX_HW_BRN_33181`.
    **Twelfth part (trap 442): the trace was BUILT and is NOT VALIDATED, and that
    is what blocks the next step.**  `UK_ADDRLOG` (the value written to a chosen
    config register: word 0x3d = register, 0x3e = value) and `UK_STAGELOG`
    (milestones 1–6 through `do_ta`) are in `ukernel/ukernel.py`, default off, with
    production **byte-identical** (`d4087521…`), the SGX545 golden intact and
    `test_emu.py` all OK.  **Six deploys read 0 at 0x3d/0x3e — including a stamp of
    100 at the `kick` entry**, which demonstrably executes, while word 0x37
    `0x22222222` proves ctlblk stores land.  So the instrument is unvalidated and a
    zero from it means nothing (trap 430).  **The open question it exposes: does
    `st.a.d r17, #N` address word N or word N+1?**  (`ISA.md:1484` says 1-based;
    the working TICKLOG site `st.a.d r17, #0x37` contradicts that — unresolved.)
    **Next experiment:** copy the proven TICKLOG store verbatim and add a second
    store of `0x12345678` to `#0x3e`, then read words 0x37/0x3d/0x3e/0x3f by
    index; the three outcomes are in HANDOFF §0b's TWELFTH PART block.  **Do not
    build another ctlblk instrument until that is settled.**
    (a4i) **THE OFFSET IS SETTLED (word N, 0-based), the trace zeros are
    EXPLAINED (a GPU reset memsets the block), and the instrument is RECOVERED
    (session 85).**  `UK_STORE_PROBE=1` wrote the proven TICKLOG store verbatim
    at `#0x37` (`0x22222222`), the same form at `#0x3e` (`0x12345678`) and a
    `0x5a5a5a5a` stamp at `#0x3d`; read mid-hang with the fault cleared, every
    store landed at its immediate's word and the neighbours stayed 0 — so
    **`st.a.d r17, #N` is word N (0-based)**, matching the emulator's `[moe]`
    model.  `ISA.md:1484`'s 1-based rule is the non-`moe`, repeated form, which
    this µkernel never emits; **do not write `#(W−1)`**.  Session 84's six zeros
    were a **read-timing** error: `fw_start(first=false)` memsets the firmware
    data arena (`pvrsgx_fw.c:766`), so the reset that ends every render wipes the
    control block — the `do_ta` stamp is present through the hang (`gen 0`) and
    gone after the reset (`gen 1`), while the `event`-entry stamps survive
    because that entry re-runs on the init pass.  **Read a ctlblk instrument
    MID-HANG, before the reset.**  The recovered `UK_ADDRLOG=0x21c` read
    `0x3d=0x21c`, `0x3e=0x0c805000` mid-hang, and that equals the live
    `cmd[0x258]`, so the TA_TE write is faithful.  Trap 443; DECISIONS §129;
    capture "SESSION 85".  **Next: the `do_ta`-site trace of the address the TA
    computes before its first `stad`, fault cleared, read mid-hang — the
    instrument now works.**  Production byte-identical (`d4087521…`), SGX545
    golden intact, firmware reverted and proven.
    (a4j) **THE STATE-COPY PROGRAM BODY IS EXCLUDED; THE WALL REDUCES TO TASK
    ADMISSION (session 85, measured).**  The vendor's own SGX540 rev-120
    compiled `pds_mte_state_copy` — forced by `FIX_HW_BRN_27330` and different
    from our 545-derived one — was built verbatim as `SGXGEN_STATE_VEND540`
    (`{07030203 87040000 90000004 07070203 17000CE0 070B0305 AF000000}`) and
    submitted on a clean boot with the fault cleared: **the TE still does not
    wake** (`CLKGATESTATUS 0x001800f0`, `DPM_PAGE_STATUS 0`, `job timed out` —
    field-for-field the baseline; the info word `0x12022403` proves submission).
    The session also re-confirmed the wall with `UK_CCBTRACE` on a full 2 s
    window (`do_ta` count 1, `cmd+0x04 = 0x71`, no `ta_finished`) and found that
    `UK_STAGELOG`'s stage word is clobbered by `kick` re-entry (trap 444).  Two
    static checks came out clean: our clear record's info word is `0x0e022403`
    (byte-identical to the DDK capture) and `SEC_EXEC` (b16) is legitimately 0
    (`SGX_FEATURE_SECONDARY_REQUIRES_USE_KICK`).  **Next, and the one question
    the wall now reduces to: does the VDM's state record ever get its USE
    (vertex-pipe) task ADMITTED?** — a µkernel instrument of task admission, read
    mid-hang.  Traps 443/444/445/446; DECISIONS §129/§130/§131.  **Do not vary
    the state-copy program again.**
    (a4k) **"TASK ADMISSION" IS DISSOLVED: no µkernel dispatches the state-copy
    task, and the wall is now a REGISTER FACT — the VDM never leaves the control
    stream, and `MTE_EMIT` b17 is what holds it there (session 86).**  (a4j)
    asked for a µkernel instrument of task admission; **there is no such site**,
    settled statically with four sources before any boot: our image writes
    `VDM_CTRL_STREAM_BASE` and pulses `VDM_START` then `lapc`, and never reads
    the stream base back; the vendor's `KickTA` writes the same two registers
    unconditionally (`ta.asm:3450`, `:4630` — the guarded copies sit inside
    `SGX_FEATURE_VDM_CONTEXT_SWITCH`, which this core does not define); the DDK
    spec says USSE execution "is triggered by the **SGX PDS hardware component**"
    (`Microkernel.Overview.1.1.5` §5); and the clone's own `docs/PDS.md` says the
    same.  **The instrument that does exist** is
    `EUR_CR_VDM_WAIT_FOR_KICK` (0x0348) STATUS b0 — "the VDM has finished the
    control stream and idled" — named in `sgx540defs.h:1150`, read by the
    vendor's own per-core dump (`sgxinit.c:1073`), and polled by the vendor as
    "wait for VDM to go idle" (`ta.asm:3134-3148`).  **Measured** (module
    `27d6fedf…`, `kick18ccb`, four clean boots): idle **1**; the stalling frame
    **0** at every sample through the full 2 s in two clean boots;
    `SGXGEN_NO_STATE` **1** throughout; and `SGXGEN_STATE_NO_MTEEMIT` **1 → 0**
    (TE awake, `0x001800f8`) **→ 1** in one tight 0.15 s sampling run — the
    instrument's own positive control on this silicon.  So session 82's
    inference is now a register fact.  **Two negatives excluded in the same
    build:** `PDS_PC_BASE` (0x0b2c) is **not** a live PC (constant across 8 tight
    idle samples while `USE0_SERV_EVENT` climbed), and USE2/USE3 service counters
    are EMPTY, so "the task ran on an unwatched pipe" is out.  **What this does
    not say:** b0 = 1 is not "the render works" (the `NO_MTEEMIT` run idles and
    still times out), and b0 = 0 does not separate "still decoding the record"
    from "blocked on the dispatched task".  **Next:** with the VDM provably
    parked inside the stream, the question becomes *which* record it is parked
    in — `VDM_CONTEXT_STORE_STATE0/1` (0x340/0x344) carry a state record's own
    `MTE_EMIT`/`SD`/`USEPIPE`/`BASEADDR` fields and are the natural next read.
    Trap 447; DECISIONS §132.  **Do not build the µkernel admission instrument.**
    **Continuation (trap 448, DECISIONS §133):** that next read was done and
    `VDM_CONTEXT_STORE_STATE0/1` are **INERT on this core** — zero in idle, in
    the stalling baseline, and under `NO_STATE` (the arm where the stream
    completes), with the read path controlled in the same dump.  **Line closed.**
    The two-kick A/B also ran and produced something new: **`-k 1` starves the
    MTE clock** (`CLKGATESTATUS 0x001800e0`, bit 4 clear) where the baseline has
    it awake (`0x001800f0`), reproducible on two clean boots per arm, with the
    VDM still in the stream and the same timeout in both.  It is a **question,
    not a mechanism** — the correlation runs against the causal direction (the
    MTE-awake baseline still stalls), so do not build on it.  **Next:** either
    explain the MTE-clock dependency (one focused session), or stop probing
    registers and price the launch-stub rewrite (three PDS programs ending in
    `emitpds.tasks.taske` vs our single `kick`), which is now the largest
    structural difference left.
    (a2) a
    heavy-redraw/frame-latency measurement (now meaningful — the TILER pressure
    is gone) and trap 350; (b) attach the CPU supply or confirm 1.35 V for all OPPs and settle the
    `twl6030_uv_to_vsel` clamp (report 266 §2/§3); (c) a kernel-side PID-1
    affinity fix to replace the inittab line; (d) the intermittent USB teardown
    (trap 337) — capture before the drop;
    (f) re-measure the
    memory throughput (report 263 §4b) — the old figure is single-core.

Step 3 is reversible at any time by re-flashing the same block range — which is
the whole reason it beats an in-place mkfs.

**Closes when:** the unit boots a real rootfs from hd3 unattended, and a trivial
EGL/GLES 2.0 program runs on SGX540.  **Both are met** — Nura boots from the
read-only hd3 (sessions 54/55), the EGL/GLES2 probe reports `PowerVR SGX 540`
(session 55, report 245), and **catacomb now composites on it** (session 56,
report 246).  Session 59 added a persistent, writable root with SSH (report
249), fixed the touch position ghost (report 248), closed the eMMC-cache item
by measurement and fixed the OSK repeat with wvkbd + touch-wake (report 250).
The remaining work (upload-path performance) is tracked under step 5 and does
not reopen the GPU result.

## 8. A BB10 image on the PlayBook — **PARKED (operator, session 25)**

The full analysis and the built set are in
[`docs/parked/BB10-PORT.md`](../parked/BB10-PORT.md) and
[`docs/parked/BB10-IMAGE-GUIDE.md`](../parked/BB10-IMAGE-GUIDE.md); the
session-by-session record is in
[`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md).  Reopen only
with the operator.

## 9. The device's own sensors and peripherals — **active**

**Goal.**  Bring up the board's sensors and peripherals under Linux before any
`hd3` repurpose.  Report 176 is the inventory and the bus map.

**Done.**  I²C4 motion sensors (BMA150/HMC5883L/MPU3050), TMP103, BQ27541,
FAN5702 and CM3217; the Munin touch is calibrated and has its GPIO2_3 edge IRQ
(report 198); the ISL9519 charger and the 58.6 s WDT2 policy are in the
known-good image; **the WM8994 audio plays stereo at 48 kHz on headphones and
both speakers** (sessions 46/47, reports 214/215 — the codec is on McBSP3, the
card is two ASoC links, the ABE detour is closed, and the speakers are the
codec's line outputs with `spk` active-low and GPIO1_15 as the `audio_boost`
enable; history in
[`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md)).  Session 48
finished the audio: the `pcm:`/`live N:` diagnostics are out of the machine
driver and `omap-mcbsp`, the modules were rebuilt, region 1 was flashed on its
own (the region-0 CRC is unchanged — trap 190), and both outputs were
re-verified at DAC1 volume 40 (speakers: `jack out`, `spk` low, `boost` high;
headphones: `jack in`, `spk` high; both PCMs `RUNNING` and the full byte count
written).  The re-export is **55 files / 8 500 lines** and repairs a patch
defect as well — `sound/soc/ti/omap-mcbsp-priv.h` had been missing from every
export since session 41 (trap 211).

**Bench access — done (session 48).**  The ACM console is a debug channel at
best: 134 KB/s and it drops bytes under load (trap 51).  The gadget now carries
an **RNDIS** function beside ACM, the unit serves **dropbear** on `usb0`
(`169.254.0.1:22`, key-only), and `tools/pbssh.sh` reaches it at a measured
**2.3 MB/s** — commands *and* interactive sessions, with the console staying
bound as the recovery path.  RNDIS rather than CDC-ECM (Windows in-box support,
and it is what the reference presents); dropbear rather than OpenSSH (fit on this
BusyBox root).  An agent's shell has no tty, so it cannot exercise an
interactive session itself — test those under `script -qec` or from a real
terminal (trap 216).

**Open.**

* **The eMMC WRITE-busy stall (the "cache flush" item, closed as a flush).**
  Session 59 measured `CACHE_SIZE = 0` and `CACHE_CTRL = 0` (CMD8 read + kernel
  debugfs), so the MMC core never issues `FLUSH_CACHE` — no change is needed.
  The session-58 error is a plain WRITE (`flags 0x900000` =
  `REQ_BACKGROUND|REQ_ALLOC_CACHE`, op `0x1`, no `PREFLUSH`/`FUA`), not a flush;
  a traced `sync` showed no CMD6 and did not stall.  The intermittent
  busy-after-WRITE cause is open; `barrier=0` + write-through keep the root
  usable.  [report 250 §1, trap 300 corrected]
* **The WM8994 audio has nothing required left**, only two optional items: the
  **MCLK1 probe** (trap 165 — the working design does not need it) and
  identifying the GPIO1_15 `audio_boost` net if a schematic appears.

* **The minimal 1917 oracle is built and has been used** (session 43/44, reports
  207/208/209).  A debloated 2.1.0.1917 IFS+RCFS — services reduced to
  `filesystem pps random pty net powerman phyctrl usbmgr rimusb`, GUI/app/font/
  browser/DRM subtrees pruned (live `/base` 90.4 MiB) — boots in ~30 s with
  `qconn` on `169.254.0.1:9090` and root `sshd`; built by
  `tools/build_minimal_qnx.py`.  **It settled the MCLK1 model:** AUXCLK1 IS the
  codec's MCLK1 (gate off + codec reset + FLL power-up → no lock; restore →
  lock), and on Linux MCLK1 is measurably **absent** with identical
  AUXCLK1/pad/stream-time FLL file (codec freeze detector, validated on the
  reference).  **The power-domain/CM comparison is done and negative** (report
  209): every power *state* matches, the only difference is the
  `LASTPOWERSTATEENTERED` debug latch, and forcing Linux's CM policies on the
  working oracle leaves MCLK1 present (report 209).  **ABE path fixed:**
  `CM_ABE_PLL_REF_CLKSEL` is SYS_CLK with DPLL_ABE locked at 98.304 MHz.  **The
  reference's codec-GPIO init is implemented** (report 211): a boot-on
  `audio-ldo` on GPIO4_31 pulsed 100 ms at probe, spk high, hp input.  It does
  **not** restore MCLK1 (`FLL1 NOT locked`) but it fixes the WM8994 probe (-121
  without it).  **Session 47** used the oracle again for the speaker:
  `Headphone Select` = false routes it to the line outputs and the speaker
  sounds, which is how the missing board lines were found (report 215).
* **WL1283 WLAN — WORKING: it associates, leases and passes traffic (session
  52, report 236).**  The association blocker was the **missing `ccm`/`ctr`
  crypto modules**: `ieee80211_key_alloc()` allocates a `ccm(aes)` AEAD for
  every CCMP key, so without them the PTK install returned `-ENOENT` — which
  wpa_supplicant reports as `WRONG_KEY`, even though the 4-way handshake was
  completing all along (message 3 decrypts).  They ship in region 1 and `rcS`
  loads them before the stack.  Measured: `wpa_state=COMPLETED`, WPA2-PSK/CCMP,
  5785 MHz, −41 dBm, MCS7/65 Mbit/s, DHCP **192.168.0.212**, traffic to the
  gateway and to 1.1.1.1.  A 5 GHz AP needs `iw reg set <CC>` (the world domain
  marks 5735–5835 MHz `PASSIVE-SCAN`), and `disable_scan_offload=1` plus a
  `wpa_cli scan` nudge makes the bring-up reliable.  The **per-unit NVS** is
  shipped.  Session 51 had already fixed stability (CAM, report 232) and the
  scan (the 4-sr firmware, report 235).  **Wi-Fi is at its hardware ceiling**
  (1×1 HT20, 72 Mbit/s; TX 2.9 / RX 4.4 MB/s) — advertising HT40 makes it
  collapse to MCS0, so it stays off (trap 247).  **Open, none blocking use:**
  *why* 5-sr panics on scan (235 §3), *why* the ELP wake is not honoured
  (232 §6), and the occasional first-auth timeout.
* **WL1283 BT — the CORE WORKS; the kernel's controller open is the next step
  (session 53, report 238).**  Over a plain H4 tty the core answers
  `HCI_Reset`, reports `hci ver 6` / `lmp ver 6` / `mfr 0x002b` (TI, BT 4.0) and
  **runs a full BR/EDR inquiry that finds a peer**
  (`f0:a3:b2:bb:d1:00`, class `0x011c00`), reproducibly.  The reference's
  `WL1283.bts` replays **315/315** and moves the LMP subversion
  `0x2b0f` → `0x2b33`.  Loaded **before** the H4 attach it makes `hci0`
  **register with mgmt for the first time** (0 → 1 controller, with the
  no-pack case as the negative control), by fixing the
  `LE_Read_Supported_States` (`0x201c`) reply length.
  **Open:** opening the controller.  A stray `0x30` byte arrives ~200 ms after
  the last init reply (found with an instrumented `h4_recv()`, 6 of 6 runs) and
  the kernel's H4 receiver correctly rejects it as not-an-H4-type (`-EILSEQ`,
  `Frame reassembly failed (-84)`), so `SET_POWERED` returns `0x05`
  (`-ETIMEDOUT`).  It never appears from userspace, so **which side emits it** is
  the next experiment (trap 250).  Then ship
  `l2cap`/`sco`/`rfcomm`/`hidp` (modules; none in region 1 yet) and a stack.
  **LE is refused by the controller**, but the chip reports BT 4.0 and the
  LE-supported feature bit, so an enable sequence may exist even though the
  reference stack never had one.
  Tools in `rootfs/bt/`.  **Closes when:** `hci0` powers up and a scan through
  the stack finds a device; the operator's fuller goal (LE, HID) is recorded in
  report 238 §7 and is a separate question.
  **FM:** mainline carried `drivers/media/radio/wl128x` from 2.6.39 to 6.13 and
  removed it; bringing it back is a forward port.  **GPS:** no mainline driver;
  a 2024 LKML patch is the candidate, the reference's own path the fallback.
* **Touch — closed (session 58).**  The release, the fast-tap merge and the
  position ghost are fixed (kernels `#70`/`#73`/`#74`); typing is correct.  The
  remaining backspace/enter repeat is squeekboard's action-key repeat (trap
  299), not the touch driver.  The history is in
  [`docs/history/ROADMAP-CLOSED.md`](../history/ROADMAP-CLOSED.md),
  `## Touch — closed session 58`.  The one remaining nicety is driving
  power/reset (GPIO1_14 / GPIO4_8) for cold boots — a warm reset keeps the
  controller up (session 42).

## Out of scope for now

IVA-HD, camera and the secure-world (TrustZone) path are still disabled or
untouched in the board DTS.  They are not blocked on the panel.  Audio, touch,
the sensors, WiFi/BT/GPS and **SGX/GPU** are **no longer out of scope**: the
peripherals are item 9 (report 176), and the GPU is item 7a (operator, session
53, with the hd3 rootfs).

## Working rules that apply to every item

* One variable per boot; never mix a timing experiment with a structural change.
* `fb <rrggbb>` before judging the panel; `kmsg` before theorising.
* Read `BOOTCTR_FCTRY` as a health check; the booted OS tops it up (Linux
  `/init`, TabletOS `startup.sh`).  Leave the unit on the image the operator
  wants; no restore is required.
* **Everything that writes** — RPMB, NVRAM, the eMMC, the media region, the panel
  chain — is governed by `SAFETY.md`.  Short version: writable eMMC for **our
  own** data is allowed (session 18); NVRAM and the MCT are never written; RPMB
  is the **operator's** `0x32` top-up only (an agent never writes it); never
  `SYS_RST`, never `VAUX1`.
* **Look up every external fact; do not trust recalled knowledge.**  The
  assistant's built-in knowledge is frozen at its training date and this project
  spans months of upstream movement: kernel versions, pmaports package contents,
  `arch=` lists and driver internals all drift.  On 2026-11-07 a session
  asserted that `7.3.3` "doesn't match the 6.x series" and was wrong —
  `kernel.org/releases.json` showed 7.3.3 as the current *stable*, with mainline
  at 7.4-rc1.  **Fetch the authoritative source** (`kernel.org/releases.json`,
  the actual pmaports `APKBUILD`, the tree you are about to build) and cite it,
  rather than reasoning from memory.  The same rule applies to register maps:
  prefer a live read or the local TRM over recollection.
