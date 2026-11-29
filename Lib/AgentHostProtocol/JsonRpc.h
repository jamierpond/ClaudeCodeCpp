#pragma once

#include <Miro/Reflect.h>

#include <optional>
#include <string>
#include <string_view>

namespace ahp
{
// JSON-RPC 2.0 framing: one complete message per string, as a WebSocket text
// frame or one line of a line-delimited stream carries it.

enum class IncomingMessageKind
{
    request,
    notification,
    response,
    invalid
};

struct RpcError
{
    int code = 0;
    std::string message;
    Miro::Omittable<Miro::JSON> data;

    MIRO_REFLECT(code, message, data)
};

struct IncomingMessage
{
    IncomingMessageKind kind = IncomingMessageKind::invalid;
    Miro::JSON id;
    std::string method;

    // Object members that are null are removed: TypeScript peers leave an
    // undefined member out, and test fixtures spell it null.
    Miro::JSON params;

    Miro::JSON result;
    std::optional<RpcError> error;

    // Why the message is invalid, for the parse error response.
    std::string problem;
};

IncomingMessage parseIncomingMessage(std::string_view text);

Miro::JSON removeNullMembers(const Miro::JSON& value);

std::string formatRequest(std::int64_t id,
                          std::string_view method,
                          const Miro::JSON& params);
std::string formatNotification(std::string_view method, const Miro::JSON& params);
std::string formatResult(const Miro::JSON& id, const Miro::JSON& result);
std::string formatError(const Miro::JSON& id, const RpcError& error);

template <typename Params>
std::string formatNotificationOf(std::string_view method, const Params& params)
{
    return formatNotification(method, Miro::toJSON(params));
}

// Loads `value` into a fresh T; nullopt when it does not fit T's shape.
template <typename T>
std::optional<T> readJsonAs(const Miro::JSON& value)
{
    try
    {
        auto loaded = T {};
        Miro::fromJSON(loaded, value);
        return loaded;
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}
} // namespace ahp
