# MiniVPC – Multi-tenant Linux VPC Networking Platform

MiniVPC is an educational cloud-networking control-plane and Linux dataplane project implemented in C++20. It models core AWS VPC concepts and builds a real Linux network-namespace lab.

## Current implementation status

| Capability | Status in this release |
|---|---|
| Tenant CRUD/list | Implemented; SQLite persistence |
| VPC create/list and CIDR validation | Implemented |
| Public/private subnet create/list and containment check | Implemented |
| IPAM host allocation | Implemented; first two addresses reserved |
| Per-subnet route configuration | Implemented in control-plane database |
| Security group and rule configuration | Implemented in control-plane database |
| Linux namespaces, bridges, veth and routed lab | Implemented using `iproute2` |
| Integration test and cleanup | Implemented |
| Native Netlink backend | Planned next milestone; current backend invokes `ip` via fork/exec |
| Kernel-enforced security groups | Not yet implemented; rules are stored as desired configuration |
| NAT/Internet gateway dataplane | Not yet implemented |
| VXLAN and VPC peering dataplane | Not yet implemented |
| Go REST API, Terraform provider, distributed HA controller | Planned; not represented as working features in this release |

This status table is intentional: a stored route or security-group rule is not the same thing as a route or firewall rule programmed into the Linux kernel.

## Architecture

- **Control plane:** C++20 CLI and SQLite state store for tenants, VPCs, subnets, allocations, routes and security-group rules.
- **Dataplane lab:** Linux network namespaces, Linux bridges, veth pairs and IPv4 forwarding.
- **Command execution:** `fork`/`execvp` argument vectors; no shell interpolation for network commands.
- **CI:** Jenkins pipeline builds, runs CTest, static checks when available, sanitizer build, privileged network integration test and package generation.

## Requirements

Ubuntu 22.04/24.04 VM, GCC 11+ (GCC 13+ recommended), CMake 3.20+, SQLite development headers, iproute2, iputils-ping. Root/sudo is required only for `lab setup`, `lab status` inspection of host resources, `lab test` and `lab cleanup`.

## Build

```bash
./scripts/install-deps.sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

## Control-plane demo (no root required)

```bash
./scripts/demo-control-plane.sh
```

State is stored in `~/.local/share/minivpc/state.db`. Override it for tests or separate environments:

```bash
MINIVPC_DB=/tmp/acme-vpc.db ./build/mini-vpc init
```

Example commands:

```bash
./build/mini-vpc tenant create acme
./build/mini-vpc vpc create acme production 10.20.0.0/16
./build/mini-vpc subnet create acme production public 10.20.1.0/24 public
./build/mini-vpc subnet create acme production private 10.20.2.0/24 private
./build/mini-vpc ipam allocate acme production public web-01
./build/mini-vpc route add acme production private 0.0.0.0/0 nat-gateway
./build/mini-vpc sg create acme production web-sg
./build/mini-vpc sg rule acme web-sg ingress tcp 443 0.0.0.0/0
./build/mini-vpc sg list acme
```

## Linux dataplane lab (requires root)

**Use a disposable Ubuntu VM.** The lab creates host-level bridge interfaces and network namespaces with the `mvp-` prefix.

```bash
sudo ./build/mini-vpc lab setup
sudo ./build/mini-vpc lab status
sudo ./build/mini-vpc lab test
sudo ./build/mini-vpc lab cleanup
```

The lab has a web namespace (`10.0.1.10/24`), database namespace (`10.0.2.10/24`), router namespace (`10.0.1.1/24`, `10.0.2.1/24`) and two Linux bridges. It intentionally allows routed web-to-database connectivity as a baseline; firewall enforcement is a later milestone.

## Jenkins CI/CD

1. Push this repository to GitHub.
2. Create a Jenkins Pipeline/Multibranch Pipeline pointing to the repository's `Jenkinsfile`.
3. Use a dedicated Ubuntu agent labelled `ubuntu-cpp-netns` with the packages from `scripts/install-deps.sh`.
4. Grant the agent narrowly scoped non-interactive sudo access for the integration-test operations, or run the dedicated agent as root inside a disposable VM. Do not use a shared production host.
5. Configure the GitHub webhook to Jenkins and credentials/host-key verification for optional staging deployment.

Pipeline stages: checkout, tool verification, CMake build, CTest, cppcheck (if installed), ASan/UBSan test build, privileged Linux integration test, release tarball and checksum, optional SSH staging deployment on `main`.

See [docs/ci-cd.md](docs/ci-cd.md).

## Safety and operational notes

- Never run the privileged network test on a shared Jenkins controller or production host.
- The lab uses fixed names and CIDRs. Run cleanup before recreating it; do not use these names for unrelated networking resources.
- The control-plane database is a local prototype database, not a distributed transactional store.
- Security-group rules and routes are configuration records in this release, not yet reconciled into nftables/kernel routing.
- Do not expose a future management API without authentication, authorization, input validation, TLS and audit logging.

## Roadmap

1. Replace `iproute2` command backend with native rtnetlink/libnl operations.
2. Add a desired-state reconciler and kernel route programming.
3. Implement nftables-based stateful security groups and NAT gateway.
4. Implement Internet gateway and controlled egress topology.
5. Add VXLAN tunnels and VPC peering.
6. Add Go REST API with authentication and RBAC.
7. Add metrics, structured logs, fault injection and performance tests.
8. Add Terraform provider and multi-node control-plane HA.

## Native Netlink engine (Phase 2 increment)

This revision adds a raw Linux `NETLINK_ROUTE` implementation for IPv4 link state,
address and route operations. It does not shell out to `ip` for these operations.

```bash
sudo ./build/mini-vpc netlink link-up eth0
sudo ./build/mini-vpc netlink addr-add dummy0 192.0.2.10/24
sudo ./build/mini-vpc netlink route-add 198.51.100.0/24 dummy0 192.0.2.1
sudo ./build/mini-vpc netlink route-list
```

Use a disposable VM and an interface created specifically for testing. These
commands change the current network namespace's kernel state. The Netlink engine
currently supports IPv4 and the main routing table; policy routing, multipath,
IPv6, namespace entry, bridge/veth creation and transactional rollback are later
increments. Run `netlink route-list` to inspect routes; do not experiment on the
VM's management interface or default route.
