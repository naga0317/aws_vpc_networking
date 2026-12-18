# Engineering roadmap

## Milestone A – Persistent control-plane model (included)
Tenants, VPCs, public/private subnets, IPAM allocation, route records and security-group rule records in SQLite.

## Milestone B – Linux namespace dataplane lab (included)
Namespaces, veth pairs, bridges, router namespace, IPv4 forwarding, connectivity test and cleanup.

## Milestone C – Native Netlink (next)
Implement link/address/route operations with rtnetlink/libnl, ACK/error handling, sequence numbers, multipart dump handling and idempotent reconciliation.

## Milestone D – Security and NAT dataplane
Translate stateful security-group rules and NAT policies into nftables sets/chains with conntrack. Add rule ordering, default-deny ingress, explicit egress policy and integration tests.

## Milestone E – Internet gateway and VXLAN
Build a controlled uplink namespace, NAT/forwarding policy, VXLAN VTEPs, MTU handling, FDB management and multi-host tests.

## Milestone F – API and production hardening
Go REST API, authentication, RBAC, audit trail, migrations, metrics, structured logs, HA controller, Terraform provider and end-to-end failure tests.

## Phase 2 increment: native IPv4 rtnetlink

Implemented in `NetlinkEngine` using a `NETLINK_ROUTE` socket (not `ip` command
wrappers): interface administrative state, IPv4 address add/delete, IPv4 main-table
route add/delete and route dump. The CLI exposes these operations under `netlink`.

Run the isolated privileged integration test with:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build -j"$(nproc)"
sudo ./ci/test-netlink-engine.sh
```

Current boundaries: IPv4 only; main routing table only; existing interfaces only;
no link creation, namespace switching, policy routing, multipath, IPv6 or rollback
transaction. The integration script creates a temporary network namespace and dummy
interface, and removes the namespace on exit.
