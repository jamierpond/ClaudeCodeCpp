#include <ForegroundProcess.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace pty;

auto tForegroundExitCode =
    test("ForegroundProcess/the child's exit code is ours") = []
{
    constexpr auto scriptExitCode = 5;
    auto options = eacp::Processes::ProcessOptions {};
    options.executable = "/bin/sh";
    options.arguments = {"-c", "exit 5"};

    check(runInForeground(options) == scriptExitCode);
};

auto tForegroundMissing = test("ForegroundProcess/a missing program is 127") = []
{
    constexpr auto missingExitCode = 127;
    auto options = eacp::Processes::ProcessOptions {};
    options.executable = "/no/such/program";

    check(runInForeground(options) == missingExitCode);
};
