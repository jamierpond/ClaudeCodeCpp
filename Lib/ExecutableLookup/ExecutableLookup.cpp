#include "ExecutableLookup.h"

#include <eacp/Core/Utils/Files.h>

#include <algorithm>
#include <filesystem>
#include <system_error>

#include <unistd.h>

namespace executablelookup
{
namespace
{
constexpr auto searchPathSeparator = ':';

// eacp's Files has no executable-bit query.
bool isExecutableFile(const std::string& path)
{
    return eacp::Files::isFile(path) && ::access(path.c_str(), X_OK) == 0;
}

// eacp's FilePath compares text; this follows links to the files.
bool isSameFile(const std::string& first, const std::string& second)
{
    if (first.empty() || second.empty())
        return false;

    auto error = std::error_code {};
    return std::filesystem::equivalent(first, second, error);
}
} // namespace

std::vector<std::string> splitSearchPath(std::string_view pathVariable)
{
    auto directories = std::vector<std::string> {};
    auto start = std::size_t {0};

    while (start <= pathVariable.size())
    {
        auto end = pathVariable.find(searchPathSeparator, start);

        if (end == std::string_view::npos)
            end = pathVariable.size();

        auto directory = pathVariable.substr(start, end - start);

        if (!directory.empty())
            directories.emplace_back(directory);

        start = end + 1;
    }

    return directories;
}

std::vector<std::string> findExecutables(std::string_view name,
                                         const std::vector<std::string>& directories,
                                         const std::string& excludedFile)
{
    auto found = std::vector<std::string> {};

    for (const auto& directory: directories)
    {
        auto candidate = (eacp::FilePath {directory} / name).str();

        if (!isExecutableFile(candidate) || isSameFile(candidate, excludedFile))
            continue;

        if (std::find(found.begin(), found.end(), candidate) == found.end())
            found.push_back(candidate);
    }

    return found;
}
} // namespace executablelookup
