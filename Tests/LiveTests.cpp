// Runs the real claude with --model haiku: needs a login and costs a few
// cents. Not part of `just test`; build with -DCLAUDECLI_LIVE_TESTS=ON.

#include <Background.h>
#include <eacp/Core/Utils/Environment.h>
#include <ClaudeExecutable.h>
#include <ExecutableLookup.h>
#include <Headless.h>

#include <eacp/Core/Utils/Files.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudecli;

namespace
{
constexpr auto turnTimeout = eacp::Time::MS {120000};
constexpr auto liveModel = std::string_view {"haiku"};
constexpr auto denialMessage = std::string_view {"Denied by ClaudeCLILiveTests"};

ClaudeLaunch makeLiveLaunch()
{
    auto search = ExecutableSearch {};
    search.pathDirectories =
        executablelookup::splitSearchPath(eacp::getEnvValue("PATH"));
    search.homeDirectory = eacp::getEnvValue("HOME");
    auto executable = resolveClaudeExecutable(search);
    check(executable.has_value());

    auto directory = eacp::FilePath::tempDirectory() / "ClaudeCLILiveTests";
    eacp::Files::createDirectories(directory);

    auto launch = ClaudeLaunch {};
    launch.executable = executable.value_or("");
    launch.workingDirectory = directory.str();
    launch.removedEnvironment =
        listNestedSessionVariables(eacp::getEnvValue(agentVariableName));
    return launch;
}

HeadlessOptions makeLiveSessionOptions()
{
    auto options = HeadlessOptions {};
    options.launch = makeLiveLaunch();
    options.arguments = {"--model", std::string {liveModel}};
    options.answersPermissionPrompts = true;
    return options;
}

ResultMessage waitForNextResult(HeadlessSession& session)
{
    auto promise = eacp::Threads::AsyncPromise<ResultMessage> {};
    session.onResult = [promise](const ResultMessage& result)
    { promise.resolve(result); };
    return promise.get().waitFor(turnTimeout);
}
} // namespace

auto tPrint = test("Live/runPrint json") = []
{
    auto options = PrintOptions {};
    options.launch = makeLiveLaunch();
    options.prompt = "Reply with exactly: hello";
    options.arguments = {"--model", std::string {liveModel}};

    auto result = runPrint(options).waitFor(turnTimeout);
    check(result.exitCode == 0);
    check(result.result.has_value());
    check(result.result
          && result.result->result == std::optional<std::string> {"hello"});
};

auto tSession = test("Live/initialize, a denied tool, an interrupt") = []
{
    auto session = HeadlessSession {makeLiveSessionOptions()};
    auto permissionRequests = std::vector<CanUseToolRequest> {};
    session.onPermissionRequest = [&](const CanUseToolRequest& request)
    {
        permissionRequests.push_back(request);
        return PermissionDecision {
            PermissionDeny {std::string {denialMessage}, false}};
    };

    check(session.start());

    auto initialized = session.request(InitializeRequest {}).waitFor(turnTimeout);
    check(isSuccessfulResponse(initialized));

    session.send(makeTextUserMessage(
        "Use the Bash tool to run exactly: touch live-probe.txt . Do nothing else."));
    auto denied = waitForNextResult(session);
    check(!permissionRequests.empty());
    check(!permissionRequests.empty() && permissionRequests[0].toolName == "Bash");
    check(!denied.permissionDenials.empty());

    session.send(
        makeTextUserMessage("Count slowly from 1 to 300, one number per line."));
    auto interrupted = session.interrupt().waitFor(turnTimeout);
    check(isSuccessfulResponse(interrupted));
    waitForNextResult(session);

    session.closeInput();
    check(session.getExit().waitFor(turnTimeout) == 0);
};

auto tAgents = test("Live/agents --json parses") = []
{
    auto list = listAgents(makeLiveLaunch(), AgentsCommand {});
    check(list.commandOutput.exitCode == 0);
    check(list.listing.parseError.empty());

    for (const auto& agent: list.listing.agents)
        check(!agent.sessionId.empty());
};
