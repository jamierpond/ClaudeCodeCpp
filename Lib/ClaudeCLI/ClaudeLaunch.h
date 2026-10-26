#pragma once

#include "Environment.h"

#include <string>

namespace claudecli
{
// Where and how to start claude: the resolved binary, the directory it runs
// in (empty for ours) and its whole environment.
struct ClaudeLaunch
{
    std::string executable;
    std::string workingDirectory;
    Environment environment;

    // The environment of the process doing the launching, read at the app's
    // edge: what is in it but not in `environment` is removed for claude.
    Environment ownEnvironment;
};
} // namespace claudecli
