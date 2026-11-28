#!/usr/bin/env bash
# One unattended bring-up iteration on a phone sitting in the combo image's TWRP:
#   build DEBUG -> combo boot.img -> dd to boot (verified) -> reboot ->
#   UEFI runs, dies or the 35 s hang watchdog bites -> shim boots TWRP ->
#   save /sys/fs/pstore/console-ramoops to out/logs/.
# Only the boot partition is written.
set -euo pipefail
REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MU="${MU:-$REPO/../Mu-Silicium}"
TWRP_BOOT="${TWRP_BOOT:-$HOME/g5-alpine/H860-backup/boot.img}"
IMG="$REPO/out/combo-h1-DEBUG.img"
mkdir -p "$REPO/out/logs"

adb devices | grep -q 'recovery$' || { echo "phone is not in TWRP (adb recovery)" >&2; exit 1; }

# shellcheck disable=SC1091
. "$REPO/../.venv/bin/activate"
bash "$REPO/scripts/apply-overlay.sh" "$MU" >/dev/null
( cd "$MU" && python3 build_uefi.py -d h1 -r DEBUG > "$REPO/out/build-debug.log" 2>&1 ) || { tail -30 "$REPO/out/build-debug.log"; exit 1; }
python3 -I "$REPO/tools/make-combo.py" "$TWRP_BOOT" "$MU/Build/h1Pkg/DEBUG_CLANGPDB/FV/SILICIUM_UEFI.fd" "$IMG"

SUM=$(sha256sum "$IMG" | cut -d' ' -f1); SIZE=$(stat -c %s "$IMG")
adb push "$IMG" /tmp/combo.img >/dev/null
[ "$(adb shell sha256sum /tmp/combo.img | cut -d' ' -f1)" = "$SUM" ]
adb shell 'dd if=/tmp/combo.img of=/dev/block/bootdevice/by-name/boot bs=1048576 conv=fsync 2>/dev/null; sync'
[ "$(adb shell "head -c $SIZE /dev/block/bootdevice/by-name/boot | sha256sum" | cut -d' ' -f1)" = "$SUM" ] || { echo "boot verify FAILED" >&2; exit 1; }
echo "boot written and verified ($SUM)"

adb reboot
sleep 20
for _ in $(seq 1 90); do adb devices | grep -q 'recovery$' && break; sleep 4; done
adb devices | grep -q 'recovery$' || { echo "TWRP did not come back within ~6 min" >&2; exit 2; }
sleep 3
LOG="$REPO/out/logs/$(date +%Y%m%d-%H%M%S).txt"
adb shell 'cat /sys/fs/pstore/console-ramoops 2>/dev/null' | tr -d '\000\r' > "$LOG" || true
echo "log: $LOG ($(wc -c < "$LOG") bytes)"
tail -40 "$LOG"
