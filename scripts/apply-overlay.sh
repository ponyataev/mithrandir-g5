#!/usr/bin/env bash
# Install the LG G5 (h1) port into a Mu-Silicium checkout (6b3d90b7 "Version 4.1").
#   scripts/apply-overlay.sh <Mu-Silicium> [xbl.bin]
# xbl.bin: the phone's own XBL dump; its Qualcomm DXEs go to Binaries/h1.
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MU="$(cd "${1:?usage: $0 <Mu-Silicium> [xbl.bin]}" && pwd)"
XBL="${2:-}"
[[ -f "$MU/build_uefi.py" ]] || { echo "not a Mu-Silicium checkout: $MU" >&2; exit 1; }

mkdir -p "$MU/Platforms/LG" "$MU/Silicon/Qualcomm" "$MU/Silicium-ACPI/Platforms/LG" "$MU/Silicium-ACPI/Silicon/Qualcomm"
rm -rf "$MU/Platforms/LG/h1Pkg" "$MU/Silicon/Qualcomm/IstariPkg" \
       "$MU/Silicium-ACPI/Platforms/LG/h1" "$MU/Silicium-ACPI/Silicon/Qualcomm/Istari"
cp -a "$REPO/Platforms/LG/h1Pkg"               "$MU/Platforms/LG/"
cp -a "$REPO/Silicon/Qualcomm/IstariPkg"       "$MU/Silicon/Qualcomm/"
cp -a "$REPO/Acpi/Platforms/LG/h1"             "$MU/Silicium-ACPI/Platforms/LG/"
cp -a "$REPO/Acpi/Silicon/Qualcomm/Istari"     "$MU/Silicium-ACPI/Silicon/Qualcomm/"
cp -a "$REPO/Resources/Configs/h1.toml"        "$MU/Resources/Configs/"
cp -a "$REPO/Resources/DTBs/h1.dtb"            "$MU/Resources/DTBs/"

# Persistent fixes from the G0245D msm8996 port (see patches/README)
for p in "$REPO"/patches/mu-root/*.patch; do
  git -C "$MU" apply --check "$p" 2>/dev/null && git -C "$MU" apply "$p" && echo "applied $(basename "$p")" || true
done
for p in "$REPO"/patches/mu-basecore/*.patch; do
  git -C "$MU/Mu_Basecore" apply --check "$p" 2>/dev/null && git -C "$MU/Mu_Basecore" apply "$p" && echo "applied $(basename "$p")" || true
done

# Optional: DSDT for the Snapdragon 820 BSP drivers, built locally by
# tools/make-bsp-dsdt.py from the user's own Elite x3 image (never committed).
if [[ -n "${BSP_DSDT:-}" ]]; then
  cp -v "$BSP_DSDT" "$MU/Silicium-ACPI/Silicon/Qualcomm/Istari/DSDT_Minimal.aml"
fi

if [[ -n "$XBL" ]]; then
  python3 -I "$REPO/tools/extract-xbl.py" "$XBL" "$MU/Binaries/h1"
fi
[[ -d "$MU/Binaries/h1/QcomPkg" ]] || echo "warning: $MU/Binaries/h1 missing, pass the phone's xbl.bin" >&2
echo "done"
