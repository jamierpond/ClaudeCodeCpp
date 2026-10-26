#include <Pty.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <csignal>
#include <mutex>
#include <thread>
#include <unistd.h>

using namespace nano;
using namespace claudecli;

namespace
{
constexpr auto outputTimeout = std::chrono::seconds {10};
constexpr auto pollInterval = std::chrono::milliseconds {10};
constexpr auto exitTimeoutMilliseconds = 10000;
constexpr auto scriptExitCode = 7;
constexpr auto firstSize = TerminalSize {33, 101};
constexpr auto secondSize = TerminalSize {47, 59};

class CollectedOutput
{
public:
    std::function<void(std::string_view)> makeAppender()
    {
        return [this](std::string_view chunk)
        {
            auto lock = std::lock_guard {mutex};
            text.append(chunk);
        };
    }

    bool waitForText(std::string_view expected)
    {
        auto deadline = std::chrono::steady_clock::now() + outputTimeout;

        while (std::chrono::steady_clock::now() < deadline)
        {
            {
                auto lock = std::lock_guard {mutex};

                if (text.find(expected) != std::string::npos)
                    return true;
            }

            std::this_thread::sleep_for(pollInterval);
        }

        return false;
    }

private:
    std::mutex mutex;
    std::string text;
};

PtyOptions makeShellOptions(std::string script)
{
    auto options = PtyOptions {};
    options.executable = "/bin/sh";
    options.arguments = {"-c", std::move(script)};
    options.environment = {{"PATH", "/usr/bin:/bin"}, {"TERM", "xterm-256color"}};
    return options;
}

std::string describeSize(TerminalSize size)
{
    return std::to_string(size.rows) + " " + std::to_string(size.columns);
}
} // namespace

auto tSizeEchoAndExit = test("Pty/size, a line through, and the exit code") = []
{
    auto output = CollectedOutput {};
    auto session =
        PtySession {makeShellOptions("stty size; read x; echo got:$x; exit 7"),
                    firstSize,
                    output.makeAppender()};

    check(session.hasStarted());
    check(output.waitForText(describeSize(firstSize)));
    check(session.write("hello\n"));
    check(output.waitForText("got:hello"));
    check(session.waitFor(exitTimeoutMilliseconds)
          == std::optional<int> {scriptExitCode});
};

auto tResize = test("Pty/a resize reaches the child") = []
{
    auto output = CollectedOutput {};
    auto session = PtySession {makeShellOptions("echo ready; read x; stty size"),
                               firstSize,
                               output.makeAppender()};

    check(output.waitForText("ready"));
    session.resize(secondSize);
    check(session.write("\n"));
    check(output.waitForText(describeSize(secondSize)));
    check(session.waitFor(exitTimeoutMilliseconds) == std::optional<int> {0});
};

auto tSignalExit = test("Pty/a signal exit maps to 128 plus the signal") = []
{
    auto output = CollectedOutput {};
    auto session = PtySession {makeShellOptions("echo ready; exec sleep 30"),
                               firstSize,
                               output.makeAppender()};

    check(output.waitForText("ready"));
    session.sendSignal(SIGTERM);
    check(session.waitFor(exitTimeoutMilliseconds)
          == std::optional<int> {shellSignalExitBase + SIGTERM});
};

auto tMissingExecutable = test("Pty/a missing executable exits 127") = []
{
    auto options = PtyOptions {};
    options.executable = "/nonexistent/claude";
    auto output = CollectedOutput {};
    auto session = PtySession {options, firstSize, output.makeAppender()};
    constexpr auto missingExitCode = 127;

    check(session.waitFor(exitTimeoutMilliseconds)
          == std::optional<int> {missingExitCode});
    check(output.waitForText("cannot run /nonexistent/claude"));
};

auto tAnySignalReachesProgram =
    test("Pty/any signal reaches the program's group") = []
{
    auto output = CollectedOutput {};
    auto session = PtySession {
        makeShellOptions(
            "trap 'echo got-usr1; exit 3' USR1; echo ready; while :; do sleep 1; done"),
        firstSize,
        output.makeAppender()};
    constexpr auto trappedExitCode = 3;

    check(output.waitForText("ready"));
    session.sendSignal(SIGUSR1);
    check(output.waitForText("got-usr1"));
    check(session.waitFor(exitTimeoutMilliseconds)
          == std::optional<int> {trappedExitCode});
};

auto tKillReachesProgram =
    test("Pty/SIGKILL ends the program, not just its supervisor") = []
{
    auto output = CollectedOutput {};
    auto session = PtySession {makeShellOptions("echo ready; exec sleep 30"),
                               firstSize,
                               output.makeAppender()};

    check(output.waitForText("ready"));
    session.sendSignal(SIGKILL);
    check(session.waitFor(exitTimeoutMilliseconds)
          == std::optional<int> {shellSignalExitBase + SIGKILL});
};

auto tTeardownReapsProgram = test("Pty/destroying a running session ends it") = []
{
    auto output = CollectedOutput {};
    auto started = std::chrono::steady_clock::now();
    {
        auto session =
            PtySession {makeShellOptions("trap '' HUP; echo ready; exec sleep 30"),
                        firstSize,
                        output.makeAppender()};
        check(output.waitForText("ready"));
    }
    check(std::chrono::steady_clock::now() - started < outputTimeout);
};

auto tSeparateStandardError = test("Pty/stderr can bypass the terminal") = []
{
    auto errorPipe = std::array<int, 2> {};
    check(::pipe(errorPipe.data()) == 0);

    auto options = makeShellOptions("echo to-terminal; echo to-stderr >&2");
    options.standardErrorDescriptor = errorPipe[1];
    auto output = CollectedOutput {};
    auto session = PtySession {options, firstSize, output.makeAppender()};

    check(session.waitFor(exitTimeoutMilliseconds) == std::optional<int> {0});
    ::close(errorPipe[1]);

    auto buffer = std::array<char, 64> {};
    auto count = ::read(errorPipe[0], buffer.data(), buffer.size());
    ::close(errorPipe[0]);

    check(count > 0);
    check(std::string_view {buffer.data(), static_cast<std::size_t>(count)}
          == "to-stderr\n");
    check(output.waitForText("to-terminal"));
};

auto tStandardErrorTwo = test("Pty/stderr can be our own descriptor 2") = []
{
    auto errorPipe = std::array<int, 2> {};
    check(::pipe(errorPipe.data()) == 0);
    auto savedError = ::dup(STDERR_FILENO);
    ::dup2(errorPipe[1], STDERR_FILENO);
    ::close(errorPipe[1]);

    auto options = makeShellOptions("echo to-stderr >&2");
    options.standardErrorDescriptor = STDERR_FILENO;
    auto output = CollectedOutput {};
    auto exitCode = std::optional<int> {};
    {
        auto session = PtySession {options, firstSize, output.makeAppender()};
        exitCode = session.waitFor(exitTimeoutMilliseconds);
    }

    ::dup2(savedError, STDERR_FILENO);
    ::close(savedError);

    auto buffer = std::array<char, 64> {};
    auto count = ::read(errorPipe[0], buffer.data(), buffer.size());
    ::close(errorPipe[0]);

    check(exitCode == std::optional<int> {0});
    check(count > 0);
    auto length = static_cast<std::size_t>(std::max(count, ssize_t {0}));
    check(std::string_view {buffer.data(), length} == "to-stderr\n");
};
