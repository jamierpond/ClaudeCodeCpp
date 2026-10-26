#pragma once

#include "ClaudeLaunch.h"
#include "Environment.h"

#include <eacp/Core/Process/Process.h>

#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace claudecli
{
struct ChildProcessOptions
{
    std::string executable;
    std::vector<std::string> arguments;
    std::string workingDirectory;
    Environment environment;

    // The launching process's own environment: every name in it that
    // `environment` lacks is removed for the child.
    Environment ownEnvironment;

    bool captureOutput = true;

    // With captureOutput, the child's stderr goes to this descriptor as it
    // is written instead of being collected. Must be 3 to 9 and inheritable,
    // as made by duplicateDescriptorForChild.
    std::optional<int> standardErrorDescriptor;

    std::function<void(std::string_view)> onOutput {};
};

struct ChildProcessResult
{
    bool hasLaunched = false;
    bool hasExited = false;
    int exitCode = -1;
    std::string output;
    std::string errorOutput;
};

// eacp's Process can add or replace variables but never remove one, so the
// child is started through `env -u` for every variable of ours it must not
// see; the values themselves travel as eacp overrides, never on a command line.
ChildProcessOptions makeChildProcessOptions(const ClaudeLaunch& launch,
                                            std::vector<std::string> arguments);

eacp::Processes::ProcessOptions
    makeProcessOptions(const ChildProcessOptions& options);

// A copy of `descriptor` numbered 3 to 9 that a child inherits, for
// standardErrorDescriptor; the caller closes it once the child has started.
std::optional<int> duplicateDescriptorForChild(int descriptor);

ChildProcessResult runCapturingOutput(const ChildProcessOptions& options);

// The child shares our terminal and process group, as under a shell; we
// ignore SIGINT and SIGQUIT while it runs, as system() does, so a Ctrl-C
// reaches only the child and its exit code decides ours.
int runInheritingTerminal(const ChildProcessOptions& options);
} // namespace claudecli
