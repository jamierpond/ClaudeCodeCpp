#include "ForegroundProcess.h"

#include <csignal>

namespace pty
{
namespace
{
constexpr auto launchFailureExitCode = 127;

void ignoreSignal(int) {}

// A handler rather than SIG_IGN: handlers reset to the default across exec,
// while an ignored disposition would be inherited by the child.
class IgnoredInterruptSignals
{
public:
    IgnoredInterruptSignals()
    {
        struct sigaction ignored = {};
        ignored.sa_handler = ignoreSignal;
        ignored.sa_flags = SA_RESTART;
        sigemptyset(&ignored.sa_mask);
        sigaction(SIGINT, &ignored, &previousInterrupt);
        sigaction(SIGQUIT, &ignored, &previousQuit);
    }

    ~IgnoredInterruptSignals()
    {
        sigaction(SIGINT, &previousInterrupt, nullptr);
        sigaction(SIGQUIT, &previousQuit, nullptr);
    }

    IgnoredInterruptSignals(const IgnoredInterruptSignals&) = delete;
    IgnoredInterruptSignals& operator=(const IgnoredInterruptSignals&) = delete;

private:
    struct sigaction previousInterrupt = {};
    struct sigaction previousQuit = {};
};

} // namespace

int runInForeground(eacp::Processes::ProcessOptions options)
{
    options.captureOutput = false;

    auto ignored = IgnoredInterruptSignals {};
    auto process = eacp::Processes::Process {std::move(options)};

    if (!process.launched())
        return launchFailureExitCode;

    return process.wait();
}
} // namespace pty
