# Kernel base — 7.3.3 (port complete; the SGX driver vendored)

* Base: **upstream 7.3.3**.  The canonical patch set is
  `devices/blackberry-playbook/kernel/` (`0001-board-dts` …
  `0011-l2-prefetch-ppa`, `0900-debug-instrumentation` optional), mirrored by
  symlink in `kernel/patches/7.3.3-series/`.  The production series
  `0001–0011` boots without `0900` (session 96; `0011` added session 105).
  The old single-file monolith is archived at
  `kernel/archive/monolith/0001-playbook-winchester-7.3.3-monolith.patch`.
  The full port plan and checkpoint log are in
  [`docs/history/KERNEL-PORT.md`](../history/KERNEL-PORT.md).
* Build path: pmbootstrap package
  `local/work/nura/pmaports/device/community/linux-blackberry-playbook/`
  (`APKBUILD`, `config-winchester.armv7`, `initramfs-root.tar.xz`, numbered
  patches); `local/work/build105/run-build-linux.sh` (via `pkexec`) builds the
  apk.  `KBUILD_BUILD_VERSION="$((pkgrel + 1))-winchester"` sets the `#N-winchester`
  version string (current **pkgrel 25 → `#26-winchester`**).  `pkgrel` is bumped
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
* Current region-0 image: **`local/work/build105/r25/kernel.img`**, crc
  **`0x80009960`**, version `#26-winchester`, image `0xA34914` B = 10 701 076 B,
  LoadEnd `0x80B34114`, sha256
  `f0531002fa7c1c135fbb85e1768e7a9b0ec6c18c296db4268824a1a61b6b5ded` (media
  trailer `60 99 00 80`, read session 105; flash at loader block `0x825`).  It
  carries `arm,prefetch-offset = <5>` and patch `0011` (PPA `0x23` prefetch
  path; session 105).  The running r25 image was built before the wrap-up
  `0001` DTS-comment-only sync (DTB/kernel unchanged; `0011` byte-identical).
  `tools/build_kernel_image.py` writes `boot/chainloader/kernel.img` from the
  apk's `boot/vmlinuz` + `boot/dtbs/ti/omap/omap4-winchester.dtb`.
  Fallbacks on the host: `local/work/build105/r24/kernel.img` (`0x3B21D3EA`,
  `#25`), `local/work/build104/r23/kernel.img` (`0x655B2CCA`, `#24`), r21
  `0x3C311F04`, r20 `0xF0BC74AF`, r19 `0x214AE209`, r18 `0x609A85B8`, r16
  `0x90D7E705`, r15 `0x31ED58E4`, r14 `0x3D374560`, r13 `0x6FCB616C`, r12
  `0x35930518`, r11 `0xE7BCDFF2`, `kernel-r10-prev.img` (`0x25A28CD3`).
* 6.15.11 reference only: `local/pristine/linux-6.15.11.tar.xz` and
  `kernel/patches/0001-playbook-winchester-6.15.11.patch`.

Build and flash loop: `docs/project/DEVELOPMENT.md` §3–4; the session-100
kernel-bring-up evidence is in `docs/sessions/session-100.md` and traps
509–515; the session-101 top-up pin and r10 are in `docs/sessions/session-101.md`,
traps 515/518 and DECISIONS §156; the session-105 prefetch/PPA fix is in
`docs/sessions/session-105.md`, traps 533–534 and DECISIONS §161.
