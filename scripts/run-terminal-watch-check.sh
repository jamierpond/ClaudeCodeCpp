#!/usr/bin/env bash
# Builds claude-agent-host and checks that it watches a terminal claude
# (started in a private tmux session) read-only, with Microsoft's TypeScript
# AHP client. Needs tmux, node 22 and npm; costs one haiku turn.
set -euo pipefail

repository="$(cd "$(dirname "$0")/.." && pwd)"
build_directory="${1:-$repository/build}"
conformance="$repository/scripts/ahp-conformance"

cmake --build "$build_directory" --target ClaudeAgentHost
npm ci --prefix "$conformance" --no-audit --no-fund --silent
node "$conformance/watch-terminal.mjs" \
    "$build_directory/Apps/ClaudeAgentHost/claude-agent-host" \
    "$build_directory/LiveScratch/ahp-watch-terminal"
