#!/usr/bin/env bash
set -euo pipefail

# Build and install Toolbox Carousel (FlipUtils) v2.2.0 onto a Pebble Time 2 / Emery watch or emulator.
# Usage:
#   ./scripts/install.sh                   # install on Emery emulator
#   ./scripts/install.sh --phone <phone-ip> # install directly to your phone IP
#   ./scripts/install.sh --cloudpebble     # install via CloudPebble / phone bridge

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

export PATH="$HOME/.local/bin:$HOME/.local/share/mise/installs/node/22.5.1/bin:/opt/homebrew/bin:/usr/local/bin:$PATH"

if ! command -v pebble >/dev/null 2>&1; then
  echo "Error: 'pebble' CLI not found on PATH." >&2
  exit 1
fi

echo "==> Building Toolbox Carousel (FlipUtils) v2.2.0 (SDK 4.44 / Manifest v2)..."
pebble build

if [ "$#" -eq 0 ]; then
  echo "==> Installing on Emery emulator..."
  pebble install --emulator emery build/pebble_flip_utils.pbw
  echo "==> Done! Open settings with: pebble emu-app-config"
else
  echo "==> Installing with args: $*"
  pebble install "$@" build/pebble_flip_utils.pbw
fi
