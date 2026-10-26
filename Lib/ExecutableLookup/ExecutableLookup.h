#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace executablelookup
{
// PATH's directories in order, empty entries dropped.
std::vector<std::string> splitSearchPath(std::string_view pathVariable);

// Every executable file called `name` in `directories`, in the order a shell
// tries them, each once, leaving out any that is the same file as
// `excludedFile` (a wrapper must not find itself).
std::vector<std::string> findExecutables(std::string_view name,
                                         const std::vector<std::string>& directories,
                                         const std::string& excludedFile);
} // namespace executablelookup
