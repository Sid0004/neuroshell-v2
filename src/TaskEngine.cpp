#include "TaskEngine.h"

#include <algorithm>
#include <cctype>

namespace {
std::string lowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool hasAll(const std::string& s, const std::vector<std::string>& tokens) {
    for (const auto& t : tokens) {
        if (s.find(t) == std::string::npos) return false;
    }
    return true;
}
}

TaskPlan TaskEngine::buildPlan(const std::string& goal) {
    TaskPlan plan;
    plan.goal = goal;

    const std::string g = lowerCopy(goal);

    if (g.find("health") != std::string::npos || g.find("diagnostic") != std::string::npos) {
        plan.steps.push_back({"Show git changes", "git status --short"});
        plan.steps.push_back({"Build project", "cmake --build build --config Release"});
        plan.steps.push_back({"Run tests", "ctest --test-dir build -C Release --output-on-failure"});
        return plan;
    }

    if (g.find("build") != std::string::npos && g.find("run") != std::string::npos) {
        plan.steps.push_back({"Build project", "cmake --build build --config Release"});
        plan.steps.push_back({"Run app", "Start-Process -FilePath .\\build\\Release\\neuroshell.exe"});
        return plan;
    }

    if (g.find("build") != std::string::npos) {
        plan.steps.push_back({"Build project", "cmake --build build --config Release"});
        return plan;
    }

    if (g.find("test") != std::string::npos) {
        plan.steps.push_back({"Run tests", "ctest --test-dir build -C Release --output-on-failure"});
        return plan;
    }

    if (g.find("run") != std::string::npos || g.find("launch") != std::string::npos) {
        plan.steps.push_back({"Run app", "Start-Process -FilePath .\\build\\Release\\neuroshell.exe"});
        return plan;
    }

    return plan;
}

bool TaskEngine::tryDeterministicIntent(const std::string& input, std::string& commandOut, std::string& explanationOut) {
    const std::string s = lowerCopy(input);

    if (hasAll(s, {"build", "project"}) || s == "build" || s == "build app") {
        commandOut = "cmake --build build --config Release";
        explanationOut = "Deterministic action selected: build project.";
        return true;
    }

    if (hasAll(s, {"run", "tests"}) || s == "test" || s == "run test") {
        commandOut = "ctest --test-dir build -C Release --output-on-failure";
        explanationOut = "Deterministic action selected: run tests.";
        return true;
    }

    if (hasAll(s, {"run", "app"}) || hasAll(s, {"launch", "app"})) {
        commandOut = "Start-Process -FilePath .\\build\\Release\\neuroshell.exe";
        explanationOut = "Deterministic action selected: launch app.";
        return true;
    }

    return false;
}
