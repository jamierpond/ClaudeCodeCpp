#pragma once

#include "JsonRpc.h"
#include "ProtocolTypes.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace ahp
{
// One session as the host holds it: its state, its chats' states and the
// catalogue entry clients list.
struct HeldSession
{
    SessionSummary summary;
    SessionState state;
    std::vector<ChatState> chats;
};

// What the host calls with the agent behind it. Every call is on the thread
// the host is driven from.
class AgentBackend
{
public:
    virtual ~AgentBackend() = default;

    virtual std::vector<AgentInfo> getAgents() = 0;

    // Sessions the backend can load that the host does not hold yet.
    virtual std::vector<SessionSummary> listSessions() = 0;

    virtual std::variant<HeldSession, RpcError>
        createSession(const CreateSessionParams& params) = 0;

    // After the created session is held and its creator has had its answer.
    virtual void startSession(const Uri& session) = 0;

    // A session, or the session owning a chat, the host does not hold yet.
    virtual std::optional<HeldSession> loadChannel(const Uri& channel) = 0;

    // Empty accepts the action; otherwise the reason it is rejected.
    virtual std::optional<std::string>
        validateClientAction(const Uri& channel, const Action& action) = 0;

    // After an accepted client action has been applied and sent out.
    virtual void handleClientAction(const Uri& channel, const Action& action) = 0;

    virtual void disposeSession(const Uri& session) = 0;
};

struct HostOptions
{
    Implementation serverInfo {"claude-agent-host", {}, {}};
    std::optional<std::string> pathStyle;
    std::optional<Uri> defaultDirectory;

    // Envelopes kept for reconnect replay; an older gap gets snapshots.
    std::size_t replayCapacity = 10000;
};

struct ConnectionCallbacks
{
    std::function<void(const std::string& text)> send = [](const std::string&) {};
    std::function<void()> close = [] {};
};

using ConnectionId = std::uint64_t;

// The transport-independent AHP host: connections, the root, session and
// chat channels, subscriptions, the ordered action log and reconnect replay.
// Transports hand it whole messages; it hands them whole messages back.
class AgentHost
{
public:
    explicit AgentHost(HostOptions options);
    ~AgentHost();

    AgentHost(const AgentHost&) = delete;
    AgentHost& operator=(const AgentHost&) = delete;

    void setBackend(AgentBackend& backend);

    ConnectionId openConnection(ConnectionCallbacks callbacks);
    void receiveMessage(ConnectionId connection, std::string_view text);
    void closeConnection(ConnectionId connection);

    // For the backend: a server-originated action, applied to the channel's
    // state, logged and sent to its subscribers. Ignored for a channel the
    // host does not hold.
    void dispatchServerAction(const Uri& channel, const Action& action);

    // For the backend: summary fields that changed outside any chat action
    // (a terminal session's waiting state, say), sent as
    // root/sessionSummaryChanged.
    void changeSessionSummary(const Uri& session,
                              const SessionSummaryChanges& changes);

    [[nodiscard]] bool holdsChannel(const Uri& channel) const;
    [[nodiscard]] std::optional<ChatState> findChatState(const Uri& chat) const;
    [[nodiscard]] std::optional<SessionState>
        findSessionState(const Uri& session) const;
    [[nodiscard]] std::int64_t getServerSeq() const;

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace ahp
