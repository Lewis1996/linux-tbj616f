#!/usr/bin/env bash
# Attach a 60-second kernel log capture BEFORE rebooting a flashed image.
#
# This script intentionally refuses to flash anything. It only listens.
# Usage:
#   ./scripts/capture-bootlog.sh adb      # Android-side kernel logcat
#   ./scripts/capture-bootlog.sh tcp      # Linux-side TCP shell dmesg stream
set -euo pipefail

MODE="${1:-adb}"
DURATION="${DURATION:-90}"   # seconds, must cover the reboot
OUT="${OUT:-boot_capture_$(date +%Y%m%d-%H%M%S).log}"

case "$MODE" in
  adb)
    echo "[*] Capturing 'adb logcat -b kernel' for ${DURATION}s -> $OUT"
    echo "[!] Start the reboot from another terminal NOW."
    timeout "$DURATION" adb logcat -b kernel -v time > "$OUT" 2>&1 || true
    ;;
  tcp)
    HOST="${HOST:-169.254.66.6}"
    PORT="${PORT:-1234}"
    echo "[*] Capturing TCP dmesg from ${HOST}:${PORT} for ${DURATION}s -> $OUT"
    echo "[!] Start the reboot from another terminal NOW."
    timeout "$DURATION" bash -c \
      "while true; do echo \"=== \$(date -Is) ===\"; \
       (exec 3<>/dev/tcp/${HOST}/${PORT}; cat <&3) 2>/dev/null | head -200; \
       sleep 2; done" > "$OUT" 2>&1 || true
    ;;
  *)
    echo "usage: $0 {adb|tcp}" >&2
    exit 2
    ;;
esac

echo "[+] Capture complete: $OUT ($(wc -l < "$OUT") lines)"
echo "[!] If the device did not come up, follow docs/08-dualboot-and-recovery.md \
section 4 (volume-down + power) manually."
