#!/usr/bin/env bash
set -euo pipefail
sudo apt-get update
sudo apt-get install -y build-essential cmake pkg-config iproute2 iputils-ping tcpdump nftables sqlite3 libsqlite3-dev git cppcheck
