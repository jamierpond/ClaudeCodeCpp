#include "PrintOutput.h"
#include "Passthrough.h"

#include <JavaScriptText.h>
#include <JsonFields.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <regex>

namespace claudecli
{
namespace
{
constexpr auto maxTurnsPattern = "^Reached maximum number of turns \\((\\d+)\\)$";
constexpr auto streamOnlyResultMember =
    std::string_view {"model_usage_since_last_result"};
constexpr auto structuredOutputFailure =
    "Failed to provide valid structured output after maximum retries";

const std::vector<std::string>& getSuppliedOptionNames()
{
    static const auto names = std::vector<std::string> {
        "--print", "--output-format", "--input-format", "--verbose"};
    return names;
}

bool isSuppliedBySession(const ArgumentToken& token)
{
    if (token.kind == ArgumentKind::positional
        || token.kind == ArgumentKind::separator)
    {
        return true;
    }

    if (token.kind != ArgumentKind::option)
        return false;

    for (const auto& name: token.optionNames)
    {
        for (const auto& supplied: getSuppliedOptionNames())
        {
            if (name == supplied)
                return true;
        }
    }

    return false;
}

bool fusesPrintWithOtherOptions(const ArgumentToken& token)
{
    if (token.optionNames.size() < 2)
        return false;

    for (const auto& name: token.optionNames)
    {
        if (name == "--print")
            return true;
    }

    return false;
}

std::string readFirstError(const ResultMessage& result)
{
    return jsonfields::readFirstStringInArray(result.raw, "errors");
}

std::string formatMaxTurnsError(const ResultMessage& result, const PrintPlan& plan)
{
    static const auto pattern = std::regex {maxTurnsPattern};
    auto match = std::smatch {};
    auto firstError = readFirstError(result);

    if (std::regex_match(firstError, match, pattern))
        return "Error: Reached max turns (" + match[1].str() + ")";

    if (plan.maxTurns)
        return "Error: Reached max turns (" + *plan.maxTurns + ")";

    return "Error: Reached max turns";
}

bool isHookEvent(const Message& message)
{
    return std::holds_alternative<HookEventMessage>(message);
}

bool isControlMessage(const Message& message)
{
    return std::holds_alternative<ControlRequestMessage>(message)
           || std::holds_alternative<ControlResponseMessage>(message)
           || std::holds_alternative<ControlCancelRequestMessage>(message);
}
} // namespace

std::optional<PrintPlan> makePrintPlan(const ParsedCommandLine& commandLine,
                                       const TerminalState& terminals)
{
    auto session = std::get_if<SessionCommand>(&commandLine.command);

    if (session == nullptr || !session->print || session->help || session->version
        || session->background)
    {
        return std::nullopt;
    }

    // An option we do not know may take a value we would mistake for the
    // prompt.
    if (!session->passthrough.empty())
        return std::nullopt;

    auto plan = PrintPlan {};
    plan.outputFormat = session->outputFormat.value_or(OutputFormat::text);
    plan.isVerbose = session->verbose;
    plan.maxBudgetUsd = session->maxBudgetUsd;
    plan.maxTurns = session->maxTurns;
    plan.forwardsStandardInput = session->inputFormat == InputFormat::streamJson;

    // Combinations claude itself rejects are left for it to reject.
    if (plan.forwardsStandardInput && plan.outputFormat != OutputFormat::streamJson)
        return std::nullopt;

    if (plan.outputFormat == OutputFormat::streamJson && !plan.isVerbose)
        return std::nullopt;

    if (!plan.forwardsStandardInput)
    {
        if (!session->prompt || !terminals.isInputTerminal)
            return std::nullopt;

        plan.prompt = *session->prompt;
    }

    for (const auto& token: commandLine.tokens)
    {
        if (fusesPrintWithOtherOptions(token))
            return std::nullopt;

        if (isSuppliedBySession(token))
            continue;

        for (const auto& argument: token.original)
            plan.sessionArguments.push_back(argument);
    }

    return plan;
}

std::string describeResultErrorForText(const ResultMessage& result,
                                       const PrintPlan& plan)
{
    switch (getResultSubtype(result))
    {
        case ResultSubtype::success:
            return {};

        case ResultSubtype::errorDuringExecution:
            return "Execution error";

        case ResultSubtype::errorMaxTurns:
            return formatMaxTurnsError(result, plan);

        case ResultSubtype::errorMaxBudgetUsd:
        {
            if (!plan.maxBudgetUsd)
                return "Error: Exceeded USD budget";

            auto budget = std::strtod(plan.maxBudgetUsd->c_str(), nullptr);
            return "Error: Exceeded USD budget ("
                   + javascripttext::formatJavaScriptNumber(budget) + ")";
        }

        case ResultSubtype::errorMaxStructuredOutputRetries:
        {
            auto firstError = readFirstError(result);

            if (firstError.empty())
                return std::string {"Error: "} + structuredOutputFailure;

            return "Error: " + firstError;
        }

        case ResultSubtype::unknown:
        {
            auto firstError = readFirstError(result);

            if (firstError.empty())
                return "Error: " + result.subtype;

            return "Error: " + firstError;
        }
    }

    return {};
}

PrintOutputRenderer::PrintOutputRenderer(const PrintPlan& planToUse)
    : plan(planToUse)
{
}

std::string PrintOutputRenderer::renderLine(std::string_view line,
                                            const Message& message)
{
    if (plan.outputFormat == OutputFormat::streamJson)
        return std::string {line} + "\n";

    auto result = std::get_if<ResultMessage>(&message);

    if (plan.outputFormat == OutputFormat::json)
    {
        auto jsonText = std::string {line};

        if (result != nullptr)
        {
            jsonText =
                javascripttext::removeTopLevelMember(line, streamOnlyResultMember);
        }

        if (plan.isVerbose)
        {
            if (!isHookEvent(message) && !isControlMessage(message))
                verboseMessages.push_back(std::move(jsonText));

            return {};
        }

        if (result == nullptr)
            return {};

        return jsonText + "\n";
    }

    if (result == nullptr)
        return {};

    auto error = describeResultErrorForText(*result, plan);

    if (!error.empty())
        return error;

    return result->result.value_or("") + "\n";
}

std::string PrintOutputRenderer::renderEnd()
{
    if (plan.outputFormat != OutputFormat::json || !plan.isVerbose)
        return {};

    auto text = std::string {"["};

    for (std::size_t index = 0; index < verboseMessages.size(); ++index)
    {
        if (index > 0)
            text += ",";

        text += verboseMessages[index];
    }

    return text + "]\n";
}
} // namespace claudecli
