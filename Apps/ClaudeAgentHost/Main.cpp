#include <ClaudeBackend.h>
#include <ClaudeExecutable.h>
#include <ExecutableLookup.h>
#include <FileUris.h>
#include <LineTransports.h>
#include <Sessions.h>
#include <WebSocketHostTransport.h>

#include <eacp/Core/App/App.h>
#include <eacp/Core/App/Args.h>
#include <eacp/Core/Platform/Platform.h>
#include <eacp/Core/Utils/Environment.h>
#include <eacp/Core/Utils/Files.h>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>

namespace
{
constexpr auto claudeNotFoundExitCode = 127;
constexpr auto listenFailedExitCode = 1;
constexpr auto largestPort = 65535;

struct HostConfiguration
{
    bool usesStandardStreams = false;
    std::optional<int> port;
    bool listensOnAllInterfaces = false;
    claudehost::ClaudeBackendOptions backend;
};

ahp::HostOptions makeHostOptions(const HostConfiguration& configuration)
{
    auto options = ahp::HostOptions {};
    options.serverInfo.version = std::string {"0.1.0"};
    options.defaultDirectory =
        claudehost::makeFileUri(configuration.backend.defaultDirectory);

    if (eacp::Platform::isWindows())
        options.pathStyle = std::string {"windows"};
    else
        options.pathStyle = std::string {"posix"};

    return options;
}

// The host, Claude behind it and one transport, for the life of the loop.
class AgentHostApp
{
public:
    explicit AgentHostApp(const HostConfiguration& configuration)
        : host(makeHostOptions(configuration))
        , backend(host, configuration.backend)
    {
        host.setBackend(backend);

        if (configuration.usesStandardStreams)
        {
            standardStreams = std::make_unique<ahp::StandardStreamHostTransport>(
                host, [] { eacp::Apps::quit(0); });
            standardStreams->start();
            return;
        }

        auto options = ahp::WebSocketHostOptions {};
        options.port = static_cast<std::uint16_t>(*configuration.port);
        options.listensOnAllInterfaces = configuration.listensOnAllInterfaces;
        webSocket = std::make_unique<ahp::WebSocketHostTransport>(host, options);

        if (!webSocket->listen())
        {
            std::fprintf(stderr,
                         "claude-agent-host: cannot listen on port %d\n",
                         *configuration.port);
            eacp::Apps::quit(listenFailedExitCode);
            return;
        }

        std::fprintf(stderr,
                     "claude-agent-host: listening on ws://%s:%u\n",
                     configuration.listensOnAllInterfaces ? "0.0.0.0" : "127.0.0.1",
                     static_cast<unsigned>(webSocket->getPort()));
        std::fflush(stderr);
    }

private:
    ahp::AgentHost host;
    claudehost::ClaudeBackend backend;
    std::unique_ptr<ahp::StandardStreamHostTransport> standardStreams;
    std::unique_ptr<ahp::WebSocketHostTransport> webSocket;
};

std::string readHomeDirectory()
{
    auto home = eacp::getEnvValue("HOME");

    if (home.empty())
        home = eacp::getEnvValue("USERPROFILE");

    return home;
}

claudecli::ExecutableSearch makeExecutableSearch()
{
    auto search = claudecli::ExecutableSearch {};
    search.pathDirectories =
        executablelookup::splitSearchPath(eacp::getEnvValue("PATH"));
    search.homeDirectory = readHomeDirectory();
    search.excludedExecutable = eacp::Files::executablePath().str();
    return search;
}
} // namespace

int main(int argc, char* argv[])
{
    auto configuration = HostConfiguration {};
    auto directory = std::optional<std::string> {};
    auto model = std::string {};
    auto claudeArguments = eacp::Vector<std::string> {};
    auto claudePath = std::optional<std::string> {};

    auto parser = eacp::Args::Parser {
        "claude-agent-host",
        "An Agent Host Protocol (1.1.0) host for the Claude Code sessions on this machine."};
    parser.flag(
        "--stdio",
        configuration.usesStandardStreams,
        "speak AHP on stdin and stdout, one JSON-RPC message per line (for ssh)");
    parser
        .option("--port",
                configuration.port,
                "serve AHP over WebSocket on this port (0 picks one)")
        .atLeast(0)
        .atMost(largestPort);
    parser.flag(
        "--listen-on-all-interfaces",
        configuration.listensOnAllInterfaces,
        "accept WebSocket connections from other machines, not only this one");
    parser.option("--model", model, "the model every claude the host starts uses");
    parser.option(
        "--directory", directory, "where sessions created without a directory run");
    parser.option("--claude-argument",
                  claudeArguments,
                  "a further flag for every claude the host starts");
    parser.option("--claude", claudePath, "the claude executable to run");

    if (auto exitCode = parser.exitCodeFor(parser.parse(argc, argv)))
        return *exitCode;

    if (configuration.usesStandardStreams == configuration.port.has_value())
    {
        std::fputs("claude-agent-host: give exactly one of --stdio or --port\n",
                   stderr);
        return eacp::Args::badArguments;
    }

    auto executable = claudePath;

    if (!executable)
        executable = claudecli::resolveClaudeExecutable(makeExecutableSearch());

    if (!executable)
    {
        std::fputs(
            "claude-agent-host: claude not found on PATH or in ~/.local/bin\n",
            stderr);
        return claudeNotFoundExitCode;
    }

    auto& backend = configuration.backend;
    backend.launch.executable = *executable;
    backend.launch.removedEnvironment = claudecli::listNestedSessionVariables(
        eacp::getEnvValue(claudecli::agentVariableName));
    backend.configDirectory = claudecli::resolveClaudeConfigDirectory(
        eacp::getEnvValue("CLAUDE_CONFIG_DIR"), readHomeDirectory());
    backend.defaultDirectory =
        std::filesystem::absolute(
            directory.value_or(std::filesystem::current_path().string()))
            .lexically_normal()
            .string();
    backend.model = model;
    backend.claudeArguments.assign(claudeArguments.begin(), claudeArguments.end());

    return eacp::Apps::run<AgentHostApp>(configuration);
}
