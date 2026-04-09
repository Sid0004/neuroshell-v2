#pragma once
#include <string>
#include <vector>

struct AIResponse {
    std::string command;
    bool isDangerous;
    std::string explanation;
};

class AIClient {
public:
    static AIResponse translateCommand(const std::string& naturalLanguage);
    static void setApiKey(const std::string& key);
    static void setPreferredModel(const std::string& model);
    static std::string getPreferredModel();
    static std::vector<std::string> supportedModels();
    
private:
    static std::string apiKey;
    static std::string preferredModel;
};
