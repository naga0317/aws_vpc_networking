#!/usr/bin/env bash
set -Eeuo pipefail

BIN="${1:-./build/mini-vpc}"
if [[ ! -x "$BIN" ]]; then
    echo "MiniVPC executable not found or not executable: $BIN" >&2
    exit 2
fi
BIN="$(realpath "$BIN")"

if [[ "$EUID" -eq 0 ]]; then
    SUDO=()
else
    SUDO=(sudo -n)
fi

cleanup() {
    echo '[CI] Cleaning up MiniVPC test resources...'
    "${SUDO[@]}" "$BIN" lab cleanup || true
}
trap cleanup EXIT INT TERM

# This runner must be a dedicated disposable Ubuntu VM. Removing stale resources
# with the mvp- prefix is intentional so a previously interrupted job can recover.
echo '[CI] Removing stale MiniVPC resources on the dedicated test runner...'
"${SUDO[@]}" "$BIN" lab cleanup || true

echo '[CI] Creating network topology...'
"${SUDO[@]}" "$BIN" lab setup

echo '[CI] Checking expected namespaces and bridges...'
for ns in mvp-web mvp-db mvp-router; do
    "${SUDO[@]}" ip netns list | awk '{print $1}' | grep -Fxq "$ns" || {
        echo "Expected namespace missing: $ns" >&2
        exit 1
    }
done
"${SUDO[@]}" ip link show mvp-br-pub >/dev/null
"${SUDO[@]}" ip link show mvp-br-prv >/dev/null

"${SUDO[@]}" "$BIN" lab status

echo '[CI] Testing routed web-to-database connectivity...'
"${SUDO[@]}" "$BIN" lab test

echo '[CI] Integration test passed.'
