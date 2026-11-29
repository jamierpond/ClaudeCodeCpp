#!/usr/bin/env bash
# Builds claude-agent-host and drives it with Microsoft's TypeScript AHP client
# through two real --model haiku turns (costs cents). Needs node 22 and npm.
set -euo pipefail

repository="$(cd "$(dirname "$0")/.." && pwd)"
build_directory="${1:-$repository/build}"
conformance="$repository/scripts/ahp-conformance"

cmake --build "$build_directory" --target ClaudeAgentHost
npm ci --prefix "$conformance" --no-audit --no-fund --silent
node "$conformance/conformance.mjs" \
    "$build_directory/Apps/ClaudeAgentHost/claude-agent-host" \
    "$build_directory/LiveScratch/ahp-conformance"
