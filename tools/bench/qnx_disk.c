/*
 * qnx_disk.c - read-only eMMC throughput probe for the QNX reference.
 *
 * Mirrors the Linux eMMC numbers in report 301 §3: sequential (cold) read in
 * MB/s, and random 4 KiB reads in IOPS across a wide window (the reference's
 * devb-mmcsd runs a 10 MiB cache, so offsets spread over many GiB miss it).
 * Read-only by construction: the device is opened O_RDONLY and never written.
 *
 * Build (QNX 6.6 toolchain):
 *   . tools/env.sh
 *   $QNX_HOST/usr/bin/arm-unknown-nto-qnx6.6.0eabi-gcc \
 *       -mcpu=cortex-a9 -mfpu=neon -marm -O2 -Wall -static \
 *       -o local/work/build103/qnx_disk tools/bench/qnx_disk.c
 * Run on the reference (QNX):
 *   /accounts/devuser/bin/qnx_disk
 */
#ifdef __QNX__
#ifndef _FILE_OFFSET_BITS
#define _FILE_OFFSET_BITS 64
#endif
#ifndef _LARGEFILE64_SOURCE
#define _LARGEFILE64_SOURCE 1
#endif
#endif
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __QNX__
#include <sys/neutrino.h>
#include <sys/syspage.h>
extern ssize_t pread64(int fd, void *buf, size_t len, off64_t off);
#endif

#define DEV "/dev/hd0"
#define SECTOR 512

static double now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static uint64_t rng_state = 0x9e3779b97f4a7c15ull;
static uint64_t xr(void)
{
	uint64_t x = rng_state;
	x ^= x << 13;
	x ^= x >> 7;
	x ^= x << 17;
	return rng_state = x;
}

static int pin_cpu(int c)
{
#ifdef __QNX__
	return ThreadCtl(_NTO_TCTL_RUNMASK, (void *)(uintptr_t)(1ul << c));
#else
	(void)c;
	return 0;
#endif
}

static int read_at(int fd, void *buf, size_t len, uint64_t off)
{
	size_t done = 0;
#ifdef __QNX__
	while (done < len) {
		ssize_t n = pread64(fd, (char *)buf + done, len - done, (off64_t)off + done);
		if (n <= 0)
			return -1;
		done += (size_t)n;
	}
	return 0;
#else
	if (lseek(fd, (off_t)off, SEEK_SET) < 0)
		return -1;
	while (done < len) {
		ssize_t n = read(fd, (char *)buf + done, len - done);
		if (n <= 0)
			return -1;
		done += (size_t)n;
	}
	return 0;
#endif
}
static void seq_read(const char *label, uint64_t off, size_t total, size_t chunk)
{
	int fd = open(DEV, O_RDONLY);
	unsigned char *buf;
	size_t done = 0;
	double t0, dt;
	if (fd < 0) {
		printf("seq %s: open %s: %d (%s)\n", label, DEV, errno, strerror(errno));
		return;
	}
	buf = malloc(chunk);
	if (!buf) { close(fd); return; }
	t0 = now_ms();
	while (done < total) {
		size_t n = (total - done < chunk) ? total - done : chunk;
		if (read_at(fd, buf, n, off + done) < 0) {
			printf("seq %s: read error at +%lu: %d (%s)\n", label,
			       (unsigned long)(done >> 20), errno, strerror(errno));
			break;
		}
		done += n;
	}
	dt = now_ms() - t0;
	printf("seq %s %lu MiB @ off %lu MiB: %.2f MB/s (%.1f ms)\n", label,
	       (unsigned long)(total >> 20), (unsigned long)(off >> 20),
	       (double)done / 1e6 / (dt / 1000.0), dt);
	free(buf);
	close(fd);
}

struct rjob {
	uint64_t base, span;
	int count, cpu;
	unsigned char buf[4096];
	int rc;
	int err;
	unsigned long fail_mib;
	unsigned long long fail_off;
};

static void *rworker(void *p)
{
	struct rjob *j = p;
	int fd, i;
	j->rc = 0;
	if (j->cpu >= 0) pin_cpu(j->cpu);
	fd = open(DEV, O_RDONLY);
	if (fd < 0) { j->rc = -1; j->err = errno; return NULL; }
	for (i = 0; i < j->count; i++) {
		uint64_t off = j->base + (xr() % (j->span / 4096)) * 4096;
		if (read_at(fd, j->buf, 4096, off) < 0) {
			j->rc = -1;
			j->err = errno;
			j->fail_mib = (unsigned long)(off >> 20);
			j->fail_off = (unsigned long long)off;
			break;
		}
	}
	close(fd);
	return NULL;
}

static void rnd_read(int count, uint64_t base, uint64_t span, int threads, int cpu0)
{
	struct rjob j[4];
	pthread_t th[4];
	int i;
	double t0, dt;
	for (i = 0; i < threads; i++) {
		memset(&j[i], 0, sizeof j[i]);
		j[i].base = base;
		j[i].span = span;
		j[i].count = count / threads;
		j[i].cpu = (cpu0 < 0) ? -1 : (cpu0 + i) % 2;
	}
	t0 = now_ms();
	for (i = 0; i < threads; i++)
		pthread_create(&th[i], NULL, rworker, &j[i]);
	for (i = 0; i < threads; i++)
		pthread_join(th[i], NULL);
	dt = now_ms() - t0;
	int ok = 1, i2;
	for (i2 = 0; i2 < threads; i2++) {
		if (j[i2].rc) {
			ok = 0;
			printf("rand thread %d failed errno=%d off=%lu MiB+%lu\n", i2, j[i2].err,
			       j[i2].fail_mib, (unsigned long)(j[i2].fail_off & 0xFFFFF));
		}
	}
	if (!ok) {
		printf("rand 4K %d threads: read error\n", threads);
		return;
	}
	printf("rand 4K %d thread(s), %d reads over %lu MiB: %.1f IOPS (%.2f MB/s, avg %.3f ms)\n",
	       threads, (count / threads) * threads,
	       (unsigned long)(span >> 20),
	       (count / threads) * threads / (dt / 1000.0),
	       (double)(count / threads) * 4096 * threads / 1e6 / (dt / 1000.0),
	       dt / (count / threads));
}

static void peek(int fd, uint64_t off)
{
	unsigned char b[16];
	if (read_at(fd, b, sizeof b, off) < 0) {
		printf("peek %lu MiB: errno %d\n", (unsigned long)(off >> 20), errno);
		return;
	}
	printf("peek %lu MiB: %02x %02x %02x %02x %02x %02x %02x %02x\n",
	       (unsigned long)(off >> 20), b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]);
}

int main(void)
{
	int ncpu = 1;
	int pfd;
#ifdef __QNX__
	ncpu = _syspage_ptr->num_cpu;
#endif
	printf("qnx_disk: %s, cpus %d (read-only)\n", DEV, ncpu);
	pfd = open(DEV, O_RDONLY);
	if (pfd >= 0) {
		peek(pfd, 0);
		peek(pfd, 1ull << 30);
		peek(pfd, 8ull << 30);
		peek(pfd, 16ull << 30);
		close(pfd);
	}
	/* Sequential, cold-ish: 64 MiB at 1 GiB and 256 MiB at 8 GiB (both far
	 * from the running OS area and beyond the 10 MiB block cache). */
	seq_read("64M", 1ull << 30, 64ull << 20, 512 * 1024);
	seq_read("256M", 8ull << 30, 256ull << 20, 512 * 1024);
	/* Random 4K reads over a 16 GiB window (2 GiB..18 GiB). */
	rnd_read(4096, 2ull << 30, 16ull << 30, 1, 0);
	rnd_read(4096, 2ull << 30, 16ull << 30, 2, 0);
	rnd_read(4096, 2ull << 30, 16ull << 30, 4, 0);
	return 0;
}
