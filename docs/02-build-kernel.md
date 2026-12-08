# 02 — Building the mainline kernel

## Toolchain

Use **GCC**, not LLVM=1. The CONNSYS module in particular fails under LLVM with
`-fconserve-stack` errors. The mainline kernel itself builds with either, but GCC
is the tested combination for the whole stack.

```bash
sudo apt install gcc-aarch64-linux-gnu build-essential flex bison libssl-dev \
                 libncurses-dev bc device-tree-compiler
export ARCH=arm64
export CROSS_COMPILE=aarch64-linux-gnu-
```

## Source

```bash
git clone --depth=1 -b 6.16 https://gitlab.postmarketos.org/mt6785-mainline/linux
cd linux
```

The checkout used for the shipped images reported `6.16.4` in the Makefile.

## Apply this repository's additions

```bash
REPO=/path/to/linux-tbj616f

cp "$REPO/patches/kernel/mt6785-lenovo-tbj616f.dts"       arch/arm64/boot/dts/mediatek/
cp "$REPO/patches/kernel/mt6785-lenovo-tbj616f-debug.dts" arch/arm64/boot/dts/mediatek/
cp "$REPO/patches/kernel/tbj_mark.c"                      arch/arm64/kernel/
cp "$REPO/patches/kernel/tbj_mark.h"                      include/linux/
cp "$REPO/patches/kernel/config-6.16-baseline.txt"        .config
```

If you want the GPU node enabled, also apply the `0002` patch:

```bash
git apply "$REPO/patches/kernel/0002-arm64-dts-mediatek-enable-mali-gpu-tbj616f.patch"
```

Alternatively, enable the same nodes manually. The patch sets `mali-supply` and
`domain-supply` from `mt6359_vgpu11_buck_reg` / `mt6359_vpu_buck_reg`, matching the
known-good Xiaomi begonia configuration.

Register the new DTB in `arch/arm64/boot/dts/mediatek/Makefile` if it is not already
present:

```makefile
dtb-$(CONFIG_ARCH_MEDIATEK) += mt6785-lenovo-tbj616f.dtb
```

`tbj_mark` is optional. It paints coloured bands into the boot framebuffer at
physical address `0x7cf50000`, useful because this tablet has no reliable early
serial console. Only call it after `paging_init()`.

## Build

```bash
make olddefconfig
make -j$(nproc) Image.gz dtbs
```

Output:

```
arch/arm64/boot/Image.gz
arch/arm64/boot/dts/mediatek/mt6785-lenovo-tbj616f.dtb
```

Verify the GPU node actually made it into the DTB:

```bash
dtc -I dtb -O dts arch/arm64/boot/dts/mediatek/mt6785-lenovo-tbj616f.dtb \
  | grep -A6 'gpu@13040000'
```

Expected: `status = "okay"`, four power domains, `mali-supply`.

## CONNSYS module

```bash
cd "$REPO/patches/connsys/src"
make KDIR=/path/to/linux
```

See [05](05-connsys.md) for the required module parameters. Use the prebuilt `.ko`
in `images/` only if its SHA256 matches `images/SHA256SUMS` and your kernel config
matches the baseline.
