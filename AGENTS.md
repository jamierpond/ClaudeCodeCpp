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

`Lib/` holds small generic libraries that know nothing about claude, each
with its own tests, and `ClaudeCLI` and `ClaudeAgentHost`, the only ones
that do (DiffView's layout):

| Library | What it is |
| --- | --- |
| `TextLines` | `LineSplitter`: pipe reads into whole lines; `terminateLine` |
| `JavaScriptText` | text as JavaScript makes it: Number#toString, toString(base), UTF-16 units, the `(h << 5) - h` string hash, removing one member from compact JSON |
| `JsonFields` | loose reads of Miro values (missing or mistyped is empty) |
| `ExecutableLookup` | splitting PATH, finding executables by name |
| `CommandLine` | a commander.js-compatible parser: one flat options struct per command, passthrough of unknown options, exact round trip |
| `Pty` | the pseudo-terminal host (`runAttached`, `PtySession`) and `runInForeground` |
| `ClaudeCLI` | claude's commands, stream-json protocol, headless sessions, background sessions, transcripts, and `runClaudeCommandLine` |
| `AgentHostProtocol` | Microsoft's Agent Host Protocol 1.1.0: reflected wire types, JSON-RPC framing, reducers checked against the official fixtures, `AgentHost` (connections, channels, subscriptions, the action log and reconnect replay), `AgentHostClient` and its `ClientStateMirror`, line transports (stdio, a child process such as ssh) and, in `AgentHostWebSocket`, the WebSocket server |
| `ClaudeAgentHost` | claude behind an `AgentHost`: `ClaudeTurnTranslator` (stream-json to chat actions), `TranscriptFollower` (transcripts to chat actions, for history and for watching terminal sessions), `SessionCatalogue` (every transcript and the running-process registry) and `ClaudeBackend` |

`claude-agent-host` (`Apps/ClaudeAgentHost`) is its own app rather than a
`claude-cpp` subcommand, because `claude-cpp` must take exactly the command
line `claude` takes. Its `Main.cpp` reads the environment and picks the
transport (`--stdio` or `--port`). The backend drives sessions it starts
through `HeadlessSession` and only watches sessions whose claude runs
elsewhere (§15 of the protocol doc says why). `just conformance` and `just
watch-check` (`scripts/ahp-conformance`) check it with Microsoft's
TypeScript client, the spec/v1.1.0 JSON schemas and the reference reducers;
`Tests/Golden/AgentHostProtocol` holds the official reducer fixtures and
version cases it is tested against.

`claude-cpp`'s `Main.cpp` reads the environment (`eacp::getEnv`, one variable
at a time), resolves the real `claude`, decides which of our variables claude
must not see (the nesting markers), and hands argv to `runClaudeCommandLine`
(`Passthrough`). That parses it into a typed command (`Commands.h`, generated
from `Tools/CommandSpecs.py`) and picks one channel: claude's own TUI on a
pseudo-terminal, `-p` through a stream-json `HeadlessSession` with claude's
stdout rebuilt from it (`PrintOutput`), or claude on our own stdio for
everything else, the background family included. argv reaches claude exactly
as typed.

The attached path is a plain `poll` loop on the main thread, not eacp's loop:
it only moves bytes between three descriptors and must add no latency, and
signals arrive on a self-pipe in the same loop. In the pseudo-terminal a
supervisor process leads the session and runs claude in its own process
group, as a shell would, so Ctrl-Z can stop it. The headless path runs under
`eacp::Apps::run`: eacp's `Process` delivers output on reader threads and
`HeadlessSession` hands every callback to the main thread.

Children are started with `eacp::Processes::Process`, using two options this
repo added to eacp (`removedEnvironment`, `inheritErrorOutput`) and
`makeChildEnvironment` for the pseudo-terminal's own `execve`. They are on eacp's
`jp/develop` branch until the eacp pull request that adds them (#279) merges,
so `CMakeLists.txt` pins a commit of it (`just eacp_source=<path> …` builds
against a local checkout instead).

When claude gains a flag or a subcommand, add it to `Tools/CommandSpecs.py`
and run `just generate`; until then it still works, as passthrough.

### What eacp provides, and what is kept beside it

- `Lib/CommandLine` stays although eacp has `App/Args.h`: claude's command
  line must be read by commander.js's exact rules, unknown options kept in
  place, and rendered back byte for byte; Args rejects unknown options and
  answers `--help` itself. claude-cpp's own `--claude-cpp-trace` is parsed
  with Args, after it is taken out of claude's arguments.
- `Lib/Pty` stays: eacp's `Process` has pipes only.
- The trace is written with `Files::appendFile`, not `LOG`: `LOG` writes to
  stdout, which is claude's output.
- `-p` output is written with `fwrite`, not `Console::print`: `print` adds a
  newline and claude's text-mode errors end without one.
- `ExecutableLookup` uses `access(2)` and `std::filesystem::equivalent`: eacp's
  `Files` has no executable-bit query and `FilePath` compares text, not files.
- `Pty-Posix.cpp`, the PtyTests and the eacp-level pieces use raw descriptors,
  `poll` and signals: that is what a pseudo-terminal is.
- `AgentHostProtocol` formats ISO 8601 timestamps itself and
  `SessionCatalogue` reads a file's wall-clock modification time with
  `std::filesystem`: this eacp has no ISO 8601 formatting (pending in #177),
  and `File::modificationTime` is not a wall-clock time. `claude-agent-host`
  reads the current directory with `std::filesystem::current_path` because
  this eacp has no `FilePath::currentDirectory`.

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
