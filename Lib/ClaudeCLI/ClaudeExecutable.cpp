#include "ClaudeExecutable.h"

#include <ExecutableLookup.h>

#include <eacp/Core/Utils/FilePath.h>

namespace claudecli
{
namespace
{
constexpr auto claudeExecutableName = std::string_view {"claude"};

// AI_AGENT is a convention any tool or user may set; claude's own value for
// the processes it starts begins with this.
constexpr auto claudeAgentMarker = std::string_view {"claude-code_"};

std::vector<std::string> listInstallerDirectories(const std::string& home)
{
    auto directories = std::vector<std::string> {};

    if (!home.empty())
    {
        directories.push_back((eacp::FilePath {home} / ".local/bin").str());
        directories.push_back((eacp::FilePath {home} / ".claude/local").str());
    }

    directories.emplace_back("/opt/homebrew/bin");
    directories.emplace_back("/usr/local/bin");
    return directories;
}

const std::vector<std::string>& getNestedSessionVariableNames()
{
    static const auto names = std::vector<std::string> {
        "CLAUDECODE",
        "CLAUDE_CODE_ENTRYPOINT",
        "CLAUDE_CODE_SESSION_ID",
        "CLAUDE_CODE_CHILD_SESSION",
        "CLAUDE_CODE_SESSION_ATTENDED",
        "CLAUDE_CODE_EXECPATH",
        "CLAUDE_CODE_MESSAGING_SOCKET",
        "CLAUDE_CODE_MESSAGING_TOKEN",
        "CLAUDE_PID",
    };

    return names;
}

std::vector<std::string>
    listClaudeExecutableCandidates(const ExecutableSearch& search)
{
    auto directories = search.pathDirectories;

    for (auto& directory: listInstallerDirectories(search.homeDirectory))
        directories.push_back(std::move(directory));

    return executablelookup::findExecutables(
        claudeExecutableName, directories, search.excludedExecutable);
}
} // namespace

std::optional<std::string> resolveClaudeExecutable(const ExecutableSearch& search)
{
    auto candidates = listClaudeExecutableCandidates(search);

    if (candidates.empty())
        return std::nullopt;

    return candidates.front();
}

ClaudeVersion parseClaudeVersion(std::string_view versionOutput)
{
    auto text = std::string {versionOutput};

    while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
        text.pop_back();

    auto number = text.substr(0, text.find(' '));
    return {number, text};
}

std::optional<ClaudeVersion> readClaudeVersion(const ClaudeLaunch& launch)
{
    auto result = eacp::Processes::run(makeProcessOptions(launch, {"--version"}));

    if (!result.exited || result.exitCode != 0 || result.output.empty())
        return std::nullopt;

    return parseClaudeVersion(result.output);
}

std::vector<std::string>
    listNestedSessionVariables(std::string_view agentVariableValue)
{
    auto names = getNestedSessionVariableNames();

    if (agentVariableValue.starts_with(claudeAgentMarker))
        names.emplace_back(agentVariableName);

    return names;
}
} // namespace claudecli
