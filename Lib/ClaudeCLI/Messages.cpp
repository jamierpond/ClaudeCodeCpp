#include "Messages.h"

#include <array>
#include <exception>
#include <utility>

namespace claudecli
{
namespace
{
constexpr auto resultSubtypes =
    std::array<std::pair<ResultSubtype, std::string_view>, 5> {{
        {ResultSubtype::success, "success"},
        {ResultSubtype::errorMaxTurns, "error_max_turns"},
        {ResultSubtype::errorMaxBudgetUsd, "error_max_budget_usd"},
        {ResultSubtype::errorDuringExecution, "error_during_execution"},
        {ResultSubtype::errorMaxStructuredOutputRetries,
         "error_max_structured_output_retries"},
    }};

std::string readStringField(const Miro::JSON& value, std::string_view key)
{
    if (!value.isObject())
        return {};

    auto field = Miro::Json::find(value.asObject(), key);

    if (field == nullptr || !field->isString())
        return {};

    return field->asString();
}

const Miro::JSON& readObjectField(const Miro::JSON& value, std::string_view key)
{
    static const auto missing = Miro::JSON {};

    if (!value.isObject())
        return missing;

    auto field = Miro::Json::find(value.asObject(), key);

    if (field == nullptr)
        return missing;

    return *field;
}

template <typename Reflected>
Reflected readReflected(const Miro::JSON& value)
{
    auto reflected = Reflected {};
    Miro::fromJSON(reflected, value);
    reflected.raw = value;
    return reflected;
}

template <typename Request>
Request readRequest(const Miro::JSON& request)
{
    auto reflected = Request {};
    Miro::fromJSON(reflected, request);
    return reflected;
}

InboundControlRequest readInboundControlRequest(const std::string& subtype,
                                                const Miro::JSON& request)
{
    if (subtype == "can_use_tool")
        return readRequest<CanUseToolRequest>(request);

    if (subtype == "hook_callback")
        return readRequest<HookCallbackRequest>(request);

    if (subtype == "mcp_message")
        return readRequest<McpMessageRequest>(request);

    if (subtype == "elicitation")
        return readRequest<ElicitationRequest>(request);

    return UnknownControlRequest {subtype};
}

ControlRequestMessage readControlRequest(const Miro::JSON& value)
{
    auto message = ControlRequestMessage {};
    message.requestId = readStringField(value, "request_id");
    const auto& request = readObjectField(value, "request");
    message.subtype = readStringField(request, "subtype");
    message.request = readInboundControlRequest(message.subtype, request);
    message.raw = value;
    return message;
}

Message readSystemMessage(const Miro::JSON& value)
{
    auto subtype = readStringField(value, "subtype");

    if (subtype == "init")
        return readReflected<SystemInitMessage>(value);

    if (subtype == "compact_boundary")
        return readReflected<SystemCompactBoundaryMessage>(value);

    if (subtype == "status")
        return readReflected<SystemStatusMessage>(value);

    if (subtype == "hook_started" || subtype == "hook_progress"
        || subtype == "hook_response")
    {
        return readReflected<HookEventMessage>(value);
    }

    if (subtype == "api_retry")
        return readReflected<ApiRetryMessage>(value);

    if (subtype == "thinking_tokens")
        return readReflected<ThinkingTokensMessage>(value);

    if (subtype == "plugin_install")
        return readReflected<PluginInstallMessage>(value);

    if (subtype == "elicitation_complete")
        return readReflected<ElicitationCompleteMessage>(value);

    return readReflected<SystemMessage>(value);
}

Message readTypedMessage(const std::string& type, const Miro::JSON& value)
{
    if (type == "system")
        return readSystemMessage(value);

    if (type == "assistant")
        return readReflected<AssistantMessage>(value);

    if (type == "user")
        return readReflected<UserMessage>(value);

    if (type == "result")
        return readReflected<ResultMessage>(value);

    if (type == "stream_event")
        return readReflected<StreamEventMessage>(value);

    if (type == "rate_limit_event")
        return readReflected<RateLimitEventMessage>(value);

    if (type == "control_request")
        return readControlRequest(value);

    if (type == "control_response")
        return readReflected<ControlResponseMessage>(value);

    if (type == "control_cancel_request")
        return readReflected<ControlCancelRequestMessage>(value);

    if (type == "tool_progress")
        return readReflected<ToolProgressMessage>(value);

    if (type == "tool_use_summary")
        return readReflected<ToolUseSummaryMessage>(value);

    if (type == "prompt_suggestion")
        return readReflected<PromptSuggestionMessage>(value);

    if (type == "auth_status")
        return readReflected<AuthStatusMessage>(value);

    if (type == "keep_alive")
        return KeepAliveMessage {value};

    return UnknownMessage {type, {}, value};
}

struct MessageTypeNameVisitor
{
    std::string_view operator()(const SystemInitMessage&) const
    {
        return "system/init";
    }

    std::string_view operator()(const SystemCompactBoundaryMessage&) const
    {
        return "system/compact_boundary";
    }

    std::string_view operator()(const SystemStatusMessage&) const
    {
        return "system/status";
    }

    std::string_view operator()(const HookEventMessage&) const
    {
        return "system/hook";
    }

    std::string_view operator()(const ApiRetryMessage&) const
    {
        return "system/api_retry";
    }

    std::string_view operator()(const ThinkingTokensMessage&) const
    {
        return "system/thinking_tokens";
    }

    std::string_view operator()(const PluginInstallMessage&) const
    {
        return "system/plugin_install";
    }

    std::string_view operator()(const ElicitationCompleteMessage&) const
    {
        return "system/elicitation_complete";
    }

    std::string_view operator()(const SystemMessage&) const { return "system"; }
    std::string_view operator()(const AssistantMessage&) const
    {
        return "assistant";
    }
    std::string_view operator()(const UserMessage&) const { return "user"; }
    std::string_view operator()(const ResultMessage&) const { return "result"; }

    std::string_view operator()(const StreamEventMessage&) const
    {
        return "stream_event";
    }

    std::string_view operator()(const RateLimitEventMessage&) const
    {
        return "rate_limit_event";
    }

    std::string_view operator()(const ControlRequestMessage&) const
    {
        return "control_request";
    }

    std::string_view operator()(const ControlResponseMessage&) const
    {
        return "control_response";
    }

    std::string_view operator()(const ControlCancelRequestMessage&) const
    {
        return "control_cancel_request";
    }

    std::string_view operator()(const ToolProgressMessage&) const
    {
        return "tool_progress";
    }

    std::string_view operator()(const ToolUseSummaryMessage&) const
    {
        return "tool_use_summary";
    }

    std::string_view operator()(const PromptSuggestionMessage&) const
    {
        return "prompt_suggestion";
    }

    std::string_view operator()(const AuthStatusMessage&) const
    {
        return "auth_status";
    }
    std::string_view operator()(const KeepAliveMessage&) const
    {
        return "keep_alive";
    }
    std::string_view operator()(const UnknownMessage&) const { return "unknown"; }
};
} // namespace

ResultSubtype getResultSubtype(const ResultMessage& message)
{
    for (const auto& [subtype, spelling]: resultSubtypes)
    {
        if (message.subtype == spelling)
            return subtype;
    }

    return ResultSubtype::unknown;
}

bool isSuccessfulResponse(const ControlResponseMessage& message)
{
    return message.response.subtype == "success";
}

Message parseMessage(const Miro::JSON& value)
{
    auto type = readStringField(value, "type");

    try
    {
        return readTypedMessage(type, value);
    }
    catch (const std::exception& error)
    {
        return UnknownMessage {type, error.what(), value};
    }
}

Message parseMessageLine(std::string_view line)
{
    try
    {
        return parseMessage(Miro::Json::parse(line));
    }
    catch (const std::exception& error)
    {
        return UnknownMessage {{}, error.what(), Miro::JSON {std::string {line}}};
    }
}

const Miro::JSON& getRawMessage(const Message& message)
{
    return std::visit([](const auto& alternative) -> const Miro::JSON&
                      { return alternative.raw; },
                      message);
}

std::string_view getMessageTypeName(const Message& message)
{
    return std::visit(MessageTypeNameVisitor {}, message);
}
} // namespace claudecli
