#include "JsonFields.h"

namespace jsonfields
{
const Miro::JSON& readField(const Miro::JSON& value, std::string_view key)
{
    static const auto missing = Miro::JSON {};

    if (!value.isObject())
        return missing;

    auto field = Miro::Json::find(value.asObject(), key);

    if (field == nullptr)
        return missing;

    return *field;
}

bool hasField(const Miro::JSON& value, std::string_view key)
{
    return value.isObject() && Miro::Json::find(value.asObject(), key) != nullptr;
}

std::string readStringField(const Miro::JSON& value, std::string_view key)
{
    const auto& field = readField(value, key);

    if (!field.isString())
        return {};

    return field.asString();
}

std::string readFirstStringInArray(const Miro::JSON& value, std::string_view key)
{
    const auto& field = readField(value, key);

    if (!field.isArray() || field.asArray().empty())
        return {};

    const auto& first = field.asArray()[0];

    if (!first.isString())
        return {};

    return first.asString();
}
} // namespace jsonfields
