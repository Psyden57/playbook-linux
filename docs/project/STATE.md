# Current state

## Current state — 2026-12-18 (session 105 close: the sequential-read gap is the PL310 `PREFETCH_CTRL` offset, fixed via the PPA 0x23 service; 7a-mem closed)

**The memory question is closed (session 105).**  The sequential-read A/B with
an explicit xorshift32 shuffle (`tools/bench/membw.c`) ran the same source/flags
on both OSes: the reference QNX (4 KiB pages) reads 0.35–0.44 GB/s with
`PREFETCH_CTRL` **`0x5`**, while Linux read 0.16 GB/s with `PREFETCH_CTRL`
**`0x0`**.  The HLOS monitor service `0x113` leaves `0xF60` unchanged on this
device; the reference writes it through the **PPA L2 POR service `0x23`**
(`OMAP4_PPA_L2_POR_INDEX`, `{1, value}` params).  Patch `0011` routes
`L310_PREFETCH_CTRL` through `omap_secure_dispatcher(0x23, …)` and `&L2` sets
`arm,prefetch-offset = <5>`.  r25 reads back `PREF=0x5`, and `membw` 64 MiB
reads **0.35–0.36 GB/s** (was 0.16), matching the reference; fair-shuffle
latency ~272 ns at 64 MiB on Linux vs ~221 ns QNX (same class; the 47 ns was
the session-104 shuffle artifact).  Cortex-A9 ACTLR was not captured on the
reference and is not needed to explain the read arm.

**Hardware buttons, SGX 307.2 MHz, BMA150 IIO** (session 104) are unchanged:
`gpio-keys` event1 (`KEY_VOLUMEDOWN/PLAYPAUSE/VOLUMEUP`), `twl4030_pwrbutton`
event2 (`KEY_POWER`, polarity fix in patch `0003`); `dpll_per_ck` 768 MHz,
`sgx_clk_mux` 307.2 MHz; `bma180` IIO at `3-0038`, HMC5883L `-x,-y,z`.

**hd3 was restored from the session-105 save, with a caveat.**  After the
oracle boot `restore-linux.signed` put back the r10 image and the base
`rootfs-cheip5.img`; the saved root was streamed back over raw TCP and extracted
with the unit's BusyBox tar.  Regular files/dirs verified 25,749/25,749, but
BusyBox tar dropped 435 symlinks and 557/558 hardlinks (all skipped symlinks at
archive offset ≥ 2,793,165,824 B); both link sets were recreated from the
archive's link table and verified (1541 symlinks, 558 hardlinks).  The restore
tar itself raised the count to 7.2 GB; deleting it (and the temporary scripts)
left the root at **4.9 GB**, matching session 104.
**Operator direction: do not rely on an hd3 backup; rebuild the hd3 rootfs
image correctly instead** (ROADMAP `7a-hd3-image`, DECISIONS §162).

**Bench at the session-105 close — measured from media/unit this session.**

| item | value |
|---|---|
| OS | **Linux `7.3.3 #26-winchester SMP`** (r25), clean `ui=cheip`; shell Skia `exp9` (`d041e4cc…`) on `linuxkms-skia-opengl` (GPU) |
| region 0 | crc **`0x80009960`** (r25 image `0xA34914` B; media trailer `60 99 00 80`; sha256 `f0531002fa7c1c135fbb85e1768e7a9b0ec6c18c296db4268824a1a61b6b5ded`) |
| region 1 | sha256 **`3662f2623d71e2b15ea6a86a5918c0f0403d98370e4bb7d7590a38461e97b462`** (unchanged) |
| hd3 | restored session-105 `cheip5` content (files/dirs/links verified); 4.9 GB used; modules = r13 tree + r14 `twl4030-pwrbutton.ko`; only `/root/membw-linux` added as a bench file |
| `BOOTCTR_FCTRY` | **`0x2f`** at the last boot (`/init` tops up below `0x1e`) |
| `wlan0` | up, `-33 dBm` (network at `192.168.0.232/24` in earlier state) |
| net | **SSH `169.254.0.1`** (the `tools/pbssh.sh` address; dropbear on the live NCM `usb1`), host `169.254.0.2/16` + `172.16.42.2/24` on `enp8s0f3u1i2`; Cheip's own USB link is `172.16.42.1/24`; gadget `1d6b:0104`; ACM `/dev/ttyACM0` |
| panel / touch | panel connected; `cheip-shell` running; input `event0`–`event2` |
| battery | `bq27541-0` Full, 100 %, 4.017 V; `isl9519` + `twl6030_usb` Charging/online (4.56 V) |
| SGX/DRM | `dpll_per_ck` 768, `sgx_clk_mux` **307.2 MHz**; `pvrsrvkm` 1.17@4948957 |
| memory | `ddrphy_ck` 400, L3 200; PL310 `PREFETCH_CTRL` **`0x5`** (PPA 0x23 path); 64 MiB read **0.35 GB/s** (was 0.16), PLD sweep 0.45–0.48; chase ~272 ns (64 MiB, fair shuffle) |
| storage | eMMC 8-bit HS 52 MHz: ~30 MB/s sequential, ~870 random 4K IOPS |
| buttons | `gpio-keys` event1, `twl4030_pwrbutton` event2 |
| sensors | `bma150` IIO (`-45, 1, 233`, scale 0.002452), `mpu3050`, `hmc5883l` (`-x,-y,z`), `cm3217` |

**No restore is needed.**  The unit is on the r25 Linux image and boots; raw
evidence and built binaries live in `local/work/build105/`.  The running r25
image predates the wrap-up canonical `0001` DTS-comment sync (comment-only; the
DTB/kernel are unchanged, and `0011` is byte-identical to the built one).
Fallbacks (gitignored): `local/work/build105/r25/kernel.img` (`0x80009960`,
current), `local/work/build105/r24/kernel.img` (`0x3B21D3EA`), and the
session-104 images in `local/work/build104/r23/kernel.img` (`0x655B2CCA`),
r21 `0x3C311F04`, r20 `0xF0BC74AF`, r19 `0x214AE209`, r18 `0x609A85B8`, r16
`0x90D7E705`, r15 `0x31ED58E4`, r14 `0x3D374560`, r13 `0x6FCB616C`, r12
`0x35930518`, r11 `0xE7BCDFF2`, and `kernel-r10-prev.img` (`0x25A28CD3`).

**Next step:** see `HANDOFF.md` §3.  The operator direction for the next
session is to **rebuild the hd3 rootfs image properly** (not restore from a
backup; DECISIONS §162) and continue the open roadmap items (GPU/UI, browser,
packaging, sensors/peripherals).
