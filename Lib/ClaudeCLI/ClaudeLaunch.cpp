#include "ClaudeLaunch.h"

namespace claudecli
{
eacp::Processes::ProcessOptions
    makeProcessOptions(const ClaudeLaunch& launch,
                       const std::vector<std::string>& arguments)
{
    auto options = eacp::Processes::ProcessOptions {};
    options.executable = launch.executable;
    options.arguments = eacp::Vector<std::string> {arguments};
    options.workingDirectory = launch.workingDirectory;
    options.removedEnvironment =
        eacp::Vector<std::string> {launch.removedEnvironment};
    options.environment =
        eacp::Vector<eacp::Processes::EnvironmentVariable> {launch.environment};
    return options;
}

pty::PtyOptions makePtyOptions(const ClaudeLaunch& launch,
                               const std::vector<std::string>& arguments)
{
    auto options = pty::PtyOptions {};
    options.executable = launch.executable;
    options.arguments = arguments;
    options.workingDirectory = launch.workingDirectory;
    options.removedEnvironment = launch.removedEnvironment;
    options.environment = launch.environment;
    return options;
}
} // namespace claudecli
