#pragma once

#include "ClaudeLaunch.h"
#include "Environment.h"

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

std::vector<std::string> splitSearchPath(std::string_view pathVariable);

ExecutableSearch makeExecutableSearch(const Environment& environment);

// Every executable file named claude, in the order a shell would try them:
// PATH first, then the installer's usual homes.
std::vector<std::string>
    listClaudeExecutableCandidates(const ExecutableSearch& search);

std::optional<std::string> resolveClaudeExecutable(const ExecutableSearch& search);

ClaudeVersion parseClaudeVersion(std::string_view versionOutput);

std::optional<ClaudeVersion> readClaudeVersion(const ClaudeLaunch& launch);

// Set by a running Claude Code session for the processes it starts to mark
// them as nested inside it (claude 2.1.310's own child-environment list).
// AI_AGENT is also removed, but only when claude set it.
const std::vector<std::string>& getNestedSessionVariableNames();

Environment buildChildEnvironment(const Environment& parentEnvironment);
} // namespace claudecli
