# MiniVPC architecture

```text
CLI / future Go API
        |
        v
C++ control plane ---------------- SQLite state DB
  | tenant / VPC / subnet
  | IPAM / route / SG desired state
  v
Dataplane adapter (current: iproute2 fork/exec)
        |
        v
Linux kernel networking
  namespaces -- veth -- bridges -- router namespace
```

## Trust boundaries

- Tenant ownership is represented in the database by foreign-key relationships from VPCs to tenants and subnets to VPCs.
- Network namespaces isolate network stacks; bridges provide subnet-local L2 switching.
- The router namespace has one interface in each subnet and IPv4 forwarding enabled.
- The host remains outside tenant namespaces. The lab does not enable host Internet forwarding or install host-wide NAT rules.

## Packet path

Web namespace `10.0.1.10` sends packets for `10.0.2.10` to default gateway `10.0.1.1`. The router namespace performs a route lookup for connected route `10.0.2.0/24`, forwards via its second interface, and the private bridge delivers the packet to the database namespace.

## Future reconciliation design

Desired objects are stored in SQLite. A reconciler will compare desired state with observed kernel state and apply idempotent operations through rtnetlink and nftables. The current release does not claim that database route/security policy records are already applied to the kernel.
