#include "Pty.h"

#include <eacp/Core/Threads/Thread.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstring>
#include <mutex>

#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#ifdef __APPLE__
#include <util.h>
#else
#include <pty.h>
#endif

namespace pty
{
namespace
{
constexpr auto transferBufferSize = std::size_t {65536};
constexpr auto signalBatchSize = std::size_t {64};
constexpr auto pendingInputLimit = std::size_t {1} << 20;
constexpr auto sessionHangupGraceMilliseconds = 1000;
constexpr auto executableMissingExitCode = 127;
constexpr auto executableNotRunnableExitCode = 126;
constexpr auto waitForeverTimeout = -1;

// What a suspended program stops with when the user presses Ctrl-Z.
constexpr auto suspendSignal = SIGTSTP;

struct LaunchStrings
{
    std::vector<std::string> argumentStrings;
    std::vector<std::string> environmentStrings;
    std::vector<char*> argumentPointers;
    std::vector<char*> environmentPointers;
};

std::vector<char*> makePointerArray(std::vector<std::string>& strings)
{
    auto pointers = std::vector<char*> {};

    for (auto& text: strings)
        pointers.push_back(text.data());

    pointers.push_back(nullptr);
    return pointers;
}

// Built before fork: the child may only make async-signal-safe calls.
std::unique_ptr<LaunchStrings> prepareLaunchStrings(const PtyOptions& options)
{
    auto strings = std::make_unique<LaunchStrings>();
    auto programName = options.programName;

    if (programName.empty())
        programName = options.executable;

    strings->argumentStrings.push_back(programName);

    for (const auto& argument: options.arguments)
        strings->argumentStrings.push_back(argument);

    const auto environmentOverrides =
        eacp::Vector<eacp::Processes::EnvironmentVariable> {options.environment};
    const auto removedEnvironment =
        eacp::Vector<std::string> {options.removedEnvironment};

    for (const auto& entry: eacp::Processes::makeChildEnvironment(environmentOverrides,
                                                                  removedEnvironment))
    {
        strings->environmentStrings.push_back(entry);
    }

    strings->argumentPointers = makePointerArray(strings->argumentStrings);
    strings->environmentPointers = makePointerArray(strings->environmentStrings);
    return strings;
}

void writeErrorText(const char* text)
{
    auto remaining = std::strlen(text);

    while (remaining > 0)
    {
        auto written = ::write(STDERR_FILENO, text, remaining);

        if (written <= 0)
            return;

        auto writtenCount = static_cast<std::size_t>(written);
        text += writtenCount;
        remaining -= writtenCount;
    }
}

[[noreturn]] void execProgram(const PtyOptions& options, LaunchStrings& strings)
{
    if (!options.workingDirectory.empty()
        && ::chdir(options.workingDirectory.c_str()) != 0)
    {
        writeErrorText("claude-cpp: cannot enter the working directory\r\n");
        _exit(executableMissingExitCode);
    }

    ::execve(options.executable.c_str(),
             strings.argumentPointers.data(),
             strings.environmentPointers.data());

    auto failure = errno;
    writeErrorText("claude-cpp: cannot run ");
    writeErrorText(options.executable.c_str());
    writeErrorText(": ");
    writeErrorText(std::strerror(failure));
    writeErrorText("\r\n");

    if (failure == ENOENT)
        _exit(executableMissingExitCode);

    _exit(executableNotRunnableExitCode);
}

void makeForegroundGroup(pid_t group)
{
    auto blocked = sigset_t {};
    auto previous = sigset_t {};
    sigemptyset(&blocked);
    sigaddset(&blocked, SIGTTOU);
    sigprocmask(SIG_BLOCK, &blocked, &previous);
    ::tcsetpgrp(STDIN_FILENO, group);
    sigprocmask(SIG_SETMASK, &previous, nullptr);
}

// The child of forkpty leads the new session, and a session leader's own
// process group is orphaned: the kernel discards SIGTSTP sent to it, so a
// program run there cannot suspend itself. Like a shell, this supervisor
// stays the session leader and runs the program in a group of its own,
// reporting that group's id on `reportDescriptor`; when the program stops,
// the supervisor stops with SIGSTOP (which is never discarded) for the host
// to see, and wakes the program when continued.
// Only async-signal-safe calls from here on.
[[noreturn]] void superviseInChild(const PtyOptions& options,
                                   LaunchStrings& strings,
                                   int reportDescriptor,
                                   std::optional<int> standardErrorCopy)
{
    auto emptyMask = sigset_t {};
    sigemptyset(&emptyMask);
    sigprocmask(SIG_SETMASK, &emptyMask, nullptr);

    if (standardErrorCopy)
        ::dup2(*standardErrorCopy, STDERR_FILENO);

    auto program = ::fork();

    if (program == 0)
    {
        ::setpgid(0, 0);
        makeForegroundGroup(::getpid());
        execProgram(options, strings);
    }

    if (program < 0)
        _exit(executableNotRunnableExitCode);

    ::setpgid(program, program);
    makeForegroundGroup(program);
    [[maybe_unused]] auto reported =
        ::write(reportDescriptor, &program, sizeof program);
    ::close(reportDescriptor);

    while (true)
    {
        auto status = 0;

        if (::waitpid(program, &status, WUNTRACED) < 0)
        {
            if (errno == EINTR)
                continue;

            _exit(executableNotRunnableExitCode);
        }

        if (WIFSTOPPED(status))
        {
            ::kill(::getpid(), SIGSTOP);
            ::kill(-program, SIGCONT);
            continue;
        }

        if (WIFSIGNALED(status))
            _exit(shellSignalExitBase + WTERMSIG(status));

        _exit(WEXITSTATUS(status));
    }
}

struct PseudoTerminalChild
{
    pid_t supervisor = -1;
    pid_t programGroup = -1;
    int masterDescriptor = -1;
};

void setDescriptorFlag(int descriptor, int flag)
{
    ::fcntl(descriptor, F_SETFD, ::fcntl(descriptor, F_GETFD) | flag);
}

void setStatusFlag(int descriptor, int flag)
{
    ::fcntl(descriptor, F_SETFL, ::fcntl(descriptor, F_GETFL) | flag);
}

pid_t readReportedProgram(int descriptor, pid_t fallback)
{
    auto program = pid_t {};
    auto received = ssize_t {};

    do
        received = ::read(descriptor, &program, sizeof program);
    while (received < 0 && errno == EINTR);

    if (received != static_cast<ssize_t>(sizeof program))
        return fallback;

    return program;
}

std::optional<PseudoTerminalChild> startOnPseudoTerminal(const PtyOptions& options,
                                                         termios* settings,
                                                         winsize* window)
{
    auto strings = prepareLaunchStrings(options);
    auto report = std::array<int, 2> {-1, -1};

    if (::pipe(report.data()) != 0)
        return std::nullopt;

    for (auto descriptor: report)
        setDescriptorFlag(descriptor, FD_CLOEXEC);

    // forkpty points 0, 1 and 2 at the terminal before the child runs, so a
    // descriptor that is itself 2 must be copied out of the way first.
    auto standardErrorCopy = std::optional<int> {};

    if (options.standardErrorDescriptor)
    {
        auto copy = ::fcntl(*options.standardErrorDescriptor, F_DUPFD_CLOEXEC, 0);

        if (copy >= 0)
            standardErrorCopy = copy;
    }

    auto child = PseudoTerminalChild {};
    child.supervisor = ::forkpty(&child.masterDescriptor, nullptr, settings, window);

    if (child.supervisor == 0)
    {
        ::close(report[0]);
        superviseInChild(options, *strings, report[1], standardErrorCopy);
    }

    ::close(report[1]);

    if (standardErrorCopy)
        ::close(*standardErrorCopy);

    if (child.supervisor < 0)
    {
        ::close(report[0]);
        return std::nullopt;
    }

    setDescriptorFlag(child.masterDescriptor, FD_CLOEXEC);
    child.programGroup = readReportedProgram(report[0], child.supervisor);
    ::close(report[0]);
    return child;
}

void signalProgram(const PseudoTerminalChild& child, int signalNumber)
{
    ::kill(-child.programGroup, signalNumber);

    // A stopped supervisor would never reap the program it woke.
    if (signalNumber == SIGCONT)
        ::kill(child.supervisor, SIGCONT);
}

winsize makeWindowSize(TerminalSize size)
{
    auto window = winsize {};
    window.ws_row = static_cast<unsigned short>(size.rows);
    window.ws_col = static_cast<unsigned short>(size.columns);
    return window;
}

bool writeAll(int descriptor, const char* bytes, std::size_t count)
{
    while (count > 0)
    {
        auto written = ::write(descriptor, bytes, count);

        if (written < 0 && (errno == EINTR || errno == EAGAIN))
        {
            if (errno == EAGAIN)
            {
                auto waiting = pollfd {descriptor, POLLOUT, 0};
                ::poll(&waiting, 1, waitForeverTimeout);
            }

            continue;
        }

        if (written <= 0)
            return false;

        auto writtenCount = static_cast<std::size_t>(written);
        bytes += writtenCount;
        count -= writtenCount;
    }

    return true;
}

std::string describeSignal(int signalNumber)
{
    auto name = ::strsignal(signalNumber);
    return std::to_string(signalNumber) + " (" + (name ? name : "?") + ")";
}

// The attached host's signals arrive as bytes on a pipe, so the poll loop
// handles them in order with everything else, outside the handler.
std::array<int, 2> signalPipe = {-1, -1};

void writeSignalToPipe(int signalNumber)
{
    auto savedError = errno;
    auto byte = static_cast<unsigned char>(signalNumber);
    [[maybe_unused]] auto written = ::write(signalPipe[1], &byte, 1);
    errno = savedError;
}

constexpr auto relayedSignals = std::array {
    SIGWINCH, SIGINT, SIGTERM, SIGHUP, SIGQUIT, SIGTSTP, SIGCONT, SIGCHLD};

class SignalRelay
{
public:
    SignalRelay()
    {
        if (::pipe(signalPipe.data()) != 0)
            return;

        for (auto descriptor: signalPipe)
        {
            setStatusFlag(descriptor, O_NONBLOCK);
            setDescriptorFlag(descriptor, FD_CLOEXEC);
        }

        for (std::size_t index = 0; index < relayedSignals.size(); ++index)
        {
            struct sigaction relay = {};
            relay.sa_handler = writeSignalToPipe;
            relay.sa_flags = SA_RESTART;
            sigemptyset(&relay.sa_mask);
            sigaction(relayedSignals[index], &relay, &previousActions[index]);
        }
    }

    ~SignalRelay()
    {
        for (std::size_t index = 0; index < relayedSignals.size(); ++index)
            sigaction(relayedSignals[index], &previousActions[index], nullptr);

        for (auto& descriptor: signalPipe)
        {
            if (descriptor >= 0)
                ::close(descriptor);

            descriptor = -1;
        }
    }

    SignalRelay(const SignalRelay&) = delete;
    SignalRelay& operator=(const SignalRelay&) = delete;

    [[nodiscard]] int getReadDescriptor() const { return signalPipe[0]; }

private:
    std::array<struct sigaction, relayedSignals.size()> previousActions = {};
};

class RawTerminalMode
{
public:
    RawTerminalMode(int descriptorToUse, const termios& originalToUse)
        : descriptor(descriptorToUse)
        , original(originalToUse)
    {
        enter();
    }

    ~RawTerminalMode() { leave(); }

    RawTerminalMode(const RawTerminalMode&) = delete;
    RawTerminalMode& operator=(const RawTerminalMode&) = delete;

    void enter()
    {
        auto raw = original;
        ::cfmakeraw(&raw);
        ::tcsetattr(descriptor, TCSADRAIN, &raw);
        isRaw = true;
    }

    void leave()
    {
        if (!isRaw)
            return;

        ::tcsetattr(descriptor, TCSADRAIN, &original);
        isRaw = false;
    }

private:
    int descriptor;
    termios original;
    bool isRaw = false;
};

std::optional<TerminalSize> readTerminalSize(int descriptor)
{
    auto window = winsize {};

    if (::ioctl(descriptor, TIOCGWINSZ, &window) != 0)
        return std::nullopt;

    return TerminalSize {window.ws_row, window.ws_col};
}

void applyTerminalSize(int masterDescriptor, TerminalSize size)
{
    auto window = makeWindowSize(size);
    ::ioctl(masterDescriptor, TIOCSWINSZ, &window);
}

class AttachedHost
{
public:
    AttachedHost(const PtyOptions& optionsToUse)
        : options(optionsToUse)
    {
    }

    int run()
    {
        auto original = termios {};
        auto hasTerminal = ::tcgetattr(STDIN_FILENO, &original) == 0;
        auto size = readTerminalSize(STDIN_FILENO);
        auto window = makeWindowSize(size.value_or(TerminalSize {}));
        auto relay = SignalRelay {};
        auto started = startOnPseudoTerminal(
            options, hasTerminal ? &original : nullptr, size ? &window : nullptr);

        if (!started)
        {
            options.onTrace("pty: forkpty failed: "
                            + std::string {std::strerror(errno)});
            return executableNotRunnableExitCode;
        }

        child = *started;
        setStatusFlag(child.masterDescriptor, O_NONBLOCK);
        options.onTrace("pty: started supervisor " + std::to_string(child.supervisor)
                        + ", program group " + std::to_string(child.programGroup));

        auto rawMode = std::optional<RawTerminalMode> {};

        if (hasTerminal)
            rawMode.emplace(STDIN_FILENO, original);

        pumpUntilChildExits(relay, rawMode);
        drainChildOutput();

        while (!hasChildExited)
            waitForChildExit();

        rawMode.reset();
        ::close(child.masterDescriptor);

        auto exitCode = convertWaitStatusToExitCode(exitStatus);
        options.onTrace("pty: exit " + std::to_string(exitCode));
        return exitCode;
    }

private:
    void pumpUntilChildExits(const SignalRelay& relay,
                             std::optional<RawTerminalMode>& rawMode)
    {
        auto buffer = std::array<char, transferBufferSize> {};
        auto isInputOpen = true;

        while (!hasChildExited)
        {
            auto isAcceptingInput =
                isInputOpen && pendingInput.size() < pendingInputLimit;
            auto masterEvents = getMasterEvents();
            auto descriptors = std::array<pollfd, 3> {
                pollfd {isMasterOpen ? child.masterDescriptor : -1, masterEvents, 0},
                pollfd {relay.getReadDescriptor(), POLLIN, 0},
                pollfd {isAcceptingInput ? STDIN_FILENO : -1, POLLIN, 0}};

            if (::poll(descriptors.data(), descriptors.size(), waitForeverTimeout)
                < 0)
            {
                if (errno == EINTR)
                    continue;

                options.onTrace("pty: poll failed: "
                                + std::string {std::strerror(errno)});
                return;
            }

            if ((descriptors[0].revents & POLLOUT) != 0)
                flushPendingInput();

            if ((descriptors[0].revents & ~POLLOUT) != 0)
                copyChildOutput(buffer);

            if (descriptors[1].revents != 0)
                handlePendingSignals(rawMode);

            if (descriptors[2].revents != 0)
                isInputOpen = readTerminalInput(buffer);

            if (!isMasterOpen && !hasChildExited)
                waitForChildExit();
        }
    }

    short getMasterEvents() const
    {
        if (pendingInput.empty())
            return POLLIN;

        auto readAndWrite = POLLIN | POLLOUT;
        return static_cast<short>(readAndWrite);
    }

    void copyChildOutput(std::array<char, transferBufferSize>& buffer)
    {
        auto count = ::read(child.masterDescriptor, buffer.data(), buffer.size());

        if (count < 0 && (errno == EINTR || errno == EAGAIN))
            return;

        if (count <= 0)
        {
            isMasterOpen = false;
            return;
        }

        writeAll(STDOUT_FILENO, buffer.data(), static_cast<std::size_t>(count));
    }

    bool readTerminalInput(std::array<char, transferBufferSize>& buffer)
    {
        auto count = ::read(STDIN_FILENO, buffer.data(), buffer.size());

        if (count < 0 && (errno == EINTR || errno == EAGAIN))
            return true;

        if (count <= 0)
            return false;

        pendingInput.append(buffer.data(), static_cast<std::size_t>(count));
        flushPendingInput();
        return true;
    }

    // The master is non-blocking: a paste larger than the terminal's buffer
    // waits here while claude's output keeps flowing, instead of stalling
    // both directions.
    void flushPendingInput()
    {
        while (!pendingInput.empty())
        {
            auto written = ::write(
                child.masterDescriptor, pendingInput.data(), pendingInput.size());

            if (written < 0 && errno == EINTR)
                continue;

            if (written <= 0)
                return;

            pendingInput.erase(0, static_cast<std::size_t>(written));
        }
    }

    void handlePendingSignals(std::optional<RawTerminalMode>& rawMode)
    {
        auto signals = std::array<unsigned char, signalBatchSize> {};
        auto count = ::read(signalPipe[0], signals.data(), signals.size());

        for (auto index = ssize_t {0}; index < count; ++index)
        {
            auto byteIndex = static_cast<std::size_t>(index);
            handleSignal(static_cast<int>(signals[byteIndex]), rawMode);
        }
    }

    void handleSignal(int signalNumber, std::optional<RawTerminalMode>& rawMode)
    {
        switch (signalNumber)
        {
            case SIGWINCH:
                copyWindowSize();
                return;

            case SIGCHLD:
                pollChild();

                if (isChildStopped)
                    suspendLikeTheProgram(rawMode);

                return;

            case SIGCONT:
                return;

            default:
                signalProgram(child, signalNumber);
                options.onTrace("pty: forwarded signal "
                                + describeSignal(signalNumber));
                return;
        }
    }

    void copyWindowSize()
    {
        auto size = readTerminalSize(STDIN_FILENO);

        if (!size)
            return;

        applyTerminalSize(child.masterDescriptor, *size);
        options.onTrace("pty: resize " + std::to_string(size->rows) + "x"
                        + std::to_string(size->columns));
    }

    void recordStatus(int status)
    {
        if (WIFSTOPPED(status))
        {
            isChildStopped = true;
            return;
        }

        exitStatus = status;
        hasChildExited = true;
    }

    void pollChild()
    {
        auto status = 0;

        if (::waitpid(child.supervisor, &status, WNOHANG | WUNTRACED)
            == child.supervisor)
        {
            recordStatus(status);
        }
    }

    void waitForChildExit()
    {
        auto status = 0;
        auto result = ::waitpid(child.supervisor, &status, 0);

        if (result == child.supervisor)
        {
            recordStatus(status);
            return;
        }

        if (result < 0 && errno != EINTR)
            hasChildExited = true;
    }

    // The program stopped itself (claude on Ctrl-Z): give the terminal back
    // and stop too, so the shell sees a suspended job; on fg, take the
    // terminal again and wake the supervisor, which wakes the program.
    void suspendLikeTheProgram(std::optional<RawTerminalMode>& rawMode)
    {
        isChildStopped = false;
        options.onTrace("pty: program stopped; suspending with "
                        + describeSignal(suspendSignal));

        if (rawMode)
            rawMode->leave();

        struct sigaction defaultAction = {};
        struct sigaction relayAction = {};
        defaultAction.sa_handler = SIG_DFL;
        sigemptyset(&defaultAction.sa_mask);
        sigaction(suspendSignal, &defaultAction, &relayAction);
        ::kill(::getpid(), suspendSignal);
        sigaction(suspendSignal, &relayAction, nullptr);

        if (rawMode)
            rawMode->enter();

        copyWindowSize();
        ::kill(child.supervisor, SIGCONT);
        options.onTrace("pty: continued");
    }

    void drainChildOutput()
    {
        auto buffer = std::array<char, transferBufferSize> {};

        while (isMasterOpen)
        {
            auto count =
                ::read(child.masterDescriptor, buffer.data(), buffer.size());

            if (count < 0 && errno == EINTR)
                continue;

            if (count <= 0)
                return;

            writeAll(STDOUT_FILENO, buffer.data(), static_cast<std::size_t>(count));
        }
    }

    const PtyOptions& options;
    PseudoTerminalChild child;
    std::string pendingInput;
    bool isMasterOpen = true;
    bool hasChildExited = false;
    bool isChildStopped = false;
    int exitStatus = 0;
};
} // namespace

int convertWaitStatusToExitCode(int waitStatus)
{
    if (WIFEXITED(waitStatus))
        return WEXITSTATUS(waitStatus);

    if (WIFSIGNALED(waitStatus))
        return shellSignalExitBase + WTERMSIG(waitStatus);

    return waitStatus;
}

int runAttached(const PtyOptions& options)
{
    auto host = AttachedHost {options};
    return host.run();
}

struct PtySession::Native
{
    Native(const PtyOptions& optionsToUse,
           TerminalSize size,
           std::function<void(std::string_view)> onOutputToUse)
        : options(optionsToUse)
        , onOutput(std::move(onOutputToUse))
    {
        auto window = makeWindowSize(size);
        auto started = startOnPseudoTerminal(options, nullptr, &window);

        if (!started)
            return;

        child = *started;
        reader.start([this] { readUntilExit(); });
    }

    ~Native()
    {
        if (hasStarted() && !waitFor(0))
        {
            signalProgram(child, SIGHUP);

            if (!waitFor(sessionHangupGraceMilliseconds))
            {
                signalProgram(child, SIGKILL);
                ::kill(child.supervisor, SIGKILL);
            }
        }

        if (reader.isJoinable())
            reader.join();

        if (child.masterDescriptor >= 0)
            ::close(child.masterDescriptor);
    }

    Native(const Native&) = delete;
    Native& operator=(const Native&) = delete;

    [[nodiscard]] bool hasStarted() const { return child.supervisor > 0; }

    void readUntilExit()
    {
        auto buffer = std::array<char, transferBufferSize> {};

        while (true)
        {
            auto count =
                ::read(child.masterDescriptor, buffer.data(), buffer.size());

            if (count < 0 && errno == EINTR)
                continue;

            if (count <= 0)
                break;

            onOutput({buffer.data(), static_cast<std::size_t>(count)});
        }

        auto status = 0;

        while (::waitpid(child.supervisor, &status, 0) < 0 && errno == EINTR)
        {
        }

        auto lock = std::lock_guard {mutex};
        exitCode = convertWaitStatusToExitCode(status);
        exited.notify_all();
    }

    std::optional<int> waitFor(int milliseconds)
    {
        auto lock = std::unique_lock {mutex};
        exited.wait_for(lock,
                        std::chrono::milliseconds {milliseconds},
                        [this] { return exitCode.has_value(); });
        return exitCode;
    }

    int wait()
    {
        auto lock = std::unique_lock {mutex};
        exited.wait(lock, [this] { return exitCode.has_value(); });
        return *exitCode;
    }

    PtyOptions options;
    std::function<void(std::string_view)> onOutput;
    PseudoTerminalChild child;
    eacp::Threads::Thread reader;
    std::mutex mutex;
    std::condition_variable exited;
    std::optional<int> exitCode;
};

PtySession::PtySession(const PtyOptions& options,
                       TerminalSize size,
                       std::function<void(std::string_view)> onOutput)
    : native(std::make_unique<Native>(options, size, std::move(onOutput)))
{
}

PtySession::~PtySession() = default;

bool PtySession::hasStarted() const
{
    return native->hasStarted();
}

bool PtySession::isRunning() const
{
    return hasStarted() && !native->waitFor(0);
}

bool PtySession::write(std::string_view bytes)
{
    if (!hasStarted())
        return false;

    return writeAll(native->child.masterDescriptor, bytes.data(), bytes.size());
}

void PtySession::resize(TerminalSize size)
{
    if (hasStarted())
        applyTerminalSize(native->child.masterDescriptor, size);
}

void PtySession::sendSignal(int signalNumber)
{
    if (hasStarted())
        signalProgram(native->child, signalNumber);
}

int PtySession::wait()
{
    if (!hasStarted())
        return executableNotRunnableExitCode;

    return native->wait();
}

std::optional<int> PtySession::waitFor(int milliseconds)
{
    if (!hasStarted())
        return executableNotRunnableExitCode;

    return native->waitFor(milliseconds);
}
} // namespace pty
