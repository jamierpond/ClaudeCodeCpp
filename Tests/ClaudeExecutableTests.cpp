#include "TestSupport.h"

#include <ClaudeExecutable.h>

#include <eacp/Core/Utils/Files.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>

#include <sys/stat.h>
#include <unistd.h>

using namespace nano;
using namespace claudecli;

namespace
{
constexpr auto executableMode = 0755;
constexpr auto fakeVersion = std::string_view {"9.9.9 (Claude Code)"};

std::string makeFakeClaudeDirectory(const std::string& name)
{
    auto directory = eacp::Files::nonexistentChild(eacp::FilePath::tempDirectory(),
                                                   "ClaudeCLITests-" + name,
                                                   "")
                         .str();
    eacp::Files::removeAll(directory);
    eacp::Files::createDirectories(directory);
    auto script = directory + "/claude";
    eacp::Files::appendFile(script,
                            "#!/bin/sh\necho '" + std::string {fakeVersion} + "'\n");
    ::chmod(script.c_str(), executableMode);
    return directory;
}
} // namespace

auto tVersion = test("ClaudeExecutable/version from the binary") = []
{
    auto directory = makeFakeClaudeDirectory("version");
    auto launch = ClaudeLaunch {};
    launch.executable = directory + "/claude";
    auto version = readClaudeVersion(launch);

    check(version.has_value());
    check(version->number == "9.9.9");
    check(version->text == fakeVersion);
    check(parseClaudeVersion("2.1.310 (Claude Code)\n").number == "2.1.310");
    eacp::Files::removeAll(directory);
};

auto tNestedVariables = test("ClaudeExecutable/nesting markers are removed") = []
{
    auto names = listNestedSessionVariables("");
    auto hasName = [&](std::string_view name)
    { return std::find(names.begin(), names.end(), name) != names.end(); };

    check(hasName("CLAUDECODE"));
    check(hasName("CLAUDE_CODE_ENTRYPOINT"));
    check(!hasName("CLAUDE_CODE_SUBAGENT_MODEL"));
    check(!hasName("CLAUDE_EFFORT"));
};

auto tAgentVariable =
    test("ClaudeExecutable/AI_AGENT is removed only when claude set it") = []
{
    auto fromClaude = listNestedSessionVariables("claude-code_2-1-310_agent");
    auto fromUser = listNestedSessionVariables("my-own-tool");

    check(std::find(fromClaude.begin(), fromClaude.end(), agentVariableName)
          != fromClaude.end());
    check(std::find(fromUser.begin(), fromUser.end(), agentVariableName)
          == fromUser.end());
};
