# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
"""The hooks' tests (pytest): each case runs a hook in this folder the way Claude Code runs it, and
checks what it decides.

Each case is a tool call that the hook must block (exit code 2) or let run (exit code 0), and a test of
its own. The hook gets the call as JSON on stdin, as from Claude Code. When a hook gets a new rule, add
cases that it blocks, and cases close to them that it lets run.

Run them from the repo's root:
    python -m pytest .agents\\skills\\dev\\hooks
"""

import json
import os
import subprocess
import sys

import pytest

HOOKS_DIR = os.path.dirname(os.path.abspath(__file__))

BLOCKED = 2
ALLOWED = 0

# Each call: the tool, and its command.
BLOCKED_COMMANDS = (
    # unquoted heredoc
    ("Bash", "python - <<EOF\nprint('vr_mirror\\\\auto_sync')\nEOF"),
    ("Bash", "cat <<-EOF > notes.txt\n\tC:\\Program Files\nEOF"),
    ("Bash", "git commit -s -F - <<EOF\nfix(dev): shared\\build\nEOF"),
    ("Bash", "python - <<<\"print('a\\\\b')\""),
    # Windows path in Python
    ("Bash", "python - <<'EOF'\nopen('vr_mirror\\obs_plugin\\auto_sync.cpp')\nEOF"),
    ("Bash", 'python3 - <<"EOF"\nimport os\nos.listdir("C:\\Program Files")\nEOF'),
    ("Bash", "py - <<\\EOF\nopen('shared\\build\\x.txt')\nEOF"),
    ("Bash", "python - <<<'open(\"shared\\build\\x.txt\")'"),
    # python -c
    ("Bash", "python -c \"print('a\\\\b')\""),
    ("Bash", "python -I -c \"open('shared\\\\log.cpp')\""),
    ("PowerShell", "py -3 -c \"print('shared\\x')\""),
    # PowerShell writes
    ("PowerShell", "Set-Content -Path notes.txt -Value 'x'"),
    ("PowerShell", "Get-Process | Out-File procs.txt"),
    ("PowerShell", "$x = 1; set-content notes.txt $x"),
    ("PowerShell", "if ($a) { Out-File -FilePath a.txt }"),
)

ALLOWED_COMMANDS = (
    # unquoted heredoc
    ("Bash", "cat <<EOF > notes.txt\nplain text\nEOF"),
    ("Bash", "echo $((1<<3)) shared\\build"),
    # quoted heredoc
    ("Bash", "python - <<'EOF'\nopen('vr_mirror/obs_plugin/auto_sync.cpp')\nEOF"),
    ("Bash", "python - <<'EOF'\nprint(\"done\\n\")\nEOF"),
    ("Bash", "python - <<'EOF'\nprint('shared\\\\build\\\\version.cmake')\nEOF"),
    ("Bash", "git commit -s -F - <<'EOF'\nfix(dev): shared\\build\\version.cmake\nEOF"),
    ("Bash", 'cat << "EOF"\na\\b\nEOF'),
    # python -c
    ("PowerShell", 'tools\\python\\python.exe -c "print(1)"'),
    ("Bash", "python3 -c 'print(1)'"),
    ("PowerShell", "python -I .agents\\skills\\docs\\check_docs.py"),
    ("Bash", "ruff check -c shared\\x"),
    # PowerShell writes
    ("PowerShell", 'git grep -n "Set-Content"'),
    ("Bash", "grep -n 'Out-File' .agents/skills/dev/SKILL.md"),
    ("PowerShell", "Get-Content notes.txt"),
)


def run_hook(hook, tool, command):
    """The hook's exit code, and what it wrote to stderr."""
    call = {"hook_event_name": "PreToolUse", "tool_name": tool, "tool_input": {"command": command}}
    result = subprocess.run(
        [sys.executable, "-I", os.path.join(HOOKS_DIR, hook)],
        input=json.dumps(call).encode("utf-8"),
        capture_output=True,
        check=False,
    )
    return result.returncode, result.stderr.decode("utf-8", errors="replace")


def call_id(call):
    """A call's test name: the tool and the command."""
    return ": ".join(call)


@pytest.mark.parametrize(("tool", "command"), BLOCKED_COMMANDS, ids=map(call_id, BLOCKED_COMMANDS))
def test_check_shell_command_blocks(tool, command):
    code, stderr = run_hook("check_shell_command.py", tool, command)

    assert code == BLOCKED, stderr


@pytest.mark.parametrize(("tool", "command"), ALLOWED_COMMANDS, ids=map(call_id, ALLOWED_COMMANDS))
def test_check_shell_command_allows(tool, command):
    code, stderr = run_hook("check_shell_command.py", tool, command)

    assert code == ALLOWED, stderr
