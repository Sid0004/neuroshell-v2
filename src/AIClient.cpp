#include "AIClient.h"
#include "NetworkClient.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include <regex>
#include <algorithm>
#include <cctype>
#include <vector>

using json = nlohmann::json;

std::string AIClient::apiKey = "";

namespace {
std::string trimCopy(const std::string& input) {
    size_t first = input.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = input.find_last_not_of(" \t\r\n");
    return input.substr(first, last - first + 1);
}

std::string normalizeCommand(std::string command) {
    command = trimCopy(command);

    // Remove markdown/code wrappers the model may still emit.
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

    // Remove accidental "command:" prefix.
    std::string lower = command;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower.rfind("command:", 0) == 0) {
        command = trimCopy(command.substr(8));
    }

    return trimCopy(command);
}

std::string lowerCopy(std::string input) {
    std::transform(input.begin(), input.end(), input.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return input;
}

bool containsAny(const std::string& haystack, const std::vector<std::string>& needles) {
    for (const auto& needle : needles) {
        if (haystack.find(needle) != std::string::npos) return true;
    }
    return false;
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
}

void AIClient::setApiKey(const std::string& key) { apiKey = key; }

AIResponse AIClient::translateCommand(const std::string& naturalLanguage) {
    if (apiKey.empty())
        return {"", false, "API Key not set. Use /key YOUR_KEY inside the terminal."};

    std::string headers = "Content-Type: application/json\r\n";

    // Explicit prompt to force strict machine-readable output.
    std::string prompt =
        "You are a Windows command-line assistant. "
        "Translate the user request into a single valid Windows CMD/PowerShell command. "
        "Prefer cmd-compatible commands unless PowerShell is clearly required. "
        "Do not use GNU make for file/folder actions; use commands like mkdir, rmdir, del, copy, move instead. "
        "Reply ONLY with a JSON object - no markdown, no explanation outside the JSON. "
        "JSON format: {\"command\":\"<the command>\",\"isDangerous\":<true/false>,\"explanation\":\"<one sentence>\"} "
        "User request: " + naturalLanguage;

    json body;
    body["contents"] = json::array({
        { {"parts", json::array({{ {"text", prompt} }}) } }
    });
    body["generationConfig"] = {
        {"temperature", 0.1},
        {"maxOutputTokens", 256}
    };

    const std::vector<std::string> models = {
        "gemini-2.5-flash",
        "gemini-2.0-flash"
    };

    std::string lastError = "Failed to connect to Gemini API.";

    for (const auto& model : models) {
        const std::string url = "https://generativelanguage.googleapis.com/v1/models/" + model + ":generateContent?key=" + apiKey;
        std::string raw = NetworkClient::post(url, headers, body.dump());
        if (raw.empty()) {
            lastError = "Failed to connect to Gemini API.";
            continue;
        }

        try {
            json resp = json::parse(raw);

            // Check for API-level error
            if (resp.contains("error")) {
                std::string msg = resp["error"].value("message", "Unknown API error");
                std::string summarized = summarizeApiError(msg, model);

                // If model is unavailable, try next fallback model.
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

            // Strip markdown code fences if present  (```json ... ``` or ``` ... ```)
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

            // Find the JSON object within the text in case there's any stray text.
            auto start = text.find('{');
            auto end   = text.rfind('}');
            if (start == std::string::npos || end == std::string::npos) {
                lastError = "AI response did not contain a JSON object.";
                continue;
            }

            text = text.substr(start, end - start + 1);
            json parsed = json::parse(text);

            AIResponse r;
            r.command     = normalizeCommand(parsed.value("command", ""));
            r.isDangerous = parsed.value("isDangerous", false);
            r.explanation = trimCopy(parsed.value("explanation", ""));

            if (r.command.empty()) {
                lastError = "AI response did not contain a usable command.";
                continue;
            }

            return r;

        } catch (const std::exception&) {
            lastError = "Failed to parse AI response from " + model + ".";
            continue;
        }
    }

    return {"", false, lastError};
}
