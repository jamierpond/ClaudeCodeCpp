add_library(JavaScriptText STATIC JavaScriptText.cpp)

target_include_directories(JavaScriptText PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(JavaScriptText PRIVATE eacp-core)
set_strict_warnings_level(JavaScriptText)
