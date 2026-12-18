#include "minivpc/command_runner.hpp"

#include <cerrno>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace minivpc {

CommandResult CommandRunner::run(const std::vector<std::string>& argv) {
    if (argv.empty()) {
        throw std::invalid_argument("Cannot execute an empty command");
    }

    int pipe_fds[2];
    if (pipe(pipe_fds) == -1) {
        throw std::runtime_error("pipe() failed: " + std::string(std::strerror(errno)));
    }

    const pid_t pid = fork();
    if (pid == -1) {
        const std::string error = std::strerror(errno);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        throw std::runtime_error("fork() failed: " + error);
    }

    if (pid == 0) {
        close(pipe_fds[0]);
        (void)dup2(pipe_fds[1], STDOUT_FILENO);
        (void)dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[1]);

        std::vector<char*> args;
        args.reserve(argv.size() + 1);
        for (const auto& item : argv) {
            args.push_back(const_cast<char*>(item.c_str()));
        }
        args.push_back(nullptr);
        execvp(args.front(), args.data());
        _exit(errno == ENOENT ? 127 : 126);
    }

    close(pipe_fds[1]);
    std::ostringstream captured;
    char buffer[4096];
    ssize_t bytes_read = 0;
    while ((bytes_read = read(pipe_fds[0], buffer, sizeof(buffer))) > 0) {
        captured.write(buffer, bytes_read);
    }
    close(pipe_fds[0]);

    int status = 0;
    if (waitpid(pid, &status, 0) == -1) {
        throw std::runtime_error("waitpid() failed: " + std::string(std::strerror(errno)));
    }

    int exit_code = 1;
    if (WIFEXITED(status)) {
        exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        exit_code = 128 + WTERMSIG(status);
    }

    return {exit_code, captured.str()};
}


} // namespace minivpc
