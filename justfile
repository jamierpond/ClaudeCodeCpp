# ClaudeCodeCpp: build / test / run / install.
# Requires: just, cmake, ninja (+ a C++20 toolchain). See README.md.
#
#   just build                 configure + build claude-cpp
#   just test                  build + run the unit tests (no network, no claude)
#   just live-test             the tests that run the real claude (costs cents)
#   just conformance           drive claude-agent-host with Microsoft's AHP client (costs cents)
#   just watch-check           watch a terminal claude (private tmux) through the host (costs cents)
#   just agent-host [args]     build, then run claude-agent-host with args
#   just agent-host-client     open the desktop client window on a fresh host
#   just agent-host-client-check  check the desktop client headless (costs cents)
#   just check-remote <ssh>    build and test on a Linux machine (add conformance for the live run)
#   just run [args]            build, then run claude-cpp with args
#   just install               Release builds into ~/.local/bin (claude-cpp, claude-agent-host)
#   just generate              regenerate the command tables and argv goldens
#   just build_type=Debug build

build_dir  := "build"
build_type := "Release"

# Build against a local eacp checkout instead of the commit CMakeLists.txt
# pins: just eacp_source=/path build
eacp_source := ""
eacp_source_option := if eacp_source == "" { "-UCPM_eacp_SOURCE" } else { "-DCPM_eacp_SOURCE=" + eacp_source }

# Show the recipe list by default.
default:
    @just --list

# Configure the CMake build tree (idempotent; first run fetches deps via CPM).
configure:
    cmake -S . -B {{build_dir}} -G Ninja -DCMAKE_BUILD_TYPE={{build_type}} {{eacp_source_option}}

# Build the apps.
build: configure
    cmake --build {{build_dir}} --target ClaudeCpp ClaudeAgentHost

# Build everything (app + tests, all under -Werror), run the tests.
test: configure
    cmake --build {{build_dir}}
    ctest --test-dir {{build_dir}} --output-on-failure

# Run the real claude with --model haiku through the library.
live-test:
    cmake -S . -B {{build_dir}} -G Ninja -DCMAKE_BUILD_TYPE={{build_type}} {{eacp_source_option}} -DCLAUDECLI_LIVE_TESTS=ON
    cmake --build {{build_dir}} --target ClaudeCLILiveTests
    "{{build_dir}}/Tests/ClaudeCLILiveTests"

# Drive claude-agent-host through two real haiku turns with Microsoft's TypeScript AHP client.
conformance: configure
    scripts/run-ahp-conformance.sh "{{build_dir}}"

# Watch a terminal claude, started in a private tmux session, through claude-agent-host.
watch-check: configure
    scripts/run-terminal-watch-check.sh "{{build_dir}}"

# Build and test on a Linux machine over ssh, e.g. `just check-remote jamiepond@macprorack conformance`.
check-remote machine mode="tests":
    scripts/check-agent-host-remote.sh "{{machine}}" "{{mode}}"

# Open the desktop AHP client (Electron, on Microsoft's TypeScript client) on a host it starts.
agent-host-client *host_args: configure
    BUILD_DIRECTORY="{{build_dir}}" scripts/run-agent-host-client.sh {{host_args}}

# Check the desktop client in its own window with Playwright: real list, one haiku turn, screenshot.
agent-host-client-check: configure
    scripts/check-agent-host-client.sh "{{build_dir}}"

# Build, then run the Agent Host Protocol host, e.g. `just agent-host --port 8123`.
agent-host *args: build
    "{{build_dir}}/Apps/ClaudeAgentHost/claude-agent-host" {{args}}

# Build, then run it with the given arguments.
run *args: build
    "{{build_dir}}/Apps/ClaudeCpp/claude-cpp" {{args}}

# Release builds of claude-cpp and claude-agent-host into ~/.local/bin.
install: build
    mkdir -p "$HOME/.local/bin"
    # Copy beside, then rename over: overwriting a running binary in place
    # gets it killed by macOS's code-signing check.
    cp "{{build_dir}}/Apps/ClaudeCpp/claude-cpp" "$HOME/.local/bin/.claude-cpp.new"
    mv -f "$HOME/.local/bin/.claude-cpp.new" "$HOME/.local/bin/claude-cpp"
    cp "{{build_dir}}/Apps/ClaudeAgentHost/claude-agent-host" "$HOME/.local/bin/.claude-agent-host.new"
    mv -f "$HOME/.local/bin/.claude-agent-host.new" "$HOME/.local/bin/claude-agent-host"
    @echo "Installed ~/.local/bin/claude-cpp and ~/.local/bin/claude-agent-host"

# Regenerate Commands.h, CommandTables.cpp and the argv goldens from Tools/CommandSpecs.py.
generate:
    python3 Tools/GenerateCommands.py
    python3 Tools/GenerateArgvGoldens.py
    clang-format -i Lib/ClaudeCLI/Commands.h Lib/ClaudeCLI/CommandTables.cpp Lib/ClaudeCLI/CommandSpecGetters.h

# Remove the build tree.
clean:
    rm -rf {{build_dir}}
