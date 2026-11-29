#include "Client.h"
#include "ProtocolVersions.h"
#include "Reducers.h"

#include <set>

namespace ahp
{
namespace
{
template <typename State>
void loadSnapshotState(std::map<Uri, State>& states, const Snapshot& snapshot)
{
    if (auto state = readJsonAs<State>(snapshot.state))
        states[snapshot.resource] = std::move(*state);
}

template <typename State>
std::optional<State> findState(const std::map<Uri, State>& states, const Uri& uri)
{
    auto found = states.find(uri);

    if (found == states.end())
        return std::nullopt;

    return found->second;
}

} // namespace

void ClientStateMirror::applySnapshot(const Snapshot& snapshot)
{
    lastSeenServerSeq = std::max(lastSeenServerSeq, snapshot.fromSeq);

    if (snapshot.resource == ChannelUris::root)
    {
        if (auto state = readJsonAs<RootState>(snapshot.state))
            root = std::move(*state);

        return;
    }

    if (isSessionUri(snapshot.resource))
        loadSnapshotState(sessions, snapshot);
    else if (isChatUri(snapshot.resource))
        loadSnapshotState(chats, snapshot);
}

void ClientStateMirror::applyEnvelope(const ActionEnvelope& envelope)
{
    lastSeenServerSeq = std::max(lastSeenServerSeq, envelope.serverSeq);

    if (envelope.rejectionReason)
        return;

    if (!isModelledActionType(readActionTypeName(envelope.action)))
        return;

    auto action = readJsonAs<Action>(envelope.action);

    if (!action)
        return;

    if (envelope.channel == ChannelUris::root && root)
    {
        applyRootAction(*root, *action);
        return;
    }

    if (auto session = sessions.find(envelope.channel); session != sessions.end())
    {
        applySessionAction(session->second, *action);
        return;
    }

    if (auto chat = chats.find(envelope.channel); chat != chats.end())
        applyChatAction(chat->second, *action);
}

void ClientStateMirror::forgetChannel(const Uri& channel)
{
    sessions.erase(channel);
    chats.erase(channel);

    if (channel == ChannelUris::root)
        root.reset();
}

const std::optional<RootState>& ClientStateMirror::getRootState() const
{
    return root;
}

std::optional<SessionState>
    ClientStateMirror::findSessionState(const Uri& session) const
{
    return findState(sessions, session);
}

std::optional<ChatState> ClientStateMirror::findChatState(const Uri& chat) const
{
    return findState(chats, chat);
}

std::int64_t ClientStateMirror::getLastSeenServerSeq() const
{
    return lastSeenServerSeq;
}

struct PendingRequest
{
    std::function<void(const Miro::JSON&)> onResult;
    ErrorHandler onError;
};

struct AgentHostClient::Native
{
    std::function<void(const std::string&)> sendText;
    std::map<std::int64_t, PendingRequest> pendingRequests;
    std::int64_t nextRequestId = 1;
    std::int64_t nextClientSeq = 1;
    std::string clientId;
    std::set<Uri> subscriptions;
    ClientStateMirror mirror;
};

AgentHostClient::AgentHostClient(std::function<void(const std::string&)> sendText)
    : native(std::make_unique<Native>())
{
    native->sendText = std::move(sendText);
}

AgentHostClient::~AgentHostClient() = default;

void AgentHostClient::receiveMessage(std::string_view text)
{
    auto message = parseIncomingMessage(text);

    if (message.kind == IncomingMessageKind::response)
    {
        if (!message.id.isNumber())
            return;

        auto found = native->pendingRequests.find(message.id.asInteger());

        if (found == native->pendingRequests.end())
            return;

        auto pending = std::move(found->second);
        native->pendingRequests.erase(found);

        if (message.error)
            pending.onError(*message.error);
        else
            pending.onResult(removeNullMembers(message.result));

        return;
    }

    if (message.kind != IncomingMessageKind::notification)
        return;

    if (message.method == Methods::action)
    {
        if (auto envelope = readJsonAs<ActionEnvelope>(message.params))
        {
            native->mirror.applyEnvelope(*envelope);
            onAction(*envelope);
        }

        return;
    }

    onNotification(message.method, message.params);
}

void AgentHostClient::sendRequest(std::string_view method,
                                  const Miro::JSON& params,
                                  std::function<void(const Miro::JSON&)> onResult,
                                  ErrorHandler onError)
{
    auto id = native->nextRequestId++;
    native->pendingRequests[id] =
        PendingRequest {std::move(onResult), std::move(onError)};
    native->sendText(formatRequest(id, method, params));
}

void AgentHostClient::initialize(
    InitializeParams params,
    std::function<void(const InitializeResult&)> onResult,
    ErrorHandler onError)
{
    if (params.protocolVersions.empty())
        params.protocolVersions = {implementedProtocolVersion};

    native->clientId = params.clientId;

    if (params.initialSubscriptions)
    {
        for (const auto& uri: *params.initialSubscriptions)
            native->subscriptions.insert(uri);
    }

    sendRequest(
        Methods::initialize,
        Miro::toJSON(params),
        [this, onResult, onError](const Miro::JSON& value)
        {
            auto result = readJsonAs<InitializeResult>(value);

            if (!result)
            {
                onError(RpcError {ErrorCodes::parseError, "initialize result", {}});
                return;
            }

            for (const auto& snapshot: result->snapshots)
                native->mirror.applySnapshot(snapshot);

            onResult(*result);
        },
        onError);
}

void AgentHostClient::reconnect(std::function<void(const ReconnectResult&)> onResult,
                                ErrorHandler onError)
{
    auto params = ReconnectParams {};
    params.clientId = native->clientId;
    params.lastSeenServerSeq = native->mirror.getLastSeenServerSeq();
    params.subscriptions.assign(native->subscriptions.begin(),
                                native->subscriptions.end());

    sendRequest(
        Methods::reconnect,
        Miro::toJSON(params),
        [this, onResult, onError](const Miro::JSON& value)
        {
            auto result = readJsonAs<ReconnectResult>(value);

            if (!result)
            {
                onError(RpcError {ErrorCodes::parseError, "reconnect result", {}});
                return;
            }

            if (result->snapshots)
            {
                for (const auto& snapshot: *result->snapshots)
                    native->mirror.applySnapshot(snapshot);
            }

            if (result->actions)
            {
                for (const auto& envelope: *result->actions)
                    native->mirror.applyEnvelope(envelope);
            }

            if (result->missing)
            {
                for (const auto& uri: *result->missing)
                {
                    native->subscriptions.erase(uri);
                    native->mirror.forgetChannel(uri);
                }
            }

            onResult(*result);
        },
        onError);
}

void AgentHostClient::subscribe(const Uri& channel,
                                std::function<void()> onReady,
                                ErrorHandler onError)
{
    auto params = SubscribeParams {};
    params.channel = channel;

    sendRequest(
        Methods::subscribe,
        Miro::toJSON(params),
        [this, channel, onReady](const Miro::JSON& value)
        {
            native->subscriptions.insert(channel);

            if (auto result = readJsonAs<SubscribeResult>(value);
                result && result->snapshot)
                native->mirror.applySnapshot(*result->snapshot);

            onReady();
        },
        onError);
}

void AgentHostClient::unsubscribe(const Uri& channel)
{
    auto params = ChannelParams {};
    params.channel = channel;
    native->subscriptions.erase(channel);
    native->mirror.forgetChannel(channel);
    native->sendText(formatNotificationOf(Methods::unsubscribe, params));
}

void AgentHostClient::createSession(const CreateSessionParams& params,
                                    std::function<void()> onCreated,
                                    ErrorHandler onError)
{
    sendRequest(
        Methods::createSession,
        Miro::toJSON(params),
        [onCreated](const Miro::JSON&) { onCreated(); },
        std::move(onError));
}

void AgentHostClient::disposeSession(const Uri& session,
                                     std::function<void()> onDisposed,
                                     ErrorHandler onError)
{
    auto params = ChannelParams {};
    params.channel = session;
    sendRequest(
        Methods::disposeSession,
        Miro::toJSON(params),
        [onDisposed](const Miro::JSON&) { onDisposed(); },
        std::move(onError));
}

void AgentHostClient::listSessions(
    const ListSessionsParams& params,
    std::function<void(const ListSessionsResult&)> onResult,
    ErrorHandler onError)
{
    sendRequest(
        Methods::listSessions,
        Miro::toJSON(params),
        [onResult, onError](const Miro::JSON& value)
        {
            if (auto result = readJsonAs<ListSessionsResult>(value))
                onResult(*result);
            else
                onError(
                    RpcError {ErrorCodes::parseError, "listSessions result", {}});
        },
        onError);
}

std::int64_t AgentHostClient::dispatchAction(const Uri& channel,
                                             const Action& action)
{
    auto params = DispatchActionParams {};
    params.channel = channel;
    params.clientSeq = native->nextClientSeq++;
    params.action = Miro::toJSON(action);
    native->sendText(formatNotificationOf(Methods::dispatchAction, params));
    return params.clientSeq;
}

const ClientStateMirror& AgentHostClient::getMirror() const
{
    return native->mirror;
}

const std::string& AgentHostClient::getClientId() const
{
    return native->clientId;
}
} // namespace ahp
