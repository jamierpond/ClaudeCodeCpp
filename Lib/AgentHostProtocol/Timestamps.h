#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ahp
{
// ISO 8601 UTC timestamps as JavaScript's Date#toISOString writes them:
// "2026-11-28T14:35:02.123Z". eacp has no ISO 8601 formatting yet.

std::string formatTimestamp(std::int64_t millisecondsSinceEpoch);

// Accepts an optional fraction of any length and a "Z" or "+hh:mm" offset.
std::optional<std::int64_t> parseTimestamp(std::string_view timestamp);

// What the reference reducers' addMillisecondsToTimestamp does; an
// unreadable timestamp is returned unchanged.
std::string addMillisecondsToTimestamp(std::string_view timestamp,
                                       std::int64_t milliseconds);

std::int64_t getCurrentTimeInMilliseconds();

std::string getCurrentTimestamp();
} // namespace ahp
