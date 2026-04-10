#pragma once
#include <string>

class ConfigManager {
public:
    static void loadConfig();
    static void saveApiKey(const std::string& key);
    static void saveApiKey(const std::string& provider, const std::string& key);
    static std::string getApiKey();
    static std::string getApiKey(const std::string& provider);
    static std::string getWorkspaceConfigPath();
private:
    static std::string homeConfigFilePath();
    static std::string workspaceConfigFilePath();
    static std::string geminiApiKey;
    static std::string groqApiKey;
};
