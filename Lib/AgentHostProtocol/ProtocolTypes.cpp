#include "ProtocolTypes.h"

namespace ahp
{
bool isModelledActionType(std::string_view type)
{
    auto action = Action {};
    auto isModelled = false;

    auto checkAlternative = [&]<typename Alternative>()
    {
        if (type == Alternative::miroTag)
            isModelled = true;
    };

    [&]<typename... Alternatives>(std::variant<Alternatives...>&)
    { (checkAlternative.template operator()<Alternatives>(), ...); }(action.value);

    return isModelled;
}

bool isSessionUri(std::string_view uri)
{
    return uri.starts_with(ChannelUris::sessionScheme);
}

bool isChatUri(std::string_view uri)
{
    return uri.starts_with(ChannelUris::chatScheme);
}

std::string readActionTypeName(const Miro::JSON& action)
{
    if (!action.isObject())
        return {};

    auto found = action.asObject().find("type");

    if (found == action.asObject().end() || !found->second.isString())
        return {};

    return found->second.asString();
}
} // namespace ahp
