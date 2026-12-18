#pragma once

#include <string>
#include <vector>

namespace minivpc {

struct CommandResult {
    int exit_code{};
    std::string output;
};

class CommandRunner {
public:
    // Executes argv directly (no shell interpretation).
    static CommandResult run(const std::vector<std::string>& argv);
};

} // namespace minivpc
