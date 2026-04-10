#include "ConfigManager.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <filesystem>

using json = nlohmann::json;

std::string ConfigManager::geminiApiKey = "";
std::string ConfigManager::groqApiKey = "";

namespace {
std::string lowerCopy(std::string input) {
    std::transform(input.begin(), input.end(), input.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return input;
}
}

std::string ConfigManager::homeConfigFilePath() {
    std::string homeDir;
    char* home = nullptr;
    size_t sz = 0;
    if (_dupenv_s(&home, &sz, "USERPROFILE") == 0 && home != nullptr) {
        homeDir = home;
        free(home);
    } else {
        homeDir = "."; // Fallback
    }
    return homeDir + "\\.neuroshell.json";
}

std::string ConfigManager::workspaceConfigFilePath() {
    try {
        return (std::filesystem::current_path() / "neuroshell.keys.json").string();
    } catch (...) {
        return "neuroshell.keys.json";
    }
}

std::string ConfigManager::getWorkspaceConfigPath() {
    return workspaceConfigFilePath();
}

void ConfigManager::loadConfig() {
    geminiApiKey.clear();
    groqApiKey.clear();

    auto loadFromPath = [&](const std::string& path) {
        std::ifstream file(path);
        if (!file.is_open()) {
            return;
        }
        try {
            json j;
            file >> j;
            if (j.contains("gemini_api_key")) {
                geminiApiKey = j["gemini_api_key"].get<std::string>();
            }
            if (j.contains("groq_api_key")) {
                groqApiKey = j["groq_api_key"].get<std::string>();
            }
        } catch (...) {
            // Ignore parse errors on load.
        }
    };

    // Legacy/global config first, then workspace file overrides it if present.
    loadFromPath(homeConfigFilePath());
    loadFromPath(workspaceConfigFilePath());
}

void ConfigManager::saveApiKey(const std::string& provider, const std::string& key) {
    const std::string normalizedProvider = lowerCopy(provider);
    if (normalizedProvider == "groq") {
        groqApiKey = key;
    } else {
        geminiApiKey = key;
    }

    json j;
    const std::string path = workspaceConfigFilePath();
    std::ifstream inFile(path);
    if (inFile.is_open()) {
        try {
            inFile >> j;
        } catch (...) {}
        inFile.close();
    }

    j["gemini_api_key"] = geminiApiKey;
    j["groq_api_key"] = groqApiKey;

    std::ofstream outFile(path);
    if (outFile.is_open()) {
        outFile << j.dump(4);
    }
}

void ConfigManager::saveApiKey(const std::string& key) {
    saveApiKey("gemini", key);
}

std::string ConfigManager::getApiKey(const std::string& provider) {
    const std::string normalizedProvider = lowerCopy(provider);
    if (normalizedProvider == "groq") {
        return groqApiKey;
    }
    return geminiApiKey;
}

std::string ConfigManager::getApiKey() {
    return geminiApiKey;
}
