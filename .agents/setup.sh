#!/usr/bin/env bash
set -euo pipefail

# System audio tool needed by tools/make_voice.py.
if ! command -v ffmpeg >/dev/null 2>&1; then
  sudo apt-get update -qq
  sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends ffmpeg
fi

# Python packages needed by fm1-base font rasterization and audio/voice scripts.
if ! python3 -c 'import numpy, PIL' 2>/dev/null; then
  python3 -m pip install --no-input -q numpy pillow
fi

# Pinned Emscripten 6.0.10 via emsdk (matches fm1-base) for ./build.sh --web.
EMSDK_DIR="$HOME/.emsdk"
EMSDK_COMMIT="a2b92777574c2feda07994cd4f1079a3dfc151f8"
EMSDK_VERSION="6.0.10"
if [ ! -d "$EMSDK_DIR/.git" ]; then
  git clone -q https://github.com/emscripten-core/emsdk.git "$EMSDK_DIR"
fi
git -C "$EMSDK_DIR" checkout -q "$EMSDK_COMMIT"
if ! "$EMSDK_DIR/upstream/emscripten/emcc" --version 2>/dev/null | grep -q "6\.0\.10"; then
  "$EMSDK_DIR/emsdk" install "$EMSDK_VERSION"
  "$EMSDK_DIR/emsdk" activate "$EMSDK_VERSION"
fi

# Persist emsdk on PATH for non-interactive shells that source ~/.bashrc via BASH_ENV.
touch "$HOME/.bashrc"
sed -i '/case \$- in/,/esac/d' "$HOME/.bashrc" 2>/dev/null || true
grep -qxF 'export EMSDK="$HOME/.emsdk"' "$HOME/.bashrc" || echo 'export EMSDK="$HOME/.emsdk"' >> "$HOME/.bashrc"
grep -qxF 'export PATH="$HOME/.emsdk:$HOME/.emsdk/upstream/emscripten:$PATH"' "$HOME/.bashrc" || echo 'export PATH="$HOME/.emsdk:$HOME/.emsdk/upstream/emscripten:$PATH"' >> "$HOME/.bashrc"

# Check out pinned fm1-base and build the host simulator.
./build.sh --host

# Fetch pinned JieLi toolchain, AC79 SDK files, and fm1-reader for device and web builds.
"${FM1_BASE_DIR:-.deps/fm1-base}/tools/setup_toolchain.sh" --only jieli,ac79-sdk,fm1-reader
