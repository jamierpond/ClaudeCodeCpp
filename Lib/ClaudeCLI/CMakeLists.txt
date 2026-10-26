add_library(ClaudeCLI STATIC
        Background.cpp
        Choices.cpp
        ClaudeExecutable.cpp
        ClaudeLaunch.cpp
        CommandTables.cpp
        Commands.cpp
        Headless.cpp
        Messages.cpp
        Passthrough.cpp
        PrintOutput.cpp
        Requests.cpp
        Sessions.cpp)

target_include_directories(ClaudeCLI PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ClaudeCLI
        PUBLIC eacp-core Miro CommandLine Pty
        PRIVATE TextLines JavaScriptText JsonFields ExecutableLookup)
set_strict_warnings_level(ClaudeCLI)
