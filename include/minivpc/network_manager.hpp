#pragma once

#include <string>
#include <vector>

namespace minivpc {

class NetworkManager {
public:
    void setup();
    void status();
    void testConnectivity();
    void cleanup();

private:
    void run(const std::vector<std::string>& argv, bool allow_failure = false) const;
    bool namespaceExists(const std::string& name) const;
    bool linkExists(const std::string& name) const;
    void createNamespace(const std::string& name) const;
    void createBridge(const std::string& name) const;
    void createVeth(const std::string& host_if,
                    const std::string& peer_if,
                    const std::string& namespace_name,
                    const std::string& namespace_if,
                    const std::string& bridge) const;
};

} // namespace minivpc
