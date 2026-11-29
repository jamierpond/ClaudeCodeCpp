#pragma once

#include "JsonRpc.h"
#include "ProtocolTypes.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace ahp
{
// The client's copy of every channel it subscribes to, kept from snapshots
// and the host's action envelopes in serverSeq order. It holds confirmed
// state only: a client's own actions show once the host echoes them.
class ClientStateMirror
{
public:
    void applySnapshot(const Snapshot& snapshot);

    // A rejected envelope, or one for a channel without a snapshot, changes
    // nothing but lastSeenServerSeq.
    void applyEnvelope(const ActionEnvelope& envelope);

    void forgetChannel(const Uri& channel);

    [[nodiscard]] const std::optional<RootState>& getRootState() const;
    [[nodiscard]] std::optional<SessionState>
        findSessionState(const Uri& session) const;
    [[nodiscard]] std::optional<ChatState> findChatState(const Uri& chat) const;
    [[nodiscard]] std::int64_t getLastSeenServerSeq() const;

private:
    std::optional<RootState> root;
    std::map<Uri, SessionState> sessions;
    std::map<Uri, ChatState> chats;
    std::int64_t lastSeenServerSeq = 0;
};

using ErrorHandler = std::function<void(const RpcError&)>;

// The client half of AHP over any transport that carries whole messages:
// requests matched to their responses, subscriptions mirrored in a
// ClientStateMirror, actions dispatched with increasing clientSeq. Not
// thread safe: drive it from one thread.
class AgentHostClient
{
public:
    explicit AgentHostClient(std::function<void(const std::string& text)> sendText);
    ~AgentHostClient();

    AgentHostClient(const AgentHostClient&) = delete;
    AgentHostClient& operator=(const AgentHostClient&) = delete;

    void receiveMessage(std::string_view text);

    void sendRequest(std::string_view method,
                     const Miro::JSON& params,
                     std::function<void(const Miro::JSON& result)> onResult,
                     ErrorHandler onError);

    // Subscribes to params.initialSubscriptions in the same round trip.
    void initialize(InitializeParams params,
                    std::function<void(const InitializeResult&)> onResult,
                    ErrorHandler onError);

    // On a new transport: resumes this client's subscriptions from the last
    // serverSeq it saw, applying the replay or the snapshots to the mirror.
    void reconnect(std::function<void(const ReconnectResult&)> onResult,
                   ErrorHandler onError);

    void subscribe(const Uri& channel,
                   std::function<void()> onReady,
                   ErrorHandler onError);
    void unsubscribe(const Uri& channel);

    void createSession(const CreateSessionParams& params,
                       std::function<void()> onCreated,
                       ErrorHandler onError);
    void disposeSession(const Uri& session,
                        std::function<void()> onDisposed,
                        ErrorHandler onError);
    void listSessions(const ListSessionsParams& params,
                      std::function<void(const ListSessionsResult&)> onResult,
                      ErrorHandler onError);

    // Returns the clientSeq the action was sent with.
    std::int64_t dispatchAction(const Uri& channel, const Action& action);

    [[nodiscard]] const ClientStateMirror& getMirror() const;
    [[nodiscard]] const std::string& getClientId() const;

    // Every action envelope, after the mirror has applied it.
    std::function<void(const ActionEnvelope&)> onAction =
        [](const ActionEnvelope&) {};

    // Every other notification: root/sessionAdded and the rest.
    std::function<void(std::string_view method, const Miro::JSON& params)>
        onNotification = [](std::string_view, const Miro::JSON&) {};

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace ahp
