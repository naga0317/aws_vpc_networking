#!/usr/bin/env bash
set -euo pipefail
BIN="${1:-./build/mini-vpc}"
"$BIN" init
"$BIN" tenant create acme
"$BIN" vpc create acme production 10.20.0.0/16
"$BIN" subnet create acme production public 10.20.1.0/24 public
"$BIN" subnet create acme production private 10.20.2.0/24 private
"$BIN" ipam allocate acme production public web-01
"$BIN" ipam allocate acme production private db-01
"$BIN" route add acme production private 0.0.0.0/0 nat-gateway
"$BIN" sg create acme production web-sg
"$BIN" sg rule acme web-sg ingress tcp 443 0.0.0.0/0
"$BIN" tenant list
"$BIN" vpc list acme
"$BIN" subnet list acme production
"$BIN" route list acme production private
"$BIN" sg list acme
