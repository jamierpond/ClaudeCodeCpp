# The Agent Host Protocol, knowing nothing about claude: wire types, JSON-RPC
# framing, reducers, the host (channels, subscriptions, action log, replay),
# the client and line-delimited transports.
add_library(AgentHostProtocol STATIC
        Client.cpp
        Host.cpp
        JsonRpc.cpp
        LineTransports.cpp
        ProtocolTypes.cpp
        ProtocolVersions.cpp
        Reducers.cpp
        Timestamps.cpp)

target_include_directories(AgentHostProtocol PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(AgentHostProtocol PUBLIC eacp-core Miro PRIVATE TextLines)
set_strict_warnings_level(AgentHostProtocol)

# The WebSocket server transport, apart so a client needs no network library.
add_library(AgentHostWebSocket STATIC WebSocketHostTransport.cpp)
target_link_libraries(AgentHostWebSocket PUBLIC AgentHostProtocol PRIVATE eacp-network)
set_strict_warnings_level(AgentHostWebSocket)
