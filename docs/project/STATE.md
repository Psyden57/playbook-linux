# Current state

## Current state — 2026-11-29 (session 89)

**Bench at the session-89 close (measured on the unit).**

| item | value |
|---|---|
| OS | Linux **7.3.3**, `Nura edge` — **not** TabletOS.  No restore required |
| region 0 | **`0x02C1DDC2`** — no flash this session. Recomputed here from `boot/chainloader/kernel.img`: 10 450 520 B, sha256 `70474c01…`, magic `0xD7C82D1F`, `zlib.crc32(img[:-4])` = `0x02C1DDC2` = the file's own `end-4` |
| region 1 | sha256 **`20a5edd3a791a37ef5e6ab9a50d1c83f8967d8257ed76c9fe23a318d4b887422`** — re-read from media this session (`dd if=/dev/mmcblk1 bs=1M skip=656 count=64 \| sha256sum`) |
| hd3 | the session-71 rebake `5d3eac8f…` at `0x4915`, 62.5 G, `/dev/loop0` ext4 rw |
| `BOOTCTR_FCTRY` | **`0x2c`** (`pbrpmb: topup: 0x2c >= threshold 0x1e, no write`) — health check only; `/init` tops it up |
| CPU | `nproc` 2, PID 1 affinity mask `3` |
| GPU | `56000000.gpu` bound to **`pvrsrvkm`** (the closed driver), `card1`/`renderD129`; desktop on the **SGX540** (`epitaph: GL renderer "PowerVR SGX 540"`), 0 `PVR_K:(Error)`, 0 DSI errors |
| module | **patched** `pvrsrvkm_omap4_sgx540_120.ko` md5 **`1b56156591cf0d10a54b4cced306b94c`** (349 288 B) + `drm_dma_helper`; the **stock** module is kept on the unit as `…ko.stock-0x56e` (`56eac1ba…`) |
| modprobe.d | `powervr-closed.conf` = `blacklist powervr_sgx` + `install powervr_sgx /bin/false`; `powervr-sgx-opts.conf` unchanged; **`powervr-open.conf` is gone** |
| net | `usb0` `169.254.0.1/16` UP, dropbear running. `wlan0` is DHCP and was **down/unassociated** at the close — read it |
| panel | `card0-LVDS-1` connected, dpms `On`, `bl_power` 0 |
| battery | `Full` 100 %, 4.151 V |
| user state | Kumo **not** running (it was stopped by a reboot, never a kill, trap 367) |

**Device-side files deployed this session:** the patched GPU module
(`1b561565…`, above) and its backup `…ko.stock-0x56e`; the rest (probes) are in
`/tmp`, which is on the ext4 (trap 354).

**THE CLOSED POWERVR STACK IS UNPARKED AND RENDERS** (session 89).  All three
desktop clients (`catacomb`, `epitaph`, `tabula`) map `pvr_dri.so` +
`libGLESv2_PVR_MESA` with **no** `swrast`/`llvmpipe`/`softpipe`; a full 1024×585
frame draws in `render=` 0.4–1.4 ms; GEM 15 objects / 31.5 MiB with the largest
object 2 457 600 B (1.00× a frame).  **No flash was spent.**  Unparking needed
**two** changes, not the "one file" the docs had recorded (DECISIONS §140,
trap 462): `/etc/modprobe.d/powervr-open.conf` **and** the DTB bootargs'
`modprobe.blacklist=pvrsrvkm_omap4_sgx540_120`.  The applied arrangement blocks
the **open** driver (`powervr-closed.conf`), so `/etc/modules` loads the closed
one first.  Rollback: delete `powervr-closed.conf`, recreate
`powervr-open.conf` with `install pvrsrvkm_omap4_sgx540_120 /bin/false`,
`reboot -f`.

**THE APP-WIDE dma-buf FIX LANDED IN THE KERNEL DRIVER.**  The pvr `drm_driver`
advertised only `DRIVER_RENDER`: no `DRIVER_GEM`, no `.dumb_create`, no
`.gem_prime_*`.  DRM core therefore returned `-EOPNOTSUPP` for `CREATE_DUMB`
**without setting errno**, and no buffer was exportable — the measurement behind
every `-1` this project chased (trap 464).  `kernel/vendor/patches/
0001-pvrsgx-gem-dumb-prime.patch` adds GEM, a 32bpp linear dumb allocator and
PRIME export/import.  **Measured on the unit:** `card1` `CREATE_DUMB` from −1 to
ok (pitch 4096, 2 457 600 B), PRIME fd=4 round-tripping to handle 1, and
`gbm_bo_create` from *FAILED* to `plane_count=1 fd_for_plane0=5 gbm_bo_get_fd=6`.
`renderD129` is **unchanged** (the DDK refuses non-`RENDERING` usage on a render
node and allocates device memory for `RENDERING`).

**THE BROWSER IS STILL OPEN.**  The page stays gray because WPE's web process
takes its GBM device from `mainGBMDevice(NodeType::Render)` — `renderD129` —
and `WPE_DRM_DEVICE` moves only the main device.  Forcing Kumo onto `card1`
fetched the page but left it gray **and wedged the compositor** in
`LinuxEventObjectWait` (0 DSI/`PVR_K` errors), cleared by `reboot -f`.
**Three routes remain, all permitted** (DECISIONS §141 — the **1.17 pvrports
userspace is a legitimate patch target**; the DDK **1.8** drop is not the code we
run): (1) make the web process allocate on the **primary** node (WPE-side,
now exportable); (2) make the **DDK userspace** produce an exportable buffer on a
render node (app-wide, including `renderD129`); (3) build WPE with
`-DENABLE_WPE_PLATFORM=OFF` (`PlatformDisplay::WPE`, no dma-buf at all).
**netsurf is not a substitute** (operator: modern pages do not load).
