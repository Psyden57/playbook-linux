/*
 * membw.c - memory-hierarchy bandwidth / latency probe for the PlayBook.
 *
 * Session 65 measured 400 MHz LPDDR2-800 (theoretical ~3.2 GB/s) but only
 * ~0.4-0.6 GB/s sequential reads (flat across streams and cores) and ~2 GB/s
 * writes.  This probe repeats it with a proper streaming kernel (independent
 * accumulators, compiler-vectorised), across sizes so the cache hierarchy is
 * visible, plus a pointer-chase latency and a 2-thread arm.
 *
 * Build (musl, for the unit):
 *   . tools/env.sh
 *   $MUSL_CC -O2 -pthread -o /tmp/membw tools/bench/membw.c
 * Run on the unit, pinned to one CPU:
 *   taskset -c 0 /tmp/membw
 */
#define _GNU_SOURCE
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif
#include <pthread.h>
#include <sched.h>
#ifdef __QNX__
#include <sys/neutrino.h>
#include <sys/syspage.h>
#endif
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int g_ncpu = 1;

static void pin_cpu(int c)
{
#ifdef __QNX__
	ThreadCtl(_NTO_TCTL_RUNMASK, (void *)(uintptr_t)(1ul << c));
#else
	cpu_set_t set;
	CPU_ZERO(&set);
	CPU_SET(c, &set);
	sched_setaffinity(0, sizeof set, &set);
#endif
}

static void unpin_cpu(void)
{
#ifdef __QNX__
	unsigned long mask = (g_ncpu > 0 && g_ncpu < 32) ? ((1ul << g_ncpu) - 1) : ~0ul;
	ThreadCtl(_NTO_TCTL_RUNMASK, (void *)(uintptr_t)mask);
#else
	cpu_set_t all;
	CPU_ZERO(&all);
	CPU_SET(0, &all);
	CPU_SET(1, &all);
	sched_setaffinity(0, sizeof all, &all);
#endif
}

static double now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static unsigned cpu_khz(int c)
{
	char p[80];
	FILE *f;
	unsigned v = 0;
	snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq", c);
	f = fopen(p, "r");
	if (f) { if (fscanf(f, "%u", &v) != 1) v = 0; fclose(f); }
	return v;
}

/* ---------------------------------------------------------------- kernels */

#define CLOBBER(p) __asm__ __volatile__("" : "+r"(p) : : "memory")
#define NOINLINE __attribute__((noinline))

/* keep a timed arm honest: a zero/negative interval is a measurement failure */
static double gbs(size_t bytes, double ms)
{
	if (!(ms > 0.0)) return -1.0;
	return bytes / ms / 1e6;
}

NOINLINE uint64_t read_sum(const uint32_t *a, size_t n)
{
	/* 32-bit accumulators: 64-bit ones double the register pressure on
	 * 32-bit ARM and spill, which would understate the memory rate */
	uint32_t s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0;
	size_t i;
	for (i = 0; i + 8 <= n; i += 8) {
		s0 += a[i + 0]; s1 += a[i + 1]; s2 += a[i + 2]; s3 += a[i + 3];
		s4 += a[i + 4]; s5 += a[i + 5]; s6 += a[i + 6]; s7 += a[i + 7];
	}
	for (; i < n; i++) s0 += a[i];
	return (uint64_t)s0 + s1 + s2 + s3 + s4 + s5 + s6 + s7;
}

NOINLINE uint64_t read_8stream(const uint32_t *a, size_t n)
{
	size_t stride = n / 8, i;
	uint64_t s = 0, s1 = 0, s2 = 0, s3 = 0;
	for (i = 0; i + 1 < stride; i += 2) {
		s  += a[i] + a[i + stride] + a[i + 2 * stride] + a[i + 3 * stride];
		s1 += a[i + 4 * stride] + a[i + 5 * stride] + a[i + 6 * stride] + a[i + 7 * stride];
		s2 += a[i + 1] + a[i + 1 + stride];
		s3 += a[i + 1 + 2 * stride] + a[i + 1 + 3 * stride];
	}
	return s + s1 + s2 + s3;
}

/* 64-bit loads (LDRD) with four chains */
NOINLINE uint64_t read_64(const uint32_t *a, size_t n)
{
	const uint64_t *q = (const uint64_t *)a;
	size_t m = n / 2, i;
	uint64_t s0 = 0, s1 = 0, s2 = 0, s3 = 0;
	for (i = 0; i + 4 <= m; i += 4) {
		s0 += q[i]; s1 += q[i + 1]; s2 += q[i + 2]; s3 += q[i + 3];
	}
	return s0 + s1 + s2 + s3;
}

/* 128-bit NEON loads with two accumulators */
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
NOINLINE uint64_t read_neon(const uint32_t *a, size_t n)
{
	uint32x4_t acc0 = vdupq_n_u32(0), acc1 = vdupq_n_u32(0);
	size_t i;
	for (i = 0; i + 8 <= n; i += 8) {
		acc0 = vaddq_u32(acc0, vld1q_u32(a + i));
		acc1 = vaddq_u32(acc1, vld1q_u32(a + i + 4));
	}
	uint32_t t[4];
	vst1q_u32(t, vaddq_u32(acc0, acc1));
	return (uint64_t)t[0] + t[1] + t[2] + t[3];
}
#else
NOINLINE uint64_t read_neon(const uint32_t *a, size_t n)
{
	return read_sum(a, n);
}
#endif

NOINLINE uint64_t read_pf(const uint32_t *a, size_t n, size_t dist_bytes)
{
	/* NEON stream with a software PLD `dist_bytes` ahead. */
	const uint32_t *p = a;
	const uint32_t *end = a + (n & ~15u);
	uint32_t out = 0, d = (uint32_t)dist_bytes;
	__asm__ __volatile__(
		".arm\n"
		"vmov.i32 q0, #0\n"
		"vmov.i32 q5, #0\n"
		"add r3, %0, %3\n"
		"b 2f\n"
		"1:\n"
		"pld [r3]\n"
		"add r3, r3, #64\n"
		"vld1.32 {q1}, [%0]!\n"
		"vld1.32 {q2}, [%0]!\n"
		"vld1.32 {q3}, [%0]!\n"
		"vld1.32 {q4}, [%0]!\n"
		"vadd.i32 q0, q0, q1\n"
		"vadd.i32 q5, q5, q2\n"
		"vadd.i32 q0, q0, q3\n"
		"vadd.i32 q5, q5, q4\n"
		"2:\n"
		"cmp %0, %1\n"
		"blo 1b\n"
		"vadd.i32 q0, q0, q5\n"
		"vadd.i32 d0, d0, d1\n"
		"vpadd.i32 d0, d0, d0\n"
		"vpadd.i32 d0, d0, d0\n"
		"vmov.32 %2, d0[0]\n"
		: "+r"(p), "+r"(end), "+r"(out), "+r"(d)
		:
		: "r3", "q0", "q1", "q2", "q3", "q4", "q5", "cc", "memory");
	uint64_t s = out;
	while (p < a + n) s += *p++;
	return s;
}

/* Hand-written load loops.  GCC's C loop puts all loads through one temp
 * register, which on the in-order Cortex-A9 serialises every load behind
 * the previous one (MLP = 1).  LDMIA into 8 distinct registers and a NEON
 * block with 4 distinct load quads let the core overlap cache-line fills. */
#if defined(__arm__)
NOINLINE uint64_t read_arm(const uint32_t *a, size_t n)
{
	const uint32_t *p = a;
	size_t m = n & ~7u;
	const uint32_t *end = a + m;
	uint32_t acc0 = 0, acc1 = 0;
	__asm__ __volatile__(
		".arm\n"
		"push {r4-r11}\n"
		"b 2f\n"
		"1:\n"
		"ldmia %0!, {r4-r11}\n"
		"add %2, %2, r4\n"
		"add %3, %3, r5\n"
		"add %2, %2, r6\n"
		"add %3, %3, r7\n"
		"add %2, %2, r8\n"
		"add %3, %3, r9\n"
		"add %2, %2, r10\n"
		"add %3, %3, r11\n"
		"2:\n"
		"cmp %0, %1\n"
		"blo 1b\n"
		"pop {r4-r11}\n"
		: "+r"(p), "+r"(end), "+r"(acc0), "+r"(acc1)
		:
		: "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "cc", "memory");
	uint64_t s = (uint64_t)acc0 + acc1;
	for (; p < a + n; p++) s += *p;
	return s;
}

NOINLINE uint64_t read_arm_neon(const uint32_t *a, size_t n)
{
	const uint32_t *p = a;
	size_t m = n & ~15u;
	const uint32_t *end = a + m;
	uint32_t out = 0;
	__asm__ __volatile__(
		".arm\n"
		"vmov.i32 q0, #0\n"
		"vmov.i32 q5, #0\n"
		"b 2f\n"
		"1:\n"
		"vld1.32 {q1}, [%0]!\n"
		"vld1.32 {q2}, [%0]!\n"
		"vld1.32 {q3}, [%0]!\n"
		"vld1.32 {q4}, [%0]!\n"
		"vadd.i32 q0, q0, q1\n"
		"vadd.i32 q5, q5, q2\n"
		"vadd.i32 q0, q0, q3\n"
		"vadd.i32 q5, q5, q4\n"
		"2:\n"
		"cmp %0, %1\n"
		"blo 1b\n"
		"vadd.i32 q0, q0, q5\n"
		"vadd.i32 d0, d0, d1\n"
		"vpadd.i32 d0, d0, d0\n"
		"vpadd.i32 d0, d0, d0\n"
		"vmov.32 %2, d0[0]\n"
		: "+r"(p), "+r"(end), "+r"(out)
		:
		: "q0", "q1", "q2", "q3", "q4", "q5", "cc", "memory");
	uint64_t s = out;
	for (; p < a + n; p++) s += *p;
	return s;
}
/* 12 distinct load quads (192 B) in flight per iteration: the most a Cortex-A9
 * NEON register file allows without software pipelining.  If bandwidth scales
 * with this, the limit is MLP; if not, the memory path itself is serialised. */
NOINLINE uint64_t read_arm_neon12(const uint32_t *a, size_t n)
{
	const uint32_t *p = a;
	const uint32_t *end = a + (n & ~47u);
	uint32_t out = 0;
	__asm__ __volatile__(
		".arm\n"
		"vmov.i32 q0, #0\n" "vmov.i32 q1, #0\n" "vmov.i32 q2, #0\n" "vmov.i32 q3, #0\n"
		"b 2f\n"
		"1:\n"
		"vld1.32 {q4}, [%0]!\n"  "vld1.32 {q5}, [%0]!\n"
		"vld1.32 {q6}, [%0]!\n"  "vld1.32 {q7}, [%0]!\n"
		"vld1.32 {q8}, [%0]!\n"  "vld1.32 {q9}, [%0]!\n"
		"vld1.32 {q10}, [%0]!\n" "vld1.32 {q11}, [%0]!\n"
		"vld1.32 {q12}, [%0]!\n" "vld1.32 {q13}, [%0]!\n"
		"vld1.32 {q14}, [%0]!\n" "vld1.32 {q15}, [%0]!\n"
		"vadd.i32 q0, q0, q4\n"  "vadd.i32 q1, q1, q5\n"
		"vadd.i32 q2, q2, q6\n"  "vadd.i32 q3, q3, q7\n"
		"vadd.i32 q0, q0, q8\n"  "vadd.i32 q1, q1, q9\n"
		"vadd.i32 q2, q2, q10\n" "vadd.i32 q3, q3, q11\n"
		"vadd.i32 q0, q0, q12\n" "vadd.i32 q1, q1, q13\n"
		"vadd.i32 q2, q2, q14\n" "vadd.i32 q3, q3, q15\n"
		"2:\n"
		"cmp %0, %1\n"
		"blo 1b\n"
		"vadd.i32 q0, q0, q1\n"
		"vadd.i32 q2, q2, q3\n"
		"vadd.i32 q0, q0, q2\n"
		"vadd.i32 d0, d0, d1\n"
		"vpadd.i32 d0, d0, d0\n"
		"vpadd.i32 d0, d0, d0\n"
		"vmov.32 %2, d0[0]\n"
		: "+r"(p), "+r"(end), "+r"(out)
		:
		: "q0", "q1", "q2", "q3", "q4", "q5", "q6", "q7", "q8", "q9", "q10", "q11",
		  "q12", "q13", "q14", "q15", "cc", "memory");
	uint64_t s = out;
	while (p < a + n) s += *p++;
	return s;
}
#else
#define read_arm read_sum
#define read_arm_neon read_sum
#define read_arm_neon12 read_sum
NOINLINE uint64_t read_pf(const uint32_t *a, size_t n, size_t dist_bytes)
{
	size_t i;
	uint64_t s = 0;
	(void)dist_bytes;
	for (i = 0; i < n; i++) s += a[i];
	return s;
}
#endif

/* --------------------------------------------------------------- 2 threads */

struct job { const uint32_t *a; size_t n; uint64_t sum; double ms; volatile int *go; int cpu; };
static void *worker(void *p)
{
	struct job *j = p;
	if (j->cpu >= 0) pin_cpu(j->cpu);
	while (!*j->go) sched_yield();
	double t0 = now_ms();
	j->sum = read_sum(j->a, j->n);
	j->ms = now_ms() - t0;
	return NULL;
}

/* n threads each reading its own slice of the buffer for `bytes` total;
 * returns the aggregate GB/s over the wall time.  If it does not rise with
 * n, the read path is shared/serialised, not per-core MLP-limited. */
static double thread_agg(int nthreads, uint32_t *a, size_t bytes)
{
	enum { MAXT = 8 };
	struct job j[MAXT];
	pthread_t th[MAXT];
	volatile int go = 0;
	size_t per = bytes / nthreads / 4;
	int i;
	/* the main thread was pinned to CPU0 above; threads inherit the mask,
	 * so lift it here — otherwise every "thread" is on one core */
	unpin_cpu();
	for (i = 0; i < nthreads; i++) {
		j[i] = (struct job){ a + i * per, per, 0, 0, &go, i % (g_ncpu > 1 ? 2 : 1) };
		if (pthread_create(&th[i], NULL, worker, &j[i]) != 0) return 0;
	}
	double t0 = now_ms();
	go = 1;
	for (i = 0; i < nthreads; i++) pthread_join(th[i], NULL);
	double dt = now_ms() - t0;
	return gbs((size_t)nthreads * per * 4, dt);
}

/* -------------------------------------------------------------- pointer chase */

/* Explicit 32-bit xorshift: the permutation must not depend on libc's rand()
 * (QNX's RAND_MAX is 32767, which biased the shuffle; trap 532). */
static uint32_t g_rng;
static uint32_t chase_fp;

static uint32_t rnd32(void)
{
	uint32_t x = g_rng;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	g_rng = x;
	return x;
}

static uint32_t *make_chase(size_t n)
{
	uint32_t *p = malloc(n * sizeof(uint32_t));
	uint32_t *idx = malloc(n * sizeof(uint32_t));
	size_t i;
	if (!p || !idx) { free(p); free(idx); return NULL; }
	for (i = 0; i < n; i++) idx[i] = i;
	g_rng = 0x1234567u;
	for (i = n - 1; i > 0; i--) { /* shuffle the visit order */
		size_t j = (uint64_t)rnd32() * (i + 1) >> 32;
		uint32_t t = idx[i]; idx[i] = idx[j]; idx[j] = t;
	}
	chase_fp = 0x811c9dc5u;
	for (i = 0; i < n; i++) chase_fp = (chase_fp ^ idx[i]) * 16777619u;
	/* idx is the visit order; link each node to the next, last back to first */
	for (i = 0; i + 1 < n; i++) p[idx[i]] = idx[i + 1];
	p[idx[n - 1]] = idx[0];
	free(idx);
	return p;
}

static double chase_ns(volatile uint32_t *p, size_t n, size_t steps)
{
	size_t i = 0, k;
	(void)n; /* the links are built inside [0,n): no modulo (a software
		    divide on Cortex-A9 would dominate the measurement) */
	double t0 = now_ms();
	for (k = 0; k < steps; k++) i = p[i];
	double ms = now_ms() - t0;
	return ms * 1e6 / steps + (i == 0xffffffff ? 1 : 0);
}

/* repeat a timed read until at least 64 MiB has been touched, time the whole
 * run (aggregate, not best-of -- a single jittery rep must not win); the
 * memory clobber stops the compiler from hoisting the loop across repetitions */
typedef uint64_t (*read_fn)(const uint32_t *, size_t);
static double time_read(read_fn fn, uint32_t *a, size_t bytes)
{
	int reps = (int)((64u << 20) / bytes), r;
	uint64_t s = 0;
	if (reps < 4) reps = 4;               /* never time a single cold pass */
	if (reps > 4096) reps = 4096;
	double t0 = now_ms();
	for (r = 0; r < reps; r++) {
		s += fn(a, bytes / 4);
		__asm__ __volatile__("" : : "r"(a) : "memory");
	}
	double dt = now_ms() - t0;
	__asm__ __volatile__("" : : "r"(s) : "memory");
	return gbs((size_t)reps * bytes, dt);
}

static double time_memset(uint32_t *b, size_t bytes)
{
	int reps = (int)((64u << 20) / bytes), r;
	if (reps < 4) reps = 4;
	if (reps > 4096) reps = 4096;
	double t0 = now_ms();
	for (r = 0; r < reps; r++) {
		memset(b, 0x5a, bytes);
		__asm__ __volatile__("" : : "r"(b) : "memory");
	}
	return gbs((size_t)reps * bytes, now_ms() - t0);
}

static double time_read_pf(const uint32_t *a, size_t bytes, size_t dist)
{
	int reps = (int)((64u << 20) / bytes), r;
	uint64_t s = 0;
	if (reps < 4) reps = 4;
	if (reps > 4096) reps = 4096;
	double t0 = now_ms();
	for (r = 0; r < reps; r++) {
		s += read_pf(a, bytes / 4, dist);
		__asm__ __volatile__("" : : "r"(a) : "memory");
	}
	double dt = now_ms() - t0;
	__asm__ __volatile__("" : : "r"(s) : "memory");
	return gbs((size_t)reps * bytes, dt);
}
NOINLINE void store_loop(uint32_t *b, size_t n)
{
	size_t i;
	for (i = 0; i < n; i++) b[i] = 0x5a5a5a5a;
}

static double time_store(uint32_t *b, size_t bytes)
{
	int reps = (int)((64u << 20) / bytes), r;
	if (reps < 4) reps = 4;
	if (reps > 4096) reps = 4096;
	double t0 = now_ms();
	for (r = 0; r < reps; r++) {
		store_loop(b, bytes / 4);
		__asm__ __volatile__("" : : "r"(b) : "memory");
	}
	return gbs((size_t)reps * bytes, now_ms() - t0);
}

static double time_memcpy(uint32_t *b, uint32_t *a, size_t bytes)
{
	int reps = (int)((64u << 20) / bytes), r;
	if (reps < 4) reps = 4;
	if (reps > 4096) reps = 4096;
	double t0 = now_ms();
	for (r = 0; r < reps; r++) {
		memcpy(b, a, bytes);
		__asm__ __volatile__("" : : "r"(b) : "memory");
	}
	return gbs(2 * (size_t)reps * bytes, now_ms() - t0);
}

int main(void)
{
	static const size_t sizes[] = { 16 << 10, 128 << 10, 512 << 10, 1 << 20, 4 << 20, 16 << 20, 64 << 20 };
	enum { NS = sizeof sizes / sizeof sizes[0] };
	size_t maxn = sizes[NS - 1] / 4;
	uint32_t *a = malloc(maxn * sizeof(uint32_t));
	uint32_t *b = malloc(maxn * sizeof(uint32_t));
	size_t i;
	int si;

	if (!a || !b) return 1;
	for (i = 0; i < maxn; i++) { a[i] = (uint32_t)(i * 2654435761u); b[i] = 0; }
	/* pre-fault both buffers: a first-touch page fault inside a timed arm is
	 * not memory bandwidth */
	memset(a, 0x11, maxn * sizeof(uint32_t));
	memset(b, 0x22, maxn * sizeof(uint32_t));
#ifdef __QNX__
	g_ncpu = _syspage_ptr->num_cpu;
	printf("cpus %d (QNX, no cpufreq sysfs; main pinned to cpu0)\n", g_ncpu);
#else
	printf("cpu0 %u kHz, cpu1 %u kHz (main pinned to cpu0)\n", cpu_khz(0), cpu_khz(1));
#endif
	pin_cpu(0);
	printf("%7s %8s %8s %8s %8s %8s %8s %8s %8s %8s %8s\n", "size", "read", "ldrd", "neon", "8st", "arm", "asmneon", "nv12", "write", "copy", "2thr");
	for (si = 0; si < NS; si++) {
		size_t bytes = sizes[si], n = bytes / 4;
		double br = time_read(read_sum, a, bytes);
		double b64 = time_read(read_64, a, bytes);
		double bn = time_read(read_neon, a, bytes);
		double b8 = time_read(read_8stream, a, bytes);
		double ba = time_read(read_arm, a, bytes);
		double ban = time_read(read_arm_neon, a, bytes);
		double b12 = time_read(read_arm_neon12, a, bytes);
		double bw = time_memset(b, bytes);
		double bc = time_memcpy(b, a, bytes);
		double bt = 0;
		if (bytes >= (1 << 20)) {
			int rep;
			for (rep = 0; rep < 3; rep++) {
				volatile int go = 0;
				struct job j0 = { a, n / 2, 0, 0, &go, 0 }, j1 = { a + n / 2, n / 2, 0, 0, &go, 1 };
				pthread_t t0h, t1h;
				unpin_cpu();
				pthread_create(&t0h, NULL, worker, &j0);
				pthread_create(&t1h, NULL, worker, &j1);
				go = 1;
				pthread_join(t0h, NULL); pthread_join(t1h, NULL);
				double mx = j0.ms > j1.ms ? j0.ms : j1.ms;
				double gb = gbs(bytes, mx);
				if (gb > bt) bt = gb;
				pin_cpu(0);
			}
		}
		printf("%6luK %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f %8.2f\n", (unsigned long)(bytes / 1024), br, b64, bn, b8, ba, ban, b12, bw, bc, bt);
	}

	/* PLD lookahead sweep on the 64 MiB working set: how much MLP can the
	 * memory path give if the core asks for the lines further ahead? */
	{
		static const size_t dists[] = { 64, 128, 256, 512, 1024, 2048, 4096, 8192 };
		size_t di;
		printf("prefetch sweep (64 MiB, NEON + PLD):");
		for (di = 0; di < sizeof dists / sizeof dists[0]; di++)
			printf(" %zuB=%.2f", dists[di] / 1, time_read_pf(a, 64u << 20, dists[di]));
		printf(" GB/s\n");
	}

	/* thread scaling on a 64 MiB working set: shared or per-core limit? */
	{
		size_t bytes = 64u << 20;
		printf("read thread scaling (64 MiB): 1t %.2f  2t %.2f  4t %.2f  GB/s\n",
		       thread_agg(1, a, bytes), thread_agg(2, a, bytes), thread_agg(4, a, bytes));
	}

	/* dependent-load latency at each level: L1 (32 KiB), L2 (1 MiB),
	 * DRAM.  The chase is one cycle of chain-linked nodes and the loads are
	 * volatile, so this is pure latency, exactly one access at a time. */
	{
		static const size_t csizes[] = { 8 << 10, 32 << 10, 128 << 10, 256 << 10, 512 << 10, 1 << 20, 4 << 20, 64 << 20 };
		size_t ci;
		printf("chase shuffle: xorshift32 seed 0x1234567\n");
		for (ci = 0; ci < sizeof csizes / sizeof csizes[0]; ci++) {
			size_t n = csizes[ci] / 4;
			uint32_t *p = make_chase(n);
			if (!p) continue;
			size_t steps = (csizes[ci] <= (1 << 20)) ? (8u << 20) : (2u << 20);
			printf("chase %6luK: %6.1f ns/access (fp %08x)\n", (unsigned long)(csizes[ci] / 1024), chase_ns(p, n, steps), chase_fp);
			free(p);
		}
	}

	/* dependent integer ALU chain: 1 op per iteration, so it is latency */
	{
		uint32_t x = 1; uint64_t k; const uint64_t N = 100000000;
		double t0 = now_ms();
		for (k = 0; k < N; k++) x = x * 1664525u + 1013904223u;
		double dt = now_ms() - t0;
		printf("ALU dependent chain: %.1f Mops/s (%.2f ns/op), x=%u\n", N / dt / 1e3, dt * 1e6 / N, x);
	}
	free(a); free(b);
	return 0;
}
