#pragma once

#include <string>
#include <vector>

struct TaskStep {
    std::string title;
    std::string command;
};

struct TaskPlan {
    std::string goal;
    std::vector<TaskStep> steps;
};

class TaskEngine {
public:
    static TaskPlan buildPlan(const std::string& goal);
    static bool tryDeterministicIntent(const std::string& input, std::string& commandOut, std::string& explanationOut);
};
