#pragma once

#include "ClaudeLaunch.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
struct ExecutableSearch
{
    std::vector<std::string> pathDirectories;
    std::string homeDirectory;

    // A file that must never be returned: the running claude-cpp, when a
    // user has linked it in as `claude`.
    std::string excludedExecutable;
};

struct ClaudeVersion
{
    std::string number;
    std::string text;
};

std::optional<std::string> resolveClaudeExecutable(const ExecutableSearch& search);

ClaudeVersion parseClaudeVersion(std::string_view versionOutput);

std::optional<ClaudeVersion> readClaudeVersion(const ClaudeLaunch& launch);

// The variables to remove from claude's environment: the nesting markers,
// and AI_AGENT when its value (read at the app's edge) is claude's own.
std::vector<std::string>
    listNestedSessionVariables(std::string_view agentVariableValue);

constexpr auto agentVariableName = std::string_view {"AI_AGENT"};
} // namespace claudecli
