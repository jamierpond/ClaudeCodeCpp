#pragma once

#include <Pty.h>

#include <eacp/Core/Process/Process.h>

#include <string>
#include <vector>

namespace claudecli
{
// Where and how to start claude: the resolved binary, the directory it runs
// in (empty for ours), the variables of ours it must not see and any it gets
// on top.
struct ClaudeLaunch
{
    std::string executable;
    std::string workingDirectory;
    std::vector<std::string> removedEnvironment;
    std::vector<eacp::Processes::EnvironmentVariable> environment;
};

eacp::Processes::ProcessOptions
    makeProcessOptions(const ClaudeLaunch& launch,
                       const std::vector<std::string>& arguments);

pty::PtyOptions makePtyOptions(const ClaudeLaunch& launch,
                               const std::vector<std::string>& arguments);
} // namespace claudecli
