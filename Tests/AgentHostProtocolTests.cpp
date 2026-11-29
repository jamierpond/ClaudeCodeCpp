#include "TestSupport.h"

#include <JsonRpc.h>
#include <ProtocolVersions.h>
#include <Reducers.h>
#include <Timestamps.h>

#include <NanoTest/NanoTest.h>

#include <eacp/Core/Utils/Files.h>

#include <iostream>

using namespace nano;
using namespace ahp;

namespace
{
template <typename State>
Miro::JSON reduceFixture(const Miro::JSON& initial,
                         const Miro::Json::Array& actions,
                         void (*apply)(State&, const Action&))
{
    auto state = *readJsonAs<State>(initial);

    for (const auto& rawAction: actions)
    {
        auto action = readJsonAs<Action>(rawAction);

        if (action)
            apply(state, *action);
    }

    return removeNullMembers(Miro::toJSON(state));
}

Miro::JSON runReducerFixture(const Miro::JSON& fixture)
{
    const auto& object = fixture.asObject();
    auto reducer = object.at("reducer").asString();
    auto initial = removeNullMembers(object.at("initial"));
    auto actions = removeNullMembers(object.at("actions")).asArray();

    if (reducer == "root")
        return reduceFixture<RootState>(initial, actions, &applyRootAction);

    if (reducer == "session")
        return reduceFixture<SessionState>(initial, actions, &applySessionAction);

    return reduceFixture<ChatState>(initial, actions, &applyChatAction);
}
} // namespace

// Fixtures copied verbatim from microsoft/agent-host-protocol at spec/v1.1.0
// (types/test-cases/reducers): every chat, session and root case whose
// actions and state this library models. Left out: queued and steering
// messages, chat-input and client-execution input requests, response parts of
// unknown kinds, chat change statistics and contributor refinement.
auto tReducerFixtures = test("AgentHostProtocol/official reducer fixtures") = []
{
    auto directory = testsupport::getGoldenPath("AgentHostProtocol/reducers");
    auto options = eacp::Files::DirectoryOptions {};
    options.pattern = "*.json";
    auto files = eacp::Files::listFiles(directory, options);
    constexpr auto fixturesCopied = std::size_t {88};
    check(files.size() == fixturesCopied);

    for (const auto& file: files)
    {
        auto fixture = Miro::Json::parse(eacp::Files::readFile(file));
        auto expected = removeNullMembers(fixture.asObject().at("expected"));
        auto actual = runReducerFixture(fixture);

        if (actual != expected)
        {
            std::cerr << "fixture " << file.fileName() << "\n  expected "
                      << Miro::Json::print(expected) << "\n  actual   "
                      << Miro::Json::print(actual) << "\n";
        }

        check(actual == expected);
    }
};

auto tVersionNegotiation =
    test("AgentHostProtocol/official version negotiation cases") = []
{
    auto cases = Miro::Json::parse(eacp::Files::readFile(
        testsupport::getGoldenPath("AgentHostProtocol/version-negotiation.json")));

    for (const auto& entry: cases.asArray())
    {
        const auto& object = entry.asObject();
        auto offered = *readJsonAs<std::vector<std::string>>(object.at("offered"));
        auto negotiated = negotiateProtocolVersion(offered);
        auto expected = object.find("expected");
        auto isInvalid = object.contains("invalid");
        auto expectsOneDotX = expected != object.end() && expected->second.isString()
                              && expected->second.asString().starts_with("1.");

        if (isInvalid || !expectsOneDotX)
            check(!negotiated.has_value());
        else
            check(negotiated == expected->second.asString());
    }
};

auto tTimestamps = test("AgentHostProtocol/ISO 8601 timestamps") = []
{
    constexpr auto oneSecond = std::int64_t {1000};
    constexpr auto someInstant = std::int64_t {1795905280132};
    check(formatTimestamp(0) == "1970-01-01T00:00:00.000Z");
    check(formatTimestamp(someInstant) == "2026-11-28T22:34:40.132Z");
    check(parseTimestamp("2026-11-28T22:34:40.132Z") == someInstant);
    check(parseTimestamp("2026-11-28T22:34:40.1329Z") == someInstant);
    check(parseTimestamp("2026-11-28T23:34:40.132+01:00") == someInstant);
    check(parseTimestamp("2026-11-28T22:34:40Z")
          == someInstant - someInstant % oneSecond);
    check(!parseTimestamp("yesterday").has_value());
    check(addMillisecondsToTimestamp("1970-01-01T00:00:01.000Z", oneSecond)
          == "1970-01-01T00:00:02.000Z");
    check(formatTimestamp(-oneSecond) == "1969-12-31T23:59:59.000Z");
};

auto tJsonRpc = test("AgentHostProtocol/JSON-RPC framing") = []
{
    auto request = parseIncomingMessage(
        R"({"jsonrpc":"2.0","id":3,"method":"subscribe","params":{"channel":"ahp-root://","x":null}})");
    check(request.kind == IncomingMessageKind::request);
    check(request.method == "subscribe");
    check(!request.params.asObject().contains("x"));

    auto notification = parseIncomingMessage(
        R"({"jsonrpc":"2.0","method":"unsubscribe","params":{"channel":"a"}})");
    check(notification.kind == IncomingMessageKind::notification);

    auto response = parseIncomingMessage(
        R"({"jsonrpc":"2.0","id":3,"error":{"code":-32001,"message":"no"}})");
    check(response.kind == IncomingMessageKind::response);
    check(response.error && response.error->code == ErrorCodes::sessionNotFound);

    check(parseIncomingMessage("not json").kind == IncomingMessageKind::invalid);
    check(parseIncomingMessage("[1]").kind == IncomingMessageKind::invalid);

    auto formatted = formatResult(Miro::JSON {std::int64_t {7}}, Miro::JSON {});
    check(formatted == R"({"id":7,"jsonrpc":"2.0","result":null})");
};

auto tActionWireShape = test("AgentHostProtocol/actions keep their wire shape") = []
{
    auto text = std::string {
        R"({"approved":false,"reason":"denied","toolCallId":"t","turnId":"u","type":"chat/toolCallConfirmed"})"};
    auto action = readJsonAs<Action>(Miro::Json::parse(text));
    check(action && action->holds<ChatToolCallConfirmedAction>());
    check(Miro::Json::print(Miro::toJSON(*action)) == text);
    check(getActionType(*action) == "chat/toolCallConfirmed");
    check(isModelledActionType("chat/delta"));
    check(!isModelledActionType("chat/draftChanged"));
};
