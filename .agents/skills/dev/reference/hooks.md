# Claude Code's hooks

Terms: `reference\terms.md`. A skill states a rule for an agent, and the agent can still break it out
of habit. Claude Code runs a hook before each tool call, and the hook can block the call. So a rule that
a script can check on the call itself is also a hook. The agent sees why the call was blocked, and
makes it again the way the rule asks. This file has the hooks, how they run, and how to add a rule to
them.

## The hooks

| Hook | Runs before | Blocks |
|---|---|---|
| `hooks\check_shell_command.py` | Each call of the Bash and PowerShell tools | The commands that break the rules of step 2, "Edit" (below) |

`check_shell_command.py` blocks:
- a heredoc or here-string with an unquoted end marker (`<<EOF`) that holds a backslash
- `python -c` with a backslash in its code
- Python code in a quoted heredoc (`<<'EOF'`) with a Windows path in backslashes: a drive letter, or
  two folders (`shared\build\version.cmake`)
- `Set-Content` or `Out-File` at the start of a statement or a pipeline stage

A path with one backslash (`shared\build`) looks the same as an escape such as a newline, so
the hook lets it run. For that case the rule is in the skill alone.

## How they run

- `.claude\settings.json` lists each hook under `PreToolUse`, with the tools it runs for as its
  `matcher`. The hook's path starts at `CLAUDE_PROJECT_DIR`, the folder where the session started. A
  session started in the main folder runs the main folder's copy of the hook, also while it works in a
  worktree.
- The hook gets the tool call as JSON on stdin: `tool_name`, and `tool_input` with the command.
- Exit code 2 blocks the call, and Claude Code hands the hook's stderr to the agent. Exit code 0 lets
  the call run. Any other exit code is an error of the hook. Claude Code shows it, and runs the call.
- A hook runs before every call of its tools, so it reads only the command and returns at once.
- Other agents don't run these hooks. For them the rules are in the skills alone.

## Adding a rule

A rule belongs in a hook when every command that breaks it is wrong, and a script can see the break in
the command alone, such as a command that writes a file with `Set-Content`. A rule that needs judgment
stays in the skills only.

1. Write the rule in the skills first. The hook enforces a rule the skills state, and its message
   states the skill and the section that contain the rule.
2. Add it to the hook's `RULES`: the patterns that all match a command that breaks it, and the reason
   the agent reads.
   The reason says what goes wrong and what to do instead, in one or two sentences.
3. Match the command as it is run, not a mention of it. `git grep "Set-Content"` mentions the cmdlet and
   runs `git`, so the pattern for `Set-Content` matches it only at the start of a statement or a
   pipeline stage.
4. Add the rule's tests in `hooks\test_hooks.py`. pytest runs each command in these lists as a test:
   - `BLOCKED_COMMANDS`: commands that the rule blocks
   - `ALLOWED_COMMANDS`: commands close to them that the rule lets run

   `reference\build.md`, "What you need", describes how to install pytest. Run the tests from the
   repo's root:

   ```
   python -m pytest .agents\skills\dev\hooks -p no:cacheprovider
   ```

   `-p no:cacheprovider` keeps pytest from writing its cache folder into the repo. Each test's
   name shows the hook, the tool, the decision and the command.

5. Check one command by hand:

   ```
   python -I .agents\skills\dev\hooks\check_shell_command.py --command "<command>"
   ```

6. A hook for another tool or another moment is a script of its own in `hooks\`, with its own entry
   in `.claude\settings.json` and its tests in `test_hooks.py`. Add its row to the table above.

The Hooks check on GitHub runs the tests of `test_hooks.py` on each pull request, and shows each
test's result (`reference\github.md`, "The checks on GitHub").
