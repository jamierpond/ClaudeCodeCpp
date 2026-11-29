#include <Client.h>
#include <Host.h>
#include <Reducers.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace ahp;

namespace
{
constexpr auto sessionUri = "ahp-session:/11111111-2222-3333-4444-555555555555";
constexpr auto chatUri = "ahp-chat:/11111111-2222-3333-4444-555555555555";
constexpr auto listedSessionUri = "ahp-session:/listed";
constexpr auto listedChatUri = "ahp-chat:/listed";
constexpr auto turnId = "turn-1";
constexpr auto toolCallId = "toolu_1";
constexpr auto createdAt = "2026-11-28T10:00:00.000Z";

HeldSession
    makeHeldSession(const Uri& session, const Uri& chat, const std::string& title)
{
    auto held = HeldSession {};
    held.summary.resource = session;
    held.summary.provider = "test";
    held.summary.title = title;
    held.summary.createdAt = createdAt;
    held.summary.modifiedAt = createdAt;
    held.summary.defaultChat = chat;
    held.state.provider = "test";
    held.state.title = title;
    held.state.defaultChat = chat;

    auto chatState = ChatState {};
    chatState.resource = chat;
    chatState.title = title;
    chatState.modifiedAt = createdAt;
    held.state.chats.push_back(makeChatSummary(chatState));
    held.chats.push_back(chatState);
    return held;
}

// Answers a turn with streamed text and one tool call that needs confirmation,
// and finishes the turn once the client has answered it.
struct ScriptedBackend : AgentBackend
{
    explicit ScriptedBackend(AgentHost& hostToUse)
        : host(hostToUse)
    {
    }

    std::vector<AgentInfo> getAgents() override
    {
        auto agent = AgentInfo {};
        agent.provider = "test";
        agent.displayName = "Test";
        agent.description = "A scripted agent";
        return {agent};
    }

    std::vector<SessionSummary> listSessions() override
    {
        return {makeHeldSession(listedSessionUri, listedChatUri, "On disk").summary};
    }

    std::variant<HeldSession, RpcError>
        createSession(const CreateSessionParams& params) override
    {
        return makeHeldSession(params.channel, chatUri, "New");
    }

    void startSession(const Uri& session) override
    {
        host.dispatchServerAction(session, makeAction(SessionReadyAction {}));
    }

    std::optional<HeldSession> loadChannel(const Uri& channel) override
    {
        if (channel == listedSessionUri || channel == listedChatUri)
            return makeHeldSession(listedSessionUri, listedChatUri, "On disk");

        return std::nullopt;
    }

    std::optional<std::string> validateClientAction(const Uri&,
                                                    const Action&) override
    {
        return std::nullopt;
    }

    void handleClientAction(const Uri& channel, const Action& action) override
    {
        if (action.holds<ChatTurnStartedAction>())
            streamAnswer(channel);

        if (action.holds<ChatToolCallConfirmedAction>())
            finishTurn(channel, action.as<ChatToolCallConfirmedAction>().approved);
    }

    void disposeSession(const Uri& session) override { disposed.push_back(session); }

    void streamAnswer(const Uri& channel)
    {
        auto part = ResponsePart {};
        part.value = MarkdownResponsePart {"md-1", ""};
        host.dispatchServerAction(channel,
                                  makeAction(ChatResponsePartAction {turnId, part}));
        host.dispatchServerAction(
            channel, makeAction(ChatDeltaAction {turnId, "md-1", "Hel"}));
        host.dispatchServerAction(
            channel, makeAction(ChatDeltaAction {turnId, "md-1", "lo"}));

        auto start = ChatToolCallStartAction {};
        start.turnId = turnId;
        start.toolCallId = toolCallId;
        start.toolName = "Bash";
        start.displayName = "Bash";
        host.dispatchServerAction(channel, makeAction(start));

        auto ready = ChatToolCallReadyAction {};
        ready.turnId = turnId;
        ready.toolCallId = toolCallId;
        ready.invocationMessage = Miro::JSON {std::string {"touch probe"}};
        ready.toolInput = Miro::JSON {std::string {R"({"command":"touch probe"})"}};
        host.dispatchServerAction(channel, makeAction(ready));
    }

    void finishTurn(const Uri& channel, bool wasApproved)
    {
        if (wasApproved)
        {
            auto complete = ChatToolCallCompleteAction {};
            complete.turnId = turnId;
            complete.toolCallId = toolCallId;
            complete.result.success = true;
            complete.result.pastTenseMessage =
                Miro::JSON {std::string {"Ran touch"}};
            host.dispatchServerAction(channel, makeAction(complete));
        }

        constexpr auto turnDuration = std::int64_t {1500};
        host.dispatchServerAction(
            channel, makeAction(ChatTurnCompleteAction {turnId, turnDuration}));
    }

    AgentHost& host;
    std::vector<Uri> disposed;
};

// A client wired straight to the host: each message is delivered as it is sent.
struct InProcessConnection
{
    explicit InProcessConnection(AgentHost& hostToUse)
        : host(hostToUse)
        , client(
              [this](const std::string& text)
              {
                  sentToHost.push_back(text);
                  deliver();
              })
    {
        connect();
    }

    ~InProcessConnection() { disconnect(); }

    void connect()
    {
        auto callbacks = ConnectionCallbacks {};
        callbacks.send = [this](const std::string& text)
        {
            if (isConnected)
                client.receiveMessage(text);
        };
        connection = host.openConnection(std::move(callbacks));
        isConnected = true;
    }

    void disconnect()
    {
        if (!isConnected)
            return;

        host.closeConnection(connection);
        isConnected = false;
    }

    void deliver()
    {
        while (!sentToHost.empty())
        {
            auto text = sentToHost.front();
            sentToHost.erase(sentToHost.begin());

            if (isConnected)
                host.receiveMessage(connection, text);
        }
    }

    AgentHost& host;
    std::vector<std::string> sentToHost;
    AgentHostClient client;
    ConnectionId connection = 0;
    bool isConnected = false;
};

void failOnError(const RpcError& error)
{
    std::fprintf(
        stderr, "unexpected error %d %s\n", error.code, error.message.c_str());
    check(false);
}

void initializeClient(InProcessConnection& connection,
                      std::vector<Uri> subscriptions)
{
    auto params = InitializeParams {};
    params.clientId = "client-a";
    params.initialSubscriptions = std::move(subscriptions);
    auto isInitialized = false;
    connection.client.initialize(
        params,
        [&isInitialized](const InitializeResult& result)
        {
            isInitialized = true;
            check(result.protocolVersion == "1.1.0");
        },
        failOnError);
    check(isInitialized);
}

void createAndSubscribe(InProcessConnection& connection)
{
    auto params = CreateSessionParams {};
    params.channel = sessionUri;
    auto isCreated = false;
    connection.client.createSession(
        params, [&isCreated] { isCreated = true; }, failOnError);
    check(isCreated);
    connection.client.subscribe(sessionUri, [] {}, failOnError);
    connection.client.subscribe(chatUri, [] {}, failOnError);
}

ChatTurnStartedAction makeTurnStarted()
{
    auto started = ChatTurnStartedAction {};
    started.turnId = turnId;
    started.message.text = "Touch a probe file";
    return started;
}

ChatToolCallConfirmedAction makeApproval()
{
    auto approval = ChatToolCallConfirmedAction {};
    approval.turnId = turnId;
    approval.toolCallId = toolCallId;
    approval.approved = true;
    approval.confirmed = std::string {ToolCallConfirmationReason::userAction};
    return approval;
}

Miro::JSON toComparableJson(const ChatState& state)
{
    return Miro::toJSON(state);
}

std::string_view getFirstToolCallStatus(const ChatState& chat)
{
    for (const auto& part: chat.activeTurn->responseParts)
    {
        if (part.holds<ToolCallResponsePart>())
            return getToolCallStatus(part.as<ToolCallResponsePart>().toolCall);
    }

    return {};
}
} // namespace

auto tTurnEndToEnd = test(
    "AgentHost/a turn with a confirmed tool call, client and host in one process") =
    []
{
    auto host = AgentHost {HostOptions {}};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto connection = InProcessConnection {host};
    initializeClient(connection, {Uri {ChannelUris::root}});
    check(connection.client.getMirror().getRootState()->agents.size() == 1);

    createAndSubscribe(connection);
    auto session = connection.client.getMirror().findSessionState(sessionUri);
    check(session && session->lifecycle == SessionLifecycle::ready);

    connection.client.dispatchAction(chatUri, makeAction(makeTurnStarted()));
    auto chat = *connection.client.getMirror().findChatState(chatUri);
    check(chat.activeTurn.has_value());
    check(chat.status == SessionStatus::inputNeeded);
    check(getFirstToolCallStatus(chat) == "pending-confirmation");
    check(!chat.activeTurn->startedAt.empty());

    connection.client.dispatchAction(chatUri, makeAction(makeApproval()));
    chat = *connection.client.getMirror().findChatState(chatUri);
    check(!chat.activeTurn.has_value());
    check(chat.turns.size() == 1);
    check(chat.turns[0].state == TurnState::complete);
    check(chat.status == SessionStatus::idle);
    check(toComparableJson(chat) == toComparableJson(*host.findChatState(chatUri)));

    auto catalogue =
        connection.client.getMirror().findSessionState(sessionUri)->chats;
    check(catalogue.size() == 1 && catalogue[0].modifiedAt == chat.modifiedAt);
};

auto tReconnectReplay =
    test("AgentHost/reconnecting replays what the client missed") = []
{
    auto host = AgentHost {HostOptions {}};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto connection = InProcessConnection {host};
    initializeClient(connection, {Uri {ChannelUris::root}});
    createAndSubscribe(connection);
    connection.client.dispatchAction(chatUri, makeAction(makeTurnStarted()));

    connection.disconnect();
    auto other = InProcessConnection {host};
    initializeClient(other, {});
    other.client.dispatchAction(chatUri, makeAction(makeApproval()));
    check(host.findChatState(chatUri)->turns.size() == 1);

    connection.connect();
    auto replayType = std::string {};
    connection.client.reconnect([&replayType](const ReconnectResult& result)
                                { replayType = result.type; },
                                failOnError);
    check(replayType == "replay");

    auto chat = *connection.client.getMirror().findChatState(chatUri);
    check(chat.turns.size() == 1);
    check(toComparableJson(chat) == toComparableJson(*host.findChatState(chatUri)));
};

auto tReconnectSnapshot =
    test("AgentHost/a gap older than the replay buffer gets snapshots") = []
{
    auto options = HostOptions {};
    options.replayCapacity = 2;
    auto host = AgentHost {options};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto connection = InProcessConnection {host};
    initializeClient(connection, {Uri {ChannelUris::root}});
    createAndSubscribe(connection);
    connection.disconnect();

    auto other = InProcessConnection {host};
    initializeClient(other, {});
    other.client.dispatchAction(chatUri, makeAction(makeTurnStarted()));
    other.client.dispatchAction(chatUri, makeAction(makeApproval()));

    connection.connect();
    auto replayType = std::string {};
    connection.client.reconnect([&replayType](const ReconnectResult& result)
                                { replayType = result.type; },
                                failOnError);
    check(replayType == "snapshot");
    check(connection.client.getMirror().findChatState(chatUri)->turns.size() == 1);
};

auto tRejection =
    test("AgentHost/an action the host does not take is echoed with a reason") = []
{
    auto host = AgentHost {HostOptions {}};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto connection = InProcessConnection {host};
    initializeClient(connection, {});
    createAndSubscribe(connection);

    auto rejections = std::vector<std::string> {};
    connection.client.onAction = [&rejections](const ActionEnvelope& envelope)
    {
        if (envelope.rejectionReason)
            rejections.push_back(*envelope.rejectionReason);
    };

    connection.client.dispatchAction(chatUri, makeAction(makeApproval()));
    connection.client.dispatchAction(
        chatUri, makeAction(ChatTurnCancelledAction {turnId, 0}));
    connection.client.dispatchAction(chatUri,
                                     makeAction(ChatDeltaAction {turnId, "p", "x"}));
    check(rejections.size() == 3);
    check(host.findChatState(chatUri)->turns.empty());
};

auto tListing = test(
    "AgentHost/listing merges held and on-disk sessions, newest first, in pages") =
    []
{
    auto host = AgentHost {HostOptions {}};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto connection = InProcessConnection {host};
    initializeClient(connection, {});
    createAndSubscribe(connection);
    connection.client.dispatchAction(chatUri, makeAction(makeTurnStarted()));

    auto params = ListSessionsParams {};
    params.limit = 1;
    auto pages = std::vector<ListSessionsResult> {};
    auto collect = [&pages](const ListSessionsResult& result)
    { pages.push_back(result); };
    connection.client.listSessions(params, collect, failOnError);
    check(pages.size() == 1 && pages[0].items.size() == 1);
    check(pages[0].items[0].resource == sessionUri);
    check((pages[0].items[0].status & SessionStatus::inProgress) != 0);
    check(pages[0].nextCursor.has_value());

    params.cursor = *pages[0].nextCursor;
    connection.client.listSessions(params, collect, failOnError);
    check(pages[1].items[0].resource == listedSessionUri);
    check(!pages[1].nextCursor.has_value());

    connection.client.subscribe(listedChatUri, [] {}, failOnError);
    check(connection.client.getMirror().findChatState(listedChatUri).has_value());
    check(host.holdsChannel(listedSessionUri));
};

auto tDisposal =
    test("AgentHost/disposing a session removes it and tells root subscribers") = []
{
    auto host = AgentHost {HostOptions {}};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto connection = InProcessConnection {host};
    initializeClient(connection, {Uri {ChannelUris::root}});

    auto notifications = std::vector<std::string> {};
    connection.client.onNotification =
        [&notifications](std::string_view method, const Miro::JSON&)
    { notifications.emplace_back(method); };

    createAndSubscribe(connection);
    check(*connection.client.getMirror().getRootState()->activeSessions == 1);

    connection.client.disposeSession(sessionUri, [] {}, failOnError);
    check(backend.disposed.size() == 1);
    check(!host.holdsChannel(chatUri));
    check(*connection.client.getMirror().getRootState()->activeSessions == 0);
    check(notifications.front() == Methods::sessionAdded);
    check(notifications.back() == Methods::sessionRemoved);

    auto errorCode = 0;
    connection.client.subscribe(
        sessionUri,
        [] {},
        [&errorCode](const RpcError& error) { errorCode = error.code; });
    check(errorCode == ErrorCodes::sessionNotFound);
};

auto tVersionRefusal =
    test("AgentHost/an unsupported protocol version is refused and closed") = []
{
    auto host = AgentHost {HostOptions {}};
    auto backend = ScriptedBackend {host};
    host.setBackend(backend);
    auto sent = std::vector<std::string> {};
    auto isClosed = false;
    auto callbacks = ConnectionCallbacks {};
    callbacks.send = [&sent](const std::string& text) { sent.push_back(text); };
    callbacks.close = [&isClosed] { isClosed = true; };
    auto connection = host.openConnection(callbacks);
    host.receiveMessage(
        connection,
        R"({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"channel":"ahp-root://","protocolVersions":["0.9.0"],"clientId":"c"}})");
    check(isClosed);
    check(sent.size() == 1);
    check(sent[0].find("-32005") != std::string::npos);
    check(sent[0].find("supportedVersions") != std::string::npos);
};
