#!/usr/bin/env bash
# Flash the Snapdragon 820 BSP test (phone in PWN Fastboot):
#   boot  <- out/combo-h1-BSP.img   (UEFI with the BSP DSDT + TWRP fallback)
#   cache <- out/cache-winpe-bsp.simg (WinPE + staged drivers, FAT32 4K sectors)
set -euo pipefail
cd "$(dirname "$0")/.."
sha256sum -c out/BSP-TEST.sha256
fastboot devices | grep -q fastboot || { echo "phone not in fastboot" >&2; exit 1; }
fastboot flash boot out/combo-h1-BSP.img
fastboot flash cache out/cache-winpe-bsp.simg
echo "Flashed. Unplug from the PC, plug the mouse (powered hub), then: fastboot reboot / power on."
