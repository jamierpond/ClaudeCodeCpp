#pragma once

#include <Miro/Reflect.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace claudecli
{
// What `claude -p --output-format stream-json --verbose` writes, one struct
// per line type (docs/claude-cli-protocol.md §2). Every struct keeps the line
// it was read from as `raw`, so fields not modelled here are never lost.

struct ContentBlock
{
    std::string type;
    std::optional<std::string> text;
    std::optional<std::string> thinking;
    std::optional<std::string> signature;
    std::optional<std::string> id;
    std::optional<std::string> name;
    Miro::JSON input;
    std::optional<std::string> toolUseId;
    Miro::JSON content;
    std::optional<bool> isError;

    MIRO_REFLECT_MEMBERS(type,
                         "type",
                         text,
                         "text",
                         thinking,
                         "thinking",
                         signature,
                         "signature",
                         id,
                         "id",
                         name,
                         "name",
                         input,
                         "input",
                         toolUseId,
                         "tool_use_id",
                         content,
                         "content",
                         isError,
                         "is_error")
};

struct TokenUsage
{
    std::optional<std::int64_t> inputTokens;
    std::optional<std::int64_t> outputTokens;
    std::optional<std::int64_t> cacheCreationInputTokens;
    std::optional<std::int64_t> cacheReadInputTokens;
    std::optional<std::string> serviceTier;

    MIRO_REFLECT_MEMBERS(inputTokens,
                         "input_tokens",
                         outputTokens,
                         "output_tokens",
                         cacheCreationInputTokens,
                         "cache_creation_input_tokens",
                         cacheReadInputTokens,
                         "cache_read_input_tokens",
                         serviceTier,
                         "service_tier")
};

struct ModelUsage
{
    std::optional<std::int64_t> inputTokens;
    std::optional<std::int64_t> outputTokens;
    std::optional<std::int64_t> cacheReadInputTokens;
    std::optional<std::int64_t> cacheCreationInputTokens;
    std::optional<std::int64_t> webSearchRequests;
    std::optional<double> costUsd;
    std::optional<std::int64_t> contextWindow;
    std::optional<std::int64_t> maxOutputTokens;

    MIRO_REFLECT_MEMBERS(inputTokens,
                         "inputTokens",
                         outputTokens,
                         "outputTokens",
                         cacheReadInputTokens,
                         "cacheReadInputTokens",
                         cacheCreationInputTokens,
                         "cacheCreationInputTokens",
                         webSearchRequests,
                         "webSearchRequests",
                         costUsd,
                         "costUSD",
                         contextWindow,
                         "contextWindow",
                         maxOutputTokens,
                         "maxOutputTokens")
};

struct McpServerState
{
    std::string name;
    std::string status;
    std::optional<std::string> source;

    MIRO_REFLECT(name, status, source)
};

struct PluginDescription
{
    std::string name;
    std::optional<std::string> path;
    std::optional<std::string> source;
    std::optional<std::string> version;

    MIRO_REFLECT(name, path, source, version)
};

struct PluginLoadError
{
    std::string plugin;
    std::string type;
    std::string message;
    std::optional<std::string> path;

    MIRO_REFLECT(plugin, type, message, path)
};

struct McpServerConfigurationError
{
    std::string name;
    std::string type;
    std::string message;

    MIRO_REFLECT(name, type, message)
};

struct MemoryPaths
{
    std::optional<std::string> automatic;

    MIRO_REFLECT_MEMBERS(automatic, "auto")
};

struct SystemInitMessage
{
    std::string cwd;
    std::string sessionId;
    std::vector<std::string> tools;
    std::vector<McpServerState> mcpServers;
    std::string model;
    std::string permissionMode;
    std::vector<std::string> slashCommands;
    std::vector<std::string> terminalSlashCommands;
    std::vector<PluginLoadError> pluginErrors;
    std::vector<McpServerConfigurationError> mcpServerErrors;
    std::optional<MemoryPaths> memoryPaths;
    std::optional<std::string> apiKeySource;
    std::optional<std::string> claudeCodeVersion;
    std::optional<std::string> outputStyle;
    std::vector<std::string> agents;
    Miro::JSON skills;
    std::vector<PluginDescription> plugins;
    std::vector<std::string> capabilities;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(cwd,
                         "cwd",
                         sessionId,
                         "session_id",
                         tools,
                         "tools",
                         mcpServers,
                         "mcp_servers",
                         model,
                         "model",
                         permissionMode,
                         "permissionMode",
                         slashCommands,
                         "slash_commands",
                         terminalSlashCommands,
                         "terminal_slash_commands",
                         pluginErrors,
                         "plugin_errors",
                         mcpServerErrors,
                         "mcp_server_errors",
                         memoryPaths,
                         "memory_paths",
                         apiKeySource,
                         "apiKeySource",
                         claudeCodeVersion,
                         "claude_code_version",
                         outputStyle,
                         "output_style",
                         agents,
                         "agents",
                         skills,
                         "skills",
                         plugins,
                         "plugins",
                         capabilities,
                         "capabilities",
                         uuid,
                         "uuid")
};

struct SystemCompactBoundaryMessage
{
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON compactMetadata;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(
        sessionId, "session_id", uuid, "uuid", compactMetadata, "compact_metadata")
};

struct SystemStatusMessage
{
    std::optional<std::string> status;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(status, "status", sessionId, "session_id", uuid, "uuid")
};

struct HookEventMessage
{
    std::string subtype;
    std::optional<std::string> hookId;
    std::optional<std::string> hookName;
    std::optional<std::string> hookEvent;
    std::optional<std::string> output;
    std::optional<std::string> standardOutput;
    std::optional<std::string> standardError;
    std::optional<std::int64_t> exitCode;
    std::optional<std::string> outcome;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(subtype,
                         "subtype",
                         hookId,
                         "hook_id",
                         hookName,
                         "hook_name",
                         hookEvent,
                         "hook_event",
                         output,
                         "output",
                         standardOutput,
                         "stdout",
                         standardError,
                         "stderr",
                         exitCode,
                         "exit_code",
                         outcome,
                         "outcome",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

struct ApiRetryWithoutResponse
{
    std::optional<std::int64_t> waitedMs;
    std::optional<std::int64_t> retryWaitMs;

    MIRO_REFLECT_MEMBERS(waitedMs, "waited_ms", retryWaitMs, "retry_wait_ms")
};

struct ApiRetryMessage
{
    std::optional<ApiRetryWithoutResponse> noResponse;
    std::optional<std::int64_t> attempt;
    std::optional<std::int64_t> maxRetries;
    std::optional<std::int64_t> retryDelayMs;
    std::optional<std::int64_t> errorStatus;
    std::optional<std::string> error;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(noResponse,
                         "no_response",
                         attempt,
                         "attempt",
                         maxRetries,
                         "max_retries",
                         retryDelayMs,
                         "retry_delay_ms",
                         errorStatus,
                         "error_status",
                         error,
                         "error",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

struct ThinkingTokensMessage
{
    std::optional<std::int64_t> estimatedTokens;
    std::optional<std::int64_t> estimatedTokensDelta;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(estimatedTokens,
                         "estimated_tokens",
                         estimatedTokensDelta,
                         "estimated_tokens_delta",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

// Only with CLAUDE_CODE_SYNC_PLUGIN_INSTALL: "started" and "completed" around
// the install, "installed" or "failed" per plugin.
struct PluginInstallMessage
{
    std::string status;
    std::optional<std::string> name;
    std::optional<std::string> error;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(status,
                         "status",
                         name,
                         "name",
                         error,
                         "error",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

// An MCP server confirming that a URL-mode elicitation finished.
struct ElicitationCompleteMessage
{
    std::string mcpServerName;
    std::string elicitationId;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(mcpServerName,
                         "mcp_server_name",
                         elicitationId,
                         "elicitation_id",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

// Every other system subtype: permission_denied, task_started and the rest
// whose payloads are unconfirmed.
struct SystemMessage
{
    std::string subtype;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(subtype, "subtype", sessionId, "session_id", uuid, "uuid")
};

struct AssistantPayload
{
    std::optional<std::string> model;
    std::optional<std::string> id;
    std::optional<std::string> role;
    std::vector<ContentBlock> content;
    std::optional<std::string> stopReason;
    std::optional<TokenUsage> usage;

    MIRO_REFLECT_MEMBERS(model,
                         "model",
                         id,
                         "id",
                         role,
                         "role",
                         content,
                         "content",
                         stopReason,
                         "stop_reason",
                         usage,
                         "usage")
};

struct AssistantMessage
{
    AssistantPayload message;
    std::optional<std::string> parentToolUseId;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    std::optional<std::string> timestamp;
    std::optional<std::string> requestId;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(message,
                         "message",
                         parentToolUseId,
                         "parent_tool_use_id",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid",
                         timestamp,
                         "timestamp",
                         requestId,
                         "request_id")
};

struct UserPayload
{
    std::optional<std::string> role;

    // A string or an array of content blocks, as the API takes it.
    Miro::JSON content;

    MIRO_REFLECT(role, content)
};

struct UserMessage
{
    UserPayload message;
    std::optional<std::string> parentToolUseId;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON toolUseResult;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(message,
                         "message",
                         parentToolUseId,
                         "parent_tool_use_id",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid",
                         toolUseResult,
                         "toolUseResult")
};

enum class ResultSubtype
{
    success,
    errorMaxTurns,
    errorMaxBudgetUsd,
    errorDuringExecution,
    errorMaxStructuredOutputRetries,
    unknown
};

struct PermissionDenial
{
    std::optional<std::string> toolName;
    std::optional<std::string> toolUseId;
    Miro::JSON toolInput;

    MIRO_REFLECT_MEMBERS(
        toolName, "tool_name", toolUseId, "tool_use_id", toolInput, "tool_input")
};

struct SubagentRequestCounts
{
    std::optional<std::int64_t> background;
    std::optional<std::int64_t> foreground;
    std::optional<std::int64_t> unset;

    MIRO_REFLECT(background, foreground, unset)
};

struct SubagentKillCounts
{
    std::optional<std::int64_t> parent;
    std::optional<std::int64_t> user;
    std::optional<std::int64_t> system;

    MIRO_REFLECT(parent, user, system)
};

struct SubagentStatistics
{
    std::optional<std::int64_t> spawned;
    std::optional<SubagentRequestCounts> requested;
    std::optional<std::int64_t> startedInBackground;
    std::optional<std::int64_t> maximumDepth;
    std::optional<std::int64_t> spawnedBySubagents;
    std::optional<std::int64_t> completed;
    std::optional<std::int64_t> failed;
    std::optional<SubagentKillCounts> killed;

    MIRO_REFLECT_MEMBERS(spawned,
                         "spawned",
                         requested,
                         "requested",
                         startedInBackground,
                         "started_in_background",
                         maximumDepth,
                         "max_depth",
                         spawnedBySubagents,
                         "spawned_by_subagents",
                         completed,
                         "completed",
                         failed,
                         "failed",
                         killed,
                         "killed")
};

struct ResultMessage
{
    std::string subtype;
    bool isError = false;
    std::optional<std::int64_t> apiErrorStatus;
    std::optional<std::int64_t> durationMs;
    std::optional<std::int64_t> durationApiMs;
    std::optional<std::int64_t> numberOfTurns;
    std::optional<std::string> result;
    std::optional<std::string> stopReason;
    std::optional<std::string> sessionId;
    std::optional<double> totalCostUsd;
    std::optional<TokenUsage> usage;
    std::map<std::string, ModelUsage> modelUsage;
    std::vector<PermissionDenial> permissionDenials;
    std::optional<std::string> terminalReason;
    std::optional<Miro::JSON> structuredOutput;
    std::map<std::string, ModelUsage> modelUsageSinceLastResult;
    std::optional<SubagentStatistics> subagentStatistics;
    std::optional<std::int64_t> safetyStops;
    std::optional<std::string> fastModeState;
    std::optional<std::string> fastModeDisabledReason;
    std::optional<std::int64_t> timeToFirstTokenMs;
    std::optional<std::int64_t> timeToFirstStreamTokenMs;
    std::optional<std::int64_t> timeToRequestMs;
    std::optional<std::int64_t> firstContentFrameMs;
    std::optional<std::int64_t> queuedTurnCount;
    std::optional<std::int64_t> resultIndex;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(subtype,
                         "subtype",
                         isError,
                         "is_error",
                         apiErrorStatus,
                         "api_error_status",
                         durationMs,
                         "duration_ms",
                         durationApiMs,
                         "duration_api_ms",
                         numberOfTurns,
                         "num_turns",
                         result,
                         "result",
                         stopReason,
                         "stop_reason",
                         sessionId,
                         "session_id",
                         totalCostUsd,
                         "total_cost_usd",
                         usage,
                         "usage",
                         modelUsage,
                         "modelUsage",
                         permissionDenials,
                         "permission_denials",
                         terminalReason,
                         "terminal_reason",
                         structuredOutput,
                         "structured_output",
                         modelUsageSinceLastResult,
                         "model_usage_since_last_result",
                         subagentStatistics,
                         "subagent_stats",
                         safetyStops,
                         "safety_stops",
                         fastModeState,
                         "fast_mode_state",
                         fastModeDisabledReason,
                         "fast_mode_disabled_reason",
                         timeToFirstTokenMs,
                         "ttft_ms",
                         timeToFirstStreamTokenMs,
                         "ttft_stream_ms",
                         timeToRequestMs,
                         "time_to_request_ms",
                         firstContentFrameMs,
                         "first_content_frame_ms",
                         queuedTurnCount,
                         "queued_turn_count",
                         resultIndex,
                         "result_index",
                         uuid,
                         "uuid")
};

ResultSubtype getResultSubtype(const ResultMessage& message);

struct StreamDelta
{
    std::optional<std::string> type;
    std::optional<std::string> text;
    std::optional<std::string> thinking;
    std::optional<std::string> partialJson;
    std::optional<std::string> signature;
    std::optional<std::string> stopReason;

    MIRO_REFLECT_MEMBERS(type,
                         "type",
                         text,
                         "text",
                         thinking,
                         "thinking",
                         partialJson,
                         "partial_json",
                         signature,
                         "signature",
                         stopReason,
                         "stop_reason")
};

// One raw Anthropic streaming event: message_start, content_block_start,
// content_block_delta, content_block_stop, message_delta, message_stop.
struct StreamEvent
{
    std::string type;
    std::optional<std::int64_t> index;
    std::optional<StreamDelta> delta;
    std::optional<ContentBlock> contentBlock;
    Miro::JSON message;
    std::optional<TokenUsage> usage;

    MIRO_REFLECT_MEMBERS(type,
                         "type",
                         index,
                         "index",
                         delta,
                         "delta",
                         contentBlock,
                         "content_block",
                         message,
                         "message",
                         usage,
                         "usage")
};

struct StreamEventMessage
{
    StreamEvent event;
    std::optional<std::string> parentToolUseId;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    std::optional<std::string> apiMessageId;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(event,
                         "event",
                         parentToolUseId,
                         "parent_tool_use_id",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid",
                         apiMessageId,
                         "api_message_id")
};

struct RateLimitInformation
{
    std::optional<std::string> status;
    std::optional<std::int64_t> resetsAt;
    std::optional<std::string> rateLimitType;
    std::optional<std::string> overageStatus;
    std::optional<bool> isUsingOverage;

    MIRO_REFLECT(status, resetsAt, rateLimitType, overageStatus, isUsingOverage)
};

struct RateLimitEventMessage
{
    RateLimitInformation rateLimitInformation;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(rateLimitInformation,
                         "rate_limit_info",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

struct CanUseToolRequest
{
    std::string toolName;
    Miro::JSON input;
    Miro::JSON permissionSuggestions;
    std::optional<std::string> blockedPath;
    std::optional<std::string> decisionReason;
    std::optional<std::string> title;
    std::optional<std::string> displayName;
    std::optional<std::string> description;
    std::optional<std::string> toolUseId;
    std::optional<std::string> agentId;

    MIRO_REFLECT_MEMBERS(toolName,
                         "tool_name",
                         input,
                         "input",
                         permissionSuggestions,
                         "permission_suggestions",
                         blockedPath,
                         "blocked_path",
                         decisionReason,
                         "decision_reason",
                         title,
                         "title",
                         displayName,
                         "display_name",
                         description,
                         "description",
                         toolUseId,
                         "tool_use_id",
                         agentId,
                         "agent_id")
};

struct HookCallbackRequest
{
    std::string callbackId;
    Miro::JSON input;
    std::optional<std::string> toolUseId;

    MIRO_REFLECT_MEMBERS(
        callbackId, "callback_id", input, "input", toolUseId, "tool_use_id")
};

struct McpMessageRequest
{
    std::string serverName;
    Miro::JSON message;

    MIRO_REFLECT_MEMBERS(serverName, "server_name", message, "message")
};

// An MCP server asking the user for input; its payload is not documented,
// so only the server name is read and the rest stays in the request's raw.
struct ElicitationRequest
{
    std::optional<std::string> serverName;
    std::optional<std::string> message;

    MIRO_REFLECT_MEMBERS(serverName, "mcp_server_name", message, "message")
};

struct UnknownControlRequest
{
    std::string subtype;
};

using InboundControlRequest = std::variant<CanUseToolRequest,
                                           HookCallbackRequest,
                                           McpMessageRequest,
                                           ElicitationRequest,
                                           UnknownControlRequest>;

struct ControlRequestMessage
{
    std::string requestId;
    std::string subtype;
    InboundControlRequest request;
    Miro::JSON raw;
};

struct ControlResponsePayload
{
    std::string subtype;
    std::string requestId;
    Miro::JSON response;
    std::optional<std::string> error;

    MIRO_REFLECT_MEMBERS(subtype,
                         "subtype",
                         requestId,
                         "request_id",
                         response,
                         "response",
                         error,
                         "error")
};

struct ControlResponseMessage
{
    ControlResponsePayload response;
    Miro::JSON raw;

    MIRO_REFLECT(response)
};

bool isSuccessfulResponse(const ControlResponseMessage& message);

struct ControlCancelRequestMessage
{
    std::string requestId;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(requestId, "request_id")
};

// Types whose payloads the protocol doc could not confirm: the envelope is
// read, the rest is in raw.
struct ToolProgressMessage
{
    std::optional<std::string> toolUseId;
    std::optional<std::string> toolName;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(toolUseId,
                         "tool_use_id",
                         toolName,
                         "tool_name",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

struct ToolUseSummaryMessage
{
    std::optional<std::string> summary;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(summary, "summary", sessionId, "session_id", uuid, "uuid")
};

struct PromptSuggestionMessage
{
    std::optional<std::string> suggestion;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(
        suggestion, "suggestion", sessionId, "session_id", uuid, "uuid")
};

struct AuthStatusMessage
{
    std::optional<bool> isAuthenticating;
    std::vector<std::string> output;
    std::optional<std::string> error;
    std::optional<std::string> sessionId;
    std::optional<std::string> uuid;
    Miro::JSON raw;

    MIRO_REFLECT_MEMBERS(isAuthenticating,
                         "isAuthenticating",
                         output,
                         "output",
                         error,
                         "error",
                         sessionId,
                         "session_id",
                         uuid,
                         "uuid")
};

struct KeepAliveMessage
{
    Miro::JSON raw;
};

struct UnknownMessage
{
    std::string type;

    // Empty when the line was valid JSON of a type not modelled here.
    std::string parseError;
    Miro::JSON raw;
};

using Message = std::variant<SystemInitMessage,
                             SystemCompactBoundaryMessage,
                             SystemStatusMessage,
                             HookEventMessage,
                             ApiRetryMessage,
                             ThinkingTokensMessage,
                             PluginInstallMessage,
                             ElicitationCompleteMessage,
                             SystemMessage,
                             AssistantMessage,
                             UserMessage,
                             ResultMessage,
                             StreamEventMessage,
                             RateLimitEventMessage,
                             ControlRequestMessage,
                             ControlResponseMessage,
                             ControlCancelRequestMessage,
                             ToolProgressMessage,
                             ToolUseSummaryMessage,
                             PromptSuggestionMessage,
                             AuthStatusMessage,
                             KeepAliveMessage,
                             UnknownMessage>;

// Never throws: a line that is not JSON, or does not fit its type's struct,
// becomes an UnknownMessage carrying the reason.
Message parseMessageLine(std::string_view line);

Message parseMessage(const Miro::JSON& value);

const Miro::JSON& getRawMessage(const Message& message);

std::string_view getMessageTypeName(const Message& message);
} // namespace claudecli
