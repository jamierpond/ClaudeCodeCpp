#pragma once

#include "Host.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ahp
{
// AHP over a line-delimited byte stream: each JSON-RPC message is printed
// compactly, so it has no newline of its own, and is followed by one. This
// is how the host is reached over ssh: `ssh <machine> claude-agent-host
// --stdio` carries the stream on the ssh channel.

// The host on this process's own stdin and stdout. Lines are read on a
// thread of their own and handed to the host on eacp's main thread.
// onInputClosed runs when stdin ends or the host closes the connection (a
// refused protocol version): the process has no other client, so it ends.
class StandardStreamHostTransport
{
public:
    StandardStreamHostTransport(AgentHost& host,
                                std::function<void()> onInputClosed);
    ~StandardStreamHostTransport();

    StandardStreamHostTransport(const StandardStreamHostTransport&) = delete;
    StandardStreamHostTransport&
        operator=(const StandardStreamHostTransport&) = delete;

    void start();

private:
    struct Native;
    std::shared_ptr<Native> native;
};

struct ChildProcessConnectionOptions
{
    std::string executable;
    std::vector<std::string> arguments;
};

// The client end of a host started as a child process: the host itself with
// --stdio, or ssh running it on another machine. Lines from the child's
// stdout come to onMessage on eacp's main thread.
class ChildProcessConnection
{
public:
    explicit ChildProcessConnection(ChildProcessConnectionOptions options);
    ~ChildProcessConnection();

    ChildProcessConnection(const ChildProcessConnection&) = delete;
    ChildProcessConnection& operator=(const ChildProcessConnection&) = delete;

    // onMessage and onExit are taken as they are when start is called.
    bool start();
    void send(const std::string& text);
    void close();

    std::function<void(const std::string& text)> onMessage =
        [](const std::string&) {};
    std::function<void(int exitCode)> onExit = [](int) {};

private:
    struct Native;
    std::shared_ptr<Native> native;
};
} // namespace ahp
