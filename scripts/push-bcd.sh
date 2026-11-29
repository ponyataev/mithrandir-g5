#!/bin/sh
# Push a WinPE BCD to the cache partition from TWRP (adb recovery), sha-checked.
#   scripts/push-bcd.sh out/BCD.onecpu      # back to the working 1-CPU WinPE
set -e
BCD=${1:?usage: push-bcd.sh <BCD file>}
adb shell 'mkdir -p /tmp/pe; mount -t vfat /dev/block/bootdevice/by-name/cache /tmp/pe'
adb push "$BCD" /tmp/pe/EFI/Microsoft/Boot/BCD >/dev/null
[ "$(sha256sum "$BCD" | cut -d' ' -f1)" = "$(adb shell 'sync; sha256sum /tmp/pe/EFI/Microsoft/Boot/BCD' | cut -d' ' -f1)" ]
adb shell 'cd /; umount /tmp/pe'
echo "BCD $BCD flashed to cache"
