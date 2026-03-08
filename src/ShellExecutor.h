#pragma once
#include <string>

struct CommandResult {
    std::string output;
    int exitCode = -1;
    bool launched = false;
};

class ShellExecutor {
public:
    // Executes a shell command and returns output and status.
    // Handles stateful commands like 'cd' intrinsically.
    static CommandResult execute(const std::string& command);
};
