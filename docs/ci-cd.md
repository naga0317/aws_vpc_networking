# Jenkins CI/CD setup

## Jenkins agent

Use a dedicated disposable Ubuntu VM as a Jenkins agent with label `ubuntu-cpp-netns`. Install packages with `scripts/install-deps.sh`. The agent needs a C++20 compiler, CMake, SQLite development headers, iproute2 and ping.

The privileged integration stage creates Linux network namespaces and bridges. Keep it off shared controllers and production hosts. Configure narrowly scoped non-interactive sudo for the dedicated agent, or use an isolated disposable root agent. The integration script only manages resources with the MiniVPC `mvp-` names.

## Pipeline stages

1. Checkout source.
2. Verify compiler, CMake, iproute2 and SQLite.
3. Configure and build Release binary.
4. Run CTest.
5. Run cppcheck if installed.
6. Build and test with AddressSanitizer and UndefinedBehaviorSanitizer.
7. Create namespace/bridge topology, inspect it, ping across router and clean it up.
8. Package binary and documentation into a versioned tarball with SHA-256 checksum.
9. Optionally deploy the package to staging over SSH on `main` when `DEPLOY_HOST` is set.

## GitHub integration

Create a Jenkins Pipeline or Multibranch Pipeline using the repository Jenkinsfile. Configure GitHub webhook push events to `https://<jenkins-host>/github-webhook/`. Use HTTPS, authentication and restricted ingress. Do not expose an unauthenticated Jenkins instance to the Internet.

## Optional staging deployment

Configure Jenkins SSH credential `minivpc-deploy-key`, environment variables `DEPLOY_HOST` and `DEPLOY_USER`, and pinned remote host keys. Install `ci/deploy-mini-vpc.sh` as `/usr/local/sbin/deploy-mini-vpc` on the staging host with root ownership and restrictive permissions. Deployment installs versioned releases under `/opt/mini-vpc` and updates `current` only after extraction succeeds.

The program is currently a CLI tool, not a long-running daemon; systemd is not required for this release.
