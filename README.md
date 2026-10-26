# ClaudeCodeCpp

A C++20 library over the Claude Code CLI, and `claude-cpp`, a drop-in
`claude` built on it.

- **`Lib/ClaudeCLI`** (`claudecli`): the whole CLI surface as typed C++.
  Interactive sessions through a pseudo-terminal, headless `claude -p`
  sessions speaking stream-json with the control protocol, background
  sessions, saved transcripts, and every command and option `claude --help`
  lists, as structs that build and parse argv.
- **`claude-cpp`**: takes exactly what `claude` takes and behaves the same:
  claude's own TUI (proxied byte for byte, not imitated), the same output,
  exit codes, resize, Ctrl-C and Ctrl-Z.

The protocol it implements is written down in
[`docs/claude-cli-protocol.md`](docs/claude-cli-protocol.md).

## Build

Needs `just`, `cmake`, `ninja` and a C++20 compiler. Dependencies (eacp,
Miro, NanoTest) come through CPM on the first configure.

For now eacp comes from a local worktree of the branch
`jp/process-child-environment`, which adds the `Process` options this repo
needs:

```sh
git -C ~/projects/eacp worktree add -b jp/process-child-environment \
    ~/projects/eacp-process-child-environment upstream/develop
just eacp_source=/elsewhere build   # if it lives somewhere else
```

Once that branch is merged into eacp, the pin in `CMakeLists.txt` moves to
the merged sha and the worktree is no longer needed.

```sh
just build        # build/Apps/ClaudeCpp/claude-cpp
just test         # unit tests: no network, no claude needed
just live-test    # drives the real claude with --model haiku (costs cents)
just install      # Release build to ~/.local/bin/claude-cpp
```

macOS and Linux. On Windows the library configures and builds, but the
pseudo-terminal host reports that it is not supported yet.

## claude-cpp

```sh
claude-cpp                      # the interactive TUI, as claude
claude-cpp -p "explain this"    # print mode
claude-cpp mcp list             # any subcommand
```

It finds the real `claude` on `PATH` (then `~/.local/bin`, `~/.claude/local`,
`/opt/homebrew/bin`, `/usr/local/bin`), never itself. Started from inside a
Claude Code session, it removes the variables that would make claude think
it is nested (`CLAUDECODE`, `CLAUDE_CODE_ENTRYPOINT`, …).

One option of its own, removed before claude sees the command line:
`--claude-cpp-trace <path>` appends every headless message (raw and parsed
type) and every pseudo-terminal lifecycle event (start, resize, forwarded
signal, suspend, exit) to a file.

How a command line runs:

| Command | Channel |
| --- | --- |
| a session without `-p`, `attach`, `agents`, `auth login`, `setup-token`, `mcp login`, `import` without `--yes`, `purge` without `-y`, other prompting commands | claude's TUI on a pseudo-terminal, when stdin and stdout are terminals; else claude on our stdio, which is what claude itself does without a terminal |
| `-p` with the prompt in argv and a terminal on stdin, or `--input-format stream-json` | a stream-json `HeadlessSession`; claude's `text`, `json` or `stream-json` stdout is rebuilt from it |
| everything else (`--version`, `--help`, `doctor`, `mcp list`, `--bg`, `logs`, `stop`, …) | claude on our own stdio, with the arguments exactly as typed |

claude's stderr is never routed through anything: in `-p` it streams straight
to ours, and when our stderr is not a terminal (`claude-cpp 2>log`) the TUI's
claude writes its stderr to that file, as claude does.

## The library

Link the `ClaudeCLI` target; include headers by name.

Generic libraries beside it, each usable alone: `TextLines`,
`JavaScriptText`, `JsonFields`, `ExecutableLookup`, `CommandLine` and `Pty`
(see AGENTS.md). From `ClaudeCLI`:

| Header | What it gives you |
| --- | --- |
| `ClaudeExecutable.h` | `resolveClaudeExecutable`, `readClaudeVersion`, `listNestedSessionVariables` |
| `ClaudeLaunch.h` | where and with what environment claude starts; `makeProcessOptions`, `makePtyOptions` |
| `Commands.h` | one struct per command (`SessionCommand`, `McpAddCommand`, `PluginInstallCommand`, …); `toArguments`, `parseArguments`, `renderArguments` |
| `Choices.h` | enums for choice options (`PermissionMode`, `OutputFormat`, `EffortLevel`, …) |
| `Messages.h` | every stdout message type as a reflected struct, each keeping its `raw` JSON; `parseMessageLine` never fails |
| `Requests.h` | user messages, control requests (`initialize`, `interrupt`, `set_model`, …) and the responses a host owes |
| `Headless.h` | `HeadlessSession` (stream-json both ways, callbacks on eacp's main thread) and the one-shot `runPrint` |
| `Background.h` | `startBackground`, `listAgents`, `readLogs`, `stopBackgroundSession`, `removeBackgroundSession`, `respawnBackgroundSession`, `makeAttachOptions` |
| `Sessions.h` | `listSessions`, `readTranscript` over `~/.claude/projects` |
| `Passthrough.h` | `runClaudeCommandLine`: what `claude-cpp` is |

Build a command line:

```cpp
auto command = claudecli::SessionCommand {};
command.print = true;
command.model = "haiku";
command.permissionMode = claudecli::PermissionMode::plan;
command.prompt = "Summarise README.md";
auto argv = claudecli::toArguments(command);
// --model haiku --permission-mode plan --print -- "Summarise README.md"
```

Drive a headless session (inside `eacp::Apps::run`):

```cpp
auto options = claudecli::HeadlessOptions {};
options.launch.executable = executable;
options.arguments = {"--model", "haiku"};
options.answersPermissionPrompts = true;

auto session = claudecli::HeadlessSession {options};
session.onAssistant = [](const claudecli::AssistantMessage& message) { /* … */ };
session.onPermissionRequest = [](const claudecli::CanUseToolRequest& request)
{ return claudecli::PermissionDecision {claudecli::PermissionDeny {"not here"}}; };
session.onResult = [&](const claudecli::ResultMessage&) { session.closeInput(); };

session.start();
session.send(claudecli::makeTextUserMessage("Hello"));
```

`Tools/CommandSpecs.py` is the command surface as data; `just generate`
rebuilds `Commands.h`, `CommandTables.cpp` and the argv goldens from it.
