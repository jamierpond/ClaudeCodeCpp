#include "ClaudeBackend.h"
#include "ClaudeTurnTranslator.h"
#include "FileUris.h"
#include "SessionCatalogue.h"
#include "TranscriptFollower.h"

#include <Headless.h>
#include <Reducers.h>
#include <Timestamps.h>

#include <eacp/Core/Threads/EventLoop.h>
#include <eacp/Core/Threads/Timer.h>
#include <eacp/Core/Utils/File.h>
#include <eacp/Core/Utils/Files.h>

#include <algorithm>
#include <array>
#include <map>
#include <set>

namespace claudehost
{
namespace
{
constexpr auto newSessionTitle = "New session";
constexpr auto longestTitle = std::size_t {80};
constexpr auto uuidLength = std::size_t {36};
constexpr auto deniedMessage = "The user denied this tool call";
constexpr auto readOnlyReason =
    "This session's claude is running elsewhere (in a terminal or another program): it "
    "can be watched here, but only that claude's own input can send it prompts or answer "
    "its permission prompts";
constexpr auto watchReadBytes = std::size_t {1048576};

std::string makeSessionUri(const std::string& sessionId)
{
    return std::string {ahp::ChannelUris::sessionScheme} + "/" + sessionId;
}

std::string makeChatUri(const std::string& sessionId)
{
    return std::string {ahp::ChannelUris::chatScheme} + "/" + sessionId;
}

std::string makeTitle(std::string text)
{
    if (auto newline = text.find('\n'); newline != std::string::npos)
        text = text.substr(0, newline);

    if (text.size() > longestTitle)
        text = text.substr(0, longestTitle) + "…";

    return text;
}

Miro::JSON makeSessionMetadata(const std::string& sessionId,
                               const std::optional<RunningSession>& running,
                               std::string_view runningIn,
                               const std::string& lastPrompt)
{
    auto claude = Miro::Json::Object {};
    claude["sessionId"] = Miro::JSON {sessionId};
    claude["isRunning"] = Miro::JSON {running.has_value() || runningIn == "host"};

    if (!runningIn.empty())
        claude["runningIn"] = Miro::JSON {std::string {runningIn}};

    if (running)
    {
        claude["pid"] = Miro::JSON {running->pid};
        claude["processKind"] = Miro::JSON {running->kind};
        claude["status"] = Miro::JSON {running->status};

        if (!running->waitingFor.empty())
            claude["waitingFor"] = Miro::JSON {running->waitingFor};

        if (!running->name.empty())
            claude["name"] = Miro::JSON {running->name};

        if (!running->tmux.empty())
            claude["tmuxPane"] = Miro::JSON {running->tmux};
    }

    if (!lastPrompt.empty())
        claude["lastPrompt"] = Miro::JSON {lastPrompt};

    auto metadata = Miro::Json::Object {};
    metadata["claudeCode"] = Miro::JSON {std::move(claude)};
    return Miro::JSON {std::move(metadata)};
}

std::string_view describeWhereRunning(const std::optional<RunningSession>& running)
{
    if (!running)
        return {};

    // A headless `claude -p` registers as "interactive" too; only the CLI's
    // own entrypoint is a terminal UI.
    if (running->entrypoint.starts_with("sdk"))
        return "headless";

    if (running->kind == "interactive")
        return "terminal";

    return "background";
}

void setProject(ahp::SessionSummary& summary, const std::string& cwd)
{
    if (cwd.empty())
        return;

    auto uri = makeFileUri(cwd);
    summary.project = ahp::ProjectInfo {uri, getLastPathComponent(cwd)};
    summary.workingDirectories = std::vector<ahp::Uri> {uri};
}

std::optional<RunningSession>
    findRunningSession(const std::vector<RunningSession>& running,
                       const std::string& sessionId)
{
    for (const auto& session: running)
    {
        if (session.sessionId == sessionId)
            return session;
    }

    return std::nullopt;
}

ahp::ErrorInfo makeErrorInfo(std::string type, std::string message)
{
    auto error = ahp::ErrorInfo {};
    error.errorType = std::move(type);
    error.message = std::move(message);
    return error;
}

ahp::RpcError makeRpcError(int code, std::string message)
{
    auto error = ahp::RpcError {};
    error.code = code;
    error.message = std::move(message);
    return error;
}

bool isHexDigit(char character)
{
    return std::string_view {"0123456789abcdefABCDEF"}.find(character)
           != std::string_view::npos;
}

bool isTurnAction(const ahp::Action& action)
{
    return action.holds<ahp::ChatTurnStartedAction>()
           || action.holds<ahp::ChatTurnCancelledAction>()
           || action.holds<ahp::ChatToolCallConfirmedAction>()
           || action.holds<ahp::ChatToolCallResultConfirmedAction>();
}
std::optional<Miro::JSON>
    parseEditedToolInput(const Miro::Omittable<std::string>& edited)
{
    if (!edited)
        return std::nullopt;

    try
    {
        return Miro::Json::parse(*edited);
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}

claudecli::PermissionDecision
    makePermissionDecision(const ahp::ChatToolCallConfirmedAction& confirmed)
{
    if (confirmed.approved)
        return claudecli::PermissionAllow {
            parseEditedToolInput(confirmed.editedToolInput), {}};

    auto message = std::string {deniedMessage};

    if (confirmed.reasonMessage && confirmed.reasonMessage->isString())
        message = confirmed.reasonMessage->asString();

    return claudecli::PermissionDeny {message, false};
}

std::string chooseSessionTitle(const TranscriptOverview& overview,
                               const std::optional<RunningSession>& running)
{
    if (!overview.title.empty())
        return overview.title;

    if (!overview.firstPrompt.empty())
        return overview.firstPrompt;

    if (running && !running->name.empty())
        return running->name;

    return "(no prompt yet)";
}
} // namespace

ahp::SessionSummary
    makeListedSessionSummary(const TranscriptOverview& overview,
                             const std::optional<RunningSession>& running)
{
    auto summary = ahp::SessionSummary {};
    summary.resource = makeSessionUri(overview.sessionId);
    summary.provider = claudeProvider;
    summary.title = makeTitle(chooseSessionTitle(overview, running));
    summary.createdAt =
        overview.createdAt.empty() ? overview.modifiedAt : overview.createdAt;
    summary.modifiedAt = overview.modifiedAt;
    summary.defaultChat = makeChatUri(overview.sessionId);
    summary.status = ahp::SessionStatus::idle;

    if (running)
        summary.status = getRunningSessionStatus(*running);

    setProject(summary,
               overview.cwd.empty() && running ? running->cwd : overview.cwd);
    summary.metadata = makeSessionMetadata(overview.sessionId,
                                           running,
                                           describeWhereRunning(running),
                                           overview.lastPrompt);
    return summary;
}

ahp::SessionSummary makeRunningSessionSummary(const RunningSession& running)
{
    auto overview = TranscriptOverview {};
    overview.sessionId = running.sessionId;
    overview.cwd = running.cwd;
    overview.modifiedAt = ahp::formatTimestamp(running.updatedAt);
    return makeListedSessionSummary(overview, running);
}

std::string readSessionIdFromUri(std::string_view uri)
{
    for (auto scheme:
         {ahp::ChannelUris::sessionScheme, ahp::ChannelUris::chatScheme})
    {
        if (uri.starts_with(scheme))
        {
            uri.remove_prefix(scheme.size());
            break;
        }
    }

    while (uri.starts_with('/'))
        uri.remove_prefix(1);

    return std::string {uri};
}

bool isUuid(std::string_view text)
{
    constexpr auto dashPositions = std::array<std::size_t, 4> {8, 13, 18, 23};

    if (text.size() != uuidLength)
        return false;

    for (auto index = std::size_t {0}; index < text.size(); ++index)
    {
        auto isDashPosition =
            std::find(dashPositions.begin(), dashPositions.end(), index)
            != dashPositions.end();
        auto isExpected =
            isDashPosition ? text[index] == '-' : isHexDigit(text[index]);

        if (!isExpected)
            return false;
    }

    return true;
}

// A session this host drives through a headless claude.
struct LiveSession
{
    std::string sessionId;
    std::string workingDirectory;
    bool isResumed = false;
    std::string model;
    std::unique_ptr<claudecli::HeadlessSession> claude;
    std::optional<ClaudeTurnTranslator> turn;
    std::map<std::string, std::function<void(const claudecli::PermissionDecision&)>>
        answers;
};

// A session running in a terminal, followed through its transcript.
struct WatchedSession
{
    std::string sessionId;
    std::string transcriptPath;
    std::uint64_t readOffset = 0;
    std::string partialLine;
    TranscriptFollower follower;
    std::string status;
    std::string waitingFor;
    bool isRunning = true;
};

struct ClaudeBackend::Native : std::enable_shared_from_this<ClaudeBackend::Native>
{
    Native(ahp::AgentHost& hostToUse, ClaudeBackendOptions optionsToUse)
        : host(hostToUse)
        , options(std::move(optionsToUse))
    {
    }

    ahp::AgentHost& host;
    ClaudeBackendOptions options;
    std::map<std::string, std::unique_ptr<LiveSession>> liveSessions;
    std::map<std::string, std::unique_ptr<WatchedSession>> watchedSessions;
    std::unique_ptr<eacp::Threads::Timer> watchTimer;

    // ---- sessions the host drives ---------------------------------------

    std::vector<std::string> buildClaudeArguments(const LiveSession& session) const
    {
        auto arguments = std::vector<std::string> {"--include-partial-messages"};

        if (session.isResumed)
            arguments.insert(arguments.end(), {"--resume", session.sessionId});
        else
            arguments.insert(arguments.end(), {"--session-id", session.sessionId});

        if (!session.model.empty())
            arguments.insert(arguments.end(), {"--model", session.model});

        arguments.insert(arguments.end(),
                         options.claudeArguments.begin(),
                         options.claudeArguments.end());
        return arguments;
    }

    bool startClaude(LiveSession& session)
    {
        auto headless = claudecli::HeadlessOptions {};
        headless.launch = options.launch;
        headless.launch.workingDirectory = session.workingDirectory;
        headless.arguments = buildClaudeArguments(session);
        headless.answersPermissionPrompts = true;

        session.claude = std::make_unique<claudecli::HeadlessSession>(headless);
        auto weakSelf = weak_from_this();
        auto sessionId = session.sessionId;
        auto& claude = *session.claude;

        claude.onLine = [weakSelf, sessionId](std::string_view,
                                              const claudecli::Message& message)
        {
            if (auto self = weakSelf.lock())
                self->receiveClaudeMessage(sessionId, message);
        };
        claude.onPermissionRequestDeferred =
            [weakSelf, sessionId](
                const claudecli::CanUseToolRequest& request,
                std::function<void(const claudecli::PermissionDecision&)> answer)
        {
            if (auto self = weakSelf.lock())
                self->receivePermissionRequest(
                    sessionId, request, std::move(answer));
        };
        claude.onExit = [weakSelf, sessionId](int exitCode)
        {
            eacp::Threads::callAsync(
                [weakSelf, sessionId, exitCode]
                {
                    if (auto self = weakSelf.lock())
                        self->handleClaudeExit(sessionId, exitCode);
                });
        };

        return claude.start();
    }

    void dispatchToChat(const std::string& sessionId,
                        const std::vector<ahp::Action>& actions)
    {
        for (const auto& action: actions)
            host.dispatchServerAction(makeChatUri(sessionId), action);
    }

    void receiveClaudeMessage(const std::string& sessionId,
                              const claudecli::Message& message)
    {
        auto found = liveSessions.find(sessionId);

        if (found == liveSessions.end() || !found->second->turn)
            return;

        auto& turn = *found->second->turn;
        dispatchToChat(sessionId, turn.translateMessage(message));

        if (turn.hasEnded())
            endTurn(*found->second);
    }

    void endTurn(LiveSession& session)
    {
        for (const auto& [toolCallId, answer]: session.answers)
        {
            answer(claudecli::PermissionDecision {
                claudecli::PermissionDeny {deniedMessage, false}});
            removeInputNeeded(session.sessionId, toolCallId);
        }

        session.answers.clear();
        session.turn.reset();
    }

    std::optional<ahp::ToolCallState>
        findToolCallState(const std::string& sessionId,
                          const std::string& toolCallId)
    {
        auto chat = host.findChatState(makeChatUri(sessionId));

        if (!chat || !chat->activeTurn)
            return std::nullopt;

        for (const auto& part: chat->activeTurn->responseParts)
        {
            if (!part.holds<ahp::ToolCallResponsePart>())
                continue;

            const auto& toolCall = part.as<ahp::ToolCallResponsePart>().toolCall;

            if (ahp::getToolCallIdentity(toolCall).toolCallId == toolCallId)
                return toolCall;
        }

        return std::nullopt;
    }

    void receivePermissionRequest(
        const std::string& sessionId,
        const claudecli::CanUseToolRequest& request,
        std::function<void(const claudecli::PermissionDecision&)> answer)
    {
        auto found = liveSessions.find(sessionId);

        if (found == liveSessions.end() || !found->second->turn
            || !request.toolUseId)
        {
            answer(claudecli::PermissionDecision {
                claudecli::PermissionDeny {deniedMessage, false}});
            return;
        }

        auto& session = *found->second;
        auto actions = session.turn->translatePermissionRequest(request);

        if (actions.empty())
        {
            answer(claudecli::PermissionDecision {
                claudecli::PermissionDeny {deniedMessage, false}});
            return;
        }

        session.answers[*request.toolUseId] = std::move(answer);
        dispatchToChat(sessionId, actions);
        addInputNeeded(session, *request.toolUseId);
    }

    void addInputNeeded(const LiveSession& session, const std::string& toolCallId)
    {
        auto toolCall = findToolCallState(session.sessionId, toolCallId);

        if (!toolCall)
            return;

        auto entry = ahp::SessionToolConfirmationRequest {};
        entry.id = toolCallId;
        entry.chat = makeChatUri(session.sessionId);
        entry.turnId = session.turn->getTurnId();
        entry.toolCall = *toolCall;
        auto set = ahp::SessionInputNeededSetAction {};
        set.request.value = std::move(entry);
        host.dispatchServerAction(makeSessionUri(session.sessionId),
                                  ahp::makeAction(set));
    }

    void removeInputNeeded(const std::string& sessionId,
                           const std::string& toolCallId)
    {
        auto removed = ahp::SessionInputNeededRemovedAction {};
        removed.id = toolCallId;
        host.dispatchServerAction(makeSessionUri(sessionId),
                                  ahp::makeAction(removed));
    }

    void handleClaudeExit(const std::string& sessionId, int exitCode)
    {
        auto found = liveSessions.find(sessionId);

        if (found == liveSessions.end())
            return;

        auto& session = *found->second;

        if (session.turn && !session.turn->hasEnded())
        {
            auto error = ahp::ChatErrorAction {};
            error.turnId = session.turn->getTurnId();
            auto errorPart = ahp::ErrorResponsePart {};
            errorPart.error =
                makeErrorInfo("claudeExited",
                              "claude exited with code " + std::to_string(exitCode)
                                  + ": " + session.claude->getErrorOutput());
            error.part.value = errorPart;
            endTurn(session);
            host.dispatchServerAction(makeChatUri(sessionId),
                                      ahp::makeAction(error));
        }

        // A later turn resumes the session in a new claude.
        session.isResumed = true;
        session.claude.reset();
    }

    LiveSession& ensureLiveSession(const std::string& sessionId)
    {
        if (auto found = liveSessions.find(sessionId); found != liveSessions.end())
            return *found->second;

        auto session = std::make_unique<LiveSession>();
        session->sessionId = sessionId;
        session->isResumed = true;
        session->model = options.model;
        session->workingDirectory = options.defaultDirectory;

        if (auto path = findTranscript(options.configDirectory, sessionId))
        {
            if (auto overview = readTranscriptOverview(*path);
                overview && !overview->cwd.empty())
                session->workingDirectory = overview->cwd;
        }

        auto& reference = *session;
        liveSessions[sessionId] = std::move(session);
        return reference;
    }

    void failTurn(const std::string& sessionId,
                  const std::string& turnId,
                  std::string message)
    {
        auto error = ahp::ChatErrorAction {};
        error.turnId = turnId;
        auto errorPart = ahp::ErrorResponsePart {};
        errorPart.error = makeErrorInfo("claudeDidNotStart", std::move(message));
        error.part.value = errorPart;
        host.dispatchServerAction(makeChatUri(sessionId), ahp::makeAction(error));
    }

    void startTurn(const std::string& sessionId,
                   const ahp::ChatTurnStartedAction& started)
    {
        auto& session = ensureLiveSession(sessionId);

        if (!session.claude && !startClaude(session))
        {
            failTurn(sessionId, started.turnId, "claude could not be started");
            return;
        }

        if (started.message.model && started.message.model->id != session.model)
        {
            session.model = started.message.model->id;
            auto setModel = claudecli::SetModelRequest {};
            setModel.model = session.model;
            session.claude->request(claudecli::ControlRequest {setModel});
        }

        session.turn.emplace(started.turnId);
        session.claude->send(claudecli::makeTextUserMessage(started.message.text));
        nameSessionAfterFirstPrompt(sessionId, started.message.text);
    }

    void nameSessionAfterFirstPrompt(const std::string& sessionId,
                                     const std::string& prompt)
    {
        auto state = host.findSessionState(makeSessionUri(sessionId));

        if (!state || state->title != newSessionTitle)
            return;

        auto title = makeTitle(prompt);
        host.dispatchServerAction(
            makeSessionUri(sessionId),
            ahp::makeAction(ahp::SessionTitleChangedAction {title}));
        auto changes = ahp::SessionSummaryChanges {};
        changes.title = title;
        host.changeSessionSummary(makeSessionUri(sessionId), changes);
    }

    void answerToolCall(const std::string& sessionId,
                        const ahp::ChatToolCallConfirmedAction& confirmed)
    {
        auto found = liveSessions.find(sessionId);

        if (found == liveSessions.end())
            return;

        auto& session = *found->second;
        auto answer = session.answers.find(confirmed.toolCallId);

        if (answer == session.answers.end())
            return;

        answer->second(makePermissionDecision(confirmed));
        session.answers.erase(answer);

        if (session.turn)
            session.turn->noteToolCallAnswered(confirmed.toolCallId,
                                               confirmed.approved);

        removeInputNeeded(sessionId, confirmed.toolCallId);
    }

    void cancelTurn(const std::string& sessionId)
    {
        auto found = liveSessions.find(sessionId);

        if (found == liveSessions.end() || !found->second->turn)
            return;

        auto& session = *found->second;
        session.turn->noteTurnCancelled();

        for (const auto& [toolCallId, answer]: session.answers)
        {
            answer(claudecli::PermissionDecision {
                claudecli::PermissionDeny {deniedMessage, true}});
            removeInputNeeded(sessionId, toolCallId);
        }

        session.answers.clear();

        if (session.claude)
            session.claude->interrupt();
    }

    // ---- sessions in terminals ------------------------------------------

    void startWatching(const std::string& sessionId,
                       const std::string& transcriptPath,
                       const RunningSession& running,
                       TranscriptFollower follower)
    {
        auto watched = std::make_unique<WatchedSession>();
        watched->sessionId = sessionId;
        watched->transcriptPath = transcriptPath;
        watched->readOffset = eacp::File {eacp::FilePath {transcriptPath}}.size();
        watched->follower = std::move(follower);
        watched->status = running.status;
        watched->waitingFor = running.waitingFor;
        watchedSessions[sessionId] = std::move(watched);

        if (!watchTimer)
        {
            auto weakSelf = weak_from_this();
            watchTimer = std::make_unique<eacp::Threads::Timer>(
                [weakSelf]
                {
                    if (auto self = weakSelf.lock())
                        self->pollWatchedSessions();
                },
                options.watchInterval);
        }
    }

    std::vector<std::string> readAppendedLines(WatchedSession& watched)
    {
        auto file = eacp::File {eacp::FilePath {watched.transcriptPath}};
        auto size = file.size();
        auto lines = std::vector<std::string> {};

        while (watched.readOffset < size)
        {
            auto length =
                std::min<std::uint64_t>(size - watched.readOffset, watchReadBytes);
            auto bytes = std::vector<std::uint8_t>(static_cast<std::size_t>(length));
            auto readCount =
                file.read(watched.readOffset,
                          eacp::Span<std::uint8_t> {bytes.data(), bytes.size()});

            if (readCount <= 0)
                break;

            watched.readOffset += static_cast<std::uint64_t>(readCount);
            watched.partialLine.append(reinterpret_cast<const char*>(bytes.data()),
                                       static_cast<std::size_t>(readCount));

            for (auto newline = watched.partialLine.find('\n');
                 newline != std::string::npos;
                 newline = watched.partialLine.find('\n'))
            {
                lines.push_back(watched.partialLine.substr(0, newline));
                watched.partialLine.erase(0, newline + 1);
            }
        }

        return lines;
    }

    void pollWatchedSessions()
    {
        auto running = listRunningSessions(options.configDirectory);

        for (auto& [sessionId, watched]: watchedSessions)
        {
            if (!watched->isRunning)
                continue;

            for (const auto& line: readAppendedLines(*watched))
            {
                if (auto record = readTranscriptRecord(line))
                    dispatchToChat(sessionId,
                                   watched->follower.followRecord(*record));
            }

            followTerminalStatus(*watched, findRunningSession(running, sessionId));
        }
    }

    void followTerminalStatus(WatchedSession& watched,
                              const std::optional<RunningSession>& running)
    {
        auto status = running ? running->status : std::string {"exited"};
        auto waitingFor = running ? running->waitingFor : std::string {};

        if (status == watched.status && waitingFor == watched.waitingFor)
            return;

        watched.status = status;
        watched.waitingFor = waitingFor;
        watched.isRunning = running.has_value();

        if (waitingFor == "permission prompt")
            dispatchToChat(
                watched.sessionId,
                watched.follower.markNewestToolCallWaitingForPermission());

        if (status == "idle" || !running)
            dispatchToChat(watched.sessionId, watched.follower.endActiveTurn());

        auto changes = ahp::SessionSummaryChanges {};
        auto lastPrompt = std::string {};
        changes.metadata = makeSessionMetadata(
            watched.sessionId, running, describeWhereRunning(running), lastPrompt);
        host.changeSessionSummary(makeSessionUri(watched.sessionId), changes);
    }

    // ---- loading --------------------------------------------------------

    static bool isUsableWorkingDirectory(const ahp::CreateSessionParams& params)
    {
        if (!params.workingDirectories || params.workingDirectories->empty())
            return true;

        auto path = readFilePathFromUri(params.workingDirectories->front());
        return path && eacp::Files::isDirectory(eacp::FilePath {*path});
    }

    std::optional<ahp::RpcError>
        findCreationProblem(const ahp::CreateSessionParams& params,
                            const std::string& sessionId) const
    {
        if (!isUuid(sessionId))
            return makeRpcError(
                ahp::ErrorCodes::invalidParams,
                "The session id must be a UUID: claude uses it as its own session id");

        if (params.provider && *params.provider != claudeProvider)
            return makeRpcError(ahp::ErrorCodes::providerNotFound,
                                "This host only has "
                                    + std::string {claudeProvider});

        if (findTranscript(options.configDirectory, sessionId))
            return makeRpcError(ahp::ErrorCodes::sessionAlreadyExists,
                                "claude already has a session " + sessionId);

        if (!isUsableWorkingDirectory(params))
            return makeRpcError(
                ahp::ErrorCodes::invalidParams,
                "The working directory must be a file: URI of a directory");

        return std::nullopt;
    }

    ahp::HeldSession makeHeldSession(const ahp::SessionSummary& summary,
                                     bool isReadOnly)
    {
        auto sessionId = readSessionIdFromUri(summary.resource);
        auto held = ahp::HeldSession {};
        held.summary = summary;
        held.state.provider = claudeProvider;
        held.state.title = summary.title;
        held.state.status = summary.status;
        held.state.project = summary.project;
        held.state.workingDirectories = summary.workingDirectories;
        held.state.lifecycle = ahp::SessionLifecycle::ready;
        held.state.defaultChat = makeChatUri(sessionId);
        held.state.metadata = summary.metadata;

        auto chat = ahp::ChatState {};
        chat.resource = makeChatUri(sessionId);
        chat.title = summary.title;
        chat.modifiedAt = summary.modifiedAt;
        chat.interactivity =
            std::string {isReadOnly ? ahp::ChatInteractivity::readOnly
                                    : ahp::ChatInteractivity::full};
        held.chats.push_back(chat);
        held.state.chats.push_back(ahp::makeChatSummary(chat));
        return held;
    }

    static void applyTerminalStatus(ahp::ChatState& chat,
                                    TranscriptFollower& follower,
                                    const RunningSession& running)
    {
        auto actions = std::vector<ahp::Action> {};

        if (running.waitingFor == "permission prompt")
            actions = follower.markNewestToolCallWaitingForPermission();
        else if (running.status == "idle")
            actions = follower.endActiveTurn();

        for (const auto& action: actions)
            ahp::applyChatAction(chat, action);
    }

    std::optional<ahp::HeldSession>
        loadTranscriptSession(const std::string& sessionId)
    {
        auto path = findTranscript(options.configDirectory, sessionId);

        if (!path)
            return std::nullopt;

        auto overview = readTranscriptOverview(*path);

        if (!overview)
            return std::nullopt;

        auto running = findRunningSession(
            listRunningSessions(options.configDirectory), sessionId);
        auto isReadOnly = running.has_value();
        auto held = makeHeldSession(makeListedSessionSummary(*overview, running),
                                    isReadOnly);

        auto transcript = claudecli::readTranscript(*path);
        auto follower = TranscriptFollower {};
        auto chat = buildChatStateFromTranscript(
            transcript.records, held.chats[0], follower, isReadOnly);

        if (running)
            applyTerminalStatus(chat, follower, *running);

        chat.status = ahp::computeChatStatus(chat);
        held.chats[0] = chat;
        held.state.chats[0] = ahp::makeChatSummary(chat);

        if (running)
            startWatching(sessionId, *path, *running, std::move(follower));

        return held;
    }
};

ClaudeBackend::ClaudeBackend(ahp::AgentHost& host, ClaudeBackendOptions options)
    : native(std::make_shared<Native>(host, std::move(options)))
{
}

ClaudeBackend::~ClaudeBackend() = default;

std::vector<ahp::AgentInfo> ClaudeBackend::getAgents()
{
    auto agent = ahp::AgentInfo {};
    agent.provider = claudeProvider;
    agent.displayName = "Claude Code";
    agent.description =
        "Claude Code sessions on this machine, driven through the claude CLI";

    for (auto [id, name]: {std::pair {"haiku", "Claude Haiku"},
                           std::pair {"sonnet", "Claude Sonnet"},
                           std::pair {"opus", "Claude Opus"}})
    {
        auto model = ahp::SessionModelInfo {};
        model.id = id;
        model.provider = claudeProvider;
        model.name = name;
        model.vendor = std::string {"Anthropic"};
        agent.models.push_back(model);
    }

    return {agent};
}

std::vector<ahp::SessionSummary> ClaudeBackend::listSessions()
{
    auto running = listRunningSessions(native->options.configDirectory);
    auto summaries = std::vector<ahp::SessionSummary> {};
    auto listedIds = std::set<std::string> {};

    for (const auto& path: findAllTranscripts(native->options.configDirectory))
    {
        auto overview = readTranscriptOverview(path);

        if (!overview || !listedIds.insert(overview->sessionId).second)
            continue;

        summaries.push_back(makeListedSessionSummary(
            *overview, findRunningSession(running, overview->sessionId)));
    }

    for (const auto& session: running)
    {
        if (!listedIds.contains(session.sessionId))
            summaries.push_back(makeRunningSessionSummary(session));
    }

    return summaries;
}

std::variant<ahp::HeldSession, ahp::RpcError>
    ClaudeBackend::createSession(const ahp::CreateSessionParams& params)
{
    auto sessionId = readSessionIdFromUri(params.channel);

    if (auto problem = native->findCreationProblem(params, sessionId))
        return *problem;

    auto workingDirectory = native->options.defaultDirectory;

    if (params.workingDirectories && !params.workingDirectories->empty())
        workingDirectory = *readFilePathFromUri(params.workingDirectories->front());

    auto now = ahp::getCurrentTimestamp();
    auto summary = ahp::SessionSummary {};
    summary.resource = makeSessionUri(sessionId);
    summary.provider = claudeProvider;
    summary.title = newSessionTitle;
    summary.createdAt = now;
    summary.modifiedAt = now;
    summary.defaultChat = makeChatUri(sessionId);
    setProject(summary, workingDirectory);
    summary.metadata = makeSessionMetadata(sessionId, std::nullopt, "host", {});

    auto held = native->makeHeldSession(summary, false);
    held.state.lifecycle = ahp::SessionLifecycle::creating;

    auto session = std::make_unique<LiveSession>();
    session->sessionId = sessionId;
    session->workingDirectory = workingDirectory;
    session->model = native->options.model;
    native->liveSessions[sessionId] = std::move(session);
    return held;
}

void ClaudeBackend::startSession(const ahp::Uri& session)
{
    auto sessionId = readSessionIdFromUri(session);
    auto found = native->liveSessions.find(sessionId);

    if (found == native->liveSessions.end())
        return;

    if (!native->startClaude(*found->second))
    {
        auto failed = ahp::SessionCreationFailedAction {};
        failed.error = makeErrorInfo("claudeDidNotStart",
                                     "claude could not be started from "
                                         + native->options.launch.executable);
        native->host.dispatchServerAction(session, ahp::makeAction(failed));
        return;
    }

    native->host.dispatchServerAction(session,
                                      ahp::makeAction(ahp::SessionReadyAction {}));
}

std::optional<ahp::HeldSession> ClaudeBackend::loadChannel(const ahp::Uri& channel)
{
    if (!ahp::isSessionUri(channel) && !ahp::isChatUri(channel))
        return std::nullopt;

    return native->loadTranscriptSession(readSessionIdFromUri(channel));
}

std::optional<std::string>
    ClaudeBackend::validateClientAction(const ahp::Uri& channel,
                                        const ahp::Action& action)
{
    auto sessionId = readSessionIdFromUri(channel);

    if (!isTurnAction(action))
        return std::nullopt;

    if (auto watched = native->watchedSessions.find(sessionId);
        watched != native->watchedSessions.end() && watched->second->isRunning)
        return std::string {readOnlyReason};

    auto live = native->liveSessions.find(sessionId);
    auto hasTurn =
        live != native->liveSessions.end() && live->second->turn.has_value();

    if (action.holds<ahp::ChatTurnStartedAction>() && hasTurn)
        return std::string {"A turn is already running in this session"};

    return std::nullopt;
}

void ClaudeBackend::handleClientAction(const ahp::Uri& channel,
                                       const ahp::Action& action)
{
    auto sessionId = readSessionIdFromUri(channel);

    if (action.holds<ahp::ChatTurnStartedAction>())
    {
        native->watchedSessions.erase(sessionId);
        native->startTurn(sessionId, action.as<ahp::ChatTurnStartedAction>());
    }
    else if (action.holds<ahp::ChatToolCallConfirmedAction>())
    {
        native->answerToolCall(sessionId,
                               action.as<ahp::ChatToolCallConfirmedAction>());
    }
    else if (action.holds<ahp::ChatTurnCancelledAction>())
    {
        native->cancelTurn(sessionId);
    }
    else if (action.holds<ahp::SessionTitleChangedAction>())
    {
        auto changes = ahp::SessionSummaryChanges {};
        changes.title = action.as<ahp::SessionTitleChangedAction>().title;
        native->host.changeSessionSummary(channel, changes);
    }
}

void ClaudeBackend::disposeSession(const ahp::Uri& session)
{
    auto sessionId = readSessionIdFromUri(session);
    native->watchedSessions.erase(sessionId);

    if (auto found = native->liveSessions.find(sessionId);
        found != native->liveSessions.end())
    {
        if (found->second->claude)
            found->second->claude->closeInput();

        native->liveSessions.erase(found);
    }
}
} // namespace claudehost
