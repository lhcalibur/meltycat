#!/usr/bin/env bash
# Builds the standalone audio-tap probe app (universal, ad hoc signed) into ./build.
# Launch it with `open`, not directly, so macOS attributes the audio permission to the probe itself.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
APP="$ROOT/build/audiotap-probe.app"
MIN_MACOS="11.0"
rm -rf "$ROOT/build"
mkdir -p "$APP/Contents/MacOS"
cp "$ROOT/Info.plist" "$APP/Contents/Info.plist"
source "$ROOT/../../btt.sh"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
for arch in arm64 x86_64; do
    objects=()
    while IFS= read -r o; do objects+=("$o"); done < <(compile_btt "$arch" "$TMP")
    swiftc -O -swift-version 5 -framework CoreAudio -framework AppKit -target "$arch-apple-macos$MIN_MACOS" \
        -import-objc-header "$ROOT/../../BTTBridge.h" "$ROOT"/Sources/*.swift "$ROOT/../../Sources/Beat.swift" "$ROOT/../../Sources/Groove.swift" "${objects[@]}" -o "$TMP/probe_$arch"
done
lipo -create "$TMP/probe_arm64" "$TMP/probe_x86_64" -output "$APP/Contents/MacOS/audiotap-probe"
codesign --force --sign - --identifier io.github.viztopia.meltycat.audiotap-probe "$APP"
echo "Built $APP"
