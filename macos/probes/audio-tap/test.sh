#!/usr/bin/env bash
# Checks the probe's pure helpers (process match, level stats, sample clock).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
swiftc -swift-version 5 "$ROOT/Sources/TapStats.swift" "$ROOT"/Tests/*.swift -o "$TMP/tests"
"$TMP/tests"
