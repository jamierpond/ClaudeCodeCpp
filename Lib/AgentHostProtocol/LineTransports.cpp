#include "LineTransports.h"

#include <LineSplitter.h>

#include <eacp/Core/Process/Process.h>
#include <eacp/Core/Threads/EventLoop.h>

#include <cstdio>
#include <iostream>
#include <mutex>
#include <thread>

namespace ahp
{
namespace
{
std::string removeTrailingCarriageReturn(std::string line)
{
    if (!line.empty() && line.back() == '\r')
        line.pop_back();

    return line;
}
} // namespace

struct StandardStreamHostTransport::Native
    : std::enable_shared_from_this<StandardStreamHostTransport::Native>
{
    Native(AgentHost& hostToUse, std::function<void()> onInputClosedToUse)
        : host(hostToUse)
        , onInputClosed(std::move(onInputClosedToUse))
    {
    }

    void writeLine(const std::string& text)
    {
        auto lock = std::scoped_lock {outputMutex};
        std::fwrite(text.data(), 1, text.size(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }

    void receiveLine(const std::string& line)
    {
        if (!line.empty())
            host.receiveMessage(connection, line);
    }

    // The reader can block in getline forever, so it is detached and only
    // ever reaches the transport through a weak reference on the main thread.
    void startReading()
    {
        auto weakSelf = weak_from_this();
        std::thread {
            [weakSelf]
            {
                auto line = std::string {};

                while (std::getline(std::cin, line))
                {
                    eacp::Threads::callAsync(
                        [weakSelf, text = removeTrailingCarriageReturn(line)]
                        {
                            if (auto self = weakSelf.lock())
                                self->receiveLine(text);
                        });
                }

                eacp::Threads::callAsync(
                    [weakSelf]
                    {
                        if (auto self = weakSelf.lock())
                            self->onInputClosed();
                    });
            }}
            .detach();
    }

    AgentHost& host;
    std::function<void()> onInputClosed;
    ConnectionId connection = 0;
    std::mutex outputMutex;
};

StandardStreamHostTransport::StandardStreamHostTransport(
    AgentHost& host, std::function<void()> onInputClosed)
    : native(std::make_shared<Native>(host, std::move(onInputClosed)))
{
}

StandardStreamHostTransport::~StandardStreamHostTransport()
{
    native->host.closeConnection(native->connection);
}

void StandardStreamHostTransport::start()
{
    auto callbacks = ConnectionCallbacks {};
    auto weakNative = std::weak_ptr<Native> {native};
    callbacks.send = [weakNative](const std::string& text)
    {
        if (auto self = weakNative.lock())
            self->writeLine(text);
    };
    callbacks.close = [weakNative]
    {
        if (auto self = weakNative.lock())
            self->onInputClosed();
    };
    native->connection = native->host.openConnection(std::move(callbacks));
    native->startReading();
}

struct ChildProcessConnection::Native
    : std::enable_shared_from_this<ChildProcessConnection::Native>
{
    explicit Native(ChildProcessConnectionOptions optionsToUse)
        : options(std::move(optionsToUse))
    {
    }

    ~Native()
    {
        if (process)
            process->kill();

        if (exitWatcher.joinable())
            exitWatcher.join();
    }

    bool start(const ChildProcessConnection& owner)
    {
        onMessage = owner.onMessage;
        onExit = owner.onExit;
        auto processOptions = eacp::Processes::ProcessOptions {};
        processOptions.executable = options.executable;

        for (const auto& argument: options.arguments)
            processOptions.arguments.add(argument);

        auto weakSelf = weak_from_this();
        processOptions.onOutput = [weakSelf](std::string_view chunk)
        {
            eacp::Threads::callAsync(
                [weakSelf, bytes = std::string {chunk}]
                {
                    if (auto self = weakSelf.lock())
                        self->receiveChunk(bytes);
                });
        };

        process =
            std::make_unique<eacp::Processes::Process>(std::move(processOptions));

        if (!process->launched())
            return false;

        exitWatcher = std::thread {[weakSelf, launched = process.get()]
                                   {
                                       auto exitCode = launched->wait();
                                       eacp::Threads::callAsync(
                                           [weakSelf, exitCode]
                                           {
                                               if (auto self = weakSelf.lock())
                                                   self->onExit(exitCode);
                                           });
                                   }};
        return true;
    }

    void receiveChunk(std::string_view chunk)
    {
        for (auto& line: splitter.appendChunk(chunk))
        {
            while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
                line.pop_back();

            if (!line.empty())
                onMessage(line);
        }
    }

    ChildProcessConnectionOptions options;
    std::function<void(const std::string&)> onMessage;
    std::function<void(int)> onExit;
    std::unique_ptr<eacp::Processes::Process> process;
    std::thread exitWatcher;
    textlines::LineSplitter splitter;
};

ChildProcessConnection::ChildProcessConnection(ChildProcessConnectionOptions options)
    : native(std::make_shared<Native>(std::move(options)))
{
}

ChildProcessConnection::~ChildProcessConnection() = default;

bool ChildProcessConnection::start()
{
    return native->start(*this);
}

void ChildProcessConnection::send(const std::string& text)
{
    if (native->process)
        native->process->writeToInput(text + "\n");
}

void ChildProcessConnection::close()
{
    if (native->process)
        native->process->closeInput();
}
} // namespace ahp
