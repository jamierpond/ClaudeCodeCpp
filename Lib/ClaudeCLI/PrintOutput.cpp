#include "PrintOutput.h"
#include "Passthrough.h"

#include <array>
#include <cstdio>
#include <cstdlib>
#include <regex>

namespace claudecli
{
namespace
{
constexpr auto largestDecimalExponent = 21;
constexpr auto smallestDecimalExponent = -6;
constexpr auto maximumSignificantDigits = 17;
constexpr auto formatBufferSize = 64;
constexpr auto maxTurnsPattern = "^Reached maximum number of turns \\((\\d+)\\)$";
constexpr auto escapedCharacterLength = std::size_t {2};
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

// Index just past the JSON string that opens at `start`.
std::size_t skipJsonString(std::string_view text, std::size_t start)
{
    auto index = start + 1;

    while (index < text.size() && text[index] != '"')
    {
        if (text[index] == '\\')
            index += escapedCharacterLength;
        else
            ++index;
    }

    return index + 1;
}

// Index just past the JSON value that starts at `start`.
std::size_t skipJsonValue(std::string_view text, std::size_t start)
{
    auto depth = 0;
    auto index = start;

    while (index < text.size())
    {
        auto character = text[index];

        if (character == '"')
        {
            index = skipJsonString(text, index);

            if (depth == 0)
                return index;

            continue;
        }

        if (character == '{' || character == '[')
            ++depth;

        if (character == '}' || character == ']')
        {
            if (depth == 0)
                return index;

            --depth;

            if (depth == 0)
                return index + 1;
        }

        if (depth == 0 && character == ',')
            return index;

        ++index;
    }

    return index;
}

struct ScientificParts
{
    std::string digits;
    int decimalExponent = 0;
};

// The shortest digits that read back as `value`, and n such that
// value = 0.digits * 10^n, as ECMAScript's Number::toString defines them.
ScientificParts findShortestDigits(double value)
{
    auto buffer = std::array<char, formatBufferSize> {};

    for (auto precision = 0; precision < maximumSignificantDigits; ++precision)
    {
        std::snprintf(buffer.data(), buffer.size(), "%.*e", precision, value);

        if (std::strtod(buffer.data(), nullptr) == value)
            break;
    }

    auto text = std::string {buffer.data()};
    auto exponentAt = text.find('e');
    auto mantissa = text.substr(0, exponentAt);
    auto exponent = std::atoi(text.c_str() + exponentAt + 1);
    auto parts = ScientificParts {};

    for (auto character: mantissa)
    {
        if (character != '.')
            parts.digits += character;
    }

    while (parts.digits.size() > 1 && parts.digits.back() == '0')
        parts.digits.pop_back();

    parts.decimalExponent = exponent + 1;
    return parts;
}

std::string formatExponentForm(const ScientificParts& parts)
{
    auto exponent = parts.decimalExponent - 1;
    auto sign = exponent < 0 ? "-" : "+";
    auto text = parts.digits.substr(0, 1);

    if (parts.digits.size() > 1)
        text += "." + parts.digits.substr(1);

    return text + "e" + sign + std::to_string(std::abs(exponent));
}

std::string readFirstError(const ResultMessage& result)
{
    if (!result.raw.isObject())
        return {};

    auto errors = Miro::Json::find(result.raw.asObject(), "errors");

    if (errors == nullptr || !errors->isArray() || errors->asArray().empty())
        return {};

    const auto& first = errors->asArray()[0];

    if (!first.isString())
        return {};

    return first.asString();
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

std::string removeTopLevelMember(std::string_view objectText, std::string_view key)
{
    auto quotedKey = "\"" + std::string {key} + "\":";
    auto index = std::size_t {1};
    auto memberStart = std::size_t {1};

    while (index < objectText.size() && objectText[index] != '}')
    {
        memberStart = index;
        auto keyEnd = skipJsonString(objectText, index);
        auto valueEnd = skipJsonValue(objectText, keyEnd + 1);
        auto isWanted =
            objectText.substr(memberStart, keyEnd + 1 - memberStart) == quotedKey;

        if (isWanted)
        {
            auto removeFrom = memberStart;
            auto removeTo = valueEnd;

            if (removeTo < objectText.size() && objectText[removeTo] == ',')
                ++removeTo;
            else if (removeFrom > 1 && objectText[removeFrom - 1] == ',')
                --removeFrom;

            return std::string {objectText.substr(0, removeFrom)}
                   + std::string {objectText.substr(removeTo)};
        }

        index = valueEnd;

        if (index < objectText.size() && objectText[index] == ',')
            ++index;
    }

    return std::string {objectText};
}

std::string formatJavaScriptNumber(double value)
{
    if (value == 0.0)
        return "0";

    if (value < 0.0)
        return "-" + formatJavaScriptNumber(-value);

    auto parts = findShortestDigits(value);
    auto digitCount = static_cast<int>(parts.digits.size());
    auto exponent = parts.decimalExponent;

    if (digitCount <= exponent && exponent <= largestDecimalExponent)
    {
        return parts.digits
               + std::string(static_cast<std::size_t>(exponent - digitCount), '0');
    }

    if (0 < exponent && exponent <= largestDecimalExponent)
    {
        auto split = static_cast<std::size_t>(exponent);
        return parts.digits.substr(0, split) + "." + parts.digits.substr(split);
    }

    if (smallestDecimalExponent < exponent && exponent <= 0)
    {
        return "0." + std::string(static_cast<std::size_t>(-exponent), '0')
               + parts.digits;
    }

    return formatExponentForm(parts);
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
            return "Error: Exceeded USD budget (" + formatJavaScriptNumber(budget)
                   + ")";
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
            jsonText = removeTopLevelMember(line, streamOnlyResultMember);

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
