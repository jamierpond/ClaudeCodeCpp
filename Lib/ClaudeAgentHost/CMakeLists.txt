# Claude Code behind an AHP host: the stream-json and transcript translators,
# the catalogue of every session on the machine, and the backend.
add_library(ClaudeAgentHostLibrary STATIC
        ClaudeBackend.cpp
        ClaudeTurnTranslator.cpp
        FileUris.cpp
        SessionCatalogue.cpp
        TranscriptFollower.cpp)

if (WIN32)
    target_sources(ClaudeAgentHostLibrary PRIVATE ProcessLiveness-Windows.cpp)
else ()
    target_sources(ClaudeAgentHostLibrary PRIVATE ProcessLiveness-Posix.cpp)
endif ()

target_include_directories(ClaudeAgentHostLibrary PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ClaudeAgentHostLibrary
        PUBLIC AgentHostProtocol ClaudeCLI
        PRIVATE JsonFields)
set_strict_warnings_level(ClaudeAgentHostLibrary)
