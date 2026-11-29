#pragma once

#include <Messages.h>
#include <ProtocolTypes.h>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace claudehost
{
// How a claude tool call reads as one line: "Run: ls -la", "Edit Main.cpp".
std::string describeToolCall(const std::string& toolName, const Miro::JSON& input);

// The text of a tool_result's content, which is a string or text blocks.
std::string readToolResultText(const Miro::JSON& content);

// chat/toolCallComplete for a tool_result content block.
ahp::ChatToolCallCompleteAction makeToolCallCompletion(const std::string& turnId,
                                                       const std::string& toolCallId,
                                                       const std::string& toolName,
                                                       const Miro::JSON& toolResult);

// Turns one turn of `claude -p --output-format stream-json
// --include-partial-messages` output into the AHP chat actions that replay
// it: streamed text and thinking, tool calls from start to result, usage,
// and the turn's end. Pure: no clock, no I/O.
class ClaudeTurnTranslator
{
public:
    explicit ClaudeTurnTranslator(std::string turnId);

    std::vector<ahp::Action> translateMessage(const claudecli::Message& message);

    // A can_use_tool request: the tool call waits for the client's answer.
    std::vector<ahp::Action>
        translatePermissionRequest(const claudecli::CanUseToolRequest& request);

    // The client answered: until claude's tool_result arrives, a denied call
    // stays cancelled and its error result is not reported again.
    void noteToolCallAnswered(const std::string& toolCallId, bool wasApproved);

    // The client cancelled the turn: what claude still writes for it is dropped.
    void noteTurnCancelled();

    [[nodiscard]] bool hasEnded() const;
    [[nodiscard]] const std::string& getTurnId() const;

    // Tool calls waiting on a can_use_tool answer.
    [[nodiscard]] const std::set<std::string>& getPendingToolCalls() const;

private:
    struct ToolCallProgress
    {
        std::string toolName;
        bool isReady = false;
        bool isDenied = false;
        bool isFinished = false;
    };

    std::vector<ahp::Action>
        translateStreamEvent(const claudecli::StreamEventMessage& message);
    void translateBlockStart(std::vector<ahp::Action>& actions,
                             std::int64_t index,
                             const claudecli::ContentBlock& block);
    void translateBlockDelta(std::vector<ahp::Action>& actions,
                             std::int64_t index,
                             const claudecli::StreamDelta& delta);
    void appendStreamedText(std::vector<ahp::Action>& actions,
                            std::int64_t index,
                            const std::string& text);
    void appendStreamedThinking(std::vector<ahp::Action>& actions,
                                std::int64_t index,
                                const std::string& thinking);
    void appendStreamedToolInput(std::vector<ahp::Action>& actions,
                                 std::int64_t index,
                                 const std::string& partialJson);
    void addStreamedPart(std::vector<ahp::Action>& actions,
                         std::int64_t index,
                         ahp::ResponsePart part);
    [[nodiscard]] std::optional<std::string>
        findStreamedPartId(std::int64_t index) const;
    std::vector<ahp::Action>
        translateAssistant(const claudecli::AssistantMessage& message);
    std::vector<ahp::Action> translateUser(const claudecli::UserMessage& message);
    std::vector<ahp::Action>
        translateResult(const claudecli::ResultMessage& message);

    void startToolCall(std::vector<ahp::Action>& actions,
                       const std::string& toolCallId,
                       const std::string& toolName);
    void readyToolCall(std::vector<ahp::Action>& actions,
                       const std::string& toolCallId,
                       const claudecli::ContentBlock& block);
    void addTextPart(std::vector<ahp::Action>& actions, const std::string& text);
    std::string makePartId();

    std::string turnId;
    int nextPartNumber = 1;
    bool hasStreamedText = false;
    bool isEnded = false;
    bool isCancelled = false;
    std::map<std::int64_t, std::string> partIdsByBlockIndex;
    std::map<std::int64_t, std::string> toolCallIdsByBlockIndex;
    std::map<std::string, ToolCallProgress> toolCalls;
    std::set<std::string> pendingToolCalls;
};
} // namespace claudehost
