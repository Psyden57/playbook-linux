/*
 * qnx_sensor.c - read N samples from a QNX sensor-services device node.
 *
 * The reference's /dev/sensor/<name> resource manager returns 96-byte packet
 * samples: u32 len(0x60), u32 type, u32 ?, u32 flags, u64 timestamp_ns,
 * then three float payload values at offset 24 (accel/gravity in m/s^2, mag in
 * uT, gyro in rad/s; orientation carries a string instead).
 *
 * Build (QNX 6.6 toolchain):
 *   . tools/env.sh
 *   $QNX_HOST/usr/bin/arm-unknown-nto-qnx6.6.0eabi-gcc \
 *       -mcpu=cortex-a9 -mfpu=neon -marm -O2 -Wall -static \
 *       -o local/work/build103/qnx_sensor tools/bench/qnx_sensor.c
 * Run on the reference: /tmp/qnx_sensor /dev/sensor/mag 5
 */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	const char *dev = argc > 1 ? argv[1] : "/dev/sensor/accel";
	int count = argc > 2 ? atoi(argv[2]) : 3;
	int fd = open(dev, O_RDONLY);
	if (fd < 0) {
		printf("%s: open: %d (%s)\n", dev, errno, strerror(errno));
		return 1;
	}
	for (int i = 0; i < count; i++) {
		unsigned char b[96];
		ssize_t n = read(fd, b, sizeof b);
		if (n < (ssize_t)sizeof b) {
			printf("%s: read %ld: %d (%s)\n", dev, (long)n, errno, strerror(errno));
			break;
		}
		uint32_t len, type, flags;
		uint64_t ts;
		float f[3];
		memcpy(&len, b + 0, 4);
		memcpy(&type, b + 4, 4);
		memcpy(&flags, b + 12, 4);
		memcpy(&ts, b + 16, 8);
		memcpy(f, b + 24, 12);
		printf("%s: len=0x%x type=%u flags=0x%x ts=%llu f=(%.4f %.4f %.4f)",
		       dev, len, type, flags, (unsigned long long)ts, f[0], f[1], f[2]);
		if (type == 10 || (b[24] >= 'A' && b[24] <= 'Z'))
			printf(" str=%.16s", (char *)(b + 24));
		printf("\n");
	}
	close(fd);
	return 0;
}
