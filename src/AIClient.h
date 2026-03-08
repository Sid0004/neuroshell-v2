#pragma once
#include <string>

struct AIResponse {
    std::string command;
    bool isDangerous;
    std::string explanation;
};

class AIClient {
public:
    static AIResponse translateCommand(const std::string& naturalLanguage);
    static void setApiKey(const std::string& key);
    
private:
    static std::string apiKey;
};
