#!/usr/bin/env bash
# Scan for credentials with gitleaks and the project rules in .gitleaks.toml.
#   scripts/secret-scan.sh            # files tracked by this repository (same as CI)
#   scripts/secret-scan.sh klipper    # a directory, e.g. a submodule
set -euo pipefail
cd "$(dirname "$0")/.."
ROOT=$PWD

if [ $# -eq 0 ]; then
  # Only this repository's own tracked files: no submodules, no build output.
  SCAN=$(mktemp -d)
  trap 'rm -rf "$SCAN"' EXIT
  git ls-files -z --cached --exclude-standard \
    | grep -z -v -x -F -e klipper -e moonraker \
    | rsync -a --from0 --files-from=- ./ "$SCAN/"
  cp .gitleaks.toml "$SCAN/"
else
  SCAN="$ROOT/$1"
  cp .gitleaks.toml "$SCAN/.gitleaks-arco.toml"
  trap 'rm -f "$SCAN/.gitleaks-arco.toml"' EXIT
fi

CFG=/repo/.gitleaks.toml
[ $# -eq 0 ] || CFG=/repo/.gitleaks-arco.toml
docker run --rm -v "$SCAN":/repo zricethezav/gitleaks:v8.30.1 \
  dir /repo --config "$CFG" --redact --no-banner -v
