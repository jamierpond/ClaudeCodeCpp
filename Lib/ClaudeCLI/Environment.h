#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
struct EnvironmentVariable
{
    std::string name;
    std::string value;
};

// The whole environment a child gets: nothing is inherited beyond this list.
using Environment = std::vector<EnvironmentVariable>;

Environment parseEnvironmentBlock(const char* const* entries);

std::vector<std::string> formatEnvironmentEntries(const Environment& environment);

std::string findEnvironmentValue(const Environment& environment,
                                 std::string_view name);

Environment removeEnvironmentVariables(const Environment& environment,
                                       const std::vector<std::string>& names);
} // namespace claudecli
