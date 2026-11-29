add_executable(ClaudeAgentHost Main.cpp)

set_target_properties(ClaudeAgentHost PROPERTIES OUTPUT_NAME claude-agent-host)

# eacp's loop is NSApplication's; LSBackgroundOnly keeps it out of the Dock.
if (APPLE)
    target_link_options(ClaudeAgentHost PRIVATE
            "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_SOURCE_DIR}/Info.plist")
endif ()

target_link_libraries(ClaudeAgentHost PRIVATE ClaudeAgentHostLibrary AgentHostWebSocket ExecutableLookup)
set_strict_warnings_level(ClaudeAgentHost)
