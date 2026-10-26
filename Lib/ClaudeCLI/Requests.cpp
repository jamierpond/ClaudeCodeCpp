#include "Requests.h"

#include <JsonFields.h>

#include <eacp/Core/Utils/Random.h>

namespace claudecli
{
namespace Json = Miro::Json;

namespace
{
constexpr auto lineEnd = '\n';
constexpr auto requestIdSuffixDigits = 8;
constexpr auto hexadecimalDigits = std::string_view {"0123456789abcdef"};
constexpr auto methodNotFoundError = 32601;

Json::Value makeContentBlockValue(const OutgoingContent& content)
{
    if (auto text = std::get_if<TextBlock>(&content))
        return Json::Object {{"type", "text"}, {"text", text->text}};

    if (auto image = std::get_if<ImageBlock>(&content))
    {
        auto source = Json::Object {{"type", "base64"},
                                    {"media_type", image->mediaType},
                                    {"data", image->base64Data}};
        return Json::Object {{"type", "image"}, {"source", std::move(source)}};
    }

    return std::get<Miro::JSON>(content);
}

std::string formatLine(const Json::Value& value)
{
    return Json::print(value) + lineEnd;
}

template <typename Request>
Json::Value reflectRequestFields(const Request& request)
{
    if constexpr (Miro::Reflectable<Request>)
        return Miro::toJSON(request);
    else
        return Json::Object {};
}

struct ControlRequestBodyVisitor
{
    template <typename Request>
    Json::Value operator()(const Request& request) const
    {
        auto body = reflectRequestFields(request);
        body.toObject()["subtype"] = std::string {Request::subtype};
        return body;
    }

    Json::Value operator()(const CustomControlRequest& request) const
    {
        auto body = Json::Value {request.fields};
        body.toObject()["subtype"] = request.subtype;
        return body;
    }
};

struct ControlRequestSubtypeVisitor
{
    template <typename Request>
    std::string operator()(const Request&) const
    {
        return std::string {Request::subtype};
    }

    std::string operator()(const CustomControlRequest& request) const
    {
        return request.subtype;
    }
};
} // namespace

std::string makeRequestId(int counter)
{
    static auto random = eacp::Random {};
    // eacp::Random draws from [min, max), so the digit count is the bound.
    auto digitCount = static_cast<int>(hexadecimalDigits.size());
    auto suffix = std::string {};

    for (auto digit = 0; digit < requestIdSuffixDigits; ++digit)
    {
        auto index = static_cast<std::size_t>(random.get(0, digitCount));
        suffix += hexadecimalDigits[index];
    }

    return "req_" + std::to_string(counter) + "_" + suffix;
}

OutgoingUserMessage makeTextUserMessage(std::string text)
{
    auto message = OutgoingUserMessage {};
    message.text = std::move(text);
    return message;
}

std::string formatUserMessageLine(const OutgoingUserMessage& message)
{
    auto content = Json::Value {message.text};

    if (!message.content.empty())
    {
        auto blocks = Json::Array {};

        for (const auto& block: message.content)
            blocks.push_back(makeContentBlockValue(block));

        content = std::move(blocks);
    }

    auto line = Json::Object {
        {"type", "user"},
        {"message",
         Json::Object {{"role", "user"}, {"content", std::move(content)}}}};

    if (message.parentToolUseId)
        line["parent_tool_use_id"] = *message.parentToolUseId;

    if (message.sessionId)
        line["session_id"] = *message.sessionId;

    return formatLine(line);
}

std::string getControlRequestSubtype(const ControlRequest& request)
{
    return std::visit(ControlRequestSubtypeVisitor {}, request);
}

Miro::JSON makeControlRequestBody(const ControlRequest& request)
{
    return std::visit(ControlRequestBodyVisitor {}, request);
}

std::string formatControlRequestLine(const std::string& requestId,
                                     const ControlRequest& request)
{
    auto line = Json::Object {{"type", "control_request"},
                              {"request_id", requestId},
                              {"request", makeControlRequestBody(request)}};
    return formatLine(line);
}

Miro::JSON makePermissionResponseBody(const PermissionDecision& decision,
                                      const CanUseToolRequest& request)
{
    if (auto deny = std::get_if<PermissionDeny>(&decision))
    {
        auto body = Json::Object {{"behavior", "deny"}, {"message", deny->message}};

        if (deny->interrupt)
            body["interrupt"] = true;

        return body;
    }

    const auto& allow = std::get<PermissionAllow>(decision);
    auto body =
        Json::Object {{"behavior", "allow"},
                      {"updatedInput", allow.updatedInput.value_or(request.input)}};

    if (allow.updatedPermissions)
        body["updatedPermissions"] = *allow.updatedPermissions;

    return body;
}

Miro::JSON makeElicitationResponseBody(const ElicitationResponse& response)
{
    auto body = Json::Object {{"action", response.action}};

    if (response.content)
        body["content"] = *response.content;

    return body;
}

Miro::JSON makeUnhandledMcpResponseBody(const McpMessageRequest& request)
{
    auto reply = Json::Object {{"jsonrpc", "2.0"}};
    auto hasId = jsonfields::hasField(request.message, "id");

    if (!hasId)
    {
        reply["result"] = Json::Object {};
        return Json::Object {{"mcp_response", std::move(reply)}};
    }

    reply["id"] = request.message["id"];
    reply["error"] =
        Json::Object {{"code", -methodNotFoundError},
                      {"message", "No MCP server named " + request.serverName}};
    return Json::Object {{"mcp_response", std::move(reply)}};
}

std::string formatSuccessResponseLine(const std::string& requestId,
                                      const Miro::JSON& response)
{
    auto payload = Json::Object {
        {"subtype", "success"}, {"request_id", requestId}, {"response", response}};
    return formatLine(Json::Object {{"type", "control_response"},
                                    {"response", std::move(payload)}});
}

std::string formatErrorResponseLine(const std::string& requestId,
                                    const std::string& error)
{
    auto payload = Json::Object {
        {"subtype", "error"}, {"request_id", requestId}, {"error", error}};
    return formatLine(Json::Object {{"type", "control_response"},
                                    {"response", std::move(payload)}});
}
} // namespace claudecli
