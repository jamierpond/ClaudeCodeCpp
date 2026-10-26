#include "CommandTables.h"

namespace claudecli
{
namespace parsing
{
std::vector<std::string>
    renderPassthroughAndPositionals(bool isCommander,
                                    const std::vector<std::string>& passthrough,
                                    const std::vector<std::string>& positionals,
                                    bool hasOpenEndedOption)
{
    auto arguments = passthrough;

    if (positionals.empty())
        return arguments;

    auto hasOptionLikePositional = false;

    for (const auto& positional: positionals)
    {
        hasOptionLikePositional =
            hasOptionLikePositional || looksLikeOption(positional);
    }

    if (isCommander && (hasOptionLikePositional || hasOpenEndedOption))
        arguments.emplace_back("--");

    for (const auto& positional: positionals)
        arguments.push_back(positional);

    return arguments;
}

OptionTokenParts splitLongOption(const std::string& argument)
{
    auto equals = argument.find('=');

    if (equals == std::string::npos)
        return {argument, std::nullopt};

    return {argument.substr(0, equals), argument.substr(equals + 1)};
}
} // namespace parsing

namespace
{
bool isNodeNamed(const CommandNode& node, const std::string& name)
{
    if (node.path.back() == name)
        return true;

    for (const auto& alias: node.aliases)
    {
        if (alias == name)
            return true;
    }

    return false;
}

bool isDirectChild(const CommandNode& node, const std::vector<std::string>& path)
{
    if (node.path.size() != path.size() + 1)
        return false;

    for (std::size_t index = 0; index < path.size(); ++index)
    {
        if (node.path[index] != path[index])
            return false;
    }

    return true;
}
} // namespace

std::optional<CommandNode> findChildCommandNode(const std::vector<std::string>& path,
                                                const std::string& name)
{
    for (const auto& node: getCommandNodes())
    {
        if (isDirectChild(node, path) && isNodeNamed(node, name))
            return node;
    }

    return std::nullopt;
}

const parsing::CommandSpec<GroupCommand>& getGroupCommandSpec()
{
    static const auto spec = []
    {
        auto built = parsing::CommandSpec<GroupCommand> {};
        built.options.push_back(
            parsing::bindFlag<GroupCommand>({"--help", "-h"}, &GroupCommand::help));
        return built;
    }();

    return spec;
}

Command parseChildCommand(parsing::ParseState& state,
                          const std::vector<std::string>& path,
                          std::vector<std::string> inheritedPassthrough,
                          std::size_t firstTokenOfParent)
{
    for (auto index = firstTokenOfParent; index < state.tokens.size(); ++index)
    {
        for (const auto& argument: state.tokens[index].original)
            inheritedPassthrough.push_back(argument);
    }

    const auto& name = state.arguments[state.position++];
    auto child = findChildCommandNode(path, name);
    state.tokens.push_back({ArgumentKind::subcommand, {}, {name}});
    return child->parse(state, child->path, inheritedPassthrough);
}

Command parseGroupAt(parsing::ParseState& state,
                     const std::vector<std::string>& path,
                     const std::vector<std::string>& inheritedPassthrough)
{
    auto group = GroupCommand {};
    group.path = path;
    group.passthrough = inheritedPassthrough;
    auto firstToken = state.tokens.size();
    auto isSubcommandName = [&path](const std::string& name)
    { return findChildCommandNode(path, name).has_value(); };

    if (parsing::parseCommandArguments(
            getGroupCommandSpec(), group, state, isSubcommandName))
    {
        return parseChildCommand(state, path, inheritedPassthrough, firstToken);
    }

    return Command {std::move(group)};
}

ParsedCommandLine parseArguments(const std::vector<std::string>& arguments)
{
    auto commandLine = ParsedCommandLine {};
    auto state = parsing::ParseState {arguments, 0, commandLine.tokens};
    commandLine.command =
        parseCommandAt<SessionCommand, &getSessionCommandSpec>(state, {}, {});
    return commandLine;
}

std::vector<std::string> renderArguments(const ParsedCommandLine& commandLine)
{
    auto arguments = std::vector<std::string> {};

    for (const auto& token: commandLine.tokens)
    {
        for (const auto& argument: token.original)
            arguments.push_back(argument);
    }

    return arguments;
}

std::vector<std::string> toArguments(const GroupCommand& command)
{
    return parsing::renderOptions(getGroupCommandSpec(), command, command.path);
}

std::vector<std::string> toArguments(const Command& command)
{
    return std::visit(
        [](const auto& alternative) { return toArguments(alternative); }, command);
}

std::vector<std::string> getCommandPath(const Command& command)
{
    if (auto group = std::get_if<GroupCommand>(&command))
        return group->path;

    auto arguments = toArguments(command);
    auto path = std::vector<std::string> {};
    auto candidatePath = std::vector<std::string> {};

    for (const auto& argument: arguments)
    {
        auto child = findChildCommandNode(candidatePath, argument);

        if (!child)
            break;

        candidatePath = child->path;
        path = candidatePath;
    }

    return path;
}
} // namespace claudecli
