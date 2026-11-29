#pragma once

#include <Miro/Reflect.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudehost
{
// What claude writes to <config>/sessions/<pid>.json for each running
// process (2.1.332): terminal UIs ("interactive"), background sessions and
// headless runs. The file goes when the process exits. status is "idle",
// "busy" or "waiting"; waitingFor says on what ("permission prompt", "input
// needed", "dialog open", ...).
struct RunningSession
{
    std::int64_t pid = 0;
    std::string sessionId;
    std::string cwd;
    std::string kind;
    std::string entrypoint;
    std::string status;
    std::string waitingFor;
    std::string name;
    std::string version;
    std::string tmux;
    std::int64_t updatedAt = 0;

    MIRO_REFLECT(pid,
                 sessionId,
                 cwd,
                 kind,
                 entrypoint,
                 status,
                 waitingFor,
                 name,
                 version,
                 tmux,
                 updatedAt)
};

std::optional<RunningSession> parseRunningSessionRecord(std::string_view text);

// The registry entries whose process is still alive.
std::vector<RunningSession> listRunningSessions(const std::string& configDirectory);

// SessionStatus activity bits for a running session's status.
std::uint32_t getRunningSessionStatus(const RunningSession& session);

// Enough of a transcript for a row in a session list, read from its first
// and last few tens of kilobytes rather than the whole file (some are tens
// of megabytes).
struct TranscriptOverview
{
    std::string sessionId;
    std::string path;
    std::string cwd;
    std::string title;
    std::string firstPrompt;
    std::string lastPrompt;
    std::string createdAt;
    std::string modifiedAt;
};

// Parses the complete lines in a transcript's first and last bytes.
TranscriptOverview summariseTranscriptEnds(std::string_view head,
                                           std::string_view tail);

std::optional<TranscriptOverview> readTranscriptOverview(const std::string& path);

// Every <config>/projects/<dir>/<id>.jsonl on the machine.
std::vector<std::string> findAllTranscripts(const std::string& configDirectory);

std::optional<std::string> findTranscript(const std::string& configDirectory,
                                          std::string_view sessionId);

// A file's last write as an ISO 8601 UTC timestamp, empty when it is missing.
std::string getFileModifiedTimestamp(const std::string& path);
} // namespace claudehost
