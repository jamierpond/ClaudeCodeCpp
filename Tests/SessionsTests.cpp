#include "TestSupport.h"

#include <Sessions.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudecli;

auto tEncode = test("Sessions/project directory names") = []
{
    check(encodeProjectDirectoryName("/Users/jamiepond/projects/ClaudeCodeCpp")
          == "-Users-jamiepond-projects-ClaudeCodeCpp");
    check(encodeProjectDirectoryName("/Users/jamiepond/.config")
          == "-Users-jamiepond--config");
    check(encodeProjectDirectoryName("/private/tmp") == "-private-tmp");
    check(encodeProjectDirectoryName("/tmp/\xF0\x9F\x98\x80x") == "-tmp---x");
};

auto tLongNames = test("Sessions/long project names get claude's hash") = []
{
    constexpr auto repeatCount = 45;
    constexpr auto longestPlainName = std::size_t {200};
    auto path = std::string {"/work/"};

    for (auto repeat = 0; repeat < repeatCount; ++repeat)
        path += "deep/";

    path += "caf\xC3\xA9";
    auto name = encodeProjectDirectoryName(path);

    // From a Python transcription of claude 2.1.310's hashing code.
    check(name.size() == longestPlainName + std::string_view {"-e8s8b9"}.size());
    check(name.ends_with("-deep-deep-e8s8b9"));
};

auto tConfigDirectory = test("Sessions/config directory from the environment") = []
{
    check(resolveClaudeConfigDirectory("", "/home/a") == "/home/a/.claude");
    check(resolveClaudeConfigDirectory("/c", "/home/a") == "/c");
};

auto tTranscript = test("Sessions/a transcript sample") = []
{
    auto transcript = readTranscript(testsupport::getGoldenPath("transcript.jsonl"));

    check(transcript.sessionId == "a7ef4814-a5b3-440b-a0d1-7560e0c6c265");
    check(transcript.unreadableLineCount == 0);
    check(!transcript.records.empty());

    auto summary = summariseTranscript(transcript);
    check(summary.firstPrompt.starts_with("Use the Bash tool to run exactly"));
    check(summary.title == "Touch a probe file");
    check(summary.version == "2.1.310");
    check(summary.firstTimestamp < summary.lastTimestamp);
    constexpr auto conversationRecords = 5;
    check(summary.messageCount == conversationRecords);
};

auto tListSessions = test("Sessions/listing a project's sessions") = []
{
    auto root = eacp::Files::nonexistentChild(
                    eacp::FilePath::tempDirectory(), "ClaudeCLITests-sessions", "")
                    .str();
    eacp::Files::removeAll(root);
    auto project = std::string {"/work/demo"};
    auto directory = getProjectTranscriptDirectory(root, project);
    auto sample =
        eacp::Files::readFile(testsupport::getGoldenPath("transcript.jsonl"));
    eacp::Files::createDirectories(directory);
    eacp::Files::appendFile(
        directory + "/a7ef4814-a5b3-440b-a0d1-7560e0c6c265.jsonl", sample);
    eacp::Files::appendFile(directory + "/notes.txt", std::string_view {"ignored"});

    auto sessions = listSessions(root, project);
    check(sessions.size() == 1);
    check(sessions[0].sessionId == "a7ef4814-a5b3-440b-a0d1-7560e0c6c265");
    eacp::Files::removeAll(root);
};
