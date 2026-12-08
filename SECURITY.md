# Security policy

## Scope

This is a bring-up repository for a single tablet model. It is not a production
firmware distribution. Do not deploy these images on devices you do not own.

## Reporting a vulnerability

Open a GitHub issue with:

- affected commit or image SHA256
- reproduction steps
- whether the device was in native dual-boot or Android+container mode

Do **not** post private keys, NVRAM dumps containing unique identifiers, or personal
data in an issue.

## Supported configurations

- Lenovo TB-J616F (MT6785) only. Other TB-J616* variants have different panels and
  must not use these device trees unchanged.
- Mainline 6.16.x kernel from the postmarketOS MT6785 tree.
- Ubuntu 26.04 aarch64 userspace.

## Flash safety

See [docs/08-dualboot-and-recovery.md](docs/08-dualboot-and-recovery.md). In particular:

1. Identify the active boot slot before writing to any boot partition.
2. Start log capture **before** rebooting; keep a serial/ADB listener running for
   at least 60 seconds around the reboot.
3. Know how to enter fastboot manually (volume-down + power) before you flash.

This repository's scripts will not flash automatically and will not disable
verified boot for you.
