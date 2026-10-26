#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace textlines
{
// Turns pipe reads into whole NDJSON lines. A chunk may end mid-line or
// mid-UTF-8 sequence; only '\n' splits, and it never occurs inside a
// multi-byte sequence, so bytes are held until their line is complete.
// The line with a '\n' added unless it already ends with one.
std::string terminateLine(std::string line);

class LineSplitter
{
public:
    std::vector<std::string> appendChunk(std::string_view chunk);

    // What followed the last newline, once the stream has ended.
    std::optional<std::string> takeUnterminatedLine();

private:
    std::string pending;
};
} // namespace textlines
