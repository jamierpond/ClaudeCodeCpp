# ClaudeCodeCpp: build / test / run / install.
# Requires: just, cmake, ninja (+ a C++20 toolchain). See README.md.
#
#   just build                 configure + build claude-cpp
#   just test                  build + run the unit tests (no network, no claude)
#   just live-test             the tests that run the real claude (costs cents)
#   just run [args]            build, then run claude-cpp with args
#   just install               Release build into ~/.local/bin/claude-cpp
#   just generate              regenerate the command tables and argv goldens
#   just build_type=Debug build

build_dir  := "build"
build_type := "Release"

# eacp with the Process options this repo needs (removedEnvironment,
# inheritErrorOutput), until that branch is merged and the pin in
# CMakeLists.txt moves to it. Override: just eacp_source=/path build
eacp_source := env_var("HOME") + "/projects/eacp-process-child-environment"

# Show the recipe list by default.
default:
    @just --list

# Configure the CMake build tree (idempotent; first run fetches deps via CPM).
configure:
    cmake -S . -B {{build_dir}} -G Ninja -DCMAKE_BUILD_TYPE={{build_type}} -DCPM_eacp_SOURCE={{eacp_source}}

# Build the app.
build: configure
    cmake --build {{build_dir}} --target ClaudeCpp

# Build everything (app + tests, all under -Werror), run the tests.
test: configure
    cmake --build {{build_dir}}
    ctest --test-dir {{build_dir}} --output-on-failure

# Run the real claude with --model haiku through the library.
live-test:
    cmake -S . -B {{build_dir}} -G Ninja -DCMAKE_BUILD_TYPE={{build_type}} -DCPM_eacp_SOURCE={{eacp_source}} -DCLAUDECLI_LIVE_TESTS=ON
    cmake --build {{build_dir}} --target ClaudeCLILiveTests
    "{{build_dir}}/Tests/ClaudeCLILiveTests"

# Build, then run it with the given arguments.
run *args: build
    "{{build_dir}}/Apps/ClaudeCpp/claude-cpp" {{args}}

# Release build into ~/.local/bin/claude-cpp.
install: build
    mkdir -p "$HOME/.local/bin"
    # Copy beside, then rename over: overwriting a running binary in place
    # gets it killed by macOS's code-signing check.
    cp "{{build_dir}}/Apps/ClaudeCpp/claude-cpp" "$HOME/.local/bin/.claude-cpp.new"
    mv -f "$HOME/.local/bin/.claude-cpp.new" "$HOME/.local/bin/claude-cpp"
    @echo "Installed ~/.local/bin/claude-cpp"

# Regenerate Commands.h, CommandTables.cpp and the argv goldens from Tools/CommandSpecs.py.
generate:
    python3 Tools/GenerateCommands.py
    python3 Tools/GenerateArgvGoldens.py
    clang-format -i Lib/ClaudeCLI/Commands.h Lib/ClaudeCLI/CommandTables.cpp Lib/ClaudeCLI/CommandSpecGetters.h

# Remove the build tree.
clean:
    rm -rf {{build_dir}}
