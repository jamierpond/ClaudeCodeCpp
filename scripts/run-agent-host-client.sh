#!/usr/bin/env bash
# Builds claude-agent-host and opens the desktop client on it. The window
# starts the host on a free 127.0.0.1 port; closing the window or Ctrl-C stops it.
# Extra arguments go to the host (for example --model haiku).
set -euo pipefail

repository="$(cd "$(dirname "$0")/.." && pwd)"
build_directory="${BUILD_DIRECTORY:-$repository/build}"
client="$repository/scripts/ahp-desktop-client"

cmake --build "$build_directory" --target ClaudeAgentHost
npm ci --prefix "$client" --no-audit --no-fund --silent
"$client/node_modules/.bin/esbuild" "$client/renderer.js" --bundle --format=iife \
    --platform=browser --log-level=warning --outfile="$client/dist/renderer.js"
exec "$client/node_modules/.bin/electron" "$client/main.cjs" \
    "$build_directory/Apps/ClaudeAgentHost/claude-agent-host" "$@"
