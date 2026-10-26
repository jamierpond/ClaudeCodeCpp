#include "Sessions.h"

#include <JavaScriptText.h>
#include <JsonFields.h>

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
constexpr auto hashRadix = 36U;
constexpr auto lastAsciiCodeUnit = char16_t {0x7F};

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
        if (jsonfields::readStringField(block, "type") != "text")
            continue;

        if (!text.empty())
            text += '\n';

        text += jsonfields::readStringField(block, "text");
    }

    return text;
}

// claude's `Math.abs(hash(path)).toString(36)`.
std::string hashProjectPath(const std::u16string& units)
{
    auto hash = static_cast<std::int64_t>(javascripttext::hashString(units));
    return javascripttext::formatIntegerInBase(std::abs(hash), hashRadix);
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

std::string extractMessageText(const TranscriptRecord& record)
{
    const auto& content = jsonfields::readField(record.message, "content");

    if (content.isString())
        return content.asString();

    if (content.isArray())
        return joinTextBlocks(content.asArray());

    return {};
}
} // namespace

std::string encodeProjectDirectoryName(std::string_view workingDirectory)
{
    auto units = javascripttext::convertToUtf16(workingDirectory);
    auto name = std::string {};

    for (auto unit: units)
    {
        auto isAscii = unit <= lastAsciiCodeUnit;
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

std::string resolveClaudeConfigDirectory(const std::string& configuredDirectory,
                                         const std::string& homeDirectory)
{
    if (!configuredDirectory.empty())
        return configuredDirectory;

    return (eacp::FilePath {homeDirectory} / ".claude").str();
}

std::string getProjectTranscriptDirectory(const std::string& configDirectory,
                                          std::string_view workingDirectory)
{
    return configDirectory + "/projects/"
           + encodeProjectDirectoryName(workingDirectory);
}

Transcript readTranscript(const std::string& path)
{
    auto transcript = parseTranscript(eacp::Files::readFile(path));
    transcript.path = path;

    if (transcript.sessionId.empty())
        transcript.sessionId = eacp::FilePath {path}.stem();

    return transcript;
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
