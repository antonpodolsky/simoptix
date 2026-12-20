# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
"""The hooks' tests (pytest): each test runs a hook in this folder the way Claude Code runs it, and
checks what it decides.

Each test has a tool call that the hook must block (exit code 2) or let run (exit code 0). The hook
gets the call as JSON on stdin, as from Claude Code. When a hook gets a new rule, add commands that it
blocks, and commands close to them that it lets run.

Run them from the repo's root:
    python -m pytest .agents\\skills\\dev\\hooks -p no:cacheprovider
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
    ("Bash", "python - <<EOF\nprint('src\\\\vr_mirror\\\\auto_sync')\nEOF"),
    ("Bash", "cat <<-EOF > notes.txt\n\tC:\\Program Files\nEOF"),
    ("Bash", "git commit -s -F - <<EOF\nfix(dev): tools\\build\nEOF"),
    ("Bash", "python - <<<\"print('a\\\\b')\""),
    ("Bash", "python - <<'EOF'\nopen('src\\vr_mirror\\obs_plugin\\auto_sync.cpp')\nEOF"),
    ("Bash", 'python3 - <<"EOF"\nimport os\nos.listdir("C:\\Program Files")\nEOF'),
    ("Bash", "py - <<\\EOF\nopen('tools\\build\\x.txt')\nEOF"),
    ("Bash", "python - <<<'open(\"tools\\build\\x.txt\")'"),
    ("Bash", "python -c \"print('a\\\\b')\""),
    ("Bash", "python -I -c \"open('src\\\\shared\\\\log.cpp')\""),
    ("PowerShell", "py -3 -c \"print('src\\shared\\x')\""),
    ("PowerShell", "Set-Content -Path notes.txt -Value 'x'"),
    ("PowerShell", "Get-Process | Out-File procs.txt"),
    ("PowerShell", "$x = 1; set-content notes.txt $x"),
    ("PowerShell", "if ($a) { Out-File -FilePath a.txt }"),
)

ALLOWED_COMMANDS = (
    ("Bash", "cat <<EOF > notes.txt\nplain text\nEOF"),
    ("Bash", "echo $((1<<3)) tools\\build"),
    ("Bash", "python - <<'EOF'\nopen('src/vr_mirror/obs_plugin/auto_sync.cpp')\nEOF"),
    ("Bash", "python - <<'EOF'\nprint(\"done\\n\")\nEOF"),
    ("Bash", "python - <<'EOF'\nprint('tools\\\\build\\\\version.cmake')\nEOF"),
    ("Bash", "git commit -s -F - <<'EOF'\nfix(dev): tools\\build\\version.cmake\nEOF"),
    ("Bash", 'cat << "EOF"\na\\b\nEOF'),
    ("PowerShell", 'tools\\python\\python.exe -c "print(1)"'),
    ("Bash", "python3 -c 'print(1)'"),
    ("PowerShell", "python -I .agents\\skills\\docs\\check_docs.py"),
    ("Bash", "ruff check -c src\\shared\\x"),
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
def test_check_shell_command_should_block(tool, command):
    code, stderr = run_hook("check_shell_command.py", tool, command)

    assert code == BLOCKED, stderr


@pytest.mark.parametrize(("tool", "command"), ALLOWED_COMMANDS, ids=map(call_id, ALLOWED_COMMANDS))
def test_check_shell_command_should_allow(tool, command):
    code, stderr = run_hook("check_shell_command.py", tool, command)

    assert code == ALLOWED, stderr
