# linux-tbj616f

Mainline Linux 6.16 bring-up for the **Lenovo TB-J616F** (MediaTek MT6785 / Helio G90T,
Mali-G76 MC4, 4 GB RAM, UFS, A/B slots) with Ubuntu 26.04 as the userspace.

This is a **bring-up / reference repository**, not a drop-in installer. It contains the
device tree, kernel-side bring-up aids, the CONNSYS out-of-tree driver, the Droidspaces
GPU-bridge patch, build/deploy scripts and a set of known-good images. Read the status
table before assuming a feature works.

## Status (verified on-device, 2026-12)

| Subsystem | State | Notes |
|---|---|---|
| Boot mainline 6.16 + Ubuntu 26.04 | Works | A/B slot switching by writing boot partition; see [docs/08](docs/08-dualboot-and-recovery.md) |
| eMMC/UFS, GPT, 16 G linux partition | Works | partition layout in [docs/01](docs/01-hardware-and-layout.md) |
| Charging (mt6360-chg + bq27541) | Works | SYSFS readout verified |
| Touch (Himax / Novatek) | Works | firmware binaries supplied by vendor (not redistributed here) |
| Display (fbdev initial framebuffer) | Works | `tbj_kmark` writes progress bands before paging_init |
| GPU / DRM / panfrost | **Not working** | DT node enabled (`0002` patch), but panfrost probe is unverified; see [docs/07](docs/07-graphics.md) |
| WiFi / BT / FM / GPS (MT6631 CONNSYS) | **Partial** | MCU boots, EMI blob in place, APDMA clock fix applied; STP RX still open. See [docs/05](docs/05-connsys.md) |
| SGM41510 charger | Unsupported | no mainline driver |
| Audio | Partial | see [docs/06](docs/06-audio-and-misc.md) |

Two independent execution environments are described here; do not mix them up:

1. **Native dual boot** — mainline 6.16 kernel + Ubuntu rootfs on the UFS `linux`
   partition. Android stays intact in the other slot. This is the primary path.
2. **Android + container** — stock Android 4.14 kernel, Debian 13 inside Droidspaces,
   used to keep Android fully functional while sharing the GPU through libhybris.
   Graphical acceleration there is limited to `mali-run`; see [docs/07](docs/07-graphics.md).

## Repository layout

```
patches/kernel/     device trees, baseline config, early boot marker
patches/connsys/    out-of-tree MT6631 driver source (GPL-2.0, vendor-derived)
patches/droidspaces/ bionic socket bridge for libhybris
images/             known-good boot images, kernel Image, connsys .ko (with SHA256SUMS)
firmware/           what firmware is needed and how to extract it (no binaries)
scripts/            build, deploy and log-capture helpers
docs/               detailed notes: hardware, build, flashing, recovery, state of each subsystem
```

## Quick start (native mainline)

```bash
# 1. obtain the upstream tree (see docs/02 for the exact branch)
git clone --depth=1 -b 6.16 https://gitlab.postmarketos.org/mt6785-mainline/linux

# 2. apply this repo's device tree and config
cp patches/kernel/mt6785-lenovo-tbj616f*.dts \
   linux/arch/arm64/boot/dts/mediatek/
cp patches/kernel/tbj_mark.c        linux/arch/arm64/kernel/
cp patches/kernel/tbj_mark.h        linux/include/linux/
cp patches/kernel/config-6.16-baseline.txt linux/.config

# 3. build (GCC, not LLVM=1)
make -C linux ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- -j$(nproc)

# 4. pack boot.img with the local DTB at the vendor offset (docs/03)
```

## Flashing and recovery — read this first

**Every flash changes a boot slot. Before writing anything, confirm which slot the
device currently booted from and keep a known-good image for that slot.** Attach a log
capture *before* rebooting, not after — see [docs/08](docs/08-dualboot-and-recovery.md)
for the exact 60-second capture procedure and the manual steps required (volume-down +
power for fastboot). Nothing in this repository will flash your device automatically.

## Licensing and third-party material

- Kernel-side code and device trees: **GPL-2.0** (see [LICENSE](LICENSE)).
- Droidspaces patch: GPL-3.0 (upstream project license).
- CONNSYS driver source is **vendor-derived**; see [NOTICE.md](NOTICE.md) before
  redistributing. Vendor firmware binaries are **not** included.
- No private keys, device serials, NVRAM with personal data, or subscription content
  are present. See [SECURITY.md](SECURITY.md).

## Known limitations

- panfrost enablement was compile-tested but not confirmed to produce `/dev/dri/renderD128`.
- The 4.14 vendor kernel is a trimmed distribution: enabling `CONFIG_DRM_MEDIATEK`
  collides with `CONFIG_MTK_FB` (79 duplicate symbols) and cannot coexist.
  Details and the attempted split are documented in [docs/07](docs/07-graphics.md).
- This repository is maintained on a best-effort basis; bug reports with dmesg and
  exact slot/image hashes are welcome.
