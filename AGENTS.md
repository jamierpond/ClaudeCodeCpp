# ClaudeCodeCpp

`Lib/ClaudeCLI` wraps the Claude Code CLI (`claude`, built against 2.1.310)
for C++; `Apps/ClaudeCpp` builds `claude-cpp`, which uses it to run exactly
like `claude`. `docs/claude-cli-protocol.md` is the wire format, on-disk
layout and TTY behaviour everything here is built against; where it and the
live CLI disagree, the live CLI wins.

Build and test with `just build`, `just test` (no network, no claude) and
`just live-test` (runs the real claude with `--model haiku`, costs cents).
`just install` puts a Release build in `~/.local/bin/claude-cpp`. Never
commit or merge; Jamie does.

## Architecture

`claude-cpp` reads the environment, resolves the real `claude` binary
(`ClaudeExecutable`), removes the variables that make claude think it is
nested in another session, parses argv into a typed command
(`Commands.h`, generated from `Tools/CommandSpecs.py`; unknown options are
kept in place as passthrough) and hands it to `runClaudeCommandLine`
(`Passthrough`), which picks one channel: claude's own TUI through the
pseudo-terminal host (`Pty`), `-p` through a stream-json `HeadlessSession`
with claude's stdout rebuilt from it (`PrintOutput`), or claude on our own
stdio for everything else, the background family included (`Background` is
library API that captures and parses). argv
always reaches claude exactly as typed. The attached path is a plain `poll`
loop on the main thread, not eacp's loop: it only moves bytes between three
file descriptors and must add no latency, and signals arrive on a self-pipe
in the same loop. The headless path runs under `eacp::Apps::run`, because
eacp's `Process` delivers output on reader threads and `HeadlessSession`
hands every callback to the main thread. eacp's `Process` can add
environment variables but not remove them, so children are started
through `/usr/bin/env -u NAME …` (`ChildProcess`); the environment itself is
read only in `Main.cpp` and passed down in `ClaudeLaunch`. In the
pseudo-terminal, a supervisor process leads the session and runs claude in
its own process group, as a shell would, so Ctrl-Z can stop it.

When claude gains a flag or a subcommand, add it to `Tools/CommandSpecs.py`
and run `just generate`; until then it still works, as passthrough.

## Code style

- eacp's style: Allman braces, 85 columns, 4 spaces, `auto` for variables,
  explicit return types on functions, RAII, `std::function` members with
  no-op defaults, clang-format on everything.
- No comments by default; names, types and structure carry the meaning. A
  one-line comment only for a non-obvious why, a workaround and its cause,
  or an invariant the types don't show. Never restate a name or narrate the
  next lines.
- Naming: long, verbose, English, JUCE-style. Functions are verbs
  (`resolveClaudeExecutable`, `buildHeadlessArguments`); predicates read as
  questions (`isInteractiveCommand`, `hasStarted`). No terse names. Casts go
  in named temporaries, never nested inline.
- No magic numbers: every literal that tunes behaviour is a named
  `constexpr auto`, including in tests.
- Maths and parsing blocks get a named function in the layer they belong to.
- Don't reuse a type for a job it wasn't made for; make the small flat
  struct the call site needs.
- Parse the environment only at the app's edge; library code takes values as
  parameters; never `setenv` to steer code.
- No nested or multi-line ternaries: a named function or an immediately
  invoked lambda with plain ifs. No nullable raw pointers: `std::optional`
  or a reference. Braces on any loop/if whose body or condition spans lines;
  an if body never sits on the if's line.
- Never cast an enum to an index; look it up in a small table.
- A header exposes only what callers use.
- No caching by equality-comparing inputs; no defaulted `operator==` unless
  something needs it.
- File IO through eacp's `Files`, not hand-rolled streams, except where a
  raw fd is the point (the PTY).
- Never commit. Never merge. Never post synthetic input on Jamie's Mac
  outside your own tmux sessions. Never touch keychains.
