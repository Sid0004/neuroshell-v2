#include <iostream>
#include <string>
#include <fmt/core.h>
#include <fmt/color.h>
#include "NetworkClient.h"
#include "AIClient.h"
#include "ShellExecutor.h"
#include "ConfigManager.h"

void trim(std::string &s) {
    s.erase(0, s.find_first_not_of(" \t"));
    s.erase(s.find_last_not_of(" \t") + 1);
}

int main() {
    ConfigManager::loadConfig();
    AIClient::setApiKey(ConfigManager::getApiKey());

    fmt::print(fg(fmt::color::cyan) | fmt::emphasis::bold, "Welcome to NeuroShell - AI Powered Terminal\n");
    fmt::print("Prefix commands with ");
    fmt::print(fg(fmt::color::yellow), "ask ");
    fmt::print("to use natural language (e.g. 'ask list all files by date').\n");
    fmt::print("App Commands: /key [GEMINI_API_KEY], /exit\n\n");

    if (ConfigManager::getApiKey().empty()) {
        fmt::print(fg(fmt::color::red), "Warning: Gemini API Key not set! Use '/key YOUR_KEY' first.\n\n");
    }

    while (true) {
        fmt::print(fg(fmt::color::cyan) | fmt::emphasis::bold, "NeuroShell");
        fmt::print(fg(fmt::color::green) | fmt::emphasis::bold, " > ");
        std::string input;
        if (!std::getline(std::cin, input)) break;
        trim(input);
        if (input.empty()) continue;
        
        if (input == "/exit") {
            break;
        } else if (input.rfind("/key ", 0) == 0) {
            std::string key = input.substr(5);
            trim(key);
            ConfigManager::saveApiKey(key);
            AIClient::setApiKey(key);
            fmt::print(fg(fmt::color::green), "API Key saved successfully.\n");
            continue;
        }

        if (input.rfind("ask ", 0) == 0) {
            std::string query = input.substr(4);
            fmt::print(fg(fmt::color::cyan), "Asking AI...\n");
            
            AIResponse resp = AIClient::translateCommand(query);
            
            if (resp.command.empty()) {
                fmt::print(fg(fmt::color::red), "AI Error: {}\n", resp.explanation);
                continue;
            }

            fmt::print(fg(fmt::color::yellow) | fmt::emphasis::bold, "Suggested Command: ");
            fmt::print("{}\n", resp.command);
            
            if (resp.isDangerous) {
                fmt::print(fg(fmt::color::red) | fmt::emphasis::bold, "⚠️  WARNING: This command is flagged as DANGEROUS!\n");
            }
            fmt::print(fg(fmt::color::light_gray), "Explanation: {}\n", resp.explanation);

            // Ask for confirmation
            while (true) {
                fmt::print("Execute? (Y/n) > ");
                std::string confirm;
                if (!std::getline(std::cin, confirm)) break;
                trim(confirm);
                
                if (confirm.empty() || confirm == "Y" || confirm == "y") {
                    fmt::print(fg(fmt::color::green), "Executing...\n");
                    CommandResult run = ShellExecutor::execute(resp.command);
                    fmt::print("{}", run.output);
                    break;
                } else if (confirm == "N" || confirm == "n") {
                    fmt::print(fg(fmt::color::yellow), "Aborted.\n");
                    break;
                }
            }
        } else {
            // Standard shell command execution
            CommandResult run = ShellExecutor::execute(input);
            fmt::print("{}", run.output);
        }
    }
    return 0;
}
