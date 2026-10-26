#include "Passthrough.h"
#include "Headless.h"
#include "PrintOutput.h"

#include <eacp/Core/App/App.h>
#include <eacp/Core/Threads/EventLoop.h>
#include <eacp/Core/Threads/Thread.h>

#include <ForegroundProcess.h>
#include <Pty.h>

#include <cstdio>
#include <memory>
#include <atomic>
#include <poll.h>
#include <unistd.h>

namespace claudecli
{
namespace
{
constexpr auto standardInputChunkSize = std::size_t {65536};

template <typename Alternative>
bool hasHelpOption(const Alternative& command)
{
    if constexpr (requires { command.help; })
        return command.help;
    else
        return false;
}

struct InteractiveCommandVisitor
{
    bool operator()(const SessionCommand& command) const
    {
        return !command.print && !command.version && !command.background;
    }

    bool operator()(const AgentsCommand& command) const { return !command.json; }
    bool operator()(const AttachCommand&) const { return true; }
    bool operator()(const AuthLoginCommand&) const { return true; }
    bool operator()(const SetupTokenCommand&) const { return true; }
    bool operator()(const McpLoginCommand&) const { return true; }
    bool operator()(const McpAddCommand& command) const
    {
        return command.clientSecret;
    }

    bool operator()(const McpAddJsonCommand& command) const
    {
        return command.clientSecret;
    }

    bool operator()(const McpAddFromClaudeDesktopCommand&) const { return true; }
    bool operator()(const ImportCommand& command) const
    {
        return !command.yes.isPresent;
    }

    bool operator()(const PurgeCommand& command) const
    {
        return command.interactive || (!command.yes && !command.dryRun);
    }

    bool operator()(const AutoModeResetCommand& command) const
    {
        return !command.yes;
    }
    bool operator()(const PluginInstallCommand& command) const
    {
        return !command.yes;
    }
    bool operator()(const PluginUpdateCommand& command) const
    {
        return !command.yes;
    }

    bool operator()(const PluginUninstallCommand& command) const
    {
        return command.prune && !command.yes;
    }

    bool operator()(const PluginPruneCommand& command) const
    {
        return !command.yes && !command.dryRun;
    }

    bool operator()(const PluginEvalCommand& command) const
    {
        return !command.trustPlugin;
    }

    bool operator()(const PluginEvalInitCommand& command) const
    {
        return !command.bare;
    }

    bool operator()(const UltrareviewCommand& command) const
    {
        return !command.trustWorkspace;
    }

    template <typename Other>
    bool operator()(const Other&) const
    {
        return false;
    }
};

bool asksForHelp(const Command& command)
{
    return std::visit(
        [](const auto& alternative) { return hasHelpOption(alternative); }, command);
}

// Exact bytes, flushed: eacp's Console::print adds a newline, and claude's
// text-mode errors end without one.
void writeToStream(std::FILE* stream, std::string_view text)
{
    std::fwrite(text.data(), 1, text.size(), stream);
    std::fflush(stream);
}

int runInherited(const PassthroughRequest& request)
{
    request.onTrace("passthrough: inherited stdio");
    return pty::runInForeground(
        makeProcessOptions(request.launch, request.arguments));
}

int runOnPseudoTerminal(const PassthroughRequest& request)
{
    auto options = makePtyOptions(request.launch, request.arguments);
    options.onTrace = request.onTrace;

    if (!request.terminals.isErrorTerminal)
        options.standardErrorDescriptor = STDERR_FILENO;

    return pty::runAttached(options);
}

// The eacp app behind the headless channel: claude's stream-json on one
// side, claude's own -p stdout rebuilt on the other.
class HeadlessPrintPassthrough
{
public:
    HeadlessPrintPassthrough(const PassthroughRequest& request,
                             const PrintPlan& planToUse)
        : plan(planToUse)
        , session(
              std::make_shared<HeadlessSession>(makeSessionOptions(request, plan)))
    {
        session->onLine = [this](std::string_view line, const Message& message)
        { handleLine(line, message); };
        session->onExit = [this](int exitCode) { finish(exitCode); };

        if (!session->start())
        {
            eacp::Apps::quit(launchFailureExitCode);
            return;
        }

        if (plan.forwardsStandardInput)
            startForwardingStandardInput();
        else
            session->send(makeTextUserMessage(plan.prompt));
    }

    ~HeadlessPrintPassthrough()
    {
        isStopping = true;

        if (inputReader.isJoinable())
            inputReader.join();
    }

    HeadlessPrintPassthrough(const HeadlessPrintPassthrough&) = delete;
    HeadlessPrintPassthrough& operator=(const HeadlessPrintPassthrough&) = delete;

private:
    static constexpr auto launchFailureExitCode = 127;
    static constexpr auto inputPollMilliseconds = 100;

    static HeadlessOptions makeSessionOptions(const PassthroughRequest& request,
                                              const PrintPlan& plan)
    {
        auto options = HeadlessOptions {};
        options.launch = request.launch;
        options.arguments = plan.sessionArguments;
        options.onTrace = request.onTrace;
        options.inheritsErrorOutput = true;
        return options;
    }

    void handleLine(std::string_view line, const Message& message)
    {
        writeToStream(stdout, renderer.renderLine(line, message));

        if (std::holds_alternative<ResultMessage>(message)
            && !plan.forwardsStandardInput)
        {
            session->closeInput();
        }
    }

    void finish(int exitCode)
    {
        writeToStream(stdout, renderer.renderEnd());
        eacp::Apps::quit(exitCode);
    }

    void startForwardingStandardInput()
    {
        auto weakSession = std::weak_ptr<HeadlessSession> {session};
        inputReader.start([this, weakSession]
                          { forwardStandardInput(weakSession, isStopping); });
    }

    // Waits on stdin in short polls so the app can stop it and join.
    static void
        forwardStandardInput(const std::weak_ptr<HeadlessSession>& weakSession,
                             const std::atomic<bool>& shouldStop)
    {
        auto buffer = std::string(standardInputChunkSize, '\0');

        while (!shouldStop)
        {
            auto waiting = pollfd {STDIN_FILENO, POLLIN, 0};

            if (::poll(&waiting, 1, inputPollMilliseconds) == 0)
                continue;

            auto count = ::read(STDIN_FILENO, buffer.data(), buffer.size());

            if (count <= 0)
                break;

            auto chunk = buffer.substr(0, static_cast<std::size_t>(count));
            eacp::Threads::callAsync(
                [weakSession, chunk]
                {
                    if (auto alive = weakSession.lock())
                        alive->sendRawBytes(chunk);
                });
        }

        eacp::Threads::callAsync(
            [weakSession]
            {
                if (auto alive = weakSession.lock())
                    alive->closeInput();
            });
    }

    PrintPlan plan;
    PrintOutputRenderer renderer {plan};
    std::shared_ptr<HeadlessSession> session;
    std::atomic<bool> isStopping = false;
    eacp::Threads::Thread inputReader;
};
} // namespace

bool isInteractiveCommand(const Command& command)
{
    if (asksForHelp(command))
        return false;

    return std::visit(InteractiveCommandVisitor {}, command);
}

CommandChannel chooseCommandChannel(const ParsedCommandLine& commandLine,
                                    TerminalState terminals)
{
    const auto& command = commandLine.command;
    auto hasTerminal = terminals.isInputTerminal && terminals.isOutputTerminal;

    if (isInteractiveCommand(command))
    {
        if (hasTerminal)
            return CommandChannel::attachedTerminal;

        return CommandChannel::inheritedOutput;
    }

    if (makePrintPlan(commandLine, terminals))
        return CommandChannel::headlessPrint;

    return CommandChannel::inheritedOutput;
}

int runClaudeCommandLine(const PassthroughRequest& request)
{
    auto commandLine = parseArguments(request.arguments);
    auto channel = chooseCommandChannel(commandLine, request.terminals);

    switch (channel)
    {
        case CommandChannel::attachedTerminal:
            return runOnPseudoTerminal(request);

        case CommandChannel::headlessPrint:
        {
            request.onTrace("passthrough: headless print");
            auto plan = *makePrintPlan(commandLine, request.terminals);
            return eacp::Apps::run<HeadlessPrintPassthrough>(request, plan);
        }

        case CommandChannel::inheritedOutput:
            return runInherited(request);
    }

    return runInherited(request);
}
} // namespace claudecli
