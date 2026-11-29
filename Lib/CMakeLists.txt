# In dependency order. The generic libraries know nothing about claude;
# ClaudeCLI and ClaudeAgentHost are the only ones that do.
add_subdirectory(TextLines)
add_subdirectory(JavaScriptText)
add_subdirectory(JsonFields)
add_subdirectory(ExecutableLookup)
add_subdirectory(CommandLine)
add_subdirectory(Pty)
add_subdirectory(AgentHostProtocol)
add_subdirectory(ClaudeCLI)
add_subdirectory(ClaudeAgentHost)
