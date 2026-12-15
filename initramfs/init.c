/*
 * PlayBook OMAP4430 bring-up — PID 1 for the test initramfs.
 *
 * Two jobs:
 *  1. prove the kernel keeps running (no rootfs, no media writes), and
 *  2. poke/probe hardware from *userspace* via /dev/mem, in a forked child so
 *     an L4-firewall abort costs a SIGBUS instead of a dead board.
 *
 * The probe table is report 111's R3 (is DSS/DISPC/DSI reachable at all?) plus
 * report 110's M3 (does writing CONTROL_USBOTGHS_CONTROL make MUSB see a
 * session?).  Every line goes to /dev/kmsg with a "<0>" level, so it is
 * visible at any loglevel.
 */
#include <fcntl.h>
#include <errno.h>
#include <poll.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/reboot.h>
#include <sys/wait.h>
#include <dirent.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include <linux/loop.h>
#include <linux/spi/spidev.h>

static int kfd = -1;

static void out(const char *s)
{
	if (kfd >= 0)
		write(kfd, s, strlen(s));
}

static void kf(const char *fmt, ...)
{
	char b[256];
	int n;
	va_list ap;

	if (kfd < 0)
		return;
	b[0] = '<'; b[1] = '0'; b[2] = '>';
	va_start(ap, fmt);
	n = vsnprintf(b + 3, sizeof(b) - 4, fmt, ap);
	va_end(ap);
	if (n > 0)
		write(kfd, b, n + 3);
}

static void dump(const char *path)
{
	char buf[900];
	char w[906];
	int fd, n;

	fd = open(path, O_RDONLY);
	if (fd < 0) {
		kf("PLAYBOOK: open failed: %s\n", path);
		return;
	}
	kf("PLAYBOOK: ===== %s =====\n", path);
	while ((n = read(fd, buf, sizeof(buf))) > 0) {
		memcpy(w, "<0>", 3);
		memcpy(w + 3, buf, n);
		w[3 + n] = '\n';
		write(kfd, w, n + 4);
	}
	close(fd);
}

static void mount_it(const char *src, const char *tgt, const char *type)
{
	if (mount(src, tgt, type, 0, NULL) && strcmp(type, "devtmpfs"))
		out("<0>PLAYBOOK: mount failed, continuing\n");
}

/* ---- userspace DRAM-ring log -------------------------------------------
 * The kernel's printk from the probe window was getting lost (only the first
 * four peeks ever reached the ring, while PID 1 demonstrably continued), so
 * the probe writes its own lines straight into the DEBUG_LL ring page over
 * /dev/mem, with the same counter/index protocol the kernel's ring_put uses.
 * This is independent of printk and cannot be dropped.
 */
#define RING_PA		0x88000000UL
#define RING_SIZE	0x7f00

static volatile unsigned char *ring;

static void rlog(const char *s)
{
	unsigned int count, idx;

	if (!ring)
		return;
	count = *(volatile unsigned int *)(ring + 0x80);
	idx = *(volatile unsigned int *)(ring + 0x84);
	if (idx >= RING_SIZE)
		idx = 0;
	for (; *s; s++) {
		ring[0x100 + idx] = *s;
		idx = (idx + 1) % RING_SIZE;
		count++;
	}
	ring[0x100 + idx] = '\n';
	count++;
	idx = (idx + 1) % RING_SIZE;
	*(volatile unsigned int *)(ring + 0x80) = count;
	*(volatile unsigned int *)(ring + 0x84) = idx;
}

/* ---- /dev/mem access ---------------------------------------------------- */

static int memfd = -1;

static void *map_at(unsigned long pa)
{
	void *p = mmap(NULL, 0x1000, PROT_READ | PROT_WRITE, MAP_SHARED,
		       memfd, pa & ~0xfffUL);

	return p == MAP_FAILED ? NULL : p;
}

static void peek(const char *what, unsigned long pa)
{
	void *p = map_at(pa);

	char b[96];

	if (!p) {
		snprintf(b, sizeof(b), "PB: PEEK %s %08lx -> map failed", what, pa);
		rlog(b);
		return;
	}
	snprintf(b, sizeof(b), "PB: PEEK %-22s %08lx = %08x", what, pa,
		 *(volatile unsigned int *)((char *)p + (pa & 0xfff)));
	rlog(b);
	munmap(p, 0x1000);
}

static int poke(unsigned long pa, unsigned int v)
{
	void *p = map_at(pa);

	if (!p)
		return -1;
	*(volatile unsigned int *)((char *)p + (pa & 0xfff)) = v;
	munmap(p, 0x1000);
	return 0;
}

/*
 * Two batches.  Batch 1 is everything except the DSI block; batch 2 is the
 * DSI1 reads, which took the whole system down in the first run (DSS/DISPC
 * read fine, DSI did not).  Doing DSI last means a repeat still leaves us the
 * USB answer.
 */
static void probe_safe(void)
{
	peek("DSS_REVISION",        0x48040000);
	peek("DISPC_REVISION",      0x48041000);
	peek("DISPC_SYSSTATUS",     0x48041014);
	peek("DISPC_CONTROL",       0x48041040);
	peek("CM_DSS_CLKSTCTRL",    0x4a009100);
	peek("CM_DSS_CLKCTRL",      0x4a009120);

	peek("CM_L3INIT_CLKSTCTRL", 0x4a009300);
	peek("L3INIT_USBOTGHS",     0x4a009358);
	peek("L3INIT_USBHOSTHS",    0x4a009360);
	peek("L3INIT_USBTLL",       0x4a009368);
	peek("DPLL_USB mode",       0x4a008180);

	peek("MUSB_DEVCTL before",  0x4a0ab060);
	peek("USBOTGHS_CONTROL",    0x4a00233c);
	if (poke(0x4a00233c, 0x15) == 0)
		rlog("PB: POKE USBOTGHS_CONTROL = 0x15 (AVALID|VBUSVALID|IDDIG)");
	usleep(20000);
	peek("USBOTGHS_CONTROL",    0x4a00233c);
	peek("MUSB_DEVCTL after",   0x4a0ab060);
	rlog("PB: PROBE1 DONE (display-safe + USB)");
}

static void probe_dsi(void)
{
	rlog("PB: PROBE2 start (DSI1)");
	peek("DSI1_REVISION",       0x48044000);
	peek("DSI1_SYSSTATUS",      0x48044014);
	peek("DSI1_COMPLEXIO_CFG1", 0x48044048);
	peek("DSI1_PHY_REVISION",   0x48044200);
	peek("DSI1_PLL_REVISION",   0x48044300);
	rlog("PB: PROBE2 DONE (DSI1 reachable)");
}

static void run_probe(void (*fn)(void))
{
	pid_t pid;
	int st;

	pid = fork();
	if (pid == 0) {
		memfd = open("/dev/mem", O_RDWR | O_SYNC);
		if (memfd < 0)
			_exit(1);
		fn();
		_exit(0);
	}
	if (pid > 0) {
		waitpid(pid, &st, 0);
		char b[80];

		if (WIFSIGNALED(st))
			snprintf(b, sizeof(b), "PB: probe child died on signal %d",
				 WTERMSIG(st));
		else
			snprintf(b, sizeof(b), "PB: probe child exit %d",
				 WEXITSTATUS(st));
		rlog(b);
	}
}

/* ---- configfs USB gadget ----------------------------------------------- */

static int wr(const char *path, const char *val)
{
	int fd = open(path, O_WRONLY);
	int n;

	if (fd < 0)
		return -1;
	n = write(fd, val, strlen(val));
	close(fd);
	return n < 0 ? -1 : 0;
}

static void gadget_setup(void)
{
	char b[128], udc[64] = "";
	DIR *d;
	struct dirent *de;

	mkdir("/config", 0755);
	if (mount("configfs", "/config", "configfs", 0, NULL))
		rlog("PB: configfs mount failed");

	/* No shell in the initramfs: configfs objects are created by mkdir. */
	mkdir("/config/usb_gadget", 0777);
	mkdir("/config/usb_gadget/g1", 0777);
	mkdir("/config/usb_gadget/g1/strings", 0777);
	mkdir("/config/usb_gadget/g1/strings/0x409", 0777);
	mkdir("/config/usb_gadget/g1/configs", 0777);
	mkdir("/config/usb_gadget/g1/configs/c.1", 0777);
	mkdir("/config/usb_gadget/g1/configs/c.1/strings", 0777);
	mkdir("/config/usb_gadget/g1/configs/c.1/strings/0x409", 0777);
	mkdir("/config/usb_gadget/g1/functions", 0777);

	wr("/config/usb_gadget/g1/idVendor", "0x0fca");
	wr("/config/usb_gadget/g1/idProduct", "0x8010");
	wr("/config/usb_gadget/g1/strings/0x409/serialnumber", "123456");
	wr("/config/usb_gadget/g1/strings/0x409/manufacturer", "Research In Motion");
	wr("/config/usb_gadget/g1/strings/0x409/product", "PlayBook (Linux bring-up)");
	wr("/config/usb_gadget/g1/configs/c.1/strings/0x409/configuration",
	   "acm+rndis");

	/*
	 * Two functions in one configuration: the CDC-ACM console (unchanged --
	 * /dev/ttyGS0, and the host's /dev/ttyACM0) and an RNDIS network
	 * interface (the host's usb0), so the unit can be driven over ssh
	 * instead of a serial line.
	 *
	 * RNDIS, not CDC-ECM: Windows has an in-box RNDIS driver but no
	 * in-box ECM class driver, and the reference firmware itself presents
	 * RNDIS (0fca:8012, "RIM Network Device") -- the same thing this
	 * project's TabletOS bench has used since session 20 through the
	 * host's `pb-rndis` profile.  RNDIS also works in-box on Linux
	 * (rndis_host) and macOS.
	 *
	 * The ACM function stays.  If the network function ever misbehaves,
	 * the console is still the console: this change cannot cost the unit
	 * its only interactive channel.
	 */
	mkdir("/config/usb_gadget/g1/functions/acm.usb0", 0777);
	symlink("/config/usb_gadget/g1/functions/acm.usb0",
		"/config/usb_gadget/g1/configs/c.1/acm.usb0");
	mkdir("/config/usb_gadget/g1/functions/rndis.usb0", 0777);

	/*
	 * Host-side identity of the RNDIS link, so a host that has seen the
	 * reference gets the same picture: the CDC Ethernet descriptor's
	 * host MAC must be a valid, non-multicast unicast address.
	 */
	wr("/config/usb_gadget/g1/functions/rndis.usb0/dev_addr",
	   "02:1a:11:00:00:01");
	wr("/config/usb_gadget/g1/functions/rndis.usb0/host_addr",
	   "02:1a:11:00:00:02");
	symlink("/config/usb_gadget/g1/functions/rndis.usb0",
		"/config/usb_gadget/g1/configs/c.1/rndis.usb0");

	/* first (only) UDC */
	d = opendir("/sys/class/udc");
	if (d) {
		while ((de = readdir(d))) {
			if (de->d_name[0] == '.')
				continue;
			snprintf(udc, sizeof(udc), "%s", de->d_name);
			break;
		}
		closedir(d);
	}
	if (!udc[0]) {
		rlog("PB: no UDC registered (musb did not probe?)");
		return;
	}
	snprintf(b, sizeof(b), "PB: UDC = %s, binding gadget", udc);
	rlog(b);
	if (wr("/config/usb_gadget/g1/UDC", udc)) {
		rlog("PB: UDC bind FAILED");
		return;
	}
	rlog("PB: gadget bound (idVendor 0fca idProduct 8010)");

	/* state, for the record and for the host-side match */
	snprintf(b, sizeof(b), "/sys/class/udc/%s/state", udc);
	dump(b);
	snprintf(b, sizeof(b), "/sys/class/udc/%s/function", udc);
	dump(b);
}

/* ---- interactive console on the ACM gadget ------------------------------
 * /console is a separate static binary that talks to /dev/ttyGS0 (the device
 * side of the very same gadget the host sees as /dev/ttyACM0).  It gets the
 * write end of a pipe as argv[1]: any byte on it means "reboot now", so the
 * decision to reboot always stays with PID 1.
 */

static pid_t console_start(int rb_fd)
{
	pid_t pid = fork();

	if (pid == 0) {
		char arg[16];

		snprintf(arg, sizeof(arg), "%d", rb_fd);
		execl("/console", "console", arg, (char *)NULL);
		rlog("PB: console: exec /console failed");
		_exit(127);
	}
	return pid;
}

static void shutdown_now(const char *why)
{
	char b[160];

	snprintf(b, sizeof(b), "PB: reboot now (%s)", why);
	rlog(b);
	out("<0>PLAYBOOK: rebooting now\n");
	sync();
	reboot(RB_AUTOBOOT);		/* returns only on failure */
	rlog("PB: reboot(2) FAILED");
	for (;;)
		pause();
}

/* ---- panel TCON init ----------------------------------------------------
 * The reference sends the 9-word Hitachi table as part of its own display
 * bring-up: winch_lcdctl 0x1c580, called at 0x193c4, i.e. right after the
 * TC358764 has been programmed (0x1938c) and the HS clock started (0x19398).
 * Until session 15 this existed only as the console command `spi tconbe`, so
 * the panel was programmed by hand, seconds late, or not at all.
 *
 * Framing is the reference's (report 130 §5.2): 450 kHz, mode 0, MSB first,
 * one 16-bit word per transfer, 100 ms after word 0, word 2 and the last.
 * The console's spi_do() has the same code; keep them in step.
 */
static const unsigned short tcon_hitachi[] = {
	0x0029, 0x0025, 0x0840, 0x00AD, 0x0430, 0x385F, 0x3CA4, 0x3409, 0x4041
};

static void panel_tcon_init(void)
{
	unsigned int mode = 0, bits = 8, speed = 450000;
	struct spi_ioc_transfer tr;
	unsigned char b[2];
	int fd, i, ret = 0, nw;

	fd = open("/dev/spidev3.0", O_RDWR);
	if (fd < 0) {
		rlog("PB: tcon: cannot open /dev/spidev3.0");
		return;
	}
	if (ioctl(fd, SPI_IOC_WR_MODE, &mode) ||
	    ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &bits) ||
	    ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed))
		rlog("PB: tcon: spi setup failed");

	nw = (int)(sizeof(tcon_hitachi) / sizeof(tcon_hitachi[0]));
	for (i = 0; i < nw; i++) {
		unsigned short w = tcon_hitachi[i];

		b[0] = w >> 8;		/* the reference's byte order */
		b[1] = w & 0xff;
		memset(&tr, 0, sizeof(tr));
		tr.tx_buf = (unsigned long)b;
		tr.len = 2;
		tr.speed_hz = 450000;
		tr.bits_per_word = 8;
		ret = ioctl(fd, SPI_IOC_MESSAGE(1), &tr);
		if (ret < 0) {
			rlog("PB: tcon: word write failed");
			break;
		}
		if (i == 0 || i == 2 || i == nw - 1)
			usleep(100000);
	}
	close(fd);

	if (ret >= 0)
		rlog("PB: tcon: Hitachi table sent (high byte first)");
}

/* ---- hd3 Linux root: mounted read-write, hand PID 1 to it ---------------
 * The real Linux root lives on hd3 (MCT type 0x1C), whose partition starts
 * at raw 0x49000000.  It is a bare ext4 image written by the pre-OS 0xF7
 * flasher at loader block 0x4915, so a broken root is recoverable from the
 * bootrom (the operator's design, ROADMAP item 7a).
 *
 * The image is Nura (formerly postmarketOS): /sbin/init is BusyBox init,
 * which runs OpenRC and starts the Catacomb session.  The image is small
 * (626 MB) on a ~62 GB partition; /etc/local.d/pb-grow.start grows it once
 * (resize2fs on the mounted root) and leaves /etc/pb-grown.
 *
 * Session 58: the root is mounted **read-write** and used directly.  The
 * earlier read-only lower + tmpfs overlay kept the eMMC out of the boot path
 * because the first ext4 write after the 597 MiB bootrom transfer stalled
 * (`mmc1: Card stuck being busy!`, report 241 §3); a 16 KiB O_DIRECT write
 * into unused hd3 space succeeded in session 58, so the writable root is the
 * experiment now (report 248).  If the mount fails this function returns and
 * the initramfs console comes up.
 *
 * The initramfs also installs the bench SSH kit on first boot: a static
 * dropbear, its host keys, the authorized key and two /etc/local.d scripts
 * (usb0 + dropbear, and the one-shot grow).  The ttyGS0 getty stays as the
 * recovery console.
 */
#define ROOTFS_RAW_OFF 0x49000000ULL
#define NEW_ROOT "/rootfs"

static int copy_file(const char *src, const char *dst, mode_t mode)
{
	char buf[65536];
	ssize_t n;
	int in, out;

	in = open(src, O_RDONLY);
	if (in < 0)
		return -1;
	out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, mode);
	if (out < 0) {
		close(in);
		return -1;
	}
	while ((n = read(in, buf, sizeof(buf))) > 0) {
		char *p = buf;
		ssize_t left = n;

		while (left > 0) {
			ssize_t w = write(out, p, left);

			if (w <= 0) {
				close(in);
				close(out);
				return -1;
			}
			p += w;
			left -= w;
		}
	}
	close(in);
	close(out);
	chmod(dst, mode);
	return 0;
}

static int write_text(const char *dst, const char *text, mode_t mode)
{
	int fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, mode);
	ssize_t n = -1;

	if (fd < 0)
		return -1;
	n = write(fd, text, strlen(text));
	close(fd);
	chmod(dst, mode);
	return n == (ssize_t)strlen(text) ? 0 : -1;
}

static void sysfs_write(const char *path, const char *val)
{
	int fd = open(path, O_WRONLY);

	if (fd < 0)
		return;
	write(fd, val, strlen(val));
	close(fd);
}

static const char pb_ssh[] =
	"#!/bin/sh\n"
	"ip link set usb0 up 2>/dev/null\n"
	"ip addr add 169.254.0.1/16 dev usb0 2>/dev/null\n"
	"[ -x /usr/sbin/dropbear ] || exit 0\n"
	"pgrep -x dropbear >/dev/null 2>&1 && exit 0\n"
	"mkdir -p /run\n"
	"/usr/sbin/dropbear -r /etc/dropbear/dropbear_ed25519_host_key \\\n"
	"  -r /etc/dropbear/dropbear_rsa_host_key -p 169.254.0.1:22 \\\n"
	"  -P /run/dropbear.pid\n";

static const char pb_grow[] =
	"#!/bin/sh\n"
	"[ -e /etc/pb-grown ] && exit 0\n"
	"dev=$(awk '$2==\"/\"{print $1}' /proc/mounts)\n"
	"case \"$dev\" in /dev/loop*) ;; *) exit 0;; esac\n"
	"resize2fs \"$dev\" >>/etc/pb-grow.log 2>&1 && touch /etc/pb-grown\n";

static void install_bench_tools(void)
{
	mkdir(NEW_ROOT "/etc/dropbear", 0755);
	mkdir(NEW_ROOT "/etc/local.d", 0755);
	mkdir(NEW_ROOT "/root", 0700);
	mkdir(NEW_ROOT "/root/.ssh", 0700);

	if (access(NEW_ROOT "/usr/sbin/dropbear", X_OK) != 0) {
		copy_file("/dropbear", NEW_ROOT "/usr/sbin/dropbear", 0755);
		copy_file("/dropbear_ed25519_host_key",
			  NEW_ROOT "/etc/dropbear/dropbear_ed25519_host_key", 0600);
		copy_file("/dropbear_rsa_host_key",
			  NEW_ROOT "/etc/dropbear/dropbear_rsa_host_key", 0600);
		copy_file("/authorized_keys",
			  NEW_ROOT "/root/.ssh/authorized_keys", 0600);
	}
	write_text(NEW_ROOT "/etc/local.d/pb-ssh.start", pb_ssh, 0755);
	write_text(NEW_ROOT "/etc/local.d/pb-grow.start", pb_grow, 0755);
}

static int rootfs_mount(void)
{
	struct loop_info64 li;
	char loopdev[32], b[160];
	int ctl, lfd, bfd, n;

	ctl = open("/dev/loop-control", O_RDWR);
	if (ctl < 0) {
		rlog("PB: rootfs: no /dev/loop-control");
		return -1;
	}
	n = ioctl(ctl, LOOP_CTL_GET_FREE);
	close(ctl);
	if (n < 0) {
		rlog("PB: rootfs: no free loop device");
		return -1;
	}
	snprintf(loopdev, sizeof(loopdev), "/dev/loop%d", n);
	/* O_RDWR: the root is mounted read-write and its files persist. */
	bfd = open("/dev/mmcblk1", O_RDWR);
	if (bfd < 0) {
		snprintf(b, sizeof(b), "PB: rootfs: /dev/mmcblk1: %s", strerror(errno));
		rlog(b);
		kf("PLAYBOOK: rootfs: %s\n", b);
		return -1;
	}
	lfd = open(loopdev, O_RDWR);
	if (lfd < 0) {
		rlog("PB: rootfs: loop device open failed");
		close(bfd);
		return -1;
	}
	if (ioctl(lfd, LOOP_SET_FD, bfd) < 0) {
		snprintf(b, sizeof(b), "PB: rootfs: LOOP_SET_FD: %s", strerror(errno));
		rlog(b);
		goto err;
	}
	memset(&li, 0, sizeof(li));
	li.lo_offset = (typeof(li.lo_offset))ROOTFS_RAW_OFF;
	li.lo_flags = 0;			/* writable root */
	if (ioctl(lfd, LOOP_SET_STATUS64, &li) < 0) {
		snprintf(b, sizeof(b), "PB: rootfs: LOOP_SET_STATUS64: %s", strerror(errno));
		rlog(b);
		ioctl(lfd, LOOP_CLR_FD, 0);
		goto err;
	}
	mkdir(NEW_ROOT, 0755);
	/* The eMMC's cache-flush stalls the card (`mmc1: Card stuck being busy!`
	 * in __mmc_poll_for_busy; the block layer reports it at sector 0 because
	 * it is a flush).  Mark the card and the loop write-through before the
	 * root is mounted so no flush is ever issued; barrier=0 keeps ext4 from
	 * asking for one either. */
	sysfs_write("/sys/block/mmcblk1/queue/write_cache", "write through");
	snprintf(b, sizeof(b), "/sys/block/loop%d/queue/write_cache", n);
	sysfs_write(b, "write through");
	if (mount(loopdev, NEW_ROOT, "ext4", 0, "barrier=0") < 0) {
		snprintf(b, sizeof(b), "PB: rootfs: mount: %s", strerror(errno));
		rlog(b);
		kf("PLAYBOOK: rootfs: mount failed: %s\n", strerror(errno));
		ioctl(lfd, LOOP_CLR_FD, 0);
		goto err;
	}
	snprintf(b, sizeof(b),
		 "PB: rootfs: ext4 at 0x%llx mounted read-write on %s",
		 (unsigned long long)ROOTFS_RAW_OFF, NEW_ROOT);
	rlog(b);
	kf("PLAYBOOK: rootfs: mounted read-write at 0x%llx\n",
	   (unsigned long long)ROOTFS_RAW_OFF);
	/* The loop must survive the chroot/exec; leak these deliberately. */
	(void)lfd;
	(void)bfd;
	return 0;
err:
	close(lfd);
	close(bfd);
	return -1;
}

static void rootfs_boot(void)
{
	char b[160];
	int st = 0;
	pid_t pid;
	struct stat sb;

	if (rootfs_mount() < 0)
		return;
	install_bench_tools();

	/* The pseudo-filesystems must exist inside the root before the chroot. */
	mkdir(NEW_ROOT "/dev", 0755);
	mkdir(NEW_ROOT "/proc", 0555);
	mkdir(NEW_ROOT "/sys", 0555);
	mkdir(NEW_ROOT "/tmp", 01777);
	mkdir(NEW_ROOT "/run", 0755);
	/* Bind-mount the initramfs's own pseudo-filesystems in, rather than
	 * mounting new instances: the same objects (and the same /dev nodes,
	 * including /dev/ttyGS0) then survive the chroot. */
	mount("/dev", NEW_ROOT "/dev", NULL, MS_BIND, NULL);
	mount("/proc", NEW_ROOT "/proc", NULL, MS_BIND, NULL);
	mount("/sys", NEW_ROOT "/sys", NULL, MS_BIND, NULL);

	/* lstat, not access: the rootfs's /sbin/init is an absolute symlink to
	 * /bin/busybox, and access() resolves that inside the initramfs (where
	 * /bin/busybox does not exist), so it would wrongly report "no rootfs".
	 * lstat does not follow the final symlink; the chroot below resolves it
	 * against the new root. */
	if (lstat(NEW_ROOT "/sbin/init", &sb) != 0) {
		/* No real userland on the media: run the diagnostic probe and
		 * leave the initramfs console to come up as before. */
		rlog("PB: rootfs: no /sbin/init, keeping the initramfs console");
		kf("PLAYBOOK: rootfs: no /sbin/init, keeping the initramfs console\n");
		pid = fork();
		if (pid == 0) {
			alarm(5);
			execl("/rootfs/init", "init", (char *)NULL);
			_exit(127);
		}
		if (pid > 0) {
			waitpid(pid, &st, 0);
			snprintf(b, sizeof(b), "PB: rootfs: /rootfs/init %s %d",
				 WIFSIGNALED(st) ? "killed by signal" : "exit",
				 WIFSIGNALED(st) ? WTERMSIG(st) : WEXITSTATUS(st));
			rlog(b);
		}
		return;
	}

	/* Make the new root the root of the mount namespace (the switch_root
	 * pattern: MS_MOVE then chroot(".")), not a chroot inside the
	 * initramfs: create_user_ns() refuses a caller for which
	 * current_chrooted() is true, which would break bubblewrap/user
	 * namespaces for the browser.  The old initramfs stays mounted
	 * underneath the new root and is covered by it. */
	if (chdir(NEW_ROOT)) {
		kf("PLAYBOOK: rootfs: chdir failed: %s\n", strerror(errno));
		return;
	}
	if (mount(".", "/", NULL, MS_MOVE, NULL) < 0) {
		kf("PLAYBOOK: rootfs: MS_MOVE failed: %s (falling back to chroot)\n",
		   strerror(errno));
		if (chroot(NEW_ROOT)) {
			kf("PLAYBOOK: rootfs: chroot failed: %s\n", strerror(errno));
			return;
		}
	} else if (chroot(".") < 0) {
		kf("PLAYBOOK: rootfs: chroot failed: %s\n", strerror(errno));
		return;
	}
	if (chdir("/")) {
		kf("PLAYBOOK: rootfs: chdir / failed: %s\n", strerror(errno));
		return;
	}
	out("<0>PLAYBOOK: handing PID 1 to /sbin/init on the hd3 root (read-write)\n");
	execle("/sbin/init", "init", (char *)NULL,
	       (char *[]){ "HOME=/", "PATH=/sbin:/bin:/usr/sbin:/usr/bin", NULL });
	kf("PLAYBOOK: rootfs: exec /sbin/init failed: %s\n", strerror(errno));
	for (;;)
		pause();
}

/* ---- the factory boot budget -------------------------------------------
 * Every factory/CRC boot spends one BOOTCTR_FCTRY unit, and before session 27
 * only a booted TabletOS put one back.  Linux does its own top-up now
 * (report 175): /pbrpmb reads the record and, when the value has fallen below
 * the threshold, unseals the block, patches the four bytes to 0x32, re-seals
 * with the monitor, verifies the seal round-trips, and writes exactly ONE
 * frame before unsealing the read-back to check it.
 *
 * 0x1E (30) leaves room for a reset loop to be noticed before the budget can
 * reach 0, which is the hard lock.  One attempt, never a loop: a failed RPMB
 * write does not return (SAFETY.md §2).  The tool logs its own outcome to
 * /dev/kmsg, so it runs with stdio on /dev/null.
 */
static void topup_try(void)
{
	pid_t pid;
	int st = 0, fd;

	if (access("/pbrpmb", X_OK) != 0) {
		kf("PLAYBOOK: topup: /pbrpmb missing\n");
		return;
	}
	pid = fork();
	if (pid < 0) {
		kf("PLAYBOOK: topup: fork failed: %s\n", strerror(errno));
		return;
	}
	if (pid == 0) {
		fd = open("/dev/null", O_RDWR);
		if (fd >= 0) {
			dup2(fd, 1);
			dup2(fd, 2);
			if (fd > 2)
				close(fd);
		}
		execl("/pbrpmb", "pbrpmb", "topup", "0x1e", (char *)NULL);
		_exit(127);
	}
	waitpid(pid, &st, 0);
	kf("PLAYBOOK: topup: /pbrpmb topup 0x1E exited %d\n",
	   WIFEXITED(st) ? WEXITSTATUS(st) : -1);
}

int main(void)
{
	char b[128];
	int rb_pipe[2] = { -1, -1 };
	pid_t cpid = -1;

	mkdir("/proc", 0555);
	mkdir("/dev", 0755);
	mkdir("/sys", 0555);
	mount_it("devtmpfs", "/dev", "devtmpfs");
	mount_it("proc", "/proc", "proc");
	mount_it("sysfs", "/sys", "sysfs");

	kfd = open("/dev/kmsg", O_WRONLY);
	out("<0>PLAYBOOK: /init running as PID 1, no rootfs, no media access\n");

	dump("/proc/version");
	dump("/proc/interrupts");

	memfd = open("/dev/mem", O_RDWR | O_SYNC);
	if (memfd >= 0) {
		void *m = mmap(NULL, 0x8000, PROT_READ | PROT_WRITE, MAP_SHARED,
			       memfd, RING_PA);
		if (m != MAP_FAILED)
			ring = m;
	}
	rlog("PB: ---- userspace probe begin (ring logger, printk bypassed) ----");
	gadget_setup();

	/*
	 * The panel's own TCON is configured over MCSPI4, as the reference does
	 * at the end of its display bring-up (0x193c4).  By the time /init
	 * runs, omapdrm has already programmed the DSI and the TC358764, so
	 * this lands in the same order as winch_lcdctl.
	 */
	panel_tcon_init();

	/*
	 * The DSS debugfs dumps settle the clock question that the boot log's
	 * "clk rate mismatch: 48000000 != 128000000" raises: what the DISPC
	 * and LCD clock sources actually are and what rates the driver
	 * computed.  Cheap, read-only, and it must happen while the display is
	 * live.
	 */
	mkdir("/sys/kernel/debug", 0755);
	if (mount("debugfs", "/sys/kernel/debug", "debugfs", 0, NULL) == 0) {
		dump("/sys/kernel/debug/omapdss/clk");
		dump("/sys/kernel/debug/omapdss/dispc");
	} else {
		rlog("PB: debugfs mount failed");
	}

	/*
	 * The factory budget: this boot spent one unit, so top it back up if it
	 * has fallen below the threshold.  This happens in the initramfs, before
	 * the hand-off, so a wedged root does not cost us the write.
	 */
	topup_try();

	/*
	 * Hand PID 1 to the real userland on the hd3 ext4 root.  With
	 * /sbin/init present this chroots into it and execs BusyBox init and
	 * never returns, so the console below is the fallback for a media set
	 * with no real root.  The gadget is bound by now, so /dev/ttyGS0 exists
	 * for the shell that init starts.
	 */
	rootfs_boot();

	/*
	 * Fallback (no /sbin/init on media): console first, probes second.  The
	 * host polls for 0fca:8010 and can be talking before the register probes
	 * have run.
	 */
	if (pipe(rb_pipe) == 0) {
		cpid = console_start(rb_pipe[1]);
		close(rb_pipe[1]);
		if (cpid > 0) {
			snprintf(b, sizeof(b), "PB: console started as pid %d",
				 (int)cpid);
			rlog(b);
		} else {
			rlog("PB: console fork FAILED");
		}
	} else {
		rlog("PB: console pipe() FAILED");
	}

	run_probe(probe_safe);
	run_probe(probe_dsi);

	/*
	 * No bounded lifetime.  PID 1 used to reboot the unit after 180 s
	 * because, before the ACM console existed, a warm reboot was the only
	 * way to read the log back out of the DRAM rings — and every one of
	 * those reboots spent a BOOTCTR_FCTRY unit (trap 33).  With the
	 * console working, a reboot is a deliberate act: the console's
	 * `reboot` command, or the power button if the unit is wedged.  PID 1
	 * now only reboots when the console asks it to.
	 */
	snprintf(b, sizeof(b), "PB: console up (no auto-reboot)");
	rlog(b);
	out("<0>PLAYBOOK: console on /dev/ttyGS0, no auto-reboot\n");

	for (;;) {
		struct pollfd pf = { .fd = rb_pipe[0], .events = POLLIN };

		if (rb_pipe[0] >= 0 && poll(&pf, 1, 500) > 0) {
			char c;

			if (pf.revents & POLLIN) {
				if (read(rb_pipe[0], &c, 1) == 1)
					shutdown_now("console request");
			} else if (pf.revents & (POLLHUP | POLLERR)) {
				/* the console is gone; do NOT read that as a reboot
				 * request */
				rlog("PB: console pipe closed (console gone)");
				rb_pipe[0] = -1;
			}
		}
		if (cpid > 0) {
			int st;

			if (waitpid(cpid, &st, WNOHANG) == cpid) {
				snprintf(b, sizeof(b),
					 "PB: console exited (status %d)",
					 WIFEXITED(st) ? WEXITSTATUS(st) : -1);
				rlog(b);
				cpid = -1;
			}
		}
	}
}
