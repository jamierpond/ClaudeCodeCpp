# In dependency order. The generic libraries know nothing about claude;
# ClaudeCLI is the only one that does.
add_subdirectory(TextLines)
add_subdirectory(JavaScriptText)
add_subdirectory(JsonFields)
add_subdirectory(ExecutableLookup)
add_subdirectory(CommandLine)
add_subdirectory(Pty)
add_subdirectory(ClaudeCLI)
