# 05 — CONNSYS (MT6631 WiFi/BT/FM/GPS)

## Status

**Partially working.** The MCU boots and the firmware blob is correctly placed, but
STP RX (host receiving responses from CONNSYS) is not yet reliable.

Verified on device:

- MCU state matches the Android baseline: `0x18002600 = 0x1D1E`,
  `0x1800216c = 0x10241400`, `CPUPCR = 0xb04` (ROM `cos_idle_loop` WFI).
- EMI mapping `EMI_MAPPING (0x10001380) = 0x4000`, physical buffer at `0x40000000`.
- Firmware blob buildtime string `20210122182209` present at `0x40068300`.
- Three ROM-patch `memcpy` operations log correctly.
- BTIF physical lines are functional; serial characters are 32-bit wide on the wire
  (8-bit writes expand to `00 00 00 xx`, expected behaviour).
- APDMA clock gate bug fixed in patch 10/11: `infracfg 0x10001000 + 0x8C` bit 18
  (`GATE_INFRA1(...,18)`) must be deasserted or the DMA enable/IRQ writes are ignored.

## Building

```bash
cd patches/connsys/src
make KDIR=/path/to/linux-6.16
```

GCC only; see [02](02-build-kernel.md).

## Required module parameters

The module must be loaded with the full parameter set:

```
autopwr=1 pwr_type=3 pwr_delay_ms=1500 tbj_rom_patch=1
```

Omitting `pwr_type=3` causes a CPU7 storm and RCU stall. This was observed directly;
do not "simplify" the command line.

## Deployment note

Push the `.ko` over HTTP **after a clean sync + reboot**. A plain `sysrq-b` does not
sync; an unsynced push is silently reverted to the older module on restart. Always
verify `md5sum` / `sha256sum` on the device after pushing. Prebuilt modules and their
hashes are in `images/`.

## Register-access hazards

- The vendor Android kernel was built **without `CONFIG_DEVMEM`**: even root cannot
  read MMIO registers from Android userspace. Register-level comparisons must be done
  from the mainline kernel.
- Reading unknown regions around `0x180a4000` via `/dev/mem` hangs the AXI bus
  (USB and touch die, display survives, reboot recovers). Check the clock gates first.
- Do not write CS BTIF registers while an AP TX DMA is pending.

## Known dead ends

These were tested and ruled out:

- XO_WCN not enabled (fixed), EMI mapping/content, `co_clock_flag`, `co_clock` flow,
  pwrap MPU (CON0=0, no violation), AP-side BTIF configuration/cabling/bit width.
- The 26/26 STP frame "full consumption" result was a misread of `VALID` as `RPT`.

## Next steps

1. Verify STP RX with the APDMA clock fix on a clean boot.
2. Send the Android first STP packet sequence (length-1000 patch packets).
3. Identify the FF mask table at `0x18003000`.
