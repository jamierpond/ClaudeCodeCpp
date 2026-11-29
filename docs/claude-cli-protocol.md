# Claude Code CLI wire protocol (2.1.310)

Reference for driving `claude` headlessly (`-p`, stream-json in and out) and for its background-session commands (`--bg`, `agents`, `attach`, `logs`, `stop`, `kill`, `rm`, `respawn`). Written so an engineer can implement a client without re-reading the docs.

## How to read the tags

Every claim is tagged with where it came from.

- **[LIVE]**: observed by running the CLI. Build 2.1.310, binary `/Users/jamiepond/.local/bin/claude` (symlink to `~/.local/share/claude/versions/2.1.310`). Run on 2026-10-26.
- **[SRC]**: read from `claude-agent-sdk` 0.2.174 Python source (`query.py`, `subprocess_cli.py`, `message_parser.py`, `types.py`). That SDK is the reference implementation of this protocol. Its argv and env are what the CLI is designed to receive.
- **[DOC]**: from the official pages at code.claude.com (`headless.md`, `agent-view.md`, `sessions.md`, `cli-reference.md`, `env-vars.md`, `errors.md`). Not reproduced live.
- **[BIN]**: the string appears in the CLI binary. The shape or behaviour is not confirmed.

Anything not tagged LIVE is not something this document can promise on a new build. Section 12 lists what is still unconfirmed.

## 0. Ground-truth samples

Sample A is the output of the exact command from the brief, `claude -p --output-format stream-json --verbose --include-partial-messages --model haiku "Reply with exactly the word hello"`. Long fields are elided with `…`. Everything else is verbatim [LIVE].

```jsonc
{"type":"system","subtype":"hook_started","hook_id":"ea314ce4-…","hook_name":"SessionStart:startup","hook_event":"SessionStart","uuid":"d2e9fbb3-…","session_id":"01c65d37-6b8c-4ac4-af9f-4b7ec4977941"}
{"type":"system","subtype":"hook_response","hook_id":"ea314ce4-…","hook_name":"SessionStart:startup","hook_event":"SessionStart","output":"…","stdout":"…","stderr":"","exit_code":0,"outcome":"success","uuid":"e3270b8c-…","session_id":"01c65d37-…"}
{"type":"system","subtype":"init","cwd":"/private/tmp","session_id":"01c65d37-6b8c-4ac4-af9f-4b7ec4977941","tools":["Task","Bash","CronCreate", …, "Write"],"mcp_servers":[{"name":"claude.ai Claude Docs","status":"pending","source":"claudeai"}, …],"model":"claude-haiku-5-5","permissionMode":"default","slash_commands":["deep-research", …],"terminal_slash_commands":["doctor","color","focus","reload-plugins"],"apiKeySource":"none","claude_code_version":"2.1.310","output_style":"default","agents":["claude","Explore","general-purpose","Plan","statusline-setup"],"skills":[…],"plugins":[{"name":"clangd-lsp","path":"/Users/jamiepond/.claude/plugins/cache/…","source":"clangd-lsp@claude-plugins-official","version":"1.0.0"}, …],"capabilities":["interrupt_receipt_v1","interrupt_cancel_queued_v1","interrupt_send_now_v1","interrupt_requeue_taken_v1","msg_lifecycle_v1","request_marker_lists_v1","lifecycle_wakeup_source_v1","sdk_mcp_tools_list_changed","sdk_mcp_manifests","mcp_read_resource_v1","mcp_tool_ui_meta_v1","ui_surface_v1","mcp_call_result_not_for_model_v1"],"analytics_disabled":false,"product_feedback_disabled":false,"uuid":"69d86775-…","memory_paths":{"auto":"/Users/jamiepond/.claude/projects/…/memory/"},"original_cwd":"/Users/jamiepond/projects/ClaudeCodeCpp","additional_directories":[],"messaging_socket_path":"/tmp/cc-socks/64933.sock","fast_mode_state":"off","fast_mode_disabled_reason":"sdk_opt_in_required","per_turn_effort_active":true,"view_mode":"default"}
{"type":"system","subtype":"status","status":"requesting","session_id":"01c65d37-…","uuid":"a6723761-…"}
{"type":"stream_event","event":{"type":"message_start","message":{"model":"claude-haiku-5-5","id":"msg_011CgRPi7Ke5hz6tA2d72dDd","type":"message","role":"assistant","content":[],"container":null,"stop_reason":null,"stop_sequence":null,"stop_details":null,"usage":{"input_tokens":2,"cache_creation_input_tokens":24391,"cache_read_input_tokens":11333,"cache_creation":{"ephemeral_5m_input_tokens":0,"ephemeral_1h_input_tokens":24391},"output_tokens":3,"service_tier":"standard","inference_geo":"global","speed":"standard"},"input_transformations":[],"diagnostics":null,"context_management":null}},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"896a6994-…","ttft_ms":955,"thinking_display":"updates","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"stream_event","event":{"type":"content_block_start","index":0,"content_block":{"type":"thinking","thinking":"","signature":""}},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"6d599e00-…","thinking_display":"updates","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"system","subtype":"thinking_tokens","estimated_tokens":50,"estimated_tokens_delta":50,"session_id":"01c65d37-…","uuid":"d229f7f4-…"}
{"type":"stream_event","event":{"type":"content_block_delta","index":0,"delta":{"type":"thinking_delta","thinking":"","estimated_tokens":50}},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"eb3075d5-…","thinking_display":"updates","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"assistant","message":{"model":"claude-haiku-5-5","id":"msg_011CgRPi7Ke5hz6tA2d72dDd","type":"message","role":"assistant","content":[{"type":"thinking","thinking":"","signature":"CAQS4AgK…"}], …},"parent_tool_use_id":null,"session_id":"01c65d37-…","uuid":"…"}
{"type":"stream_event","event":{"type":"content_block_stop","index":0},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"bef431a6-…","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"stream_event","event":{"type":"content_block_start","index":1,"content_block":{"type":"text","text":""}},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"424bba9d-…","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"stream_event","event":{"type":"content_block_delta","index":1,"delta":{"type":"text_delta","text":"hello"}},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"cd2dbebc-…","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"assistant","message":{"model":"claude-haiku-5-5","id":"msg_011CgRPi7Ke5hz6tA2d72dDd","type":"message","role":"assistant","content":[{"type":"text","text":"hello"}],…},"parent_tool_use_id":null,"session_id":"01c65d37-…","uuid":"…"}
{"type":"stream_event","event":{"type":"content_block_stop","index":1},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"2a0ae199-…","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"stream_event","event":{"type":"message_delta","delta":{"stop_reason":"end_turn","stop_sequence":null,"stop_details":null,"container":null},"usage":{"input_tokens":2,"cache_creation_input_tokens":24391,"cache_read_input_tokens":11333,"output_tokens":167,"output_tokens_details":{"thinking_tokens":163},"iterations":[{"input_tokens":2,"output_tokens":167,"cache_read_input_tokens":11333,"cache_creation_input_tokens":24391,"cache_creation":{"ephemeral_5m_input_tokens":0,"ephemeral_1h_input_tokens":24391},"type":"message"}]},"context_management":{"applied_edits":[]}},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"069cbde8-…","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"stream_event","event":{"type":"message_stop"},"session_id":"01c65d37-…","parent_tool_use_id":null,"uuid":"0813eab8-…","api_message_id":"msg_011CgRPi7Ke5hz6tA2d72dDd"}
{"type":"rate_limit_event","rate_limit_info":{"status":"allowed","resetsAt":1793060400,"rateLimitType":"five_hour","overageStatus":"rejected","overageDisabledReason":"out_of_credits","isUsingOverage":false,"unifiedWindows":{"five_hour":{"utilization":0.01,"resetsAt":1793060400,"status":"allowed"},"seven_day":{"utilization":0.19,"resetsAt":1793293200,"status":"allowed"}}},"uuid":"ae2dd6dc-…","session_id":"01c65d37-…"}
{"type":"result","subtype":"success","is_error":false,"api_error_status":null,"duration_ms":1848,"duration_api_ms":1848,"num_turns":1,"result":"hello","stop_reason":"end_turn","session_id":"01c65d37-…","total_cost_usd":0.00507523,"usage":{…},"modelUsage":{"claude-haiku-5-5":{…}},"permission_denials":[],"terminal_reason":"completed", …,"uuid":"…"}
```

Note: the run has two content blocks. Block 0 is a thinking block and block 1 is the text block `"hello"`. Each block gets its own start, delta and stop events, and the assistant line for each block arrives before that block's `content_block_stop`.

Sample B is the stdin-mode run (no partial events, so no `stream_event` lines), `echo '{"type":"user","message":{"role":"user","content":"Reply with exactly the word hello"}}' | claude -p --input-format stream-json --output-format stream-json --verbose --model haiku`. The assistant, rate_limit_event and result lines are verbatim apart from elided usage objects. Hook and init lines are as in Sample A.

```jsonc
{"type":"assistant","message":{"model":"claude-haiku-5-5","id":"msg_011CgRPwvoGoTW1qYDtXgWgy","type":"message","role":"assistant","content":[{"type":"text","text":"hello"}],"container":null,"stop_reason":null,"stop_sequence":null,"stop_details":null,"usage":{"input_tokens":2,"cache_creation_input_tokens":14441,"cache_read_input_tokens":21460,…},"input_transformations":[],"diagnostics":null,"context_management":null},"parent_tool_use_id":null,"session_id":"cb4298be-c68f-4b24-8a84-fa24ebd48d29","uuid":"…","timestamp":"2026-10-26T19:22:01.536Z","request_id":"req_011CgRPiQCf8LRp5W1TfS1Jw"}
{"type":"rate_limit_event","rate_limit_info":{"status":"allowed","resetsAt":1793060400,"rateLimitType":"five_hour", …},"uuid":"…","session_id":"…"}
{"duration_api_ms":1347,"stop_reason":"end_turn","session_id":"…","total_cost_usd":0.00438075,"usage":{…},"modelUsage":{"claude-haiku-5-5":{"inputTokens":2,"outputTokens":4,"cacheReadInputTokens":11335,"cacheCreationInputTokens":21326,"webSearchRequests":0,"costUSD":0.00438075,"contextWindow":1000000,"maxOutputTokens":128000,"thinkingTokens":0,"canonicalModel":"claude-haiku-5-5","provider":"firstParty","costBasis":"list"}},"permission_denials":[],"terminal_reason":"completed","is_error":false,"num_turns":1,"subtype":"success","api_error_status":null,"result":"hello","ttft_ms":1344,"type":"result","duration_ms":1476,"uuid":"…","ttft_stream_ms":1344,"time_to_request_ms":28,"first_content_frame_ms":1344,"queued_turn_count":0,"result_index":0,"model_usage_since_last_result":{…}}
```

Exit status for both: `0`.

## 1. Invocation

### 1.1 Required and recommended flags

| Flag | Purpose | Source |
|---|---|---|
| `-p`, `--print` | Non-interactive. Required for stream-json. | [LIVE] |
| `--output-format stream-json` | NDJSON on stdout, one JSON object per line. | [LIVE] |
| `--verbose` | Required with `stream-json`. Without it, output is incomplete. | [DOC] [SRC] |
| `--input-format stream-json` | NDJSON control and user messages on stdin. Stdin stays open for the whole session. | [LIVE] [SRC] |
| `--include-partial-messages` | Emits `stream_event` lines (raw Anthropic SSE events). | [LIVE] |
| `--include-hook-events` | Emits `hook_started`/`hook_progress`/`hook_response` for all hook events. `SessionStart` and `Setup` hook events are always emitted without it. | [LIVE] (SessionStart without the flag), [DOC] |
| `--replay-user-messages` | Echoes stdin user messages back on stdout. Needs both stream-json formats. | [DOC] |
| `--prompt-suggestions` | Emits `prompt_suggestion` after turns. Needs `-p`, stream-json and `--verbose`. (The name is `--prompt-suggestions`, plural.) | [DOC] |
| `--model <alias-or-id>` | Model. Accepts `haiku`, `sonnet`, `opus`, `fable`, or full ids. | [LIVE] |
| `--max-turns N` | Stops after N agentic turns with an error result. | [DOC] |
| `--max-budget-usd X` | Stops once estimated API spend reaches X. | [LIVE] |
| `--json-schema '<schema>'` | Adds `structured_output` to the result. Documented with `--output-format json`. | [DOC] |
| `--permission-mode <mode>` | `default`, `acceptEdits`, `plan`, `auto`, `dontAsk`, `bypassPermissions`, or `manual` (alias for `default`). | [DOC] help text |
| `--permission-prompt-tool mcp__<server>__<tool>` | MCP tool that answers permission prompts. | [DOC] [SRC] |
| `--permission-prompts host\|none` | Who answers prompts. Default `host`. `none` denies them instead and tells the model not to retry. Needs CLI v2.1.259 or later. | [DOC] |
| `--allowedTools`, `--disallowedTools` | Permission rules. | [DOC] |
| `--session-id <uuid>` | Pins the session id. Must be a UUID. | [DOC] help text, [SRC] |
| `--resume <id\|name\|path.jsonl>`, `--continue`/`-c`, `--fork-session` | Session resume. | [DOC] [SRC] |
| `--no-session-persistence` | No transcript written, so the session cannot be resumed. Print mode only. | [DOC] |
| `--settings <file-or-json>`, `--setting-sources user,project,local` | Settings sources. | [DOC] |
| `--bare` | Skips hooks, plugins, MCP, CLAUDE.md, auto memory. Recommended for scripts. | [DOC] |
| `--system-prompt`, `--system-prompt-file`, `--append-system-prompt`, `--append-system-prompt-file` | System prompt. The SDK sends `--system-prompt ""` for `system_prompt=None`. | [SRC] [DOC] |
| `--add-dir`, `--mcp-config`, `--strict-mcp-config`, `--plugin-dir`, `--fallback-model`, `--effort`, `--thinking`, `--max-thinking-tokens`, `--betas`, `--tools`, `--agents`, `--name`/`-n` | Passed through by the SDK or documented. | [SRC] [DOC] |

Pass a prompt as a positional argument, or send it on stdin. Passing neither is an error (see §10).

### 1.2 The argv the Python SDK builds

This is the proven argv for a streaming client [SRC `subprocess_cli.py`]. Order is as written in the source.

```
claude --output-format stream-json --verbose [--system-prompt … | --append-system-prompt …]
       [--tools … | --tools default] [--allowedTools a,b] [--max-turns N] [--max-budget-usd X]
       [--disallowedTools …] [--model M] [--fallback-model M] [--betas …]
       [--permission-prompt-tool mcp__s__t] [--permission-mode M]
       [--continue] [--resume=<id>] [--session-id=<uuid>] [--settings …] [--add-dir …]
       [--mcp-config …] [--include-partial-messages] [--include-hook-events]
       [--strict-mcp-config] [--fork-session] [--setting-sources=user,project,local]
       [--plugin-dir …] [--thinking adaptive|disabled] [--max-thinking-tokens N]
       [--thinking-display …] [--effort …] [--json-schema …] --input-format stream-json
```

Two details matter. `--resume=<id>` and `--session-id=<id>` use the equals form, which avoids a Windows cmd.exe injection path. The SDK also validates these values for shell metacharacters on Windows. Use the equals form in any wrapper.

### 1.3 Environment the SDK sets [SRC]

- `CLAUDE_CODE_ENTRYPOINT=sdk-py` is set by default. The CLI itself reports `"cli"` in transcripts [LIVE].
- `CLAUDECODE` is removed from the inherited environment so the child does not believe it is nested.
- `CLAUDE_CODE_ENABLE_SDK_FILE_CHECKPOINTING=true` is set when file checkpointing is enabled.
- `CLAUDE_CODE_SDK_READS_SESSION_STATE=1` is set in some configurations (see the source).
- `PWD` is set to the cwd.

## 2. Stdout: message types in stream-json output

### 2.1 Common properties

Almost every line carries these fields [LIVE]:

| Field | Carried by | Meaning |
|---|---|---|
| `type` | all | Top-level discriminator. |
| `session_id` | system, assistant, user, stream_event, result, rate_limit_event, hook events | Session UUID. Stable for the life of the session, including across `--resume` (unless `--fork-session`). |
| `uuid` | system, assistant, user, stream_event, result, rate_limit_event | Unique id for this line. |
| `parent_tool_use_id` | assistant, user, stream_event | `null` for main-thread messages. For subagent output it is the `tool_use` id of the Agent or Skill call that started the subagent. A forked command run has the form `forked-command-<name>` [DOC]. Only present with `--forward-subagent-text` for subagent text and thinking. |
| `api_message_id` | stream_event | Anthropic message id (`msg_…`) of the API response this event belongs to. Groups events for one API call. [LIVE] |
| `request_id` | assistant | Anthropic request id `req_…` [LIVE]. |
| `timestamp` | assistant | ISO 8601 [LIVE]. |

Control messages (`control_request`, `control_response`, `control_cancel_request`) carry `request_id` and no `uuid`/`session_id` [LIVE for control_response, SRC for the others].

### 2.2 `system`

Discriminated by `subtype`.

**`init`** [LIVE]. First meaningful line. Fields observed:

`type, subtype, cwd, session_id, tools[], mcp_servers[{name,status,source}], model, permissionMode, slash_commands[], terminal_slash_commands[], apiKeySource, claude_code_version, output_style, agents[], skills[], plugins[{name,path,source,version}], capabilities[], analytics_disabled, product_feedback_disabled, uuid, memory_paths{auto}, original_cwd, additional_directories[], messaging_socket_path, fast_mode_state, fast_mode_disabled_reason, per_turn_effort_active, view_mode`.

Documented optional fields [DOC]: `plugin_errors[]` (present only with errors), `mcp_server_errors[]` (present only with errors).

Use `mcp_servers[].status` to detect servers that never connected. Values seen: `pending`, `needs-auth`. Wait for `pending` to resolve with `--mcp-config` and `MCP_TIMEOUT` [DOC].

Note: `apiKeySource` was `"none"` for the subscription login. It reports where the key came from when `ANTHROPIC_API_KEY` is set [DOC for the env var, LIVE for the field].

**`status`** [LIVE]. `{"type":"system","subtype":"status","status":"requesting","session_id":…,"uuid":…}`. Observed value `requesting`.

**`hook_started`** / **`hook_progress`** / **`hook_response`** [LIVE]. Shape:

```json
{"type":"system","subtype":"hook_started","hook_id":"…","hook_name":"SessionStart:startup","hook_event":"SessionStart","uuid":"…","session_id":"…"}
{"type":"system","subtype":"hook_response","hook_id":"…","hook_name":"SessionStart:startup","hook_event":"SessionStart","output":"…","stdout":"…","stderr":"","exit_code":0,"outcome":"success","uuid":"…","session_id":"…"}
```

`hook_progress` is emitted by long-running command hooks [DOC]. Hook events other than `SessionStart` and `Setup` require `--include-hook-events` [DOC]. `Notification`, `SessionEnd`, `PreCompact` and `PostCompact` never produce `hook_started`.

**`thinking_tokens`** [LIVE]. `{"type":"system","subtype":"thinking_tokens","estimated_tokens":50,"estimated_tokens_delta":50,"session_id":…,"uuid":…}`. A progress indicator during extended thinking.

**`api_retry`** [DOC]. Emitted before a retry.

| Field | Type |
|---|---|
| `attempt` | int, starts at 1 |
| `max_retries` | int |
| `retry_delay_ms` | int |
| `error_status` | int or null |
| `no_response` | object, optional: `waited_ms`, `retry_wait_ms` (CLI 2.1.261 or later) |
| `error` | `authentication_failed`, `oauth_org_not_allowed`, `account_on_hold`, `billing_error`, `rate_limit`, `overloaded`, `invalid_request`, `model_not_found`, `server_error`, `max_output_tokens`, `cloud_credential_error`, `unknown` |

**`compact_boundary`** [BIN, DOC]. Emitted when history is compacted. The SDK maps it to a `SystemMessage` with that subtype. Payload not confirmed.

**`plugin_install`** [DOC]. Only with `CLAUDE_CODE_SYNC_PLUGIN_INSTALL`. Fields: `status` (`started`, `installed`, `failed`, `completed`), `name`, `error`.

**`permission_denied`** [DOC, BIN]. Emitted when a call is denied under `--permission-prompts none` or by rules. The final `result.permission_denials` lists them. Payload not confirmed.

**Other system subtypes** [BIN only, payload unconfirmed]: `task_started`, `task_progress`, `task_updated`, `task_notification` (background subagents and tasks), `files_persisted`, `session_state_changed`, `local_command_output`, `mirror_error`, `tool_use_summary`. The Python SDK treats `task_started`, `task_notification` and `task_updated` specially [SRC]. `alive_before_init` and `scheduled_task_fire` also appear in the binary. Treat unknown subtypes as forward-compatible and skip them.

### 2.3 `assistant`

Complete assistant content for one content block [SRC: the SDK says it yields one message per completed non-empty block, and multiple messages can share a `message.id`]. Live example from Sample B:

```json
{"type":"assistant","message":{"model":"claude-haiku-5-5","id":"msg_…","type":"message","role":"assistant","content":[{"type":"text","text":"hello"}],"container":null,"stop_reason":null,"stop_sequence":null,"stop_details":null,"usage":{…},"input_transformations":[],"diagnostics":null,"context_management":null},"parent_tool_use_id":null,"session_id":"…","uuid":"…","timestamp":"…","request_id":"req_…"}
```

Content blocks are standard Anthropic blocks: `text`, `thinking` (`thinking`, `signature`), `tool_use` (`id`, `name`, `input`), `server_tool_use`, and so on. `stop_reason` is `null` on intermediate messages and set on the last one.

### 2.4 `user` (tool results)

[DOC, LIVE via transcript]. The CLI emits a `user` message after each tool runs, with content of type `tool_result`:

```json
{"type":"user","message":{"role":"user","content":[{"type":"tool_result","tool_use_id":"toolu_…","content":"…","is_error":false}]},"parent_tool_use_id":null,"session_id":"…","uuid":"…"}
```

The same record in the transcript carries extra fields: `toolUseResult` (tool-specific structured result), `sourceToolAssistantUUID`, and `permissionDecision` [LIVE, transcript only]. Whether stdout carries `toolUseResult` was not confirmed.

The `user` type also appears on stdout with `--replay-user-messages` for user messages you send [DOC].

### 2.5 `result`

Exactly one per turn [LIVE]. The last line of a non-interactive run is a `result`.

**Subtypes.** Emitted `subtype` values [BIN and DOC]:

| `subtype` | `is_error` | When |
|---|---|---|
| `success` | `false` | Normal completion. `result` holds the final text. |
| `success` | `true` | An API failure. This is surprising. An auth failure produced `subtype:"success"`, `is_error:true`, `api_error_status:401`, `terminal_reason:"api_error"`, `result:"Invalid API key · Fix external API key"` [LIVE]. The SDK compensates by checking `errors[]`, then `result`, then `subtype` [SRC]. Check `is_error` first. |
| `error_max_turns` | true | `--max-turns` reached [DOC, BIN]. |
| `error_max_budget_usd` | true | `--max-budget-usd` reached [LIVE]. |
| `error_during_execution` | true | Execution failed [BIN]. |
| `error_max_structured_output_retries` | true | Structured output failed validation after retries [BIN]. |

Live budget-exceeded example [LIVE, `--max-budget-usd 0.000001`]: `{"type":"result","subtype":"error_max_budget_usd","is_error":true,"terminal_reason":"budget_exhausted","result":null,"api_error_status":null,"num_turns":1,"stop_reason":"end_turn", …}`. One API call still ran and cost about $0.005. The cap is checked after a call, not before.

**Fields** [LIVE]:

| Field | Type | Notes |
|---|---|---|
| `type` | `"result"` | |
| `subtype` | string | See above. |
| `is_error` | bool | |
| `result` | string or null | Final assistant text on success. `null` on the budget-exhausted run [LIVE]. |
| `session_id` | string | |
| `uuid` | string | |
| `duration_ms`, `duration_api_ms` | int | |
| `num_turns` | int | |
| `total_cost_usd` | float | Client-side estimate [DOC]. |
| `usage` | object | Anthropic usage, with `input_tokens`, `output_tokens`, `cache_creation_input_tokens`, `cache_read_input_tokens`, `cache_creation`, `output_tokens_details.thinking_tokens`, `server_tool_use`, `service_tier`, `iterations[]`, `speed`, `fallback_credit`. |
| `modelUsage` | object | Keyed by model id. Each entry: `inputTokens`, `outputTokens`, `cacheReadInputTokens`, `cacheCreationInputTokens`, `webSearchRequests`, `costUSD`, `contextWindow`, `maxOutputTokens`, `thinkingTokens`, `canonicalModel`, `provider`, `costBasis`. |
| `permission_denials` | array | Denied calls. Usually `[]`. |
| `stop_reason` | string or null | `end_turn`, `stop_sequence`, and so on. |
| `terminal_reason` | string | `completed`, `budget_exhausted`, `api_error`. Other values are possible. |
| `api_error_status` | int or null | HTTP status on API failure, for example `401`. |
| `structured_output` | any | Present only when `--json-schema` validates. Absent otherwise [DOC]. Check before use. |
| `fast_mode_state`, `fast_mode_disabled_reason` | string | |
| `subagent_stats` | object | Counts of spawned, completed, failed and killed subagents. |
| `safety_stops` | int | |
| `ttft_ms`, `ttft_stream_ms`, `time_to_request_ms`, `first_content_frame_ms` | int | Timing. |
| `queued_turn_count`, `result_index` | int | |
| `model_usage_since_last_result` | object | Same shape as `modelUsage`. |

With `--input-format stream-json`, a turn may end while more input is queued. The next turn gets its own `result` [DOC for `--max-turns` with queued messages].

### 2.6 `stream_event` (with `--include-partial-messages`)

Each `stream_event` wraps one raw Anthropic streaming event in `event`. Shapes below are verbatim from the live run [LIVE], except where elided.

| `event.type` | Shape |
|---|---|
| `message_start` | `{"type":"message_start","message":{"model","id","type":"message","role":"assistant","content":[],"stop_reason":null,"usage":{…},…}}` |
| `content_block_start` | `{"type":"content_block_start","index":0,"content_block":{"type":"text","text":""}}`, or `{"type":"thinking","thinking":"","signature":""}`, or `{"type":"tool_use","id","name","input":{}}` |
| `content_block_delta` | `delta` is `{"type":"text_delta","text":"…"}`, `{"type":"thinking_delta","thinking":"…","estimated_tokens":50}` (CLI adds `estimated_tokens`), `{"type":"input_json_delta","partial_json":"…"}`, or `{"type":"signature_delta","signature":"…"}` |
| `content_block_stop` | `{"type":"content_block_stop","index":0}` |
| `message_delta` | `{"type":"message_delta","delta":{"stop_reason":"end_turn","stop_sequence":null,…},"usage":{…},"context_management":{"applied_edits":[]}}` |
| `message_stop` | `{"type":"message_stop"}` |

Envelope on every `stream_event` [LIVE]: `type`, `event`, `session_id`, `parent_tool_use_id` (null on the main thread), `uuid`, `api_message_id`. The first `message_start` also has `ttft_ms` and `thinking_display`. Thinking-block events carry `thinking_display:"updates"` [LIVE].

Partial streams and cut-offs [DOC]: if the turn is interrupted, the stream still gets `message_stop`, and text or thinking blocks get `content_block_stop`. A cut tool call does not, so treat its input as incomplete if `message_stop` arrives while its block is open. Before CLI 2.1.290, a cut stream could end without `message_stop`.

Structured output (`--json-schema`) streams as `input_json_delta` chunks of the StructuredOutput tool call. Only the validated value reaches `result.structured_output` [DOC].

### 2.7 `rate_limit_event`

[LIVE]:

```json
{"type":"rate_limit_event","rate_limit_info":{"status":"allowed","resetsAt":1793060400,"rateLimitType":"five_hour","overageStatus":"rejected","overageDisabledReason":"out_of_credits","isUsingOverage":false,"unifiedWindows":{"five_hour":{"utilization":0.01,"resetsAt":1793060400,"status":"allowed"},"seven_day":{"utilization":0.19,"resetsAt":1793293200,"status":"allowed"}}},"uuid":"…","session_id":"…"}
```

`resetsAt` is Unix seconds. `rateLimitType` seen: `five_hour`. Expect `seven_day` and others.

### 2.8 Control messages from the CLI

These are the CLI asking the host for something. The host must answer with a `control_response` using the same `request_id`. Subtype list and host obligations are in §4.

**`control_request`** (CLI to host) [SRC]:

```json
{"type":"control_request","request_id":"<string>","request":{"subtype":"can_use_tool", …}}
```

Subtypes the SDK 0.2.174 host handles: `can_use_tool` (§5), `hook_callback` and `mcp_message`. Any other subtype gets an error response [SRC]. The binary also contains `elicitation`, which is an MCP elicitation prompt [BIN, DOC says it is cancelled unless an `Elicitation` hook answers]. Its payload is not in the SDK source, so a host that ignores it will get an error or a cancel. Implement a response or handle the cancel. This is the one gap that could hang a host.

**`control_response`** (CLI replying to a host request) [LIVE]. Shape:

```json
{"type":"control_response","response":{"subtype":"success","request_id":"req_1_probe","response":{…}}}
```

Error form: `{"type":"control_response","response":{"subtype":"error","request_id":"…","error":"…"}}` [SRC].

**`control_cancel_request`** [SRC]: `{"type":"control_cancel_request","request_id":"<id>"}`. The CLI withdraws an in-flight request from the host, typically a pending `can_use_tool` after an interrupt. The host should abort its handler and must not send a response [SRC: "the CLI has already abandoned this request, so don't write a response"]. Observed in the binary 54 times, so it is common.

### 2.9 Other stdout types

Names confirmed in the binary [BIN]. Payloads not confirmed here: `keep_alive`, `prompt_suggestion` (opt-in, §1), `tool_progress`, `tool_use_summary`, `auth_status`, `elicitation_complete`, `control_cancel_request` (see above).

### 2.10 uuid, session_id, parent_tool_use_id by type [LIVE unless noted]

| Type | `uuid` | `session_id` | `parent_tool_use_id` |
|---|---|---|---|
| `system` (all subtypes seen) | yes | yes | not seen |
| `assistant` | yes | yes | yes, `null` on the main thread |
| `user` | yes | yes | yes [DOC] |
| `stream_event` | yes | yes | yes, `null` on the main thread |
| `result` | yes | yes | no |
| `rate_limit_event` | yes | yes | no |
| `control_request` / `control_response` / `control_cancel_request` | no | no | no. Use `request_id`. |

## 3. Stdin: messages the client can send

Stdin is NDJSON, one object per line, with stdin kept open for the session. Closing stdin ends the session after the in-flight turn. The Python SDK writes every message with a trailing `\n` [SRC].

### 3.1 User messages

Text, string content [LIVE]:

```json
{"type":"user","message":{"role":"user","content":"Reply with exactly the word hello"}}
```

Text, content-block array [LIVE, exit 0]:

```json
{"type":"user","message":{"role":"user","content":[{"type":"text","text":"Reply with exactly the word hello"}]}}
```

Image, using the standard Anthropic block [DOC-API, not run live here]:

```json
{"type":"user","message":{"role":"user","content":[{"type":"text","text":"What is in this picture?"},{"type":"image","source":{"type":"base64","media_type":"image/png","data":"<base64>"}}]}}
```

Only `type` and `message` were needed in the live tests. Other input fields were not tested.

A user message is an input turn. The CLI runs it and emits the assistant and result messages as in §2.

### 3.2 Control requests the client sends

Envelope [SRC]:

```json
{"type":"control_request","request_id":"req_<counter>_<8 hex>","request":{"subtype":"<subtype>", …}}
```

The SDK builds ids as `req_<n>_<os.urandom(4).hex()>`. Any unique string works. The CLI echoes it back in `control_response.response.request_id`.

Client to CLI subtypes:

| `subtype` | Request fields | Response `response` | Source |
|---|---|---|---|
| `initialize` | see §3.3 | `commands[]`, `agents[]`, `models[]`, `account{}`, `output_style`, `available_output_styles[]`, `current_permission_mode`, `session_state`, `capabilities[]`, `claude_code_version`, `pid`, `fast_mode_state`, `feedback_mode{}`, `remote_control_*` booleans, `analytics_disabled`, `user_output_styles_dir`, `ide_rc_auto_enable_gate` | [LIVE] keys, [SRC] request |
| `interrupt` | none | not captured | [SRC, DOC] |
| `set_permission_mode` | `mode` | not captured | [SRC] |
| `set_model` | `model` (string or null) | not captured | [SRC] |
| `set_max_thinking_tokens` | not confirmed | not confirmed | [BIN] |
| `get_context_usage` | none | `categories[{id,name,tokens,color,kind}]`, `totalTokens`, `maxTokens`, `rawMaxTokens`, `percentage`, `model`, `gridRows`, `messageBreakdown`, `memoryFiles`, `mcpTools`, `mcpInstructions`, `skills`, `slashCommands`, `agents`, `apiUsage`, `isAutoCompactEnabled`, `autoCompactThreshold`, `autocompactSource` | [LIVE] keys, [SRC] request |
| `mcp_status` | none | `{"mcpServers":[{"name","status":"connected",…,"config","transport","scope","source","tools":[{name,annotations}]}]}` | [LIVE], [SRC] |
| `mcp_reconnect` | `serverName` (camelCase) | not captured | [SRC] |
| `mcp_toggle` | `serverName`, `enabled` | not captured | [SRC] |
| `mcp_set_servers` | not confirmed | not confirmed | [BIN] |
| `rewind_files` | `user_message_id` (UUID of a user message) | not captured. Needs file checkpointing. | [SRC] |
| `stop_task` | `task_id` | not captured | [SRC] |
| `reload_plugins` | not confirmed | not confirmed | [BIN] |
| `apply_flag_settings` | not confirmed | not confirmed | [BIN] |
| `get_settings` | not confirmed | not confirmed | [BIN] |
| `generate_session_title` | not confirmed | not confirmed | [BIN] |
| `seed_read_state` | not confirmed | not confirmed | [BIN] |
| `end_session` | not confirmed | not confirmed | [BIN] |

Note: `mcp_reconnect` and `mcp_toggle` use camelCase `serverName`. `stop_task`, `rewind_files` and `mcp_message` use snake_case. The SDK source notes this [SRC].

### 3.3 `initialize` in detail

This is the first control request you should send. It is what the SDK sends [SRC `query.py` `initialize()`]:

```json
{"type":"control_request","request_id":"req_1_ab12cd34","request":{
  "subtype":"initialize",
  "hooks":{
    "PreToolUse":[{"matcher":"Bash","hookCallbackIds":["hook_0"],"timeout":30}]
  },
  "agents":{"reviewer":{"description":"…","prompt":"…","tools":["Read"]}},
  "excludeDynamicSections":false,
  "systemPromptSnapshot":false,
  "skills":["deep-research"],
  "forwardSubagentText":true
}}
```

Field notes:

- `hooks`: `null` when there are none. Otherwise a map from hook event name to a list of matchers. Each matcher is `{"matcher": <string or null>, "hookCallbackIds": [...], "timeout"?: N}`. The callback ids are strings you choose (`hook_<n>`). The CLI calls back with `hook_callback` (§4.3).
- `agents`: map of agent name to definition. Only sent when set.
- `excludeDynamicSections`, `systemPromptSnapshot`, `skills`, `forwardSubagentText`: optional, sent only when set. `skills` is an allowlist; `forwardSubagentText` is the same as `--forward-subagent-text`.

**Not in initialize.** The SDK 0.2.174 does not send `sdkMcpServers` or `systemPrompt` in `initialize`. An in-process SDK MCP server is registered as a `--mcp-config` entry with `"type":"sdk"` [SRC `subprocess_cli.py` line 672], and its JSON-RPC traffic goes through `mcp_message` control requests (§4.4). The system prompt is a CLI flag (`--system-prompt`, `--append-system-prompt`). If your design assumed these fields, change it.

Timeout: the SDK waits 60 s for `initialize` by default because MCP servers can be slow [SRC].

## 4. Replies to CLI-initiated requests

The rule is the same for all of them. The reply is a `control_response` with the same `request_id`.

Success [SRC]:

```json
{"type":"control_response","response":{"subtype":"success","request_id":"<same id>","response":{ … }}}
```

Error [SRC]:

```json
{"type":"control_response","response":{"subtype":"error","request_id":"<same id>","error":"<message>"}}
```

If the CLI cancels the request first, send nothing (§2.8).

### 4.1 `can_use_tool`

Covered in §5.

### 4.2 `hook_callback`

Inbound request [SRC `SDKHookCallbackRequest`]:

```json
{"type":"control_request","request_id":"…","request":{"subtype":"hook_callback","callback_id":"hook_0","input":{ …hook input… },"tool_use_id":"toolu_…"}}
```

Reply: the hook's output, with Python-safe names converted back to the CLI's names (`async_` becomes `async`, `continue_` becomes `continue`) [SRC]. Hook output includes `decision`, `reason`, `hookSpecificOutput` (e.g. `permissionDecision`, `permissionDecisionReason`, `updatedInput`), `continue`, `suppressOutput`, `systemMessage`. Field names are from `SyncHookJSONOutput` and `*HookSpecificOutput` in `types.py`.

```json
{"type":"control_response","response":{"subtype":"success","request_id":"…","response":{"hookSpecificOutput":{"hookEventName":"PreToolUse","permissionDecision":"deny","permissionDecisionReason":"no network"}}}}
```

If no callback matches `callback_id`, the SDK replies with an error [SRC].

### 4.3 `mcp_message`

Inbound [SRC `SDKControlMcpMessageRequest`]:

```json
{"type":"control_request","request_id":"…","request":{"subtype":"mcp_message","server_name":"my-tools","message":{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"add","arguments":{"a":1,"b":2}}}}}
```

Reply [SRC]: `{"subtype":"success","request_id":"…","response":{"mcp_response":{"jsonrpc":"2.0","id":1,"result":{…}}}}`.

Notifications (no `id`) get `{"jsonrpc":"2.0","result":{}}` as an ack. An unknown server gets a JSON-RPC error `-32601`. A handler exception gets `-32603` [SRC].

### 4.4 `elicitation`

Named in the binary [BIN] and described in the docs as an MCP elicitation prompt that is cancelled unless an `Elicitation` hook answers [DOC]. The SDK 0.2.174 does not handle it [SRC]. Assume nothing about its payload. Reply with an error or a cancel-equivalent response, and test the path.

## 5. Permission prompt flow

### 5.1 Inbound `can_use_tool`

Sent when a tool needs approval and a host is attached (`--permission-prompts host`, the default, with an SDK host or `--permission-prompt-tool`) [SRC `SDKControlPermissionRequest`, DOC]:

```json
{"type":"control_request","request_id":"req_…","request":{
  "subtype":"can_use_tool",
  "tool_name":"Bash",
  "input":{"command":"rm -rf build","description":"Remove build dir"},
  "permission_suggestions":[{"type":"addRules","rules":[{"toolName":"Bash","ruleContent":"rm -rf build:*"}],"behavior":"allow","destination":"localSettings"}],
  "blocked_path":null,
  "decision_reason":"…",
  "title":"Claude wants to run Bash",
  "display_name":"Bash",
  "description":"…",
  "tool_use_id":"toolu_…",
  "agent_id":"…"
}}
```

| Field | Required | Meaning |
|---|---|---|
| `subtype` | yes | `"can_use_tool"` |
| `tool_name` | yes | e.g. `Bash`, `Edit`, `mcp__server__tool` |
| `input` | yes | Tool input as the model sent it. |
| `permission_suggestions` | yes, may be `null` | Rules the CLI suggests adding. Each is a `PermissionUpdate` dict (§5.3). |
| `blocked_path` | yes, may be `null` | The path that triggered the prompt, when applicable (e.g. Bash touching a path outside allowed dirs). |
| `decision_reason` | optional | Why the prompt happened. Forwards a `PreToolUse` hook's `permissionDecisionReason`. |
| `title`, `display_name`, `description` | optional | UI text. Use `title` as the prompt sentence when present. |
| `tool_use_id` | yes | Unique per call. |
| `agent_id` | optional | Set when the call is inside a subagent. |

`decision_reason` and `agent_id` are in the SDK TypedDict. The request also carries `tool_use_id`, `title`, `display_name` and `description`, which your brief did not list.

### 5.2 Outbound response

Allow [SRC]:

```json
{"type":"control_response","response":{"subtype":"success","request_id":"req_…","response":{
  "behavior":"allow",
  "updatedInput":{"command":"rm -rf build","description":"Remove build dir"},
  "updatedPermissions":[{"type":"addRules","rules":[{"toolName":"Bash","ruleContent":"rm -rf build:*"}],"behavior":"allow","destination":"session"}]
}}}
```

- `updatedInput`: always send it. The SDK sends the original input when you return none [SRC]. Use it to rewrite arguments.
- `updatedPermissions`: optional. Persists or applies rules.

Deny [SRC]:

```json
{"type":"control_response","response":{"subtype":"success","request_id":"req_…","response":{
  "behavior":"deny",
  "message":"Not allowed in this project",
  "interrupt":true
}}}
```

- `message`: shown to the model as the tool-denial reason.
- `interrupt`: sent only when `true`. It stops the turn instead of letting the model continue.

Returning an error response (`subtype:"error"`) fails the request on the CLI side. Prefer a deny with a message.

### 5.3 `PermissionUpdate` shape [SRC `types.py` `PermissionUpdate.to_dict`]

`type` is one of:

| `type` | Extra fields |
|---|---|
| `addRules`, `replaceRules`, `removeRules` | `rules: [{"toolName": str, "ruleContent": str|null}]`, `behavior: "allow"|"deny"|"ask"`, `destination` |
| `setMode` | `mode` (permission mode), `destination` |
| `addDirectories`, `removeDirectories` | `directories: [str]`, `destination` |

`destination` is where the rule is saved, for example `session`, `localSettings`, `projectSettings`, `userSettings`. The exact enum is `PermissionUpdateDestination` in `types.py`.

### 5.4 `--permission-prompt-tool` and `--permission-prompts`

[DOC, SRC]

- `--permission-prompt-tool mcp__<server>__<tool>` names an MCP tool that the run loads. When a call needs approval, the CLI calls that tool instead of sending `can_use_tool` to the SDK host. The CLI waits for that server to connect, up to `MCP_TIMEOUT`, 30 s by default, before the first turn. The tool's input and output shapes are not described in the pages read here. Unconfirmed.
- `--permission-prompts host` (default): prompts go to the SDK host or the prompt tool. A run with no host and no prompt tool denies calls that need approval [DOC].
- `--permission-prompts none`: nothing is asked. Anything that would prompt is denied unless a `PermissionRequest` hook allows it, and the model is told that nobody can approve and not to retry. Rules and modes still decide first. `AskUserQuestion` is removed. Each denial appears as a `permission_denied` system message and in `result.permission_denials` [DOC]. Needs CLI 2.1.259 or later.
- Precedence: permission rules and `PermissionRequest` hooks, then mode, then prompts. Auto mode, and mods, can approve some calls [DOC].

### 5.5 Permission mode notes

- A `claude -p` run with no mode set starts in Manual mode from CLI 2.1.302 on [DOC].
- `dontAsk` denies anything that would prompt. Useful for locked-down CI.
- `--allow-dangerously-skip-permissions` makes bypass available without starting in it [DOC]. `--dangerously-skip-permissions` is an alias for `--permission-mode bypassPermissions` [DOC].
- `set_permission_mode` changes the mode mid-session [SRC].

## 6. Session lifecycle and transcripts

### 6.1 Getting the session id

- Read `session_id` from the first `system/init` line [LIVE]. Every later message carries it too.
- Or pre-assign it with `--session-id <uuid>` (must be a valid UUID) [DOC]. The SDK sends it as `--session-id=<uuid>` [SRC].
- The `result` line also carries `session_id` [LIVE].

### 6.2 Resume, continue, fork

| Need | Flag | Notes |
|---|---|---|
| Resume by id | `--resume <id>` or `--resume=<id>` | Works from any directory. The CLI searches the current project first, then other projects on the machine [DOC]. |
| Resume by name | `--resume <name>` | Matches a name set with `--name`/`-n` or `/rename`. |
| Resume by transcript path | `--resume /abs/path/<id>.jsonl` | [DOC] |
| Most recent in cwd | `--continue`/`-c` | `-p --continue` includes `-p`/SDK sessions. Interactive `--continue` skips them [DOC]. |
| New id, same history | `--fork-session` | With `--resume` or `--continue`. Writes a new transcript [DOC]. |
| Not persisted | `--no-session-persistence` (print only) or `CLAUDE_CODE_SKIP_PROMPT_HISTORY=1` | Session cannot be resumed [DOC]. |

What resume restores [DOC]: conversation, model, agent (`--agent`), permission mode (for terminal resumes and in some `-p` cases), an active goal, and unexpired session-scoped scheduled tasks.

What resume does not restore [DOC]: flags from the original launch, including `--mcp-config`, `--settings`, `--plugin-dir`, `--fallback-model`, `--add-dir`, and directories added with `/add-dir`. Pass them again.

Interrupted tool calls [DOC]: on resume, a tool that was running when the process died is marked as cut off. It is not rerun. Set `CLAUDE_CODE_RESUME_INTERRUPTED_TURN=1` to continue the interrupted turn instead.

Resuming a session that is running in the background [DOC]: with `-p` or output flags, Claude exits with status 1 and prints the `claude attach <id>` command. A prompt that starts with `/` or `!` is not sent. Use `--fork-session` to get a copy.

Concurrent writers [DOC]: two processes resuming the same session interleave messages into one transcript.

### 6.3 Where transcripts live

Path:

```
~/.claude/projects/<project-dir>/<session-id>.jsonl
```

`CLAUDE_CONFIG_DIR` replaces `~/.claude`. `CLAUDE_CODE_PROJECT_DIR_NAME` names the project dir, and needs `CLAUDE_CONFIG_DIR` too [DOC].

`<project-dir>` is the absolute cwd with every non-alphanumeric character replaced by `-` [LIVE]. Examples observed:

| cwd | directory |
|---|---|
| `/Users/jamiepond/projects/ClaudeCodeCpp` | `-Users-jamiepond-projects-ClaudeCodeCpp` |
| `/Users/jamiepond/.config` | `-Users-jamiepond--config` |
| `/private/tmp` | `-private-tmp` |

If the converted name exceeds 200 characters, it is truncated and a hash of the full path is appended [DOC].

Retention: transcripts age out after 30 days by default (`cleanupPeriodDays`). `claude purge [path]` deletes a project's transcripts and state [DOC].

Next to each `<session-id>.jsonl` there may be a directory with the same name. It holds subagent or auxiliary data. Contents not inspected.

Not a stable interface [DOC]: the JSONL format changes between versions. The notes in §6.4 are a snapshot from 2.1.310.

### 6.4 JSONL record format (snapshot from 2.1.310)

Each line is one JSON object. Records observed in a live transcript [LIVE]:

| `type` | Role |
|---|---|
| `user` | A user turn, or a tool result. |
| `assistant` | An assistant message (one content block per record, like stdout). |
| `attachment` | Hook results, file and context attachments. `attachment.type` e.g. `hook_success`. |
| `ai-title` | Generated title: `{"type":"ai-title","aiTitle":"…","sessionId":"…"}`. |
| `last-prompt` | `{"type":"last-prompt","leafUuid":"…","sessionId":"…"}`. The leaf of the conversation tree, used for resume. |
| `mode` | `{"type":"mode","mode":"normal","sessionId":"…"}` |
| `permission-mode` | `{"type":"permission-mode","permissionMode":"bypassPermissions","sessionId":"…"}` |
| `file-history-snapshot` | Checkpoint data for rewind: `messageId`, `snapshot{trackedFileBackups,timestamp}`, `isSnapshotUpdate`. |
| `atis-latch` | Internal flag. Ignore. |
| `api-request-shape`, `api-request-blob`, `api-request` | Records of the API request sent (system prompt, tools, messages, `params`). **These hold the full prompt text.** Treat transcripts as sensitive. |

User record fields [LIVE]: `parentUuid`, `isSidechain`, `promptId`, `type`, `message{role,content}`, `uuid`, `timestamp`, `toolUseResult` (tool-specific), `sourceToolAssistantUUID`, `permissionDecision{decision,source,reasonType}`, `session_id`, `userType`, `entrypoint` (`cli`), `cwd`, `sessionId`, `version`, `gitBranch`.

Tool result example [LIVE]:

```json
{"parentUuid":"…","isSidechain":false,"type":"user","message":{"role":"user","content":[{"type":"tool_result","tool_use_id":"toolu_01…","content":"[{'type': 'tool_reference', 'tool_name': 'Monitor'}]"}]},"uuid":"…","timestamp":"2026-10-26T19:20:45.097Z","toolUseResult":{"matches":["Monitor"],"query":"select:Monitor","total_deferred_tools":138},"sourceToolAssistantUUID":"…","permissionDecision":{"decision":"accept","source":"config","reasonType":"mode"},"session_id":"…","userType":"external","entrypoint":"cli","cwd":"/Users/jamiepond/projects/ClaudeCodeCpp","sessionId":"…","version":"2.1.310","gitBranch":"main"}
```

Records link by `uuid` and `parentUuid`, which form a tree. `isSidechain` marks subagent branches.

To list sessions without the CLI: enumerate `~/.claude/projects/*/*.jsonl`, read the first line with a `sessionId`, and take the last `ai-title` for a label. Verify the fields you need on your build before depending on them.

### 6.5 Live-process registry

`~/.claude/sessions/<pid>.json` [LIVE]. Written by each running interactive or background process:

```json
{"peerToken":"…","procStart":"Sun Oct 25 04:16:01 2026","pidDomain":"darwin"}
```

Each process also has a per-process key file in the same directory. It is secret material. Do not read or log it.

`claude agents --json` is the supported way to list live sessions (§7.2). Do not parse this directory.

## 7. Background sessions

### 7.1 `claude --bg` and `--exec`

Usage [DOC, LIVE]:

```
claude --bg "<prompt>"                    # Claude session in the background
claude --bg --name <name> "<prompt>"      # with a display name
claude --bg --exec '<shell command>'      # shell command as a PTY-backed background job, no model
```

Output [LIVE, `--bg --exec`; the first call after install also printed the first line]:

```
Starting background service…
backgrounded · b818d30b · echo hello-from-bg; sleep 3
  claude agents             list sessions
  claude attach b818d30b    open in this terminal
  claude logs b818d30b      show recent output
  claude stop b818d30b      stop this session
```

- `Starting background service…` appears when the supervisor is not running [DOC, LIVE].
- The second line is `backgrounded · <short-id> · <name>`. The short id is 8 lowercase hex characters. The name is the `--name` value. With `--exec` and no `--name`, the command text was shown [LIVE]. The docs say the name appears only with `--name` [DOC]. The live build showed it anyway for `--exec`.
- The full session UUID is the `sessionId` in `agents --json` and works with `--resume` [DOC, LIVE].
- `--bg` with `-p` is rejected before a session is created [DOC].
- In a folder that is not trusted, `--bg` refuses: `Workspace not trusted. Run \`claude\` in <dir> once and accept the trust prompt, then retry.` [LIVE]. The exit code was not captured.

Parsing the id: match `backgrounded · ([0-9a-f]{8}) · `. Or take the id from `agents --json`, which is more robust.

### 7.2 `claude agents`

`claude agents` (no flags) requires a TTY on stdout [LIVE]:

```
'claude agents' requires an interactive terminal (stdout is not a TTY) — use 'claude agents --json' for a machine-readable listing.
```

`claude agents --json` [LIVE]: prints a JSON array and exits. No TTY needed. Options: `--all` adds completed background sessions. `--cwd <path>` filters.

Interactive entry [LIVE]:

```json
{"pid":90316,"cwd":"/Users/…/journal/days/2026/10-Oct","kind":"interactive","startedAt":1792741503786,"sessionId":"df2df0c9-906e-4527-a1e4-3f35955fba90","name":"10-oct-e8","status":"idle"}
```

`status` is `busy` or `idle` [LIVE].

Background entry [LIVE, after `--bg --exec` finished]:

```json
{"id":"b818d30b","cwd":"/Users/jamiepond/projects/ClaudeCodeCpp","kind":"background","startedAt":1793042666110,"sessionId":"b818d30b-27c2-4a06-aba0-50d0d1506b5e","name":"echo hello-from-bg; sleep 3","state":"done"}
```

Fields [LIVE + DOC]:

| Field | Present | Meaning |
|---|---|---|
| `kind` | always | `interactive` or `background`. |
| `cwd` | always | |
| `startedAt` | always | Unix milliseconds. |
| `sessionId` | always | Full UUID. Works with `--resume`. |
| `name` | when set | Display name. The default is `<dir>-<2 chars>` for unnamed interactive sessions [DOC]. That default is not a resume handle. |
| `id` | background | 8-hex short id for `attach`, `logs`, `stop`, `rm`, `respawn`. Interactive entries have no `id` [LIVE]. |
| `state` | background | `working`, `blocked`, `done`, `failed`, `stopped` [DOC]. Observed `done`. |
| `pid`, `status` | while the process is alive | `status` is `busy`, `waiting` or `idle` [DOC]. |
| `waitingFor` | when `status` is `waiting` | `permission prompt`, `input needed`, `sandbox request`, `worker request`, `dialog open` [DOC]. |

Poll with `claude agents --json --all`. Read `state`, `status` and `waitingFor`. Do not parse `~/.claude/jobs/`.

### 7.3 `logs`, `attach`, `stop`/`kill`, `rm`, `respawn`

| Command | Verified output | Notes |
|---|---|---|
| `claude logs <id\|name>` | Prints the session's recent terminal output, raw. [LIVE: `hello-from-bg`] | Name lookup needs CLI 2.1.290 or later [DOC]. |
| `claude attach <id\|name>` | Not run. Opens the session in this terminal. Name lookup works only while the process runs [DOC]. | Detach with `←` on an empty prompt, `Ctrl+Z`, or `/exit`. Detaching never stops the session [DOC]. Needs a TTY. |
| `claude stop <id>` / `claude kill <id>` | `stopped <id>`, exit 0 [LIVE] | The conversation is kept. `attach` or `--resume` reopens it [DOC]. |
| `claude rm <id>` | `removed <id>`, exit 0 [LIVE] | Deletes the session list entry and its worktree when safe. Transcript stays on disk and remains resumable [DOC]. Flagged forms: `--discard-unpushed <commit>@<worktree-id>` (2.1.260+), `--force-remove-worktree <worktree-id>` (2.1.268+). Refusal messages give the exact values [DOC]. Usage text on bad args: `Usage: claude rm <id> [--discard-unpushed …] [--force-remove-worktree …]` [LIVE]. |
| `claude respawn [id]`, `claude respawn --all` | Not run. Restarts a stopped or running session so it runs the current CLI version. A session with a saved conversation resumes it [DOC]. | |

Daemon commands [DOC, not run]: `claude daemon status`, `claude daemon logs`, `claude daemon stop --any [--keep-workers]`.

### 7.4 On-disk state [LIVE listing, DOC]

| Path | Contents |
|---|---|
| `~/.claude/jobs/<id>/` | Per-session job dir. `CLAUDE_JOB_DIR` is set to it in the session [DOC]. Holds `state.json` (not a stable interface) and `tmp/` (removed with the session) [DOC]. |
| `~/.claude/daemon/roster.json` | Running background sessions, used to reconnect after a supervisor restart [DOC, LIVE listing]. |
| `~/.claude/daemon/` also has `pins.json`, `dispatch/`, `control.key` | Supervisor internals [LIVE listing]. `control.key` is secret. Do not read it. |
| `~/.claude/daemon.log` | Supervisor log [DOC]. |
| `~/.claude/daemon-auth-status.json` | Auth state for the supervisor [LIVE listing]. |
| `~/.claude/sessions/<pid>.json` | Live-process registry (§6.5). |

If `CLAUDE_CONFIG_DIR` is set, use it in place of `~/.claude` [DOC].

## 8. Process model for a wrapper

Minimal sequence for a streaming client [LIVE and SRC]:

1. Spawn `claude` with the §1.2 argv, `CLAUDECODE` removed (the SDK does this), and an env you control.
2. Write `initialize` (§3.3) on stdin. Read stdout until you get the `control_response` with the same `request_id`. Messages before it are startup hooks and `init`. Keep them.
3. Write user messages (§3.1). Read stdout until a `result` line. `result` ends the turn. Stdin stays open.
4. Handle inbound `control_request` lines at any time: answer `can_use_tool`, `hook_callback`, `mcp_message`. On `control_cancel_request`, abort that handler and send no reply.
5. To stop a turn: send `interrupt` (§3.2). You get a `result`. Or send SIGINT [DOC]. SIGTERM ends the process with exit 143 without a result (§9).
6. To end: close stdin. Wait for the process to exit.

Stdin close is the normal end of a streaming session. Keep the write side open until the session is done. Closing stdin before `result` drops the in-flight turn [DOC: the run waits for background work only after stdin closes].

Background work [DOC]: after stdin closes, a `-p` run waits for background commands, subagents, workflows and Monitor watches, up to `CLAUDE_CODE_PRINT_BG_WAIT_CEILING_MS` (default 10 minutes). Set it to `0` to wait without a cap.

Piped stdin cap [DOC]: 10 MB. Larger input must be written to a file and referenced.

## 9. Exit codes

| Situation | Exit | Output | Verified |
|---|---|---|---|
| Normal completion | `0` | `result` line, `subtype:"success"`, `is_error:false` | LIVE (Samples A and B, stdin array form) |
| Unknown flag | `1` | stderr: `error: unknown option '--no-such-flag'` | LIVE |
| `-p` with no prompt and no stdin | `1` | stderr: `Error: Input must be provided either through stdin or as a prompt argument when using --print` | LIVE |
| `--max-budget-usd` reached | `1` | stdout result, `subtype:"error_max_budget_usd"`, `is_error:true`, `terminal_reason:"budget_exhausted"` | LIVE |
| Invalid API key (401) | `1` | stdout result, `subtype:"success"`, `is_error:true`, `api_error_status:401`, `result:"Invalid API key · Fix external API key"` | LIVE |
| `--max-turns` reached | non-zero per docs | stdout result, `subtype:"error_max_turns"` | DOC, BIN. Exit not run. |
| Invalid `--json-schema` | non-zero | stderr: `Error: --json-schema is not a valid JSON Schema` plus validator output | DOC |
| `--bg` in an untrusted folder | refused | stdout: `Workspace not trusted. …` | LIVE message. Exit code not captured. |
| `claude agents` with stdout not a TTY | not captured | stderr message (§7.2) | LIVE message. Exit code not captured. |
| SIGTERM during `-p` | `143` | Turn left unfinished, no result for it. Runs `SessionEnd` hooks. Kills the process tree of any running Bash. | DOC |
| SIGINT during `-p` | turn is interrupted | Interrupt behaves like the `interrupt` control request [DOC]. Final exit code not captured. | DOC |
| Stdin over 10 MB | non-zero | error | DOC |
| Auth missing, no key | `1` expected | not run | DOC states non-zero |

Two things a wrapper must handle beyond the exit code:

- **Exit 0 does not mean success.** Read `result.is_error` and `subtype` from the last `result` line. Exit status alone does not tell you whether the run succeeded. Parse the last `result` line.
- **Errors can go to stdout as a `result`, or to stderr before any output.** Argument and input errors are on stderr. Runtime failures are on stdout as `result`. Read both.

Also seen on stderr [LIVE]:

- `Warning: no stdin data received in 3s, proceeding without it. If piping from a slow command, redirect stdin explicitly: < /dev/null to skip, or wait longer.` This happens when stdin is open but silent, and it is harmless. Redirect stdin in a wrapper.
- `⚠ claude.ai connectors are disabled because ANTHROPIC_API_KEY or another auth source is set and takes precedence over your claude.ai login · Unset it to load your organization's connectors` [LIVE]. Appears when `ANTHROPIC_API_KEY` is set.

## 10. Environment variables a wrapper must handle

### 10.1 Nesting and identity

| Variable | Effect | Source |
|---|---|---|
| `CLAUDECODE=1` | Set in every process Claude Code spawns, including Bash, hooks, and status lines. A wrapper started from inside a Claude Code session sees it. The SDK removes it from the child env [SRC]. Remove it yourself or spawn with a clean env. | [DOC], [LIVE]: set in the shell where this doc was written. |
| `CLAUDE_CODE_CHILD_SESSION=1` | Set only when Claude Code launched the subprocess. Nested interactive sessions are then excluded from `--resume` and `--continue`. | [DOC], [LIVE] set in this shell. |
| `CLAUDE_CODE_FORCE_SESSION_PERSISTENCE=1` | Keeps transcripts and `agents` registration even when nested [DOC]. Set it if your wrapper runs inside Claude Code and must be resumable. | [DOC] |
| `CLAUDE_CODE_ENTRYPOINT` | `sdk-py` from the Python SDK, `cli` for the CLI [SRC, LIVE]. The SDK sets `sdk-py`. A custom value such as `sdk-cpp` is likely fine, but its effect on behavior is untested. | [SRC], [LIVE] |
| `CLAUDE_CODE_SESSION_ID`, `CLAUDE_CODE_SESSION_ATTENDED`, `CLAUDE_CODE_MESSAGING_SOCKET`, `CLAUDE_CODE_MESSAGING_TOKEN`, `CLAUDE_CODE_EXECPATH`, `CLAUDE_PID`, `CLAUDE_EFFORT`, `CLAUDE_CODE_SUBAGENT_MODEL` | Set in this shell. Purpose inferred from names, not documented. | [LIVE] names only |

### 10.2 Auth

| Variable | Effect | Source |
|---|---|---|
| `ANTHROPIC_API_KEY` | Sent as `X-Api-Key`. Used instead of the subscription login, even when logged in. In `-p` mode it is always used when present. `apiKeySource` in `init` reflects this. Disables claude.ai connectors (§9). | [DOC], [LIVE] |
| `CLAUDE_CODE_OAUTH_TOKEN` | OAuth token, an alternative to `/login` for automation. | [DOC] |
| `--bare` (flag) | Never reads OAuth credentials or the keychain. Set `ANTHROPIC_API_KEY` or an `apiKeyHelper` [DOC]. | [DOC] |

### 10.3 Config and data locations

| Variable | Effect | Source |
|---|---|---|
| `CLAUDE_CONFIG_DIR` | Replaces `~/.claude`. Project and local settings cannot set it. Use it for per-tenant isolation. | [DOC] |
| `CLAUDE_CODE_PROJECT_DIR_NAME` | Fixed project dir name under `CLAUDE_CONFIG_DIR`. Ignored unless `CLAUDE_CONFIG_DIR` is set. CLI 2.1.234 or later. | [DOC] |
| `CLAUDE_CODE_SKIP_PROMPT_HISTORY` | No transcript writes in any mode. Same as `--no-session-persistence` for `-p`. | [DOC] |
| `CLAUDE_CODE_TRANSCRIPT_LOCAL_GC` | Limits transcript file growth for `-p` and SDK sessions. | [DOC] |
| `CLAUDE_JOB_DIR` | Set to `~/.claude/jobs/<id>` for background sessions. | [DOC], [BIN] |

### 10.4 Behavior and telemetry

| Variable | Effect | Source |
|---|---|---|
| `DO_NOT_TRACK` | Disables feedback surveys. | [DOC] (text), [BIN] |
| `CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC` | Any non-empty value disables telemetry, error reporting, auto-updates and feature-flag fetching. | [DOC], [BIN] |
| `CLAUDE_CODE_DISABLE_FEEDBACK_SURVEY=1` | Disables the satisfaction survey. | [DOC] |
| `CLAUDE_CODE_SIMPLE`, `CLAUDE_CODE_SAFE_MODE` | Present in the binary. Behavior not confirmed. `--safe-mode` (CLI flag) starts with customizations disabled [DOC]. | [BIN] only |
| `CLAUDE_CODE_RESUME_INTERRUPTED_TURN=1` | Continue an interrupted turn on resume. | [DOC], [BIN] |
| `CLAUDE_CODE_PRINT_BG_WAIT_CEILING_MS` | Cap on waiting for background work after stdin closes. `0` means no cap. Default 10 minutes. | [DOC], [BIN] |
| `CLAUDE_CODE_EXIT_AFTER_STOP_DELAY` | Present in the binary. Behavior not confirmed. | [BIN] |
| `CLAUDE_CODE_SYNC_PLUGIN_INSTALL` | Emits `plugin_install` events before the first turn. | [DOC] |
| `CLAUDE_CODE_FORWARD_SUBAGENT_TEXT` | Same as `--forward-subagent-text`. | [DOC] |
| `MCP_TIMEOUT` | MCP startup timeout, 30 s by default. | [DOC] |

### 10.5 Terminal and color

| Variable | Effect | Source |
|---|---|---|
| `TERM` | Named in docs only in the `CLAUDE_CODE_BS_AS_CTRL_BACKSPACE` text (`TERM=cygwin` changes Windows Backspace detection). Otherwise not documented. | [DOC] (partial) |
| `FORCE_COLOR`, `NO_COLOR` | Present in the binary. Standard conventions. Not runtime-tested. | [BIN] |
| `CI` | Present in the binary. Effect on the interactive UI not tested. | [BIN] |
| `TERM_PROGRAM` | Present in the binary. | [BIN] |
| `CLAUDE_CODE_DISABLE_ALTERNATE_SCREEN=1` | Classic main-screen renderer instead of fullscreen. Use this for a wrapper that renders its own screen. | [DOC] |
| `CLAUDE_CODE_NO_FLICKER=1` | Fullscreen rendering. | [DOC] |
| `CLAUDE_CODE_DISABLE_MOUSE=1`, `CLAUDE_CODE_DISABLE_MOUSE_CLICKS=1` | Turn off mouse tracking or click handling. | [DOC] |
| `CLAUDE_CODE_NATIVE_CURSOR=1`, `CLAUDE_CODE_ACCESSIBILITY=1` | Show the native cursor. | [DOC] |
| `CLAUDE_CODE_FORCE_SYNC_OUTPUT=1` | Force DEC 2026 synchronized output. | [DOC] |
| `CLAUDE_CODE_NONBLOCKING_STDOUT=1` | Stop a stalled terminal from freezing the CLI. | [DOC] |
| `CLAUDE_CODE_BS_AS_CTRL_BACKSPACE` | Backspace byte `0x08` means plain Backspace (0) or Ctrl+Backspace (1). | [DOC] |

Environment variables that tell `claude` to run in print mode: none exists. Print mode comes from `-p`.

## 11. Interactive TTY behaviour

A PTY host has to reproduce what the interactive TUI expects. These points are partly confirmed. The TUI itself was not run, as instructed. Anything that depends on runtime timing is listed as unconfirmed.

**What `claude` checks [LIVE].** `claude -p` works with stdin and stdout not a TTY (all probes above). `claude agents` refuses to run without a TTY on stdout (§7.2). Print mode needs a prompt or stdin. The binary references `isTTY` about 190 times [BIN], so the TUI checks TTY-ness on both streams. The exact branch logic is not confirmed.

**Terminal queries it sends [BIN].** These byte sequences appear in the binary. Presence means the code can emit them. Timing is not confirmed.

| Query or mode | Bytes | In binary |
|---|---|---|
| Primary device attributes (DA1) | `ESC [ c` | yes |
| Cursor position report (CPR) | `ESC [ 6 n` | yes |
| Mouse tracking enable | `ESC [ ? 1000 h`, SGR mode `ESC [ ? 1006 h` | yes |
| Synchronized output (DEC 2026) | `ESC [ ? 2026 h` | yes |
| Alternate screen | `ESC [ ? 1049 h` | yes |
| Kitty keyboard protocol query or push | `ESC [ ? u`, `ESC [ > 1 u` | not found as literal bytes. May be built at runtime. |
| Bracketed paste enable | `ESC [ ? 2004 h` | not found as literal bytes. |
| Focus reporting | `ESC [ ? 1004 h` | not found as literal bytes. |
| XTVERSION | `ESC [ > 0 q` | not found as literal bytes. |
| DECRQM for 2026 | `ESC [ ? 2026 $ p` | not found as literal bytes. |

A wrapper should answer DA1 and CPR, because the TUI relies on them. Reply to DA1 with a standard VT response and to CPR with `ESC [ row ; col R`. Whether the TUI blocks waiting for them is not confirmed.

**Signals [BIN].** These names appear: `SIGWINCH`, `SIGINT`, `SIGTERM`, `SIGHUP`, `SIGTSTP`, `SIGCONT`.

- `SIGWINCH`: the TUI handles resize. Send it after every window size change. It is the standard way to deliver new dimensions, so set the PTY size with `TIOCSWINSZ` first.
- `SIGINT`: interrupts the current turn in `-p` mode [DOC], and in the TUI it is Ctrl+C.
- `SIGTERM`: in `-p` mode it exits with `143`, runs `SessionEnd` hooks, kills Bash process trees, records nothing for the unfinished turn [DOC].
- `SIGHUP`: named in the binary. Terminal-hangup behavior not confirmed. Expect the TUI to exit when the PTY closes.
- `SIGTSTP`, `SIGCONT`: job control. Not confirmed.

Exit code propagation from the TUI is not confirmed. In `-p` the exit code is the process exit code (§9).

**Fullscreen and renderer switches** [DOC]: `CLAUDE_CODE_DISABLE_ALTERNATE_SCREEN=1` for the main-screen renderer. `CLAUDE_CODE_NO_FLICKER=1` for fullscreen. `--ax-screen-reader` for flat text with no decorative borders or animation.

## 12. Not confirmed

Message types and fields the brief named but I could not confirm against live output or source:

- `control_response` payloads for `interrupt`, `set_permission_mode`, `set_model`, `rewind_files`, `mcp_reconnect`, `mcp_toggle`, `stop_task`. Request shapes are from the SDK source. Replies were not captured.
- `set_max_thinking_tokens`, `reload_plugins`, `apply_flag_settings`, `get_settings`, `mcp_set_servers`, `generate_session_title`, `seed_read_state`, `end_session`. Names are in the binary. Payloads are unknown.
- `elicitation` (inbound request). Name in the binary and the docs. Payload unknown. The SDK 0.2.174 does not handle it.
- `prompt_suggestion` payload. Opt-in and not run.
- `tool_progress`, `tool_use_summary`, `auth_status`, `keep_alive`, `elicitation_complete`. Names in the binary. Payloads unknown.
- `permission_denied` system payload. Named in docs and binary.
- `compact_boundary`, `task_started`, `task_progress`, `task_updated`, `task_notification`, `files_persisted`, `session_state_changed`, `local_command_output`, `mirror_error`, `api_retry`, `plugin_install`. Names in binary or docs. Payloads only partly known.
- `user` `tool_result` as it appears on stdout, including whether `toolUseResult` is emitted there. Confirmed only in the transcript.
- `result` `structured_output` (needs `--json-schema`, not run).
- The `tool_result` content shape for real tool calls. Only a `tool_reference` example was captured.
- Image input blocks on stdin. The format is the standard Anthropic image block. Not sent live here.
- `--permission-prompt-tool` contract: input and output of the prompt tool. Not run.
- `--permission-prompts none`: `permission_denied` emission. Not run.
- `--max-turns` exit code. Not run.
- `claude agents` exit code without a TTY. Not captured.
- `claude attach`, `claude respawn`, `claude daemon *`. Not run.
- Exit code for `SIGINT` in `-p` mode, and for the TUI on any signal. Not run.
- Whether `initialize` returns more keys on other builds. Treat unknown keys as ignorable.
- Transcript record format on fields not seen here, and what `<session-id>/` subdirectories contain.
- Behavior of `TERM`, `FORCE_COLOR`, `NO_COLOR`, `CI`, `CLAUDE_CODE_SIMPLE`, `CLAUDE_CODE_SAFE_MODE`, `CLAUDE_CODE_EXIT_AFTER_STOP_DELAY`. Names only.
- Whether the TUI blocks on DA1 or CPR replies. Not run, as instructed.

## 13. Discrepancies: docs vs. live CLI, and SDK vs. your assumptions

- **API failures are `subtype:"success"`, `is_error:true`** [LIVE]. Docs describe a failing run as an error result. Check `is_error` and `api_error_status`.
- **Background `--bg` name.** Docs say the name appears only with `--name`. The live build showed the command as the name when `--exec` was used [LIVE].
- **`claude agents --json` for interactive sessions has no `id`.** Docs list `id` for background sessions only. Live matches [LIVE].
- **`--prompt-suggestions`**, not `--prompt-suggestion`. The help text says the plural [DOC].
- **`initialize` has no `sdkMcpServers` or `systemPrompt`** in the SDK 0.2.174 source [SRC]. SDK MCP servers are `--mcp-config` entries with `type:"sdk"`, and calls arrive as `mcp_message`. System prompt is a CLI flag.
- **`elicitation` is not handled by the Python SDK host** [SRC], and the binary sends it [BIN]. Plan for it.
- **SDK `control_request` ids** are `req_<n>_<hex>`. Any unique string works.
- **`mcp_reconnect` and `mcp_toggle` use `serverName` (camelCase), but `stop_task`, `rewind_files` and `mcp_message` use snake_case** [SRC].
- **`CLAUDE_CODE_ENTRYPOINT`** is `sdk-py` for the SDK and `cli` for the CLI [SRC, LIVE]. Set your own value if you want the CLI to know you are not the CLI.
- **Budget check runs after an API call.** `--max-budget-usd` with a tiny value still makes one call [LIVE].
- **Prompt given, stdin open but silent**: `claude -p "…"` waited 3 seconds, then ran and printed `Warning: no stdin data received in 3s`. Redirect stdin (`< /dev/null`) or close it in a wrapper [LIVE].
- **`claude` on PATH is a shell function in some shells.** The real binary in this environment is `/Users/jamiepond/.local/bin/claude` [LIVE]. Spawn that path directly, not the name, from a wrapper.

## 14. Verification log

Commands run against 2.1.310 on 2026-10-26, all with `--model haiku` or with no model call. None started the TUI.

| Command | Result |
|---|---|
| `claude --version` | `2.1.310 (Claude Code)` |
| `claude -p --output-format stream-json --verbose --include-partial-messages --model haiku "Reply with exactly the word hello"` | Sample A. Exit 0. |
| `echo '{"type":"user",…}' \| claude -p --input-format stream-json --output-format stream-json --verbose --model haiku` | Sample B. Exit 0. |
| `echo '{"type":"user","message":{"content":[{"type":"text",…}]}}' \| claude -p …` | Array-content form, exit 0. |
| `echo '{"type":"control_request","request_id":"probe-1","request":{"subtype":"initialize"}}' \| claude -p …` | `control_response` success with `commands` and the full key list in §3.2. |
| Same, with `mcp_status` and `get_context_usage` | Both succeeded. Keys in §3.2. |
| `claude --no-such-flag` | stderr error, exit 1. |
| `claude -p --max-budget-usd 0.000001 --output-format json …` | `error_max_budget_usd`, exit 1. |
| `ANTHROPIC_API_KEY=sk-ant-bogus-000 claude -p …` | `success`, `is_error:true`, 401, exit 1. |
| `claude -p </dev/null` | stderr: input must be provided, exit 1. |
| `claude agents --help` | Printed help. Options include `--json` (for scripting, no TTY needed) and `--all`. |
| `claude agents` (stdout not a TTY) | stderr: requires an interactive terminal. |
| `claude agents --json --all` | Array, shape in §7.2. |
| `claude --bg --exec 'echo hello-from-bg; sleep 3'` in a trusted folder | `backgrounded · b818d30b …`. |
| `claude agents --json`, `claude logs b818d30b`, `claude stop`, `claude rm` | Shapes and outputs in §7.2 and §7.3. |
| `ls ~/.claude/projects \| head` | Encoded cwd directories, e.g. `-Users-jamiepond--config`. |
| `ls ~/.claude/` | Layout in §7.4. |
| Reads of the Python SDK 0.2.174 source (from the PyPI wheel, not installed or executed) | Source of all `[SRC]` tags. |
| `strings` and byte scans of the CLI binary | Names in `[BIN]` tags. Not executed. |

## 15. Watching and driving a session that runs in a terminal

Run against 2.1.332 on 2026-11-28 with `--model haiku`, from a terminal claude started in a private tmux session (`claude --model haiku --permission-mode manual`) and asked to run `touch probe-file-created-by-tui`.

**A second program can watch it live, read-only.** [LIVE]

- `~/.claude/sessions/<pid>.json` is rewritten as the session changes: `{"pid","sessionId","cwd","kind":"interactive","entrypoint":"cli","status","waitingFor","tmux","messagingSocketPath","name","updatedAt","statusUpdatedAt",…}`. `status` was `idle`, then `waiting` with `waitingFor:"permission prompt"` while the prompt was on screen; the binary also has `busy` and the `waitingFor` values `input needed`, `worker request`, `sandbox request` and `dialog open` [BIN]. The file goes when the process exits. A headless `claude -p` registers too, with `kind:"interactive"` and `entrypoint:"sdk-cli"`, so `entrypoint` is what tells a terminal UI apart.
- The transcript (§6.3) is appended as the turn runs: the prompt record, then the assistant `tool_use` record, were on disk while the permission prompt was still waiting.

**It cannot be sent a prompt or a permission answer by another program.** [LIVE]

- `claude -p --resume <id> "…"` while the terminal claude was waiting ran as a second, independent process on the same session id. It answered, cost $0.0097, and appended its own user and assistant records to the same transcript, along with an `interrupted` tool result for the terminal's pending call. The terminal kept showing its permission prompt. Two writers interleave one transcript (§6.2), so this corrupts the conversation rather than driving it.
- The messaging socket (`messagingSocketPath`, `/tmp/cc-socks/<pid>.sock`, authenticated by the `<pid>.<hash>.key` file beside the registry entry) is claude's cross-session messaging. A headless claude's `SendMessage` tool reached the terminal session ("in that session's inbox, not yet read"). The message waited until the terminal turn ended, then arrived as a user record with `origin:{"kind":"peer"}`, wrapped in `<cross-session-message from=… from-name=…>` and labelled "not typed by your user". The terminal claude told the user it had not acted on it and that the peer's request "doesn't count as your approval for anything". It answers no permission prompt and is not a user prompt.
- The background family (§7) gives a terminal byte stream through `attach`, not structured input, and only for sessions started with `--bg`.

**What a phone UI can do, then.** Drive sessions a host starts or resumes headless (§3, §5); show terminal sessions read-only from the registry and the transcript, including that one is waiting on a permission prompt; and hand a terminal session over by stopping its claude and resuming it headless, which `takeOverInteractiveSession` and `takeOverBackgroundSession` in `Background.h` do. Typing into the pane itself works only for the program that owns the pane's pseudo-terminal (for CowTerm, its own pane), and is terminal input, not protocol.
