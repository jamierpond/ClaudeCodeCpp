#include "Sessions.h"

#include <eacp/Core/Utils/Files.h>

#include <algorithm>
#include <array>
#include <cstdint>

namespace claudecli
{
namespace
{
constexpr auto transcriptPattern = "*.jsonl";
constexpr auto replacementCharacter = '-';
constexpr auto longestPlainDirectoryName = std::size_t {200};
constexpr auto hashBase = 36U;
constexpr auto hashDigits =
    std::string_view {"0123456789abcdefghijklmnopqrstuvwxyz"};
constexpr auto hashMultiplierShift = 5U;
constexpr auto replacementCodePoint = char32_t {0xFFFD};
constexpr auto firstSupplementaryCodePoint = char32_t {0x10000};
constexpr auto highSurrogateBase = char32_t {0xD800};
constexpr auto lowSurrogateBase = char32_t {0xDC00};
constexpr auto surrogatePayloadBits = 10U;
constexpr auto surrogatePayloadMask = char32_t {0x3FF};
constexpr auto continuationMask = 0xC0U;
constexpr auto continuationMarker = 0x80U;
constexpr auto continuationPayloadMask = 0x3FU;
constexpr auto continuationPayloadBits = 6U;

struct Utf8LeadByte
{
    unsigned mask;
    unsigned marker;
    std::size_t length;
};

constexpr auto utf8LeadBytes = std::array<Utf8LeadByte, 4> {{
    {0x80U, 0x00U, 1},
    {0xE0U, 0xC0U, 2},
    {0xF0U, 0xE0U, 3},
    {0xF8U, 0xF0U, 4},
}};

bool isAsciiLetterOrDigit(char character)
{
    return (character >= 'a' && character <= 'z')
           || (character >= 'A' && character <= 'Z')
           || (character >= '0' && character <= '9');
}

bool isConversationRecord(const TranscriptRecord& record)
{
    return record.type == "user" || record.type == "assistant";
}

std::string joinTextBlocks(const Miro::Json::Array& blocks)
{
    auto text = std::string {};

    for (const auto& block: blocks)
    {
        if (!block.isObject())
            continue;

        auto type = Miro::Json::find(block.asObject(), "type");
        auto blockText = Miro::Json::find(block.asObject(), "text");

        if (type == nullptr || !type->isString() || type->asString() != "text")
            continue;

        if (blockText == nullptr || !blockText->isString())
            continue;

        if (!text.empty())
            text += '\n';

        text += blockText->asString();
    }

    return text;
}

// One code point from the front of `text`, U+FFFD for a malformed sequence,
// as the bytes of a path are decoded into a JavaScript string.
char32_t takeCodePoint(std::string_view& text)
{
    auto lead = static_cast<unsigned char>(text.front());

    for (const auto& form: utf8LeadBytes)
    {
        if ((lead & form.mask) != form.marker)
            continue;

        if (text.size() < form.length)
            break;

        auto codePoint = static_cast<char32_t>(lead & ~form.mask);

        for (std::size_t index = 1; index < form.length; ++index)
        {
            auto byte = static_cast<unsigned char>(text[index]);

            if ((byte & continuationMask) != continuationMarker)
            {
                text.remove_prefix(1);
                return replacementCodePoint;
            }

            codePoint = (codePoint << continuationPayloadBits)
                        | (byte & continuationPayloadMask);
        }

        text.remove_prefix(form.length);
        return codePoint;
    }

    text.remove_prefix(1);
    return replacementCodePoint;
}

// The UTF-16 code units JavaScript's string methods see.
std::u16string convertToUtf16(std::string_view text)
{
    auto units = std::u16string {};

    while (!text.empty())
    {
        auto codePoint = takeCodePoint(text);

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

// claude's `h = (h << 5) - h + charCodeAt(i) | 0` over UTF-16 units, then
// Math.abs(h).toString(36).
std::string hashProjectPath(const std::u16string& units)
{
    auto hash = std::uint32_t {0};

    for (auto unit: units)
    {
        hash =
            (hash << hashMultiplierShift) - hash + static_cast<std::uint32_t>(unit);
    }

    auto signedHash = static_cast<std::int32_t>(hash);
    auto magnitude =
        static_cast<std::uint64_t>(std::abs(static_cast<std::int64_t>(signedHash)));
    auto digits = std::string {};

    do
    {
        digits.insert(digits.begin(), hashDigits[magnitude % hashBase]);
        magnitude /= hashBase;
    } while (magnitude > 0);

    return digits;
}

std::string getSessionIdFromPath(const std::string& path)
{
    return eacp::FilePath {path}.stem();
}
} // namespace

std::string encodeProjectDirectoryName(std::string_view workingDirectory)
{
    auto units = convertToUtf16(workingDirectory);
    auto name = std::string {};

    for (auto unit: units)
    {
        auto isAscii = unit < continuationMarker;
        auto character = static_cast<char>(unit);

        if (isAscii && isAsciiLetterOrDigit(character))
            name += character;
        else
            name += replacementCharacter;
    }

    if (name.size() <= longestPlainDirectoryName)
        return name;

    return name.substr(0, longestPlainDirectoryName) + replacementCharacter
           + hashProjectPath(units);
}

std::string resolveClaudeConfigDirectory(const Environment& environment)
{
    auto configured = findEnvironmentValue(environment, "CLAUDE_CONFIG_DIR");

    if (!configured.empty())
        return configured;

    return findEnvironmentValue(environment, "HOME") + "/.claude";
}

std::string getProjectTranscriptDirectory(const std::string& configDirectory,
                                          std::string_view workingDirectory)
{
    return configDirectory + "/projects/"
           + encodeProjectDirectoryName(workingDirectory);
}

Transcript parseTranscript(std::string_view text)
{
    auto transcript = Transcript {};

    while (!text.empty())
    {
        auto newline = text.find('\n');
        auto line = text.substr(0, newline);
        if (newline == std::string_view::npos)
            text = {};
        else
            text.remove_prefix(newline + 1);

        if (line.empty())
            continue;

        try
        {
            auto value = Miro::Json::parse(line);
            auto record = TranscriptRecord {};
            Miro::fromJSON(record, value);
            record.raw = std::move(value);

            if (transcript.sessionId.empty() && record.sessionId)
                transcript.sessionId = *record.sessionId;

            transcript.records.push_back(std::move(record));
        }
        catch (const std::exception&)
        {
            ++transcript.unreadableLineCount;
        }
    }

    return transcript;
}

Transcript readTranscript(const std::string& path)
{
    auto transcript = parseTranscript(eacp::Files::readFile(path));
    transcript.path = path;

    if (transcript.sessionId.empty())
        transcript.sessionId = getSessionIdFromPath(path);

    return transcript;
}

std::string extractMessageText(const TranscriptRecord& record)
{
    if (!record.message.isObject())
        return {};

    auto content = Miro::Json::find(record.message.asObject(), "content");

    if (content == nullptr)
        return {};

    if (content->isString())
        return content->asString();

    if (content->isArray())
        return joinTextBlocks(content->asArray());

    return {};
}

SessionSummary summariseTranscript(const Transcript& transcript)
{
    auto summary = SessionSummary {};
    summary.sessionId = transcript.sessionId;
    summary.path = transcript.path;

    for (const auto& record: transcript.records)
    {
        if (record.timestamp)
        {
            if (summary.firstTimestamp.empty())
                summary.firstTimestamp = *record.timestamp;

            summary.lastTimestamp = *record.timestamp;
        }

        if (record.aiTitle)
            summary.title = *record.aiTitle;

        if (summary.cwd.empty() && record.cwd)
            summary.cwd = *record.cwd;

        if (record.gitBranch)
            summary.gitBranch = *record.gitBranch;

        if (record.version)
            summary.version = *record.version;

        if (!isConversationRecord(record))
            continue;

        ++summary.messageCount;

        if (summary.firstPrompt.empty() && record.type == "user")
            summary.firstPrompt = extractMessageText(record);
    }

    return summary;
}

std::vector<SessionSummary> listSessions(const std::string& configDirectory,
                                         std::string_view workingDirectory)
{
    auto directory =
        getProjectTranscriptDirectory(configDirectory, workingDirectory);
    auto options = eacp::Files::DirectoryOptions {};
    options.pattern = transcriptPattern;
    auto summaries = std::vector<SessionSummary> {};

    for (const auto& file: eacp::Files::listFiles(directory, options))
        summaries.push_back(summariseTranscript(readTranscript(file.str())));

    std::sort(summaries.begin(),
              summaries.end(),
              [](const SessionSummary& first, const SessionSummary& second)
              { return first.lastTimestamp > second.lastTimestamp; });

    return summaries;
}
} // namespace claudecli
