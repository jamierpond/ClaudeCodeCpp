add_library(ClaudeCLI STATIC
        Background.cpp
        ChildProcess.cpp
        Choices.cpp
        ClaudeExecutable.cpp
        CommandTables.cpp
        Commands.cpp
        Environment.cpp
        Headless.cpp
        LineSplitter.cpp
        Messages.cpp
        Passthrough.cpp
        PrintOutput.cpp
        Requests.cpp
        Sessions.cpp)

# eacp's Process has pipes only; the pseudo-terminal host is ours.
if (WIN32)
    target_sources(ClaudeCLI PRIVATE Pty-Windows.cpp)
else ()
    target_sources(ClaudeCLI PRIVATE Pty-Posix.cpp)
endif ()

if (UNIX AND NOT APPLE)
    target_link_libraries(ClaudeCLI PRIVATE util)
endif ()

target_include_directories(ClaudeCLI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ClaudeCLI PUBLIC eacp-core Miro)
set_strict_warnings_level(ClaudeCLI)
