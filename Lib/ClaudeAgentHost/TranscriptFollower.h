#pragma once

#include <ProtocolTypes.h>
#include <Sessions.h>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudehost
{
std::optional<claudecli::TranscriptRecord>
    readTranscriptRecord(std::string_view line);

// Turns a claude transcript (~/.claude/projects/<dir>/<id>.jsonl), record by
// record as claude appends them, into the AHP chat actions that rebuild the
// conversation: a prompt starts a turn, assistant records add text, thinking
// and tool calls, tool results finish them. The transcript has no record for
// a turn's end, so a turn ends at the next prompt or when the caller says
// the session went idle. Subagent (sidechain) and meta records are skipped.
class TranscriptFollower
{
public:
    std::vector<ahp::Action> followRecord(const claudecli::TranscriptRecord& record);

    std::vector<ahp::Action> endActiveTurn();

    // A terminal session is showing a permission prompt: its newest tool call
    // without a result is the one being asked about.
    std::vector<ahp::Action> markNewestToolCallWaitingForPermission();

    [[nodiscard]] bool hasActiveTurn() const;

private:
    struct OpenToolCall
    {
        std::string toolName;
        std::string description;
        std::string input;
        bool isWaitingForPermission = false;
    };

    std::vector<ahp::Action> followPrompt(const claudecli::TranscriptRecord& record,
                                          const std::string& text);
    std::vector<ahp::Action> followToolResults(const Miro::JSON& content);
    std::vector<ahp::Action>
        followAssistant(const claudecli::TranscriptRecord& record);
    void noteTimestamp(const claudecli::TranscriptRecord& record);
    std::int64_t getActiveTurnDuration() const;
    std::vector<ahp::Action> finishTurn(bool wasCancelled);

    std::optional<std::string> activeTurnId;
    std::string activeTurnStartedAt;
    std::string latestTimestamp;
    int nextPartNumber = 1;
    std::map<std::string, OpenToolCall> openToolCalls;
    std::vector<std::string> openToolCallOrder;
};

// The chat as the whole transcript leaves it. A turn still open at the end
// stays active only when the session is still running.
ahp::ChatState buildChatStateFromTranscript(
    const std::vector<claudecli::TranscriptRecord>& records,
    const ahp::ChatState& emptyChat,
    TranscriptFollower& follower,
    bool isSessionRunning);
} // namespace claudehost
