#pragma once

#include "ClaudeLaunch.h"
#include "Commands.h"
#include "Pty.h"

#include <Miro/Reflect.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
// claude's background sessions (docs/claude-cli-protocol.md §7): `--bg`,
// `agents --json`, `logs`, `stop`, `rm`, `respawn`, and `attach` through the
// pseudo-terminal host. Each call blocks until claude exits.

struct CommandOutput
{
    bool hasLaunched = false;
    int exitCode = -1;
    std::string output;
    std::string errorOutput;
};

CommandOutput runCommandCapturingOutput(const ClaudeLaunch& launch,
                                        const std::vector<std::string>& arguments);

struct BackgroundStartLine
{
    std::string shortId;
    std::string name;
};

// "backgrounded · b818d30b · <name>"
std::optional<BackgroundStartLine>
    parseBackgroundStartOutput(std::string_view output);

struct BackgroundStart
{
    CommandOutput commandOutput;
    std::optional<BackgroundStartLine> started;
};

// Runs the session with --bg whether or not the command asked for it.
BackgroundStart startBackground(const ClaudeLaunch& launch, SessionCommand command);

struct AgentEntry
{
    std::optional<std::string> id;
    std::string cwd;
    std::string kind;
    std::optional<std::int64_t> startedAt;
    std::string sessionId;
    std::optional<std::string> name;
    std::optional<std::string> state;
    std::optional<std::int64_t> pid;
    std::optional<std::string> status;
    std::optional<std::string> waitingFor;
    Miro::JSON raw;

    MIRO_REFLECT(
        id, cwd, kind, startedAt, sessionId, name, state, pid, status, waitingFor)
};

struct AgentListing
{
    std::vector<AgentEntry> agents;
    std::string parseError;
};

AgentListing parseAgentListing(std::string_view json);

struct AgentList
{
    CommandOutput commandOutput;
    AgentListing listing;
};

// Runs `agents` with --json whether or not the command asked for it.
AgentList listAgents(const ClaudeLaunch& launch, AgentsCommand command);

CommandOutput readLogs(const ClaudeLaunch& launch, const LogsCommand& command);
CommandOutput stopBackgroundSession(const ClaudeLaunch& launch,
                                    const StopCommand& command);
CommandOutput removeBackgroundSession(const ClaudeLaunch& launch,
                                      const RemoveCommand& command);
CommandOutput respawnBackgroundSession(const ClaudeLaunch& launch,
                                       const RespawnCommand& command);

// Attaching is the interactive TUI: run these through runAttached.
PtyOptions makeAttachOptions(const ClaudeLaunch& launch,
                             const AttachCommand& command);
} // namespace claudecli
