#pragma once

#include "ProtocolTypes.h"

#include <string_view>

namespace ahp
{
// Pure reducers with the reference reducers' semantics (types/channels-*/
// reducer.ts) for the actions Action models. An action for another channel
// type, or one whose target is missing, leaves the state as it was.

std::string_view getActionType(const Action& action);

bool isRootAction(const Action& action);
bool isSessionAction(const Action& action);
bool isChatAction(const Action& action);

void applyRootAction(RootState& state, const Action& action);
void applySessionAction(SessionState& state, const Action& action);
void applyChatAction(ChatState& state, const Action& action);

ToolCallIdentity& getToolCallIdentity(ToolCallState& toolCall);
const ToolCallIdentity& getToolCallIdentity(const ToolCallState& toolCall);
std::string_view getToolCallStatus(const ToolCallState& toolCall);

// The activity bits a chat's state implies, with its flags kept.
std::uint32_t computeChatStatus(const ChatState& state);

ChatSummary makeChatSummary(const ChatState& state);
} // namespace ahp
