# One test binary for the library; the live one runs the real claude.
add_executable(ClaudeCLITests
        ClaudeExecutableTests.cpp
        CommandsTests.cpp
        LineSplitterTests.cpp
        MessagesTests.cpp
        PrintOutputTests.cpp
        PtyTests.cpp
        SessionsTests.cpp)
target_link_libraries(ClaudeCLITests PRIVATE NanoTest NanoTestMain ClaudeCLI)
target_compile_definitions(ClaudeCLITests PRIVATE
        CLAUDECLI_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Golden")
set_strict_warnings_level(ClaudeCLITests)
nano_discover_tests(ClaudeCLITests)

if (CLAUDECLI_LIVE_TESTS)
    add_executable(ClaudeCLILiveTests LiveTests.cpp)
    target_link_libraries(ClaudeCLILiveTests PRIVATE NanoTest NanoTestMain ClaudeCLI)
    set_strict_warnings_level(ClaudeCLILiveTests)
endif ()
