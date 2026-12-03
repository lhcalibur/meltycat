#!/usr/bin/env bash
# Checks the probe's pure helpers (process match, level stats, sample clock) and the beat pipeline on synthetic audio.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
MIN_MACOS="11.0"
source "$ROOT/../../btt.sh"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
arch="$(uname -m)"
objects=()
while IFS= read -r o; do objects+=("$o"); done < <(compile_btt "$arch" "$TMP")
swiftc -O -swift-version 5 -import-objc-header "$ROOT/../../BTTBridge.h" \
    "$ROOT/Sources/TapStats.swift" "$ROOT/../../Sources/Beat.swift" "$ROOT/../../Sources/Groove.swift" "$ROOT"/Tests/*.swift "${objects[@]}" -o "$TMP/tests"
"$TMP/tests"
