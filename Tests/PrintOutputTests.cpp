#include <Passthrough.h>
#include <PrintOutput.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudecli;

namespace
{
constexpr auto terminalInput = TerminalState {true, true};
constexpr auto pipedInput = TerminalState {false, false};

ResultMessage parseResult(std::string_view line)
{
    return std::get<ResultMessage>(parseMessageLine(line));
}
} // namespace

auto tJavaScriptNumbers =
    test("PrintOutput/numbers print as JavaScript prints them") = []
{
    check(formatJavaScriptNumber(0.000001) == "0.000001");
    check(formatJavaScriptNumber(0.0000001) == "1e-7");
    check(formatJavaScriptNumber(1.5) == "1.5");
    check(formatJavaScriptNumber(100.0) == "100");
    check(formatJavaScriptNumber(0.1) == "0.1");
    check(formatJavaScriptNumber(1e21) == "1e+21");
    check(formatJavaScriptNumber(123456789012.0) == "123456789012");
    check(formatJavaScriptNumber(2.5e-8) == "2.5e-8");
};

auto tRemoveMember = test("PrintOutput/one member removed, the rest untouched") = []
{
    check(removeTopLevelMember("{\"a\":1,\"b\":{\"c\":\"}\"},\"d\":[1,2]}", "b")
          == "{\"a\":1,\"d\":[1,2]}");
    check(removeTopLevelMember("{\"a\":1,\"b\":\"x,y\"}", "b") == "{\"a\":1}");
    check(removeTopLevelMember("{\"b\":2,\"a\":1}", "b") == "{\"a\":1}");
    check(removeTopLevelMember("{\"a\":{\"b\":2}}", "b") == "{\"a\":{\"b\":2}}");
    check(removeTopLevelMember("{\"a\":\"\\\"b\\\"\"}", "b")
          == "{\"a\":\"\\\"b\\\"\"}");
};

auto tPlan = test("PrintOutput/what the headless channel takes on") = []
{
    auto plan = makePrintPlan(
        parseArguments({"-p", "--model", "haiku", "--output-format", "json", "hi"}),
        terminalInput);

    check(plan.has_value());
    check(plan->outputFormat == OutputFormat::json);
    check(plan->prompt == "hi");
    check(plan->sessionArguments == std::vector<std::string> {"--model", "haiku"});

    check(!makePrintPlan(parseArguments({"-p", "hi"}), pipedInput));
    check(!makePrintPlan(parseArguments({"-pc", "hi"}), terminalInput));
    check(!makePrintPlan(parseArguments({"-p"}), terminalInput));
    check(!makePrintPlan(parseArguments({"hi"}), terminalInput));
    check(!makePrintPlan(parseArguments({"-p", "--future-flag", "value", "hi"}),
                         terminalInput));
    check(!makePrintPlan(
        parseArguments({"-p", "--output-format", "stream-json", "hi"}),
        terminalInput));

    auto streaming = makePrintPlan(parseArguments({"-p",
                                                   "--input-format",
                                                   "stream-json",
                                                   "--output-format",
                                                   "stream-json",
                                                   "--verbose"}),
                                   pipedInput);
    check(streaming.has_value());
    check(streaming->forwardsStandardInput);
    check(streaming->sessionArguments.empty());
};

auto tChannels = test("PrintOutput/channels for typical command lines") = []
{
    check(chooseCommandChannel(parseArguments({}), terminalInput)
          == CommandChannel::attachedTerminal);
    check(chooseCommandChannel(parseArguments({}), pipedInput)
          == CommandChannel::inheritedOutput);
    check(chooseCommandChannel(parseArguments({"--version"}), terminalInput)
          == CommandChannel::inheritedOutput);
    check(chooseCommandChannel(parseArguments({"-p", "hi"}), terminalInput)
          == CommandChannel::headlessPrint);
    check(chooseCommandChannel(parseArguments({"attach", "abc"}), terminalInput)
          == CommandChannel::attachedTerminal);
    check(chooseCommandChannel(parseArguments({"agents", "--json"}), terminalInput)
          == CommandChannel::inheritedOutput);
    check(chooseCommandChannel(parseArguments({"agents"}), terminalInput)
          == CommandChannel::attachedTerminal);
    check(chooseCommandChannel(parseArguments({"logs", "abc"}), pipedInput)
          == CommandChannel::inheritedOutput);
    check(chooseCommandChannel(parseArguments({"mcp", "list"}), terminalInput)
          == CommandChannel::inheritedOutput);
    check(chooseCommandChannel(parseArguments({"agents", "--help"}), terminalInput)
          == CommandChannel::inheritedOutput);
};

auto tTextRendering = test("PrintOutput/text mode prints what claude prints") = []
{
    auto plan = PrintPlan {};
    auto renderer = PrintOutputRenderer {plan};
    auto line = std::string {
        "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false,\"result\":\"hello\"}"};

    check(
        renderer
            .renderLine("{\"type\":\"assistant\",\"message\":{}}",
                        parseMessageLine("{\"type\":\"assistant\",\"message\":{}}"))
            .empty());
    check(renderer.renderLine(line, parseMessageLine(line)) == "hello\n");

    plan.maxBudgetUsd = "0.000001";
    check(
        describeResultErrorForText(
            parseResult("{\"type\":\"result\",\"subtype\":\"error_max_budget_usd\","
                        "\"is_error\":true}"),
            plan)
        == "Error: Exceeded USD budget (0.000001)");
    check(describeResultErrorForText(
              parseResult("{\"type\":\"result\",\"subtype\":\"error_max_turns\","
                          "\"errors\":[\"Reached maximum number of turns (3)\"]}"),
              plan)
          == "Error: Reached max turns (3)");
    check(describeResultErrorForText(
              parseResult(
                  "{\"type\":\"result\",\"subtype\":\"error_during_execution\"}"),
              plan)
          == "Execution error");
};

auto tVerboseJson = test("PrintOutput/verbose json is the array of messages") = []
{
    auto plan = PrintPlan {};
    plan.outputFormat = OutputFormat::json;
    plan.isVerbose = true;
    auto renderer = PrintOutputRenderer {plan};
    auto hook = std::string {"{\"type\":\"system\",\"subtype\":\"hook_started\"}"};
    auto init = std::string {"{\"type\":\"system\",\"subtype\":\"init\"}"};
    auto result = std::string {"{\"type\":\"result\",\"subtype\":\"success\"}"};

    check(renderer.renderLine(hook, parseMessageLine(hook)).empty());
    check(renderer.renderLine(init, parseMessageLine(init)).empty());
    check(renderer.renderLine(result, parseMessageLine(result)).empty());
    check(renderer.renderEnd() == "[" + init + "," + result + "]\n");
};
