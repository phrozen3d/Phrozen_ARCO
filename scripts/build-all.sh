#!/usr/bin/env bash
# Build every open-source ARCO component inside the reproducible Docker image
# and collect the results in out/.
#
#   scripts/build-all.sh            # build the image (if needed) and everything
#
# Requirements: Docker, git submodules initialised (git submodule update --init).
set -euo pipefail
cd "$(dirname "$0")/.."

IMAGE=${IMAGE:-arco-build}
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  docker build --platform linux/arm64 -t "$IMAGE" docker/
fi

docker run --rm --platform linux/arm64 -v "$PWD":/src -w /src "$IMAGE" bash -euo pipefail -c '
  rm -rf out && mkdir -p out
  echo "== screen-app (voronFDM)"
  make -C screen-app clean >/dev/null
  make -C screen-app BOARD=mks -j"$(nproc)" >/dev/null
  make -C screen-app BOARD=prz -j"$(nproc)" >/dev/null
  cp screen-app/build/mks/voronFDM out/voronFDM-mks
  cp screen-app/build/prz/voronFDM out/voronFDM-prz

  echo "== ota (ota_control)"
  make -C ota clean >/dev/null
  make -C ota -j"$(nproc)" >/dev/null 2>&1 || make -C ota
  cp ota/build/ota_control out/

  echo "== leveling-board (STM32F103)"
  make -C leveling-board clean >/dev/null
  make -C leveling-board -j"$(nproc)" 2>&1 | grep -E "FLASH:|RAM:" || true
  cp leveling-board/build/arco-leveling.hex leveling-board/build/arco-leveling.bin out/

  echo "== klipper MCU (MKS SKIPR / STM32F407)"
  make -C klipper clean >/dev/null 2>&1 || true
  cp config/klipper-mcu-skipr.config klipper/.config
  make -C klipper olddefconfig >/dev/null
  make -C klipper -j"$(nproc)" >/dev/null
  cp klipper/out/klipper.bin out/klipper-skipr.bin
  rm -f klipper/.config

  echo "== phrozen_dev Klipper plugin (syntax check)"
  python3 -m py_compile klipper/klippy/extras/phrozen_dev/*.py
  find klipper -name "__pycache__" -prune -exec rm -rf {} + 2>/dev/null || true

  (cd out && sha256sum * > SHA256SUMS)
  echo "== done"; ls -l out
'
