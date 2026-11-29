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
- **`claude-agent-host`**: an [Agent Host Protocol](https://microsoft.github.io/agent-host-protocol/)
  (AHP 1.1.0) host for every Claude Code session on the machine, so a client
  such as a phone UI can list them, start and resume sessions, stream their
  answers and tool calls, and answer their permission prompts.

The protocol it implements is written down in
[`docs/claude-cli-protocol.md`](docs/claude-cli-protocol.md).

## Build

Needs `just`, `cmake`, `ninja` and a C++20 compiler. Dependencies (eacp,
Miro, NanoTest) come through CPM on the first configure.

eacp is pinned in `CMakeLists.txt` to a commit of its `jp/develop` branch,
which has the two `Process` options this repo needs until the eacp pull request
that adds them (#279) merges. `just eacp_source=<path> build` builds against a
local eacp checkout instead.

```sh
just build        # build/Apps/ClaudeCpp/claude-cpp
just test         # unit tests: no network, no claude needed
just live-test    # drives the real claude with --model haiku (costs cents)
just install      # Release builds to ~/.local/bin (claude-cpp, claude-agent-host)
just conformance  # claude-agent-host against Microsoft's TypeScript AHP client (costs cents)
just watch-check  # claude-agent-host watching a terminal claude in a private tmux (costs cents)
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

## claude-agent-host

A phone could not see the Claude sessions running in a machine's terminals,
or drive one, without a terminal UI. `claude-agent-host` lists every Claude
session on the machine and drives the ones it can over AHP, Microsoft's
JSON-RPC protocol in which a host owns session state and clients subscribe
to it.

```sh
claude-agent-host --stdio                       # AHP on stdin/stdout, one JSON-RPC message per line
ssh mac-mini claude-agent-host --stdio          # the same on another machine
claude-agent-host --port 8123 --model haiku     # AHP over WebSocket on ws://127.0.0.1:8123
```

AHP does not prescribe a transport. The host speaks newline-delimited
JSON-RPC on stdio, which is what an ssh channel carries, and WebSocket text
frames, which is what VS Code and Microsoft's client libraries use.
`--listen-on-all-interfaces` opens the WebSocket to other machines; AHP has
no authentication of its own, so keep it on loopback and tunnel instead.

What a client gets:

- `listSessions`: every transcript under `~/.claude/projects` and every
  running claude in `~/.claude/sessions`, newest first, in pages. Each row
  has the project folder, the title (claude's own, or the first prompt), the
  last activity, an AHP status (idle, in progress, input needed) and in
  `_meta.claudeCode` whether it is running, where (`terminal`, `headless`,
  `background`, or `host` for the host's own), its pid, tmux pane, what it is
  waiting for (`permission prompt`, …) and its last prompt.
- Sessions the host creates (`createSession`, the URI's UUID becomes claude's
  `--session-id`) and sessions on disk that no claude is running are driven
  through a headless `claude -p` (`--resume` for the second kind): turns,
  streamed text and thinking, tool calls with their results, usage, and
  permission prompts the client answers with `chat/toolCallConfirmed`.
- A session whose claude is running elsewhere, in a terminal or another
  program, is watched read-only: its transcript is followed as claude writes
  it and its waiting state comes from claude's registry, so a client sees the
  turn, the tool calls and the permission prompt, but the host refuses to
  answer it. A terminal claude takes prompts and permission answers only from
  its own keyboard (docs/claude-cli-protocol.md §15).
- Reconnecting with `reconnect` replays what a client missed (the last 10,000
  actions), or sends fresh snapshots past that.

Not implemented: more than one chat per session (`createChat`, forks, side
chats), queued and steering messages, drafts, message attachments,
`resource*` file access, terminals, changesets, customizations, MCP,
authentication, windowed delivery, `completions`, and session config.
Unsupported client actions are echoed back with a `rejectionReason`. A
watched session's chat stays read-only after its terminal claude exits until
the host is restarted, because AHP has no action that changes a chat's
interactivity.

### A desktop client

```sh
just agent-host-client               # builds the host, starts it on a free 127.0.0.1 port, opens the window
just agent-host-client --model haiku # extra arguments go to the host
just agent-host-client-check         # the same window driven by Playwright: real list, one haiku turn, screenshot in build/
```

`scripts/ahp-desktop-client` is a small Electron window on Microsoft's own
TypeScript client (`AhpClient`, `WebSocketTransport` and the reference
reducers); only the page is ours. It lists this machine's sessions newest
first with a filter, shows a session's turns, streamed text, thinking and
tool calls, and has a prompt box, Approve and Deny for sessions the host
drives, a read-only notice for sessions running elsewhere, and New session
(folder and first prompt). Closing the window or Ctrl-C stops the host it
started. Statuses carry an icon and a word as well as an Okabe-Ito colour.

## The library

Link the `ClaudeCLI` target; include headers by name.

Generic libraries beside it, each usable alone: `TextLines`,
`JavaScriptText`, `JsonFields`, `ExecutableLookup`, `CommandLine`, `Pty` and
`AgentHostProtocol` (see AGENTS.md). `AgentHostProtocol` has both halves of
AHP: `AgentHost` with an `AgentBackend` to implement, and `AgentHostClient`,
which keeps a `ClientStateMirror` of what it subscribes to:

```cpp
auto connection = ahp::ChildProcessConnection {{"ssh", {"mac-mini", "claude-agent-host", "--stdio"}}};
auto client = ahp::AgentHostClient {[&](const std::string& text) { connection.send(text); }};
connection.onMessage = [&](const std::string& text) { client.receiveMessage(text); };
connection.start();

auto params = ahp::InitializeParams {};
params.clientId = "cowterm-phone";
params.initialSubscriptions = std::vector<ahp::Uri> {"ahp-root://"};
client.initialize(params, [&](const ahp::InitializeResult&) {
    client.listSessions({}, [](const ahp::ListSessionsResult& page) { /* rows */ }, onError);
}, onError);
client.dispatchAction(chat, ahp::makeAction(turnStarted));
client.getMirror().findChatState(chat);   // turns, streamed parts, tool calls
``` From `ClaudeCLI`:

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
