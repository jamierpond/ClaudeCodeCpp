#!/usr/bin/env bash
# Builds claude-agent-host and the desktop client, then checks the client in
# its own Electron window driven by Playwright (one haiku turn, costs cents).
set -euo pipefail

repository="$(cd "$(dirname "$0")/.." && pwd)"
build_directory="${1:-$repository/build}"
client="$repository/scripts/ahp-desktop-client"

cmake --build "$build_directory" --target ClaudeAgentHost
npm ci --prefix "$client" --no-audit --no-fund --silent
"$client/node_modules/.bin/esbuild" "$client/renderer.js" --bundle --format=iife \
    --platform=browser --log-level=warning --outfile="$client/dist/renderer.js"
node "$client/check-desktop-client.mjs" \
    "$build_directory/Apps/ClaudeAgentHost/claude-agent-host" \
    "$build_directory/LiveScratch/ahp-desktop-client" \
    "$build_directory/ahp-desktop-client.png"
