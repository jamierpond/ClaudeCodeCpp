#include "ClaudeExecutable.h"
#include "ChildProcess.h"

#include <eacp/Core/Utils/Files.h>

#include <unistd.h>

namespace claudecli
{
namespace
{
constexpr auto claudeExecutableName = std::string_view {"claude"};
constexpr auto searchPathSeparator = ':';

// AI_AGENT is a convention any tool or user may set; claude's own value for
// the processes it starts begins with this.
constexpr auto agentVariableName = std::string_view {"AI_AGENT"};
constexpr auto claudeAgentMarker = std::string_view {"claude-code_"};

bool isExecutableFile(const std::string& path)
{
    return eacp::Files::isFile(path) && ::access(path.c_str(), X_OK) == 0;
}

std::string joinPath(std::string_view directory, std::string_view name)
{
    auto joined = std::string {directory};

    if (!joined.empty() && joined.back() != '/')
        joined += '/';

    return joined + std::string {name};
}

std::vector<std::string> listInstallerDirectories(const std::string& home)
{
    auto directories = std::vector<std::string> {};

    if (!home.empty())
    {
        directories.push_back(joinPath(home, ".local/bin"));
        directories.push_back(joinPath(home, ".claude/local"));
    }

    directories.emplace_back("/opt/homebrew/bin");
    directories.emplace_back("/usr/local/bin");
    return directories;
}

bool isSameFile(const std::string& first, const std::string& second)
{
    if (first.empty() || second.empty())
        return false;

    auto firstPath = std::string {};
    auto secondPath = std::string {};

    if (auto resolved = ::realpath(first.c_str(), nullptr))
    {
        firstPath = resolved;
        ::free(resolved);
    }

    if (auto resolved = ::realpath(second.c_str(), nullptr))
    {
        secondPath = resolved;
        ::free(resolved);
    }

    return !firstPath.empty() && firstPath == secondPath;
}
} // namespace

std::vector<std::string> splitSearchPath(std::string_view pathVariable)
{
    auto directories = std::vector<std::string> {};
    auto start = std::size_t {0};

    while (start <= pathVariable.size())
    {
        auto end = pathVariable.find(searchPathSeparator, start);

        if (end == std::string_view::npos)
            end = pathVariable.size();

        auto directory = pathVariable.substr(start, end - start);

        if (!directory.empty())
            directories.emplace_back(directory);

        start = end + 1;
    }

    return directories;
}

ExecutableSearch makeExecutableSearch(const Environment& environment)
{
    auto search = ExecutableSearch {};
    search.pathDirectories =
        splitSearchPath(findEnvironmentValue(environment, "PATH"));
    search.homeDirectory = findEnvironmentValue(environment, "HOME");
    return search;
}

std::vector<std::string>
    listClaudeExecutableCandidates(const ExecutableSearch& search)
{
    auto candidates = std::vector<std::string> {};
    auto directories = search.pathDirectories;

    for (auto& directory: listInstallerDirectories(search.homeDirectory))
        directories.push_back(std::move(directory));

    for (const auto& directory: directories)
    {
        auto candidate = joinPath(directory, claudeExecutableName);

        if (!isExecutableFile(candidate))
            continue;

        if (isSameFile(candidate, search.excludedExecutable))
            continue;

        auto isListed = false;

        for (const auto& listed: candidates)
            isListed = isListed || listed == candidate;

        if (!isListed)
            candidates.push_back(candidate);
    }

    return candidates;
}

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
    auto result = runCapturingOutput(makeChildProcessOptions(launch, {"--version"}));

    if (!result.hasExited || result.exitCode != 0 || result.output.empty())
        return std::nullopt;

    return parseClaudeVersion(result.output);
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

Environment buildChildEnvironment(const Environment& parentEnvironment)
{
    auto removed = getNestedSessionVariableNames();
    auto agent = findEnvironmentValue(parentEnvironment, agentVariableName);

    if (agent.starts_with(claudeAgentMarker))
        removed.emplace_back(agentVariableName);

    return removeEnvironmentVariables(parentEnvironment, removed);
}
} // namespace claudecli
