#pragma once

#include <cstdint>

namespace claudehost
{
// Whether a process with this id exists on this machine now.
bool isProcessRunning(std::int64_t processId);
} // namespace claudehost
