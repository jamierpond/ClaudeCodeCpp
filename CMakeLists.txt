cmake_minimum_required(VERSION 3.31)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(ClaudeCodeCpp VERSION 0.1.0 LANGUAGES C CXX)

if (APPLE)
    enable_language(OBJCXX)
endif ()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(CLAUDECLI_LIVE_TESTS "Build ClaudeCLILiveTests, which run the real claude" OFF)

include(cmake/CPM.cmake)

# eacp pulls Miro at main; declaring it first pins the copy both of us use.
CPMAddPackage(
        NAME Miro
        GITHUB_REPOSITORY eyalamirmusic/Miro
        GIT_TAG 996af8bcfe68d8c707960663c1447197ff5dd5b9
        SYSTEM YES)

# eacp is pinned to a commit of jp/develop (tag jp/develop/2026-11-27.1) for
# Process's removedEnvironment and inheritErrorOutput, which are only there
# until eacp #279 merges. Only eacp's Core is used, so its graphics stack stays
# unbuilt. Work against a local eacp checkout with:
#   cmake -B build -DCPM_eacp_SOURCE=$HOME/projects/eacp
CPMAddPackage(
        NAME eacp
        GITHUB_REPOSITORY eyalamirmusic/eacp
        GIT_TAG 56c9df0f05937a1738a4bf18d96cfea9b4bab106
        SYSTEM YES
        OPTIONS
            "EACP_BUILD_GRAPHICS OFF"
            "EACP_ENABLE_EXAMPLES OFF"
            "EACP_ENABLE_TESTS OFF")

list(APPEND CMAKE_MODULE_PATH "${eacp_SOURCE_DIR}/CMake")
include(cmake/StrictWarnings.cmake)

add_subdirectory(Lib)
add_subdirectory(Apps)

if (NOT TARGET NanoTest)
    CPMAddPackage(
            NAME NanoTest
            GITHUB_REPOSITORY eyalamirmusic/NanoTest
            GIT_TAG main
            SYSTEM YES)
endif ()

enable_testing()
add_subdirectory(Tests)
