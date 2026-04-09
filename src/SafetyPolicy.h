#pragma once

#include <string>

enum class RiskLevel {
    Low,
    Medium,
    High,
    Critical
};

enum class PolicyMode {
    Off,
    Balanced,
    Strict
};

struct PolicyDecision {
    RiskLevel level = RiskLevel::Low;
    bool blocked = false;
    bool requireExactYes = false;
    std::string reason;
};

class SafetyPolicy {
public:
    static PolicyDecision evaluate(const std::string& command);
    static std::string riskLabel(RiskLevel level);
    static void setMode(PolicyMode mode);
    static PolicyMode getMode();
    static std::string modeLabel(PolicyMode mode);
};
