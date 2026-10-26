#include "Choices.h"

#include <array>
#include <utility>

namespace claudecli
{
namespace
{
template <typename Choice, std::size_t count>
using SpellingTable = std::array<std::pair<Choice, std::string_view>, count>;

constexpr auto permissionModes = SpellingTable<PermissionMode, 6> {{
    {PermissionMode::acceptEdits, "acceptEdits"},
    {PermissionMode::automatic, "auto"},
    {PermissionMode::bypassPermissions, "bypassPermissions"},
    {PermissionMode::manual, "manual"},
    {PermissionMode::dontAsk, "dontAsk"},
    {PermissionMode::plan, "plan"},
}};

constexpr auto outputFormats = SpellingTable<OutputFormat, 3> {{
    {OutputFormat::text, "text"},
    {OutputFormat::json, "json"},
    {OutputFormat::streamJson, "stream-json"},
}};

constexpr auto inputFormats = SpellingTable<InputFormat, 2> {{
    {InputFormat::text, "text"},
    {InputFormat::streamJson, "stream-json"},
}};

constexpr auto effortLevels = SpellingTable<EffortLevel, 5> {{
    {EffortLevel::low, "low"},
    {EffortLevel::medium, "medium"},
    {EffortLevel::high, "high"},
    {EffortLevel::xhigh, "xhigh"},
    {EffortLevel::max, "max"},
}};

constexpr auto promptSuggestionsChoices =
    SpellingTable<PromptSuggestionsChoice, 8> {{
        {PromptSuggestionsChoice::trueWord, "true"},
        {PromptSuggestionsChoice::falseWord, "false"},
        {PromptSuggestionsChoice::one, "1"},
        {PromptSuggestionsChoice::zero, "0"},
        {PromptSuggestionsChoice::yes, "yes"},
        {PromptSuggestionsChoice::no, "no"},
        {PromptSuggestionsChoice::on, "on"},
        {PromptSuggestionsChoice::off, "off"},
    }};

constexpr auto systemPromptSnapshots = SpellingTable<SystemPromptSnapshot, 2> {{
    {SystemPromptSnapshot::on, "on"},
    {SystemPromptSnapshot::off, "off"},
}};

constexpr auto permissionPromptTargets = SpellingTable<PermissionPromptTarget, 2> {{
    {PermissionPromptTarget::host, "host"},
    {PermissionPromptTarget::none, "none"},
}};

constexpr auto configurationScopes = SpellingTable<ConfigurationScope, 3> {{
    {ConfigurationScope::local, "local"},
    {ConfigurationScope::user, "user"},
    {ConfigurationScope::project, "project"},
}};

constexpr auto mcpTransports = SpellingTable<McpTransport, 3> {{
    {McpTransport::stdio, "stdio"},
    {McpTransport::sse, "sse"},
    {McpTransport::http, "http"},
}};

constexpr auto pluginScopes = SpellingTable<PluginScope, 4> {{
    {PluginScope::user, "user"},
    {PluginScope::project, "project"},
    {PluginScope::local, "local"},
    {PluginScope::managed, "managed"},
}};

constexpr auto importSources = SpellingTable<ImportSource, 3> {{
    {ImportSource::codex, "codex"},
    {ImportSource::gemini, "gemini"},
    {ImportSource::cursor, "cursor"},
}};

constexpr auto evalAblations = SpellingTable<EvalAblation, 2> {{
    {EvalAblation::none, "none"},
    {EvalAblation::withWithout, "with-without"},
}};

constexpr auto evalMocks = SpellingTable<EvalMocks, 2> {{
    {EvalMocks::record, "record"},
    {EvalMocks::off, "off"},
}};

constexpr auto validationProfiles = SpellingTable<ValidationProfile, 1> {{
    {ValidationProfile::directory, "directory"},
}};

template <typename Choice, std::size_t count>
std::string_view lookUpSpelling(const SpellingTable<Choice, count>& table,
                                Choice value)
{
    for (const auto& [choice, spelling]: table)
    {
        if (choice == value)
            return spelling;
    }

    return {};
}

template <typename Choice, std::size_t count>
std::optional<Choice> lookUpChoice(const SpellingTable<Choice, count>& table,
                                   std::string_view spelling)
{
    for (const auto& [choice, candidate]: table)
    {
        if (candidate == spelling)
            return choice;
    }

    return std::nullopt;
}
} // namespace

std::string_view getSpelling(PermissionMode value)
{
    return lookUpSpelling(permissionModes, value);
}

std::string_view getSpelling(OutputFormat value)
{
    return lookUpSpelling(outputFormats, value);
}

std::string_view getSpelling(InputFormat value)
{
    return lookUpSpelling(inputFormats, value);
}

std::string_view getSpelling(EffortLevel value)
{
    return lookUpSpelling(effortLevels, value);
}

std::string_view getSpelling(PromptSuggestionsChoice value)
{
    return lookUpSpelling(promptSuggestionsChoices, value);
}

std::string_view getSpelling(SystemPromptSnapshot value)
{
    return lookUpSpelling(systemPromptSnapshots, value);
}

std::string_view getSpelling(PermissionPromptTarget value)
{
    return lookUpSpelling(permissionPromptTargets, value);
}

std::string_view getSpelling(ConfigurationScope value)
{
    return lookUpSpelling(configurationScopes, value);
}

std::string_view getSpelling(McpTransport value)
{
    return lookUpSpelling(mcpTransports, value);
}

std::string_view getSpelling(PluginScope value)
{
    return lookUpSpelling(pluginScopes, value);
}

std::string_view getSpelling(ImportSource value)
{
    return lookUpSpelling(importSources, value);
}

std::string_view getSpelling(EvalAblation value)
{
    return lookUpSpelling(evalAblations, value);
}

std::string_view getSpelling(EvalMocks value)
{
    return lookUpSpelling(evalMocks, value);
}

std::string_view getSpelling(ValidationProfile value)
{
    return lookUpSpelling(validationProfiles, value);
}

template <>
std::optional<PermissionMode> findChoice<PermissionMode>(std::string_view spelling)
{
    return lookUpChoice(permissionModes, spelling);
}

template <>
std::optional<OutputFormat> findChoice<OutputFormat>(std::string_view spelling)
{
    return lookUpChoice(outputFormats, spelling);
}

template <>
std::optional<InputFormat> findChoice<InputFormat>(std::string_view spelling)
{
    return lookUpChoice(inputFormats, spelling);
}

template <>
std::optional<EffortLevel> findChoice<EffortLevel>(std::string_view spelling)
{
    return lookUpChoice(effortLevels, spelling);
}

template <>
std::optional<PromptSuggestionsChoice>
    findChoice<PromptSuggestionsChoice>(std::string_view spelling)
{
    return lookUpChoice(promptSuggestionsChoices, spelling);
}

template <>
std::optional<SystemPromptSnapshot>
    findChoice<SystemPromptSnapshot>(std::string_view spelling)
{
    return lookUpChoice(systemPromptSnapshots, spelling);
}

template <>
std::optional<PermissionPromptTarget>
    findChoice<PermissionPromptTarget>(std::string_view spelling)
{
    return lookUpChoice(permissionPromptTargets, spelling);
}

template <>
std::optional<ConfigurationScope>
    findChoice<ConfigurationScope>(std::string_view spelling)
{
    return lookUpChoice(configurationScopes, spelling);
}

template <>
std::optional<McpTransport> findChoice<McpTransport>(std::string_view spelling)
{
    return lookUpChoice(mcpTransports, spelling);
}

template <>
std::optional<PluginScope> findChoice<PluginScope>(std::string_view spelling)
{
    return lookUpChoice(pluginScopes, spelling);
}

template <>
std::optional<ImportSource> findChoice<ImportSource>(std::string_view spelling)
{
    return lookUpChoice(importSources, spelling);
}

template <>
std::optional<EvalAblation> findChoice<EvalAblation>(std::string_view spelling)
{
    return lookUpChoice(evalAblations, spelling);
}

template <>
std::optional<EvalMocks> findChoice<EvalMocks>(std::string_view spelling)
{
    return lookUpChoice(evalMocks, spelling);
}

template <>
std::optional<ValidationProfile>
    findChoice<ValidationProfile>(std::string_view spelling)
{
    return lookUpChoice(validationProfiles, spelling);
}
} // namespace claudecli
