# NOTICES, LICENSING AND THIRD-PARTY MATERIAL

This repository aggregates code from several sources. Respect each upstream license.

| Component | Origin | License / constraint |
|---|---|---|
| Device trees (`patches/kernel/*.dts`) | Written for this device against postmarketOS MT6785 tree | GPL-2.0 OR MIT (SPDX in file header) |
| `tbj_mark.c/.h` | Written for this bring-up | GPL-2.0-only |
| Baseline kernel config | Derived from postmarketOS MT6785 config | GPL-2.0 |
| CONNSYS driver (`patches/connsys/src/`) | Derived from MediaTek Android 4.14 vendor driver, ported to mainline | Vendor-derived; GPL-2.0 where applicable. **Do not assume you may redistribute commercially — check your local vendor source license before mirroring.** |
| Droidspaces socket patch (`patches/droidspaces/`) | Patch against Droidspaces OSS | GPL-3.0 (upstream project) |
| Firmware (`firmware/`) | Extracted from device vendor partitions | **Proprietary. Not redistributed here.** Extraction instructions only |
| Boot images / `.ko` in `images/` | Built from this repository on the author's device | GPL-2.0 code; verify hashes before flashing |

## What is intentionally excluded

- `id_ed25519`, `authorized_keys`, and any other SSH material
- NVRAM with device-unique data (the shipped NVRAM is all-zero; see docs/05)
- Vendor firmware binaries: WiFi/BT ROMs, touch firmware, DSP blobs
- Full Android factory images, `super.img`, `userdata.img`
- Ubuntu rootfs images larger than GitHub's 100 MB single-file limit
- Personal backup paths, local IP addresses, and device serial numbers

No file in this repository grants permission to redistribute MediaTek proprietary
firmware. Obtain firmware from your own device and comply with local law.
