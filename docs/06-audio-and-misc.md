# 06 — Audio and miscellaneous

## Charging

Works on mainline with `mt6360-chg` plus `bq27541` fuel gauge. SYSFS values were
verified on device. The auxiliary **SGM41510** charger has no mainline driver;
this is a known, unfixed gap.

## Touch

Panel-specific firmware is required. Two families were observed:

- Himax (`Himax_firmware.bin`, `Himax_mpfw.bin`)
- Novatek (`novatek_ts_boe_fw.bin` / `novatek_ts_inx_fw.bin` and matching `*_mp.bin`)

These are proprietary vendor files and are **not** in this repository. Extract them
from your own device's vendor partition; see [firmware/README.md](../firmware/README.md).

## Display

Early boot uses the simple framebuffer rasterised by the vendor bootloader. The
`tbj_kmark` helper writes coloured bands at physical `0x7cf50000` to make early
failures visible on the panel, since serial output is unreliable on this device.
Do not leave the marker enabled in a production kernel.

## VNC / remote access in container mode

The Android+Droidspaces setup used a VNC server with `AVNC.apk` on the host side.
This is convenience tooling, not part of the kernel port. Scripts for the exact
setup are intentionally omitted; any standard VNC client works once the desktop
is running inside the container.
