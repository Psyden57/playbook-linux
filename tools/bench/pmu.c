/*
 * pmu.c - count Cortex-A9 PMU events around two memory workloads.
 *
 * Why: the 64 MiB dependent-load latency (~280 ns) could be DRAM latency
 * with no memory-level parallelism, or a hardware page-table walk on every
 * new 4 KiB page (no THP in this kernel).  Counted events separate them:
 * a walk shows l1d_tlb_refill ~= one per access; MLP-limited DRAM shows
 * few TLB refills but many l1d_cache_refill and low ld_retired/cycle.
 *
 * Build: $MUSL_CC -O2 -o /tmp/pmu tools/bench/pmu.c
 * Run:   taskset -c 0 /tmp/pmu
 */
#define _GNU_SOURCE
#include <errno.h>
#include <linux/perf_event.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>

#define PMU_TYPE 10
enum { EV_L1D_REFILL = 0x03, EV_L1D_TLB = 0x05, EV_LD = 0x06, EV_CYC = 0x11 };

static int fds[4];

static int open_event(uint32_t type, uint32_t cfg)
{
	struct perf_event_attr pe;
	memset(&pe, 0, sizeof pe);
	pe.type = type;
	pe.size = sizeof pe;
	pe.config = cfg;
	pe.disabled = 1;
	return (int)syscall(__NR_perf_event_open, &pe, 0, -1, -1, 0);
}

static void pmu_init(void)
{
	int i;
	static const uint32_t raw[4] = { EV_L1D_REFILL, EV_L1D_TLB, EV_LD, EV_CYC };
	for (i = 0; i < 4; i++) {
		fds[i] = open_event(PMU_TYPE, raw[i]);
		if (fds[i] < 0) {
			fprintf(stderr, "raw type=%d cfg=0x%x: %s\n", PMU_TYPE, raw[i], strerror(errno));
			if (i == 3) fds[i] = open_event(PERF_TYPE_HARDWARE, PERF_COUNT_HW_CPU_CYCLES);
			else if (i == 2) fds[i] = open_event(PERF_TYPE_HARDWARE, PERF_COUNT_HW_INSTRUCTIONS);
		}
	}
}

static struct { uint64_t refill, tlb, ld, cyc; } last;

static void pmu_start(void)
{
	int i;
	for (i = 0; i < 4; i++) if (fds[i] >= 0) {
		int r1 = ioctl(fds[i], PERF_EVENT_IOC_RESET, 0), r2 = ioctl(fds[i], PERF_EVENT_IOC_ENABLE, 0);
		fprintf(stderr, "fd[%d]=%d reset=%d enable=%d\n", i, fds[i], r1, r2);
	}
}

static void pmu_stop(void)
{
	int i;
	uint64_t v[4] = { 0, 0, 0, 0 };
	for (i = 0; i < 4; i++) if (fds[i] >= 0) {
		ioctl(fds[i], PERF_EVENT_IOC_DISABLE, 0);
		ssize_t n = read(fds[i], &v[i], 8);
		if (n != 8) fprintf(stderr, "read fd[%d]=%zd errno=%d\n", i, n, errno);
	}
	last.refill = v[0]; last.tlb = v[1]; last.ld = v[2]; last.cyc = v[3];
}

static void report(const char *name, uint64_t ops)
{
	printf("%-26s cycles=%10llu ld=%9llu (%.1f%% of cyc)  L1refill=%9llu (%.3f/ld)  TLBrefill=%8llu (%.4f/ld)\n",
	       name, (unsigned long long)last.cyc, (unsigned long long)last.ld,
	       100.0 * (last.ld ? (double)last.ld / last.cyc : 0),
	       (unsigned long long)last.refill, last.ld ? (double)last.refill / last.ld : 0,
	       (unsigned long long)last.tlb, last.ld ? (double)last.tlb / last.ld : 0);
	(void)ops;
}

/* one line per dependent access, volatile so it stays one load per step */
static uint64_t chase(volatile uint32_t *p, size_t steps)
{
	size_t i = 0, k;
	for (k = 0; k < steps; k++) i = p[i];
	return i;
}

static uint32_t *make_chase(size_t n)
{
	uint32_t *p = malloc(n * 4), *idx = malloc(n * 4);
	size_t i;
	if (!p || !idx) exit(1);
	for (i = 0; i < n; i++) idx[i] = i;
	for (i = n - 1; i > 0; i--) { size_t j = (size_t)rand() % (i + 1); uint32_t t = idx[i]; idx[i] = idx[j]; idx[j] = t; }
	for (i = 0; i + 1 < n; i++) p[idx[i]] = idx[i + 1];
	p[idx[n - 1]] = idx[0];
	free(idx);
	return p;
}

static uint64_t seq(const uint32_t *a, size_t n)
{
	uint32_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;
	size_t i;
	for (i = 0; i + 4 <= n; i += 4) { s0 += a[i]; s1 += a[i + 1]; s2 += a[i + 2]; s3 += a[i + 3]; }
	return (uint64_t)s0 + s1 + s2 + s3;
}

int main(void)
{
	size_t big = (64u << 20) / 4, mid = (4u << 20) / 4;
	uint32_t *a = malloc(big * 4);
	size_t i;
	if (!a) return 1;
	memset(a, 0x33, big * 4);           /* pre-fault: no minor faults inside */
	pmu_init();
	unsigned long mask = 1;            /* CPU0 */
	sched_setaffinity(0, sizeof mask, (void *)&mask);

	pmu_start(); volatile uint64_t s = seq(a, big); pmu_stop();
	report("seq 64 MiB", big);
	fflush(stdout);

	uint32_t *c64 = make_chase(big);
	volatile uint32_t *v = c64;
	pmu_start(); uint64_t r = chase(v, 1u << 20); pmu_stop();
	report("chase 64 MiB (1 Mi)", 1u << 20);
	fflush(stdout);

	uint32_t *c4 = make_chase(mid);
	v = c4;
	pmu_start(); r += chase(v, 1u << 20); pmu_stop();
	report("chase 4 MiB (1 Mi)", 1u << 20);
	fflush(stdout);

	free(c4); free(c64); free(a);
	if (s == 0xdeadbeef && r == 0xdeadbeef) return 2;
	return 0;
}
