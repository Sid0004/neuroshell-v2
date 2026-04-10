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
    AIClient::setGeminiApiKey(ConfigManager::getApiKey("gemini"));
    AIClient::setGroqApiKey(ConfigManager::getApiKey("groq"));

    fmt::print(fg(fmt::color::cyan) | fmt::emphasis::bold, "Welcome to NeuroShell - AI Powered Terminal\n");
    fmt::print("Prefix commands with ");
    fmt::print(fg(fmt::color::yellow), "ask ");
    fmt::print("to use natural language (e.g. 'ask list all files by date').\n");
    fmt::print("App Commands: /key [provider] [API_KEY], /exit\n\n");

    if (ConfigManager::getApiKey("gemini").empty() && ConfigManager::getApiKey("groq").empty()) {
        fmt::print(fg(fmt::color::red), "Warning: No cloud key set! Use '/key groq YOUR_KEY' or '/key gemini YOUR_KEY'.\n\n");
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
        } else if (input == "/key" || input.rfind("/key ", 0) == 0) {
            std::string arg = input.size() > 5 ? input.substr(5) : "";
            trim(arg);

            if (arg.empty() || arg == "show") {
                const bool hasGroq = !ConfigManager::getApiKey("groq").empty();
                const bool hasGemini = !ConfigManager::getApiKey("gemini").empty();
                fmt::print("Keys file: {}\n", ConfigManager::getWorkspaceConfigPath());
                fmt::print("groq_api_key: {}\n", hasGroq ? "set" : "not set");
                fmt::print("gemini_api_key: {}\n", hasGemini ? "set" : "not set");
                continue;
            }

            std::string provider = "gemini";
            std::string key = arg;
            if (arg.rfind("groq ", 0) == 0) {
                provider = "groq";
                key = arg.substr(5);
                trim(key);
            } else if (arg.rfind("gemini ", 0) == 0) {
                provider = "gemini";
                key = arg.substr(7);
                trim(key);
            }

            if (key.empty()) {
                fmt::print(fg(fmt::color::red), "Missing key. Usage: /key groq YOUR_KEY\n");
                continue;
            }

            ConfigManager::saveApiKey(provider, key);
            if (provider == "groq") {
                AIClient::setGroqApiKey(key);
            } else {
                AIClient::setGeminiApiKey(key);
            }
            fmt::print(fg(fmt::color::green), "{} API key saved successfully.\n", provider);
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
