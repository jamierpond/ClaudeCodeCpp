#include "ForegroundProcess.h"

namespace pty
{
namespace
{
constexpr auto launchFailureExitCode = 127;
} // namespace

// The console delivers Ctrl-C to every process attached to it; the child's
// exit code still decides ours.
int runInForeground(eacp::Processes::ProcessOptions options)
{
    options.captureOutput = false;

    auto process = eacp::Processes::Process {std::move(options)};

    if (!process.launched())
        return launchFailureExitCode;

    return process.wait();
}
} // namespace pty
