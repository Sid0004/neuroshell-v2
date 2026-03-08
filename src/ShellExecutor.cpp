#include "ShellExecutor.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#include <string>

namespace {
std::string trimCopy(const std::string& input) {
    size_t first = input.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = input.find_last_not_of(" \t\r\n");
    return input.substr(first, last - first + 1);
}
}

CommandResult ShellExecutor::execute(const std::string& command) {
    CommandResult execResult;
    if (command.empty()) {
        execResult.output = "No command provided.\n";
        return execResult;
    }

    const std::string trimmedCommand = trimCopy(command);
    if (trimmedCommand == "cls") {
        execResult.launched = true;
        execResult.exitCode = 0;
        execResult.output = "Use /clear to clear the NeuroShell screen.\n";
        return execResult;
    }

    // Handle 'cd' natively to persist state
    if (trimmedCommand.rfind("cd ", 0) == 0 || trimmedCommand == "cd") {
        std::string path = trimmedCommand.length() > 3 ? trimmedCommand.substr(3) : "";
        path.erase(0, path.find_first_not_of(" \t"));
        size_t pathLast = path.find_last_not_of(" \t\r\n");
        if (pathLast == std::string::npos) path.clear();
        else path.erase(pathLast + 1);
        if (path.empty()) {
            execResult.launched = true;
            execResult.exitCode = 0;
            execResult.output = std::filesystem::current_path().string() + "\n";
            return execResult;
        }

        // Allow quoted paths: cd "C:\\Some Folder"
        if (path.size() >= 2 && path.front() == '"' && path.back() == '"') {
            path = path.substr(1, path.size() - 2);
        }

        try {
            std::filesystem::current_path(path);
            execResult.launched = true;
            execResult.exitCode = 0;
            execResult.output = "Changed directory to " + std::filesystem::current_path().string() + "\n";
            return execResult;
        } catch(const std::exception& e) {
            execResult.output = "cd: " + std::string(e.what()) + "\n";
            execResult.exitCode = 1;
            return execResult;
        }
    }

    // Build command line for cmd.exe. Current directory is set via CreateProcessA.
    std::string fullCmd = "cmd.exe /d /s /c \"" + command + "\"";
    std::string currentDir = std::filesystem::current_path().string();

    // ── Use CreateProcess + anonymous pipe to silence the console window ──
    SECURITY_ATTRIBUTES sa;
    sa.nLength              = sizeof(sa);
    sa.lpSecurityDescriptor = NULL;
    sa.bInheritHandle       = TRUE;

    HANDLE hReadPipe = NULL, hWritePipe = NULL;
    if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
        execResult.output = "Error: CreatePipe failed\n";
        return execResult;
    }
    // Do not inherit the read-end; child only writes
    SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si = {};
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;           // <<< KEY: never show a window
    si.hStdOutput  = hWritePipe;
    si.hStdError   = hWritePipe;
    si.hStdInput   = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi = {};
    BOOL ok = CreateProcessA(
        NULL,
        const_cast<char*>(fullCmd.c_str()),
        NULL, NULL,
        TRUE,
        CREATE_NO_WINDOW,
        NULL, currentDir.c_str(),
        &si, &pi
    );

    CloseHandle(hWritePipe); // Close write end so ReadFile unblocks at EOF

    if (!ok) {
        CloseHandle(hReadPipe);
        execResult.output = "Error: CreateProcess failed (" + std::to_string(GetLastError()) + ")\n";
        return execResult;
    }

    execResult.launched = true;

    // Read all output
    std::string rawOutput;
    char buf[4096];
    DWORD bytesRead;
    while (ReadFile(hReadPipe, buf, sizeof(buf) - 1, &bytesRead, NULL) && bytesRead > 0) {
        buf[bytesRead] = '\0';
        rawOutput += buf;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD processExit = 1;
    if (GetExitCodeProcess(pi.hProcess, &processExit)) {
        execResult.exitCode = static_cast<int>(processExit);
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hReadPipe);

    execResult.output = trimCopy(rawOutput);
    if (!execResult.output.empty()) {
        execResult.output.push_back('\n');
    } else if (execResult.exitCode == 0) {
        execResult.output = "[ok] Command completed with no output.\n";
    } else {
        execResult.output = "[error] Command failed with exit code " + std::to_string(execResult.exitCode) + " (no output).\n";
    }

    return execResult;
}
