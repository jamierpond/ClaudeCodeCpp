#include "TestSupport.h"

#include <Commands.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace claudecli;

namespace
{
constexpr auto inputSuffix = std::string_view {".input.txt"};
constexpr auto goldenSuffix = std::string_view {".txt"};

std::string printCommandAsJson(const Command& command)
{
    return std::visit([](const auto& alternative)
                      { return Miro::toJSONString(alternative); },
                      command);
}

std::vector<std::string> listArgvGoldenNames()
{
    auto options = eacp::Files::DirectoryOptions {};
    options.pattern = "*.input.txt";
    auto names = std::vector<std::string> {};

    for (const auto& file:
         eacp::Files::listFiles(testsupport::getGoldenPath("argv"), options))
    {
        auto fileName = file.fileName();
        names.push_back(fileName.substr(0, fileName.size() - inputSuffix.size()));
    }

    return names;
}

std::vector<std::string> readArgv(const std::string& name, std::string_view suffix)
{
    return testsupport::readGoldenLines("argv/" + name + std::string {suffix});
}

template <typename Alternative>
const Alternative& requireAlternative(const Command& command)
{
    check(std::holds_alternative<Alternative>(command));
    return std::get<Alternative>(command);
}
} // namespace

auto tEveryCommandHasAGolden =
    test("Commands/a golden exists for every command") = []
{
    constexpr auto commandCount = std::variant_size_v<Command> - 1;
    check(listArgvGoldenNames().size() == commandCount);
};

auto tGoldens = test("Commands/every option builds its golden argv") = []
{
    for (const auto& name: listArgvGoldenNames())
    {
        auto typed = readArgv(name, inputSuffix);
        auto expected = readArgv(name, goldenSuffix);
        auto parsed = parseArguments(typed);
        auto built = toArguments(parsed.command);

        if (built != expected)
            std::printf("golden mismatch: %s\n", name.c_str());

        check(built == expected);
    }
};

auto tRoundTrip = test("Commands/parse then render keeps order and spelling") = []
{
    for (const auto& name: listArgvGoldenNames())
    {
        auto typed = readArgv(name, inputSuffix);
        auto parsed = parseArguments(typed);
        check(renderArguments(parsed) == typed);
    }
};

auto tCanonicalIsStable =
    test("Commands/canonical argv parses back to the same command") = []
{
    for (const auto& name: listArgvGoldenNames())
    {
        auto parsed = parseArguments(readArgv(name, inputSuffix));
        auto reparsed = parseArguments(toArguments(parsed.command));
        check(printCommandAsJson(reparsed.command)
              == printCommandAsJson(parsed.command));
        check(toArguments(reparsed.command) == toArguments(parsed.command));
    }
};

auto tNoPassthroughInGoldens =
    test("Commands/golden inputs are understood entirely") = []
{
    for (const auto& name: listArgvGoldenNames())
    {
        auto parsed = parseArguments(readArgv(name, inputSuffix));
        auto hasPassthrough = std::visit(
            [](const auto& alternative) { return !alternative.passthrough.empty(); },
            parsed.command);

        if (hasPassthrough)
            std::printf("unexpected passthrough: %s\n", name.c_str());

        check(!hasPassthrough);
    }
};

auto tUnknownOptionsStayInPlace =
    test("Commands/unknown options are kept in their original position") = []
{
    auto arguments = std::vector<std::string> {
        "--model", "haiku", "--brand-new-flag", "value", "-x", "--verbose", "hello"};
    auto parsed = parseArguments(arguments);
    const auto& session = requireAlternative<SessionCommand>(parsed.command);

    check(renderArguments(parsed) == arguments);
    check(session.model == std::optional<std::string> {"haiku"});
    check(session.verbose);
    check(session.passthrough
          == std::vector<std::string> {"--brand-new-flag", "-x", "hello"});
    check(session.prompt == std::optional<std::string> {"value"});
    check(parsed.tokens[1].kind == ArgumentKind::passthrough);
};

auto tSeparator = test("Commands/-- ends options for commander commands") = []
{
    auto arguments = std::vector<std::string> {"-p", "--", "--not-an-option"};
    auto parsed = parseArguments(arguments);
    const auto& session = requireAlternative<SessionCommand>(parsed.command);

    check(session.print);
    check(session.prompt == std::optional<std::string> {"--not-an-option"});
    check(renderArguments(parsed) == arguments);
    check(toArguments(parsed.command)
          == std::vector<std::string> {"--print", "--", "--not-an-option"});
};

auto tSeparatorAfterSubcommand =
    test("Commands/mcp add keeps the server's own flags") = []
{
    auto arguments = std::vector<std::string> {
        "mcp", "add", "my-server", "-e", "KEY=1", "--", "npx", "server", "--flag"};
    auto parsed = parseArguments(arguments);
    const auto& add = requireAlternative<McpAddCommand>(parsed.command);

    check(add.name == std::optional<std::string> {"my-server"});
    check(add.environment == std::vector<std::string> {"KEY=1"});
    check(add.commandOrUrl == std::optional<std::string> {"npx"});
    check(add.arguments == std::vector<std::string> {"server", "--flag"});
    check(renderArguments(parsed) == arguments);
};

auto tSeparatorIsNotSpecialForLogs = test("Commands/logs parses its own argv") = []
{
    auto parsed = parseArguments({"logs", "--", "abc"});
    const auto& logs = requireAlternative<LogsCommand>(parsed.command);

    check(logs.passthrough == std::vector<std::string> {"--"});
    check(logs.target == std::optional<std::string> {"abc"});
};

auto tOptionalValues = test("Commands/optional values take only a non-option") = []
{
    auto parsed = parseArguments({"--resume", "--verbose"});
    const auto& session = requireAlternative<SessionCommand>(parsed.command);

    check(session.resume.isPresent);
    check(!session.resume.value);
    check(session.verbose);

    auto withValue = parseArguments({"-r", "abc", "hello"});
    const auto& resumed = requireAlternative<SessionCommand>(withValue.command);
    check(resumed.resume.value == std::optional<std::string> {"abc"});
    check(resumed.prompt == std::optional<std::string> {"hello"});
};

auto tBareOptionalBeforePrompt =
    test("Commands/a bare optional value is not given the prompt when rebuilt") = []
{
    auto command = SessionCommand {};
    command.resume.isPresent = true;
    command.prompt = "hello";

    check(toArguments(command)
          == std::vector<std::string> {"--resume", "--", "hello"});
};

auto tFusedShortFlags = test("Commands/fused short flags and attached values") = []
{
    auto parsed = parseArguments({"-pc", "-dapi"});
    const auto& session = requireAlternative<SessionCommand>(parsed.command);

    check(session.print);
    check(session.continueConversation);
    check(session.debug.value == std::optional<std::string> {"api"});
    check(parsed.tokens[0].optionNames
          == std::vector<std::string> {"--print", "--continue"});
};

auto tBadChoiceIsPassedThrough =
    test("Commands/an invalid choice is left for claude") = []
{
    auto arguments = std::vector<std::string> {"--effort", "extreme", "hi"};
    auto parsed = parseArguments(arguments);
    const auto& session = requireAlternative<SessionCommand>(parsed.command);

    check(!session.effort);
    check(session.passthrough == std::vector<std::string> {"--effort", "extreme"});
    check(session.prompt == std::optional<std::string> {"hi"});
    check(renderArguments(parsed) == arguments);
};

auto tAliases = test("Commands/subcommand aliases") = []
{
    requireAlternative<StopCommand>(parseArguments({"kill", "abc"}).command);
    requireAlternative<UpdateCommand>(parseArguments({"upgrade"}).command);
    requireAlternative<PluginInstallCommand>(
        parseArguments({"plugins", "i", "x@y"}).command);
    requireAlternative<PluginMarketplaceRemoveCommand>(
        parseArguments({"plugin", "marketplace", "rm", "m"}).command);
    requireAlternative<PluginEvalInitCommand>(
        parseArguments({"plugin", "eval", "init"}).command);
};

auto tGroups = test("Commands/a group alone is a group command") = []
{
    auto group = requireAlternative<GroupCommand>(parseArguments({"mcp"}).command);
    check(group.path == std::vector<std::string> {"mcp"});

    auto help = parseArguments({"plugin", "marketplace", "--help"});
    const auto& marketplace = requireAlternative<GroupCommand>(help.command);
    check(marketplace.help);
    check(getCommandPath(help.command)
          == std::vector<std::string> {"plugin", "marketplace"});
};

auto tPromptNamedLikeNothing = test("Commands/a prompt is not a subcommand") = []
{
    auto parsed = parseArguments({"help"});
    const auto& session = requireAlternative<SessionCommand>(parsed.command);
    check(session.prompt == std::optional<std::string> {"help"});
};

auto tOptionsBeforeSubcommand =
    test("Commands/options before a subcommand stay with it as passthrough") = []
{
    auto arguments = std::vector<std::string> {"--verbose", "doctor"};
    auto parsed = parseArguments(arguments);
    const auto& doctor = requireAlternative<DoctorCommand>(parsed.command);

    check(doctor.passthrough == std::vector<std::string> {"--verbose"});
    check(renderArguments(parsed) == arguments);
};

auto tBuildFromScratch = test("Commands/building a session in code") = []
{
    auto command = SessionCommand {};
    command.print = true;
    command.model = "haiku";
    command.permissionMode = PermissionMode::automatic;
    command.outputFormat = OutputFormat::streamJson;
    command.allowedTools = {"Read", "Bash(git *)"};
    command.prompt = "hello";

    auto expected = std::vector<std::string> {"--allowedTools",
                                              "Read",
                                              "--allowedTools",
                                              "Bash(git *)",
                                              "--model",
                                              "haiku",
                                              "--output-format",
                                              "stream-json",
                                              "--permission-mode",
                                              "auto",
                                              "--print",
                                              "--",
                                              "hello"};
    check(toArguments(command) == expected);
};
