#include "ProcessLiveness.h"

#include <windows.h>

namespace claudehost
{
bool isProcessRunning(std::int64_t processId)
{
    if (processId <= 0)
        return false;

    auto nativeId = static_cast<DWORD>(processId);
    auto handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, nativeId);

    if (handle == nullptr)
        return false;

    auto exitCode = DWORD {0};
    auto hasExitCode = GetExitCodeProcess(handle, &exitCode) != 0;
    CloseHandle(handle);
    return hasExitCode && exitCode == STILL_ACTIVE;
}
} // namespace claudehost
