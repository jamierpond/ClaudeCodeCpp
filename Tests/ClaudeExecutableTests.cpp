#include "TestSupport.h"

#include <ChildProcess.h>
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
    auto directory =
        eacp::FilePath::tempDirectory().str() + "/ClaudeCLITests-" + name;
    eacp::Files::removeAll(directory);
    eacp::Files::createDirectories(directory);
    auto script = directory + "/claude";
    eacp::Files::appendFile(script,
                            "#!/bin/sh\necho '" + std::string {fakeVersion} + "'\n");
    ::chmod(script.c_str(), executableMode);
    return directory;
}
} // namespace

auto tSearchPath = test("ClaudeExecutable/PATH is split like a shell's") = []
{ check(splitSearchPath("/a::/b:") == std::vector<std::string> {"/a", "/b"}); };

auto tResolve = test("ClaudeExecutable/found on a fake PATH") = []
{
    auto directory = makeFakeClaudeDirectory("resolve");
    auto search = ExecutableSearch {};
    search.pathDirectories = {"/nonexistent", directory};
    search.homeDirectory = "/nonexistent-home";

    auto found = resolveClaudeExecutable(search);
    check(found == std::optional<std::string> {directory + "/claude"});

    search.excludedExecutable = directory + "/claude";
    auto candidates = listClaudeExecutableCandidates(search);

    for (const auto& candidate: candidates)
        check(candidate != directory + "/claude");

    eacp::Files::removeAll(directory);
};

auto tVersion = test("ClaudeExecutable/version from the binary") = []
{
    auto directory = makeFakeClaudeDirectory("version");
    auto launch = ClaudeLaunch {};
    launch.executable = directory + "/claude";
    launch.environment = {{"PATH", "/usr/bin:/bin"}};
    launch.ownEnvironment = testsupport::readProcessEnvironment();
    auto version = readClaudeVersion(launch);

    check(version.has_value());
    check(version->number == "9.9.9");
    check(version->text == fakeVersion);
    check(parseClaudeVersion("2.1.310 (Claude Code)\n").number == "2.1.310");
    eacp::Files::removeAll(directory);
};

auto tChildEnvironment =
    test("ClaudeExecutable/nested-session variables are removed") = []
{
    auto parent = Environment {{"HOME", "/h"},
                               {"CLAUDECODE", "1"},
                               {"CLAUDE_CODE_ENTRYPOINT", "cli"},
                               {"CLAUDE_CODE_SUBAGENT_MODEL", "opus"}};
    auto child = buildChildEnvironment(parent);

    check(findEnvironmentValue(child, "HOME") == "/h");
    check(findEnvironmentValue(child, "CLAUDE_CODE_SUBAGENT_MODEL") == "opus");
    check(findEnvironmentValue(child, "CLAUDECODE").empty());
    check(child.size() == 2);
};

auto tExactEnvironment =
    test("ChildProcess/the child sees exactly the environment given") = []
{
    auto options = ChildProcessOptions {};
    options.executable = "/usr/bin/env";
    options.environment = {{"ONLY_THIS", "yes"}};
    options.ownEnvironment = testsupport::readProcessEnvironment();

    auto result = runCapturingOutput(options);
    check(result.exitCode == 0);
    check(result.output == "ONLY_THIS=yes\n");
};

auto tStandardErrorPassedThrough =
    test("ChildProcess/stderr can go to a descriptor instead of being captured") = []
{
    auto errorPipe = std::array<int, 2> {};
    check(::pipe(errorPipe.data()) == 0);
    auto inherited = duplicateDescriptorForChild(errorPipe[1]);
    ::close(errorPipe[1]);
    check(inherited.has_value());

    auto options = ChildProcessOptions {};
    options.executable = "/bin/sh";
    options.arguments = {"-c", "echo out; echo err >&2"};
    options.environment = {{"PATH", "/usr/bin:/bin"}};
    options.ownEnvironment = testsupport::readProcessEnvironment();
    options.standardErrorDescriptor = inherited;

    auto process = eacp::Processes::Process {makeProcessOptions(options)};
    ::close(*inherited);
    check(process.wait() == 0);
    check(process.output() == "out\n");
    check(process.errorOutput().empty());

    auto buffer = std::array<char, 16> {};
    auto count = ::read(errorPipe[0], buffer.data(), buffer.size());
    ::close(errorPipe[0]);
    check(count > 0);
    auto length = static_cast<std::size_t>(std::max(count, ssize_t {0}));
    check(std::string_view {buffer.data(), length} == "err\n");
};

auto tAgentVariable =
    test("ClaudeExecutable/AI_AGENT is removed only when claude set it") = []
{
    auto fromClaude = buildChildEnvironment(
        {{"AI_AGENT", "claude-code_2-1-310_agent"}, {"A", "1"}});
    check(findEnvironmentValue(fromClaude, "AI_AGENT").empty());

    auto fromUser = buildChildEnvironment({{"AI_AGENT", "my-own-tool"}});
    check(findEnvironmentValue(fromUser, "AI_AGENT") == "my-own-tool");

    auto effort = buildChildEnvironment({{"CLAUDE_EFFORT", "low"}});
    check(findEnvironmentValue(effort, "CLAUDE_EFFORT") == "low");
};
