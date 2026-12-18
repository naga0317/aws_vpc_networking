#!/usr/bin/env bash
set -Eeuo pipefail

BIN="${1:-build/mini-vpc}"
VERSION="${2:-dev}"
BUILD_NUMBER="${3:-local}"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DIST_DIR="$ROOT_DIR/dist"
STAGE_DIR="$DIST_DIR/stage"

[[ -x "$ROOT_DIR/$BIN" || -x "$BIN" ]] || { echo "Binary not found: $BIN" >&2; exit 1; }
mkdir -p "$STAGE_DIR/usr/local/bin" "$STAGE_DIR/usr/share/doc/mini-vpc"
cp "$BIN" "$STAGE_DIR/usr/local/bin/mini-vpc"
cp "$ROOT_DIR/README.md" "$STAGE_DIR/usr/share/doc/mini-vpc/README.md"
cp "$ROOT_DIR/docs/architecture.md" "$STAGE_DIR/usr/share/doc/mini-vpc/architecture.md"

PACKAGE="mini-vpc-${VERSION}-${BUILD_NUMBER}.tar.gz"
tar -C "$STAGE_DIR" -czf "$DIST_DIR/$PACKAGE" .
(
    cd "$DIST_DIR"
    sha256sum "$PACKAGE" > "$PACKAGE.sha256"
)
rm -rf "$STAGE_DIR"
echo "Created $DIST_DIR/$PACKAGE"
echo "Created $DIST_DIR/$PACKAGE.sha256"
