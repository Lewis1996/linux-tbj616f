#!/usr/bin/env bash
# Read-only pre-flash state check. Never writes to the device.
set -euo pipefail

echo "=== adb devices ==="
adb devices

echo "=== Android slot ==="
adb shell getprop ro.boot.slot_suffix 2>/dev/null || echo "(no Android slot property)"

echo "=== kernel cmdline ==="
adb shell "cat /proc/cmdline" 2>/dev/null | tr ' ' '\n' | \
  grep -E 'androidboot.slot|root=|console=' || true

echo "=== boot partitions ==="
adb shell "su -c 'ls -l /dev/block/by-name/boot_a /dev/block/by-name/boot_b'" \
  2>/dev/null || echo "(no root shell / not Android)"

echo "=== active boot image hash ==="
adb shell "su -c 'dd if=/dev/block/by-name/boot_a bs=1M 2>/dev/null | sha256sum'" \
  2>/dev/null || echo "(no root shell)"

echo
echo "[!] Record the slot and hash above before flashing. See docs/08."
