#pragma once

#include "Host.h"

#include <cstdint>
#include <memory>

namespace ahp
{
struct WebSocketHostOptions
{
    // 0 asks the system for a free port.
    std::uint16_t port = 0;

    // Loopback only unless asked: the protocol has no authentication of its own.
    bool listensOnAllInterfaces = false;
};

// The host as a WebSocket server, the transport VS Code and the reference
// clients use: one JSON-RPC message per text frame.
class WebSocketHostTransport
{
public:
    WebSocketHostTransport(AgentHost& host, WebSocketHostOptions options);
    ~WebSocketHostTransport();

    WebSocketHostTransport(const WebSocketHostTransport&) = delete;
    WebSocketHostTransport& operator=(const WebSocketHostTransport&) = delete;

    bool listen();
    [[nodiscard]] std::uint16_t getPort() const;

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace ahp
