#!/usr/bin/env bash
# Assemble a USB update folder (out/usb/phrozen_dev/) from the build output.
#
#   scripts/build-all.sh
#   scripts/package-usb-update.sh [--hmi path/to/FW_Arco-HMI_H11I11_Vxxxxx_TJC.tft]
#
# Copy out/usb/phrozen_dev/ to the root of a USB drive and follow
# docs/user-guide.md. The printer matches update files by name:
#   phrozen_dev.zip     Klipper plugin + voronFDM + ota_control
#   *_H11I11_*.tft      touch-screen firmware (optional, built with the TJC editor)
set -euo pipefail
cd "$(dirname "$0")/.."

HMI=""
while [ $# -gt 0 ]; do
  case "$1" in
    --hmi) HMI="$2"; shift 2 ;;
    *) echo "unknown option: $1" >&2; exit 2 ;;
  esac
done

for f in out/voronFDM-mks out/voronFDM-prz out/ota_control; do
  [ -f "$f" ] || { echo "missing $f - run scripts/build-all.sh first" >&2; exit 1; }
done
PLUGIN=klipper/klippy/extras/phrozen_dev
[ -d "$PLUGIN" ] || { echo "missing $PLUGIN - run: git submodule update --init" >&2; exit 1; }

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
cp -R "$PLUGIN" "$STAGE/phrozen_dev"
find "$STAGE/phrozen_dev" -name '__pycache__' -prune -exec rm -rf {} +
SS="$STAGE/phrozen_dev/serial-screen"
# MKS mainboard runs serial-screen/voronFDM, the Phrozen mainboard voronFDM-arm-prz.
install -m 755 out/voronFDM-mks "$SS/voronFDM"
install -m 755 out/voronFDM-mks "$SS/voronFDM-arm-mks"
install -m 755 out/voronFDM-prz "$SS/voronFDM-arm-prz"
install -m 755 out/ota_control "$SS/ota_control"

DEST=out/usb/phrozen_dev
rm -rf out/usb && mkdir -p "$DEST"
(cd "$STAGE" && zip -qr -X "$OLDPWD/$DEST/phrozen_dev.zip" phrozen_dev)
cp config/printer.cfg config/printer_MCU.cfg config/printer_gcode_macro.cfg "$DEST/"
if [ -n "$HMI" ]; then
  case "$(basename "$HMI")" in *_H11I11_*.tft) cp "$HMI" "$DEST/" ;;
    *) echo "HMI file name must contain _H11I11_ and end in .tft" >&2; exit 1 ;; esac
fi
(cd "$DEST" && sha256sum * > SHA256SUMS 2>/dev/null || shasum -a 256 * > SHA256SUMS)
echo "USB update folder ready: $DEST"; ls -l "$DEST"
