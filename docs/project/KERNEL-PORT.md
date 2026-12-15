# Kernel base — 7.3.3 (port complete; the SGX driver vendored)

* Base: **upstream 7.3.3**.  The canonical patch set is
  `devices/blackberry-playbook/kernel/` (`0001-board-dts` … `0010-debug-ll-backend`,
  `0900-debug-instrumentation` optional), mirrored by symlink in
  `kernel/patches/7.3.3-series/`.  The production series `0001–0010` boots
  without `0900` (session 96; `docs/sessions/session-96.md`).  The old
  single-file monolith is archived at
  `kernel/archive/monolith/0001-playbook-winchester-7.3.3-monolith.patch`.
  The full port plan and checkpoint log are in
  [`docs/history/KERNEL-PORT.md`](../history/KERNEL-PORT.md).
* Build path: pmbootstrap package
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`
  (`APKBUILD`, `config-winchester.armv7`, `initramfs-root.tar.xz`, numbered
  patches); `local/work/build96/run-build-linux.sh` (via `pkexec`) builds the
  apk.  `KBUILD_BUILD_VERSION="$((pkgrel + 1))-winchester"` sets the `#N-winchester`
  version string (current **pkgrel 10 → `#11-winchester`**).  `pkgrel` is bumped
  every time the config or initramfs changes; `sha512sums` must match.
  `local/kernel-tree` is the older direct-build tree (arm-linux-gcc); it is
  not the unit's current build path.
* Config: **`kernel/winchester-7.3.3.config`** is canonical; keep
  `config-winchester.armv7` in pmaports identical.  Current deltas:
  * session 65/55/54: `CONFIG_SMP=y`, `CONFIG_NR_CPUS=2`, no `ARCH_MULTI_V6`
    (armv7-a, module vermagic ARMv7), the SGX block (`CONFIG_SGX=y`,
    `CONFIG_PVRSGX_1_17_4948957=y` + `_ABI`, `CONFIG_SGX_DRM=y`,
    `CONFIG_SGX_OMAP=m`, FB helpers), `CONFIG_DYNAMIC_DEBUG=y`,
    `CONFIG_OVERLAY_FS=y`;
  * **session 100**: `CONFIG_USER_NS=y`, `CONFIG_PSI=y`,
    `CONFIG_CGROUP_PIDS=y`, `CONFIG_CPUSETS=y`, `CONFIG_VETH=y`,
    `CONFIG_ANDROID_BINDER_IPC=y`, `CONFIG_ANDROID_BINDERFS=y`,
    `CONFIG_FUSE_FS=y`, `CONFIG_NETFILTER_XT_TARGET_CHECKSUM=m` (for browser
    and Waydroid; traps 513–514).
  **A config change changes `module_layout`**, so every module built before it
  fails `disagrees about version of symbol module_layout`; install the kernel
  apk's `/lib/modules/7.3.3` on hd3 and `depmod -a 7.3.3` right away.
* Vendored SGX: `kernel/vendor/pvrsgx-1.17.4948957-101c687a.tar.xz` (sha256
  `a9d04d3c…`, 362 files) extracted into `drivers/gpu/drm/` after applying the
  series; `kernel/vendor/patches/0001-pvrsgx-gem-dumb-prime.patch` adds GEM,
  32bpp linear `dumb_create` and PRIME on the pvr node (trap 464; apply from
  `drivers/gpu/drm/`).  Build only the SGX540 variant; `depmod -a` after
  installing.  See `kernel/vendor/README.md`.
* `initramfs/init.c`: `ROOTFS_RAW_OFF = 0x49000000` (hd3 at loader block
  `0x4915`), the `lstat()` hand-off for the absolute `/sbin/init` symlink, a
  **read-write** root (loop/queue `write through`, ext4 `rw,barrier=0`,
  one-shot `resize2fs` marked by `/etc/pb-grown`, first boot drops the
  dropbear/SSH kit and `/etc/local.d` scripts), and `pbrpmb topup 0x1E` in
  `topup_try()` before the hand-off.  **Session 100: `rootfs_boot()` makes the
  hd3 root the mount-namespace root** with the switch_root pattern
  (`mount(".", "/", NULL, MS_MOVE, NULL); chroot("."); chdir("/")`), because
  `create_user_ns()` refuses a `current_chrooted()` caller (`fs/namespace.c:6556`
  → `kernel/user_namespace.c:106`); without it `bwrap` gets EPERM even with
  `CONFIG_USER_NS=y` (trap 513).  The old initramfs stays covered below.
  `initramfs/root/init` is built with
  `arm-linux-gcc -static -O2 -Wall -o initramfs/root/init initramfs/init.c`
  (`tools/env.sh`) and packed `tar -C initramfs -cJf … root` into the pmaports
  `initramfs-root.tar.xz`.  **Session 101:** `initramfs/rpmb.c` `pin_cpu0()`
  pins `pbrpmb` to CPU 0 with `sched_setaffinity(0, {0})` at `main()` entry
  before any monitor SMC call (traps 515/518, DECISIONS §156); `pbrpmb` is
  rebuilt with `arm-linux-gcc -static -O2 -Wall -o initramfs/root/pbrpmb
  initramfs/rpmb.c` and repacked into the same tarball.
* Current region-0 image: **`local/work/build96/imgpmb10/kernel.img`**, crc
  **`0x25A28CD3`**, chainloader size `1000` B, LoadEnd `0x80B3432C`, sha256
  `7d07111fd1f03d835e180fa7abb7edcaf7bb60dcf160b01ed6410e0572961be3` (r10,
  10 701 612 B = `0xA34B2C`; media trailer last-4 `d3 8c a2 25` read in
  session 101; flash at loader block `0x825`).  `tools/
  build_kernel_image.py` writes `boot/chainloader/kernel.img` from the apk's
  `boot/vmlinuz` + `boot/dtbs/ti/omap/omap4-winchester.dtb`.
  Fallbacks on the host: `imgpmb9/kernel.img` (`0x7D4912E9`, r9 `#10`),
  `imgpmb6/kernel.img` (`0x29EF6F00`, r6 `#7`),
  `imgpmb7/kernel.img` (`0x5DBB0F73`, r7 `#8`), `imgpmb8/kernel.img`
  (`0xC124A125`, r8 `#9`), `imgpmb5/kernel.img` (`0x8A551A42`, r5 `#6`), and
  older `0x3547D613` / `0xC9FEE2D1` known-good images.
* 6.15.11 reference only: `local/pristine/linux-6.15.11.tar.xz` and
  `kernel/patches/0001-playbook-winchester-6.15.11.patch`.

Build and flash loop: `docs/project/DEVELOPMENT.md` §3–4; the session-100
kernel-bring-up evidence is in `docs/sessions/session-100.md` and traps
509–515; the session-101 top-up pin and r10 are in `docs/sessions/session-101.md`,
traps 515/518 and DECISIONS §156.
