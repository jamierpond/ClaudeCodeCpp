#include "ClaudeTurnTranslator.h"

#include <JsonFields.h>

namespace claudehost
{
namespace
{
constexpr auto longestDescribedValue = std::size_t {120};
constexpr auto ellipsis = "…";

std::string shortenForDisplay(std::string text)
{
    if (auto newline = text.find('\n'); newline != std::string::npos)
        text = text.substr(0, newline) + ellipsis;

    if (text.size() > longestDescribedValue)
        text = text.substr(0, longestDescribedValue) + ellipsis;

    return text;
}

Miro::JSON makeText(std::string text)
{
    return Miro::JSON {std::move(text)};
}

Miro::JSON makeTextContent(std::string text)
{
    auto content = Miro::Json::Object {};
    content["type"] = Miro::JSON {std::string {"text"}};
    content["text"] = Miro::JSON {std::move(text)};
    return Miro::JSON {std::move(content)};
}

bool isMainThread(const std::optional<std::string>& parentToolUseId)
{
    return !parentToolUseId.has_value() || parentToolUseId->empty();
}

ahp::UsageInfo makeUsage(const claudecli::ResultMessage& result)
{
    auto usage = ahp::UsageInfo {};

    if (result.usage)
    {
        if (result.usage->inputTokens)
            usage.inputTokens = *result.usage->inputTokens;

        if (result.usage->outputTokens)
            usage.outputTokens = *result.usage->outputTokens;

        if (result.usage->cacheReadInputTokens)
            usage.cacheReadTokens = *result.usage->cacheReadInputTokens;
    }

    if (!result.modelUsage.empty())
        usage.model = result.modelUsage.begin()->first;

    if (result.totalCostUsd)
    {
        auto metadata = Miro::Json::Object {};
        metadata["totalCostUsd"] = Miro::JSON {*result.totalCostUsd};
        usage.metadata = Miro::JSON {std::move(metadata)};
    }

    return usage;
}

std::string describeResultError(const claudecli::ResultMessage& result)
{
    if (result.result && !result.result->empty())
        return *result.result;

    if (result.terminalReason)
        return "claude ended the turn: " + *result.terminalReason;

    return "claude ended the turn with " + result.subtype;
}
} // namespace

ahp::ChatToolCallCompleteAction makeToolCallCompletion(const std::string& turnId,
                                                       const std::string& toolCallId,
                                                       const std::string& toolName,
                                                       const Miro::JSON& toolResult)
{
    const auto& isErrorField = jsonfields::readField(toolResult, "is_error");
    auto isError = isErrorField.isBool() && isErrorField.asBool();
    auto complete = ahp::ChatToolCallCompleteAction {};
    complete.turnId = turnId;
    complete.toolCallId = toolCallId;
    complete.result.success = !isError;

    if (isError)
        complete.result.pastTenseMessage = makeText(toolName + " failed");
    else
        complete.result.pastTenseMessage = makeText("Ran " + toolName);

    auto text = readToolResultText(jsonfields::readField(toolResult, "content"));
    complete.result.content =
        std::vector<Miro::JSON> {makeTextContent(std::move(text))};
    return complete;
}

std::string describeToolCall(const std::string& toolName, const Miro::JSON& input)
{
    auto command = jsonfields::readStringField(input, "command");

    if (!command.empty())
        return "Run: " + shortenForDisplay(command);

    for (auto key: {"file_path", "path", "notebook_path", "url", "pattern", "query"})
    {
        auto value = jsonfields::readStringField(input, key);

        if (!value.empty())
            return toolName + " " + shortenForDisplay(value);
    }

    auto description = jsonfields::readStringField(input, "description");

    if (!description.empty())
        return toolName + ": " + shortenForDisplay(description);

    return toolName;
}

std::string readToolResultText(const Miro::JSON& content)
{
    if (content.isString())
        return content.asString();

    auto text = std::string {};

    if (!content.isArray())
        return text;

    for (const auto& block: content.asArray())
    {
        auto blockText = jsonfields::readStringField(block, "text");

        if (blockText.empty())
            continue;

        if (!text.empty())
            text += "\n";

        text += blockText;
    }

    return text;
}

ClaudeTurnTranslator::ClaudeTurnTranslator(std::string turnIdToUse)
    : turnId(std::move(turnIdToUse))
{
}

std::vector<ahp::Action>
    ClaudeTurnTranslator::translateMessage(const claudecli::Message& message)
{
    if (isEnded)
        return {};

    return std::visit(
        [this](const auto& typed) -> std::vector<ahp::Action>
        {
            using MessageType = std::decay_t<decltype(typed)>;

            if constexpr (std::is_same_v<MessageType, claudecli::StreamEventMessage>)
                return translateStreamEvent(typed);
            else if constexpr (std::is_same_v<MessageType,
                                              claudecli::AssistantMessage>)
                return translateAssistant(typed);
            else if constexpr (std::is_same_v<MessageType, claudecli::UserMessage>)
                return translateUser(typed);
            else if constexpr (std::is_same_v<MessageType, claudecli::ResultMessage>)
                return translateResult(typed);
            else
                return {};
        },
        message);
}

std::string ClaudeTurnTranslator::makePartId()
{
    return "part-" + std::to_string(nextPartNumber++);
}

void ClaudeTurnTranslator::addTextPart(std::vector<ahp::Action>& actions,
                                       const std::string& text)
{
    auto part = ahp::ResponsePart {};
    part.value = ahp::MarkdownResponsePart {makePartId(), text};
    actions.push_back(ahp::makeAction(ahp::ChatResponsePartAction {turnId, part}));
}

void ClaudeTurnTranslator::startToolCall(std::vector<ahp::Action>& actions,
                                         const std::string& toolCallId,
                                         const std::string& toolName)
{
    if (toolCalls.contains(toolCallId))
        return;

    toolCalls[toolCallId].toolName = toolName;
    auto start = ahp::ChatToolCallStartAction {};
    start.turnId = turnId;
    start.toolCallId = toolCallId;
    start.toolName = toolName;
    start.displayName = toolName;
    actions.push_back(ahp::makeAction(start));
}

void ClaudeTurnTranslator::addStreamedPart(std::vector<ahp::Action>& actions,
                                           std::int64_t index,
                                           ahp::ResponsePart part)
{
    auto partId = makePartId();
    partIdsByBlockIndex[index] = partId;

    if (part.holds<ahp::MarkdownResponsePart>())
        part.as<ahp::MarkdownResponsePart>().id = partId;
    else
        part.as<ahp::ReasoningResponsePart>().id = partId;

    actions.push_back(
        ahp::makeAction(ahp::ChatResponsePartAction {turnId, std::move(part)}));
}

void ClaudeTurnTranslator::translateBlockStart(std::vector<ahp::Action>& actions,
                                               std::int64_t index,
                                               const claudecli::ContentBlock& block)
{
    auto part = ahp::ResponsePart {};

    if (block.type == "text")
    {
        hasStreamedText = true;
        part.value = ahp::MarkdownResponsePart {{}, block.text.value_or("")};
        addStreamedPart(actions, index, std::move(part));
    }
    else if (block.type == "thinking")
    {
        part.value =
            ahp::ReasoningResponsePart {{}, block.thinking.value_or(""), {}, {}};
        addStreamedPart(actions, index, std::move(part));
    }
    else if (block.type == "tool_use" && block.id)
    {
        toolCallIdsByBlockIndex[index] = *block.id;
        startToolCall(actions, *block.id, block.name.value_or("tool"));
    }
}

std::optional<std::string>
    ClaudeTurnTranslator::findStreamedPartId(std::int64_t index) const
{
    if (auto found = partIdsByBlockIndex.find(index);
        found != partIdsByBlockIndex.end())
        return found->second;

    return std::nullopt;
}

void ClaudeTurnTranslator::translateBlockDelta(std::vector<ahp::Action>& actions,
                                               std::int64_t index,
                                               const claudecli::StreamDelta& delta)
{
    if (delta.type == "text_delta")
        appendStreamedText(actions, index, delta.text.value_or(""));
    else if (delta.type == "thinking_delta")
        appendStreamedThinking(actions, index, delta.thinking.value_or(""));
    else if (delta.type == "input_json_delta")
        appendStreamedToolInput(actions, index, delta.partialJson.value_or(""));
}

void ClaudeTurnTranslator::appendStreamedText(std::vector<ahp::Action>& actions,
                                              std::int64_t index,
                                              const std::string& text)
{
    if (auto partId = findStreamedPartId(index))
        actions.push_back(
            ahp::makeAction(ahp::ChatDeltaAction {turnId, *partId, text}));
}

void ClaudeTurnTranslator::appendStreamedThinking(std::vector<ahp::Action>& actions,
                                                  std::int64_t index,
                                                  const std::string& thinking)
{
    auto partId = findStreamedPartId(index);

    if (partId && !thinking.empty())
        actions.push_back(ahp::makeAction(
            ahp::ChatReasoningAction {turnId, *partId, thinking, {}, {}}));
}

void ClaudeTurnTranslator::appendStreamedToolInput(std::vector<ahp::Action>& actions,
                                                   std::int64_t index,
                                                   const std::string& partialJson)
{
    auto toolCall = toolCallIdsByBlockIndex.find(index);

    if (toolCall == toolCallIdsByBlockIndex.end())
        return;

    auto toolDelta = ahp::ChatToolCallDeltaAction {};
    toolDelta.turnId = turnId;
    toolDelta.toolCallId = toolCall->second;
    toolDelta.content = partialJson;
    actions.push_back(ahp::makeAction(toolDelta));
}

std::vector<ahp::Action> ClaudeTurnTranslator::translateStreamEvent(
    const claudecli::StreamEventMessage& message)
{
    auto actions = std::vector<ahp::Action> {};

    if (isCancelled || !isMainThread(message.parentToolUseId))
        return actions;

    const auto& event = message.event;
    auto index = event.index.value_or(0);

    if (event.type == "message_start")
    {
        partIdsByBlockIndex.clear();
        toolCallIdsByBlockIndex.clear();
    }
    else if (event.type == "content_block_start" && event.contentBlock)
    {
        translateBlockStart(actions, index, *event.contentBlock);
    }
    else if (event.type == "content_block_delta" && event.delta)
    {
        translateBlockDelta(actions, index, *event.delta);
    }

    return actions;
}

std::vector<ahp::Action> ClaudeTurnTranslator::translateAssistant(
    const claudecli::AssistantMessage& message)
{
    auto actions = std::vector<ahp::Action> {};

    if (isCancelled)
        return actions;

    auto takesUnstreamedText =
        !hasStreamedText && isMainThread(message.parentToolUseId);

    for (const auto& block: message.message.content)
    {
        auto text = block.text.value_or("");

        if (takesUnstreamedText && block.type == "text" && !text.empty())
            addTextPart(actions, text);

        if (block.type == "tool_use" && block.id)
            readyToolCall(actions, *block.id, block);
    }

    return actions;
}

void ClaudeTurnTranslator::readyToolCall(std::vector<ahp::Action>& actions,
                                         const std::string& toolCallId,
                                         const claudecli::ContentBlock& block)
{
    auto toolName = block.name.value_or("tool");
    startToolCall(actions, toolCallId, toolName);
    auto& progress = toolCalls[toolCallId];

    if (progress.isReady)
        return;

    progress.isReady = true;
    auto ready = ahp::ChatToolCallReadyAction {};
    ready.turnId = turnId;
    ready.toolCallId = toolCallId;
    ready.invocationMessage = makeText(describeToolCall(toolName, block.input));
    ready.toolInput = makeText(Miro::Json::print(block.input));
    ready.confirmed = std::string {ahp::ToolCallConfirmationReason::notNeeded};
    actions.push_back(ahp::makeAction(ready));
}

std::vector<ahp::Action>
    ClaudeTurnTranslator::translateUser(const claudecli::UserMessage& message)
{
    auto actions = std::vector<ahp::Action> {};

    if (isCancelled || !message.message.content.isArray())
        return actions;

    for (const auto& block: message.message.content.asArray())
    {
        if (jsonfields::readStringField(block, "type") != "tool_result")
            continue;

        auto toolCallId = jsonfields::readStringField(block, "tool_use_id");
        auto found = toolCalls.find(toolCallId);

        if (found == toolCalls.end() || found->second.isFinished)
            continue;

        found->second.isFinished = true;
        pendingToolCalls.erase(toolCallId);

        if (found->second.isDenied)
            continue;

        actions.push_back(ahp::makeAction(makeToolCallCompletion(
            turnId, toolCallId, found->second.toolName, block)));
    }

    return actions;
}

std::vector<ahp::Action>
    ClaudeTurnTranslator::translateResult(const claudecli::ResultMessage& message)
{
    auto actions = std::vector<ahp::Action> {};
    isEnded = true;

    if (isCancelled)
        return actions;

    actions.push_back(
        ahp::makeAction(ahp::ChatUsageAction {turnId, makeUsage(message)}));
    auto duration = message.durationMs.value_or(0);

    if (!message.isError)
    {
        actions.push_back(
            ahp::makeAction(ahp::ChatTurnCompleteAction {turnId, duration}));
        return actions;
    }

    auto errorPart = ahp::ErrorResponsePart {};
    errorPart.error.errorType = message.subtype;
    errorPart.error.message = describeResultError(message);
    auto error = ahp::ChatErrorAction {};
    error.turnId = turnId;
    error.duration = duration;
    error.part.value = errorPart;
    actions.push_back(ahp::makeAction(error));
    return actions;
}

std::vector<ahp::Action> ClaudeTurnTranslator::translatePermissionRequest(
    const claudecli::CanUseToolRequest& request)
{
    auto actions = std::vector<ahp::Action> {};

    if (isEnded || isCancelled || !request.toolUseId)
        return actions;

    auto toolCallId = *request.toolUseId;
    startToolCall(actions, toolCallId, request.toolName);
    toolCalls[toolCallId].isReady = true;
    pendingToolCalls.insert(toolCallId);

    auto description = describeToolCall(request.toolName, request.input);
    auto ready = ahp::ChatToolCallReadyAction {};
    ready.turnId = turnId;
    ready.toolCallId = toolCallId;
    ready.invocationMessage = makeText(description);
    ready.toolInput = makeText(Miro::Json::print(request.input));
    ready.confirmationTitle =
        makeText(request.title.value_or("Allow " + description + "?"));
    actions.push_back(ahp::makeAction(ready));
    return actions;
}

void ClaudeTurnTranslator::noteToolCallAnswered(const std::string& toolCallId,
                                                bool wasApproved)
{
    pendingToolCalls.erase(toolCallId);

    if (!wasApproved)
        toolCalls[toolCallId].isDenied = true;
}

void ClaudeTurnTranslator::noteTurnCancelled()
{
    isCancelled = true;
    pendingToolCalls.clear();
}

bool ClaudeTurnTranslator::hasEnded() const
{
    return isEnded;
}

const std::string& ClaudeTurnTranslator::getTurnId() const
{
    return turnId;
}

const std::set<std::string>& ClaudeTurnTranslator::getPendingToolCalls() const
{
    return pendingToolCalls;
}
} // namespace claudehost
