# Device tree for the Nokia Lumia 1520 (bandit) — LineageOS 18.1

**Status (2026-12-28): released builds run on a real Lumia 1520 (RM-937),
with SELinux enforcing.** Latest build, install guide and the full list of
what works: [giannoccarol.github.io/roms/lumia-1520](https://giannoccarol.github.io/roms/lumia-1520/).

| Works on the phone | Not yet |
|---|---|
| Display, touch, double tap to wake, capacitive keys with backlight; Wi-Fi, Bluetooth, NFC | No deep sleep on this firmware: standby drains the battery faster than on Windows |
| SIM, LTE data, SMS, calls with earpiece and microphone (the other side hears the voice a little low) | The voice in videos is low and noisy |
| GPS with a satellite fix | |
| Both cameras, flash, 4K at 30 fps and 1080p at 60 fps, camera button, hardware video | |
| Speaker, vibration, headset jack detection, sensors, microSD, charging (also Qi wireless) | |
| Updates from *Settings > System > Updater* | |

| | |
|---|---|
| SoC | Qualcomm MSM8974 (Snapdragon 800), 4x Krait 400, ARMv7 |
| GPU | Adreno 330 |
| RAM / storage | 2 GB / 16-32 GB eMMC |
| PMIC / codec | PM8941 + PM8841 / WCD9320 |
| Wi-Fi / BT | WCNSS Pronto (WCN3680) |
| Display | 1080x1920 DSI, 6" |
| Variants | RM-937, RM-938, RM-939, RM-940 |

## Boot chain

The 1520 has no Android bootloader. Android is started from the Windows
Phone boot manager:

```
Nokia UEFI -> bootmgr -> BCD entry "Android (lk1st)" -> BootShim -> lk1st -> boot.img
```

- lk1st: [lumia-msm8974/lk2nd](https://github.com/lumia-msm8974/lk2nd), branch `bandit`.
- BootShim: imbushuo's `elf-loader-pre3` release.
- The bootloader must be unlocked with WPinternals first. Holding volume up
  at power-on still reaches flash mode for recovery.

## Known platform constraints

The Windows Phone TrustZone does not implement the SCM calls Android
kernels use on MSM8974:

- SMP bring-up through SCM resets the SoC: single core (`nosmp`) until the
  UEFI parking-mailbox backend (proven on the Lumia 930) is ported;
- idle power collapse (experimental, since the build after 2026-11-15): the
  cores collapse through the same TrustZone call Windows uses and resume
  through the UEFI parking mailbox; with all four down the L2 goes off and
  the RPM gets the sleep set (kernel `lumia_tzpc`, `lumia_tzpc.l2=4` on the
  command line). XO shutdown does not happen yet.
  `setprop persist.vendor.bandit.tzpc 0` turns it off;
- PAS/PIL works (the ADSP boots), so remote processors can be loaded.

## Layout

- `BoardConfig.mk`, `device.mk`: own board and product configuration. They
  no longer inherit `device/oppo/msm8974-common`; they only reuse its generic
  MSM8974 files (Wi-Fi/audio/media/GPS configuration, overlay, sepolicy).
  Left out on purpose: NFC, Oppo touch gestures HAL, Oppo LED HAL and
  libinit, ConfigPanel, Oppo recovery updater and the Oppo TrustZone
  assertion in the OTA package.
- `init/`: vendor init (`libinit_bandit`), `liblight/`: backlight-only
  lights HAL, `libshims/`: `libaudioclient_shim` for the Qualcomm RIL blob.
- `sensors/`: `sensors.bandit`, sensors HAL on the `bandit-*` input devices
  of the kernel drivers (LIS2HH12, L3GD20, HSCDTD008A, APDS-9930). Scales,
  rates and mounting matrices are in `sensors/sensors_bandit.h`. The
  Qualcomm ADSP sensor daemon (`sensors.qcom`) is kept off.
- `rootdir/`: `init.bandit.rc`, `init.bandit.qcom.rc` and `ueventd.bandit.rc`
  (from msm8974-common without the Oppo pieces), `init.bandit.power.rc`
  (idle power collapse through `lumia_tzpc`, no mpdecision).
- `audio/`: audio policy and mixer paths. `mixer_paths.xml` comes from the
  OnePlus One (same WCD9320 codec) and is provisional until the 1520
  speaker/microphone wiring is known.
- `system.prop` (QMI RIL library, CABL off), `bluetooth/` (Pronto build
  config), `config.fs` (`/persist` permissions).
- `configs/thermal-engine-8974.src.conf`: the msm8974-common thermal-engine
  configuration with the CPU rules of the Lumia 930: monitors with fixed
  steps (cores from 85 C, PoP memory from 80 C) down to a floor of
  1190 MHz, instead of the step-wise rules of the blob, which have no
  lower bound. With the camera on the whole SoC heats, not the CPU, and
  those rules drove the limit to 300 MHz on the 930; below 960 MHz the
  camera exposure swings between bright and dark. Shipped as
  `configs/thermal-engine-8974.conf` without comments
  (`configs/gen-thermal-conf.sh`), because the blob reads only the first
  5120 bytes of the file. Skin rules on the SYS_THERM2 thermistor with the
  thresholds of the stock Windows DSDT (53-62 C: display, charging, CPU,
  GPU, camera; shutdown at 70 C): they need the kernel that names its zone
  `pa_therm1` (`bandit-thermal-adc`) and do nothing without it. Not tried
  on a 1520.
- `camera-sensors/`: sensor, focus and exposure libraries of the two camera
  modules for the OnePlus One camera daemon. The rear sensor is read with
  10 us lines in preview and video, as on Windows.
- `sepolicy/`: the build is enforcing. For a permissive boot image from the
  same policy: `BANDIT_SELINUX_PERMISSIVE=true` in the environment.
- `overlay/`: values that replace the Oppo ones (no lid, no double tap, no
  LED, no hardware keys, on-screen navigation bar).
- Device settings: [LumiaParts](https://github.com/lumia-msm8974/android_packages_apps_LumiaParts)
  (`packages/apps/LumiaParts`, shared with the 930), added by `device.mk`
  when it is checked out: performance profiles of the power HAL
  (`libbandit-perflock`), double tap to wake and the capacitive keys (key
  disabler, key backlight), with Quick Settings tiles. It only uses the
  LineageOS and AOSP settings, so the tree needs no extra permission or
  SELinux rule for it.
- Files of the 1520 itself (firmware, Wi-Fi config, audio calibration) are
  taken from your own phone by `vendor/nokia/bandit/extract-local.sh` and are
  never committed; see the vendor README.
- Kernel: [lumia-msm8974/android_kernel_nokia_msm8974](https://github.com/lumia-msm8974/android_kernel_nokia_msm8974),
  branch `lineage-18.1-bandit`.
- Vendor: [lumia-msm8974/android_vendor_nokia_bandit](https://github.com/lumia-msm8974/android_vendor_nokia_bandit).
- Manifest: [lumia-msm8974/bandit-manifests](https://github.com/lumia-msm8974/bandit-manifests).

## OTA updates

The LineageOS Updater (*Settings > System > Updater*) reads
`https://github.com/lumia-msm8974/android_device_nokia_bandit/releases/latest/download/ota`
(`lineage.updater.uri` in `device.mk`; a writable property holds at most 91
bytes, hence the short name). Every release needs that JSON file next to
its zip:

```
device/oppo/msm8974-common/tools/updater-json.py <zip> --repo lumia-msm8974/android_device_nokia_bandit --tag <tag>
gh release upload <tag> ota -R lumia-msm8974/android_device_nokia_bandit
```

GitHub serves `latest` only from the release marked Latest, so a
pre-release is never offered.

The Updater downloads the zip to `/data`, uncrypt writes the block map to
`/cache` and the phone reboots with the `recovery` reason, which lk1st turns
into a boot of the recovery partition. The installer leaves that partition
empty (TWRP only runs from the PC): when it holds no boot image,
`init.bandit.recovery.sh` writes the LineageOS recovery of the build there
after boot. A TWRP the user installed there is left alone, since TWRP also
installs from the block map. *Update recovery* in the Updater menu
(`persist.vendor.recovery_update`, off by default as in LineageOS) refreshes
the LineageOS recovery with every build and would replace TWRP. GApps and
Magisk stay through `addon.d`, as with a sideload. lk1st ignores the recovery command in `misc`: if an update is cut
off, choose *Recovery* in the lk1st menu to run it again.

Builds made before this setting never look for updates, so the first build
with it has to be installed by hand.

## Signing

Without keys of your own the build uses the public test keys. With a
certificate set in `vendor/lineage-priv/keys` (`PRODUCT_DEFAULT_DEV_CERTIFICATE`)
the apps are signed with it and the update package stays on the test key
(`BOARD_OTA_PACKAGE_CERTIFICATE`, needs the `build/make` patch of the manifest
repository): the Updater and the recovery of the builds up to 2026-12-25 accept
nothing else. Going from the test keys to private ones keeps the data, checked
on a 1520 with 206 packages.

## Credits

- [LineageOS](https://github.com/LineageOS): `android_device_oneplus_bacon`,
  `android_device_oppo_msm8974-common`, `android_device_oppo_common` and
  `android_kernel_oppo_msm8974`, used as the base of this tree and kernel.
- KorelisLabs, [lumia-1520-mainline](https://github.com/KorelisLabs/lumia-1520-mainline):
  boot chain, hardware map and TrustZone findings for the 1520.
- Markynose (Mark Buchok), lumia930-linux (the repository is no longer online):
  SMP through the stock UEFI parking mailboxes on MSM8974 Lumias, which the
  idle power collapse also uses to resume.
- Dávid Balatoni ([balcsida](https://github.com/balcsida)), from his LineageOS
  23.2 port for the Lumia 930: the binder and swap changes for a phone short of
  memory, and the finding about `UACCESS_WITH_MEMCPY`
  ([kernel](https://github.com/balcsida/android_kernel_nokia_msm8974/tree/lineage-23.2-martini-build),
  `5c6f15a5`, `be271a64`, `a5544bf7`).
- Gustave Monce ([WOA-Project](https://github.com/WOA-Project)): the Lumia
  driver reconstructions that gave the amplifier register `0x0d`.
- davigamer987, [msm8994-mainline](https://github.com/msm8994-mainline) (OnePlus 2):
  the vibrator HAL that ours for the Lumia 950 XL started from, and from there
  `vibrator/` here and in the common tree.
- sonic011gamer, [Lumia-Drivers](https://github.com/sonic011gamer/Lumia-Drivers):
  the MSM8974 driver collection used to compare power management, camera and
  audio with Windows.
- Tim Chen, Linux [`d23da150a37c`](https://github.com/torvalds/linux/commit/d23da150a37c):
  counting the reclaimable objects of the filesystems without locks; Code
  Aurora Forum: the `BALANCE_ANON_FILE_RECLAIM` option of the kernel.
- imbushuo, [boot-shim](https://github.com/imbushuo/boot-shim).
- msm8916-mainline, [lk2nd](https://github.com/msm8916-mainline/lk2nd).
- René Lergner (HeathCliff), [WPinternals](https://github.com/ReneLergner/WPinternals).
- Android4Lumia950 (djokcho, EpicLPer, j0sh1x and the community): the Lumia
  950/950 XL Android port this project follows.
