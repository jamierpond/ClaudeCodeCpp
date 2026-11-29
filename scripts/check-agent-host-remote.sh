#!/usr/bin/env bash
# Copies this working tree to a Linux machine over ssh,
# builds everything there, runs the unit tests and, with "conformance", the
# Microsoft-client conformance run (two haiku turns; needs claude logged in there).
#
#   scripts/check-agent-host-remote.sh <user@host> [conformance]
#
# The build runs in CowTerm's nix dev shell on that machine, which provides
# libcurl for eacp-network. Nothing outside ~/tmp/ahp-host-check is touched.
set -euo pipefail

machine="$1"
mode="${2:-tests}"
repository="$(cd "$(dirname "$0")/.." && pwd)"
remote_directory="tmp/ahp-host-check"

ssh "$machine" "mkdir -p $remote_directory"
rsync -a --delete --exclude build --exclude node_modules --exclude .git \
    "$repository/" "$machine:$remote_directory/ClaudeCodeCpp/"

remote_steps="cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build && ctest --test-dir build --output-on-failure"

if [ "$mode" = "conformance" ]; then
    remote_steps="$remote_steps && scripts/run-ahp-conformance.sh build"
fi

ssh "$machine" "export PATH=\$HOME/.local/bin:\$HOME/.nix-profile/bin:/nix/var/nix/profiles/default/bin:\$PATH; \
    cd $remote_directory/ClaudeCodeCpp && nix develop \$HOME/projects/CowTerm --command bash -c '$remote_steps'"
