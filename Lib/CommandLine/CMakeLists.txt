add_library(CommandLine STATIC CommandLine.cpp)

target_include_directories(CommandLine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(CommandLine PUBLIC Miro)
set_strict_warnings_level(CommandLine)
