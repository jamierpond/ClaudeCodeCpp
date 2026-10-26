#pragma once

#include <eacp/Core/Process/Process.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace pty
{
struct PtyOptions
{
    std::string executable;

    // argv[0] as the child sees it; the executable path when empty.
    std::string programName;

    std::vector<std::string> arguments;
    std::string workingDirectory;

    // As eacp's ProcessOptions: our environment without these names, then
    // these values on top.
    std::vector<std::string> removedEnvironment;
    std::vector<eacp::Processes::EnvironmentVariable> environment;

    // The program's stderr when it should not be the pseudo-terminal, e.g. a
    // host whose own stderr is redirected to a file passes that file. Stays
    // open; only duplicated into the child.
    std::optional<int> standardErrorDescriptor;

    // Lifecycle events (start, resize, forwarded signals, stop, exit), one
    // line each. Never the bytes themselves.
    std::function<void(std::string_view)> onTrace = [](std::string_view) {};
};

struct TerminalSize
{
    int rows = 0;
    int columns = 0;
};

constexpr auto shellSignalExitBase = 128;

// What a shell reports for a waitpid status: the exit code, or 128 plus the
// signal that ended it.
int convertWaitStatusToExitCode(int waitStatus);

// Runs the child on a new pseudo-terminal and joins it to ours: raw mode,
// window size, bytes both ways unchanged, signals forwarded, Ctrl-Z mirrored.
// Blocks until the child exits; returns its exit code as a shell would.
// Needs stdin to be a terminal.
int runAttached(const PtyOptions& options);

// A child on a pseudo-terminal that code drives instead of a person.
class PtySession
{
public:
    // onOutput runs on the session's reader thread, once per read.
    PtySession(const PtyOptions& options,
               TerminalSize size,
               std::function<void(std::string_view)> onOutput);
    ~PtySession();

    PtySession(const PtySession&) = delete;
    PtySession& operator=(const PtySession&) = delete;

    [[nodiscard]] bool hasStarted() const;
    [[nodiscard]] bool isRunning() const;

    bool write(std::string_view bytes);
    void resize(TerminalSize size);

    // To the program's process group, as the terminal would send it.
    void sendSignal(int signalNumber);

    int wait();
    std::optional<int> waitFor(int milliseconds);

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace pty
