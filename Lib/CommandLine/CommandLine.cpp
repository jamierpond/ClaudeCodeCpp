#include "CommandLine.h"

namespace commandline
{
std::vector<std::string>
    renderPassthroughAndPositionals(bool isCommander,
                                    const std::vector<std::string>& passthrough,
                                    const std::vector<std::string>& positionals,
                                    bool hasOpenEndedOption)
{
    auto arguments = passthrough;

    if (positionals.empty())
        return arguments;

    auto hasOptionLikePositional = false;

    for (const auto& positional: positionals)
    {
        hasOptionLikePositional =
            hasOptionLikePositional || looksLikeOption(positional);
    }

    if (isCommander && (hasOptionLikePositional || hasOpenEndedOption))
        arguments.emplace_back("--");

    for (const auto& positional: positionals)
        arguments.push_back(positional);

    return arguments;
}

OptionTokenParts splitLongOption(const std::string& argument)
{
    auto equals = argument.find('=');

    if (equals == std::string::npos)
        return {argument, std::nullopt};

    return {argument.substr(0, equals), argument.substr(equals + 1)};
}
} // namespace commandline
