# 04 — Ubuntu rootfs

## Overview

The rootfs is Ubuntu 26.04.1 aarch64 on a dedicated 16 GiB UFS partition. The
rootfs image itself (16 GiB raw / hundreds of MiB compressed) exceeds GitHub's
100 MB single-file limit and is **not** included in this repository.

## Building your own

```bash
# 1. obtain the base rootfs from a trusted Ubuntu mirror
wget https://cdimage.ubuntu.com/ubuntu-base/releases/26.04/release/ubuntu-base-26.04.1-base-arm64.tar.gz

# 2. create and populate an ext4 image
truncate -s 16G ubuntu26.img
mkfs.ext4 -F ubuntu26.img
sudo mkdir -p /mnt/rootfs
sudo mount -o loop ubuntu26.img /mnt/rootfs
sudo tar xpf ubuntu-base-26.04.1-base-arm64.tar.gz -C /mnt/rootfs
```

Install the device-specific firmware into `/lib/firmware/tbj616f/` by extracting it
from your own device — see [firmware/README.md](../firmware/README.md). Do not copy
firmware from strangers.

## fstab

The bring-up build hardcoded the root partition as `/dev/sdc56` in fstab. That
number is GPT-layout-specific. Prefer a stable identifier:

```
/dev/disk/by-partlabel/linux  /  ext4  defaults,noatime  0 1
```

If your GPT has no partlabel for the linux partition, add one with `sgdisk` before
relying on it, or verify the device node from a known-good boot first.

## Network inside Droidspaces (Android+container mode only)

If you use the Android+container path instead of native dual boot, the container's
`container.config` must contain:

```
net_mode=nat
static_nat_ip=172.28.134.79
```

The host bridge is `ds-br0` at `172.28.0.1/16` with MASQUERADE. A systemd unit
`ds-net-fix.service` is installed in the container to re-apply the IP and route if
Droidspaces restarts the container and fails to configure NAT. Editing
`container.config` triggers an automatic container restart — expect the network to
blip and let the unit settle before debugging.
