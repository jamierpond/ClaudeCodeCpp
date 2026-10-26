#include <CommandLine.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace commandline;

namespace
{
enum class Colour
{
    red,
    green
};
} // namespace

template <>
struct commandline::ChoiceSpellings<Colour>
{
    static std::optional<Colour> find(std::string_view spelling)
    {
        if (spelling == "red")
            return Colour::red;

        if (spelling == "green")
            return Colour::green;

        return std::nullopt;
    }

    static std::string_view spell(Colour value)
    {
        if (value == Colour::red)
            return "red";

        return "green";
    }
};

namespace
{
struct ExampleOptions
{
    bool verbose = false;
    std::optional<std::string> name;
    std::optional<Colour> colour;
    FlagWithOptionalValue<std::string> resume;
    std::vector<std::string> files;
    std::optional<std::string> target;
    std::vector<std::string> passthrough;
};

CommandSpec<ExampleOptions> makeExampleSpec()
{
    auto spec = CommandSpec<ExampleOptions> {};
    spec.options.push_back(
        bindFlag<ExampleOptions>({"--verbose", "-v"}, &ExampleOptions::verbose));
    spec.options.push_back(
        bindValue<ExampleOptions>({"--name", "-n"}, &ExampleOptions::name));
    spec.options.push_back(
        bindChoice<ExampleOptions, Colour>({"--colour"}, &ExampleOptions::colour));
    spec.options.push_back(bindOptionalValue<ExampleOptions>(
        {"--resume", "-r"}, &ExampleOptions::resume));
    spec.options.push_back(bindValueList<ExampleOptions>(
        {"--file"}, &ExampleOptions::files, ValueArity::variadic));
    spec.positionals.push_back(
        bindPositional<ExampleOptions>(&ExampleOptions::target));
    return spec;
}

struct ParsedExample
{
    ExampleOptions options;
    std::vector<ArgumentToken> tokens;
};

ParsedExample parseExample(const std::vector<std::string>& arguments)
{
    auto parsed = ParsedExample {};
    auto state = ParseState {arguments, 0, parsed.tokens};
    parseCommandArguments(makeExampleSpec(),
                          parsed.options,
                          state,
                          [](const std::string&) { return false; });
    return parsed;
}

std::vector<std::string> renderOriginal(const std::vector<ArgumentToken>& tokens)
{
    auto arguments = std::vector<std::string> {};

    for (const auto& token: tokens)
    {
        for (const auto& argument: token.original)
            arguments.push_back(argument);
    }

    return arguments;
}
} // namespace

auto tOptions = test("CommandLine/options, values and an operand") = []
{
    auto arguments = std::vector<std::string> {
        "-v", "--name=x", "--colour", "green", "--file", "a", "b", "--", "-target"};
    auto parsed = parseExample(arguments);

    check(parsed.options.verbose);
    check(parsed.options.name == std::optional<std::string> {"x"});
    check(parsed.options.colour == Colour::green);
    check(parsed.options.files == std::vector<std::string> {"a", "b"});
    check(parsed.options.target == std::optional<std::string> {"-target"});
    check(renderOriginal(parsed.tokens) == arguments);
};

auto tCanonical = test("CommandLine/canonical rendering") = []
{
    auto parsed = parseExample({"-vrabc", "t", "--file", "a", "b"});
    auto expected = std::vector<std::string> {
        "--verbose", "--resume=abc", "--file", "a", "--file", "b", "--", "t"};

    check(renderOptions(makeExampleSpec(), parsed.options, {}) == expected);
};

auto tPassthrough =
    test("CommandLine/unknown options and bad choices pass through") = []
{
    auto arguments =
        std::vector<std::string> {"--later", "--colour", "blue", "-x", "t", "extra"};
    auto parsed = parseExample(arguments);

    check(
        parsed.options.passthrough
        == std::vector<std::string> {"--later", "--colour", "blue", "-x", "extra"});
    check(parsed.options.target == std::optional<std::string> {"t"});
    check(renderOriginal(parsed.tokens) == arguments);
};

auto tOptionalValue =
    test("CommandLine/an optional value never takes an option") = []
{
    auto parsed = parseExample({"--resume", "--verbose"});

    check(parsed.options.resume.isPresent);
    check(!parsed.options.resume.value);
    check(parsed.options.verbose);
};
