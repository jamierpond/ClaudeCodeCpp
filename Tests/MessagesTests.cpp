#include "TestSupport.h"

#include <Messages.h>
#include <Requests.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudecli;

namespace
{
std::vector<Message> parseGoldenMessages(std::string_view name)
{
    auto messages = std::vector<Message> {};

    for (const auto& line: testsupport::readGoldenLines(name))
    {
        if (!line.empty())
            messages.push_back(parseMessageLine(line));
    }

    return messages;
}

template <typename Alternative>
std::vector<Alternative> collectMessages(const std::vector<Message>& messages)
{
    auto found = std::vector<Alternative> {};

    for (const auto& message: messages)
    {
        if (auto alternative = std::get_if<Alternative>(&message))
            found.push_back(*alternative);
    }

    return found;
}

bool hasUnreadableLine(const std::vector<Message>& messages)
{
    for (const auto& message: collectMessages<UnknownMessage>(messages))
    {
        if (!message.parseError.empty())
            return true;
    }

    return false;
}
} // namespace

auto tLiveGoldensParse =
    test("Messages/every live sample line parses into its type") = []
{
    for (auto name:
         {"partial.ndjson", "control.ndjson", "denied.ndjson", "budget.ndjson"})
    {
        auto messages = parseGoldenMessages(name);
        check(!messages.empty());
        check(!hasUnreadableLine(messages));
        check(collectMessages<UnknownMessage>(messages).empty());
    }
};

auto tRawRoundTrips = test("Messages/raw prints back to the line it came from") = []
{
    for (auto name: {"partial.ndjson",
                     "control.ndjson",
                     "denied.ndjson",
                     "budget.ndjson",
                     "synthetic.ndjson"})
    {
        for (const auto& line: testsupport::readGoldenLines(name))
        {
            if (line.empty())
                continue;

            auto message = parseMessageLine(line);
            auto unknown = std::get_if<UnknownMessage>(&message);

            if (unknown != nullptr && !unknown->parseError.empty())
                continue;

            check(Miro::Json::print(getRawMessage(message))
                  == Miro::Json::print(Miro::Json::parse(line)));
        }
    }
};

auto tPartialSample = test("Messages/partial-message stream fields") = []
{
    auto messages = parseGoldenMessages("partial.ndjson");
    auto inits = collectMessages<SystemInitMessage>(messages);
    auto hooks = collectMessages<HookEventMessage>(messages);
    auto events = collectMessages<StreamEventMessage>(messages);
    auto results = collectMessages<ResultMessage>(messages);
    auto rateLimits = collectMessages<RateLimitEventMessage>(messages);

    check(inits.size() == 1);
    check(!inits[0].sessionId.empty());
    check(inits[0].claudeCodeVersion == std::optional<std::string> {"2.1.310"});
    check(!inits[0].terminalSlashCommands.empty());
    check(inits[0].memoryPaths && inits[0].memoryPaths->automatic.has_value());
    check(inits[0].pluginErrors.empty());
    check(!hooks.empty());
    check(hooks[0].hookEvent == std::optional<std::string> {"SessionStart"});
    check(!events.empty());
    check(events[0].event.type == "message_start");

    auto streamedText = std::string {};

    for (const auto& event: events)
    {
        if (event.event.delta && event.event.delta->type == "text_delta")
            streamedText += event.event.delta->text.value_or("");
    }

    check(streamedText == "hello");
    check(results.size() == 1);
    check(getResultSubtype(results[0]) == ResultSubtype::success);
    check(!results[0].isError);
    check(results[0].result == std::optional<std::string> {"hello"});
    check(results[0].totalCostUsd.has_value());
    check(!results[0].modelUsage.empty());
    check(results[0].permissionDenials.empty());
    check(results[0].subagentStatistics.has_value());
    check(results[0].subagentStatistics
          && results[0].subagentStatistics->spawned
                 == std::optional<std::int64_t> {0});
    check(results[0].timeToFirstTokenMs.has_value());
    check(results[0].fastModeState == std::optional<std::string> {"off"});
    check(!collectMessages<ThinkingTokensMessage>(messages).empty());
    check(rateLimits.size() == 1);
    check(rateLimits[0].rateLimitInformation.status
          == std::optional<std::string> {"allowed"});
};

auto tControlSample = test("Messages/control requests and responses") = []
{
    auto messages = parseGoldenMessages("control.ndjson");
    auto responses = collectMessages<ControlResponseMessage>(messages);
    auto requests = collectMessages<ControlRequestMessage>(messages);

    check(responses.size() == 4);
    check(responses[0].response.requestId == "req_1_init");
    check(isSuccessfulResponse(responses[0]));
    check(responses[3].response.requestId == "req_4_interrupt");

    check(requests.size() == 1);
    check(requests[0].subtype == "can_use_tool");
    const auto& permission = std::get<CanUseToolRequest>(requests[0].request);
    check(permission.toolName == "Bash");
    check(permission.input["command"].asString().starts_with("touch probe2.txt"));
    check(permission.toolUseId.has_value());

    auto results = collectMessages<ResultMessage>(messages);
    check(results.size() == 2);
};

auto tDeniedSample = test("Messages/claude's own denial without a host") = []
{
    auto messages = parseGoldenMessages("denied.ndjson");
    auto systemMessages = collectMessages<SystemMessage>(messages);
    auto users = collectMessages<UserMessage>(messages);

    auto hasDenial = false;

    for (const auto& message: systemMessages)
        hasDenial = hasDenial || message.subtype == "permission_denied";

    check(hasDenial);
    check(users.size() == 1);
    check(users[0].message.content.isArray());
};

auto tBudgetSample = test("Messages/budget-exhausted result") = []
{
    auto results =
        collectMessages<ResultMessage>(parseGoldenMessages("budget.ndjson"));

    check(results.size() == 1);
    check(getResultSubtype(results[0]) == ResultSubtype::errorMaxBudgetUsd);
    check(results[0].isError);
    check(!results[0].result);
    check(results[0].terminalReason
          == std::optional<std::string> {"budget_exhausted"});
};

auto tSyntheticSample =
    test("Messages/unconfirmed and unknown types never fail") = []
{
    auto messages = parseGoldenMessages("synthetic.ndjson");
    constexpr auto lineCount = std::size_t {19};
    check(messages.size() == lineCount);

    check(std::holds_alternative<SystemCompactBoundaryMessage>(messages[0]));
    check(std::get<ApiRetryMessage>(messages[1]).errorStatus
          == std::optional<std::int64_t> {529});

    const auto& hook = std::get<ControlRequestMessage>(messages[2]);
    check(std::get<HookCallbackRequest>(hook.request).callbackId == "hook_0");

    const auto& mcp = std::get<ControlRequestMessage>(messages[3]);
    check(std::get<McpMessageRequest>(mcp.request).serverName == "my-tools");

    const auto& elicitation = std::get<ControlRequestMessage>(messages[4]);
    check(std::get<ElicitationRequest>(elicitation.request).serverName
          == std::optional<std::string> {"my-tools"});

    const auto& unknownRequest = std::get<ControlRequestMessage>(messages[5]);
    check(std::get<UnknownControlRequest>(unknownRequest.request).subtype
          == "something_new");

    check(std::get<ControlCancelRequestMessage>(messages[6]).requestId == "req-h");
    check(!isSuccessfulResponse(std::get<ControlResponseMessage>(messages[7])));
    check(std::holds_alternative<KeepAliveMessage>(messages[8]));
    check(std::holds_alternative<ToolProgressMessage>(messages[9]));
    check(std::get<PromptSuggestionMessage>(messages[10]).suggestion
          == std::optional<std::string> {"Run the tests"});
    check(std::holds_alternative<AuthStatusMessage>(messages[11]));

    const auto& unknown = std::get<UnknownMessage>(messages[12]);
    check(unknown.type == "brand_new_type");
    check(unknown.parseError.empty());

    const auto& maxTurns = std::get<ResultMessage>(messages[13]);
    check(getResultSubtype(maxTurns) == ResultSubtype::errorMaxTurns);

    // Miro loads what fits and leaves the rest at its default.
    const auto& misshapen = std::get<AssistantMessage>(messages[14]);
    check(misshapen.message.content.empty());
    check(misshapen.raw["message"].asString() == "not an object");

    const auto& notJson = std::get<UnknownMessage>(messages[15]);
    check(!notJson.parseError.empty());

    const auto& install = std::get<PluginInstallMessage>(messages[16]);
    check(install.status == "failed");
    check(install.error == std::optional<std::string> {"not found"});

    const auto& elicitationDone = std::get<ElicitationCompleteMessage>(messages[17]);
    check(elicitationDone.elicitationId == "el-1");

    const auto& retry = std::get<ApiRetryMessage>(messages[18]);
    constexpr auto waitedMilliseconds = std::int64_t {30000};
    check(!retry.errorStatus);
    check(retry.noResponse && retry.noResponse->waitedMs == waitedMilliseconds);
};

auto tUserMessageLines = test("Requests/user message lines") = []
{
    check(
        formatUserMessageLine(makeTextUserMessage("hi"))
        == "{\"message\":{\"content\":\"hi\",\"role\":\"user\"},\"type\":\"user\"}\n");

    auto message = OutgoingUserMessage {};
    message.content = {TextBlock {"look"}, ImageBlock {"image/png", "AAAA"}};
    auto value = Miro::Json::parse(formatUserMessageLine(message));
    const auto& blocks = value["message"]["content"].asArray();

    check(blocks.size() == 2);
    check(blocks[1]["source"]["media_type"].asString() == "image/png");
    check(blocks[1]["source"]["type"].asString() == "base64");
};

auto tControlRequestLines = test("Requests/control request lines") = []
{
    auto line = formatControlRequestLine("req_1", InterruptRequest {});
    check(line
          == "{\"request\":{\"subtype\":\"interrupt\"},\"request_id\":\"req_1\","
             "\"type\":\"control_request\"}\n");

    auto rewind = RewindFilesRequest {};
    rewind.userMessageId = "u-1";
    auto rewindBody = makeControlRequestBody(rewind);
    check(rewindBody["user_message_id"].asString() == "u-1");
    check(Miro::Json::find(rewindBody.asObject(), "dry_run") == nullptr);

    auto toggle = McpToggleRequest {"server", false};
    check(makeControlRequestBody(toggle)["serverName"].asString() == "server");

    auto initialize = InitializeRequest {};
    initialize.forwardSubagentText = true;
    auto initializeBody = makeControlRequestBody(initialize);
    check(initializeBody["subtype"].asString() == "initialize");
    check(initializeBody["forwardSubagentText"].asBool());
    check(Miro::Json::find(initializeBody.asObject(), "hooks") == nullptr);

    auto custom =
        CustomControlRequest {"seed_read_state", {{"paths", Miro::Json::Array {}}}};
    check(getControlRequestSubtype(custom) == "seed_read_state");
};

auto tResponseLines = test("Requests/responses the host owes") = []
{
    auto request = CanUseToolRequest {};
    request.input = Miro::Json::Object {{"command", "ls"}};

    auto allow = makePermissionResponseBody(PermissionAllow {}, request);
    check(allow["behavior"].asString() == "allow");
    check(allow["updatedInput"]["command"].asString() == "ls");

    auto deny = makePermissionResponseBody(PermissionDeny {"no", true}, request);
    check(deny["message"].asString() == "no");
    check(deny["interrupt"].asBool());

    auto line = Miro::Json::parse(formatSuccessResponseLine("req-1", deny));
    check(line["response"]["request_id"].asString() == "req-1");
    check(line["response"]["subtype"].asString() == "success");

    auto error = Miro::Json::parse(formatErrorResponseLine("req-2", "bad"));
    check(error["response"]["error"].asString() == "bad");

    auto mcp = McpMessageRequest {"tools", Miro::Json::Object {{"id", 4}}};
    auto unhandled = makeUnhandledMcpResponseBody(mcp);
    check(unhandled["mcp_response"]["id"].asInteger() == 4);
    check(Miro::Json::find(unhandled["mcp_response"].asObject(), "error")
          != nullptr);
};
