#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NATIVE_BUILD_DIR="$ROOT_DIR/build"
WEB_BUILD_DIR="$ROOT_DIR/build-web"

echo "==> Dangadle: building native (Windows) and web targets"

if [[ ! -f "$NATIVE_BUILD_DIR/CMakeCache.txt" ]]; then
  echo "==> Native build directory not configured. Configuring..."
  cmake -S "$ROOT_DIR" -B "$NATIVE_BUILD_DIR"
fi

echo "==> Building native Release target"
cmake --build "$NATIVE_BUILD_DIR" --config Release -j 8

if [[ ! -f "$WEB_BUILD_DIR/CMakeCache.txt" ]]; then
  echo "==> Web build directory not configured. Configuring with emcmake..."
  emcmake cmake -S "$ROOT_DIR" -B "$WEB_BUILD_DIR" -G Ninja
fi

echo "==> Building web target"
cmake --build "$WEB_BUILD_DIR" -j 8

echo "==> Done"
echo "Native output: $NATIVE_BUILD_DIR/Release/Dangadle.exe"
echo "Web output dir: $WEB_BUILD_DIR/web"
