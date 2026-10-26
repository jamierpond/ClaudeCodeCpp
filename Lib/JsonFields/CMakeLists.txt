add_library(JsonFields STATIC JsonFields.cpp)

target_include_directories(JsonFields PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(JsonFields PUBLIC Miro)
set_strict_warnings_level(JsonFields)
