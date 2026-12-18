#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="$ROOT/build/mini-vpc"
NS="minivpc-nl-test-$$"
cleanup(){ ip netns del "$NS" 2>/dev/null || true; }
trap cleanup EXIT
if [[ $EUID -ne 0 ]]; then echo "Run as root: sudo $0" >&2; exit 1; fi
[[ -x "$BIN" ]] || { echo "Build first: cmake -S . -B build && cmake --build build" >&2; exit 1; }
ip netns add "$NS"
ip -n "$NS" link add dummy0 type dummy
ip -n "$NS" link set lo up
ip netns exec "$NS" "$BIN" netlink link-up dummy0
ip netns exec "$NS" "$BIN" netlink addr-add dummy0 192.0.2.10/24
ip netns exec "$NS" "$BIN" netlink route-add 198.51.100.0/24 dummy0
ip netns exec "$NS" "$BIN" netlink route-list | grep -q '198.51.100.0/24'
ip netns exec "$NS" "$BIN" netlink route-del 198.51.100.0/24 dummy0
ip netns exec "$NS" "$BIN" netlink addr-del dummy0 192.0.2.10/24
ip netns exec "$NS" "$BIN" netlink link-down dummy0
echo "PASS: Netlink link, IPv4 address and route add/delete operations"
