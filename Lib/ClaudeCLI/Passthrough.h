#pragma once

#include "ClaudeLaunch.h"
#include "Commands.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
// Running a claude command line so that, from the terminal's side, it is
// claude that ran: what claude-cpp is made of.

struct TerminalState
{
    bool isInputTerminal = false;
    bool isOutputTerminal = false;
    bool isErrorTerminal = false;
};

enum class CommandChannel
{
    // claude's own TUI through the pseudo-terminal host.
    attachedTerminal,

    // -p through HeadlessSession, claude's stdout rebuilt from stream-json.
    headlessPrint,

    // Everything else, the background family included: claude on our own
    // stdio with the arguments as typed.
    inheritedOutput
};

// Whether claude would draw a TUI or prompt the user for this command.
bool isInteractiveCommand(const Command& command);

CommandChannel chooseCommandChannel(const ParsedCommandLine& commandLine,
                                    TerminalState terminals);

struct PassthroughRequest
{
    ClaudeLaunch launch;
    std::vector<std::string> arguments;
    TerminalState terminals;
    std::function<void(std::string_view)> onTrace = [](std::string_view) {};
};

// Blocks until claude is done; returns the exit code claude-cpp should exit
// with. Runs eacp's loop for the headless channel.
int runClaudeCommandLine(const PassthroughRequest& request);
} // namespace claudecli
