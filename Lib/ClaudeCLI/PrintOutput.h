#pragma once

#include "Choices.h"
#include "Commands.h"
#include "Messages.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
struct TerminalState;

// How a `claude -p` command line runs as a stream-json session and what of
// claude's own stdout has to be rebuilt from it.
struct PrintPlan
{
    OutputFormat outputFormat = OutputFormat::text;
    bool isVerbose = false;

    // The user's own `--input-format stream-json`: our stdin goes to claude
    // unchanged instead of a prompt we write.
    bool forwardsStandardInput = false;

    std::string prompt;
    std::optional<std::string> maxBudgetUsd;
    std::optional<std::string> maxTurns;

    // The user's arguments without -p, the formats, --verbose and the
    // prompt, which the session supplies itself.
    std::vector<std::string> sessionArguments;
};

// Empty when the command line is not one the headless channel reproduces
// exactly: claude reading a prompt from a piped stdin, -p fused with other
// short flags, help, version, background.
std::optional<PrintPlan> makePrintPlan(const ParsedCommandLine& commandLine,
                                       const TerminalState& terminals);

// The object's text without one top-level member, every other byte as it
// was: claude's json output is its stream-json result line minus a field.
std::string removeTopLevelMember(std::string_view objectText, std::string_view key);

// JavaScript's Number#toString, which claude's messages print numbers with.
std::string formatJavaScriptNumber(double value);

// claude's text-mode line for an error result; empty for a success.
std::string describeResultErrorForText(const ResultMessage& result,
                                       const PrintPlan& plan);

class PrintOutputRenderer
{
public:
    explicit PrintOutputRenderer(const PrintPlan& plan);

    // What claude would have written to stdout by now, for this line.
    std::string renderLine(std::string_view line, const Message& message);
    std::string renderEnd();

private:
    const PrintPlan& plan;
    std::vector<std::string> verboseMessages;
};
} // namespace claudecli
