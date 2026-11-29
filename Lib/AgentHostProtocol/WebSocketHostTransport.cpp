#include "WebSocketHostTransport.h"

#include <eacp/Network/WebSocket/Server.h>

#include <map>

namespace ahp
{
struct WebSocketHostTransport::Native
{
    Native(AgentHost& hostToUse, WebSocketHostOptions optionsToUse)
        : host(hostToUse)
        , options(optionsToUse)
        , server(makeCallbacks(), makeServerOptions(optionsToUse))
    {
    }

    ~Native()
    {
        for (const auto& [client, connection]: connections)
            host.closeConnection(connection);
    }

    static eacp::WebSocket::ServerOptions
        makeServerOptions(WebSocketHostOptions options)
    {
        auto serverOptions = eacp::WebSocket::ServerOptions {};

        if (options.listensOnAllInterfaces)
            serverOptions.bindTo = eacp::BindInterface::any;

        return serverOptions;
    }

    eacp::WebSocket::ServerCallbacks makeCallbacks()
    {
        auto callbacks = eacp::WebSocket::ServerCallbacks {};
        callbacks.onConnect = [this](eacp::WebSocket::ClientId client,
                                     const eacp::WebSocket::Handshake&)
        { openConnection(client); };
        callbacks.onMessage = [this](eacp::WebSocket::ClientId client,
                                     const eacp::WebSocket::Message& message)
        {
            if (auto found = connections.find(client); found != connections.end())
                host.receiveMessage(found->second, message.data);
        };
        callbacks.onDisconnect = [this](eacp::WebSocket::ClientId client,
                                        const eacp::WebSocket::CloseStatus&)
        {
            if (auto found = connections.find(client); found != connections.end())
            {
                host.closeConnection(found->second);
                connections.erase(found);
            }
        };
        return callbacks;
    }

    void openConnection(eacp::WebSocket::ClientId client)
    {
        auto callbacks = ConnectionCallbacks {};
        callbacks.send = [this, client](const std::string& text)
        { server.send(client, text); };
        callbacks.close = [this, client] { server.close(client); };
        connections[client] = host.openConnection(std::move(callbacks));
    }

    AgentHost& host;
    WebSocketHostOptions options;
    std::map<eacp::WebSocket::ClientId, ConnectionId> connections;
    eacp::WebSocket::Server server;
};

WebSocketHostTransport::WebSocketHostTransport(AgentHost& host,
                                               WebSocketHostOptions options)
    : native(std::make_unique<Native>(host, options))
{
}

WebSocketHostTransport::~WebSocketHostTransport() = default;

bool WebSocketHostTransport::listen()
{
    return native->server.listen(native->options.port);
}

std::uint16_t WebSocketHostTransport::getPort() const
{
    return native->server.boundPort();
}
} // namespace ahp
