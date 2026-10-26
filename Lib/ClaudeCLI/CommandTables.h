#pragma once

#include <CommandLine.h>
#include "CommandSpecGetters.h"

namespace claudecli
{
using ParseCommandFunction =
    Command (*)(commandline::ParseState& state,
                const std::vector<std::string>& path,
                const std::vector<std::string>& inheritedPassthrough);

struct CommandNode
{
    std::vector<std::string> path;
    std::vector<std::string> aliases;
    ParseCommandFunction parse = nullptr;
};

const std::vector<CommandNode>& getCommandNodes();

std::optional<CommandNode> findChildCommandNode(const std::vector<std::string>& path,
                                                const std::string& name);

const commandline::CommandSpec<GroupCommand>& getGroupCommandSpec();

Command parseChildCommand(commandline::ParseState& state,
                          const std::vector<std::string>& path,
                          std::vector<std::string> inheritedPassthrough,
                          std::size_t firstTokenOfParent);

template <typename Options, const commandline::CommandSpec<Options>& (*getSpec)()>
Command parseCommandAt(commandline::ParseState& state,
                       const std::vector<std::string>& path,
                       const std::vector<std::string>& inheritedPassthrough)
{
    auto options = Options {};
    options.passthrough = inheritedPassthrough;
    auto firstToken = state.tokens.size();
    auto isSubcommandName = [&path](const std::string& name)
    { return findChildCommandNode(path, name).has_value(); };

    if (commandline::parseCommandArguments(
            getSpec(), options, state, isSubcommandName))
    {
        return parseChildCommand(state, path, inheritedPassthrough, firstToken);
    }

    return Command {std::move(options)};
}

Command parseGroupAt(commandline::ParseState& state,
                     const std::vector<std::string>& path,
                     const std::vector<std::string>& inheritedPassthrough);
} // namespace claudecli
