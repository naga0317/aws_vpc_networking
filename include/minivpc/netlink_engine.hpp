#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace minivpc {
struct RouteInfo { std::string destination; std::string gateway; std::string device; std::uint32_t table{}; std::uint8_t protocol{}; };
class NetlinkEngine {
public:
    NetlinkEngine();
    ~NetlinkEngine();
    NetlinkEngine(const NetlinkEngine&) = delete;
    NetlinkEngine& operator=(const NetlinkEngine&) = delete;
    void setLinkUp(const std::string& ifname, bool up = true);
    void addAddress(const std::string& ifname, const std::string& cidr);
    void deleteAddress(const std::string& ifname, const std::string& cidr);
    void addRoute(const std::string& destination, const std::string& device, const std::string& gateway = {});
    void deleteRoute(const std::string& destination, const std::string& device, const std::string& gateway = {});
    std::vector<RouteInfo> routes();
    static void validateInterfaceName(const std::string& ifname);
private:
    int fd_{-1};
    std::uint32_t sequence_{0};
    void transact(void* message, std::size_t length);
};
}
