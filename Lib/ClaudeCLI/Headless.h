#pragma once

#include "ClaudeLaunch.h"
#include "Choices.h"
#include "Messages.h"
#include "Requests.h"

#include <eacp/Core/Threads/Async.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
struct HeadlessOptions
{
    ClaudeLaunch launch;

    // Everything after the stream-json flags the session adds itself (-p,
    // --output-format, --input-format, --verbose): model, permission mode,
    // resume, and the rest.
    std::vector<std::string> arguments;

    // Adds `--permission-prompt-tool stdio`, which sends can_use_tool control
    // requests to this host instead of denying them.
    bool answersPermissionPrompts = false;

    // claude's stderr goes straight to this descriptor as it is written
    // (claude-cpp passes its own stderr); empty collects it for
    // getErrorOutput.
    std::optional<int> standardErrorDescriptor;

    std::function<void(std::string_view)> onTrace = [](std::string_view) {};
};

std::vector<std::string> buildHeadlessArguments(const HeadlessOptions& options);

// One `claude -p` speaking stream-json both ways. Every callback runs on
// eacp's main thread, so the session needs eacp's loop running (Apps::run).
class HeadlessSession
{
public:
    explicit HeadlessSession(HeadlessOptions options);
    ~HeadlessSession();

    HeadlessSession(const HeadlessSession&) = delete;
    HeadlessSession& operator=(const HeadlessSession&) = delete;

    bool start();
    [[nodiscard]] bool isRunning() const;

    void send(const OutgoingUserMessage& message);

    // A line written as is (a newline is added if missing): for hosts that
    // already speak the protocol.
    void sendLine(std::string line);

    // Bytes passed straight to claude's stdin, for a host relaying a stream.
    void sendRawBytes(const std::string& bytes);

    eacp::Threads::Async<ControlResponseMessage>
        request(const ControlRequest& request);
    eacp::Threads::Async<ControlResponseMessage> interrupt();

    // The normal end of a session: claude finishes the turn in flight and
    // exits.
    void closeInput();
    void terminate();

    eacp::Threads::Async<int> getExit() const;
    [[nodiscard]] std::optional<int> getExitCode() const;

    // claude's stderr, complete once the session has exited.
    [[nodiscard]] std::string getErrorOutput() const;

    std::function<void(std::string_view line, const Message& message)> onLine =
        [](std::string_view, const Message&) {};
    std::function<void(const SystemInitMessage&)> onSystemInit =
        [](const SystemInitMessage&) {};
    std::function<void(const AssistantMessage&)> onAssistant =
        [](const AssistantMessage&) {};
    std::function<void(const UserMessage&)> onUser = [](const UserMessage&) {};
    std::function<void(const ResultMessage&)> onResult = [](const ResultMessage&) {};
    std::function<void(const StreamEventMessage&)> onStreamEvent =
        [](const StreamEventMessage&) {};
    std::function<void(const RateLimitEventMessage&)> onRateLimit =
        [](const RateLimitEventMessage&) {};
    std::function<void(const ControlCancelRequestMessage&)> onControlCancel =
        [](const ControlCancelRequestMessage&) {};
    std::function<void(const UnknownMessage&)> onUnknown =
        [](const UnknownMessage&) {};

    std::function<PermissionDecision(const CanUseToolRequest&)> onPermissionRequest =
        [](const CanUseToolRequest&)
    { return PermissionDecision {PermissionDeny {"No permission handler", false}}; };

    // Set this instead of onPermissionRequest to answer later; an answer to
    // a request claude has cancelled is dropped.
    std::function<void(const CanUseToolRequest&,
                       std::function<void(const PermissionDecision&)>)>
        onPermissionRequestDeferred {};

    std::function<Miro::JSON(const HookCallbackRequest&)> onHookCallback =
        [](const HookCallbackRequest&)
    { return Miro::JSON {Miro::Json::Object {}}; };

    // Empty answers the JSON-RPC message as having no server.
    std::function<std::optional<Miro::JSON>(const McpMessageRequest&)> onMcpMessage =
        [](const McpMessageRequest&) { return std::optional<Miro::JSON> {}; };

    std::function<ElicitationResponse(const ElicitationRequest&)> onElicitation =
        [](const ElicitationRequest&) { return ElicitationResponse {}; };

    std::function<void(int exitCode)> onExit = [](int) {};

private:
    struct Native;
    std::shared_ptr<Native> native;
};

struct PrintOptions
{
    ClaudeLaunch launch;
    std::string prompt;
    std::vector<std::string> arguments;
    OutputFormat outputFormat = OutputFormat::json;
};

struct PrintResult
{
    bool hasLaunched = false;
    int exitCode = -1;
    std::string output;
    std::string errorOutput;
    std::optional<ResultMessage> result;
};

std::vector<std::string> buildPrintArguments(const PrintOptions& options);

// The last result object in `--output-format json` output, verbose (an
// array of every message) or not.
std::optional<ResultMessage> findResultInJsonOutput(std::string_view output);

// One `claude -p` that resolves on the main thread once claude exits.
eacp::Threads::Async<PrintResult> runPrint(const PrintOptions& options);
} // namespace claudecli
