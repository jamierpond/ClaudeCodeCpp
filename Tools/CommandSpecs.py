# The claude command surface, transcribed from `claude --help` and every
# subcommand's help (claude 2.1.310). GenerateCommands.py turns it into
# Lib/ClaudeCLI/Commands.h and CommandTables.cpp; edit here, then regenerate.
#
# Option kinds:
#   flag            bool
#   value           std::optional<std::string>        --x <v>
#   choice:E        std::optional<E>                  --x <v> from a fixed set
#   optional        FlagWithOptionalValue<std::string> --x [v]
#   optionalChoice:E FlagWithOptionalValue<E>          --x [v] from a fixed set
#   attached        FlagWithOptionalValue<std::string> --x or --x=<v>
#   variadic        std::vector<std::string>          --x <v...>
#   repeatable      std::vector<std::string>          --x <v>, given again for more
#   negatable       std::optional<bool>               --x / --no-x
# Positional kinds: single, choice:E, rest

HELP = ("help", "flag", ["--help", "-h"])

def command(name, path, aliases=(), commander=True, options=(), positionals=(), help=True):
    opts = list(options)
    if help:
        opts.append(HELP)
    opts.sort(key=lambda o: o[2][0].lstrip("-").lower() if o[1] != "negatable" else o[2][0].lstrip("-").lower())
    return dict(name=name, path=path, aliases=list(aliases), commander=commander,
                options=opts, positionals=list(positionals))

SESSION = command("SessionCommand", [], options=[
    ("addDirectories", "variadic", ["--add-dir"]),
    ("agent", "value", ["--agent"]),
    ("agents", "value", ["--agents"]),
    ("allowDangerouslySkipPermissions", "flag", ["--allow-dangerously-skip-permissions"]),
    ("allowedTools", "variadic", ["--allowedTools", "--allowed-tools"]),
    ("appendSystemPrompt", "value", ["--append-system-prompt"]),
    ("appendSystemPromptFile", "value", ["--append-system-prompt-file"]),
    ("autocompact", "value", ["--autocompact"]),
    ("axScreenReader", "flag", ["--ax-screen-reader"]),
    ("background", "flag", ["--bg", "--background"]),
    ("bare", "flag", ["--bare"]),
    ("betas", "variadic", ["--betas"]),
    ("brief", "flag", ["--brief"]),
    ("chrome", "negatable", ["--chrome", "--no-chrome"]),
    ("cloud", "optional", ["--cloud"]),
    ("continueConversation", "flag", ["--continue", "-c"]),
    ("dangerouslySkipPermissions", "flag", ["--dangerously-skip-permissions"]),
    ("debug", "optional", ["--debug", "-d"]),
    ("debugFile", "value", ["--debug-file"]),
    ("desktop", "flag", ["--desktop"]),
    ("disableSlashCommands", "flag", ["--disable-slash-commands"]),
    ("disallowedTools", "variadic", ["--disallowedTools", "--disallowed-tools"]),
    ("effort", "choice:EffortLevel", ["--effort"]),
    ("environment", "value", ["--environment"]),
    ("execCommand", "value", ["--exec"]),
    ("excludeDynamicSystemPromptSections", "flag", ["--exclude-dynamic-system-prompt-sections"]),
    ("fallbackModel", "value", ["--fallback-model"]),
    ("files", "variadic", ["--file"]),
    ("forkSession", "flag", ["--fork-session"]),
    ("forwardSubagentText", "flag", ["--forward-subagent-text"]),
    ("fromPullRequest", "optional", ["--from-pr"]),
    ("ide", "flag", ["--ide"]),
    ("includeHookEvents", "flag", ["--include-hook-events"]),
    ("includePartialMessages", "flag", ["--include-partial-messages"]),
    ("inputFormat", "choice:InputFormat", ["--input-format"]),
    ("jsonSchema", "value", ["--json-schema"]),
    ("maxBudgetUsd", "value", ["--max-budget-usd"]),
    ("maxTurns", "value", ["--max-turns"]),
    ("mcpConfigs", "variadic", ["--mcp-config"]),
    ("model", "value", ["--model"]),
    ("name", "value", ["--name", "-n"]),
    ("noSessionPersistence", "flag", ["--no-session-persistence"]),
    ("outputFormat", "choice:OutputFormat", ["--output-format"]),
    ("permissionMode", "choice:PermissionMode", ["--permission-mode"]),
    ("permissionPrompts", "choice:PermissionPromptTarget", ["--permission-prompts"]),
    ("permissionPromptTool", "value", ["--permission-prompt-tool"]),
    ("pluginDirectories", "repeatable", ["--plugin-dir"]),
    ("pluginUrls", "repeatable", ["--plugin-url"]),
    ("print", "flag", ["--print", "-p"]),
    ("promptSuggestions", "optionalChoice:PromptSuggestionsChoice", ["--prompt-suggestions"]),
    ("remoteControl", "optional", ["--remote-control"]),
    ("remoteControlSessionNamePrefix", "value", ["--remote-control-session-name-prefix"]),
    ("replayUserMessages", "flag", ["--replay-user-messages"]),
    ("restricted", "flag", ["--restricted"]),
    ("resume", "optional", ["--resume", "-r"]),
    ("resumeSessionAt", "value", ["--resume-session-at"]),
    ("safeMode", "flag", ["--safe-mode"]),
    ("sessionId", "value", ["--session-id"]),
    ("settingSources", "value", ["--setting-sources"]),
    ("settings", "value", ["--settings"]),
    ("strictMcpConfig", "flag", ["--strict-mcp-config"]),
    ("systemPrompt", "value", ["--system-prompt"]),
    ("systemPromptFile", "value", ["--system-prompt-file"]),
    ("systemPromptSnapshot", "choice:SystemPromptSnapshot", ["--system-prompt-snapshot"]),
    ("teleport", "optional", ["--teleport"]),
    ("tmux", "attached", ["--tmux"]),
    ("tools", "variadic", ["--tools"]),
    ("verbose", "flag", ["--verbose"]),
    ("version", "flag", ["--version", "-v"]),
    ("worktree", "optional", ["--worktree", "-w"]),
], positionals=[("prompt", "single")])

AGENTS = command("AgentsCommand", ["agents"], options=[
    ("addDirectories", "repeatable", ["--add-dir"]),
    ("agent", "value", ["--agent"]),
    ("all", "flag", ["--all"]),
    ("allowDangerouslySkipPermissions", "flag", ["--allow-dangerously-skip-permissions"]),
    ("workingDirectory", "value", ["--cwd"]),
    ("dangerouslySkipPermissions", "flag", ["--dangerously-skip-permissions"]),
    ("effort", "choice:EffortLevel", ["--effort"]),
    ("json", "flag", ["--json"]),
    ("mcpConfigs", "repeatable", ["--mcp-config"]),
    ("model", "value", ["--model"]),
    ("permissionMode", "choice:PermissionMode", ["--permission-mode"]),
    ("pluginDirectories", "repeatable", ["--plugin-dir"]),
    ("restricted", "flag", ["--restricted"]),
    ("settingSources", "value", ["--setting-sources"]),
    ("settings", "value", ["--settings"]),
    ("strictMcpConfig", "flag", ["--strict-mcp-config"]),
])

# attach, logs, respawn, rm and stop parse their own argv, not through
# commander: `--` is an unknown option there and -h is not help.
ATTACH = command("AttachCommand", ["attach"], commander=False,
                 options=[("help", "flag", ["--help"])], help=False,
                 positionals=[("target", "single")])
LOGS = command("LogsCommand", ["logs"], commander=False,
               options=[("help", "flag", ["--help"])], help=False,
               positionals=[("target", "single")])
RESPAWN = command("RespawnCommand", ["respawn"], commander=False,
                  options=[("all", "flag", ["--all"]), ("help", "flag", ["--help"])],
                  help=False, positionals=[("target", "single")])
REMOVE = command("RemoveCommand", ["rm"], commander=False, options=[
    ("discardUnpushed", "value", ["--discard-unpushed"]),
    ("forceRemoveWorktree", "value", ["--force-remove-worktree"]),
    ("help", "flag", ["--help"]),
], help=False, positionals=[("target", "single")])
STOP = command("StopCommand", ["stop"], aliases=["kill"], commander=False,
               options=[("help", "flag", ["--help"])], help=False,
               positionals=[("target", "single")])

# Hidden from `claude --help`; its own usage is `claude daemon --help`.
DAEMON = command("DaemonCommand", ["daemon"], commander=False, options=[
    ("any", "flag", ["--any"]),
    ("keepWorkers", "flag", ["--keep-workers"]),
    ("jsonPath", "value", ["--json-path"]),
    ("logFile", "value", ["--log-file"]),
], positionals=[("subcommand", "single"), ("argument", "single")])

AUTH_LOGIN = command("AuthLoginCommand", ["auth", "login"], options=[
    ("claudeai", "flag", ["--claudeai"]),
    ("console", "flag", ["--console"]),
    ("email", "value", ["--email"]),
    ("sso", "flag", ["--sso"]),
])
AUTH_LOGOUT = command("AuthLogoutCommand", ["auth", "logout"])
AUTH_STATUS = command("AuthStatusCommand", ["auth", "status"], options=[
    ("json", "flag", ["--json"]),
    ("text", "flag", ["--text"]),
])

AUTO_CONFIG = command("AutoModeConfigCommand", ["auto-mode", "config"])
AUTO_CRITIQUE = command("AutoModeCritiqueCommand", ["auto-mode", "critique"],
                        options=[("model", "value", ["--model"])])
AUTO_DEFAULTS = command("AutoModeDefaultsCommand", ["auto-mode", "defaults"],
                        options=[("label", "value", ["--label"])])
AUTO_RESET = command("AutoModeResetCommand", ["auto-mode", "reset"],
                     options=[("yes", "flag", ["--yes", "-y"])])

DOCTOR = command("DoctorCommand", ["doctor"])
GATEWAY = command("GatewayCommand", ["gateway"], options=[("config", "value", ["--config"])])
IMPORT = command("ImportCommand", ["import"], options=[
    ("dryRun", "flag", ["--dry-run"]),
    ("yes", "attached", ["--yes"]),
], positionals=[("source", "choice:ImportSource")])
INSTALL = command("InstallCommand", ["install"], options=[("force", "flag", ["--force"])],
                  positionals=[("target", "single")])
SETUP_TOKEN = command("SetupTokenCommand", ["setup-token"])
UPDATE = command("UpdateCommand", ["update"], aliases=["upgrade"])
PURGE = command("PurgeCommand", ["purge"], options=[
    ("all", "flag", ["--all"]),
    ("dryRun", "flag", ["--dry-run"]),
    ("interactive", "flag", ["--interactive", "-i"]),
    ("yes", "flag", ["--yes", "-y"]),
], positionals=[("path", "single")])
ULTRAREVIEW = command("UltrareviewCommand", ["ultrareview"], options=[
    ("json", "flag", ["--json"]),
    ("post", "negatable", ["--post", "--no-post"]),
    ("timeoutMinutes", "value", ["--timeout"]),
    ("trustWorkspace", "flag", ["--trust-workspace"]),
], positionals=[("target", "single")])

SCOPE = ("scope", "choice:ConfigurationScope", ["--scope", "-s"])
MCP_ADD = command("McpAddCommand", ["mcp", "add"], options=[
    ("callbackPort", "value", ["--callback-port"]),
    ("clientId", "value", ["--client-id"]),
    ("clientSecret", "flag", ["--client-secret"]),
    ("environment", "variadic", ["--env", "-e"]),
    ("headers", "variadic", ["--header", "-H"]),
    SCOPE,
    ("transport", "choice:McpTransport", ["--transport", "-t"]),
], positionals=[("name", "single"), ("commandOrUrl", "single"), ("arguments", "rest")])
MCP_ADD_DESKTOP = command("McpAddFromClaudeDesktopCommand", ["mcp", "add-from-claude-desktop"],
                          options=[SCOPE])
MCP_ADD_JSON = command("McpAddJsonCommand", ["mcp", "add-json"], options=[
    ("clientSecret", "flag", ["--client-secret"]), SCOPE,
], positionals=[("name", "single"), ("json", "single")])
MCP_GET = command("McpGetCommand", ["mcp", "get"], positionals=[("name", "single")])
MCP_LIST = command("McpListCommand", ["mcp", "list"])
MCP_LOGIN = command("McpLoginCommand", ["mcp", "login"],
                    options=[("noBrowser", "flag", ["--no-browser"])],
                    positionals=[("name", "single")])
MCP_LOGOUT = command("McpLogoutCommand", ["mcp", "logout"], positionals=[("name", "single")])
MCP_REMOVE = command("McpRemoveCommand", ["mcp", "remove"], options=[SCOPE],
                     positionals=[("name", "single")])
MCP_RESET = command("McpResetProjectChoicesCommand", ["mcp", "reset-project-choices"])
MCP_SERVE = command("McpServeCommand", ["mcp", "serve"], options=[
    ("debug", "flag", ["--debug", "-d"]),
    ("verbose", "flag", ["--verbose"]),
])

PLUGIN_SCOPE = ("scope", "choice:PluginScope", ["--scope", "-s"])
JSON = ("json", "flag", ["--json"])
PLUGIN_CONFIGURE = command("PluginConfigureCommand", ["plugin", "configure"], options=[
    JSON, ("valuesFromStandardInput", "flag", ["--values-stdin"]),
], positionals=[("plugin", "single")])
PLUGIN_DETAILS = command("PluginDetailsCommand", ["plugin", "details"],
                         positionals=[("name", "single")])
PLUGIN_DISABLE = command("PluginDisableCommand", ["plugin", "disable"], options=[
    ("all", "flag", ["--all", "-a"]), JSON, PLUGIN_SCOPE,
], positionals=[("plugin", "single")])
PLUGIN_ENABLE = command("PluginEnableCommand", ["plugin", "enable"], options=[JSON, PLUGIN_SCOPE],
                        positionals=[("plugin", "single")])
PLUGIN_EVAL = command("PluginEvalCommand", ["plugin", "eval"], options=[
    ("ablation", "choice:EvalAblation", ["--ablation"]),
    ("allowRealServers", "flag", ["--allow-real-servers"]),
    ("allowTools", "variadic", ["--allow-tools"]),
    ("caseGlob", "value", ["--case"]),
    ("concurrency", "value", ["--concurrency", "-j"]),
    ("disallowTools", "variadic", ["--disallow-tools"]),
    ("evalDirectory", "value", ["--eval-dir"]),
    ("json", "optional", ["--json"]),
    ("judgeModel", "value", ["--judge-model"]),
    ("keepTemporaryFiles", "flag", ["--keep-temp"]),
    ("maxCostUsd", "value", ["--max-cost-usd"]),
    ("mocks", "choice:EvalMocks", ["--mocks"]),
    ("model", "value", ["--model"]),
    ("noPublish", "flag", ["--no-publish"]),
    ("noScaffold", "flag", ["--no-scaffold"]),
    ("outputDirectory", "value", ["--output-dir"]),
    ("publishReport", "flag", ["--publish-report"]),
    ("report", "value", ["--report"]),
    ("runs", "value", ["--runs"]),
    ("scaffold", "flag", ["--scaffold"]),
    ("tags", "variadic", ["--tag"]),
    ("threshold", "value", ["--threshold"]),
    ("trustPlugin", "flag", ["--trust-plugin"]),
    ("verbose", "flag", ["--verbose"]),
], positionals=[("target", "single")])
PLUGIN_EVAL_INIT = command("PluginEvalInitCommand", ["plugin", "eval", "init"], options=[
    ("bare", "flag", ["--bare"]),
    ("evalDirectory", "value", ["--eval-dir"]),
    ("interactive", "flag", ["--interactive", "-i"]),
], positionals=[("name", "single")])
PLUGIN_INIT = command("PluginInitCommand", ["plugin", "init"], aliases=["new"], options=[
    ("author", "value", ["--author"]),
    ("authorEmail", "value", ["--author-email"]),
    ("description", "value", ["--description"]),
    ("force", "flag", ["--force", "-f"]),
    ("components", "variadic", ["--with"]),
], positionals=[("name", "single")])
ACCEPT = ("acceptCommand", "value", ["--accept-command"])
YES = ("yes", "flag", ["--yes", "-y"])
PLUGIN_INSTALL = command("PluginInstallCommand", ["plugin", "install"], aliases=["i"], options=[
    ACCEPT,
    ("configValues", "repeatable", ["--config"]),
    JSON,
    ("marketplace", "value", ["--marketplace"]),
    ("registry", "value", ["--registry"]),
    PLUGIN_SCOPE,
    YES,
], positionals=[("plugin", "single")])
PLUGIN_LIST = command("PluginListCommand", ["plugin", "list"], options=[
    ("available", "flag", ["--available"]),
    ("dataSize", "optional", ["--data-size"]),
    JSON,
])
PLUGIN_MARKET_ADD = command("PluginMarketplaceAddCommand", ["plugin", "marketplace", "add"], options=[
    ("claudeai", "flag", ["--claudeai"]),
    JSON,
    ("scope", "choice:ConfigurationScope", ["--scope"]),
    ("sparsePaths", "variadic", ["--sparse"]),
], positionals=[("source", "single")])
PLUGIN_MARKET_LIST = command("PluginMarketplaceListCommand", ["plugin", "marketplace", "list"],
                             options=[JSON])
PLUGIN_MARKET_REMOVE = command("PluginMarketplaceRemoveCommand", ["plugin", "marketplace", "remove"],
                               aliases=["rm"], options=[
    JSON, ("scope", "choice:ConfigurationScope", ["--scope"]),
], positionals=[("name", "single")])
PLUGIN_MARKET_UPDATE = command("PluginMarketplaceUpdateCommand", ["plugin", "marketplace", "update"],
                               options=[JSON], positionals=[("name", "single")])
PLUGIN_PRUNE = command("PluginPruneCommand", ["plugin", "prune"], aliases=["autoremove"], options=[
    ("dryRun", "flag", ["--dry-run"]),
    ("scope", "choice:ConfigurationScope", ["--scope", "-s"]),
    YES,
])
PLUGIN_TAG = command("PluginTagCommand", ["plugin", "tag"], options=[
    ("dryRun", "flag", ["--dry-run"]),
    ("force", "flag", ["--force", "-f"]),
    ("message", "value", ["--message", "-m"]),
    ("push", "flag", ["--push"]),
    ("remote", "value", ["--remote"]),
], positionals=[("path", "single")])
PLUGIN_TEST = command("PluginTestCommand", ["plugin", "test"], positionals=[("directory", "single")])
PLUGIN_UNINSTALL = command("PluginUninstallCommand", ["plugin", "uninstall"], aliases=["remove"], options=[
    JSON,
    ("keepData", "flag", ["--keep-data"]),
    ("prune", "flag", ["--prune"]),
    ("scope", "choice:ConfigurationScope", ["--scope", "-s"]),
    YES,
], positionals=[("plugin", "single")])
PLUGIN_UPDATE = command("PluginUpdateCommand", ["plugin", "update"], options=[
    ACCEPT, JSON, PLUGIN_SCOPE, YES,
], positionals=[("plugin", "single")])
PLUGIN_VALIDATE = command("PluginValidateCommand", ["plugin", "validate"], options=[
    JSON,
    ("profile", "choice:ValidationProfile", ["--profile"]),
    ("strict", "flag", ["--strict"]),
], positionals=[("path", "single")])

COMMANDS = [SESSION, AGENTS, ATTACH, AUTH_LOGIN, AUTH_LOGOUT, AUTH_STATUS,
            AUTO_CONFIG, AUTO_CRITIQUE, AUTO_DEFAULTS, AUTO_RESET, DAEMON, DOCTOR, GATEWAY,
            IMPORT, INSTALL, LOGS, MCP_ADD, MCP_ADD_DESKTOP, MCP_ADD_JSON, MCP_GET,
            MCP_LIST, MCP_LOGIN, MCP_LOGOUT, MCP_REMOVE, MCP_RESET, MCP_SERVE,
            PLUGIN_CONFIGURE, PLUGIN_DETAILS, PLUGIN_DISABLE, PLUGIN_ENABLE,
            PLUGIN_EVAL, PLUGIN_EVAL_INIT, PLUGIN_INIT, PLUGIN_INSTALL, PLUGIN_LIST,
            PLUGIN_MARKET_ADD, PLUGIN_MARKET_LIST, PLUGIN_MARKET_REMOVE,
            PLUGIN_MARKET_UPDATE, PLUGIN_PRUNE, PLUGIN_TAG, PLUGIN_TEST,
            PLUGIN_UNINSTALL, PLUGIN_UPDATE, PLUGIN_VALIDATE, PURGE, RESPAWN, REMOVE,
            SETUP_TOKEN, STOP, ULTRAREVIEW, UPDATE]

# Groups: a name that only holds subcommands (`claude mcp` alone prints help).
GROUPS = [
    dict(path=["auth"], aliases=[]),
    dict(path=["auto-mode"], aliases=[]),
    dict(path=["mcp"], aliases=[]),
    dict(path=["plugin"], aliases=["plugins"]),
    dict(path=["plugin", "marketplace"], aliases=[]),
]
