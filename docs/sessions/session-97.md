# Session 97 (absolute) — the clean stack associates; the "blocker" was a measurement window; Cheip's Lumia-global configs and version drift

> Numbering: absolute 97 = Linux-era 91 (see `NUMBERING.md`).

Date / span: 2026-12-11
Unit state at the end: clean pmbootstrap stack — r5 kernel on region 0
(`7.3.3 #6-winchester`, crc `0x8A551A42`, LoadEnd `0x80B16654` measured) +
`rootfs-cheip5.img` on hd3 (`ce71f4fe…`); `wlan0` connected to
`TeleCentro-AW` (`192.168.0.232`, -34 dBm); `BOOTCTR_FCTRY 0x2a`; battery
full (100 %, 3.917 V). Device fixes: `cheip-device-blackberry-playbook`
r3 + a patched `cheip-shell` (Wi-Fi retry). SSH at `172.16.42.1` (the host
must put `172.16.42.2/24` on `enp8s0f3u1i2`). **No restore needed.**

## Goal of this session

The inherited one job (HANDOFF §3): isolate why association fails in the
clean pmbootstrap stack, with the module-swap bisect as the prescribed
experiment. The operator later asked for the robustness fixes (device
package + shell retry) before the wrap-up.

## Confirmed (measured, read in a file, or seen on the bench)

* **The clean stack associates.** r5 (`#6-winchester`) + the cheip5 rootfs:
  after NetworkManager retried the activation (`nmcli --wait` attempts,
  ~165 s uptime, 3 activations) the log shows
  `wlan0: authenticated` → `associate` → `RX AssocResp … status=0` →
  `wlcore: Association completed.`, DHCP `192.168.0.232/24`; pings to the
  gateway `192.168.0.1` and the host `192.168.0.9` succeed (10–17 ms).
  The failed authentication exchanges before it are normal: 3 tries in
  ~33 ms each, no ACK, then `wlcore: ERROR HW watchdog interrupt received!
  … pc: 0xc0011d80 … starting recovery`, and the driver reloads the
  firmware. The association lands on a later attempt.
* **The same is true of the previously-working hand stack.** The Nov-25
  catacomb hd3 (`5d3eac8f…`) + the working kernel source/config
  (`local/kernel-tree-sgx` = the `0x02C1DDC2` kernel) + its stock modules,
  with the trap-487 NM conf applied by hand, fails the immediate auths and
  the FW watchdog exactly the same way; it too needs the multi-minute
  retries. The "clean stack is broken" premise is therefore false.
* **Every alleged delta was tested and excluded** (see Dead ends): the
  compiler (Alpine GCC 15.2.0 vs Buildroot GCC 14.3.0), the full 802.11
  module set (host-GCC 14.3.0 `wlcore`/`wl12xx`/`wlcore_sdio`/`mac80211`/
  `cfg80211`/`libarc4` force-loaded), the exact working kernel source and
  config (sgx tree, config byte-identical to `0x02C1DDC2`'s embedded one),
  both NVS variants (`547e62…` and `9a7b84…`), the regulatory domain
  (`ch11`, 2462 MHz, active, 20 dBm), the MAC (stable
  `14:74:11:8f:9c:c3`; trap-487 conf live and baked), mac80211 PS
  (`wl1271_op_config` ignores `CONF_CHANGE_PS`; the Cheip `powersave=2`
  is inert on wl12xx), CPU governor (performance vs ondemand) and cpuidle
  (all states disabled + `/dev/cpu_dma_latency` 0).
* **The AP environment is intermittent.** `TeleCentro-AW` (WPA2, ch11,
  `58:90:43:66:e8:77`, -34 dBm when visible) disappears from full scans for
  minutes at a time; single full scans returned 0–29 BSS. A directed scan
  (`iw … scan freq 2462`) is reliable. The operator confirms the scans are
  "very inconsistent and bad in general" and that the unit historically
  took 1–5 minutes after connecting to establish.
* **The auth transaction is what fails first**: mac80211 sends the open
  auth 3× (~11 ms apart), the AP never ACKs/replies, `authentication …
  timed out`, and the firmware watchdog fires. RX is fine (beacons decode,
  scans list the AP); TX is the failing direction until a retry lands.
* **Cheip's packages carry Lumia-735-global settings onto this device.**
  `cheip-shell`'s APKBUILD installs:
  * `/etc/init.d/cheip-firmware` + `/etc/runlevels/default/cheip-firmware`
    (a thread the PlayBook does not need) — it scans Windows Phone
    partitions, `modprobe qcom_wcnss_pil/wcn36xx`, waits for `wlan0`,
    then `nmcli device connect wlan0`. Its log on the unit is
    `/var/log/cheip-firmware.txt`.
  * `/etc/NetworkManager/conf.d/cheip-wifi.conf` with
    `wifi.powersave=2` (a wcn36xx workaround). The wl12xx driver ignores
    mac80211 PS changes, so it is inert here, but it should not apply.
* **The rootfs was on `cheip-shell` 0.6.40, not the pmaports 0.6.34.** The
  apk database listed **0.6.40-r0**. Whether it came from the install-time
  repo or the OTA (`https://cheipstudio-cmyk.github.io/cheip-os/ota/stable`)
  is not established (the OTA log shows failed attempts; see Unknown).
  0.6.40 lacks the Wi-Fi retry (its strings show the single `--wait 40`
  activation), and it is not our A9 0.6.34 build. A disassembly
  `vfma`/`vrint` count is **not** a discriminator — our A9 build shows 641
  hits, the pre-deploy binary 643, the unstripped 0.6.40 968 — so no
  A9-incompatibility claim is made. The OTA host is now pinned to
  `127.0.0.1` in `/etc/hosts` on the unit and the 0.6.40 binary is kept at
  `/root/cheip-shell-0.6.40-r0.bin`.
* **The robustness fix is deployed.** `cheip-shell`'s `wifi_connect` now
  writes the keyfile with `autoconnect-retries=0` and retries
  `nmcli connection up` for up to 300 s (the UI keeps "Connecting…"),
  keeping the profile on timeout; a wrong password still fails fast
  (`Secrets were required`). Binary: `local/work/build96/cheip-shell-r2`
  (md5 `fe2e9dca889f7851077a0a49b5840438`, ARMv7, A9 flags), installed
  at `/usr/bin/cheip-shell` and running (`/proc/<pid>/exe` matches).
  `cheip-device-blackberry-playbook` r3 adds a post-install/post-upgrade
  that removes `cheip-firmware` from the default runlevel, and
  `99-playbook-wifi.conf` now overrides `wifi.powersave` with `0`.
* **The media state was re-measured**: region 0 trailer CRC
  **`0x8A551A42`**, LoadEnd `0x80B16654`, magic `0xD7C82D1F` (imgpmb5);
  hd3 ext4 magic `53ef` (cheip5 `ce71f4fe…`); `BOOTCTR_FCTRY 0x2a`;
  battery `Full`, 100 %, 3.917 V.
* **The unit can be restored to either stack**: the clean images are
  `local/work/build96/imgpmb5/kernel.img` + `rootfs-cheip5.img`; the
  catacomb stack is `local/work/nura/images/
  blackberry-playbook-root-gpu-20261125.img` (`5d3eac8f…`) + a kernel
  from `local/work/region0-wayback/` (or the re-built working `img99`).
  Host-side SSH: dropbear is **not** a runlevel service on this image; it
  is launched by `cheip-remote` (cheip-shell) as
  `dropbear -R -s -g -p 172.16.42.1:22`, so it lives while the shell does
  (the ACM shell is the fallback). The host adds `172.16.42.2/24` to
  `enp8s0f3u1i2` (the RNDIS function answers at `172.16.42.1`; the NCM
  `169.254.0.1` appears on the catacomb rootfs).

## Inferred (reasoning from evidence, not directly measured)

* **The FW watchdog is a consequence, not the cause** (foils session 95's
  finding: a MAC change or a failed auth both end in the same
  `pc 0xc0011d80` recovery). The association succeeds if the retries
  continue long enough; the firmware reload does not prevent later
  success. Strength: high for the consequence relationship, low for the
  exact firmware fault.
* **The power/PA marginality is not decisive**: the unit connected at
  25–26 % battery with retries (and at 100 % now), so the TX failures are
  not simply a brownout. Strength: moderate.
* **The full-band scan is the flaky operation**: a directed single-channel
  scan returned 22 BSS while a full scan returned 0–6 in the same minute.
  A scan policy that prefers directed/known-channel scans (or NM's
  `bgscan`) would improve discovery. Strength: moderate (measured once).

## Dead ends and wrong assumptions (valuable — do not skip)

* **"The failure is Alpine-GCC codegen" (HANDOFF §3's prime suspect).**
  Refuted: a Buildroot-GCC 14.3.0 kernel from the same production source
  (rebuilt with the missing `composite.h` guard) fails identically, as
  does the exact sgx-tree kernel/config that associated 11/11. The module
  swap itself was impossible as prescribed: **stripped `.ko` files cannot
  load at all on 7.3.3** (the loader requires `SHT_SYMTAB`; "module has no
  symbols" is fatal, `ENOEXEC`). Unstripped host modules force-load fine.
* **"The clean stack is broken; the hand stack worked" (session 96).**
  Both stacks need the same retries; the earlier checks were 5 s after a
  connect. The hand stack also produced the same failed auths and FW
  watchdog under the same AP conditions.
* **"Associate and judge in 5 seconds."** The unit needs 1–5 minutes
  (operator's standing knowledge). Every short check in this session
  (and session 96) read a failure that would have connected.
* **"A stripped host `.ko` is a valid transfer form."** It is not; strip
  with `--strip-debug` only.
* **"A pre-guard kernel is usable with the clean rootfs."** It oopses in
  `eth_open` (`dev_driver_string`, NULL gadget) while holding RTNL; the
  leaked RTNL wedges every later netlink operation (NM `rtnl_newlink`,
  `iw` `nl80211_pre_doit` in D state). The unit boots and SSH works, but
  Wi-Fi cannot be tested until the guard is in.
* **"The open `TeleCentro Wifi` is a clean test target."** It is a captive
  portal; the auth timeout there says nothing about a WPA2 network.
* **"The Cheip APKBUILD is only the device folder."** `cheip-shell` also
  installs device-global services/configs (see Confirmed) and the OTA can
  replace the A9 shell with an upstream build.

## Unknown / open questions

* **Why the firmware watchdog fires on a failed auth** (the exact FW
  panic at `0xc0011d80`) and whether it is a PA/calibration/thermal
  marginality. The retry makes it non-blocking. *Settle with:* a
  non-printk instrument of the FW/PA path, or a known-good AP at close
  range with `no_recovery`.
* **The intermittent full-band scan** (0–29 BSS, AP absent for minutes).
  *Settle with:* a directed-scan policy or a supplicant `bgscan` tuning;
  measure with the operator's AP back on 2.4 GHz.
* **The 0.6.40 version drift**: how the rootfs got `cheip-shell 0.6.40`
  (install-time repo vs the OTA), and whether the 0.6.40 UI is expected
  on this port. The pmaports package is 0.6.34 with the A9 deviation.
  *Settle with:* the pmbootstrap install log and the Cheip repo's 0.6.40
  source (not in the local clone).
* **The `cheip-shell` r2 apk build** was interrupted at the optional
  `check()` (a full Rust rebuild under qemu is very slow); the binary is
  deployed and the pmaports source/patch are in place, but the apk was not
  packaged this session.

## Superseded / uncertain

* **HANDOFF §3's module-swap bisect** — superseded: the compiler/module
  hypothesis is dead, and the stripped-module premise was wrong.
* **Session 96's "Wi-Fi association is broken in the clean stack"** —
  superseded: it is the same retry-window behaviour as the hand stack.
* **"The hand stack associated 11/11"** as a robust baseline — it was a
  lucky window under the same flaky AP; the retry behaviour is the real
  property.
* **The Cheip `wifi.powersave=2` / `cheip-firmware` as the cause** —
  excluded (inert on wl12xx); still disabled/overridden as device hygiene.

## Artefacts produced

* `devices/blackberry-playbook/APKBUILD` (**r3**) + `files/`
  `cheip-device-blackberry-playbook.post-install` /
  `.post-upgrade` (drop the Lumia `cheip-firmware` from the default
  runlevel) and `files/99-playbook-wifi.conf` (`wifi.powersave=0`).
* pmaports `main/cheip-shell`: **0.6.34-r2** + `0001-wifi-retry.patch`
  (the retry; source/checksums); the built binary is
  `local/work/build96/cheip-shell-r2` (md5 `fe2e9dca…`).
* pmaports `main/cheip-device-blackberry-playbook` **r3**
  (`cheip-device-blackberry-playbook-0.1-r3.apk`).
* Kernel images built this session: `local/work/build96/img97/kernel.img`
  (Buildroot production + composite guard, crc `0xA108D830`),
  `img98` (kernel-tree 0900 + guard, `0x356AB081`), `img99`
  (kernel-tree-sgx working source + guard, `0x0D30D01B`);
  on media: `imgpmb5` (`0x8A551A42`). The catacomb/wayback images are
  unchanged.
* Device-side: `/root/cheip-shell-0.6.40-r0.bin` (the 0.6.40 binary backup),
  `/root/cheip-shell.old-r1` (pre-deploy), the card root, and the
  SSH keys re-installed via ACM (the fresh cheip5 image lacked them).
