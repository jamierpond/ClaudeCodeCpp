#pragma once

#include <Miro/Reflect.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Command lines parsed and rebuilt by commander.js's rules (the parser Node
// CLIs such as claude use), into a flat options struct per command, keeping
// every argument's original spelling and position so a parse renders back
// exactly. Options a spec does not know are kept as passthrough.
namespace commandline
{
// An option whose value may be left off: `--resume` or `--resume <id>`.
template <typename Value>
struct FlagWithOptionalValue
{
    bool isPresent = false;
    std::optional<Value> value;

    MIRO_REFLECT(isPresent, value)
};

enum class ArgumentKind
{
    option,
    positional,
    subcommand,
    separator,
    passthrough
};

// One run of argv as the parser read it: an option with its values, an
// operand, a subcommand name, `--`, or something not in the spec.
struct ArgumentToken
{
    ArgumentKind kind = ArgumentKind::positional;
    std::vector<std::string> optionNames;
    std::vector<std::string> original;

    MIRO_REFLECT(kind, optionNames, original)
};

// Specialised for each enum a choice option takes: how its values are
// spelled on the command line.
//   static std::optional<Choice> find(std::string_view spelling);
//   static std::string_view spell(Choice value);
template <typename Choice>
struct ChoiceSpellings;

enum class ValueArity
{
    none,
    required,
    optional,
    attachedOnly,
    variadic
};

template <typename Options>
struct OptionBinding
{
    std::vector<std::string> spellings;
    ValueArity arity = ValueArity::none;

    // Called once per value, or once with no value for an option given bare.
    // False when the value is not one the option accepts.
    std::function<bool(Options&, const std::optional<std::string>&)> store;

    std::function<std::vector<std::vector<std::string>>(const Options&)> render;
};

template <typename Options>
struct PositionalBinding
{
    bool isRest = false;
    std::function<bool(Options&, const std::string&)> store;
    std::function<std::vector<std::string>(const Options&)> render;
};

template <typename Options>
struct CommandSpec
{
    // Commander-parsed commands take `--` as the end of options; the few
    // that parse their own argv reject it.
    bool isCommander = true;
    std::vector<OptionBinding<Options>> options;
    std::vector<PositionalBinding<Options>> positionals;
};

using IsSubcommandName = std::function<bool(const std::string&)>;

struct ParseState
{
    const std::vector<std::string>& arguments;
    std::size_t position = 0;
    std::vector<ArgumentToken>& tokens;
};

inline bool isLongOptionSpelling(std::string_view spelling)
{
    return spelling.starts_with("--");
}

inline bool looksLikeOption(std::string_view argument)
{
    return argument.size() > 1 && argument.front() == '-';
}

template <typename Options>
std::vector<std::vector<std::string>> renderFlag(const std::string& spelling,
                                                 bool isSet)
{
    if (!isSet)
        return {};

    return {{spelling}};
}

template <typename Options>
OptionBinding<Options> bindFlag(std::vector<std::string> spellings,
                                bool Options::* field)
{
    auto spelling = spellings.front();
    return {std::move(spellings),
            ValueArity::none,
            [field](Options& options, const std::optional<std::string>&)
            {
                options.*field = true;
                return true;
            },
            [field, spelling](const Options& options)
            { return renderFlag<Options>(spelling, options.*field); }};
}

template <typename Options>
OptionBinding<Options> bindValue(std::vector<std::string> spellings,
                                 std::optional<std::string> Options::* field)
{
    auto spelling = spellings.front();
    return {std::move(spellings),
            ValueArity::required,
            [field](Options& options, const std::optional<std::string>& value)
            {
                options.*field = value;
                return value.has_value();
            },
            [field, spelling](const Options& options)
            {
                auto occurrences = std::vector<std::vector<std::string>> {};

                if (options.*field)
                    occurrences.push_back({spelling, *(options.*field)});

                return occurrences;
            }};
}

template <typename Options, typename Choice>
OptionBinding<Options> bindChoice(std::vector<std::string> spellings,
                                  std::optional<Choice> Options::* field)
{
    auto spelling = spellings.front();
    return {std::move(spellings),
            ValueArity::required,
            [field](Options& options, const std::optional<std::string>& value)
            {
                if (!value)
                    return false;

                auto choice = ChoiceSpellings<Choice>::find(*value);

                if (!choice)
                    return false;

                options.*field = choice;
                return true;
            },
            [field, spelling](const Options& options)
            {
                auto occurrences = std::vector<std::vector<std::string>> {};

                if (options.*field)
                {
                    auto choiceSpelling = std::string {
                        ChoiceSpellings<Choice>::spell(*(options.*field))};
                    occurrences.push_back({spelling, choiceSpelling});
                }

                return occurrences;
            }};
}

inline std::vector<std::string> renderOptionalValue(const std::string& spelling,
                                                    const std::string& value)
{
    if (isLongOptionSpelling(spelling))
        return {spelling + "=" + value};

    return {spelling + value};
}

template <typename Options>
OptionBinding<Options>
    bindOptionalValue(std::vector<std::string> spellings,
                      FlagWithOptionalValue<std::string> Options::* field,
                      ValueArity arity = ValueArity::optional)
{
    auto spelling = spellings.front();
    return {std::move(spellings),
            arity,
            [field](Options& options, const std::optional<std::string>& value)
            {
                (options.*field).isPresent = true;
                (options.*field).value = value;
                return true;
            },
            [field, spelling](const Options& options)
            {
                auto occurrences = std::vector<std::vector<std::string>> {};
                const auto& option = options.*field;

                if (!option.isPresent)
                    return occurrences;

                if (option.value)
                {
                    occurrences.push_back(
                        renderOptionalValue(spelling, *option.value));
                }
                else
                    occurrences.push_back({spelling});

                return occurrences;
            }};
}

template <typename Options, typename Choice>
OptionBinding<Options>
    bindOptionalChoice(std::vector<std::string> spellings,
                       FlagWithOptionalValue<Choice> Options::* field)
{
    auto spelling = spellings.front();
    return {std::move(spellings),
            ValueArity::optional,
            [field](Options& options, const std::optional<std::string>& value)
            {
                if (!value)
                {
                    (options.*field).isPresent = true;
                    return true;
                }

                auto choice = ChoiceSpellings<Choice>::find(*value);

                if (!choice)
                    return false;

                (options.*field).isPresent = true;
                (options.*field).value = choice;
                return true;
            },
            [field, spelling](const Options& options)
            {
                auto occurrences = std::vector<std::vector<std::string>> {};
                const auto& option = options.*field;

                if (!option.isPresent)
                    return occurrences;

                if (option.value)
                {
                    auto choiceSpelling =
                        std::string {ChoiceSpellings<Choice>::spell(*option.value)};
                    occurrences.push_back(
                        renderOptionalValue(spelling, choiceSpelling));
                }
                else
                {
                    occurrences.push_back({spelling});
                }

                return occurrences;
            }};
}

template <typename Options>
OptionBinding<Options> bindValueList(std::vector<std::string> spellings,
                                     std::vector<std::string> Options::* field,
                                     ValueArity arity)
{
    auto spelling = spellings.front();
    return {std::move(spellings),
            arity,
            [field](Options& options, const std::optional<std::string>& value)
            {
                if (!value)
                    return false;

                (options.*field).push_back(*value);
                return true;
            },
            [field, spelling](const Options& options)
            {
                auto occurrences = std::vector<std::vector<std::string>> {};

                for (const auto& value: options.*field)
                    occurrences.push_back({spelling, value});

                return occurrences;
            }};
}

template <typename Options>
std::vector<OptionBinding<Options>>
    bindNegatable(std::string positiveSpelling,
                  std::string negativeSpelling,
                  std::optional<bool> Options::* field)
{
    auto positive = OptionBinding<Options> {
        {positiveSpelling},
        ValueArity::none,
        [field](Options& options, const std::optional<std::string>&)
        {
            options.*field = true;
            return true;
        },
        [field, positiveSpelling, negativeSpelling](const Options& options)
        {
            auto occurrences = std::vector<std::vector<std::string>> {};

            if (!(options.*field))
                return occurrences;

            if (*(options.*field))
                occurrences.push_back({positiveSpelling});
            else
                occurrences.push_back({negativeSpelling});

            return occurrences;
        }};

    auto negative = OptionBinding<Options> {
        {negativeSpelling},
        ValueArity::none,
        [field](Options& options, const std::optional<std::string>&)
        {
            options.*field = false;
            return true;
        },
        [](const Options&) { return std::vector<std::vector<std::string>> {}; }};

    return {positive, negative};
}

template <typename Options>
PositionalBinding<Options>
    bindPositional(std::optional<std::string> Options::* field)
{
    return {false,
            [field](Options& options, const std::string& value)
            {
                options.*field = value;
                return true;
            },
            [field](const Options& options)
            {
                if (options.*field)
                    return std::vector<std::string> {*(options.*field)};

                return std::vector<std::string> {};
            }};
}

template <typename Options, typename Choice>
PositionalBinding<Options>
    bindChoicePositional(std::optional<Choice> Options::* field)
{
    return {false,
            [field](Options& options, const std::string& value)
            {
                auto choice = ChoiceSpellings<Choice>::find(value);

                if (!choice)
                    return false;

                options.*field = choice;
                return true;
            },
            [field](const Options& options)
            {
                if (options.*field)
                {
                    return std::vector<std::string> {std::string {
                        ChoiceSpellings<Choice>::spell(*(options.*field))}};
                }

                return std::vector<std::string> {};
            }};
}

template <typename Options>
PositionalBinding<Options>
    bindRestPositional(std::vector<std::string> Options::* field)
{
    return {true,
            [field](Options& options, const std::string& value)
            {
                (options.*field).push_back(value);
                return true;
            },
            [field](const Options& options) { return options.*field; }};
}

template <typename Options>
std::optional<std::size_t> findOptionBinding(const CommandSpec<Options>& spec,
                                             std::string_view spelling)
{
    for (std::size_t index = 0; index < spec.options.size(); ++index)
    {
        for (const auto& candidate: spec.options[index].spellings)
        {
            if (candidate == spelling)
                return index;
        }
    }

    return std::nullopt;
}

std::vector<std::string>
    renderPassthroughAndPositionals(bool isCommander,
                                    const std::vector<std::string>& passthrough,
                                    const std::vector<std::string>& positionals,
                                    bool hasOpenEndedOption);

template <typename Options>
std::vector<std::string> renderOptions(const CommandSpec<Options>& spec,
                                       const Options& options,
                                       const std::vector<std::string>& path)
{
    auto arguments = path;
    auto hasOpenEndedOption = false;

    for (const auto& binding: spec.options)
    {
        for (auto& occurrence: binding.render(options))
        {
            auto isBareOptional = binding.arity == ValueArity::optional
                                  && occurrence.size() == 1
                                  && occurrence.front() == binding.spellings.front();
            hasOpenEndedOption = hasOpenEndedOption || isBareOptional
                                 || binding.arity == ValueArity::variadic;

            for (auto& token: occurrence)
                arguments.push_back(std::move(token));
        }
    }

    auto positionals = std::vector<std::string> {};

    for (const auto& binding: spec.positionals)
    {
        for (auto& value: binding.render(options))
            positionals.push_back(std::move(value));
    }

    for (auto& token: renderPassthroughAndPositionals(
             spec.isCommander, options.passthrough, positionals, hasOpenEndedOption))
    {
        arguments.push_back(std::move(token));
    }

    return arguments;
}

struct OptionTokenParts
{
    std::string spelling;
    std::optional<std::string> attachedValue;
};

OptionTokenParts splitLongOption(const std::string& argument);

// Commander's rules for one option at state.position: a required value is
// the next argument whatever it looks like, an optional one only if it does
// not look like an option, a variadic one every argument up to the next
// option. Returns false if the option could not be stored as given.
template <typename Options>
bool consumeOptionValues(const OptionBinding<Options>& binding,
                         Options& options,
                         ParseState& state,
                         const std::optional<std::string>& attachedValue,
                         std::vector<std::string>& original)
{
    const auto& arguments = state.arguments;
    auto hasNext = [&] { return state.position < arguments.size(); };

    switch (binding.arity)
    {
        case ValueArity::none:
            return !attachedValue && binding.store(options, std::nullopt);

        case ValueArity::attachedOnly:
            return binding.store(options, attachedValue);

        case ValueArity::required:
        {
            if (attachedValue)
                return binding.store(options, attachedValue);

            if (!hasNext())
                return false;

            original.push_back(arguments[state.position]);
            return binding.store(options, arguments[state.position++]);
        }

        case ValueArity::optional:
        {
            if (attachedValue)
                return binding.store(options, attachedValue);

            if (hasNext() && !looksLikeOption(arguments[state.position]))
            {
                original.push_back(arguments[state.position]);
                return binding.store(options, arguments[state.position++]);
            }

            return binding.store(options, std::nullopt);
        }

        case ValueArity::variadic:
        {
            auto isStored = true;
            auto valueCount = std::size_t {0};

            if (attachedValue)
            {
                isStored = binding.store(options, attachedValue);
                ++valueCount;
            }

            while (hasNext() && !looksLikeOption(arguments[state.position]))
            {
                original.push_back(arguments[state.position]);
                isStored =
                    binding.store(options, arguments[state.position++]) && isStored;
                ++valueCount;
            }

            return isStored && valueCount > 0;
        }
    }

    return false;
}

template <typename Options>
void recordPassthrough(Options& options,
                       ParseState& state,
                       const std::vector<std::string>& original)
{
    for (const auto& argument: original)
        options.passthrough.push_back(argument);

    state.tokens.push_back({ArgumentKind::passthrough, {}, original});
}

template <typename Options>
void parseLongOption(const CommandSpec<Options>& spec,
                     Options& options,
                     ParseState& state)
{
    const auto& argument = state.arguments[state.position++];
    auto parts = splitLongOption(argument);
    auto original = std::vector<std::string> {argument};
    auto index = findOptionBinding(spec, parts.spelling);

    if (!index)
    {
        recordPassthrough(options, state, original);
        return;
    }

    const auto& binding = spec.options[*index];
    auto scratch = options;

    if (!consumeOptionValues(binding, scratch, state, parts.attachedValue, original))
    {
        recordPassthrough(options, state, original);
        return;
    }

    options = std::move(scratch);
    state.tokens.push_back(
        {ArgumentKind::option, {binding.spellings.front()}, std::move(original)});
}

// "-pc" is -p then -c; "-dhooks" is -d with the value "hooks".
template <typename Options>
void parseShortOptions(const CommandSpec<Options>& spec,
                       Options& options,
                       ParseState& state)
{
    const auto& argument = state.arguments[state.position++];
    auto original = std::vector<std::string> {argument};
    auto names = std::vector<std::string> {};
    auto scratch = options;
    auto letters = std::string_view {argument}.substr(1);

    while (!letters.empty())
    {
        auto spelling = std::string {"-"} + letters.front();
        auto index = findOptionBinding(spec, spelling);

        if (!index)
        {
            recordPassthrough(options, state, original);
            return;
        }

        const auto& binding = spec.options[*index];
        names.push_back(binding.spellings.front());
        letters.remove_prefix(1);

        if (binding.arity == ValueArity::none)
        {
            binding.store(scratch, std::nullopt);
            continue;
        }

        auto attached = std::optional<std::string> {};

        if (!letters.empty())
            attached = std::string {letters};

        if (!consumeOptionValues(binding, scratch, state, attached, original))
        {
            recordPassthrough(options, state, original);
            return;
        }

        break;
    }

    options = std::move(scratch);
    state.tokens.push_back(
        {ArgumentKind::option, std::move(names), std::move(original)});
}

template <typename Options>
void storePositional(const CommandSpec<Options>& spec,
                     Options& options,
                     std::size_t& positionalIndex,
                     ParseState& state)
{
    const auto& argument = state.arguments[state.position++];

    if (positionalIndex >= spec.positionals.size())
    {
        recordPassthrough(options, state, {argument});
        return;
    }

    const auto& binding = spec.positionals[positionalIndex];

    if (!binding.store(options, argument))
    {
        recordPassthrough(options, state, {argument});
        return;
    }

    if (!binding.isRest)
        ++positionalIndex;

    state.tokens.push_back({ArgumentKind::positional, {}, {argument}});
}

// Parses from state.position. Stops on the first operand that names a
// subcommand, before any operand of this command, and returns true; the
// caller then parses the rest as that subcommand.
template <typename Options>
bool parseCommandArguments(const CommandSpec<Options>& spec,
                           Options& options,
                           ParseState& state,
                           const IsSubcommandName& isSubcommandName)
{
    auto positionalIndex = std::size_t {0};
    auto hasSeenOperand = false;
    auto isAfterSeparator = false;

    while (state.position < state.arguments.size())
    {
        const auto& argument = state.arguments[state.position];

        if (isAfterSeparator || !looksLikeOption(argument))
        {
            if (!hasSeenOperand && !isAfterSeparator && isSubcommandName(argument))
                return true;

            hasSeenOperand = true;
            storePositional(spec, options, positionalIndex, state);
            continue;
        }

        if (argument == "--" && spec.isCommander)
        {
            ++state.position;
            isAfterSeparator = true;
            state.tokens.push_back({ArgumentKind::separator, {}, {argument}});
            continue;
        }

        if (isLongOptionSpelling(argument))
            parseLongOption(spec, options, state);
        else
            parseShortOptions(spec, options, state);
    }

    return false;
}
} // namespace commandline
