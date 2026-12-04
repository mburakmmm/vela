#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
OUT_DIR="$ROOT_DIR/build/bench_competitors"
mkdir -p "$OUT_DIR/electron_node" "$OUT_DIR/tauri_target"

echo "=== 1. Building Vela release bench binary ==="
(cd "$ROOT_DIR" && noxc build -o "$OUT_DIR/vela-app" benchmarks/competitors/vela_app/main.nox)

echo "=== 2. Preparing Electron bench app (Chromium+Node runtime) ==="
if [ -n "${SSL_CERT_FILE:-}" ]; then
  export CARGO_HTTP_CAINFO="${SSL_CERT_FILE}"
fi
if [ ! -d "$OUT_DIR/electron_node/node_modules/electron/dist/Electron.app" ]; then
  cp "$ROOT_DIR/benchmarks/competitors/electron_app/package.json" "$OUT_DIR/electron_node/package.json"
  (cd "$OUT_DIR/electron_node" && npm install --no-audit --no-fund electron@35.2.0)
  if [ ! -d "$OUT_DIR/electron_node/node_modules/electron/dist/Electron.app" ]; then
    ZIP_PATH="$OUT_DIR/electron-v35.2.0-darwin-arm64.zip"
    if [ ! -f "$ZIP_PATH" ]; then
      curl -fL --retry 3 "https://github.com/electron/electron/releases/download/v35.2.0/electron-v35.2.0-darwin-arm64.zip" -o "$ZIP_PATH"
    fi
    rm -rf "$OUT_DIR/electron_node/node_modules/electron/dist"
    mkdir -p "$OUT_DIR/electron_node/node_modules/electron/dist"
    ditto -x -k "$ZIP_PATH" "$OUT_DIR/electron_node/node_modules/electron/dist"
    printf "Electron.app/Contents/MacOS/Electron" > "$OUT_DIR/electron_node/node_modules/electron/path.txt"
  fi
fi
rm -rf "$OUT_DIR/electron_pkg"
mkdir -p "$OUT_DIR/electron_pkg"
cp "$ROOT_DIR/benchmarks/competitors/electron_app/package.json" "$OUT_DIR/electron_pkg/"
cp "$ROOT_DIR/benchmarks/competitors/electron_app/main.js" "$OUT_DIR/electron_pkg/"
cp "$ROOT_DIR/benchmarks/competitors/electron_app/preload.js" "$OUT_DIR/electron_pkg/"
cp "$ROOT_DIR/benchmarks/competitors/electron_app/index.html" "$OUT_DIR/electron_pkg/"
rm -f "$OUT_DIR/electron.tar.gz" "$OUT_DIR/vela.tar.gz" "$OUT_DIR/tauri.tar.gz" "$OUT_DIR/wails.tar.gz"

echo "=== 3. Building Tauri v2 Rust release binary ==="
(cd "$ROOT_DIR/benchmarks/competitors/tauri_app" && CARGO_TARGET_DIR="$OUT_DIR/tauri_target" cargo build --release)
cp "$OUT_DIR/tauri_target/release/vela-competitor-tauri" "$OUT_DIR/tauri-app"

echo "=== 4. Building Wails v2 Go production binary ==="
(cd "$ROOT_DIR/benchmarks/competitors/wails_app" && go mod tidy && CGO_LDFLAGS="-framework UniformTypeIdentifiers" go build -tags desktop,production -ldflags "-s -w" -o "$OUT_DIR/wails-app" .)

echo "=== Built Artifacts ==="
ls -lh "$OUT_DIR/vela-app" "$OUT_DIR/tauri-app" "$OUT_DIR/wails-app"
du -sh "$OUT_DIR/electron_node/node_modules/electron/dist/Electron.app"
