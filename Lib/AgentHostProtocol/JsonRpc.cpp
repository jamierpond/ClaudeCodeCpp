#include "JsonRpc.h"

namespace ahp
{
namespace
{
constexpr auto versionKey = "jsonrpc";
constexpr auto versionValue = "2.0";

Miro::JSON makeEnvelope()
{
    auto envelope = Miro::Json::Object {};
    envelope[versionKey] = Miro::JSON {std::string {versionValue}};
    return Miro::JSON {std::move(envelope)};
}

std::optional<Miro::JSON> findMember(const Miro::Json::Object& object,
                                     const std::string& key)
{
    auto found = object.find(key);

    if (found == object.end())
        return std::nullopt;

    return found->second;
}

IncomingMessage makeInvalidMessage(std::string problem)
{
    auto message = IncomingMessage {};
    message.problem = std::move(problem);
    return message;
}

IncomingMessage readObjectMessage(const Miro::Json::Object& object)
{
    auto message = IncomingMessage {};
    auto id = findMember(object, "id");
    auto method = findMember(object, "method");

    if (auto params = findMember(object, "params"))
        message.params = removeNullMembers(*params);

    if (id)
        message.id = *id;

    if (method)
    {
        if (!method->isString())
            return makeInvalidMessage("method is not a string");

        message.method = method->asString();
        message.kind = IncomingMessageKind::notification;

        if (id && !id->isNull())
            message.kind = IncomingMessageKind::request;

        return message;
    }

    if (!id)
        return makeInvalidMessage("a message needs a method or an id");

    message.kind = IncomingMessageKind::response;

    if (auto result = findMember(object, "result"))
        message.result = *result;

    if (auto error = findMember(object, "error"))
    {
        auto readError = RpcError {};
        Miro::fromJSON(readError, *error);
        message.error = readError;
    }

    return message;
}
} // namespace

Miro::JSON removeNullMembers(const Miro::JSON& value)
{
    if (value.isObject())
    {
        auto cleaned = Miro::Json::Object {};

        for (const auto& [key, member]: value.asObject())
        {
            if (!member.isNull())
                cleaned[key] = removeNullMembers(member);
        }

        return Miro::JSON {std::move(cleaned)};
    }

    if (value.isArray())
    {
        auto cleaned = Miro::Json::Array {};

        for (const auto& element: value.asArray())
            cleaned.push_back(removeNullMembers(element));

        return Miro::JSON {std::move(cleaned)};
    }

    return value;
}

IncomingMessage parseIncomingMessage(std::string_view text)
{
    try
    {
        auto value = Miro::Json::parse(std::string {text});

        if (!value.isObject())
            return makeInvalidMessage("the message is not a JSON object");

        return readObjectMessage(value.asObject());
    }
    catch (const std::exception& error)
    {
        return makeInvalidMessage(error.what());
    }
}

std::string
    formatRequest(std::int64_t id, std::string_view method, const Miro::JSON& params)
{
    auto envelope = makeEnvelope();
    auto& object = envelope.toObject();
    object["id"] = Miro::JSON {id};
    object["method"] = Miro::JSON {std::string {method}};
    object["params"] = params;
    return Miro::Json::print(envelope);
}

std::string formatNotification(std::string_view method, const Miro::JSON& params)
{
    auto envelope = makeEnvelope();
    auto& object = envelope.toObject();
    object["method"] = Miro::JSON {std::string {method}};
    object["params"] = params;
    return Miro::Json::print(envelope);
}

std::string formatResult(const Miro::JSON& id, const Miro::JSON& result)
{
    auto envelope = makeEnvelope();
    auto& object = envelope.toObject();
    object["id"] = id;
    object["result"] = result;
    return Miro::Json::print(envelope);
}

std::string formatError(const Miro::JSON& id, const RpcError& error)
{
    auto envelope = makeEnvelope();
    auto& object = envelope.toObject();
    object["id"] = id;
    object["error"] = Miro::toJSON(error);
    return Miro::Json::print(envelope);
}
} // namespace ahp
