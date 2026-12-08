# Firmware — extraction guide, no binaries

The tablet requires proprietary firmware that **cannot be redistributed** in this
repository. This directory documents what is needed and how to obtain it from your
own device.

## Required files (install to `/lib/firmware/tbj616f/`)

| File | Function |
|---|---|
| `WIFI_RAM_CODE_soc1_0_2a_1.bin` | WiFi ROM |
| `soc1_0_ram_wifi_2a_1_hdr.bin` | WiFi RAM patch |
| `soc1_0_ram_bt_2a_1_hdr.bin` | Bluetooth RAM patch |
| `soc1_0_ram_mcu_2a_1_hdr.bin` | CONNSYS MCU RAM patch |
| `soc1_0_patch_mcu_2a_1_hdr.bin` | CONNSYS MCU patch |
| `WMT_SOC.cfg` | CONNSYS config — must be present, enables `co_clock_flag=1` |
| `BT_FW.cfg`, `wifi.cfg`, `txpowerctrl.cfg` | BT/WiFi configuration |
| `mt6631_fm_v1_patch.bin`, `mt6631_fm_v1_coeff.bin` | FM radio |
| `Himax_firmware.bin`, `Himax_mpfw.bin` | Himax touch (panel-dependent) |
| `novatek_ts_boe_fw.bin`, `novatek_ts_inx_fw.bin` (+ `*_mp.bin`) | Novatek touch (panel-dependent) |

## Extraction from the device

While booted in stock Android with root:

```bash
adb shell "su -c 'find /vendor/firmware /system/vendor/firmware \
  \( -iname \"*soc1_0*\" -o -iname \"*mt6631*\" -o -iname \"*himax*\" \
     -o -iname \"*novatek*\" -o -iname \"WMT_SOC.cfg\" \) 2>/dev/null'"
adb pull /vendor/firmware/ ./vendor-firmware/
```

Then copy only the files listed above into the target rootfs. Verify the extracted
set against the buildtime string `20210122182209` in the MCU patch blob (the
known-good value on the reference device).

## NVRAM

The reference device's CONNSYS NVRAM is all-zero, which yields a deterministic
fallback Bluetooth MAC and a random wlan0 MAC. If your unit
has a real NVRAM with unique addresses, **do not publish it** and do not reuse the
reference fallback MAC on another device.
