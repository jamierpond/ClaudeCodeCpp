#pragma once

#include <CommandLine.h>

#include <optional>
#include <string>
#include <string_view>

namespace claudecli
{
enum class PermissionMode
{
    acceptEdits,
    automatic,
    bypassPermissions,
    manual,
    dontAsk,
    plan
};

enum class OutputFormat
{
    text,
    json,
    streamJson
};

enum class InputFormat
{
    text,
    streamJson
};

enum class EffortLevel
{
    low,
    medium,
    high,
    xhigh,
    max
};

enum class PromptSuggestionsChoice
{
    trueWord,
    falseWord,
    one,
    zero,
    yes,
    no,
    on,
    off
};

enum class SystemPromptSnapshot
{
    on,
    off
};

enum class PermissionPromptTarget
{
    host,
    none
};

enum class ConfigurationScope
{
    local,
    user,
    project
};

enum class McpTransport
{
    stdio,
    sse,
    http
};

enum class PluginScope
{
    user,
    project,
    local,
    managed
};

enum class ImportSource
{
    codex,
    gemini,
    cursor
};

enum class EvalAblation
{
    none,
    withWithout
};

enum class EvalMocks
{
    record,
    off
};

enum class ValidationProfile
{
    directory
};

std::string_view getSpelling(PermissionMode value);
std::string_view getSpelling(OutputFormat value);
std::string_view getSpelling(InputFormat value);
std::string_view getSpelling(EffortLevel value);
std::string_view getSpelling(PromptSuggestionsChoice value);
std::string_view getSpelling(SystemPromptSnapshot value);
std::string_view getSpelling(PermissionPromptTarget value);
std::string_view getSpelling(ConfigurationScope value);
std::string_view getSpelling(McpTransport value);
std::string_view getSpelling(PluginScope value);
std::string_view getSpelling(ImportSource value);
std::string_view getSpelling(EvalAblation value);
std::string_view getSpelling(EvalMocks value);
std::string_view getSpelling(ValidationProfile value);

template <typename Choice>
std::optional<Choice> findChoice(std::string_view spelling);

template <>
std::optional<PermissionMode> findChoice<PermissionMode>(std::string_view spelling);

template <>
std::optional<OutputFormat> findChoice<OutputFormat>(std::string_view spelling);

template <>
std::optional<InputFormat> findChoice<InputFormat>(std::string_view spelling);

template <>
std::optional<EffortLevel> findChoice<EffortLevel>(std::string_view spelling);

template <>
std::optional<PromptSuggestionsChoice>
    findChoice<PromptSuggestionsChoice>(std::string_view spelling);

template <>
std::optional<SystemPromptSnapshot>
    findChoice<SystemPromptSnapshot>(std::string_view spelling);

template <>
std::optional<PermissionPromptTarget>
    findChoice<PermissionPromptTarget>(std::string_view spelling);

template <>
std::optional<ConfigurationScope>
    findChoice<ConfigurationScope>(std::string_view spelling);

template <>
std::optional<McpTransport> findChoice<McpTransport>(std::string_view spelling);

template <>
std::optional<PluginScope> findChoice<PluginScope>(std::string_view spelling);

template <>
std::optional<ImportSource> findChoice<ImportSource>(std::string_view spelling);

template <>
std::optional<EvalAblation> findChoice<EvalAblation>(std::string_view spelling);

template <>
std::optional<EvalMocks> findChoice<EvalMocks>(std::string_view spelling);

template <>
std::optional<ValidationProfile>
    findChoice<ValidationProfile>(std::string_view spelling);
} // namespace claudecli

template <typename Choice>
    requires requires(Choice value) { claudecli::getSpelling(value); }
struct commandline::ChoiceSpellings<Choice>
{
    static std::optional<Choice> find(std::string_view spelling)
    {
        return claudecli::findChoice<Choice>(spelling);
    }

    static std::string_view spell(Choice value)
    {
        return claudecli::getSpelling(value);
    }
};
