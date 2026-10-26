#include "LineSplitter.h"

namespace textlines
{
std::string terminateLine(std::string line)
{
    if (line.empty() || line.back() != '\n')
        line += '\n';

    return line;
}

std::vector<std::string> LineSplitter::appendChunk(std::string_view chunk)
{
    auto lines = std::vector<std::string> {};

    while (!chunk.empty())
    {
        auto newline = chunk.find('\n');

        if (newline == std::string_view::npos)
        {
            pending.append(chunk);
            break;
        }

        pending.append(chunk.substr(0, newline));
        lines.push_back(std::move(pending));
        pending.clear();
        chunk.remove_prefix(newline + 1);
    }

    return lines;
}

std::optional<std::string> LineSplitter::takeUnterminatedLine()
{
    if (pending.empty())
        return std::nullopt;

    auto line = std::move(pending);
    pending.clear();
    return line;
}
} // namespace textlines
