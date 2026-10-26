#include "Background.h"
#include "ChildProcess.h"

#include <regex>

namespace claudecli
{
namespace
{
constexpr auto backgroundStartPattern =
    "backgrounded \xC2\xB7 ([0-9a-f]{8}) \xC2\xB7 ([^\\r\\n]*)";
constexpr auto shortIdGroup = 1;
constexpr auto nameGroup = 2;
} // namespace

CommandOutput runCommandCapturingOutput(const ClaudeLaunch& launch,
                                        const std::vector<std::string>& arguments)
{
    auto result = runCapturingOutput(makeChildProcessOptions(launch, arguments));
    return {result.hasLaunched,
            result.exitCode,
            std::move(result.output),
            std::move(result.errorOutput)};
}

std::optional<BackgroundStartLine>
    parseBackgroundStartOutput(std::string_view output)
{
    static const auto pattern = std::regex {backgroundStartPattern};
    auto text = std::string {output};
    auto match = std::smatch {};

    if (!std::regex_search(text, match, pattern))
        return std::nullopt;

    return BackgroundStartLine {match[shortIdGroup].str(), match[nameGroup].str()};
}

BackgroundStart startBackground(const ClaudeLaunch& launch, SessionCommand command)
{
    command.background = true;
    auto start = BackgroundStart {};
    start.commandOutput = runCommandCapturingOutput(launch, toArguments(command));
    start.started = parseBackgroundStartOutput(start.commandOutput.output);
    return start;
}

AgentListing parseAgentListing(std::string_view json)
{
    auto listing = AgentListing {};

    try
    {
        auto value = Miro::Json::parse(json);

        if (!value.isArray())
        {
            listing.parseError = "expected a JSON array";
            return listing;
        }

        for (const auto& element: value.asArray())
        {
            auto entry = AgentEntry {};
            Miro::fromJSON(entry, element);
            entry.raw = element;
            listing.agents.push_back(std::move(entry));
        }
    }
    catch (const std::exception& error)
    {
        listing.parseError = error.what();
    }

    return listing;
}

AgentList listAgents(const ClaudeLaunch& launch, AgentsCommand command)
{
    command.json = true;
    auto list = AgentList {};
    list.commandOutput = runCommandCapturingOutput(launch, toArguments(command));

    if (list.commandOutput.exitCode == 0)
        list.listing = parseAgentListing(list.commandOutput.output);

    return list;
}

CommandOutput readLogs(const ClaudeLaunch& launch, const LogsCommand& command)
{
    return runCommandCapturingOutput(launch, toArguments(command));
}

CommandOutput stopBackgroundSession(const ClaudeLaunch& launch,
                                    const StopCommand& command)
{
    return runCommandCapturingOutput(launch, toArguments(command));
}

CommandOutput removeBackgroundSession(const ClaudeLaunch& launch,
                                      const RemoveCommand& command)
{
    return runCommandCapturingOutput(launch, toArguments(command));
}

CommandOutput respawnBackgroundSession(const ClaudeLaunch& launch,
                                       const RespawnCommand& command)
{
    return runCommandCapturingOutput(launch, toArguments(command));
}

PtyOptions makeAttachOptions(const ClaudeLaunch& launch,
                             const AttachCommand& command)
{
    auto options = PtyOptions {};
    options.executable = launch.executable;
    options.arguments = toArguments(command);
    options.workingDirectory = launch.workingDirectory;
    options.environment = launch.environment;
    return options;
}
} // namespace claudecli
