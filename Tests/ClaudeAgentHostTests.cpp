#include "TestSupport.h"

#include <ClaudeBackend.h>
#include <ClaudeTurnTranslator.h>
#include <FileUris.h>
#include <Reducers.h>
#include <SessionCatalogue.h>
#include <TranscriptFollower.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudehost;

namespace
{
constexpr auto turnId = "turn-1";
constexpr auto deniedToolCallId = "toolu_01XtdCvHk161L6x6a3KkFFd1";
constexpr auto transcriptToolCallId = "toolu_01WTLoCS8Z3594iztPe2Ed4G";

ahp::ChatState makeChatWithActiveTurn()
{
    auto chat = ahp::ChatState {};
    chat.resource = "ahp-chat:/test";
    chat.title = "Test";
    chat.modifiedAt = "2026-11-28T10:00:00.000Z";
    auto started = ahp::ChatTurnStartedAction {};
    started.turnId = turnId;
    started.startedAt = "2026-11-28T10:00:00.000Z";
    started.message.text = "Do it";
    ahp::applyChatAction(chat, ahp::makeAction(started));
    return chat;
}

void applyAll(ahp::ChatState& chat, const std::vector<ahp::Action>& actions)
{
    for (const auto& action: actions)
        ahp::applyChatAction(chat, action);
}

std::optional<claudecli::CanUseToolRequest>
    findPermissionRequest(const claudecli::Message& message)
{
    if (!std::holds_alternative<claudecli::ControlRequestMessage>(message))
        return std::nullopt;

    const auto& control = std::get<claudecli::ControlRequestMessage>(message);

    if (!std::holds_alternative<claudecli::CanUseToolRequest>(control.request))
        return std::nullopt;

    return std::get<claudecli::CanUseToolRequest>(control.request);
}

// Plays the first turn of a golden recording into a chat; a permission
// request is answered as `approvesPermission` says, as a client would.
ahp::ChatState playFirstTurn(std::string_view goldenName, bool approvesPermission)
{
    auto chat = makeChatWithActiveTurn();
    auto translator = ClaudeTurnTranslator {turnId};

    for (const auto& line: testsupport::readGoldenLines(goldenName))
    {
        auto message = claudecli::parseMessageLine(line);

        if (auto request = findPermissionRequest(message))
        {
            applyAll(chat, translator.translatePermissionRequest(*request));
            check(chat.status == ahp::SessionStatus::inputNeeded);

            auto answer = ahp::ChatToolCallConfirmedAction {};
            answer.turnId = turnId;
            answer.toolCallId = *request->toolUseId;
            answer.approved = approvesPermission;
            ahp::applyChatAction(chat, ahp::makeAction(answer));
            translator.noteToolCallAnswered(*request->toolUseId, approvesPermission);
            continue;
        }

        applyAll(chat, translator.translateMessage(message));

        if (translator.hasEnded())
            break;
    }

    return chat;
}

std::string collectMarkdown(const ahp::Turn& turn)
{
    auto text = std::string {};

    for (const auto& part: turn.responseParts)
    {
        if (part.holds<ahp::MarkdownResponsePart>())
            text += part.as<ahp::MarkdownResponsePart>().content;
    }

    return text;
}

std::optional<ahp::ToolCallState>
    findToolCall(const std::vector<ahp::ResponsePart>& parts,
                 std::string_view toolCallId)
{
    for (const auto& part: parts)
    {
        if (!part.holds<ahp::ToolCallResponsePart>())
            continue;

        const auto& toolCall = part.as<ahp::ToolCallResponsePart>().toolCall;

        if (toolCallId.empty()
            || ahp::getToolCallIdentity(toolCall).toolCallId == toolCallId)
            return toolCall;
    }

    return std::nullopt;
}
} // namespace

auto tStreamedText = test(
    "ClaudeAgentHost/streamed thinking and text become reasoning and markdown") = []
{
    auto chat = playFirstTurn("partial.ndjson", true);
    check(!chat.activeTurn.has_value());
    check(chat.turns.size() == 1);

    const auto& turn = chat.turns[0];
    check(turn.state == ahp::TurnState::complete);
    check(collectMarkdown(turn) == "hello");
    check(turn.responseParts.front().holds<ahp::ReasoningResponsePart>());
    constexpr auto recordedDuration = std::int64_t {2368};
    check(turn.duration == recordedDuration);
    check(turn.usage && turn.usage->model.has_value());
};

auto tDeniedPermission =
    test("ClaudeAgentHost/a denied permission request cancels the tool call") = []
{
    auto chat = playFirstTurn("control.ndjson", false);
    check(chat.turns.size() == 1);

    const auto& turn = chat.turns[0];
    auto toolCall = findToolCall(turn.responseParts, deniedToolCallId);
    check(toolCall && toolCall->holds<ahp::ToolCallCancelledState>());
    check(toolCall->as<ahp::ToolCallCancelledState>().reason
          == ahp::ToolCallCancellationReason::denied);
    check(toolCall->as<ahp::ToolCallCancelledState>().invocationMessage.asString()
          == "Run: touch probe2.txt");
    check(collectMarkdown(turn).starts_with(
        "The command `touch probe2.txt` was denied"));
    check(chat.status == ahp::SessionStatus::idle);
};

auto tToolResult = test("ClaudeAgentHost/a tool result completes the tool call") = []
{
    auto chat = playFirstTurn("denied.ndjson", true);
    const auto& turn = chat.turns.at(0);
    auto toolCall = findToolCall(turn.responseParts, {});
    check(toolCall && toolCall->holds<ahp::ToolCallCompletedState>());
    check(!toolCall->as<ahp::ToolCallCompletedState>().success);
};

auto tDescriptions = test("ClaudeAgentHost/tool calls read as one line") = []
{
    check(
        describeToolCall("Bash", Miro::Json::parse(R"({"command":"ls -la\nrm x"})"))
        == "Run: ls -la…");
    check(
        describeToolCall("Edit", Miro::Json::parse(R"({"file_path":"/a/Main.cpp"})"))
        == "Edit /a/Main.cpp");
    check(describeToolCall("TodoWrite", Miro::Json::parse("{}")) == "TodoWrite");
    check(readToolResultText(Miro::Json::parse(
              R"([{"type":"text","text":"a"},{"type":"text","text":"b"}])"))
          == "a\nb");
};

auto tTranscript = test("ClaudeAgentHost/a transcript becomes completed turns") = []
{
    auto transcript =
        claudecli::readTranscript(testsupport::getGoldenPath("transcript.jsonl"));
    auto empty = ahp::ChatState {};
    empty.resource = "ahp-chat:/a7ef4814";
    auto follower = TranscriptFollower {};
    auto chat =
        buildChatStateFromTranscript(transcript.records, empty, follower, false);

    check(chat.turns.size() == 1);
    check(!chat.activeTurn.has_value());
    const auto& turn = chat.turns[0];
    check(turn.message.text.starts_with("Use the Bash tool to run exactly"));
    auto toolCall = findToolCall(turn.responseParts, transcriptToolCallId);
    check(toolCall && toolCall->holds<ahp::ToolCallCompletedState>());
    check(collectMarkdown(turn).starts_with(
        "The `touch probe.txt` command didn't run."));
    check(turn.duration.has_value() && *turn.duration > 0);
};

auto tFollowingTerminal =
    test("ClaudeAgentHost/following a terminal session as it writes") = []
{
    auto transcript =
        claudecli::readTranscript(testsupport::getGoldenPath("transcript.jsonl"));
    auto chat = ahp::ChatState {};
    chat.resource = "ahp-chat:/a7ef4814";
    auto follower = TranscriptFollower {};
    constexpr auto recordsUpToToolUse = std::size_t {5};

    for (std::size_t index = 0; index < recordsUpToToolUse; ++index)
        applyAll(chat, follower.followRecord(transcript.records[index]));

    check(chat.activeTurn.has_value());
    check(chat.status == ahp::SessionStatus::inProgress);

    applyAll(chat, follower.markNewestToolCallWaitingForPermission());
    check(chat.status == ahp::SessionStatus::inputNeeded);
    auto waiting =
        findToolCall(chat.activeTurn->responseParts, transcriptToolCallId);
    check(waiting && waiting->holds<ahp::ToolCallPendingConfirmationState>());

    for (std::size_t index = recordsUpToToolUse; index < transcript.records.size();
         ++index)
        applyAll(chat, follower.followRecord(transcript.records[index]));

    applyAll(chat, follower.endActiveTurn());
    check(chat.turns.size() == 1);
    check(chat.status == ahp::SessionStatus::idle);
};

auto tRegistry = test("ClaudeAgentHost/the running-session registry") = []
{
    auto record = parseRunningSessionRecord(
        R"({"pid":91525,"sessionId":"58d20516-0aad-41b0-93e0-cab487c4617b","cwd":"/w","kind":"interactive","status":"waiting","waitingFor":"permission prompt","name":"w-19","updatedAt":1795905292650,"extra":1})");
    check(record && record->pid == 91525);
    check(getRunningSessionStatus(*record) == ahp::SessionStatus::inputNeeded);
    record->status = "busy";
    check(getRunningSessionStatus(*record) == ahp::SessionStatus::inProgress);
    check(!parseRunningSessionRecord("{}").has_value());
    check(!parseRunningSessionRecord("not json").has_value());
};

auto tOverview =
    test("ClaudeAgentHost/a session row from a transcript's two ends") = []
{
    auto text =
        eacp::Files::readFile(testsupport::getGoldenPath("transcript.jsonl"));
    auto overview = summariseTranscriptEnds(text, {});
    check(overview.sessionId == "a7ef4814-a5b3-440b-a0d1-7560e0c6c265");
    check(overview.title == "Touch a probe file");
    check(overview.firstPrompt.starts_with("Use the Bash tool"));
    check(!overview.cwd.empty());

    auto running = RunningSession {};
    running.pid = 1;
    running.sessionId = overview.sessionId;
    running.kind = "interactive";
    running.entrypoint = "cli";
    running.status = "waiting";
    running.waitingFor = "permission prompt";
    overview.modifiedAt = "2026-11-28T10:00:00.000Z";
    auto summary = makeListedSessionSummary(overview, running);
    check(summary.resource == "ahp-session:/a7ef4814-a5b3-440b-a0d1-7560e0c6c265");
    check(summary.title == "Touch a probe file");
    check(summary.status == ahp::SessionStatus::inputNeeded);
    check(summary.project && summary.project->uri.starts_with("file:///"));

    const auto& claude = summary.metadata->asObject().at("claudeCode").asObject();
    check(claude.at("runningIn").asString() == "terminal");
    check(claude.at("waitingFor").asString() == "permission prompt");

    running.entrypoint = "sdk-cli";
    auto headless = makeListedSessionSummary(overview, running);
    check(headless.metadata->asObject()
              .at("claudeCode")
              .asObject()
              .at("runningIn")
              .asString()
          == "headless");

    auto split =
        summariseTranscriptEnds(text.substr(0, text.size() / 2),
                                std::string_view {text}.substr(text.size() / 2));
    check(split.title == overview.title);
    check(split.firstPrompt == overview.firstPrompt);
};

auto tFileUris = test("ClaudeAgentHost/file URIs for POSIX and Windows paths") = []
{
    check(makeFileUri("/Users/a b/x") == "file:///Users/a%20b/x");
    check(readFilePathFromUri("file:///Users/a%20b/x") == "/Users/a b/x");
    check(makeFileUri("C:\\work\\x") == "file:///C:/work/x");
    check(readFilePathFromUri("file:///C:/work/x") == "C:/work/x");
    check(!readFilePathFromUri("https://example.com").has_value());
    check(getLastPathComponent("/Users/jamie/projects/CowTerm/") == "CowTerm");
};

auto tSessionIds = test("ClaudeAgentHost/session ids in URIs") = []
{
    check(readSessionIdFromUri("ahp-session:/58d20516-0aad-41b0-93e0-cab487c4617b")
          == "58d20516-0aad-41b0-93e0-cab487c4617b");
    check(readSessionIdFromUri("ahp-chat:/abc") == "abc");
    check(isUuid("58d20516-0aad-41b0-93e0-cab487c4617b"));
    check(!isUuid("58d20516-0aad-41b0-93e0-cab487c4617"));
    check(!isUuid("58d20516x0aad-41b0-93e0-cab487c4617b"));
};
