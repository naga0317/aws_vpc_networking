#pragma once
#include <string>
#include <vector>
#include <sqlite3.h>

namespace minivpc {
class ControlPlane {
public:
    explicit ControlPlane(const std::string& db_path);
    ~ControlPlane();
    ControlPlane(const ControlPlane&) = delete;
    ControlPlane& operator=(const ControlPlane&) = delete;
    void init();
    void createTenant(const std::string& name);
    void listTenants();
    void createVpc(const std::string& tenant, const std::string& name, const std::string& cidr);
    void listVpcs(const std::string& tenant);
    void createSubnet(const std::string& tenant, const std::string& vpc, const std::string& name, const std::string& cidr, const std::string& kind);
    void listSubnets(const std::string& tenant, const std::string& vpc);
    void allocateIp(const std::string& tenant, const std::string& vpc, const std::string& subnet, const std::string& owner);
    void addRoute(const std::string& tenant, const std::string& vpc, const std::string& subnet, const std::string& destination, const std::string& target);
    void listRoutes(const std::string& tenant, const std::string& vpc, const std::string& subnet);
    void createSecurityGroup(const std::string& tenant, const std::string& vpc, const std::string& name);
    void addSecurityRule(const std::string& tenant, const std::string& group, const std::string& direction, const std::string& protocol, int port, const std::string& cidr);
    void listSecurityGroups(const std::string& tenant);
private:
    sqlite3* db_{};
    void exec(const std::string& sql);
    void ensureTenant(const std::string& name);
    static bool validCidr(const std::string& cidr);
};
}
