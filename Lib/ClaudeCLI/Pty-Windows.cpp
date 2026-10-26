#include "Pty.h"

#include <cstdio>

namespace claudecli
{
namespace
{
constexpr auto unsupportedExitCode = 1;
constexpr auto unsupportedMessage =
    "claude-cpp: attached sessions need a pseudo-terminal host, which is not "
    "supported on Windows yet\n";
} // namespace

int convertWaitStatusToExitCode(int waitStatus)
{
    return waitStatus;
}

bool isPseudoTerminalSupported()
{
    return false;
}

int runAttached(const PtyOptions&)
{
    std::fputs(unsupportedMessage, stderr);
    return unsupportedExitCode;
}

struct PtySession::Native
{
};

PtySession::PtySession(const PtyOptions&,
                       TerminalSize,
                       std::function<void(std::string_view)>)
    : native(std::make_unique<Native>())
{
}

PtySession::~PtySession() = default;

bool PtySession::hasStarted() const
{
    return false;
}

bool PtySession::isRunning() const
{
    return false;
}

bool PtySession::write(std::string_view)
{
    return false;
}

void PtySession::resize(TerminalSize) {}

void PtySession::sendSignal(int) {}

int PtySession::wait()
{
    return unsupportedExitCode;
}

std::optional<int> PtySession::waitFor(int)
{
    return unsupportedExitCode;
}
} // namespace claudecli
