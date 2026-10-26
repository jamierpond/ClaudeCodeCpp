# A pseudo-terminal host and a foreground child runner. Knows nothing about
# what it runs.
add_library(Pty STATIC)

# eacp's Process has pipes only; the pseudo-terminal is ours.
if (WIN32)
    target_sources(Pty PRIVATE ForegroundProcess-Windows.cpp Pty-Windows.cpp)
else ()
    target_sources(Pty PRIVATE ForegroundProcess-Posix.cpp Pty-Posix.cpp)
endif ()

if (UNIX AND NOT APPLE)
    target_link_libraries(Pty PRIVATE util)
endif ()

target_include_directories(Pty PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(Pty PUBLIC eacp-core)
set_strict_warnings_level(Pty)
