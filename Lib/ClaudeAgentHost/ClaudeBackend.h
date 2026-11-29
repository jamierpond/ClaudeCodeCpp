#pragma once

#include "SessionCatalogue.h"

#include <ClaudeLaunch.h>
#include <Host.h>

#include <eacp/Core/Utils/Time.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace claudehost
{
inline constexpr auto claudeProvider = "claude-code";

struct ClaudeBackendOptions
{
    claudecli::ClaudeLaunch launch;

    // ~/.claude, or CLAUDE_CONFIG_DIR, read at the app's edge.
    std::string configDirectory;

    // Where a session created without a working directory runs.
    std::string defaultDirectory;

    // --model for every claude the host starts; empty leaves claude's default.
    std::string model;

    // Further claude flags for every claude the host starts.
    std::vector<std::string> claudeArguments;

    // How often terminal sessions' transcripts and status are reread.
    eacp::Time::MS watchInterval {1000};
};

// Claude Code behind an AgentHost. Every session on the machine is listed:
// transcripts under <config>/projects and the running processes in
// <config>/sessions. A session the host creates, or one on disk that no
// claude is running, is driven through a headless `claude -p` speaking
// stream-json (resumed with --resume). A session running in a terminal is
// watched read-only: its transcript is followed as claude appends to it and
// its waiting state comes from the registry, because a terminal claude takes
// prompts and permission answers only from its own keyboard.
class ClaudeBackend : public ahp::AgentBackend
{
public:
    ClaudeBackend(ahp::AgentHost& host, ClaudeBackendOptions options);
    ~ClaudeBackend() override;

    ClaudeBackend(const ClaudeBackend&) = delete;
    ClaudeBackend& operator=(const ClaudeBackend&) = delete;

    std::vector<ahp::AgentInfo> getAgents() override;
    std::vector<ahp::SessionSummary> listSessions() override;
    std::variant<ahp::HeldSession, ahp::RpcError>
        createSession(const ahp::CreateSessionParams& params) override;
    void startSession(const ahp::Uri& session) override;
    std::optional<ahp::HeldSession> loadChannel(const ahp::Uri& channel) override;
    std::optional<std::string>
        validateClientAction(const ahp::Uri& channel,
                             const ahp::Action& action) override;
    void handleClientAction(const ahp::Uri& channel,
                            const ahp::Action& action) override;
    void disposeSession(const ahp::Uri& session) override;

private:
    struct Native;
    std::shared_ptr<Native> native;
};

// The catalogue row for a transcript, with what the registry says when its
// claude is running.
ahp::SessionSummary
    makeListedSessionSummary(const TranscriptOverview& overview,
                             const std::optional<RunningSession>& running);

// The row for a claude that is running but has written no transcript yet.
ahp::SessionSummary makeRunningSessionSummary(const RunningSession& running);

// The claude session id an ahp-session: or ahp-chat: URI names.
std::string readSessionIdFromUri(std::string_view uri);
bool isUuid(std::string_view text);
} // namespace claudehost
