# One test binary per library under Lib/.
add_executable(TextLinesTests LineSplitterTests.cpp)
target_link_libraries(TextLinesTests PRIVATE NanoTest NanoTestMain TextLines)
set_strict_warnings_level(TextLinesTests)
nano_discover_tests(TextLinesTests)

add_executable(JavaScriptTextTests JavaScriptTextTests.cpp)
target_link_libraries(JavaScriptTextTests PRIVATE NanoTest NanoTestMain JavaScriptText)
set_strict_warnings_level(JavaScriptTextTests)
nano_discover_tests(JavaScriptTextTests)

add_executable(CommandLineTests CommandLineTests.cpp)
target_link_libraries(CommandLineTests PRIVATE NanoTest NanoTestMain CommandLine)
set_strict_warnings_level(CommandLineTests)
nano_discover_tests(CommandLineTests)

add_executable(JsonFieldsTests JsonFieldsTests.cpp)
target_link_libraries(JsonFieldsTests PRIVATE NanoTest NanoTestMain JsonFields)
set_strict_warnings_level(JsonFieldsTests)
nano_discover_tests(JsonFieldsTests)

add_executable(ExecutableLookupTests ExecutableLookupTests.cpp)
target_link_libraries(ExecutableLookupTests
        PRIVATE NanoTest NanoTestMain ExecutableLookup eacp-core)
set_strict_warnings_level(ExecutableLookupTests)
nano_discover_tests(ExecutableLookupTests)

add_executable(PtyTests PtyTests.cpp ForegroundProcessTests.cpp)
target_link_libraries(PtyTests PRIVATE NanoTest NanoTestMain Pty)
set_strict_warnings_level(PtyTests)
nano_discover_tests(PtyTests)

add_executable(ClaudeCLITests
        BackgroundTests.cpp
        ClaudeExecutableTests.cpp
        CommandsTests.cpp
        MessagesTests.cpp
        PrintOutputTests.cpp
        SessionsTests.cpp)
target_link_libraries(ClaudeCLITests PRIVATE NanoTest NanoTestMain ClaudeCLI)
target_compile_definitions(ClaudeCLITests PRIVATE
        CLAUDECLI_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Golden")
set_strict_warnings_level(ClaudeCLITests)
nano_discover_tests(ClaudeCLITests)

# Runs the real claude; not part of `just test`.
if (CLAUDECLI_LIVE_TESTS)
    add_executable(ClaudeCLILiveTests LiveTests.cpp)
    target_link_libraries(ClaudeCLILiveTests
            PRIVATE NanoTest NanoTestMain ClaudeCLI ExecutableLookup)
    set_strict_warnings_level(ClaudeCLILiveTests)
endif ()

add_executable(AgentHostProtocolTests AgentHostProtocolTests.cpp AgentHostTests.cpp)
target_link_libraries(AgentHostProtocolTests PRIVATE NanoTest NanoTestMain AgentHostProtocol)
target_compile_definitions(AgentHostProtocolTests PRIVATE
        CLAUDECLI_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Golden")
set_strict_warnings_level(AgentHostProtocolTests)
nano_discover_tests(AgentHostProtocolTests)

add_executable(ClaudeAgentHostTests ClaudeAgentHostTests.cpp)
target_link_libraries(ClaudeAgentHostTests PRIVATE NanoTest NanoTestMain ClaudeAgentHostLibrary)
target_compile_definitions(ClaudeAgentHostTests PRIVATE
        CLAUDECLI_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Golden")
set_strict_warnings_level(ClaudeAgentHostTests)
nano_discover_tests(ClaudeAgentHostTests)
