#!/usr/bin/env python3
# Writes Tests/Golden/argv/<Command>.input.txt (every option of the command,
# in the spellings and forms a user may type) and <Command>.txt (the
# canonical argv toArguments must build from it), one argument per line.
# The canonical form is worked out here from the spec, independently of the
# C++ renderer, so the test compares two implementations.
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from CommandSpecs import COMMANDS  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "Tests", "Golden", "argv")

CHOICE_SAMPLES = {
    "PermissionMode": "auto",
    "OutputFormat": "stream-json",
    "InputFormat": "stream-json",
    "EffortLevel": "xhigh",
    "PromptSuggestionsChoice": "off",
    "SystemPromptSnapshot": "off",
    "PermissionPromptTarget": "none",
    "ConfigurationScope": "project",
    "McpTransport": "http",
    "PluginScope": "managed",
    "ImportSource": "gemini",
    "EvalAblation": "with-without",
    "EvalMocks": "off",
    "ValidationProfile": "directory",
}


def typed_spelling(spellings):
    return spellings[1] if len(spellings) > 1 and spellings[1].startswith("--") else spellings[-1]


def sample(command):
    typed, canonical, positional_typed, positional_canonical = [], [], [], []
    open_ended = False
    for field, kind in command["positionals"]:
        base, _, choice = kind.partition(":")
        if base == "single":
            value = f"{field}-value"
        elif base == "choice":
            value = CHOICE_SAMPLES[choice]
        else:
            value = None
        if value is not None:
            positional_typed.append(value)
            positional_canonical.append(value)
        else:
            positional_typed += [f"{field}-1", f"{field}-2"]
            positional_canonical += [f"{field}-1", f"{field}-2"]
    for field, kind, spellings in command["options"]:
        base, _, choice = kind.partition(":")
        first = spellings[0]
        alias = typed_spelling(spellings)
        if base == "flag":
            typed.append([alias])
            canonical.append([first])
        elif base == "value":
            typed.append([alias, f"{field}-value"])
            canonical.append([first, f"{field}-value"])
        elif base == "choice":
            typed.append([alias, CHOICE_SAMPLES[choice]])
            canonical.append([first, CHOICE_SAMPLES[choice]])
        elif base in ("optional", "attached", "optionalChoice"):
            value = CHOICE_SAMPLES[choice] if base == "optionalChoice" else f"{field}-value"
            joiner = "=" if alias.startswith("--") else ""
            typed.append([f"{alias}{joiner}{value}"])
            canonical.append([f"{first}={value}"])
        elif base == "variadic":
            typed.append([alias, f"{field}-1", f"{field}-2"])
            canonical.append([first, f"{field}-1", first, f"{field}-2"])
            open_ended = True
        elif base == "repeatable":
            typed.append([alias, f"{field}-1", alias, f"{field}-2"])
            canonical.append([first, f"{field}-1", first, f"{field}-2"])
        elif base == "negatable":
            typed.append([spellings[1]])
            canonical.append([spellings[1]])
    path = command["path"]
    typed_argv = path + positional_typed + [a for group in typed for a in group]
    canonical_argv = path + [a for group in canonical for a in group]
    if positional_canonical:
        if command["commander"] and open_ended:
            canonical_argv.append("--")
        canonical_argv += positional_canonical
    return typed_argv, canonical_argv


os.makedirs(OUT, exist_ok=True)
for command in COMMANDS:
    typed, canonical = sample(command)
    with open(os.path.join(OUT, command["name"] + ".input.txt"), "w") as f:
        f.write("\n".join(typed) + "\n")
    with open(os.path.join(OUT, command["name"] + ".txt"), "w") as f:
        f.write("\n".join(canonical) + "\n")
