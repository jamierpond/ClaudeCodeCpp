#pragma once

#include <eacp/Core/Process/Process.h>

namespace pty
{
// Runs a child on our own terminal and process group, as a shell runs a
// command: while it runs we ignore SIGINT and SIGQUIT, as system() does, so
// a Ctrl-C reaches only the child and its exit code decides ours. Blocks
// until it exits; 127 when it could not start.
int runInForeground(eacp::Processes::ProcessOptions options);
} // namespace pty
