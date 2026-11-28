#!/usr/bin/env bash
# Build Mu-h1.img (Android boot image that LG aboot boots as a "kernel").
#   scripts/build.sh [RELEASE|DEBUG]
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MU="${MU:-$REPO/../Mu-Silicium}"
VENV="${VENV:-$REPO/../.venv}"
MODE="${1:-RELEASE}"
# shellcheck disable=SC1091
. "$VENV/bin/activate"
bash "$REPO/scripts/apply-overlay.sh" "$MU" ${XBL:+"$XBL"}
cd "$MU"
python3 build_uefi.py -d h1 -r "$MODE"
mkdir -p "$REPO/out"
cp -v "$MU/Mu-h1.img" "$REPO/out/Mu-h1-$MODE.img"
