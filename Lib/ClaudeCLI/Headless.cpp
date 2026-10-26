#include "Headless.h"

#include <LineSplitter.h>

#include <eacp/Core/Threads/EventLoop.h>

#include <eacp/Core/Threads/Thread.h>

#include <map>
#include <set>

namespace claudecli
{
namespace
{
constexpr auto unsupportedRequestError = "Unsupported control request subtype: ";

std::vector<std::string> buildHeadlessArguments(const HeadlessOptions& options)
{
    auto arguments = std::vector<std::string> {"-p",
                                               "--output-format",
                                               "stream-json",
                                               "--input-format",
                                               "stream-json",
                                               "--verbose"};

    if (options.answersPermissionPrompts)
    {
        arguments.emplace_back("--permission-prompt-tool");
        arguments.emplace_back("stdio");
    }

    for (const auto& argument: options.arguments)
        arguments.push_back(argument);

    return arguments;
}

std::vector<std::string> buildPrintArguments(const PrintOptions& options)
{
    auto arguments = std::vector<std::string> {
        "-p", "--output-format", std::string {getSpelling(options.outputFormat)}};

    for (const auto& argument: options.arguments)
        arguments.push_back(argument);

    arguments.emplace_back("--");
    arguments.push_back(options.prompt);
    return arguments;
}

std::optional<ResultMessage> findResultInJsonOutput(std::string_view output)
{
    auto value = Miro::JSON {};

    try
    {
        value = Miro::Json::parse(output);
    }
    catch (const Miro::Json::Error&)
    {
        return std::nullopt;
    }

    auto candidates = std::vector<Miro::JSON> {};

    if (value.isArray())
    {
        for (const auto& element: value.asArray())
            candidates.push_back(element);
    }
    else
    {
        candidates.push_back(value);
    }

    auto found = std::optional<ResultMessage> {};

    for (const auto& candidate: candidates)
    {
        auto message = parseMessage(candidate);

        if (auto result = std::get_if<ResultMessage>(&message))
            found = *result;
    }

    return found;
}
} // namespace

struct HeadlessSession::Native : std::enable_shared_from_this<Native>
{
    explicit Native(HeadlessOptions optionsToUse)
        : options(std::move(optionsToUse))
    {
    }

    ~Native()
    {
        if (process)
            process->kill();

        if (exitWatcher.isJoinable())
            exitWatcher.join();
    }

    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    // Only the main thread ever holds a strong reference: the reader and the
    // exit watcher post what they see through weak ones, so the session is
    // never destroyed on (and never has to join) one of its own threads.
    bool start()
    {
        auto processOptions =
            makeProcessOptions(options.launch, buildHeadlessArguments(options));
        processOptions.inheritErrorOutput = options.inheritsErrorOutput;

        auto weakSelf = weak_from_this();
        processOptions.onOutput = [weakSelf](std::string_view chunk)
        {
            eacp::Threads::callAsync(
                [weakSelf, bytes = std::string {chunk}]
                {
                    if (auto self = weakSelf.lock())
                        self->receiveChunk(bytes);
                });
        };

        process =
            std::make_unique<eacp::Processes::Process>(std::move(processOptions));

        if (!process->launched())
        {
            options.onTrace("headless: launch failed");
            return false;
        }

        options.onTrace("headless: started pid " + std::to_string(process->id()));
        exitWatcher.start(
            [weakSelf, launched = process.get()]
            {
                auto exitCode = launched->wait();
                eacp::Threads::callAsync(
                    [weakSelf, exitCode]
                    {
                        if (auto self = weakSelf.lock())
                            self->handleExit(exitCode);
                    });
            });
        return true;
    }

    void receiveChunk(std::string_view chunk)
    {
        for (const auto& line: splitter.appendChunk(chunk))
            handleLine(line);
    }

    void handleLine(const std::string& line)
    {
        auto message = parseMessageLine(line);
        options.onTrace("headless: " + std::string {getMessageTypeName(message)}
                        + " " + line);

        if (!owner)
            return;

        getOwner().onLine(line, message);
        dispatchMessage(message);
    }

    void dispatchMessage(const Message& message)
    {
        if (auto init = std::get_if<SystemInitMessage>(&message))
            getOwner().onSystemInit(*init);
        else if (auto assistant = std::get_if<AssistantMessage>(&message))
            getOwner().onAssistant(*assistant);
        else if (auto user = std::get_if<UserMessage>(&message))
            getOwner().onUser(*user);
        else if (auto result = std::get_if<ResultMessage>(&message))
            getOwner().onResult(*result);
        else if (auto event = std::get_if<StreamEventMessage>(&message))
            getOwner().onStreamEvent(*event);
        else if (auto rateLimit = std::get_if<RateLimitEventMessage>(&message))
            getOwner().onRateLimit(*rateLimit);
        else if (auto request = std::get_if<ControlRequestMessage>(&message))
            answerControlRequest(*request);
        else if (auto response = std::get_if<ControlResponseMessage>(&message))
            settlePendingRequest(*response);
        else if (auto cancel = std::get_if<ControlCancelRequestMessage>(&message))
            cancelControlRequest(*cancel);
        else if (auto unknown = std::get_if<UnknownMessage>(&message))
            getOwner().onUnknown(*unknown);
    }

    void answerControlRequest(const ControlRequestMessage& message)
    {
        const auto& id = message.requestId;

        if (auto permission = std::get_if<CanUseToolRequest>(&message.request))
        {
            answerPermissionRequest(id, *permission);
            return;
        }

        if (auto hook = std::get_if<HookCallbackRequest>(&message.request))
        {
            writeLine(
                formatSuccessResponseLine(id, getOwner().onHookCallback(*hook)));
            return;
        }

        if (auto mcp = std::get_if<McpMessageRequest>(&message.request))
        {
            auto reply = getOwner().onMcpMessage(*mcp);

            if (reply)
            {
                auto body = Miro::Json::Object {{"mcp_response", *reply}};
                writeLine(formatSuccessResponseLine(id, body));
            }
            else
            {
                writeLine(formatSuccessResponseLine(
                    id, makeUnhandledMcpResponseBody(*mcp)));
            }

            return;
        }

        if (auto elicitation = std::get_if<ElicitationRequest>(&message.request))
        {
            auto body =
                makeElicitationResponseBody(getOwner().onElicitation(*elicitation));
            writeLine(formatSuccessResponseLine(id, body));
            return;
        }

        writeLine(
            formatErrorResponseLine(id, unsupportedRequestError + message.subtype));
    }

    void answerPermissionRequest(const std::string& id,
                                 const CanUseToolRequest& request)
    {
        if (!getOwner().onPermissionRequestDeferred)
        {
            auto decision = getOwner().onPermissionRequest(request);
            writeLine(formatSuccessResponseLine(
                id, makePermissionResponseBody(decision, request)));
            return;
        }

        openPermissionRequests.insert(id);
        auto weakSelf = weak_from_this();
        getOwner().onPermissionRequestDeferred(
            request,
            [weakSelf, id, request](const PermissionDecision& decision)
            {
                auto self = weakSelf.lock();

                if (!self || self->openPermissionRequests.erase(id) == 0)
                    return;

                self->writeLine(formatSuccessResponseLine(
                    id, makePermissionResponseBody(decision, request)));
            });
    }

    void cancelControlRequest(const ControlCancelRequestMessage& cancel)
    {
        openPermissionRequests.erase(cancel.requestId);
        getOwner().onControlCancel(cancel);
    }

    void settlePendingRequest(const ControlResponseMessage& response)
    {
        auto pending = pendingRequests.find(response.response.requestId);

        if (pending == pendingRequests.end())
            return;

        auto promise = pending->second;
        pendingRequests.erase(pending);

        if (isSuccessfulResponse(response))
            promise.resolve(response);
        else
        {
            promise.reject(
                response.response.error.value_or("control request failed"));
        }
    }

    eacp::Threads::Async<ControlResponseMessage>
        sendRequest(const ControlRequest& request)
    {
        auto id = makeRequestId(++requestCounter);
        auto promise = eacp::Threads::AsyncPromise<ControlResponseMessage> {};
        pendingRequests.emplace(id, promise);
        writeLine(formatControlRequestLine(id, request));
        return promise.get();
    }

    void writeLine(const std::string& line)
    {
        options.onTrace("headless: sent " + line);

        if (process)
            process->writeToInput(line);
    }

    void handleExit(int exitCode)
    {
        if (auto line = splitter.takeUnterminatedLine())
            handleLine(*line);

        options.onTrace("headless: exit " + std::to_string(exitCode));
        errorOutput = process->errorOutput();
        finalExitCode = exitCode;

        for (auto& [id, promise]: pendingRequests)
            promise.reject("claude exited before answering " + id);

        pendingRequests.clear();
        exitPromise.resolve(exitCode);

        if (owner)
            getOwner().onExit(exitCode);
    }

    HeadlessOptions options;
    HeadlessSession& getOwner() { return owner->get(); }

    // Empty once the session object is gone and only queued work remains.
    std::optional<std::reference_wrapper<HeadlessSession>> owner;
    std::unique_ptr<eacp::Processes::Process> process;
    eacp::Threads::Thread exitWatcher;
    textlines::LineSplitter splitter;
    std::map<std::string, eacp::Threads::AsyncPromise<ControlResponseMessage>>
        pendingRequests;
    std::set<std::string> openPermissionRequests;
    eacp::Threads::AsyncPromise<int> exitPromise;
    std::optional<int> finalExitCode;
    std::string errorOutput;
    int requestCounter = 0;
};

HeadlessSession::HeadlessSession(HeadlessOptions options)
    : native(std::make_shared<Native>(std::move(options)))
{
    native->owner = std::ref(*this);
}

HeadlessSession::~HeadlessSession()
{
    native->owner.reset();
}

bool HeadlessSession::start()
{
    return native->start();
}

bool HeadlessSession::isRunning() const
{
    return native->process && !native->finalExitCode;
}

void HeadlessSession::send(const OutgoingUserMessage& message)
{
    native->writeLine(formatUserMessageLine(message));
}

void HeadlessSession::sendLine(std::string line)
{
    native->writeLine(textlines::terminateLine(std::move(line)));
}

void HeadlessSession::sendRawBytes(const std::string& bytes)
{
    native->writeLine(bytes);
}

eacp::Threads::Async<ControlResponseMessage>
    HeadlessSession::request(const ControlRequest& request)
{
    return native->sendRequest(request);
}

eacp::Threads::Async<ControlResponseMessage> HeadlessSession::interrupt()
{
    return native->sendRequest(InterruptRequest {});
}

void HeadlessSession::closeInput()
{
    native->options.onTrace("headless: closed stdin");

    if (native->process)
        native->process->closeInput();
}

void HeadlessSession::terminate()
{
    if (native->process)
        native->process->terminate();
}

eacp::Threads::Async<int> HeadlessSession::getExit() const
{
    return native->exitPromise.get();
}

std::optional<int> HeadlessSession::getExitCode() const
{
    return native->finalExitCode;
}

std::string HeadlessSession::getErrorOutput() const
{
    return native->errorOutput;
}

eacp::Threads::Async<PrintResult> runPrint(const PrintOptions& options)
{
    auto promise = eacp::Threads::AsyncPromise<PrintResult> {};
    auto running = eacp::Processes::runAsync(
        makeProcessOptions(options.launch, buildPrintArguments(options)));
    auto outputFormat = options.outputFormat;

    running.then(
        [promise, outputFormat](const eacp::Processes::ProcessResult& finished)
        {
            auto result = PrintResult {};
            result.hasLaunched = finished.launched;
            result.exitCode = finished.exitCode;
            result.output = finished.output;
            result.errorOutput = finished.errorOutput;

            if (outputFormat == OutputFormat::json)
                result.result = findResultInJsonOutput(result.output);

            promise.resolve(result);
        },
        [promise](const std::string& error) { promise.reject(error); });

    return promise.get();
}
} // namespace claudecli
