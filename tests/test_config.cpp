#include "minivpc/command_runner.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

int main() {
    try {
        const auto result = minivpc::CommandRunner::run({"printf", "%s", "mini-vpc-unit-test"});
        if (result.exit_code != 0 || result.output != "mini-vpc-unit-test") {
            throw std::runtime_error("CommandRunner did not capture command output correctly");
        }
        const auto invalid = minivpc::CommandRunner::run({"mini-vpc-command-that-does-not-exist"});
        if (invalid.exit_code != 127) {
            throw std::runtime_error("Missing executable should return exit code 127");
        }
        std::cout << "All unit tests passed.\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Unit test failed: " << ex.what() << "\n";
        return 1;
    }
}
