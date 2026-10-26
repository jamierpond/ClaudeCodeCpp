#include "ChildProcess.h"

#include <algorithm>
#include <csignal>

#include <fcntl.h>
#include <unistd.h>

namespace claudecli
{
namespace
{
constexpr auto environmentLauncher = std::string_view {"/usr/bin/env"};
constexpr auto unsetOption = std::string_view {"-u"};
constexpr auto endOfOptions = std::string_view {"--"};
constexpr auto redirectingShell = std::string_view {"/bin/sh"};
constexpr auto firstFreeDescriptor = 3;
constexpr auto lastSingleDigitDescriptor = 9;

bool hasVariableNamed(const Environment& environment, const std::string& name)
{
    return std::any_of(environment.begin(),
                       environment.end(),
                       [&](const EnvironmentVariable& variable)
                       { return variable.name == name; });
}

void ignoreSignal(int) {}

// A handler rather than SIG_IGN: handlers reset to the default across exec,
// while an ignored disposition would be inherited by the child.
class IgnoredInterruptSignals
{
public:
    IgnoredInterruptSignals()
    {
        struct sigaction ignored = {};
        ignored.sa_handler = ignoreSignal;
        ignored.sa_flags = SA_RESTART;
        sigemptyset(&ignored.sa_mask);
        sigaction(SIGINT, &ignored, &previousInterrupt);
        sigaction(SIGQUIT, &ignored, &previousQuit);
    }

    ~IgnoredInterruptSignals()
    {
        sigaction(SIGINT, &previousInterrupt, nullptr);
        sigaction(SIGQUIT, &previousQuit, nullptr);
    }

    IgnoredInterruptSignals(const IgnoredInterruptSignals&) = delete;
    IgnoredInterruptSignals& operator=(const IgnoredInterruptSignals&) = delete;

private:
    struct sigaction previousInterrupt = {};
    struct sigaction previousQuit = {};
};
} // namespace

std::optional<int> duplicateDescriptorForChild(int descriptor)
{
    auto duplicate = ::fcntl(descriptor, F_DUPFD, firstFreeDescriptor);

    if (duplicate < 0)
        return std::nullopt;

    if (duplicate > lastSingleDigitDescriptor)
    {
        ::close(duplicate);
        return std::nullopt;
    }

    return duplicate;
}

ChildProcessOptions makeChildProcessOptions(const ClaudeLaunch& launch,
                                            std::vector<std::string> arguments)
{
    auto options = ChildProcessOptions {};
    options.executable = launch.executable;
    options.arguments = std::move(arguments);
    options.workingDirectory = launch.workingDirectory;
    options.environment = launch.environment;
    options.ownEnvironment = launch.ownEnvironment;
    return options;
}

eacp::Processes::ProcessOptions
    makeProcessOptions(const ChildProcessOptions& options)
{
    auto processOptions = eacp::Processes::ProcessOptions {};
    processOptions.executable = std::string {environmentLauncher};

    for (const auto& variable: options.ownEnvironment)
    {
        if (hasVariableNamed(options.environment, variable.name))
            continue;

        processOptions.arguments.add(std::string {unsetOption});
        processOptions.arguments.add(variable.name);
    }

    processOptions.arguments.add(std::string {endOfOptions});

    // eacp pipes stderr whenever it captures stdout; a shell between env and
    // the program points it back at the descriptor it was given.
    if (options.captureOutput && options.standardErrorDescriptor)
    {
        auto number = std::to_string(*options.standardErrorDescriptor);
        processOptions.arguments.add(std::string {redirectingShell});
        processOptions.arguments.add("-c");
        processOptions.arguments.add("exec \"$@\" 2>&" + number + " " + number
                                     + ">&-");
        processOptions.arguments.add("sh");
    }

    processOptions.arguments.add(options.executable);

    for (const auto& argument: options.arguments)
        processOptions.arguments.add(argument);

    for (const auto& variable: options.environment)
        processOptions.environment.add({variable.name, variable.value});

    processOptions.workingDirectory = options.workingDirectory;
    processOptions.captureOutput = options.captureOutput;
    processOptions.onOutput = options.onOutput;
    return processOptions;
}

ChildProcessResult runCapturingOutput(const ChildProcessOptions& options)
{
    auto result = eacp::Processes::run(makeProcessOptions(options));

    return {result.launched,
            result.exited,
            result.exitCode,
            std::move(result.output),
            std::move(result.errorOutput)};
}

int runInheritingTerminal(const ChildProcessOptions& options)
{
    constexpr auto launchFailureExitCode = 127;

    auto inheriting = options;
    inheriting.captureOutput = false;

    auto ignored = IgnoredInterruptSignals {};
    auto process = eacp::Processes::Process {makeProcessOptions(inheriting)};

    if (!process.launched())
        return launchFailureExitCode;

    return process.wait();
}
} // namespace claudecli
