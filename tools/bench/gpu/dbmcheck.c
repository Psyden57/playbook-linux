/* dbmcheck.c — validate a libdbm's dumb-buffer allocation against omapdrm.
 *
 * Exercises the library's OWN dbm_device_create() -> dbm_buffer_create() path
 * (not a shim), then reads the kernel's own GEM record for the handle, so the
 * number reported is the size the kernel actually allocated.
 *
 * Needed because the pitch bug cannot be observed from the source alone: the
 * defect is an interaction between libdbm's width=1/height=<bytes> request and
 * omapdrm's 8-byte scanline-pitch alignment.  Validating against omapdrm tests
 * exactly the component that inflates the request, and needs neither the
 * closed pvr stack nor a GPU render.
 *
 * Usage: dbmcheck [bytes ...]
 * Env:   DBM_NODE   DRM node to open (default /dev/dri/renderD128, omapdrm —
 *                   the driver whose 8-byte pitch alignment is the defect).
 *        DBM_GEM    debugfs gem file (default /sys/kernel/debug/dri/0/gem).
 *        (default sizes are 2457600, 4096000, 1048576)
 * Exit: 0 if every allocation is 1.00x, 1 otherwise.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <gbm.h>
#include "dbm.h"

/* libdbm installs no public header upstream (dbm/Makefile.am installs only the
 * library), so the entry points are declared here from dbm.c's definitions. */
dbm_device *dbm_device_create(int fd);
void dbm_device_destroy(dbm_device *dev);
dbm_buffer *dbm_buffer_create(dbm_device *dev, uint32_t size, uint32_t flags);
void dbm_buffer_destroy(dbm_buffer *buf);

static const char *gem_path = "/sys/kernel/debug/dri/0/gem";

/* Read the kernel's own allocation total from debugfs ("Total N objects, M
 * bytes").  The per-object lines key on the GEM object NAME, not the handle a
 * caller holds, so the reliable measurement is the DELTA across one allocation
 * with the buffer still alive.  -1 if the file cannot be read.
 */
static long long
gem_total_bytes(void)
{
  FILE *f = fopen(gem_path, "r");
  char line[512];
  long long total = -1;

  if (!f)
    return -1;

  while (fgets(line, sizeof line, f)) {
    char *p = strstr(line, "Total ");
    if (p) {
      /* "Total 3 objects, 7700480 bytes" */
      p = strstr(p, ",");
      if (p)
        total = strtoll(p + 1, NULL, 10);
      break;
    }
  }
  fclose(f);
  return total;
}

int
main(int argc, char **argv)
{
  uint32_t want[8];
  int n = 0, i, rc = 0;
  int fd;
  dbm_device *dev;

  if (argc > 1) {
    for (i = 1; i < argc && n < 8; i++)
      want[n++] = (uint32_t)strtoul(argv[i], NULL, 0);
  } else {
    want[n++] = 2457600;   /* 1024x600x4 — the smallest frame */
    want[n++] = 4096000;   /* 1024x1000x4 */
    want[n++] = 1048576;   /* 1 MiB */
  }

  const char *node = getenv("DBM_NODE");
  const char *gp = getenv("DBM_GEM");

  if (!node || !*node)
    node = "/dev/dri/renderD128";   /* omapdrm */
  if (gp && *gp)
    gem_path = gp;

  fd = open(node, O_RDWR);
  if (fd < 0) {
    fprintf(stderr, "dbmcheck: open %s: %s\n", node, strerror(errno));
    return 2;
  }

  dev = dbm_device_create(fd);
  if (!dev) {
    fprintf(stderr, "dbmcheck: dbm_device_create(%s) failed: %s\n",
            node, strerror(errno));
    return 2;
  }

  printf("dbmcheck: node %s, gem %s\n", node, gem_path);
  printf("dbmcheck: %d request(s) through dbm_buffer_create()\n", n);

  for (i = 0; i < n; i++) {
    dbm_buffer *buf;
    long long before, after, delta;

    errno = 0;
    before = gem_total_bytes();
    buf = dbm_buffer_create(dev, want[i], 0);
    if (!buf) {
      printf("  %8u B  -> ERROR %s\n", want[i],
             errno ? strerror(errno) : "(no errno)");
      rc = 1;
      continue;
    }

    /* hold the buffer alive across the read: destroy only after measuring */
    after = gem_total_bytes();
    delta = after;
    if (after >= 0) {
      /* the delta is taken against a baseline captured before the allocation */
      delta = after - before;
    }

    if (before < 0 || after < 0) {
      printf("  %8u B  -> handle %u, size not read (%s unreadable)\n",
             want[i], buf->handle, gem_path);
      rc = 1;
    } else {
      printf("  %8u B  -> handle %u  kernel delta %lld  %.2fx  [%s]\n",
             want[i], buf->handle, delta, (double)delta / (double)want[i],
             (delta == (long long)want[i]) ? "OK" : "INFLATED");
      if (delta != (long long)want[i])
        rc = 1;
    }
    dbm_buffer_destroy(buf);
  }

  dbm_device_destroy(dev);
  close(fd);

  printf("dbmcheck: %s\n", rc ? "FAIL" : "PASS (every allocation 1.00x)");
  return rc;
}
