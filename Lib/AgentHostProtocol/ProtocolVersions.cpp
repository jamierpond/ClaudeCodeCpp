#include "ProtocolVersions.h"

#include <array>
#include <charconv>
#include <string_view>

namespace ahp
{
namespace
{
constexpr auto compatibleMajorVersion = 1;
constexpr auto versionPartCount = std::size_t {3};

using VersionParts = std::array<int, versionPartCount>;

bool isWellFormedNumber(std::string_view text)
{
    if (text.empty())
        return false;

    if (text.size() > 1 && text.front() == '0')
        return false;

    for (auto character: text)
    {
        if (character < '0' || character > '9')
            return false;
    }

    return true;
}

std::optional<VersionParts> parseVersion(std::string_view version)
{
    auto parts = VersionParts {};

    for (auto index = std::size_t {0}; index < versionPartCount; ++index)
    {
        auto isLast = index + 1 == versionPartCount;
        auto end = isLast ? version.size() : version.find('.');

        if (end == std::string_view::npos)
            return std::nullopt;

        auto number = version.substr(0, end);

        if (!isWellFormedNumber(number))
            return std::nullopt;

        std::from_chars(number.data(), number.data() + number.size(), parts[index]);
        version.remove_prefix(isLast ? end : end + 1);
    }

    return parts;
}
} // namespace

std::vector<std::string> getSupportedProtocolVersions()
{
    return {"1.0.0"};
}

std::optional<std::string>
    negotiateProtocolVersion(const std::vector<std::string>& offeredVersions)
{
    auto selected = std::optional<std::string> {};
    auto selectedParts = VersionParts {};

    for (const auto& offered: offeredVersions)
    {
        auto parts = parseVersion(offered);

        if (!parts)
            return std::nullopt;

        if ((*parts)[0] != compatibleMajorVersion)
            continue;

        if (!selected || *parts > selectedParts)
        {
            selected = offered;
            selectedParts = *parts;
        }
    }

    return selected;
}
} // namespace ahp
