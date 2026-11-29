#include "Reducers.h"
#include "Timestamps.h"

#include <algorithm>
#include <functional>

namespace ahp
{
namespace
{
constexpr auto rootPrefix = std::string_view {"root/"};
constexpr auto sessionPrefix = std::string_view {"session/"};
constexpr auto chatPrefix = std::string_view {"chat/"};

std::uint32_t setStatusFlag(std::uint32_t status, std::uint32_t flag, bool isSet)
{
    if (isSet)
        return status | flag;

    return status & ~flag;
}

bool isBlockingToolCall(const ToolCallState& toolCall)
{
    return toolCall.holds<ToolCallPendingConfirmationState>()
           || toolCall.holds<ToolCallPendingResultConfirmationState>();
}

bool hasBlockingToolCall(const ChatState& state)
{
    if (!state.activeTurn)
        return false;

    for (const auto& part: state.activeTurn->responseParts)
    {
        if (part.holds<ToolCallResponsePart>()
            && isBlockingToolCall(part.as<ToolCallResponsePart>().toolCall))
            return true;
    }

    return false;
}

std::uint32_t computeStatusWithActivity(const ChatState& state,
                                        std::uint32_t activity)
{
    return (state.status & ~SessionStatus::activityMask) | activity;
}

Miro::JSON getInvocationMessage(const ToolCallState& toolCall)
{
    return std::visit(
        [](const auto& stateOfCall) -> Miro::JSON
        {
            using StateType = std::decay_t<decltype(stateOfCall)>;

            if constexpr (std::is_same_v<StateType, ToolCallStreamingState>)
            {
                if (stateOfCall.invocationMessage)
                    return *stateOfCall.invocationMessage;

                return Miro::JSON {std::string {}};
            }
            else
            {
                return stateOfCall.invocationMessage;
            }
        },
        toolCall.value);
}

Miro::Omittable<Miro::JSON> getToolInput(const ToolCallState& toolCall)
{
    return std::visit(
        [](const auto& stateOfCall) -> Miro::Omittable<Miro::JSON>
        {
            using StateType = std::decay_t<decltype(stateOfCall)>;

            if constexpr (std::is_same_v<StateType, ToolCallStreamingState>)
                return {};
            else
                return stateOfCall.toolInput;
        },
        toolCall.value);
}

ToolCallIdentity
    makeIdentityWithMetadata(const ToolCallState& toolCall,
                             const Miro::Omittable<Miro::JSON>& metadata)
{
    auto identity = getToolCallIdentity(toolCall);

    if (metadata)
        identity.metadata = metadata;

    return identity;
}

template <typename StateType>
ToolCallState makeToolCallState(const ToolCallIdentity& identity,
                                StateType stateOfCall)
{
    static_cast<ToolCallIdentity&>(stateOfCall) = identity;
    auto wrapped = ToolCallState {};
    wrapped.value = std::move(stateOfCall);
    return wrapped;
}

ToolCallState makeSkippedToolCall(const ToolCallState& toolCall)
{
    auto cancelled = ToolCallCancelledState {};
    cancelled.invocationMessage = getInvocationMessage(toolCall);
    cancelled.toolInput = getToolInput(toolCall);
    cancelled.reason = ToolCallCancellationReason::skipped;
    return makeToolCallState(getToolCallIdentity(toolCall), cancelled);
}

bool isTerminalToolCall(const ToolCallState& toolCall)
{
    return toolCall.holds<ToolCallCompletedState>()
           || toolCall.holds<ToolCallCancelledState>();
}

struct TurnEnding
{
    std::string_view turnState;
    std::int64_t duration = 0;
    std::optional<ResponsePart> errorPart;
};

void endTurn(ChatState& state, const std::string& turnId, const TurnEnding& ending)
{
    if (!state.activeTurn || state.activeTurn->id != turnId)
        return;

    auto& active = *state.activeTurn;

    for (auto& part: active.responseParts)
    {
        if (!part.holds<ToolCallResponsePart>())
            continue;

        auto& toolCall = part.as<ToolCallResponsePart>().toolCall;

        if (!isTerminalToolCall(toolCall))
            toolCall = makeSkippedToolCall(toolCall);
    }

    auto turn = Turn {};
    turn.id = active.id;
    turn.startedAt = active.startedAt;
    turn.duration = std::max(std::int64_t {0}, ending.duration);
    turn.message = active.message;
    turn.responseParts = std::move(active.responseParts);
    turn.usage = active.usage;
    turn.state = std::string {ending.turnState};

    if (ending.errorPart)
        turn.responseParts.push_back(*ending.errorPart);

    state.modifiedAt = addMillisecondsToTimestamp(active.startedAt, *turn.duration);
    state.turns.push_back(std::move(turn));
    state.activeTurn.reset();

    if (ending.errorPart)
        state.status = computeStatusWithActivity(state, SessionStatus::error);
    else
        state.status = computeChatStatus(state);
}

using ToolCallUpdater =
    std::function<std::optional<ToolCallState>(const ToolCallState&)>;

void updateToolCall(ChatState& state,
                    const std::string& turnId,
                    const std::string& toolCallId,
                    const ToolCallUpdater& updater)
{
    if (!state.activeTurn || state.activeTurn->id != turnId)
        return;

    for (auto& part: state.activeTurn->responseParts)
    {
        if (!part.holds<ToolCallResponsePart>())
            continue;

        auto& toolCall = part.as<ToolCallResponsePart>().toolCall;

        if (getToolCallIdentity(toolCall).toolCallId != toolCallId)
            continue;

        if (auto updated = updater(toolCall))
            toolCall = std::move(*updated);
    }
}

std::optional<std::string> getResponsePartId(const ResponsePart& part)
{
    if (part.holds<MarkdownResponsePart>())
        return part.as<MarkdownResponsePart>().id;

    if (part.holds<ReasoningResponsePart>())
        return part.as<ReasoningResponsePart>().id;

    if (part.holds<ToolCallResponsePart>())
        return getToolCallIdentity(part.as<ToolCallResponsePart>().toolCall)
            .toolCallId;

    return std::nullopt;
}

std::optional<std::reference_wrapper<ResponsePart>> findFirstResponsePart(
    ChatState& state, const std::string& turnId, const std::string& partId)
{
    if (!state.activeTurn || state.activeTurn->id != turnId)
        return std::nullopt;

    for (auto& part: state.activeTurn->responseParts)
    {
        if (getResponsePartId(part) == partId)
            return std::ref(part);
    }

    return std::nullopt;
}

std::optional<ConfirmationOption> findSelectedOption(
    const Miro::Omittable<std::vector<ConfirmationOption>>& options,
    const Miro::Omittable<std::string>& selectedOptionId)
{
    if (!options || !selectedOptionId)
        return std::nullopt;

    for (const auto& option: *options)
    {
        if (option.id == *selectedOptionId)
            return option;
    }

    return std::nullopt;
}

template <typename Value>
void replaceIfGiven(Miro::Omittable<Value>& target,
                    const Miro::Omittable<Value>& given)
{
    if (given)
        target = given;
}

// A re-confirmation keeps what the previous prompt had unless the action says otherwise.
void mergeConfirmationDetails(ToolCallPendingConfirmationState& pending,
                              const ChatToolCallReadyAction& action)
{
    replaceIfGiven(pending.confirmationTitle, action.confirmationTitle);
    replaceIfGiven(pending.riskAssessment, action.riskAssessment);
    replaceIfGiven(pending.edits, action.edits);
    replaceIfGiven(pending.editable, action.editable);
    replaceIfGiven(pending.options, action.options);
}

std::optional<ToolCallState>
    applyToolCallReady(const ToolCallState& toolCall,
                       const ChatToolCallReadyAction& action)
{
    auto isPending = toolCall.holds<ToolCallPendingConfirmationState>();

    if (!toolCall.holds<ToolCallStreamingState>()
        && !toolCall.holds<ToolCallRunningState>() && !isPending)
        return std::nullopt;

    auto identity = makeIdentityWithMetadata(toolCall, action.metadata);
    replaceIfGiven(identity.intention, action.intention);
    auto toolInput = getToolInput(toolCall);
    replaceIfGiven(toolInput, action.toolInput);

    if (action.confirmed)
    {
        auto running = ToolCallRunningState {};
        running.invocationMessage = action.invocationMessage;
        running.toolInput = toolInput;
        running.confirmed = *action.confirmed;
        return makeToolCallState(identity, running);
    }

    auto pending = ToolCallPendingConfirmationState {};

    if (isPending)
        pending = toolCall.as<ToolCallPendingConfirmationState>();

    pending.invocationMessage = action.invocationMessage;
    pending.toolInput = toolInput;
    mergeConfirmationDetails(pending, action);
    return makeToolCallState(identity, pending);
}

std::optional<ToolCallState>
    applyToolCallConfirmed(const ToolCallState& toolCall,
                           const ChatToolCallConfirmedAction& action)
{
    if (!toolCall.holds<ToolCallPendingConfirmationState>())
        return std::nullopt;

    const auto& pending = toolCall.as<ToolCallPendingConfirmationState>();
    auto identity = makeIdentityWithMetadata(toolCall, action.metadata);
    auto selectedOption =
        findSelectedOption(pending.options, action.selectedOptionId);

    if (action.approved)
    {
        auto running = ToolCallRunningState {};
        running.invocationMessage = pending.invocationMessage;
        running.toolInput = pending.toolInput;
        auto isInlineInput = pending.toolInput && pending.toolInput->isString();

        if (action.editedToolInput && isInlineInput)
            running.toolInput = Miro::JSON {*action.editedToolInput};

        running.confirmed =
            action.confirmed.has_value()
                ? *action.confirmed
                : std::string {ToolCallConfirmationReason::userAction};

        if (selectedOption)
            running.selectedOption = *selectedOption;

        return makeToolCallState(identity, running);
    }

    auto cancelled = ToolCallCancelledState {};
    cancelled.invocationMessage = pending.invocationMessage;
    cancelled.toolInput = pending.toolInput;
    cancelled.reason = action.reason.has_value()
                           ? *action.reason
                           : std::string {ToolCallCancellationReason::denied};
    cancelled.reasonMessage = action.reasonMessage;
    cancelled.userSuggestion = action.userSuggestion;

    if (selectedOption)
        cancelled.selectedOption = *selectedOption;

    return makeToolCallState(identity, cancelled);
}

template <typename ResultState>
ResultState makeFinishedToolCall(const ToolCallState& toolCall,
                                 const ChatToolCallCompleteAction& action)
{
    auto finished = ResultState {};
    static_cast<ToolCallResultFields&>(finished) = action.result;
    finished.invocationMessage = getInvocationMessage(toolCall);
    finished.toolInput = getToolInput(toolCall);
    finished.confirmed = std::string {ToolCallConfirmationReason::notNeeded};

    if (toolCall.holds<ToolCallRunningState>())
    {
        const auto& running = toolCall.as<ToolCallRunningState>();
        finished.confirmed = running.confirmed;
        finished.selectedOption = running.selectedOption;
    }

    return finished;
}

std::optional<ToolCallState>
    applyToolCallComplete(const ToolCallState& toolCall,
                          const ChatToolCallCompleteAction& action)
{
    if (!toolCall.holds<ToolCallRunningState>()
        && !toolCall.holds<ToolCallPendingConfirmationState>())
        return std::nullopt;

    auto identity = makeIdentityWithMetadata(toolCall, action.metadata);

    if (action.requiresResultConfirmation && *action.requiresResultConfirmation)
    {
        return makeToolCallState(
            identity,
            makeFinishedToolCall<ToolCallPendingResultConfirmationState>(toolCall,
                                                                         action));
    }

    return makeToolCallState(
        identity, makeFinishedToolCall<ToolCallCompletedState>(toolCall, action));
}

std::optional<ToolCallState>
    applyToolCallResultConfirmed(const ToolCallState& toolCall,
                                 const ChatToolCallResultConfirmedAction& action)
{
    if (!toolCall.holds<ToolCallPendingResultConfirmationState>())
        return std::nullopt;

    const auto& pending = toolCall.as<ToolCallPendingResultConfirmationState>();
    const auto& identity = getToolCallIdentity(toolCall);

    if (action.approved)
    {
        auto completed = ToolCallCompletedState {};
        static_cast<ToolCallResultFields&>(completed) =
            static_cast<const ToolCallResultFields&>(pending);
        completed.invocationMessage = pending.invocationMessage;
        completed.toolInput = pending.toolInput;
        completed.confirmed = pending.confirmed;
        completed.selectedOption = pending.selectedOption;
        return makeToolCallState(identity, completed);
    }

    auto cancelled = ToolCallCancelledState {};
    cancelled.invocationMessage = pending.invocationMessage;
    cancelled.toolInput = pending.toolInput;
    cancelled.reason = ToolCallCancellationReason::resultDenied;
    cancelled.selectedOption = pending.selectedOption;
    return makeToolCallState(identity, cancelled);
}

std::optional<ToolCallState>
    applyToolCallDelta(const ToolCallState& toolCall,
                       const ChatToolCallDeltaAction& action)
{
    if (!toolCall.holds<ToolCallStreamingState>())
        return std::nullopt;

    auto updated = toolCall;
    auto& streaming = updated.as<ToolCallStreamingState>();

    if (action.metadata)
        streaming.metadata = action.metadata;

    if (action.content)
    {
        auto partial = streaming.partialInput.has_value() ? *streaming.partialInput
                                                          : std::string {};
        streaming.partialInput = partial + *action.content;
    }

    if (action.invocationMessage)
        streaming.invocationMessage = action.invocationMessage;

    return updated;
}

void startTurn(ChatState& state, const ChatTurnStartedAction& action)
{
    auto turn = ActiveTurn {};
    turn.id = action.turnId;
    turn.startedAt = action.startedAt;
    turn.message = action.message;
    state.activeTurn = std::move(turn);
    state.status =
        setStatusFlag(computeChatStatus(state), SessionStatus::isRead, false);
    state.modifiedAt = action.startedAt;
}

void addToolCall(ChatState& state, const ChatToolCallStartAction& action)
{
    if (!state.activeTurn || state.activeTurn->id != action.turnId)
        return;

    auto streaming = ToolCallStreamingState {};
    streaming.toolCallId = action.toolCallId;
    streaming.toolName = action.toolName;
    streaming.displayName = action.displayName;
    streaming.intention = action.intention;
    streaming.contributor = action.contributor;
    streaming.metadata = action.metadata;

    auto part = ToolCallResponsePart {};
    part.toolCall.value = std::move(streaming);
    auto wrapped = ResponsePart {};
    wrapped.value = std::move(part);
    state.activeTurn->responseParts.push_back(std::move(wrapped));
}

void addResponsePart(ChatState& state, const ChatResponsePartAction& action)
{
    if (!state.activeTurn || state.activeTurn->id != action.turnId)
        return;

    if (action.part.holds<ErrorResponsePart>())
        return;

    state.activeTurn->responseParts.push_back(action.part);
}

void appendMarkdown(ChatState& state, const ChatDeltaAction& action)
{
    auto part = findFirstResponsePart(state, action.turnId, action.partId);

    if (part && part->get().holds<MarkdownResponsePart>())
        part->get().as<MarkdownResponsePart>().content += action.content;
}

void appendReasoning(ChatState& state, const ChatReasoningAction& action)
{
    auto part = findFirstResponsePart(state, action.turnId, action.partId);

    if (!part || !part->get().holds<ReasoningResponsePart>())
        return;

    auto& reasoning = part->get().as<ReasoningResponsePart>();
    reasoning.content += action.content;

    if (action.startedAt)
        reasoning.startedAt = action.startedAt;

    if (action.duration)
        reasoning.duration = action.duration;
}

void refreshStatus(ChatState& state)
{
    state.status = computeChatStatus(state);
}

void applyChatTurnAction(ChatState& state, const Action& action)
{
    std::visit(
        [&state](const auto& typed)
        {
            using ActionType = std::decay_t<decltype(typed)>;

            if constexpr (std::is_same_v<ActionType, ChatTurnStartedAction>)
                startTurn(state, typed);
            else if constexpr (std::is_same_v<ActionType, ChatDeltaAction>)
                appendMarkdown(state, typed);
            else if constexpr (std::is_same_v<ActionType, ChatResponsePartAction>)
                addResponsePart(state, typed);
            else if constexpr (std::is_same_v<ActionType, ChatReasoningAction>)
                appendReasoning(state, typed);
            else if constexpr (std::is_same_v<ActionType, ChatTurnCompleteAction>)
                endTurn(state,
                        typed.turnId,
                        {TurnState::complete, typed.duration, std::nullopt});
            else if constexpr (std::is_same_v<ActionType, ChatTurnCancelledAction>)
                endTurn(state,
                        typed.turnId,
                        {TurnState::cancelled, typed.duration, std::nullopt});
            else if constexpr (std::is_same_v<ActionType, ChatErrorAction>)
            {
                if (typed.part.template holds<ErrorResponsePart>())
                    endTurn(state,
                            typed.turnId,
                            {TurnState::error, typed.duration, typed.part});
            }
            else if constexpr (std::is_same_v<ActionType, ChatUsageAction>)
            {
                if (state.activeTurn && state.activeTurn->id == typed.turnId)
                    state.activeTurn->usage = typed.usage;
            }
        },
        action.value);
}

void applyChatToolCallAction(ChatState& state, const Action& action)
{
    std::visit(
        [&state](const auto& typed)
        {
            using ActionType = std::decay_t<decltype(typed)>;

            if constexpr (std::is_same_v<ActionType, ChatToolCallStartAction>)
            {
                addToolCall(state, typed);
            }
            else if constexpr (std::is_same_v<ActionType, ChatToolCallDeltaAction>)
            {
                updateToolCall(state,
                               typed.turnId,
                               typed.toolCallId,
                               [&typed](const ToolCallState& toolCall)
                               { return applyToolCallDelta(toolCall, typed); });
            }
            else if constexpr (std::is_same_v<ActionType, ChatToolCallReadyAction>)
            {
                updateToolCall(state,
                               typed.turnId,
                               typed.toolCallId,
                               [&typed](const ToolCallState& toolCall)
                               { return applyToolCallReady(toolCall, typed); });
                refreshStatus(state);
            }
            else if constexpr (std::is_same_v<ActionType,
                                              ChatToolCallConfirmedAction>)
            {
                updateToolCall(state,
                               typed.turnId,
                               typed.toolCallId,
                               [&typed](const ToolCallState& toolCall)
                               { return applyToolCallConfirmed(toolCall, typed); });
                refreshStatus(state);
            }
            else if constexpr (std::is_same_v<ActionType,
                                              ChatToolCallCompleteAction>)
            {
                updateToolCall(state,
                               typed.turnId,
                               typed.toolCallId,
                               [&typed](const ToolCallState& toolCall)
                               { return applyToolCallComplete(toolCall, typed); });
                refreshStatus(state);
            }
            else if constexpr (std::is_same_v<ActionType,
                                              ChatToolCallResultConfirmedAction>)
            {
                updateToolCall(
                    state,
                    typed.turnId,
                    typed.toolCallId,
                    [&typed](const ToolCallState& toolCall)
                    { return applyToolCallResultConfirmed(toolCall, typed); });
                refreshStatus(state);
            }
        },
        action.value);
}

void applyChatMetadataAction(ChatState& state, const Action& action)
{
    std::visit(
        [&state](const auto& typed)
        {
            using ActionType = std::decay_t<decltype(typed)>;

            if constexpr (std::is_same_v<ActionType, ChatIsReadChangedAction>)
                state.status =
                    setStatusFlag(state.status, SessionStatus::isRead, typed.isRead);
            else if constexpr (std::is_same_v<ActionType, ChatActivityChangedAction>)
                state.activity = typed.activity;
        },
        action.value);
}

std::uint32_t computeSessionStatusWithInputNeeded(
    std::uint32_t status,
    const Miro::Omittable<std::vector<SessionInputRequest>>& inputNeeded)
{
    if (inputNeeded && !inputNeeded->empty())
        return (status & ~SessionStatus::activityMask) | SessionStatus::inputNeeded;

    return status & ~(SessionStatus::inputNeeded & ~SessionStatus::inProgress);
}

std::string getInputRequestId(const SessionInputRequest& request)
{
    return request.as<SessionToolConfirmationRequest>().id;
}

void setInputNeeded(SessionState& state, const SessionInputNeededSetAction& action)
{
    auto list = state.inputNeeded.has_value() ? *state.inputNeeded
                                              : std::vector<SessionInputRequest> {};
    auto id = getInputRequestId(action.request);
    auto existing = std::find_if(list.begin(),
                                 list.end(),
                                 [&id](const SessionInputRequest& request)
                                 { return getInputRequestId(request) == id; });

    if (existing == list.end())
        list.push_back(action.request);
    else
        *existing = action.request;

    state.inputNeeded = std::move(list);
    state.status =
        computeSessionStatusWithInputNeeded(state.status, state.inputNeeded);
}

void removeInputNeeded(SessionState& state,
                       const SessionInputNeededRemovedAction& action)
{
    if (!state.inputNeeded)
        return;

    auto& list = *state.inputNeeded;
    auto existing =
        std::find_if(list.begin(),
                     list.end(),
                     [&action](const SessionInputRequest& request)
                     { return getInputRequestId(request) == action.id; });

    if (existing == list.end())
        return;

    list.erase(existing);

    if (list.empty())
        state.inputNeeded.reset();

    state.status =
        computeSessionStatusWithInputNeeded(state.status, state.inputNeeded);
}

void addChat(SessionState& state, const SessionChatAddedAction& action)
{
    for (auto& chat: state.chats)
    {
        if (chat.resource == action.summary.resource)
        {
            chat = action.summary;
            return;
        }
    }

    state.chats.push_back(action.summary);
}

void updateChat(SessionState& state, const SessionChatUpdatedAction& action)
{
    for (auto& chat: state.chats)
    {
        if (chat.resource != action.chat)
            continue;

        const auto& changes = action.changes;

        if (changes.title)
            chat.title = *changes.title;

        if (changes.status)
            chat.status = *changes.status;

        if (changes.activity)
            chat.activity = changes.activity;

        if (changes.modifiedAt)
            chat.modifiedAt = *changes.modifiedAt;

        if (changes.interactivity)
            chat.interactivity = changes.interactivity;
    }
}
} // namespace

std::string_view getActionType(const Action& action)
{
    return std::visit(
        [](const auto& typed)
        { return std::string_view {std::decay_t<decltype(typed)>::miroTag}; },
        action.value);
}

bool isRootAction(const Action& action)
{
    return getActionType(action).starts_with(rootPrefix);
}

bool isSessionAction(const Action& action)
{
    return getActionType(action).starts_with(sessionPrefix);
}

bool isChatAction(const Action& action)
{
    return getActionType(action).starts_with(chatPrefix);
}

ToolCallIdentity& getToolCallIdentity(ToolCallState& toolCall)
{
    return std::visit([](auto& stateOfCall) -> ToolCallIdentity&
                      { return stateOfCall; },
                      toolCall.value);
}

const ToolCallIdentity& getToolCallIdentity(const ToolCallState& toolCall)
{
    return std::visit([](const auto& stateOfCall) -> const ToolCallIdentity&
                      { return stateOfCall; },
                      toolCall.value);
}

std::string_view getToolCallStatus(const ToolCallState& toolCall)
{
    return std::visit(
        [](const auto& stateOfCall)
        { return std::string_view {std::decay_t<decltype(stateOfCall)>::miroTag}; },
        toolCall.value);
}

std::uint32_t computeChatStatus(const ChatState& state)
{
    if (hasBlockingToolCall(state))
        return computeStatusWithActivity(state, SessionStatus::inputNeeded);

    if (state.activeTurn)
        return computeStatusWithActivity(state, SessionStatus::inProgress);

    return computeStatusWithActivity(state, SessionStatus::idle);
}

ChatSummary makeChatSummary(const ChatState& state)
{
    auto summary = ChatSummary {};
    summary.resource = state.resource;
    summary.title = state.title;
    summary.status = state.status;
    summary.activity = state.activity;
    summary.modifiedAt = state.modifiedAt;
    summary.origin = state.origin;
    summary.interactivity = state.interactivity;
    summary.provider = state.provider;
    return summary;
}

void applyRootAction(RootState& state, const Action& action)
{
    if (action.holds<RootAgentsChangedAction>())
        state.agents = action.as<RootAgentsChangedAction>().agents;
    else if (action.holds<RootActiveSessionsChangedAction>())
        state.activeSessions =
            action.as<RootActiveSessionsChangedAction>().activeSessions;
}

void applySessionAction(SessionState& state, const Action& action)
{
    std::visit(
        [&state](const auto& typed)
        {
            using ActionType = std::decay_t<decltype(typed)>;

            if constexpr (std::is_same_v<ActionType, SessionReadyAction>)
            {
                state.lifecycle = SessionLifecycle::ready;
            }
            else if constexpr (std::is_same_v<ActionType,
                                              SessionCreationFailedAction>)
            {
                state.lifecycle = SessionLifecycle::failed;
                state.creationError = typed.error;
            }
            else if constexpr (std::is_same_v<ActionType, SessionChatAddedAction>)
                addChat(state, typed);
            else if constexpr (std::is_same_v<ActionType, SessionChatUpdatedAction>)
                updateChat(state, typed);
            else if constexpr (std::is_same_v<ActionType,
                                              SessionDefaultChatChangedAction>)
                state.defaultChat = typed.defaultChat;
            else if constexpr (std::is_same_v<ActionType, SessionTitleChangedAction>)
                state.title = typed.title;
            else if constexpr (std::is_same_v<ActionType,
                                              SessionIsReadChangedAction>)
                state.status =
                    setStatusFlag(state.status, SessionStatus::isRead, typed.isRead);
            else if constexpr (std::is_same_v<ActionType,
                                              SessionActivityChangedAction>)
                state.activity = typed.activity;
            else if constexpr (std::is_same_v<ActionType,
                                              SessionInputNeededSetAction>)
                setInputNeeded(state, typed);
            else if constexpr (std::is_same_v<ActionType,
                                              SessionInputNeededRemovedAction>)
                removeInputNeeded(state, typed);
        },
        action.value);
}

void applyChatAction(ChatState& state, const Action& action)
{
    applyChatTurnAction(state, action);
    applyChatToolCallAction(state, action);
    applyChatMetadataAction(state, action);
}
} // namespace ahp
