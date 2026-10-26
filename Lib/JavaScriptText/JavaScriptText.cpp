#include "JavaScriptText.h"

#include <eacp/Core/Utils/Strings.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace javascripttext
{
namespace
{
constexpr auto largestDecimalExponent = 21;
constexpr auto smallestDecimalExponent = -6;
constexpr auto maximumSignificantDigits = 17;
constexpr auto formatBufferSize = 64;
constexpr auto escapedCharacterLength = std::size_t {2};
constexpr auto hashMultiplierShift = 5U;
constexpr auto digitAlphabet =
    std::string_view {"0123456789abcdefghijklmnopqrstuvwxyz"};
constexpr auto firstSupplementaryCodePoint = char32_t {0x10000};
constexpr auto highSurrogateBase = char32_t {0xD800};
constexpr auto lowSurrogateBase = char32_t {0xDC00};
constexpr auto surrogatePayloadBits = 10U;
constexpr auto surrogatePayloadMask = char32_t {0x3FF};

// Index just past the JSON string that opens at `start`.
std::size_t skipJsonString(std::string_view text, std::size_t start)
{
    auto index = start + 1;

    while (index < text.size() && text[index] != '"')
    {
        if (text[index] == '\\')
            index += escapedCharacterLength;
        else
            ++index;
    }

    return index + 1;
}

// Index just past the JSON value that starts at `start`.
std::size_t skipJsonValue(std::string_view text, std::size_t start)
{
    auto depth = 0;
    auto index = start;

    while (index < text.size())
    {
        auto character = text[index];

        if (character == '"')
        {
            index = skipJsonString(text, index);

            if (depth == 0)
                return index;

            continue;
        }

        if (character == '{' || character == '[')
            ++depth;

        if (character == '}' || character == ']')
        {
            if (depth == 0)
                return index;

            --depth;

            if (depth == 0)
                return index + 1;
        }

        if (depth == 0 && character == ',')
            return index;

        ++index;
    }

    return index;
}

struct ScientificParts
{
    std::string digits;
    int decimalExponent = 0;
};

// The shortest digits that read back as `value`, and n such that
// value = 0.digits * 10^n, as ECMAScript's Number::toString defines them.
ScientificParts findShortestDigits(double value)
{
    auto buffer = std::array<char, formatBufferSize> {};

    for (auto precision = 0; precision < maximumSignificantDigits; ++precision)
    {
        std::snprintf(buffer.data(), buffer.size(), "%.*e", precision, value);

        if (std::strtod(buffer.data(), nullptr) == value)
            break;
    }

    auto text = std::string {buffer.data()};
    auto exponentAt = text.find('e');
    auto mantissa = text.substr(0, exponentAt);
    auto exponent = std::atoi(text.c_str() + exponentAt + 1);
    auto parts = ScientificParts {};

    for (auto character: mantissa)
    {
        if (character != '.')
            parts.digits += character;
    }

    while (parts.digits.size() > 1 && parts.digits.back() == '0')
        parts.digits.pop_back();

    parts.decimalExponent = exponent + 1;
    return parts;
}

std::string formatExponentForm(const ScientificParts& parts)
{
    auto exponent = parts.decimalExponent - 1;
    auto sign = exponent < 0 ? "-" : "+";
    auto text = parts.digits.substr(0, 1);

    if (parts.digits.size() > 1)
        text += "." + parts.digits.substr(1);

    return text + "e" + sign + std::to_string(std::abs(exponent));
}
} // namespace

std::string removeTopLevelMember(std::string_view objectText, std::string_view key)
{
    auto quotedKey = "\"" + std::string {key} + "\":";
    auto index = std::size_t {1};
    auto memberStart = std::size_t {1};

    while (index < objectText.size() && objectText[index] != '}')
    {
        memberStart = index;
        auto keyEnd = skipJsonString(objectText, index);
        auto valueEnd = skipJsonValue(objectText, keyEnd + 1);
        auto isWanted =
            objectText.substr(memberStart, keyEnd + 1 - memberStart) == quotedKey;

        if (isWanted)
        {
            auto removeFrom = memberStart;
            auto removeTo = valueEnd;

            if (removeTo < objectText.size() && objectText[removeTo] == ',')
                ++removeTo;
            else if (removeFrom > 1 && objectText[removeFrom - 1] == ',')
                --removeFrom;

            return std::string {objectText.substr(0, removeFrom)}
                   + std::string {objectText.substr(removeTo)};
        }

        index = valueEnd;

        if (index < objectText.size() && objectText[index] == ',')
            ++index;
    }

    return std::string {objectText};
}

std::string formatJavaScriptNumber(double value)
{
    if (value == 0.0)
        return "0";

    if (value < 0.0)
        return "-" + formatJavaScriptNumber(-value);

    auto parts = findShortestDigits(value);
    auto digitCount = static_cast<int>(parts.digits.size());
    auto exponent = parts.decimalExponent;

    if (digitCount <= exponent && exponent <= largestDecimalExponent)
    {
        return parts.digits
               + std::string(static_cast<std::size_t>(exponent - digitCount), '0');
    }

    if (0 < exponent && exponent <= largestDecimalExponent)
    {
        auto split = static_cast<std::size_t>(exponent);
        return parts.digits.substr(0, split) + "." + parts.digits.substr(split);
    }

    if (smallestDecimalExponent < exponent && exponent <= 0)
    {
        return "0." + std::string(static_cast<std::size_t>(-exponent), '0')
               + parts.digits;
    }

    return formatExponentForm(parts);
}

std::u16string convertToUtf16(std::string_view utf8)
{
    auto units = std::u16string {};

    for (auto wide: eacp::Strings::widen(utf8))
    {
        auto codePoint = static_cast<char32_t>(wide);

        if (codePoint < firstSupplementaryCodePoint)
        {
            units.push_back(static_cast<char16_t>(codePoint));
            continue;
        }

        auto offset = codePoint - firstSupplementaryCodePoint;
        auto high = highSurrogateBase + (offset >> surrogatePayloadBits);
        auto low = lowSurrogateBase + (offset & surrogatePayloadMask);
        units.push_back(static_cast<char16_t>(high));
        units.push_back(static_cast<char16_t>(low));
    }

    return units;
}

std::int32_t hashString(const std::u16string& units)
{
    auto hash = std::uint32_t {0};

    for (auto unit: units)
    {
        hash =
            (hash << hashMultiplierShift) - hash + static_cast<std::uint32_t>(unit);
    }

    return static_cast<std::int32_t>(hash);
}

std::string formatIntegerInBase(std::int64_t value, unsigned base)
{
    auto isNegative = value < 0;
    auto magnitude = std::uint64_t {};

    // -(value + 1) cannot overflow for the most negative value.
    if (isNegative)
    {
        auto belowMagnitude = -(value + 1);
        magnitude = static_cast<std::uint64_t>(belowMagnitude) + 1;
    }
    else
    {
        magnitude = static_cast<std::uint64_t>(value);
    }

    auto digits = std::string {};

    do
    {
        digits.insert(digits.begin(), digitAlphabet[magnitude % base]);
        magnitude /= base;
    } while (magnitude > 0);

    if (isNegative)
        digits.insert(digits.begin(), '-');

    return digits;
}
} // namespace javascripttext
