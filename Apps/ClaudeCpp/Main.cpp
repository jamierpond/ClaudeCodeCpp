#include <ClaudeExecutable.h>
#include <ExecutableLookup.h>
#include <Passthrough.h>

#include <eacp/Core/App/Args.h>
#include <eacp/Core/Utils/Environment.h>
#include <eacp/Core/Utils/Files.h>

#include <cstdio>
#include <optional>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{
constexpr auto traceOption = std::string_view {"--claude-cpp-trace"};
constexpr auto claudeNotFoundExitCode = 127;

struct SplitCommandLine
{
    std::vector<std::string> claudeArguments;
    eacp::Vector<std::string> ownArguments;
};

// Our one option comes out before claude sees the command line. Everything
// else is claude's, so it never reaches Args, which would reject it.
SplitCommandLine splitOwnArguments(int argumentCount, char* argumentValues[])
{
    auto split = SplitCommandLine {};
    auto arguments = std::vector<std::string> {argumentValues + 1,
                                               argumentValues + argumentCount};

    for (std::size_t index = 0; index < arguments.size(); ++index)
    {
        const auto& argument = arguments[index];

        if (argument == traceOption)
        {
            split.ownArguments.add(argument);

            if (index + 1 < arguments.size())
                split.ownArguments.add(arguments[++index]);

            continue;
        }

        if (argument.starts_with(std::string {traceOption} + "="))
        {
            split.ownArguments.add(argument);
            continue;
        }

        split.claudeArguments.push_back(argument);
    }

    return split;
}

std::function<void(std::string_view)>
    makeTraceWriter(const std::optional<eacp::FilePath>& tracePath)
{
    if (!tracePath)
        return [](std::string_view) {};

    return [path = *tracePath](std::string_view line)
    { eacp::Files::appendFile(path, std::string {line} + "\n"); };
}

claudecli::ExecutableSearch makeExecutableSearch()
{
    auto search = claudecli::ExecutableSearch {};
    search.pathDirectories =
        executablelookup::splitSearchPath(eacp::getEnvValue("PATH"));
    search.homeDirectory = eacp::getEnvValue("HOME");
    search.excludedExecutable = eacp::Files::executablePath().str();
    return search;
}
} // namespace

int main(int argc, char* argv[])
{
    auto split = splitOwnArguments(argc, argv);
    auto tracePath = std::optional<eacp::FilePath> {};
    auto ownOptions = eacp::Args::Parser {"claude-cpp"};
    ownOptions.option(traceOption, tracePath, "append a trace of every message to");

    if (auto exitCode = ownOptions.exitCodeFor(ownOptions.parse(split.ownArguments)))
        return *exitCode;

    auto executable = claudecli::resolveClaudeExecutable(makeExecutableSearch());

    if (!executable)
    {
        std::fputs("claude-cpp: claude not found on PATH or in ~/.local/bin\n",
                   stderr);
        return claudeNotFoundExitCode;
    }

    auto request = claudecli::PassthroughRequest {};
    request.launch.executable = *executable;
    request.launch.removedEnvironment = claudecli::listNestedSessionVariables(
        eacp::getEnvValue(claudecli::agentVariableName));
    request.arguments = split.claudeArguments;
    request.terminals = {::isatty(STDIN_FILENO) == 1,
                         ::isatty(STDOUT_FILENO) == 1,
                         ::isatty(STDERR_FILENO) == 1};
    request.onTrace = makeTraceWriter(tracePath);
    request.onTrace("claude-cpp: running " + *executable);

    return claudecli::runClaudeCommandLine(request);
}
