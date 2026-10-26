#pragma once

#include "Environment.h"

#include <Miro/Reflect.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
// Saved conversations: ~/.claude/projects/<encoded cwd>/<session id>.jsonl
// (docs/claude-cli-protocol.md §6). Not a stable interface: records are read
// loosely and kept whole in raw.

// The absolute cwd with every UTF-16 unit but ASCII letters and digits
// turned into '-'; past 200 units, the first 200, '-' and claude's hash of
// the path in base 36.
std::string encodeProjectDirectoryName(std::string_view workingDirectory);

// CLAUDE_CONFIG_DIR when set, else $HOME/.claude.
std::string resolveClaudeConfigDirectory(const Environment& environment);

std::string getProjectTranscriptDirectory(const std::string& configDirectory,
                                          std::string_view workingDirectory);

struct TranscriptRecord
{
    std::string type;
    std::optional<std::string> uuid;
    std::optional<std::string> parentUuid;
    std::optional<std::string> sessionId;
    std::optional<std::string> timestamp;
    std::optional<std::string> cwd;
    std::optional<std::string> gitBranch;
    std::optional<std::string> version;
    std::optional<std::string> entrypoint;
    std::optional<bool> isSidechain;
    std::optional<std::string> aiTitle;
    std::optional<std::string> lastPrompt;
    Miro::JSON message;
    Miro::JSON raw;

    MIRO_REFLECT(type,
                 uuid,
                 parentUuid,
                 sessionId,
                 timestamp,
                 cwd,
                 gitBranch,
                 version,
                 entrypoint,
                 isSidechain,
                 aiTitle,
                 lastPrompt,
                 message)
};

struct Transcript
{
    std::string sessionId;
    std::string path;
    std::vector<TranscriptRecord> records;
    int unreadableLineCount = 0;
};

Transcript parseTranscript(std::string_view text);
Transcript readTranscript(const std::string& path);

// The text of a user or assistant record: a string content, or its text
// blocks joined by newlines.
std::string extractMessageText(const TranscriptRecord& record);

struct SessionSummary
{
    std::string sessionId;
    std::string path;
    std::string cwd;
    std::string firstPrompt;
    std::string title;
    std::string firstTimestamp;
    std::string lastTimestamp;
    std::string gitBranch;
    std::string version;
    int messageCount = 0;
};

SessionSummary summariseTranscript(const Transcript& transcript);

// Newest first.
std::vector<SessionSummary> listSessions(const std::string& configDirectory,
                                         std::string_view workingDirectory);
} // namespace claudecli
