#include <Environment.h>
#include <ClaudeExecutable.h>
#include <Passthrough.h>

#include <eacp/Core/Utils/Files.h>

#include <cstdio>
#include <optional>
#include <string>
#include <unistd.h>
#include <vector>

extern char** environ;

namespace
{
constexpr auto traceOption = std::string_view {"--claude-cpp-trace"};
constexpr auto claudeNotFoundExitCode = 127;

struct TraceRequest
{
    std::vector<std::string> claudeArguments;
    std::optional<std::string> tracePath;
};

// The one option of our own: taken out before claude sees the command line.
TraceRequest extractTraceOption(int argumentCount, char* argumentValues[])
{
    auto request = TraceRequest {};
    auto arguments = std::vector<std::string> {argumentValues + 1,
                                               argumentValues + argumentCount};
    auto equalsForm = std::string {traceOption} + "=";

    for (std::size_t index = 0; index < arguments.size(); ++index)
    {
        const auto& argument = arguments[index];

        if (argument == traceOption && index + 1 < arguments.size())
        {
            request.tracePath = arguments[++index];
            continue;
        }

        if (argument.starts_with(equalsForm))
        {
            request.tracePath = argument.substr(equalsForm.size());
            continue;
        }

        request.claudeArguments.push_back(argument);
    }

    return request;
}

std::function<void(std::string_view)>
    makeTraceWriter(const std::optional<std::string>& tracePath)
{
    if (!tracePath)
        return [](std::string_view) {};

    auto path = eacp::FilePath {*tracePath};
    return [path](std::string_view line)
    { eacp::Files::appendFile(path, std::string {line} + "\n"); };
}

claudecli::Environment readOwnEnvironment()
{
    return claudecli::parseEnvironmentBlock(environ);
}

std::string readOwnExecutablePath()
{
    return eacp::Files::executablePath().str();
}
} // namespace

int main(int argc, char* argv[])
{
    auto trace = extractTraceOption(argc, argv);
    auto environment = readOwnEnvironment();
    auto search = claudecli::makeExecutableSearch(environment);
    search.excludedExecutable = readOwnExecutablePath();
    auto executable = claudecli::resolveClaudeExecutable(search);

    if (!executable)
    {
        std::fputs("claude-cpp: claude not found on PATH or in ~/.local/bin\n",
                   stderr);
        return claudeNotFoundExitCode;
    }

    auto request = claudecli::PassthroughRequest {};
    request.launch.executable = *executable;
    request.launch.environment = claudecli::buildChildEnvironment(environment);
    request.launch.ownEnvironment = environment;
    request.arguments = trace.claudeArguments;
    request.terminals = {::isatty(STDIN_FILENO) == 1,
                         ::isatty(STDOUT_FILENO) == 1,
                         ::isatty(STDERR_FILENO) == 1};
    request.onTrace = makeTraceWriter(trace.tracePath);
    request.onTrace("claude-cpp: running " + *executable);

    return claudecli::runClaudeCommandLine(request);
}
