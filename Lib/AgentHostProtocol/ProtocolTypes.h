#pragma once

#include <Miro/Reflect.h>

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace ahp
{
// The Agent Host Protocol's wire types (specification 1.1.0, types/ in
// microsoft/agent-host-protocol), for the parts this library implements.
// Optional members are Miro::Omittable so an absent value writes no key, as
// TypeScript's `field?: T` does. Shapes the library only carries through
// (string-or-markdown text, tool input, tool result content, _meta) are raw
// JSON so nothing a peer sends is lost.

using Uri = std::string;
using StringOrMarkdown = Miro::JSON;

namespace ChannelUris
{
inline constexpr auto root = std::string_view {"ahp-root://"};
inline constexpr auto sessionScheme = std::string_view {"ahp-session:"};
inline constexpr auto chatScheme = std::string_view {"ahp-chat:"};
} // namespace ChannelUris

// SessionStatus is a bitset: bits 0-4 are the activity, bits 5 and up are flags.
namespace SessionStatus
{
inline constexpr auto idle = std::uint32_t {1};
inline constexpr auto error = std::uint32_t {1} << 1;
inline constexpr auto inProgress = std::uint32_t {1} << 3;
inline constexpr auto inputNeeded =
    (std::uint32_t {1} << 3) | (std::uint32_t {1} << 4);
inline constexpr auto isRead = std::uint32_t {1} << 5;
inline constexpr auto isArchived = std::uint32_t {1} << 6;
inline constexpr auto activityMask = (std::uint32_t {1} << 5) - 1;
} // namespace SessionStatus

namespace SessionLifecycle
{
inline constexpr auto creating = std::string_view {"creating"};
inline constexpr auto ready = std::string_view {"ready"};
inline constexpr auto failed = std::string_view {"failed"};
} // namespace SessionLifecycle

namespace TurnState
{
inline constexpr auto complete = std::string_view {"complete"};
inline constexpr auto cancelled = std::string_view {"cancelled"};
inline constexpr auto error = std::string_view {"error"};
} // namespace TurnState

namespace ToolCallConfirmationReason
{
inline constexpr auto notNeeded = std::string_view {"not-needed"};
inline constexpr auto userAction = std::string_view {"user-action"};
inline constexpr auto setting = std::string_view {"setting"};
} // namespace ToolCallConfirmationReason

namespace ToolCallCancellationReason
{
inline constexpr auto denied = std::string_view {"denied"};
inline constexpr auto skipped = std::string_view {"skipped"};
inline constexpr auto resultDenied = std::string_view {"result-denied"};
} // namespace ToolCallCancellationReason

namespace ChatInteractivity
{
inline constexpr auto full = std::string_view {"full"};
inline constexpr auto readOnly = std::string_view {"read-only"};
} // namespace ChatInteractivity

struct ErrorInfo
{
    std::string errorType;
    std::string message;
    Miro::Omittable<std::string> stack;

    MIRO_REFLECT(errorType, message, stack)
};

struct UsageInfo
{
    Miro::Omittable<std::int64_t> inputTokens;
    Miro::Omittable<std::int64_t> outputTokens;
    Miro::Omittable<std::string> model;
    Miro::Omittable<std::int64_t> cacheReadTokens;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(inputTokens,
                         "inputTokens",
                         outputTokens,
                         "outputTokens",
                         model,
                         "model",
                         cacheReadTokens,
                         "cacheReadTokens",
                         metadata,
                         "_meta")
};

struct ModelSelection
{
    std::string id;
    Miro::Omittable<Miro::JSON> config;

    MIRO_REFLECT(id, config)
};

struct MessageOrigin
{
    std::string kind = "user";

    MIRO_REFLECT(kind)
};

struct Message
{
    std::string text;
    MessageOrigin origin;
    Miro::Omittable<std::vector<Miro::JSON>> attachments;
    Miro::Omittable<ModelSelection> model;
    Miro::Omittable<Miro::JSON> agent;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(text,
                         "text",
                         origin,
                         "origin",
                         attachments,
                         "attachments",
                         model,
                         "model",
                         agent,
                         "agent",
                         metadata,
                         "_meta")
};

struct ConfirmationOption
{
    std::string id;
    std::string label;
    std::string kind;
    Miro::Omittable<int> group;

    MIRO_REFLECT(id, label, kind, group)
};

struct ToolCallIdentity
{
    std::string toolCallId;
    std::string toolName;
    std::string displayName;
    Miro::Omittable<std::string> intention;
    Miro::Omittable<Miro::JSON> contributor;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(toolCallId,
                         "toolCallId",
                         toolName,
                         "toolName",
                         displayName,
                         "displayName",
                         intention,
                         "intention",
                         contributor,
                         "contributor",
                         metadata,
                         "_meta")
};

struct ToolCallResultFields
{
    bool success = false;
    StringOrMarkdown pastTenseMessage;
    Miro::Omittable<std::vector<Miro::JSON>> content;
    Miro::Omittable<Miro::JSON> structuredContent;
    Miro::Omittable<Miro::JSON> resultMetadata;
    Miro::Omittable<Miro::JSON> error;

    MIRO_REFLECT(
        success, pastTenseMessage, content, structuredContent, resultMetadata, error)
};

struct ToolCallStreamingState : ToolCallIdentity
{
    static constexpr auto miroTag = "streaming";

    Miro::Omittable<std::string> partialInput;
    Miro::Omittable<StringOrMarkdown> invocationMessage;

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R& ref)
    {
        ToolCallIdentity::reflect(ref);
        MIRO_FIELDS(ref, partialInput, invocationMessage)
    }
};

struct ToolCallPendingConfirmationState : ToolCallIdentity
{
    static constexpr auto miroTag = "pending-confirmation";

    StringOrMarkdown invocationMessage;
    Miro::Omittable<Miro::JSON> toolInput;
    Miro::Omittable<StringOrMarkdown> confirmationTitle;
    Miro::Omittable<Miro::JSON> riskAssessment;
    Miro::Omittable<Miro::JSON> edits;
    Miro::Omittable<bool> editable;
    Miro::Omittable<std::vector<ConfirmationOption>> options;

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R& ref)
    {
        ToolCallIdentity::reflect(ref);
        MIRO_FIELDS(ref,
                    invocationMessage,
                    toolInput,
                    confirmationTitle,
                    riskAssessment,
                    edits,
                    editable,
                    options)
    }
};

struct ToolCallRunningState : ToolCallIdentity
{
    static constexpr auto miroTag = "running";

    StringOrMarkdown invocationMessage;
    Miro::Omittable<Miro::JSON> toolInput;
    std::string confirmed;
    Miro::Omittable<ConfirmationOption> selectedOption;
    Miro::Omittable<std::vector<Miro::JSON>> content;

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R& ref)
    {
        ToolCallIdentity::reflect(ref);
        MIRO_FIELDS(
            ref, invocationMessage, toolInput, confirmed, selectedOption, content)
    }
};

struct ToolCallPendingResultConfirmationState
    : ToolCallIdentity
    , ToolCallResultFields
{
    static constexpr auto miroTag = "pending-result-confirmation";

    StringOrMarkdown invocationMessage;
    Miro::Omittable<Miro::JSON> toolInput;
    std::string confirmed;
    Miro::Omittable<ConfirmationOption> selectedOption;

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R& ref)
    {
        ToolCallIdentity::reflect(ref);
        ToolCallResultFields::reflect(ref);
        MIRO_FIELDS(ref, invocationMessage, toolInput, confirmed, selectedOption)
    }
};

struct ToolCallCompletedState
    : ToolCallIdentity
    , ToolCallResultFields
{
    static constexpr auto miroTag = "completed";

    StringOrMarkdown invocationMessage;
    Miro::Omittable<Miro::JSON> toolInput;
    std::string confirmed;
    Miro::Omittable<ConfirmationOption> selectedOption;

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R& ref)
    {
        ToolCallIdentity::reflect(ref);
        ToolCallResultFields::reflect(ref);
        MIRO_FIELDS(ref, invocationMessage, toolInput, confirmed, selectedOption)
    }
};

struct ToolCallCancelledState : ToolCallIdentity
{
    static constexpr auto miroTag = "cancelled";

    StringOrMarkdown invocationMessage;
    Miro::Omittable<Miro::JSON> toolInput;
    std::string reason;
    Miro::Omittable<StringOrMarkdown> reasonMessage;
    Miro::Omittable<Message> userSuggestion;
    Miro::Omittable<ConfirmationOption> selectedOption;

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R& ref)
    {
        ToolCallIdentity::reflect(ref);
        MIRO_FIELDS(ref,
                    invocationMessage,
                    toolInput,
                    reason,
                    reasonMessage,
                    userSuggestion,
                    selectedOption)
    }
};

using ToolCallState = Miro::TaggedVariant<"status",
                                          ToolCallStreamingState,
                                          ToolCallPendingConfirmationState,
                                          ToolCallRunningState,
                                          ToolCallPendingResultConfirmationState,
                                          ToolCallCompletedState,
                                          ToolCallCancelledState>;

struct MarkdownResponsePart
{
    static constexpr auto miroTag = "markdown";

    std::string id;
    std::string content;

    MIRO_REFLECT(id, content)
};

struct ReasoningResponsePart
{
    static constexpr auto miroTag = "reasoning";

    std::string id;
    std::string content;
    Miro::Omittable<std::string> startedAt;
    Miro::Omittable<std::int64_t> duration;

    MIRO_REFLECT(id, content, startedAt, duration)
};

struct ToolCallResponsePart
{
    static constexpr auto miroTag = "toolCall";

    ToolCallState toolCall;

    MIRO_REFLECT(toolCall)
};

struct ErrorResponsePart
{
    static constexpr auto miroTag = "error";

    ErrorInfo error;
    Miro::Omittable<bool> resumable;

    MIRO_REFLECT(error, resumable)
};

struct SystemNotificationResponsePart
{
    static constexpr auto miroTag = "systemNotification";

    StringOrMarkdown content;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(content, "content", metadata, "_meta")
};

using ResponsePart = Miro::TaggedVariant<"kind",
                                         MarkdownResponsePart,
                                         ReasoningResponsePart,
                                         ToolCallResponsePart,
                                         ErrorResponsePart,
                                         SystemNotificationResponsePart>;

struct Turn
{
    std::string id;
    Miro::Omittable<std::string> startedAt;
    Miro::Omittable<std::int64_t> duration;
    Message message;
    std::vector<ResponsePart> responseParts;
    Miro::Omittable<UsageInfo> usage;
    std::string state;

    MIRO_REFLECT(id, startedAt, duration, message, responseParts, usage, state)
};

struct ActiveTurn
{
    std::string id;
    std::string startedAt;
    Message message;
    std::vector<ResponsePart> responseParts;
    Miro::Omittable<UsageInfo> usage;

    MIRO_REFLECT(id, startedAt, message, responseParts, usage)
};

struct ChatSummary
{
    Uri resource;
    std::string title;
    std::uint32_t status = SessionStatus::idle;
    Miro::Omittable<std::string> activity;
    std::string modifiedAt;
    Miro::Omittable<Miro::JSON> origin;
    Miro::Omittable<std::string> interactivity;
    Miro::Omittable<std::string> provider;

    MIRO_REFLECT(resource,
                 title,
                 status,
                 activity,
                 modifiedAt,
                 origin,
                 interactivity,
                 provider)
};

// Partial<ChatSummary> as session/chatUpdated carries it.
struct ChatSummaryChanges
{
    Miro::Omittable<std::string> title;
    Miro::Omittable<std::uint32_t> status;
    Miro::Omittable<std::string> activity;
    Miro::Omittable<std::string> modifiedAt;
    Miro::Omittable<std::string> interactivity;

    MIRO_REFLECT(title, status, activity, modifiedAt, interactivity)
};

struct ChatState
{
    Uri resource;
    std::string title;
    std::uint32_t status = SessionStatus::idle;
    Miro::Omittable<std::string> activity;
    std::string modifiedAt;
    Miro::Omittable<Miro::JSON> origin;
    Miro::Omittable<std::string> interactivity;
    Miro::Omittable<std::string> provider;
    std::vector<Turn> turns;
    Miro::Omittable<std::string> turnsNextCursor;
    Miro::Omittable<ActiveTurn> activeTurn;
    Miro::Omittable<Message> draft;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(resource,
                         "resource",
                         title,
                         "title",
                         status,
                         "status",
                         activity,
                         "activity",
                         modifiedAt,
                         "modifiedAt",
                         origin,
                         "origin",
                         interactivity,
                         "interactivity",
                         provider,
                         "provider",
                         turns,
                         "turns",
                         turnsNextCursor,
                         "turnsNextCursor",
                         activeTurn,
                         "activeTurn",
                         draft,
                         "draft",
                         metadata,
                         "_meta")
};

struct ProjectInfo
{
    Uri uri;
    std::string displayName;

    MIRO_REFLECT(uri, displayName)
};

struct SessionActiveClient
{
    std::string clientId;
    Miro::Omittable<std::string> displayName;
    std::vector<Miro::JSON> tools;

    MIRO_REFLECT(clientId, displayName, tools)
};

struct SessionToolConfirmationRequest
{
    static constexpr auto miroTag = "toolConfirmation";

    std::string id;
    Uri chat;
    std::string turnId;
    ToolCallState toolCall;

    MIRO_REFLECT(id, chat, turnId, toolCall)
};

using SessionInputRequest =
    Miro::TaggedVariant<"kind", SessionToolConfirmationRequest>;

struct SessionState
{
    std::string provider;
    std::string title;
    std::uint32_t status = SessionStatus::idle;
    Miro::Omittable<std::string> activity;
    Miro::Omittable<ProjectInfo> project;
    Miro::Omittable<std::vector<Uri>> workingDirectories;
    std::string lifecycle {SessionLifecycle::creating};
    Miro::Omittable<ErrorInfo> creationError;
    std::vector<SessionActiveClient> activeClients;
    std::vector<ChatSummary> chats;
    Miro::Omittable<Uri> defaultChat;
    Miro::Omittable<std::vector<SessionInputRequest>> inputNeeded;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(provider,
                         "provider",
                         title,
                         "title",
                         status,
                         "status",
                         activity,
                         "activity",
                         project,
                         "project",
                         workingDirectories,
                         "workingDirectories",
                         lifecycle,
                         "lifecycle",
                         creationError,
                         "creationError",
                         activeClients,
                         "activeClients",
                         chats,
                         "chats",
                         defaultChat,
                         "defaultChat",
                         inputNeeded,
                         "inputNeeded",
                         metadata,
                         "_meta")
};

struct SessionSummary
{
    Uri resource;
    std::string provider;
    std::string title;
    std::uint32_t status = SessionStatus::idle;
    Miro::Omittable<std::string> activity;
    std::string createdAt;
    std::string modifiedAt;
    Miro::Omittable<ProjectInfo> project;
    Miro::Omittable<std::vector<Uri>> workingDirectories;
    Miro::Omittable<Uri> defaultChat;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(resource,
                         "resource",
                         provider,
                         "provider",
                         title,
                         "title",
                         status,
                         "status",
                         activity,
                         "activity",
                         createdAt,
                         "createdAt",
                         modifiedAt,
                         "modifiedAt",
                         project,
                         "project",
                         workingDirectories,
                         "workingDirectories",
                         defaultChat,
                         "defaultChat",
                         metadata,
                         "_meta")
};

// Partial<SessionSummary> as root/sessionSummaryChanged carries it.
struct SessionSummaryChanges
{
    Miro::Omittable<std::string> title;
    Miro::Omittable<std::uint32_t> status;
    Miro::Omittable<std::string> activity;
    Miro::Omittable<std::string> modifiedAt;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(title,
                         "title",
                         status,
                         "status",
                         activity,
                         "activity",
                         modifiedAt,
                         "modifiedAt",
                         metadata,
                         "_meta")
};

struct SessionModelInfo
{
    std::string id;
    std::string provider;
    std::string name;
    Miro::Omittable<std::int64_t> maxContextWindow;
    Miro::Omittable<bool> supportsVision;
    Miro::Omittable<std::string> vendor;

    MIRO_REFLECT(id, provider, name, maxContextWindow, supportsVision, vendor)
};

struct AgentInfo
{
    std::string provider;
    std::string displayName;
    std::string description;
    std::vector<SessionModelInfo> models;
    Miro::Omittable<Miro::JSON> capabilities;

    MIRO_REFLECT(provider, displayName, description, models, capabilities)
};

struct RootState
{
    std::vector<AgentInfo> agents;
    Miro::Omittable<std::int64_t> activeSessions;

    MIRO_REFLECT(agents, activeSessions)
};

// ---- Actions -------------------------------------------------------------

struct RootAgentsChangedAction
{
    static constexpr auto miroTag = "root/agentsChanged";

    std::vector<AgentInfo> agents;

    MIRO_REFLECT(agents)
};

struct RootActiveSessionsChangedAction
{
    static constexpr auto miroTag = "root/activeSessionsChanged";

    std::int64_t activeSessions = 0;

    MIRO_REFLECT(activeSessions)
};

struct SessionReadyAction
{
    static constexpr auto miroTag = "session/ready";

    template <std::derived_from<Miro::Reflector> R>
    void reflect(R&)
    {
    }
};

struct SessionCreationFailedAction
{
    static constexpr auto miroTag = "session/creationFailed";

    ErrorInfo error;

    MIRO_REFLECT(error)
};

struct SessionChatAddedAction
{
    static constexpr auto miroTag = "session/chatAdded";

    ChatSummary summary;

    MIRO_REFLECT(summary)
};

struct SessionChatUpdatedAction
{
    static constexpr auto miroTag = "session/chatUpdated";

    Uri chat;
    ChatSummaryChanges changes;

    MIRO_REFLECT(chat, changes)
};

struct SessionDefaultChatChangedAction
{
    static constexpr auto miroTag = "session/defaultChatChanged";

    Miro::Omittable<Uri> defaultChat;

    MIRO_REFLECT(defaultChat)
};

struct SessionTitleChangedAction
{
    static constexpr auto miroTag = "session/titleChanged";

    std::string title;

    MIRO_REFLECT(title)
};

struct SessionIsReadChangedAction
{
    static constexpr auto miroTag = "session/isReadChanged";

    bool isRead = false;

    MIRO_REFLECT(isRead)
};

struct SessionActivityChangedAction
{
    static constexpr auto miroTag = "session/activityChanged";

    Miro::Omittable<std::string> activity;

    MIRO_REFLECT(activity)
};

struct SessionInputNeededSetAction
{
    static constexpr auto miroTag = "session/inputNeededSet";

    SessionInputRequest request;

    MIRO_REFLECT(request)
};

struct SessionInputNeededRemovedAction
{
    static constexpr auto miroTag = "session/inputNeededRemoved";

    std::string id;

    MIRO_REFLECT(id)
};

struct ChatTurnStartedAction
{
    static constexpr auto miroTag = "chat/turnStarted";

    std::string turnId;
    std::string startedAt;
    Message message;
    Miro::Omittable<std::string> queuedMessageId;

    MIRO_REFLECT(turnId, startedAt, message, queuedMessageId)
};

struct ChatDeltaAction
{
    static constexpr auto miroTag = "chat/delta";

    std::string turnId;
    std::string partId;
    std::string content;

    MIRO_REFLECT(turnId, partId, content)
};

struct ChatResponsePartAction
{
    static constexpr auto miroTag = "chat/responsePart";

    std::string turnId;
    ResponsePart part;

    MIRO_REFLECT(turnId, part)
};

struct ChatReasoningAction
{
    static constexpr auto miroTag = "chat/reasoning";

    std::string turnId;
    std::string partId;
    std::string content;
    Miro::Omittable<std::string> startedAt;
    Miro::Omittable<std::int64_t> duration;

    MIRO_REFLECT(turnId, partId, content, startedAt, duration)
};

struct ChatToolCallStartAction
{
    static constexpr auto miroTag = "chat/toolCallStart";

    std::string turnId;
    std::string toolCallId;
    std::string toolName;
    std::string displayName;
    Miro::Omittable<std::string> intention;
    Miro::Omittable<Miro::JSON> contributor;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(turnId,
                         "turnId",
                         toolCallId,
                         "toolCallId",
                         toolName,
                         "toolName",
                         displayName,
                         "displayName",
                         intention,
                         "intention",
                         contributor,
                         "contributor",
                         metadata,
                         "_meta")
};

struct ChatToolCallDeltaAction
{
    static constexpr auto miroTag = "chat/toolCallDelta";

    std::string turnId;
    std::string toolCallId;
    Miro::Omittable<std::string> content;
    Miro::Omittable<StringOrMarkdown> invocationMessage;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(turnId,
                         "turnId",
                         toolCallId,
                         "toolCallId",
                         content,
                         "content",
                         invocationMessage,
                         "invocationMessage",
                         metadata,
                         "_meta")
};

struct ChatToolCallReadyAction
{
    static constexpr auto miroTag = "chat/toolCallReady";

    std::string turnId;
    std::string toolCallId;
    StringOrMarkdown invocationMessage;
    Miro::Omittable<Miro::JSON> toolInput;
    Miro::Omittable<StringOrMarkdown> confirmationTitle;
    Miro::Omittable<Miro::JSON> riskAssessment;
    Miro::Omittable<Miro::JSON> edits;
    Miro::Omittable<bool> editable;
    Miro::Omittable<std::string> confirmed;
    Miro::Omittable<std::vector<ConfirmationOption>> options;
    Miro::Omittable<std::string> intention;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(turnId,
                         "turnId",
                         toolCallId,
                         "toolCallId",
                         invocationMessage,
                         "invocationMessage",
                         toolInput,
                         "toolInput",
                         confirmationTitle,
                         "confirmationTitle",
                         riskAssessment,
                         "riskAssessment",
                         edits,
                         "edits",
                         editable,
                         "editable",
                         confirmed,
                         "confirmed",
                         options,
                         "options",
                         intention,
                         "intention",
                         metadata,
                         "_meta")
};

// Both forms of chat/toolCallConfirmed: `approved` decides which members apply.
struct ChatToolCallConfirmedAction
{
    static constexpr auto miroTag = "chat/toolCallConfirmed";

    std::string turnId;
    std::string toolCallId;
    bool approved = false;
    Miro::Omittable<std::string> confirmed;
    Miro::Omittable<std::string> editedToolInput;
    Miro::Omittable<std::string> selectedOptionId;
    Miro::Omittable<std::string> reason;
    Miro::Omittable<StringOrMarkdown> reasonMessage;
    Miro::Omittable<Message> userSuggestion;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(turnId,
                         "turnId",
                         toolCallId,
                         "toolCallId",
                         approved,
                         "approved",
                         confirmed,
                         "confirmed",
                         editedToolInput,
                         "editedToolInput",
                         selectedOptionId,
                         "selectedOptionId",
                         reason,
                         "reason",
                         reasonMessage,
                         "reasonMessage",
                         userSuggestion,
                         "userSuggestion",
                         metadata,
                         "_meta")
};

struct ChatToolCallCompleteAction
{
    static constexpr auto miroTag = "chat/toolCallComplete";

    std::string turnId;
    std::string toolCallId;
    ToolCallResultFields result;
    Miro::Omittable<bool> requiresResultConfirmation;
    Miro::Omittable<Miro::JSON> metadata;

    MIRO_REFLECT_MEMBERS(turnId,
                         "turnId",
                         toolCallId,
                         "toolCallId",
                         result,
                         "result",
                         requiresResultConfirmation,
                         "requiresResultConfirmation",
                         metadata,
                         "_meta")
};

struct ChatToolCallResultConfirmedAction
{
    static constexpr auto miroTag = "chat/toolCallResultConfirmed";

    std::string turnId;
    std::string toolCallId;
    bool approved = false;

    MIRO_REFLECT(turnId, toolCallId, approved)
};

struct ChatTurnCompleteAction
{
    static constexpr auto miroTag = "chat/turnComplete";

    std::string turnId;
    std::int64_t duration = 0;

    MIRO_REFLECT(turnId, duration)
};

struct ChatTurnCancelledAction
{
    static constexpr auto miroTag = "chat/turnCancelled";

    std::string turnId;
    std::int64_t duration = 0;

    MIRO_REFLECT(turnId, duration)
};

struct ChatErrorAction
{
    static constexpr auto miroTag = "chat/error";

    std::string turnId;
    std::int64_t duration = 0;

    // Always an ErrorResponsePart on the wire; reducers ignore any other kind.
    ResponsePart part;

    MIRO_REFLECT(turnId, duration, part)
};

struct ChatUsageAction
{
    static constexpr auto miroTag = "chat/usage";

    std::string turnId;
    UsageInfo usage;

    MIRO_REFLECT(turnId, usage)
};

struct ChatIsReadChangedAction
{
    static constexpr auto miroTag = "chat/isReadChanged";

    bool isRead = false;

    MIRO_REFLECT(isRead)
};

struct ChatActivityChangedAction
{
    static constexpr auto miroTag = "chat/activityChanged";

    Miro::Omittable<std::string> activity;

    MIRO_REFLECT(activity)
};

using Action = Miro::TaggedVariant<"type",
                                   RootAgentsChangedAction,
                                   RootActiveSessionsChangedAction,
                                   SessionReadyAction,
                                   SessionCreationFailedAction,
                                   SessionChatAddedAction,
                                   SessionChatUpdatedAction,
                                   SessionDefaultChatChangedAction,
                                   SessionTitleChangedAction,
                                   SessionIsReadChangedAction,
                                   SessionActivityChangedAction,
                                   SessionInputNeededSetAction,
                                   SessionInputNeededRemovedAction,
                                   ChatTurnStartedAction,
                                   ChatDeltaAction,
                                   ChatResponsePartAction,
                                   ChatReasoningAction,
                                   ChatToolCallStartAction,
                                   ChatToolCallDeltaAction,
                                   ChatToolCallReadyAction,
                                   ChatToolCallConfirmedAction,
                                   ChatToolCallCompleteAction,
                                   ChatToolCallResultConfirmedAction,
                                   ChatTurnCompleteAction,
                                   ChatTurnCancelledAction,
                                   ChatErrorAction,
                                   ChatUsageAction,
                                   ChatIsReadChangedAction,
                                   ChatActivityChangedAction>;

// The `type` of every action Action models.
bool isModelledActionType(std::string_view type);

// An action object's "type", empty when it has none.
std::string readActionTypeName(const Miro::JSON& action);

template <typename ActionType>
Action makeAction(ActionType action)
{
    auto wrapped = Action {};
    wrapped.value = std::move(action);
    return wrapped;
}

struct ActionOrigin
{
    std::string clientId;
    std::int64_t clientSeq = 0;

    MIRO_REFLECT(clientId, clientSeq)
};

// The action is kept as JSON so a rejected action the library does not model
// is echoed back exactly as the client sent it.
struct ActionEnvelope
{
    Uri channel;
    Miro::JSON action;
    std::int64_t serverSeq = 0;
    Miro::Omittable<ActionOrigin> origin;
    Miro::Omittable<std::string> rejectionReason;

    MIRO_REFLECT(channel, action, serverSeq, origin, rejectionReason)
};

struct Snapshot
{
    Uri resource;
    Miro::JSON state;
    std::int64_t fromSeq = 0;

    MIRO_REFLECT(resource, state, fromSeq)
};

// ---- Commands ------------------------------------------------------------

struct Implementation
{
    std::string name;
    Miro::Omittable<std::string> version;
    Miro::Omittable<std::string> title;

    MIRO_REFLECT(name, version, title)
};

struct InitializeParams
{
    Uri channel {ChannelUris::root};
    std::vector<std::string> protocolVersions;
    std::string clientId;
    Miro::Omittable<Implementation> clientInfo;
    Miro::Omittable<std::vector<Uri>> initialSubscriptions;
    Miro::Omittable<std::string> locale;

    MIRO_REFLECT(channel,
                 protocolVersions,
                 clientId,
                 clientInfo,
                 initialSubscriptions,
                 locale)
};

struct HostEnvironment
{
    Miro::Omittable<std::string> pathStyle;

    MIRO_REFLECT(pathStyle)
};

struct InitializeResult
{
    std::string protocolVersion;
    std::int64_t serverSeq = 0;
    Miro::Omittable<Implementation> serverInfo;
    std::vector<Snapshot> snapshots;
    Miro::Omittable<HostEnvironment> environment;
    Miro::Omittable<Uri> defaultDirectory;

    MIRO_REFLECT(protocolVersion,
                 serverSeq,
                 serverInfo,
                 snapshots,
                 environment,
                 defaultDirectory)
};

struct ReconnectParams
{
    Uri channel {ChannelUris::root};
    std::string clientId;
    std::int64_t lastSeenServerSeq = 0;
    std::vector<Uri> subscriptions;

    MIRO_REFLECT(channel, clientId, lastSeenServerSeq, subscriptions)
};

// Both forms of ReconnectResult: `type` is "replay" or "snapshot".
struct ReconnectResult
{
    std::string type;
    Miro::Omittable<std::vector<ActionEnvelope>> actions;
    Miro::Omittable<std::vector<Uri>> missing;
    Miro::Omittable<std::vector<Snapshot>> snapshots;

    MIRO_REFLECT(type, actions, missing, snapshots)
};

struct SubscribeParams
{
    Uri channel;

    MIRO_REFLECT(channel)
};

struct SubscribeResult
{
    Miro::Omittable<Snapshot> snapshot;

    MIRO_REFLECT(snapshot)
};

struct ChannelParams
{
    Uri channel;

    MIRO_REFLECT(channel)
};

struct DispatchActionParams
{
    Uri channel;
    std::int64_t clientSeq = 0;
    Miro::JSON action;

    MIRO_REFLECT(channel, clientSeq, action)
};

struct CreateSessionParams
{
    Uri channel;
    Miro::Omittable<std::string> provider;
    Miro::Omittable<std::vector<Uri>> workingDirectories;
    Miro::Omittable<Miro::JSON> config;
    Miro::Omittable<SessionActiveClient> activeClient;
    Miro::Omittable<std::string> progressToken;

    MIRO_REFLECT(
        channel, provider, workingDirectories, config, activeClient, progressToken)
};

struct ListSessionsParams
{
    Uri channel {ChannelUris::root};
    Miro::Omittable<std::int64_t> limit;
    Miro::Omittable<std::string> cursor;

    MIRO_REFLECT(channel, limit, cursor)
};

struct ListSessionsResult
{
    std::vector<SessionSummary> items;
    Miro::Omittable<std::string> nextCursor;

    MIRO_REFLECT(items, nextCursor)
};

struct SessionAddedParams
{
    Uri channel {ChannelUris::root};
    SessionSummary summary;

    MIRO_REFLECT(channel, summary)
};

struct SessionRemovedParams
{
    Uri channel {ChannelUris::root};
    Uri session;

    MIRO_REFLECT(channel, session)
};

struct SessionSummaryChangedParams
{
    Uri channel {ChannelUris::root};
    Uri session;
    SessionSummaryChanges changes;

    MIRO_REFLECT(channel, session, changes)
};

namespace ErrorCodes
{
inline constexpr auto parseError = -32700;
inline constexpr auto invalidRequest = -32600;
inline constexpr auto methodNotFound = -32601;
inline constexpr auto invalidParams = -32602;
inline constexpr auto internalError = -32603;
inline constexpr auto sessionNotFound = -32001;
inline constexpr auto providerNotFound = -32002;
inline constexpr auto sessionAlreadyExists = -32003;
inline constexpr auto turnInProgress = -32004;
inline constexpr auto unsupportedProtocolVersion = -32005;
inline constexpr auto notFound = -32008;
} // namespace ErrorCodes

namespace Methods
{
inline constexpr auto initialize = std::string_view {"initialize"};
inline constexpr auto reconnect = std::string_view {"reconnect"};
inline constexpr auto ping = std::string_view {"ping"};
inline constexpr auto subscribe = std::string_view {"subscribe"};
inline constexpr auto unsubscribe = std::string_view {"unsubscribe"};
inline constexpr auto dispatchAction = std::string_view {"dispatchAction"};
inline constexpr auto action = std::string_view {"action"};
inline constexpr auto createSession = std::string_view {"createSession"};
inline constexpr auto disposeSession = std::string_view {"disposeSession"};
inline constexpr auto createChat = std::string_view {"createChat"};
inline constexpr auto listSessions = std::string_view {"listSessions"};
inline constexpr auto fetchTurns = std::string_view {"fetchTurns"};
inline constexpr auto sessionAdded = std::string_view {"root/sessionAdded"};
inline constexpr auto sessionRemoved = std::string_view {"root/sessionRemoved"};
inline constexpr auto sessionSummaryChanged =
    std::string_view {"root/sessionSummaryChanged"};
} // namespace Methods

bool isSessionUri(std::string_view uri);
bool isChatUri(std::string_view uri);
} // namespace ahp
