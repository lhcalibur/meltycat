#!/usr/bin/env bash
# Builds a universal (arm64 + x86_64) meltycat.app into macos/build.
# Usage: bash macos/build.sh [version]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
APP_NAME="meltycat"
BUNDLE_ID="io.github.viztopia.meltycat"
VERSION="${1:-0.0.0}"
MIN_MACOS="11.0"

OUT="$ROOT/build"
APP="$OUT/$APP_NAME.app"
CONTENTS="$APP/Contents"
MACOS_DIR="$CONTENTS/MacOS"
RES_DIR="$CONTENTS/Resources"

shopt -s nullglob
SOURCES=("$ROOT"/Sources/*.swift)
if [ ${#SOURCES[@]} -eq 0 ]; then
    echo "No Swift sources found in $ROOT/Sources" >&2
    exit 1
fi

rm -rf "$OUT"
mkdir -p "$MACOS_DIR" "$RES_DIR"

cp "$ROOT/Info.plist" "$CONTENTS/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString $VERSION" "$CONTENTS/Info.plist"
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion $VERSION" "$CONTENTS/Info.plist"

# Built-in skins and the AI guide are shared with other platforms in the repository's skins folder.
mkdir -p "$RES_DIR/skins"
cp "$ROOT/../skins/"*.meltycat "$RES_DIR/skins/"
cp "$ROOT/../skins/AI-GUIDE.md" "$RES_DIR/AI-GUIDE.md"
# The built-in Encounter files are the shared ones in the repository's encounters folder.
mkdir -p "$RES_DIR/encounters"
cp "$ROOT/../encounters/crab/crab.meltyencounter" "$RES_DIR/encounters/"
cp "$ROOT/../encounters/paper-ball/paper-ball.meltyencounter" "$RES_DIR/encounters/"
cp "$ROOT/../encounters/GUIDE.md" "$RES_DIR/encounters/"

# The permission prompt's text, in the Mac's language.
cp -R "$ROOT/Resources/"*.lproj "$RES_DIR/"
if [ -f "$ROOT/Resources/AppIcon.icns" ]; then
    cp "$ROOT/Resources/AppIcon.icns" "$RES_DIR/AppIcon.icns"
fi

FLAGS=(
    -O
    -swift-version 5
    -framework AppKit
    -framework CoreGraphics
    -framework QuartzCore
    -framework CoreAudio
    -framework ServiceManagement
    -import-objc-header "$ROOT/BTTBridge.h"
    -Xlinker -weak-lswiftCoreAudio
)

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
# The vendored beat tracker (third_party/btt, MIT) is compiled in; its notice ships beside the app's resources.
source "$ROOT/btt.sh"
cp "$BTT_DIR/LICENSE" "$RES_DIR/BTT-LICENSE.txt"
BTT_ARM64=()
while IFS= read -r o; do BTT_ARM64+=("$o"); done < <(compile_btt arm64 "$TMP")
BTT_X86_64=()
while IFS= read -r o; do BTT_X86_64+=("$o"); done < <(compile_btt x86_64 "$TMP")

echo "==> Compiling arm64"
swiftc "${FLAGS[@]}" -target "arm64-apple-macos$MIN_MACOS" "${SOURCES[@]}" "${BTT_ARM64[@]}" -o "$TMP/${APP_NAME}_arm64"

echo "==> Compiling x86_64"
swiftc "${FLAGS[@]}" -target "x86_64-apple-macos$MIN_MACOS" "${SOURCES[@]}" "${BTT_X86_64[@]}" -o "$TMP/${APP_NAME}_x86_64"

echo "==> Creating universal binary"
lipo -create "$TMP/${APP_NAME}_arm64" "$TMP/${APP_NAME}_x86_64" -output "$MACOS_DIR/$APP_NAME"
# Music needs macOS 14.2; below it libswiftCoreAudio may be missing, and a strong link would stop the app launching.
for arch in arm64 x86_64; do
    if ! otool -arch "$arch" -l "$MACOS_DIR/$APP_NAME" | grep -A2 LC_LOAD_WEAK_DYLIB | grep -q libswiftCoreAudio; then
        echo "libswiftCoreAudio is not weakly linked ($arch)" >&2
        exit 1
    fi
done
lipo -info "$MACOS_DIR/$APP_NAME"

# Apple Silicon refuses to run unsigned binaries. Releases are signed with the MeltyCat certificate, so macOS keeps a
# permission granted to one version for the next; any other build is signed ad hoc and is a new app to the system.
# MELTYCAT_SIGN_IDENTITY is the certificate's SHA-1, MELTYCAT_SIGN_KEYCHAIN the keychain file holding it.
if [[ -n "${MELTYCAT_SIGN_IDENTITY:-}" ]]; then
    echo "==> Signing (MeltyCat certificate)"
    SEARCH=()
    while IFS= read -r k; do SEARCH+=("$(echo "$k" | tr -d ' "')"); done < <(security list-keychains -d user)
    # codesign only finds an identity in a keychain on the search list, so list it just while signing.
    security list-keychains -d user -s "${SEARCH[@]}" "$MELTYCAT_SIGN_KEYCHAIN"
    trap 'security list-keychains -d user -s "${SEARCH[@]}"; rm -rf "$TMP"' EXIT
    codesign --force --deep --sign "$MELTYCAT_SIGN_IDENTITY" --keychain "$MELTYCAT_SIGN_KEYCHAIN" \
        --identifier "$BUNDLE_ID" "$APP"
    security list-keychains -d user -s "${SEARCH[@]}"
    codesign -d -r- "$APP" 2>&1 | grep -q 'certificate leaf' || { echo "error: not signed with the certificate" >&2; exit 1; }
else
    echo "==> Signing (ad hoc)"
    codesign --force --deep --sign - --identifier "$BUNDLE_ID" "$APP"
fi

echo "==> Built $APP"
