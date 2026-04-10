#include "AIClient.h"
#include "NetworkClient.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <regex>
#include <vector>

using json = nlohmann::json;

std::string AIClient::geminiApiKey = "";
std::string AIClient::groqApiKey = "";
std::string AIClient::preferredModel = "";

namespace {
constexpr const char* kLocalModelName = "qwen2.5:3b";
const std::vector<std::string> kGroqModels = {
    "groq-llama-3.1-8b-instant",
    "groq-llama-3.3-70b-versatile"
};
const std::vector<std::string> kGeminiModels = {
    "gemini-2.5-flash",
    "gemini-2.0-flash",
    "gemini-1.5-flash"
};

std::string trimCopy(const std::string& input) {
    size_t first = input.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = input.find_last_not_of(" \t\r\n");
    return input.substr(first, last - first + 1);
}

std::string lowerCopy(std::string input) {
    std::transform(input.begin(), input.end(), input.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return input;
}

std::string normalizeCommand(std::string command) {
    command = trimCopy(command);

    if (command.rfind("```", 0) == 0) {
        size_t firstNewline = command.find('\n');
        if (firstNewline != std::string::npos) {
            command = command.substr(firstNewline + 1);
        }
        size_t fenceEnd = command.rfind("```");
        if (fenceEnd != std::string::npos) {
            command = command.substr(0, fenceEnd);
        }
    }

    std::string lower = command;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.rfind("command:", 0) == 0) {
        command = trimCopy(command.substr(8));
    }

    return trimCopy(command);
}

bool containsPhrase(const std::string& haystack, const std::vector<std::string>& phrases) {
    for (const auto& phrase : phrases) {
        if (haystack.find(phrase) != std::string::npos) return true;
    }
    return false;
}

std::string extractFolderName(const std::string& text) {
    const std::vector<std::regex> patterns = {
        std::regex(R"((?:make|create|new|add)\s+(?:a\s+|an\s+|the\s+)?(?:new\s+)?folder\s+(?:named\s+|called\s+)?([a-zA-Z0-9._-]+))", std::regex::icase),
        std::regex(R"((?:make|create|new|add)\s+(?:a\s+|an\s+|the\s+)?([a-zA-Z0-9._-]+)\s+folder)", std::regex::icase),
        std::regex(R"((?:make|create|new|add)\s+(?:a\s+|an\s+|the\s+)?(?:new\s+)?folder\s+([a-zA-Z0-9._-]+))", std::regex::icase)
    };

    std::smatch match;
    for (const auto& pattern : patterns) {
        if (std::regex_search(text, match, pattern) && match.size() > 1) {
            return match[1].str();
        }
    }

    return "";
}

bool containsAny(const std::string& haystack, const std::vector<std::string>& needles) {
    for (const auto& needle : needles) {
        if (haystack.find(needle) != std::string::npos) return true;
    }
    return false;
}

bool startsWith(const std::string& text, const std::string& prefix) {
    return text.rfind(prefix, 0) == 0;
}

bool isGroqModel(const std::string& model) {
    const std::string lower = lowerCopy(model);
    return startsWith(lower, "groq-") ||
           lower == "llama-3.1-8b-instant" ||
           lower == "llama-3.3-70b-versatile";
}

std::string toGroqApiModelId(const std::string& model) {
    const std::string lower = lowerCopy(model);
    if (lower == "groq-llama-3.1-8b-instant") return "llama-3.1-8b-instant";
    if (lower == "groq-llama-3.3-70b-versatile") return "llama-3.3-70b-versatile";
    return model;
}

AIResponse trySimpleIntent(const std::string& naturalLanguage) {
    const std::string text = lowerCopy(trimCopy(naturalLanguage));
    if (text.empty()) {
        return {"", false, ""};
    }

    if (containsPhrase(text, {"build project", "build the project", "compile project", "compile the app", "build app", "compile app"})) {
        return {"cmake --build build --config Release", false, "Simple AI matched a build intent."};
    }

    if (containsPhrase(text, {"run tests", "test project", "run test", "execute tests", "test the project"})) {
        return {"ctest --test-dir build --output-on-failure", false, "Simple AI matched a test intent."};
    }

    if (containsPhrase(text, {"run app", "launch app", "start app", "open app", "run neuroshell", "launch neuroshell"})) {
        return {".\\build\\Release\\neuroshell.exe", false, "Simple AI matched a run intent."};
    }

    if (containsPhrase(text, {"list files", "show files", "directory listing", "list directory", "show directory", "list folders", "show folders", "list all folders", "show all folders", "all folders", "folder list"})) {
        return {"dir", false, "Simple AI matched a directory listing intent."};
    }

    if (containsPhrase(text, {"current directory", "where am i", "show path", "print path"})) {
        return {"cd", false, "Simple AI matched a path intent."};
    }

    if (containsPhrase(text, {"create folder", "make folder", "new folder", "mkdir", "folder"})) {
        std::string folderName = extractFolderName(text);
        if (!folderName.empty()) {
            return {"mkdir " + folderName, false, "Simple AI matched a folder creation intent."};
        }
    }

    if (containsPhrase(text, {"delete folder", "remove folder", "delete file", "remove file", "delete item", "remove item"})) {
        return {"", true, "That request looks destructive. Please use an explicit command so it can be reviewed before execution."};
    }

    return {"", false, ""};
}

std::string buildShellPrompt(const std::string& naturalLanguage) {
    std::string cwd = std::filesystem::current_path().string();
    std::string workspaceHint;
    try {
        int listed = 0;
        for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::current_path())) {
            workspaceHint += entry.path().filename().string();
            workspaceHint += entry.is_directory() ? "/" : "";
            workspaceHint += ", ";
            if (++listed >= 12) break;
        }
    } catch (...) {
        workspaceHint = "unavailable";
    }

    return
        "You are a Windows command-line assistant. "
        "Translate the user request into a single valid Windows CMD/PowerShell command. "
        "Prefer cmd-compatible commands unless PowerShell is clearly required. "
        "Do not use GNU make for file/folder actions; use commands like mkdir, rmdir, del, copy, move instead. "
        "Current directory: " + cwd + ". "
        "Top entries in current directory: " + workspaceHint + ". "
        "Reply ONLY with a JSON object - no markdown, no explanation outside the JSON. "
        "JSON format: {\"command\":\"<the command>\",\"isDangerous\":<true/false>,\"explanation\":\"<one sentence>\"} "
        "User request: " + naturalLanguage;
}

std::string summarizeApiError(const std::string& message, const std::string& model) {
    const std::string lower = lowerCopy(message);

    if (containsAny(lower, {"quota", "rate limit", "429", "too many requests"})) {
        return "Gemini quota/rate limit reached for " + model + ". Wait and retry, or enable billing in Google AI Studio.";
    }
    if (containsAny(lower, {"not found", "unsupported", "is not found for api version", "not available"})) {
        return "Gemini model unavailable: " + model + ". Trying fallback model.";
    }
    if (containsAny(lower, {"permission", "api key", "unauthorized", "forbidden", "403"})) {
        return "Gemini authentication/permission error. Check your API key and project access.";
    }

    return "Gemini API Error (" + model + "): " + message;
}

std::string summarizeGroqError(const std::string& message, const std::string& model) {
    const std::string lower = lowerCopy(message);

    if (containsAny(lower, {"quota", "rate limit", "429", "too many requests"})) {
        return "Groq quota/rate limit reached for " + model + ". Wait and retry.";
    }
    if (containsAny(lower, {"api key", "unauthorized", "forbidden", "401", "403"})) {
        return "Groq authentication/permission error. Check your GROQ API key.";
    }
    if (containsAny(lower, {"model", "not found", "unsupported"})) {
        return "Groq model unavailable: " + model + ". Trying fallback model.";
    }

    return "Groq API Error (" + model + "): " + message;
}

AIResponse tryLocalModel(const std::string& naturalLanguage) {
    json body;
    body["model"] = kLocalModelName;
    body["prompt"] = buildShellPrompt(naturalLanguage);
    body["stream"] = false;
    body["options"] = {
        {"temperature", 0.1},
        {"num_predict", 256}
    };

    const std::string raw = NetworkClient::post("http://localhost:11434/api/generate", "Content-Type: application/json\r\n", body.dump());
    if (raw.empty()) {
        return {"", false, ""};
    }

    try {
        json resp = json::parse(raw);
        std::string text = resp.value("response", "");
        if (text.empty()) {
            return {"", false, ""};
        }

        auto stripFences = [](std::string s) -> std::string {
            std::regex fenceStart(R"(^```[a-zA-Z]*\s*)");
            std::regex fenceEnd(R"(\s*```\s*$)");
            s = std::regex_replace(s, fenceStart, "");
            s = std::regex_replace(s, fenceEnd, "");
            s.erase(0, s.find_first_not_of(" \t\r\n"));
            s.erase(s.find_last_not_of(" \t\r\n") + 1);
            return s;
        };

        text = stripFences(text);

        auto start = text.find('{');
        auto end = text.rfind('}');
        if (start == std::string::npos || end == std::string::npos) {
            return {"", false, "Local model response did not contain a JSON object."};
        }

        text = text.substr(start, end - start + 1);
        json parsed = json::parse(text);

        AIResponse result;
        result.command = normalizeCommand(parsed.value("command", ""));
        result.isDangerous = parsed.value("isDangerous", false);
        result.explanation = trimCopy(parsed.value("explanation", ""));

        if (result.command.empty()) {
            return {"", false, "Local model did not return a usable command."};
        }

        if (result.explanation.empty()) {
            result.explanation = "Local model generated a command.";
        }

        return result;
    } catch (...) {
        return {"", false, "Failed to parse local model response."};
    }
}

AIResponse tryGroqModel(const std::string& naturalLanguage, const std::vector<std::string>& models) {
    if (AIClient::getGroqApiKey().empty()) {
        return {"", false, "Groq API key not set."};
    }

    std::string lastError = "Failed to connect to Groq API.";
    std::string headers = "Content-Type: application/json\r\nAuthorization: Bearer " + AIClient::getGroqApiKey() + "\r\n";
    const std::string prompt = buildShellPrompt(naturalLanguage);

    for (const auto& model : models) {
        const std::string apiModel = toGroqApiModelId(model);
        json body;
        body["model"] = apiModel;
        body["messages"] = json::array({
            { {"role", "user"}, {"content", prompt} }
        });
        body["temperature"] = 0.1;
        body["max_tokens"] = 256;

        std::string raw = NetworkClient::post("https://api.groq.com/openai/v1/chat/completions", headers, body.dump());
        if (raw.empty()) {
            lastError = "Failed to connect to Groq API.";
            continue;
        }

        try {
            json resp = json::parse(raw);

            if (resp.contains("error")) {
                std::string msg;
                if (resp["error"].is_object()) {
                    msg = resp["error"].value("message", "Unknown API error");
                } else {
                    msg = resp["error"].dump();
                }

                const std::string summarized = summarizeGroqError(msg, model);
                if (summarized.find("Trying fallback model") != std::string::npos) {
                    lastError = summarized;
                    continue;
                }
                return {"", false, summarized};
            }

            if (!resp.contains("choices") || resp["choices"].empty()) {
                lastError = "No choices in Groq response from " + model + ".";
                continue;
            }

            std::string text = resp["choices"][0]["message"].value("content", "");
            if (text.empty()) {
                lastError = "Groq returned an empty response for " + model + ".";
                continue;
            }

            auto stripFences = [](std::string s) -> std::string {
                std::regex fenceStart(R"(^```[a-zA-Z]*\s*)");
                std::regex fenceEnd(R"(\s*```\s*$)");
                s = std::regex_replace(s, fenceStart, "");
                s = std::regex_replace(s, fenceEnd, "");
                s.erase(0, s.find_first_not_of(" \t\r\n"));
                s.erase(s.find_last_not_of(" \t\r\n") + 1);
                return s;
            };

            text = stripFences(text);

            auto start = text.find('{');
            auto end = text.rfind('}');
            if (start == std::string::npos || end == std::string::npos) {
                lastError = "Groq response did not contain a JSON object.";
                continue;
            }

            text = text.substr(start, end - start + 1);
            json parsed = json::parse(text);

            AIResponse r;
            r.command = normalizeCommand(parsed.value("command", ""));
            r.isDangerous = parsed.value("isDangerous", false);
            r.explanation = trimCopy(parsed.value("explanation", ""));

            if (r.command.empty()) {
                lastError = "Groq response did not contain a usable command.";
                continue;
            }

            if (r.explanation.empty()) {
                r.explanation = "Groq model generated a command.";
            }

            return r;
        } catch (...) {
            lastError = "Failed to parse Groq response from " + model + ".";
            continue;
        }
    }

    return {"", false, lastError};
}
} // namespace

void AIClient::setApiKey(const std::string& key) { geminiApiKey = key; }
void AIClient::setGeminiApiKey(const std::string& key) { geminiApiKey = key; }
void AIClient::setGroqApiKey(const std::string& key) { groqApiKey = key; }
std::string AIClient::getGeminiApiKey() { return geminiApiKey; }
std::string AIClient::getGroqApiKey() { return groqApiKey; }
void AIClient::setPreferredModel(const std::string& model) { preferredModel = trimCopy(model); }
std::string AIClient::getPreferredModel() { return preferredModel; }

std::vector<std::string> AIClient::supportedModels() {
    return {
        "local",
        "groq-llama-3.1-8b-instant",
        "groq-llama-3.3-70b-versatile",
        "gemini-2.5-flash",
        "gemini-2.0-flash",
        "gemini-1.5-flash"
    };
}

AIResponse AIClient::translateCommand(const std::string& naturalLanguage) {
    AIResponse simple = trySimpleIntent(naturalLanguage);
    if (!simple.command.empty() || simple.isDangerous) {
        return simple;
    }

    const std::string preferred = lowerCopy(preferredModel);
    const bool preferLocal = preferredModel.empty() || preferred == "local" || preferred == "auto";
    if (preferLocal) {
        AIResponse local = tryLocalModel(naturalLanguage);
        if (!local.command.empty()) {
            return local;
        }
    } else if (preferred == "local") {
        AIResponse local = tryLocalModel(naturalLanguage);
        if (!local.command.empty()) {
            return local;
        }
        return {"", false, "Local model unavailable. Start Ollama on localhost:11434."};
    }

    if (!preferred.empty() && preferred != "auto" && preferred != "local") {
        if (isGroqModel(preferredModel)) {
            if (groqApiKey.empty()) {
                return {"", false, "Groq key not set. Use '/key groq YOUR_KEY' or add groq_api_key in neuroshell.keys.json."};
            }
            return tryGroqModel(naturalLanguage, {preferredModel});
        }

        if (geminiApiKey.empty()) {
            return {"", false, "Gemini key not set. Use '/key gemini YOUR_KEY' or add gemini_api_key in neuroshell.keys.json."};
        }

        std::string headers = "Content-Type: application/json\r\n";
        std::string prompt = buildShellPrompt(naturalLanguage);

        json body;
        body["contents"] = json::array({
            { {"parts", json::array({{ {"text", prompt} }}) } }
        });
        body["generationConfig"] = {
            {"temperature", 0.1},
            {"maxOutputTokens", 256}
        };

        const std::string url = "https://generativelanguage.googleapis.com/v1/models/" + preferredModel + ":generateContent?key=" + geminiApiKey;
        std::string raw = NetworkClient::post(url, headers, body.dump());
        if (raw.empty()) {
            return {"", false, "Failed to connect to Gemini API."};
        }

        try {
            json resp = json::parse(raw);

            if (resp.contains("error")) {
                std::string msg = resp["error"].value("message", "Unknown API error");
                return {"", false, summarizeApiError(msg, preferredModel)};
            }

            if (!resp.contains("candidates") || resp["candidates"].empty()) {
                return {"", false, "No candidates in API response from " + preferredModel + "."};
            }

            std::string text = resp["candidates"][0]["content"]["parts"][0]["text"];
            auto start = text.find('{');
            auto end = text.rfind('}');
            if (start == std::string::npos || end == std::string::npos) {
                return {"", false, "AI response did not contain a JSON object."};
            }

            text = text.substr(start, end - start + 1);
            json parsed = json::parse(text);

            AIResponse r;
            r.command = normalizeCommand(parsed.value("command", ""));
            r.isDangerous = parsed.value("isDangerous", false);
            r.explanation = trimCopy(parsed.value("explanation", ""));

            if (r.command.empty()) {
                return {"", false, "AI response did not contain a usable command."};
            }

            return r;
        } catch (...) {
            return {"", false, "Failed to parse AI response from " + preferredModel + "."};
        }
    }

    AIResponse groq = tryGroqModel(naturalLanguage, kGroqModels);
    if (!groq.command.empty()) {
        return groq;
    }

    if (geminiApiKey.empty()) {
        if (!groq.explanation.empty() && groq.explanation != "Groq API key not set.") {
            return {"", false, groq.explanation};
        }
        return {"", false, "No cloud keys set. Add keys in neuroshell.keys.json or use '/key groq ...' and '/key gemini ...'."};
    }

    std::string headers = "Content-Type: application/json\r\n";
    std::string prompt = buildShellPrompt(naturalLanguage);

    json body;
    body["contents"] = json::array({
        { {"parts", json::array({{ {"text", prompt} }}) } }
    });
    body["generationConfig"] = {
        {"temperature", 0.1},
        {"maxOutputTokens", 256}
    };

    std::string lastError = "Failed to connect to Gemini API.";

    for (const auto& model : kGeminiModels) {
        const std::string url = "https://generativelanguage.googleapis.com/v1/models/" + model + ":generateContent?key=" + geminiApiKey;
        std::string raw = NetworkClient::post(url, headers, body.dump());
        if (raw.empty()) {
            lastError = "Failed to connect to Gemini API.";
            continue;
        }

        try {
            json resp = json::parse(raw);

            if (resp.contains("error")) {
                std::string msg = resp["error"].value("message", "Unknown API error");
                std::string summarized = summarizeApiError(msg, model);
                if (summarized.find("Trying fallback model") != std::string::npos) {
                    lastError = summarized;
                    continue;
                }
                return {"", false, summarized};
            }

            if (!resp.contains("candidates") || resp["candidates"].empty()) {
                lastError = "No candidates in API response from " + model + ".";
                continue;
            }

            std::string text = resp["candidates"][0]["content"]["parts"][0]["text"];

            auto stripFences = [](std::string s) -> std::string {
                std::regex fenceStart(R"(^```[a-zA-Z]*\s*)");
                std::regex fenceEnd(R"(\s*```\s*$)");
                s = std::regex_replace(s, fenceStart, "");
                s = std::regex_replace(s, fenceEnd, "");
                s.erase(0, s.find_first_not_of(" \t\r\n"));
                s.erase(s.find_last_not_of(" \t\r\n") + 1);
                return s;
            };

            text = stripFences(text);
            auto start = text.find('{');
            auto end = text.rfind('}');
            if (start == std::string::npos || end == std::string::npos) {
                lastError = "AI response did not contain a JSON object.";
                continue;
            }

            text = text.substr(start, end - start + 1);
            json parsed = json::parse(text);

            AIResponse r;
            r.command = normalizeCommand(parsed.value("command", ""));
            r.isDangerous = parsed.value("isDangerous", false);
            r.explanation = trimCopy(parsed.value("explanation", ""));

            if (r.command.empty()) {
                lastError = "AI response did not contain a usable command.";
                continue;
            }

            return r;
        } catch (...) {
            lastError = "Failed to parse AI response from " + model + ".";
            continue;
        }
    }

    if (!groq.explanation.empty() && groq.explanation != "Groq API key not set.") {
        return {"", false, groq.explanation + " | " + lastError};
    }
    return {"", false, lastError};
}
