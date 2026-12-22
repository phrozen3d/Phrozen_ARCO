#!/usr/bin/env bash
# Scan the working tree (and optionally the klipper submodule) for credentials.
#   scripts/secret-scan.sh            # this repository
#   scripts/secret-scan.sh klipper    # a sub-directory, e.g. the klipper submodule
set -euo pipefail
cd "$(dirname "$0")/.."
TARGET=${1:-.}
docker run --rm -v "$PWD":/repo zricethezav/gitleaks:latest \
  dir "/repo/$TARGET" --config /repo/.gitleaks.toml --redact --no-banner -v
