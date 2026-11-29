#include "FileUris.h"

#include <cctype>

namespace claudehost
{
namespace
{
constexpr auto fileScheme = std::string_view {"file://"};
constexpr auto hexDigits = std::string_view {"0123456789ABCDEF"};
constexpr auto hexRadix = 16;
constexpr auto nibbleBits = 4;
constexpr auto lowNibbleMask = 0x0F;

bool isAsciiLetter(char character)
{
    return (character >= 'a' && character <= 'z')
           || (character >= 'A' && character <= 'Z');
}

bool isUnreserved(char character)
{
    constexpr auto unreservedPunctuation = std::string_view {"-._~/:"};
    auto isDigit = character >= '0' && character <= '9';
    return isAsciiLetter(character) || isDigit
           || unreservedPunctuation.find(character) != std::string_view::npos;
}

bool startsWithDriveLetter(std::string_view path)
{
    return path.size() >= 2 && isAsciiLetter(path[0]) && path[1] == ':';
}

int readHexDigit(char character)
{
    auto position = hexDigits.find(static_cast<char>(std::toupper(character)));

    if (position == std::string_view::npos)
        return -1;

    return static_cast<int>(position);
}
bool hasPercentEscapeAt(std::string_view text, std::size_t index)
{
    return text[index] == '%' && index + 2 < text.size()
           && readHexDigit(text[index + 1]) >= 0
           && readHexDigit(text[index + 2]) >= 0;
}

std::string decodePercentEscapes(std::string_view text)
{
    auto decoded = std::string {};

    for (auto index = std::size_t {0}; index < text.size(); ++index)
    {
        if (!hasPercentEscapeAt(text, index))
        {
            decoded += text[index];
            continue;
        }

        auto value =
            readHexDigit(text[index + 1]) * hexRadix + readHexDigit(text[index + 2]);
        decoded += static_cast<char>(value);
        index += 2;
    }

    return decoded;
}
} // namespace

std::string makeFileUri(std::string_view path)
{
    auto normalised = std::string {path};

    for (auto& character: normalised)
    {
        if (character == '\\')
            character = '/';
    }

    if (startsWithDriveLetter(normalised))
        normalised = "/" + normalised;

    auto uri = std::string {fileScheme};

    for (auto character: normalised)
    {
        if (isUnreserved(character))
        {
            uri += character;
            continue;
        }

        auto byte = static_cast<unsigned char>(character);
        uri += '%';
        uri += hexDigits[byte >> nibbleBits];
        uri += hexDigits[byte & lowNibbleMask];
    }

    return uri;
}

std::optional<std::string> readFilePathFromUri(std::string_view uri)
{
    if (!uri.starts_with(fileScheme))
        return std::nullopt;

    uri.remove_prefix(fileScheme.size());

    if (auto slash = uri.find('/'); slash != std::string_view::npos)
        uri.remove_prefix(slash);

    auto path = decodePercentEscapes(uri);

    if (path.size() > 1 && path[0] == '/'
        && startsWithDriveLetter(std::string_view {path}.substr(1)))
        path.erase(0, 1);

    return path;
}

std::string getLastPathComponent(std::string_view path)
{
    while (path.size() > 1 && (path.back() == '/' || path.back() == '\\'))
        path.remove_suffix(1);

    auto separator = path.find_last_of("/\\");

    if (separator == std::string_view::npos)
        return std::string {path};

    return std::string {path.substr(separator + 1)};
}
} // namespace claudehost
