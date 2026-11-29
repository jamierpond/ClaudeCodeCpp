#include "Host.h"
#include "ProtocolVersions.h"
#include "Reducers.h"
#include "Timestamps.h"

#include <algorithm>
#include <charconv>
#include <deque>
#include <map>
#include <set>

namespace ahp
{
namespace
{
using CommandOutcome = std::variant<Miro::JSON, RpcError>;

constexpr auto clientDispatchableActionTypes =
    std::array<std::string_view, 7> {"chat/turnStarted",
                                     "chat/turnCancelled",
                                     "chat/toolCallConfirmed",
                                     "chat/toolCallResultConfirmed",
                                     "chat/isReadChanged",
                                     "session/titleChanged",
                                     "session/isReadChanged"};

bool isClientDispatchable(std::string_view type)
{
    return std::find(clientDispatchableActionTypes.begin(),
                     clientDispatchableActionTypes.end(),
                     type)
           != clientDispatchableActionTypes.end();
}

RpcError makeRpcError(int code, std::string message)
{
    auto error = RpcError {};
    error.code = code;
    error.message = std::move(message);
    return error;
}

Miro::JSON makeEmptyObject()
{
    return Miro::JSON {Miro::Json::Object {}};
}

std::size_t parseListCursor(const Miro::Omittable<std::string>& cursor)
{
    auto offset = std::size_t {0};

    if (cursor)
        std::from_chars(cursor->data(), cursor->data() + cursor->size(), offset);

    return offset;
}

void sortNewestFirst(std::vector<SessionSummary>& summaries)
{
    std::stable_sort(summaries.begin(),
                     summaries.end(),
                     [](const SessionSummary& first, const SessionSummary& second)
                     {
                         auto firstTime =
                             parseTimestamp(first.modifiedAt).value_or(0);
                         auto secondTime =
                             parseTimestamp(second.modifiedAt).value_or(0);
                         return firstTime > secondTime;
                     });
}

void addChangedChatFields(ChatSummaryChanges& changes,
                          const ChatSummary& before,
                          const ChatSummary& after)
{
    if (before.title != after.title)
        changes.title = after.title;

    if (before.status != after.status)
        changes.status = after.status;

    if (before.activity != after.activity && after.activity)
        changes.activity = after.activity;

    if (before.modifiedAt != after.modifiedAt)
        changes.modifiedAt = after.modifiedAt;
}

bool hasAnyChatChange(const ChatSummaryChanges& changes)
{
    return changes.title || changes.status || changes.activity || changes.modifiedAt;
}

bool hasAnySummaryChange(const SessionSummaryChanges& changes)
{
    return changes.title || changes.status || changes.activity || changes.modifiedAt
           || changes.metadata;
}
} // namespace

struct Connection
{
    ConnectionCallbacks callbacks;
    std::optional<std::string> clientId;
    bool isInitialized = false;
    std::set<Uri> subscriptions;
};

struct AgentHost::Native
{
    explicit Native(HostOptions optionsToUse)
        : options(std::move(optionsToUse))
    {
    }

    HostOptions options;
    std::optional<std::reference_wrapper<AgentBackend>> backend;
    RootState root;
    std::map<Uri, HeldSession> sessions;
    std::map<Uri, Uri> chatOwners;
    std::deque<ActionEnvelope> actionLog;
    std::int64_t serverSeq = 0;
    std::map<ConnectionId, Connection> connections;
    ConnectionId nextConnectionId = 1;

    AgentBackend& getBackend() { return backend->get(); }

    // ---- channels -------------------------------------------------------

    std::optional<std::reference_wrapper<HeldSession>> findSession(const Uri& uri)
    {
        auto found = sessions.find(uri);

        if (found == sessions.end())
            return std::nullopt;

        return std::ref(found->second);
    }

    std::optional<std::reference_wrapper<ChatState>> findChat(const Uri& uri)
    {
        auto owner = chatOwners.find(uri);

        if (owner == chatOwners.end())
            return std::nullopt;

        for (auto& chat: sessions.at(owner->second).chats)
        {
            if (chat.resource == uri)
                return std::ref(chat);
        }

        return std::nullopt;
    }

    bool isHeld(const Uri& uri)
    {
        return uri == ChannelUris::root || sessions.contains(uri)
               || chatOwners.contains(uri);
    }

    void holdSession(HeldSession session)
    {
        auto uri = session.summary.resource;

        for (const auto& chat: session.chats)
            chatOwners[chat.resource] = uri;

        sessions[uri] = std::move(session);
        updateActiveSessionCount();
    }

    void releaseSession(const Uri& uri)
    {
        auto found = sessions.find(uri);

        if (found == sessions.end())
            return;

        for (const auto& chat: found->second.chats)
        {
            chatOwners.erase(chat.resource);

            for (auto& [id, connection]: connections)
                connection.subscriptions.erase(chat.resource);
        }

        for (auto& [id, connection]: connections)
            connection.subscriptions.erase(uri);

        sessions.erase(found);
        updateActiveSessionCount();
    }

    void updateActiveSessionCount()
    {
        auto count = static_cast<std::int64_t>(sessions.size());

        if (root.activeSessions && *root.activeSessions == count)
            return;

        auto action = RootActiveSessionsChangedAction {};
        action.activeSessions = count;
        dispatch(Uri {ChannelUris::root}, makeAction(action), {});
    }

    bool ensureChannel(const Uri& uri)
    {
        if (isHeld(uri))
            return true;

        if (!backend)
            return false;

        auto loaded = getBackend().loadChannel(uri);

        if (!loaded)
            return false;

        holdSession(std::move(*loaded));
        return isHeld(uri);
    }

    std::optional<Snapshot> makeSnapshot(const Uri& uri)
    {
        auto snapshot = Snapshot {};
        snapshot.resource = uri;
        snapshot.fromSeq = serverSeq;

        if (uri == ChannelUris::root)
        {
            snapshot.state = Miro::toJSON(root);
            return snapshot;
        }

        if (auto session = findSession(uri))
        {
            snapshot.state = Miro::toJSON(session->get().state);
            return snapshot;
        }

        if (auto chat = findChat(uri))
        {
            snapshot.state = Miro::toJSON(chat->get());
            return snapshot;
        }

        return std::nullopt;
    }

    // ---- actions --------------------------------------------------------

    void sendToSubscribers(const Uri& channel, const std::string& text)
    {
        for (auto& [id, connection]: connections)
        {
            if (connection.subscriptions.contains(channel))
                connection.callbacks.send(text);
        }
    }

    void appendEnvelope(ActionEnvelope envelope)
    {
        auto text = formatNotification(Methods::action, Miro::toJSON(envelope));
        auto channel = envelope.channel;
        actionLog.push_back(std::move(envelope));

        while (actionLog.size() > options.replayCapacity)
            actionLog.pop_front();

        sendToSubscribers(channel, text);
    }

    void applyToState(const Uri& channel, const Action& action)
    {
        if (channel == ChannelUris::root && isRootAction(action))
        {
            applyRootAction(root, action);
            return;
        }

        if (auto session = findSession(channel); session && isSessionAction(action))
        {
            applySessionAction(session->get().state, action);
            return;
        }

        if (auto chat = findChat(channel); chat && isChatAction(action))
            applyChatAction(chat->get(), action);
    }

    void dispatch(const Uri& channel,
                  const Action& action,
                  const Miro::Omittable<ActionOrigin>& origin)
    {
        if (!isHeld(channel))
            return;

        applyToState(channel, action);

        auto envelope = ActionEnvelope {};
        envelope.channel = channel;
        envelope.action = Miro::toJSON(action);
        envelope.serverSeq = ++serverSeq;
        envelope.origin = origin;
        appendEnvelope(std::move(envelope));

        if (isChatAction(action))
            synchroniseChatSummary(channel);
    }

    void rejectAction(const Uri& channel,
                      const Miro::JSON& action,
                      const ActionOrigin& origin,
                      std::string reason)
    {
        auto envelope = ActionEnvelope {};
        envelope.channel = channel;
        envelope.action = action;
        envelope.serverSeq = ++serverSeq;
        envelope.origin = origin;
        envelope.rejectionReason = std::move(reason);
        appendEnvelope(std::move(envelope));
    }

    // Keeps the session's chat catalogue and the root summary in step with a
    // chat's own summary fields, as the session channel specification asks.
    void synchroniseChatSummary(const Uri& chatUri)
    {
        auto chat = findChat(chatUri);

        if (!chat)
            return;

        auto sessionUri = chatOwners.at(chatUri);
        auto& session = sessions.at(sessionUri);
        auto after = makeChatSummary(chat->get());
        auto changes = ChatSummaryChanges {};

        for (const auto& before: session.state.chats)
        {
            if (before.resource == chatUri)
                addChangedChatFields(changes, before, after);
        }

        if (!hasAnyChatChange(changes))
            return;

        auto update = SessionChatUpdatedAction {};
        update.chat = chatUri;
        update.changes = changes;
        dispatch(sessionUri, makeAction(update), {});

        auto isDefaultChat =
            session.state.defaultChat && *session.state.defaultChat == chatUri;

        if (!isDefaultChat)
            return;

        auto summaryChanges = SessionSummaryChanges {};
        auto status = (session.summary.status & ~SessionStatus::activityMask)
                      | (after.status & SessionStatus::activityMask);

        if (status != session.summary.status)
            summaryChanges.status = status;

        if (after.modifiedAt != session.summary.modifiedAt)
            summaryChanges.modifiedAt = after.modifiedAt;

        changeSummary(sessionUri, summaryChanges);
    }

    void changeSummary(const Uri& sessionUri, const SessionSummaryChanges& changes)
    {
        auto session = findSession(sessionUri);

        if (!session || !hasAnySummaryChange(changes))
            return;

        auto& summary = session->get().summary;

        if (changes.title)
            summary.title = *changes.title;

        if (changes.status)
            summary.status = *changes.status;

        if (changes.activity)
            summary.activity = changes.activity;

        if (changes.modifiedAt)
            summary.modifiedAt = *changes.modifiedAt;

        if (changes.metadata)
            summary.metadata = changes.metadata;

        auto params = SessionSummaryChangedParams {};
        params.session = sessionUri;
        params.changes = changes;
        sendToSubscribers(
            Uri {ChannelUris::root},
            formatNotificationOf(Methods::sessionSummaryChanged, params));
    }

    // ---- commands -------------------------------------------------------

    std::vector<Snapshot> subscribeAll(Connection& connection,
                                       const std::vector<Uri>& uris,
                                       std::vector<Uri>& missing)
    {
        auto snapshots = std::vector<Snapshot> {};

        for (const auto& uri: uris)
        {
            if (!ensureChannel(uri))
            {
                missing.push_back(uri);
                continue;
            }

            connection.subscriptions.insert(uri);
            snapshots.push_back(*makeSnapshot(uri));
        }

        return snapshots;
    }

    CommandOutcome initialize(Connection& connection, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<InitializeParams>(rawParams);

        if (!params)
            return makeRpcError(ErrorCodes::invalidParams,
                                "initialize params do not parse");

        auto version = negotiateProtocolVersion(params->protocolVersions);

        if (!version)
        {
            auto error = makeRpcError(ErrorCodes::unsupportedProtocolVersion,
                                      "No offered protocol version is supported");
            auto data = Miro::Json::Object {};
            data["supportedVersions"] = Miro::toJSON(getSupportedProtocolVersions());
            error.data = Miro::JSON {std::move(data)};
            return error;
        }

        connection.clientId = params->clientId;
        connection.isInitialized = true;

        auto result = InitializeResult {};
        result.protocolVersion = *version;
        result.serverInfo = options.serverInfo;
        auto missing = std::vector<Uri> {};

        if (params->initialSubscriptions)
            result.snapshots =
                subscribeAll(connection, *params->initialSubscriptions, missing);

        result.serverSeq = serverSeq;

        if (options.pathStyle)
        {
            auto environment = HostEnvironment {};
            environment.pathStyle = *options.pathStyle;
            result.environment = environment;
        }

        if (options.defaultDirectory)
            result.defaultDirectory = *options.defaultDirectory;

        return Miro::toJSON(result);
    }

    bool canReplayFrom(std::int64_t lastSeenServerSeq) const
    {
        if (lastSeenServerSeq > serverSeq || lastSeenServerSeq < 0)
            return false;

        if (lastSeenServerSeq == serverSeq)
            return true;

        return !actionLog.empty()
               && actionLog.front().serverSeq <= lastSeenServerSeq + 1;
    }

    CommandOutcome reconnect(Connection& connection, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<ReconnectParams>(rawParams);

        if (!params)
            return makeRpcError(ErrorCodes::invalidParams,
                                "reconnect params do not parse");

        connection.clientId = params->clientId;
        connection.isInitialized = true;

        auto missing = std::vector<Uri> {};
        auto snapshots = subscribeAll(connection, params->subscriptions, missing);
        auto result = ReconnectResult {};

        if (!canReplayFrom(params->lastSeenServerSeq))
        {
            result.type = "snapshot";
            result.snapshots = std::move(snapshots);
            return Miro::toJSON(result);
        }

        auto actions = std::vector<ActionEnvelope> {};

        for (const auto& envelope: actionLog)
        {
            auto isWanted = envelope.serverSeq > params->lastSeenServerSeq
                            && connection.subscriptions.contains(envelope.channel);

            if (isWanted)
                actions.push_back(envelope);
        }

        result.type = "replay";
        result.actions = std::move(actions);
        result.missing = std::move(missing);
        return Miro::toJSON(result);
    }

    CommandOutcome subscribe(Connection& connection, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<SubscribeParams>(rawParams);

        if (!params)
            return makeRpcError(ErrorCodes::invalidParams,
                                "subscribe params do not parse");

        if (!ensureChannel(params->channel))
        {
            auto code = ErrorCodes::notFound;

            if (isSessionUri(params->channel))
                code = ErrorCodes::sessionNotFound;

            return makeRpcError(code, "No channel " + params->channel);
        }

        connection.subscriptions.insert(params->channel);
        auto result = SubscribeResult {};
        result.snapshot = *makeSnapshot(params->channel);
        return Miro::toJSON(result);
    }

    CommandOutcome createSession(Connection&, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<CreateSessionParams>(rawParams);

        if (!params || !isSessionUri(params->channel))
            return makeRpcError(ErrorCodes::invalidParams,
                                "createSession needs an ahp-session: channel");

        if (isHeld(params->channel))
            return makeRpcError(ErrorCodes::sessionAlreadyExists,
                                "Session " + params->channel + " already exists");

        auto created = getBackend().createSession(*params);

        if (std::holds_alternative<RpcError>(created))
            return std::get<RpcError>(created);

        auto session = std::get<HeldSession>(std::move(created));
        auto summary = session.summary;
        holdSession(std::move(session));

        auto added = SessionAddedParams {};
        added.summary = summary;
        sendToSubscribers(Uri {ChannelUris::root},
                          formatNotificationOf(Methods::sessionAdded, added));
        return Miro::JSON {};
    }

    CommandOutcome disposeSession(Connection&, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<ChannelParams>(rawParams);

        if (!params || !ensureChannel(params->channel)
            || !sessions.contains(params->channel))
            return makeRpcError(ErrorCodes::sessionNotFound, "No such session");

        getBackend().disposeSession(params->channel);
        releaseSession(params->channel);

        auto removed = SessionRemovedParams {};
        removed.session = params->channel;
        sendToSubscribers(Uri {ChannelUris::root},
                          formatNotificationOf(Methods::sessionRemoved, removed));
        return Miro::JSON {};
    }

    CommandOutcome listSessions(Connection&, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<ListSessionsParams>(rawParams).value_or(
            ListSessionsParams {});
        auto summaries = std::vector<SessionSummary> {};

        for (const auto& [uri, session]: sessions)
            summaries.push_back(session.summary);

        if (backend)
        {
            for (auto& summary: getBackend().listSessions())
            {
                if (!sessions.contains(summary.resource))
                    summaries.push_back(std::move(summary));
            }
        }

        sortNewestFirst(summaries);

        auto offset = std::min(parseListCursor(params.cursor), summaries.size());
        auto end = summaries.size();

        if (params.limit && *params.limit > 0)
            end = std::min(end, offset + static_cast<std::size_t>(*params.limit));

        auto result = ListSessionsResult {};
        result.items.assign(summaries.begin() + static_cast<std::ptrdiff_t>(offset),
                            summaries.begin() + static_cast<std::ptrdiff_t>(end));

        if (end < summaries.size())
            result.nextCursor = std::to_string(end);

        return Miro::toJSON(result);
    }

    CommandOutcome fetchTurns(Connection&, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<ChannelParams>(rawParams);

        if (!params || !ensureChannel(params->channel) || !findChat(params->channel))
            return makeRpcError(ErrorCodes::notFound, "No such chat");

        return makeEmptyObject();
    }

    using RequestHandler = CommandOutcome (Native::*)(Connection&,
                                                      const Miro::JSON&);

    // Requests a connection may send before it has initialized.
    static const std::map<std::string_view, RequestHandler>& getHandshakeHandlers()
    {
        static const auto handlers = std::map<std::string_view, RequestHandler> {
            {Methods::initialize, &Native::initialize},
            {Methods::reconnect, &Native::reconnect},
            {Methods::ping, &Native::ping}};
        return handlers;
    }

    static const std::map<std::string_view, RequestHandler>& getSessionHandlers()
    {
        static const auto handlers = std::map<std::string_view, RequestHandler> {
            {Methods::subscribe, &Native::subscribe},
            {Methods::createSession, &Native::createSession},
            {Methods::disposeSession, &Native::disposeSession},
            {Methods::listSessions, &Native::listSessions},
            {Methods::fetchTurns, &Native::fetchTurns}};
        return handlers;
    }

    CommandOutcome ping(Connection&, const Miro::JSON&) { return Miro::JSON {}; }

    CommandOutcome runRequest(Connection& connection,
                              std::string_view method,
                              const Miro::JSON& params)
    {
        const auto& handshake = getHandshakeHandlers();

        if (auto found = handshake.find(method); found != handshake.end())
            return (this->*found->second)(connection, params);

        if (!connection.isInitialized)
            return makeRpcError(ErrorCodes::invalidRequest, "initialize first");

        const auto& handlers = getSessionHandlers();

        if (auto found = handlers.find(method); found != handlers.end())
            return (this->*found->second)(connection, params);

        return makeRpcError(ErrorCodes::methodNotFound,
                            "This host does not implement " + std::string {method});
    }

    // ---- client actions -------------------------------------------------

    bool hasActiveTurn(const Uri& channel)
    {
        auto chat = findChat(channel);
        return chat && chat->get().activeTurn.has_value();
    }

    // What the chat channel specification's validation table rejects.
    std::optional<std::string> findChatRuleBreach(const Uri& channel,
                                                  const Action& action)
    {
        if (action.holds<ChatTurnCancelledAction>() && !hasActiveTurn(channel))
            return std::string {"There is no active turn to cancel"};

        auto isConfirmation = action.holds<ChatToolCallConfirmedAction>();

        if (isConfirmation
            && !isToolCallPendingConfirmation(
                channel, action.as<ChatToolCallConfirmedAction>()))
            return std::string {"That tool call is not waiting for confirmation"};

        return std::nullopt;
    }

    std::optional<std::string> findRejection(const Uri& channel,
                                             const std::string& type,
                                             const std::optional<Action>& action)
    {
        if (!isClientDispatchable(type) || !action)
            return "This host does not accept " + type + " from clients";

        auto isChatChannel = isChatUri(channel) && isChatAction(*action);
        auto isSessionChannel = isSessionUri(channel) && isSessionAction(*action);

        if (!isChatChannel && !isSessionChannel)
            return type + " does not belong on " + channel;

        if (auto breach = findChatRuleBreach(channel, *action))
            return breach;

        return getBackend().validateClientAction(channel, *action);
    }

    bool isToolCallPendingConfirmation(const Uri& channel,
                                       const ChatToolCallConfirmedAction& action)
    {
        auto chat = findChat(channel);

        if (!chat || !chat->get().activeTurn
            || chat->get().activeTurn->id != action.turnId)
            return false;

        for (const auto& part: chat->get().activeTurn->responseParts)
        {
            if (!part.holds<ToolCallResponsePart>())
                continue;

            const auto& toolCall = part.as<ToolCallResponsePart>().toolCall;

            if (getToolCallIdentity(toolCall).toolCallId == action.toolCallId)
                return toolCall.holds<ToolCallPendingConfirmationState>();
        }

        return false;
    }

    void completeClientAction(Action& action)
    {
        if (!action.holds<ChatTurnStartedAction>())
            return;

        auto& started = action.as<ChatTurnStartedAction>();

        if (started.startedAt.empty())
            started.startedAt = getCurrentTimestamp();
    }

    void receiveDispatchedAction(Connection& connection, const Miro::JSON& rawParams)
    {
        auto params = readJsonAs<DispatchActionParams>(rawParams);

        if (!params || !connection.isInitialized || !isHeld(params->channel))
            return;

        auto origin = ActionOrigin {};
        origin.clientId = connection.clientId.value_or(std::string {});
        origin.clientSeq = params->clientSeq;

        auto type = readActionTypeName(params->action);
        auto action = std::optional<Action> {};

        if (isModelledActionType(type))
            action = readJsonAs<Action>(params->action);

        if (auto rejection = findRejection(params->channel, type, action))
        {
            rejectAction(params->channel, params->action, origin, *rejection);
            return;
        }

        completeClientAction(*action);
        dispatch(params->channel, *action, origin);
        getBackend().handleClientAction(params->channel, *action);
    }

    void receiveNotification(Connection& connection,
                             std::string_view method,
                             const Miro::JSON& params)
    {
        if (method == Methods::dispatchAction)
        {
            receiveDispatchedAction(connection, params);
            return;
        }

        if (method == Methods::unsubscribe)
        {
            if (auto channel = readJsonAs<ChannelParams>(params))
                connection.subscriptions.erase(channel->channel);
        }
    }

    void receive(ConnectionId id, std::string_view text)
    {
        auto found = connections.find(id);

        if (found == connections.end())
            return;

        auto message = parseIncomingMessage(text);

        if (message.kind == IncomingMessageKind::invalid)
        {
            found->second.callbacks.send(
                formatError(Miro::JSON {},
                            makeRpcError(ErrorCodes::parseError, message.problem)));
            return;
        }

        if (message.kind == IncomingMessageKind::notification)
        {
            receiveNotification(found->second, message.method, message.params);
            return;
        }

        if (message.kind != IncomingMessageKind::request)
            return;

        auto outcome = runRequest(found->second, message.method, message.params);
        sendOutcome(id, message, outcome);
    }

    void sendOutcome(ConnectionId id,
                     const IncomingMessage& message,
                     const CommandOutcome& outcome)
    {
        auto found = connections.find(id);

        if (found == connections.end())
            return;

        auto& connection = found->second;

        if (std::holds_alternative<RpcError>(outcome))
        {
            const auto& error = std::get<RpcError>(outcome);
            connection.callbacks.send(formatError(message.id, error));

            if (error.code == ErrorCodes::unsupportedProtocolVersion)
                connection.callbacks.close();

            return;
        }

        connection.callbacks.send(
            formatResult(message.id, std::get<Miro::JSON>(outcome)));

        if (message.method == Methods::createSession)
            startCreatedSession(message.params);
    }

    void startCreatedSession(const Miro::JSON& rawParams)
    {
        if (auto params = readJsonAs<ChannelParams>(rawParams))
            getBackend().startSession(params->channel);
    }
};

AgentHost::AgentHost(HostOptions options)
    : native(std::make_unique<Native>(std::move(options)))
{
    native->root.activeSessions = 0;
}

AgentHost::~AgentHost() = default;

void AgentHost::setBackend(AgentBackend& backend)
{
    native->backend = std::ref(backend);
    native->root.agents = backend.getAgents();
}

ConnectionId AgentHost::openConnection(ConnectionCallbacks callbacks)
{
    auto id = native->nextConnectionId++;
    native->connections[id].callbacks = std::move(callbacks);
    return id;
}

void AgentHost::receiveMessage(ConnectionId connection, std::string_view text)
{
    native->receive(connection, text);
}

void AgentHost::closeConnection(ConnectionId connection)
{
    native->connections.erase(connection);
}

void AgentHost::dispatchServerAction(const Uri& channel, const Action& action)
{
    native->dispatch(channel, action, {});
}

void AgentHost::changeSessionSummary(const Uri& session,
                                     const SessionSummaryChanges& changes)
{
    native->changeSummary(session, changes);
}

bool AgentHost::holdsChannel(const Uri& channel) const
{
    return native->isHeld(channel);
}

std::optional<ChatState> AgentHost::findChatState(const Uri& chat) const
{
    if (auto found = native->findChat(chat))
        return found->get();

    return std::nullopt;
}

std::optional<SessionState> AgentHost::findSessionState(const Uri& session) const
{
    if (auto found = native->findSession(session))
        return found->get().state;

    return std::nullopt;
}

std::int64_t AgentHost::getServerSeq() const
{
    return native->serverSeq;
}
} // namespace ahp
