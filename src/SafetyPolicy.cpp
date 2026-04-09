#include "SafetyPolicy.h"

#include <algorithm>
#include <cctype>
#include <vector>

namespace {
PolicyMode g_mode = PolicyMode::Balanced;

std::string lowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool hasAny(const std::string& s, const std::vector<std::string>& needles) {
    for (const auto& n : needles) {
        if (s.find(n) != std::string::npos) return true;
    }
    return false;
}
}

PolicyDecision SafetyPolicy::evaluate(const std::string& command) {
    PolicyDecision d;
    const std::string c = lowerCopy(command);

    if (g_mode == PolicyMode::Off) {
        d.level = RiskLevel::Low;
        d.reason = "Safety policy is OFF.";
        return d;
    }

    if (hasAny(c, {"format ", "diskpart", "shutdown /s", "reg delete", "cipher /w"})) {
        d.level = RiskLevel::Critical;
        d.blocked = true;
        d.requireExactYes = true;
        d.reason = "Blocked by safety policy: potentially destructive system command.";
        return d;
    }

    if (hasAny(c, {"rmdir /s /q", "rd /s /q", "del /f /s /q", "git reset --hard", "git clean -fd"})) {
        d.level = RiskLevel::High;
        d.requireExactYes = true;
        d.reason = "High-risk command: recursive delete/reset detected.";
        return d;
    }

    if (hasAny(c, {"del ", "erase ", "move ", "ren ", "copy ", "taskkill", "sc stop", "net stop"})) {
        d.level = RiskLevel::Medium;
        d.reason = "Command may change files or process state.";

        if (g_mode == PolicyMode::Strict) {
            d.requireExactYes = true;
        }
        return d;
    }

    if (g_mode == PolicyMode::Strict && hasAny(c, {"git commit", "git push", "npm install", "pip install"})) {
        d.level = RiskLevel::Medium;
        d.requireExactYes = true;
        d.reason = "Strict mode: repository/dependency changing command.";
        return d;
    }

    d.level = RiskLevel::Low;
    d.reason = "Low-risk command.";
    return d;
}

std::string SafetyPolicy::riskLabel(RiskLevel level) {
    switch (level) {
    case RiskLevel::Low: return "LOW";
    case RiskLevel::Medium: return "MEDIUM";
    case RiskLevel::High: return "HIGH";
    case RiskLevel::Critical: return "CRITICAL";
    }
    return "LOW";
}

void SafetyPolicy::setMode(PolicyMode mode) {
    g_mode = mode;
}

PolicyMode SafetyPolicy::getMode() {
    return g_mode;
}

std::string SafetyPolicy::modeLabel(PolicyMode mode) {
    switch (mode) {
    case PolicyMode::Off: return "OFF";
    case PolicyMode::Balanced: return "BALANCED";
    case PolicyMode::Strict: return "STRICT";
    }
    return "BALANCED";
}
