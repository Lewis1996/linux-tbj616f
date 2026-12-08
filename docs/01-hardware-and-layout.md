# 01 — Hardware and partition layout

## Device

| Item | Value |
|---|---|
| Model | Lenovo TB-J616F (marketed as Tab P11 Plus / 天骄平板, region-dependent) |
| SoC | MediaTek MT6785 / Helio G90T, 8× Cortex-A76/A55 |
| GPU | Mali-G76 MC4 (Bifrost), MMU at `0x13040000` |
| RAM | 4 GB LPDDR4X |
| Storage | UFS 128 GB, 4096-byte logical blocks |
| Display | 1200×2000 LCD, Himax/Novatek touch (panel-dependent) |
| Wireless | MT6631 CONNSYS (WiFi / BT / FM / GPS) |
| Firmware base | Android 11 / ZUI 13, A/B slots |

## A/B slots

The device is A/B. The Android boot partitions map as:

```
boot_a → /dev/block/by-name/boot_a → sdc31   (32 MiB)
boot_b → /dev/block/by-name/boot_b → sdc49   (32 MiB)
```

The mainline Linux rootfs lives in a separate 16 GiB partition (`linux`, GPT entry
near the end of the UFS). The vendor GPT working copy and fstab used during bring-up
hardcoded `/dev/sdc56` for this partition; if your GPT differs, **verify by partlabel
before writing**, never by number.

Slot switching is done from within Linux by writing a boot image directly to the
target boot partition. The LK bootloader does not honour the standard
`reboot bootloader` reason on this device, so fastboot recovery requires a manual
key combination (volume-down + power). See [08](08-dualboot-and-recovery.md).

## Device tree sources

Two trees co-exist for this board:

1. **Vendor 4.14** (`mt6785.dts`, ~58 KB): register-level description used by the
   Android kernel. All display goes through `CONFIG_MTK_FB`. No mainline-style DDP
   nodes; GPU node is `mali@13040000` with
   `compatible = "mediatek,mali", "arm,mali-midgard", "arm,mali-bifrost"`.
2. **Mainline 6.16** (`mt6785-lenovo-tbj616f.dts` in `patches/kernel/`): written
   against the postmarketOS MT6785 tree. Display, UFS and early boot markers are
   enabled; GPU is enabled by `0002` but panfrost has not been confirmed on device.

Do not copy nodes between the two trees blindly: register offsets and clock bindings
differ substantially, and the vendor tree's `mmsys_config` syscon is not the same as
the mainline `mmsys` DRM node.

## Known-good kernel command line

The baseline config is in `patches/kernel/config-6.16-baseline.txt`. Key choices:

- `CONFIG_DRM_PANFROST=y` (compiled, probe unverified)
- `CONFIG_MTK_PMIC_WRAP=y`, `CONFIG_MFD_MT6359=y`, `CONFIG_REGULATOR_MT6359=y`
- `CONFIG_DEVMEM=y` (mainline only; vendor kernel lacks it, blocking MMIO work
  from Android userspace)
