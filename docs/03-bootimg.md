# 03 — Packing boot.img

The tablet's bootloader expects an Android boot image with a vendor-specific DTB
placement. The mainline DTB must be inserted **in place** at offset `0x1552000`
inside the boot image (the same slot the vendor DTB occupied). Appending it at the
end does not work with this LK.

## Inputs

- `Image.gz` from [02](02-build-kernel.md)
- `mt6785-lenovo-tbj616f.dtb` (or the `-debug` variant)
- a ramdisk compatible with your userspace (initramfs for Ubuntu rootfs)

## Procedure

```bash
# Use your local mkbootimg (any recent Android build-tools version works)
mkbootimg \
  --kernel Image.gz \
  --ramdisk ramdisk.cpio.gz \
  --dtb mt6785-lenovo-tbj616f.dtb \
  --dtb_offset 0x1552000 \
  --cmdline "console=tty0 root=/dev/sdc56 rw init=/sbin/init" \
  --pagesize 4096 \
  --base 0x10000000 \
  --kernel_offset 0x00080000 \
  --ramdisk_offset 0x02000000 \
  --tags_offset 0x00000100 \
  --output boot-mainline.img
```

The root device above is an example; **substitute the correct partition for your
GPT**. Verify with `lsblk -f` or `/dev/disk/by-partlabel` from a working Linux boot
before changing it. A wrong root device produces a kernel panic that cannot be
diagnosed without logs.

## Verifying the DTB location

```bash
# DTB should appear at 0x1552000; check the magic bytes
dd if=boot-mainline.img bs=1 skip=$((0x1552000)) count=4 2>/dev/null | xxd
# expected: d0 0d fe ed
```

## Shipped images

`images/` contains known-good boot images with SHA256 checksums:

| File | Purpose |
|---|---|
| `boot-mainline-6.16-debug.img` | 6.16 kernel, debug DTB, framebuffer markers |
| `boot-mainline-btif.img` | variant used during BTIF debugging |
| `Image.gz-6.16.4` | standalone kernel image |

These were built for the author's specific GPT. Treat them as reference, not as
universal installers. Always attach logs before booting a new image — see [08](08-dualboot-and-recovery.md).
