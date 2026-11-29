#include "TranscriptFollower.h"
#include "ClaudeTurnTranslator.h"

#include <JsonFields.h>
#include <Reducers.h>
#include <Timestamps.h>

#include <algorithm>

namespace claudehost
{
namespace
{
constexpr auto interruptionMarker = std::string_view {"[Request interrupted"};

bool isTrue(const Miro::JSON& value)
{
    return value.isBool() && value.asBool();
}

bool isSkippedRecord(const claudecli::TranscriptRecord& record)
{
    return isTrue(jsonfields::readField(record.raw, "isMeta"))
           || (record.isSidechain && *record.isSidechain);
}

bool hasToolResult(const Miro::JSON& content)
{
    if (!content.isArray())
        return false;

    return std::any_of(
        content.asArray().begin(),
        content.asArray().end(),
        [](const Miro::JSON& block)
        { return jsonfields::readStringField(block, "type") == "tool_result"; });
}

std::string readPromptText(const Miro::JSON& content)
{
    return readToolResultText(content);
}

std::string readMessageOriginKind(const claudecli::TranscriptRecord& record)
{
    auto origin = jsonfields::readStringField(
        jsonfields::readField(record.raw, "origin"), "kind");

    if (origin == "peer")
        return "agent";

    return "user";
}

Miro::JSON makeText(std::string text)
{
    return Miro::JSON {std::move(text)};
}

} // namespace

std::optional<claudecli::TranscriptRecord>
    readTranscriptRecord(std::string_view line)
{
    try
    {
        auto raw = Miro::Json::parse(std::string {line});

        if (!raw.isObject())
            return std::nullopt;

        auto record = claudecli::TranscriptRecord {};
        Miro::fromJSON(record, raw);
        record.raw = std::move(raw);
        return record;
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}

void TranscriptFollower::noteTimestamp(const claudecli::TranscriptRecord& record)
{
    if (record.timestamp && !record.timestamp->empty())
        latestTimestamp = *record.timestamp;
}

std::int64_t TranscriptFollower::getActiveTurnDuration() const
{
    auto started = ahp::parseTimestamp(activeTurnStartedAt);
    auto latest = ahp::parseTimestamp(latestTimestamp);

    if (!started || !latest)
        return 0;

    return std::max(std::int64_t {0}, *latest - *started);
}

std::vector<ahp::Action> TranscriptFollower::finishTurn(bool wasCancelled)
{
    auto actions = std::vector<ahp::Action> {};

    if (!activeTurnId)
        return actions;

    auto duration = getActiveTurnDuration();

    if (wasCancelled)
        actions.push_back(
            ahp::makeAction(ahp::ChatTurnCancelledAction {*activeTurnId, duration}));
    else
        actions.push_back(
            ahp::makeAction(ahp::ChatTurnCompleteAction {*activeTurnId, duration}));

    activeTurnId.reset();
    openToolCalls.clear();
    openToolCallOrder.clear();
    return actions;
}

std::vector<ahp::Action> TranscriptFollower::endActiveTurn()
{
    return finishTurn(false);
}

std::vector<ahp::Action>
    TranscriptFollower::followPrompt(const claudecli::TranscriptRecord& record,
                                     const std::string& text)
{
    if (text.starts_with(interruptionMarker))
        return finishTurn(true);

    auto actions = finishTurn(false);
    auto started = ahp::ChatTurnStartedAction {};
    started.turnId =
        record.uuid.value_or("turn-" + std::to_string(nextPartNumber++));
    started.startedAt = latestTimestamp;
    started.message.text = text;
    started.message.origin.kind = readMessageOriginKind(record);
    activeTurnId = started.turnId;
    activeTurnStartedAt = started.startedAt;
    actions.push_back(ahp::makeAction(started));
    return actions;
}

std::vector<ahp::Action>
    TranscriptFollower::followToolResults(const Miro::JSON& content)
{
    auto actions = std::vector<ahp::Action> {};

    if (!activeTurnId)
        return actions;

    for (const auto& block: content.asArray())
    {
        auto toolCallId = jsonfields::readStringField(block, "tool_use_id");
        auto found = openToolCalls.find(toolCallId);

        if (found == openToolCalls.end())
            continue;

        actions.push_back(ahp::makeAction(makeToolCallCompletion(
            *activeTurnId, toolCallId, found->second.toolName, block)));
        openToolCalls.erase(found);
        std::erase(openToolCallOrder, toolCallId);
    }

    return actions;
}

std::vector<ahp::Action>
    TranscriptFollower::followAssistant(const claudecli::TranscriptRecord& record)
{
    auto actions = std::vector<ahp::Action> {};
    const auto& content = jsonfields::readField(record.message, "content");

    if (!activeTurnId || !content.isArray())
        return actions;

    for (const auto& block: content.asArray())
    {
        auto type = jsonfields::readStringField(block, "type");
        auto partId = "part-" + std::to_string(nextPartNumber++);

        if (type == "text" || type == "thinking")
        {
            auto text = jsonfields::readStringField(block, type);

            if (text.empty())
                continue;

            auto part = ahp::ResponsePart {};

            if (type == "text")
                part.value = ahp::MarkdownResponsePart {partId, text};
            else
                part.value = ahp::ReasoningResponsePart {partId, text, {}, {}};

            actions.push_back(
                ahp::makeAction(ahp::ChatResponsePartAction {*activeTurnId, part}));
            continue;
        }

        if (type != "tool_use")
            continue;

        auto toolCallId = jsonfields::readStringField(block, "id");
        auto toolName = jsonfields::readStringField(block, "name");
        const auto& input = jsonfields::readField(block, "input");

        auto start = ahp::ChatToolCallStartAction {};
        start.turnId = *activeTurnId;
        start.toolCallId = toolCallId;
        start.toolName = toolName;
        start.displayName = toolName;
        actions.push_back(ahp::makeAction(start));

        auto open = OpenToolCall {
            toolName, describeToolCall(toolName, input), Miro::Json::print(input)};
        auto ready = ahp::ChatToolCallReadyAction {};
        ready.turnId = *activeTurnId;
        ready.toolCallId = toolCallId;
        ready.invocationMessage = makeText(open.description);
        ready.toolInput = makeText(open.input);
        ready.confirmed = std::string {ahp::ToolCallConfirmationReason::notNeeded};
        actions.push_back(ahp::makeAction(ready));
        openToolCalls[toolCallId] = std::move(open);
        openToolCallOrder.push_back(toolCallId);
    }

    return actions;
}

std::vector<ahp::Action>
    TranscriptFollower::followRecord(const claudecli::TranscriptRecord& record)
{
    if (isSkippedRecord(record))
        return {};

    if (record.type != "user" && record.type != "assistant")
        return {};

    noteTimestamp(record);

    if (record.type == "assistant")
        return followAssistant(record);

    const auto& content = jsonfields::readField(record.message, "content");

    if (hasToolResult(content))
        return followToolResults(content);

    auto text = readPromptText(content);

    if (text.empty())
        return {};

    return followPrompt(record, text);
}

std::vector<ahp::Action> TranscriptFollower::markNewestToolCallWaitingForPermission()
{
    auto actions = std::vector<ahp::Action> {};

    if (!activeTurnId || openToolCallOrder.empty())
        return actions;

    auto& open = openToolCalls.at(openToolCallOrder.back());

    if (open.isWaitingForPermission)
        return actions;

    open.isWaitingForPermission = true;
    auto ready = ahp::ChatToolCallReadyAction {};
    ready.turnId = *activeTurnId;
    ready.toolCallId = openToolCallOrder.back();
    ready.invocationMessage = makeText(open.description);
    ready.toolInput = makeText(open.input);
    ready.confirmationTitle =
        makeText("Waiting in the terminal: " + open.description);
    actions.push_back(ahp::makeAction(ready));
    return actions;
}

bool TranscriptFollower::hasActiveTurn() const
{
    return activeTurnId.has_value();
}

ahp::ChatState buildChatStateFromTranscript(
    const std::vector<claudecli::TranscriptRecord>& records,
    const ahp::ChatState& emptyChat,
    TranscriptFollower& follower,
    bool isSessionRunning)
{
    auto chat = emptyChat;

    for (const auto& record: records)
    {
        for (const auto& action: follower.followRecord(record))
            ahp::applyChatAction(chat, action);
    }

    if (!isSessionRunning)
    {
        for (const auto& action: follower.endActiveTurn())
            ahp::applyChatAction(chat, action);
    }

    return chat;
}
} // namespace claudehost
