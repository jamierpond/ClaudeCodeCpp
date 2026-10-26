#pragma once

#include "Messages.h"

#include <Miro/Reflect.h>

#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace claudecli
{
// What a host writes on claude's stdin with --input-format stream-json
// (docs/claude-cli-protocol.md §3 and §4). Every format function returns one
// NDJSON line, newline included.

struct TextBlock
{
    std::string text;
};

struct ImageBlock
{
    std::string mediaType;
    std::string base64Data;
};

using OutgoingContent = std::variant<TextBlock, ImageBlock, Miro::JSON>;

struct OutgoingUserMessage
{
    // Sent as the plain string form when content is empty.
    std::string text;
    std::vector<OutgoingContent> content;
    std::optional<std::string> parentToolUseId;
    std::optional<std::string> sessionId;
};

OutgoingUserMessage makeTextUserMessage(std::string text);

std::string formatUserMessageLine(const OutgoingUserMessage& message);

struct InitializeRequest
{
    static constexpr auto subtype = std::string_view {"initialize"};

    Miro::Omittable<Miro::JSON> hooks;
    Miro::Omittable<Miro::JSON> agents;
    Miro::Omittable<bool> excludeDynamicSections;
    Miro::Omittable<bool> systemPromptSnapshot;
    Miro::Omittable<std::vector<std::string>> skills;
    Miro::Omittable<bool> forwardSubagentText;

    MIRO_REFLECT(hooks,
                 agents,
                 excludeDynamicSections,
                 systemPromptSnapshot,
                 skills,
                 forwardSubagentText)
};

struct InterruptRequest
{
    static constexpr auto subtype = std::string_view {"interrupt"};
};

struct SetPermissionModeRequest
{
    static constexpr auto subtype = std::string_view {"set_permission_mode"};

    std::string mode;

    MIRO_REFLECT(mode)
};

struct SetModelRequest
{
    static constexpr auto subtype = std::string_view {"set_model"};

    // Empty selects the default model.
    std::optional<std::string> model;

    MIRO_REFLECT(model)
};

struct SetMaxThinkingTokensRequest
{
    static constexpr auto subtype = std::string_view {"set_max_thinking_tokens"};

    std::optional<std::int64_t> maxThinkingTokens;

    MIRO_REFLECT_MEMBERS(maxThinkingTokens, "max_thinking_tokens")
};

struct GetContextUsageRequest
{
    static constexpr auto subtype = std::string_view {"get_context_usage"};
};

struct McpStatusRequest
{
    static constexpr auto subtype = std::string_view {"mcp_status"};
};

struct McpReconnectRequest
{
    static constexpr auto subtype = std::string_view {"mcp_reconnect"};

    std::string serverName;

    MIRO_REFLECT(serverName)
};

struct McpToggleRequest
{
    static constexpr auto subtype = std::string_view {"mcp_toggle"};

    std::string serverName;
    bool enabled = true;

    MIRO_REFLECT(serverName, enabled)
};

struct McpSetServersRequest
{
    static constexpr auto subtype = std::string_view {"mcp_set_servers"};

    Miro::JSON servers;

    MIRO_REFLECT(servers)
};

// The host's own message to an SDK MCP server, the reverse of mcp_message.
struct McpMessageClientRequest
{
    static constexpr auto subtype = std::string_view {"mcp_message"};

    std::string serverName;
    Miro::JSON message;

    MIRO_REFLECT_MEMBERS(serverName, "server_name", message, "message")
};

struct RewindFilesRequest
{
    static constexpr auto subtype = std::string_view {"rewind_files"};

    std::string userMessageId;
    Miro::Omittable<bool> dryRun;

    MIRO_REFLECT_MEMBERS(userMessageId, "user_message_id", dryRun, "dry_run")
};

struct StopTaskRequest
{
    static constexpr auto subtype = std::string_view {"stop_task"};

    std::string taskId;

    MIRO_REFLECT_MEMBERS(taskId, "task_id")
};

struct ReloadPluginsRequest
{
    static constexpr auto subtype = std::string_view {"reload_plugins"};
};

struct ApplyFlagSettingsRequest
{
    static constexpr auto subtype = std::string_view {"apply_flag_settings"};

    Miro::JSON settings;

    MIRO_REFLECT(settings)
};

struct GetSettingsRequest
{
    static constexpr auto subtype = std::string_view {"get_settings"};
};

// Tells claude a file was read at `mtime` even though that Read is no longer
// in context, so an Edit of it still validates.
struct SeedReadStateRequest
{
    static constexpr auto subtype = std::string_view {"seed_read_state"};

    std::string path;
    std::int64_t mtime = 0;

    MIRO_REFLECT(path, mtime)
};

struct GenerateSessionTitleRequest
{
    static constexpr auto subtype = std::string_view {"generate_session_title"};
};

struct EndSessionRequest
{
    static constexpr auto subtype = std::string_view {"end_session"};
};

// Any subtype not modelled above: `fields` sit beside "subtype".
struct CustomControlRequest
{
    std::string subtype;
    Miro::Json::Object fields;
};

using ControlRequest = std::variant<InitializeRequest,
                                    InterruptRequest,
                                    SetPermissionModeRequest,
                                    SetModelRequest,
                                    SetMaxThinkingTokensRequest,
                                    GetContextUsageRequest,
                                    McpStatusRequest,
                                    McpReconnectRequest,
                                    McpToggleRequest,
                                    McpSetServersRequest,
                                    McpMessageClientRequest,
                                    RewindFilesRequest,
                                    StopTaskRequest,
                                    ReloadPluginsRequest,
                                    ApplyFlagSettingsRequest,
                                    GetSettingsRequest,
                                    SeedReadStateRequest,
                                    GenerateSessionTitleRequest,
                                    EndSessionRequest,
                                    CustomControlRequest>;

// "req_<counter>_<8 random hex digits>", the form the SDKs use; any unique
// string would do.
std::string makeRequestId(int counter);

std::string getControlRequestSubtype(const ControlRequest& request);

Miro::JSON makeControlRequestBody(const ControlRequest& request);

std::string formatControlRequestLine(const std::string& requestId,
                                     const ControlRequest& request);

struct PermissionAllow
{
    // The tool's input as claude sent it when left empty.
    std::optional<Miro::JSON> updatedInput;
    std::optional<Miro::JSON> updatedPermissions;
};

struct PermissionDeny
{
    std::string message;
    bool interrupt = false;
};

using PermissionDecision = std::variant<PermissionAllow, PermissionDeny>;

Miro::JSON makePermissionResponseBody(const PermissionDecision& decision,
                                      const CanUseToolRequest& request);

struct ElicitationResponse
{
    // "accept", "decline" or "cancel", as MCP spells them.
    std::string action = "cancel";
    std::optional<Miro::JSON> content;
};

Miro::JSON makeElicitationResponseBody(const ElicitationResponse& response);

// The JSON-RPC answer for a message no handler took: an error for a
// request, an empty result for a notification.
Miro::JSON makeUnhandledMcpResponseBody(const McpMessageRequest& request);

std::string formatSuccessResponseLine(const std::string& requestId,
                                      const Miro::JSON& response);

std::string formatErrorResponseLine(const std::string& requestId,
                                    const std::string& error);
} // namespace claudecli
