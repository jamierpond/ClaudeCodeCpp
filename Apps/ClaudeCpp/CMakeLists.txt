add_executable(ClaudeCpp Main.cpp)

set_target_properties(ClaudeCpp PROPERTIES OUTPUT_NAME claude-cpp)

# eacp's loop is NSApplication's. An unbundled binary takes its Info.plist
# from this section; LSBackgroundOnly keeps a terminal app out of the Dock.
if (APPLE)
    target_link_options(ClaudeCpp PRIVATE
            "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_SOURCE_DIR}/Info.plist")
endif ()

target_link_libraries(ClaudeCpp PRIVATE ClaudeCLI ExecutableLookup)
set_strict_warnings_level(ClaudeCpp)
