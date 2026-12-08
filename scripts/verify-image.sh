#!/usr/bin/env bash
# Verify a downloaded image against the repository's SHA256SUMS.
# Usage: ./scripts/verify-image.sh images/boot-mainline-6.16-debug.img
set -euo pipefail

repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
target="${1:?usage: verify-image.sh <file>}"

cd "$repo/images"
sha256sum -c SHA256SUMS 2>&1 | grep -F "$(basename "$target")" || {
    echo "FAIL: $target is not listed or checksum mismatch" >&2
    exit 1
}
echo "OK: $target verified"
