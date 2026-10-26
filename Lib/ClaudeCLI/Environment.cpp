#include "Environment.h"

#include <algorithm>

namespace claudecli
{
Environment parseEnvironmentBlock(const char* const* entries)
{
    auto environment = Environment {};

    for (auto entry = entries; *entry != nullptr; ++entry)
    {
        auto text = std::string_view {*entry};
        auto separator = text.find('=');

        if (separator == std::string_view::npos)
            continue;

        environment.push_back({std::string {text.substr(0, separator)},
                               std::string {text.substr(separator + 1)}});
    }

    return environment;
}

std::vector<std::string> formatEnvironmentEntries(const Environment& environment)
{
    auto entries = std::vector<std::string> {};
    entries.reserve(environment.size());

    for (const auto& variable: environment)
        entries.push_back(variable.name + "=" + variable.value);

    return entries;
}

std::string findEnvironmentValue(const Environment& environment,
                                 std::string_view name)
{
    for (const auto& variable: environment)
    {
        if (variable.name == name)
            return variable.value;
    }

    return {};
}

Environment removeEnvironmentVariables(const Environment& environment,
                                       const std::vector<std::string>& names)
{
    auto kept = Environment {};

    for (const auto& variable: environment)
    {
        auto isRemoved =
            std::find(names.begin(), names.end(), variable.name) != names.end();

        if (!isRemoved)
            kept.push_back(variable);
    }

    return kept;
}
} // namespace claudecli
