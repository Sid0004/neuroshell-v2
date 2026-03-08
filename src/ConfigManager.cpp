#include "ConfigManager.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <cstdlib>
#include <iostream>

using json = nlohmann::json;

std::string ConfigManager::apiKey = "";

std::string ConfigManager::configFilePath() {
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

void ConfigManager::loadConfig() {
    std::ifstream file(configFilePath());
    if (file.is_open()) {
        try {
            json j;
            file >> j;
            if (j.contains("gemini_api_key")) {
                apiKey = j["gemini_api_key"].get<std::string>();
            }
        } catch (...) {
            // Ignore parse errors on load, fallback to empty key
        }
    }
}

void ConfigManager::saveApiKey(const std::string& key) {
    apiKey = key;
    json j;
    
    // Read existing config to not overwrite other settings
    std::ifstream inFile(configFilePath());
    if (inFile.is_open()) {
        try { inFile >> j; } catch(...) {}
        inFile.close();
    }
    
    j["gemini_api_key"] = apiKey;
    
    std::ofstream outFile(configFilePath());
    if (outFile.is_open()) {
        outFile << j.dump(4);
    }
}

std::string ConfigManager::getApiKey() {
    return apiKey;
}
