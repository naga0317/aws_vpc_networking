#!/usr/bin/env bash
# Install this script as /usr/local/sbin/deploy-mini-vpc on the staging host.
set -Eeuo pipefail

if [[ "$EUID" -ne 0 ]]; then
    echo 'Run this deployment helper as root.' >&2
    exit 1
fi

ARCHIVE="${1:?Usage: deploy-mini-vpc.sh /path/to/mini-vpc-release.tar.gz}"
[[ -f "$ARCHIVE" ]] || { echo "Archive not found: $ARCHIVE" >&2; exit 1; }

BASE=/opt/mini-vpc
RELEASES="$BASE/releases"
STAMP="$(date -u +%Y%m%dT%H%M%SZ)"
RELEASE="$RELEASES/$STAMP"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

mkdir -p "$RELEASES" "$RELEASE"
tar -xzf "$ARCHIVE" -C "$TMP"
install -m 0755 "$TMP/usr/local/bin/mini-vpc" "$RELEASE/mini-vpc"
install -m 0644 "$TMP/usr/share/doc/mini-vpc/README.md" "$RELEASE/README.md"

# Atomic symlink switch; preserve the previous release for manual rollback.
ln -s "$RELEASE" "$BASE/current.new"
mv -Tf "$BASE/current.new" "$BASE/current"
"$BASE/current/mini-vpc" --help >/dev/null
rm -f "$ARCHIVE"
echo "Deployed MiniVPC release: $RELEASE"
echo "Executable: $BASE/current/mini-vpc"
