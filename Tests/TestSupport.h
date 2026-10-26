#pragma once

#include <eacp/Core/Utils/Files.h>

#include <string>
#include <string_view>
#include <vector>

namespace testsupport
{
inline std::string getGoldenPath(std::string_view name)
{
    return std::string {CLAUDECLI_GOLDEN_DIR} + "/" + std::string {name};
}

inline std::vector<std::string> splitIntoLines(std::string_view text)
{
    auto lines = std::vector<std::string> {};

    while (!text.empty())
    {
        auto newline = text.find('\n');
        lines.emplace_back(text.substr(0, newline));

        if (newline == std::string_view::npos)
            break;

        text.remove_prefix(newline + 1);
    }

    return lines;
}

inline std::vector<std::string> readGoldenLines(std::string_view name)
{
    return splitIntoLines(eacp::Files::readFile(getGoldenPath(name)));
}
} // namespace testsupport
