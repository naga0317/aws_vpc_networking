#include "minivpc/network_manager.hpp"
#include "minivpc/command_runner.hpp"

#include <iostream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>

namespace minivpc {
namespace {
constexpr const char* kWebNs = "mvp-web";
constexpr const char* kDbNs = "mvp-db";
constexpr const char* kRouterNs = "mvp-router";
constexpr const char* kPublicBridge = "mvp-br-pub";
constexpr const char* kPrivateBridge = "mvp-br-prv";
}

void NetworkManager::run(const std::vector<std::string>& argv, bool allow_failure) const {
    const auto result = CommandRunner::run(argv);
    if (result.exit_code != 0 && !allow_failure) {
        std::string command;
        for (const auto& part : argv) {
            if (!command.empty()) command += ' ';
            command += part;
        }
        throw std::runtime_error("Command failed (exit " + std::to_string(result.exit_code) + "): " +
                                 command + (result.output.empty() ? "" : "\n" + result.output));
    }
    if (!result.output.empty()) std::cout << result.output;
}

bool NetworkManager::namespaceExists(const std::string& name) const {
    return CommandRunner::run({"ip", "netns", "list"}).output.find(name) != std::string::npos;
}

bool NetworkManager::linkExists(const std::string& name) const {
    return CommandRunner::run({"ip", "link", "show", name}).exit_code == 0;
}

void NetworkManager::createNamespace(const std::string& name) const {
    run({"ip", "netns", "add", name});
    run({"ip", "-n", name, "link", "set", "lo", "up"});
}

void NetworkManager::createBridge(const std::string& name) const {
    run({"ip", "link", "add", name, "type", "bridge"});
    run({"ip", "link", "set", name, "up"});
}

void NetworkManager::createVeth(const std::string& host_if,
                                const std::string& peer_if,
                                const std::string& namespace_name,
                                const std::string& namespace_if,
                                const std::string& bridge) const {
    run({"ip", "link", "add", host_if, "type", "veth", "peer", "name", peer_if});
    run({"ip", "link", "set", peer_if, "netns", namespace_name});
    run({"ip", "link", "set", host_if, "master", bridge});
    run({"ip", "link", "set", host_if, "up"});
    run({"ip", "-n", namespace_name, "link", "set", peer_if, "name", namespace_if});
    run({"ip", "-n", namespace_name, "link", "set", namespace_if, "up"});
}

void NetworkManager::setup() {
    if (geteuid() != 0) throw std::runtime_error("Setup requires root. Run with sudo.");

    for (const std::string name : {kWebNs, kDbNs, kRouterNs}) {
        if (namespaceExists(name)) throw std::runtime_error("Namespace already exists: " + name + ". Run cleanup first.");
    }
    for (const std::string name : {kPublicBridge, kPrivateBridge}) {
        if (linkExists(name)) throw std::runtime_error("Bridge already exists: " + name + ". Run cleanup first.");
    }

    std::cout << "[1/7] Creating network namespaces...\n";
    createNamespace(kWebNs);
    createNamespace(kDbNs);
    createNamespace(kRouterNs);

    std::cout << "[2/7] Creating public/private Linux bridges...\n";
    createBridge(kPublicBridge);
    createBridge(kPrivateBridge);

    std::cout << "[3/7] Connecting web namespace to public subnet...\n";
    createVeth("mvp-web-h", "mvp-web-p", kWebNs, "eth0", kPublicBridge);
    run({"ip", "-n", kWebNs, "addr", "add", "10.0.1.10/24", "dev", "eth0"});

    std::cout << "[4/7] Connecting database namespace to private subnet...\n";
    createVeth("mvp-db-h", "mvp-db-p", kDbNs, "eth0", kPrivateBridge);
    run({"ip", "-n", kDbNs, "addr", "add", "10.0.2.10/24", "dev", "eth0"});

    std::cout << "[5/7] Connecting router to both subnets...\n";
    createVeth("mvp-rtr-pub", "mvp-rtr-pub-ns", kRouterNs, "eth0", kPublicBridge);
    run({"ip", "-n", kRouterNs, "addr", "add", "10.0.1.1/24", "dev", "eth0"});
    createVeth("mvp-rtr-prv", "mvp-rtr-prv-ns", kRouterNs, "eth1", kPrivateBridge);
    run({"ip", "-n", kRouterNs, "addr", "add", "10.0.2.1/24", "dev", "eth1"});

    std::cout << "[6/7] Enabling IPv4 forwarding and configuring default routes...\n";
    run({"ip", "netns", "exec", kRouterNs, "sysctl", "-w", "net.ipv4.ip_forward=1"});
    run({"ip", "-n", kWebNs, "route", "add", "default", "via", "10.0.1.1"});
    run({"ip", "-n", kDbNs, "route", "add", "default", "via", "10.0.2.1"});

    std::cout << "[7/7] MiniVPC topology created successfully.\n";
    std::cout << "Web: 10.0.1.10  | Router: 10.0.1.1 / 10.0.2.1 | DB: 10.0.2.10\n";
}

void NetworkManager::status() {
    std::cout << "=== MiniVPC namespaces ===\n";
    run({"ip", "netns", "list"}, true);
    std::cout << "=== MiniVPC bridges ===\n";
    run({"ip", "-br", "link", "show", "mvp-br-pub"}, true);
    run({"ip", "-br", "link", "show", "mvp-br-prv"}, true);
    std::cout << "=== Web namespace addresses/routes ===\n";
    run({"ip", "-n", kWebNs, "-br", "addr"}, true);
    run({"ip", "-n", kWebNs, "route"}, true);
    std::cout << "=== Router namespace addresses/routes ===\n";
    run({"ip", "-n", kRouterNs, "-br", "addr"}, true);
    run({"ip", "-n", kRouterNs, "route"}, true);
    std::cout << "=== Database namespace addresses/routes ===\n";
    run({"ip", "-n", kDbNs, "-br", "addr"}, true);
    run({"ip", "-n", kDbNs, "route"}, true);
}

void NetworkManager::testConnectivity() {
    if (geteuid() != 0) throw std::runtime_error("Connectivity test requires root. Run with sudo.");
    std::cout << "Pinging database from web namespace (10.0.1.10 -> 10.0.2.10)...\n";
    run({"ip", "netns", "exec", kWebNs, "ping", "-c", "3", "-W", "2", "10.0.2.10"});
    std::cout << "PASS: Web-to-database connectivity works through the router.\n";
}

void NetworkManager::cleanup() {
    if (geteuid() != 0) throw std::runtime_error("Cleanup requires root. Run with sudo.");
    std::cout << "Removing MiniVPC namespaces...\n";
    for (const std::string name : {kWebNs, kDbNs, kRouterNs}) {
        run({"ip", "netns", "del", name}, true);
    }
    std::cout << "Removing MiniVPC bridges...\n";
    run({"ip", "link", "del", kPublicBridge}, true);
    run({"ip", "link", "del", kPrivateBridge}, true);
    std::cout << "MiniVPC cleanup complete.\n";
}

} // namespace minivpc
