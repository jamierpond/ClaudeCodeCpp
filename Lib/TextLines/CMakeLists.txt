add_library(TextLines STATIC LineSplitter.cpp)

target_include_directories(TextLines PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_strict_warnings_level(TextLines)
