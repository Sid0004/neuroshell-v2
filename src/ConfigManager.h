#pragma once
#include <string>

class ConfigManager {
public:
    static void loadConfig();
    static void saveApiKey(const std::string& key);
    static std::string getApiKey();
private:
    static std::string configFilePath();
    static std::string apiKey;
};
