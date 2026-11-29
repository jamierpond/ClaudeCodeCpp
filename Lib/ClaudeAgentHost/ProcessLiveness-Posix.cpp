#include "ProcessLiveness.h"

#include <cerrno>
#include <signal.h>

namespace claudehost
{
bool isProcessRunning(std::int64_t processId)
{
    if (processId <= 0)
        return false;

    auto nativeId = static_cast<pid_t>(processId);

    // Signal 0 checks existence; EPERM means it exists under another user.
    return kill(nativeId, 0) == 0 || errno == EPERM;
}
} // namespace claudehost
