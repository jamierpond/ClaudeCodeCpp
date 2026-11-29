#include "SessionCatalogue.h"
#include "ProcessLiveness.h"
#include "TranscriptFollower.h"

#include <JsonFields.h>
#include <ProtocolTypes.h>
#include <Timestamps.h>

#include <eacp/Core/Utils/File.h>
#include <eacp/Core/Utils/Files.h>

#include <chrono>
#include <filesystem>

namespace claudehost
{
namespace
{
constexpr auto overviewEndBytes = std::uint64_t {65536};
constexpr auto transcriptPattern = "*.jsonl";
constexpr auto registryPattern = "*.json";

std::string readBytesAt(eacp::File& file, std::uint64_t offset, std::uint64_t length)
{
    auto bytes = std::vector<std::uint8_t>(static_cast<std::size_t>(length));
    auto readCount =
        file.read(offset, eacp::Span<std::uint8_t> {bytes.data(), bytes.size()});
    auto count = static_cast<std::size_t>(std::max(readCount, 0));
    return std::string {reinterpret_cast<const char*>(bytes.data()), count};
}

// Whole lines only: the first chunk drops its last partial line, the tail
// its first one.
std::vector<std::string_view>
    splitCompleteLines(std::string_view text, bool startsMidLine, bool endsMidLine)
{
    auto lines = std::vector<std::string_view> {};

    if (startsMidLine)
    {
        auto newline = text.find('\n');
        text = newline == std::string_view::npos ? std::string_view {}
                                                 : text.substr(newline + 1);
    }

    while (!text.empty())
    {
        auto newline = text.find('\n');

        if (newline == std::string_view::npos)
        {
            if (!endsMidLine)
                lines.push_back(text);

            break;
        }

        lines.push_back(text.substr(0, newline));
        text.remove_prefix(newline + 1);
    }

    return lines;
}

bool isPromptRecord(const claudecli::TranscriptRecord& record)
{
    if (record.type != "user" || (record.isSidechain && *record.isSidechain))
        return false;

    const auto& isMeta = jsonfields::readField(record.raw, "isMeta");

    if (isMeta.isBool() && isMeta.asBool())
        return false;

    return jsonfields::readField(record.message, "content").isString();
}

void keepFirst(std::string& target, const std::optional<std::string>& value)
{
    if (target.empty() && value)
        target = *value;
}

void keepLatest(std::string& target, const std::optional<std::string>& value)
{
    if (value && !value->empty())
        target = *value;
}

void readOverviewRecord(TranscriptOverview& overview,
                        const claudecli::TranscriptRecord& record)
{
    keepFirst(overview.sessionId, record.sessionId);
    keepFirst(overview.cwd, record.cwd);
    keepFirst(overview.createdAt, record.timestamp);
    keepLatest(overview.title, record.aiTitle);
    keepLatest(overview.lastPrompt, record.lastPrompt);

    if (overview.firstPrompt.empty() && isPromptRecord(record))
        overview.firstPrompt =
            jsonfields::readField(record.message, "content").asString();
}
} // namespace

std::optional<RunningSession> parseRunningSessionRecord(std::string_view text)
{
    try
    {
        auto session = RunningSession {};
        Miro::fromJSON(session, Miro::Json::parse(std::string {text}));

        if (session.pid <= 0 || session.sessionId.empty())
            return std::nullopt;

        return session;
    }
    catch (const std::exception&)
    {
        return std::nullopt;
    }
}

std::vector<RunningSession> listRunningSessions(const std::string& configDirectory)
{
    auto options = eacp::Files::DirectoryOptions {};
    options.pattern = registryPattern;
    auto sessions = std::vector<RunningSession> {};
    auto directory = eacp::FilePath {configDirectory} / "sessions";

    for (const auto& file: eacp::Files::listFiles(directory, options))
    {
        auto session = parseRunningSessionRecord(eacp::Files::readFile(file));

        if (session && isProcessRunning(session->pid))
            sessions.push_back(std::move(*session));
    }

    return sessions;
}

std::uint32_t getRunningSessionStatus(const RunningSession& session)
{
    if (session.status == "waiting")
        return ahp::SessionStatus::inputNeeded;

    if (session.status == "busy")
        return ahp::SessionStatus::inProgress;

    return ahp::SessionStatus::idle;
}

TranscriptOverview summariseTranscriptEnds(std::string_view head,
                                           std::string_view tail)
{
    auto overview = TranscriptOverview {};
    auto readLines = [&overview](const std::vector<std::string_view>& lines)
    {
        for (auto line: lines)
        {
            if (auto record = readTranscriptRecord(line))
                readOverviewRecord(overview, *record);
        }
    };

    readLines(splitCompleteLines(head, false, true));
    readLines(splitCompleteLines(tail, true, false));
    return overview;
}

std::optional<TranscriptOverview> readTranscriptOverview(const std::string& path)
{
    auto file = eacp::File {eacp::FilePath {path}};

    if (!file.isRegularFile())
        return std::nullopt;

    auto size = file.size();
    auto headLength = std::min(size, overviewEndBytes);
    auto head = readBytesAt(file, 0, headLength);
    auto tail = std::string {};

    if (size > headLength)
    {
        auto tailLength = std::min(size - headLength, overviewEndBytes);
        tail = readBytesAt(file, size - tailLength, tailLength);
    }

    auto overview = TranscriptOverview {};

    if (tail.empty())
        overview = summariseTranscriptEnds(head + "\n", {});
    else
        overview = summariseTranscriptEnds(head, tail);

    overview.path = path;

    if (overview.sessionId.empty())
        overview.sessionId = eacp::FilePath {path}.stem();

    overview.modifiedAt = getFileModifiedTimestamp(path);
    return overview;
}

std::vector<std::string> findAllTranscripts(const std::string& configDirectory)
{
    auto projectOptions = eacp::Files::DirectoryOptions {};
    auto transcriptOptions = eacp::Files::DirectoryOptions {};
    transcriptOptions.pattern = transcriptPattern;
    auto paths = std::vector<std::string> {};
    auto projects = eacp::FilePath {configDirectory} / "projects";

    for (const auto& entry: eacp::Files::listDirectory(projects, projectOptions))
    {
        if (!eacp::Files::isDirectory(entry.path))
            continue;

        for (const auto& file: eacp::Files::listFiles(entry.path, transcriptOptions))
            paths.push_back(file.str());
    }

    return paths;
}

std::optional<std::string> findTranscript(const std::string& configDirectory,
                                          std::string_view sessionId)
{
    auto fileName = std::string {sessionId} + ".jsonl";

    for (const auto& path: findAllTranscripts(configDirectory))
    {
        if (eacp::FilePath {path}.fileName() == fileName)
            return path;
    }

    return std::nullopt;
}

std::string getFileModifiedTimestamp(const std::string& path)
{
    auto error = std::error_code {};
    auto written = std::filesystem::last_write_time(
        eacp::FilePath {path}.nativeString(), error);

    if (error)
        return {};

    // eacp's File::modificationTime is not a wall-clock time; this moves the
    // file clock's reading onto the system clock.
    auto sinceNow = written - std::filesystem::file_time_type::clock::now();
    auto wallTime =
        std::chrono::system_clock::now()
        + std::chrono::duration_cast<std::chrono::system_clock::duration>(sinceNow);
    auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
        wallTime.time_since_epoch());
    return ahp::formatTimestamp(milliseconds.count());
}
} // namespace claudehost
