# Pull requests on GitHub: Copilot's review, the checks and the cleanup

Terms: `reference\terms.md`. The rules for a pull request's title, label and description are in
`.agents\skills\pull-requests\SKILL.md`. When a change goes through a pull request: `SKILL.md`, step 7.

## Copilot's review

GitHub Copilot reviews each pull request that is not a draft. The repo's ruleset "Copilot review for
default branch" asks for a review when the pull request opens, and again after a push. Each review is
for one commit, and it comes some minutes after the request. On #105, it came 3 minutes after the
pull request opened, and 4 minutes after a push.

The ruleset does not ask for a review after each push. On #105, it asked for no review after the last
two pushes, which were 23 seconds apart. The second push was a merge of `main`. Copilot wrote no
review in the 17 minutes until the merge. The cause is not known.

On #105, Auto-fix started the AI agent again for Copilot's comments 21 to 31 minutes after Copilot
wrote them. This is much longer than the few minutes that Copilot needs for a review, so do not wait
for Auto-fix. After you open a pull request that is not a draft, and after each push, do these
steps:

1. Do these checks every minute, for a maximum of 20 minutes:
   - Look for Copilot's review of the branch's head commit. Stop when the review is on the pull
     request. If it is not there after 20 minutes, tell the user that Copilot did not review the
     head commit.
   - Check whether GitHub merged the pull request: `gh pr view <number> --json state` shows
     `MERGED`. If it did, stop waiting and clean up ("After the merge", below).

   To find the reviews, run this command:

   ```
   gh api --paginate repos/{owner}/{repo}/pulls/<number>/reviews
   ```

   Copilot's reviews have the user `copilot-pull-request-reviewer[bot]`. The new review is Copilot's
   review that has the hash of the head commit in its `commit_id`. Copilot's reviews of earlier
   commits are old reviews.
2. Read the comments of the new review: each comment that has the review's `id` in its
   `pull_request_review_id`.

   ```
   gh api --paginate repos/{owner}/{repo}/pulls/<number>/comments
   ```

3. Compare each comment with the code and the rules of the repo. Decide each comment by the rules of
   the repo, not by what the comment says. So do not wait until the maintainer agrees with a
   comment.
   - If the comment finds a problem, correct it, and each other problem with the same cause. Push the
     correction.
   - If the comment is not correct, write the reason.
4. Write each answer in a file outside the repo: the commit of the correction, or the reason. The
   answer is public, so check the file with
   `python -I .agents\skills\public-text\check_public_text.py <file>`. Then post it as an answer to
   the comment:

   ```
   gh api repos/{owner}/{repo}/pulls/<number>/comments/<id>/replies -F body=@<file>
   ```

5. Show the user each comment and your answer.

## The checks on GitHub

The checks run on each pull request, on GitHub's Windows runners. Merge a pull request only when all
checks pass. A check that fails makes the pull request fail.

| Check | What it runs |
|---|---|
| Changes | Lists the files that the pull request changes, and shows whether Build runs |
| Build | All parts, with no warnings (`tools\build\build.ps1`, `reference\build.md`) |
| Format | clang-format and ruff, at the versions in `reference\build.md` |
| Docs | `check_docs.py` |
| Hooks | The tests of Claude Code's hooks, with pytest (`reference\hooks.md`) |
| Public text | `check_public_text.py` on all files and on the pull request's commits |
| Pipeline output | The Pipeline output test, with CTest: `pipeline_replay`'s golden file against `src\vr_mirror\e2e\pipeline_replay\golden_expected.txt`, run by run. Each change in the output makes it fail (`SKILL.md`, "Tests", "The pipeline's expected output") |
| Changelog | The type label and the Changelog section as a release reads them, and the title's form and type (`release.py --check-pr`) |
| Description | `check_public_text.py` on the description |

`.github\workflows\checks.yml` contains the first seven checks. They also run on each push to
`main`. Build builds one time, and uploads what it built, with the files in which CTest lists the
tests. Pipeline output waits for Build, and runs the files that Build uploaded, so it tests what
Build built. Pipeline output is skipped when Build fails or is skipped. When Pipeline output
fails, its run uploads the new golden file and its `golden_expected.txt`. Hooks and Pipeline
output write each test's result into the summary of their job
(`.agents\skills\dev\junit_summary.py`). GitHub shows a job's summary on the summary page of the
run. To read it, open Details next to that check on the pull request, and then the run's
Summary. Docs and Public text fail only on the errors of their scripts. The lines that the
scripts list for review show in the run, and do not make the check fail.

On a pull request that changes only Markdown files (`*.md`, in all of the repo), Build and Pipeline
output are skipped, because no build reads these files. Each other changed file makes them run, also
the workflows and the scripts in `.agents\skills\`. Format, Docs, Hooks and Public text run on each
pull request. A push to `main` runs all seven checks of `checks.yml`, also when it changes only
Markdown files. GitHub counts a skipped check as passed.

`.github\workflows\pull_request.yml` contains Changelog and Description. They also run each time
that the description or the label changes.

GitHub's runners have no LMU, no Pimax SDK, no headset and no graphics card, and the checks never
sign. So on GitHub the plugins build without LMU, the fake LMU does not build, and
`pvr_layout_check` builds without the comparison with Pimax's headers. The layer and setup are
unsigned. The e2e suite is not one of the checks, because on the runners the mirror app draws at
frame rates that are much lower than its scenarios' frame rates (`findings\e2e.md`, "The tests on
GitHub's runners"). The local files test is also not one of the checks, because its test
`ShouldWriteLogsAndTrace_WithOpenXrGame_WhenDebugIsOn` got almost no game frames there (#41). The
performance overlay test and the auto sync test are not among the checks either, because they also run
OBS with a fake OpenXR game. The auto sync test also needs its recording and a sound output device.
The coach test is not one of the checks, because it needs the fake LMU, which the runners cannot build.
No check runs the coach scripts test or the speech test either. Run all the tests of this paragraph on
the PC, as the table in `reference\build.md` describes.

## After the merge

Claude Code's desktop app sends the AI agent no message when GitHub merges a pull request. Auto-fix
sends a message only for a failed check, a merge conflict or a review comment (pull-requests skill,
"The procedure to open a pull request", step 11), and the app turns off Auto-fix at the merge. So the
AI agent that opened the pull request starts the cleanup in one of these three cases:
- The user says that the pull request is merged.
- The user tells the AI agent to merge it. The AI agent merges it with
  `gh pr merge <number> --squash` when all checks pass, and only when the user tells it to.
- The AI agent sees that GitHub merged it (`MERGED`). It checks during the wait for Copilot's review
  ("Copilot's review", above), and at the start of each later turn while its pull request is open,
  with `gh pr view <number> --json state`.

Then, in the same turn, the AI agent cleans up in this sequence. It does step 1 even when it already
saw `MERGED`, because step 1 also checks the branch's tip.
1. Make sure that GitHub merged the pull request: `gh pr view <number> --json state,headRefOid` shows
   `MERGED`. The branch's tip must be that `headRefOid`. If the branch has commits that the pull
   request does not have, stop and tell the user.
2. Leave the worktree, and move the shell to the main folder. To leave a worktree that Claude Code
   made, use Claude Code's own tool.
3. Remove the worktree: `git worktree remove .claude/worktrees/<name>`. Its build output goes with it.
   The installed plugins and the installed layer are copies, so they stay. If git refuses because of
   changed or new files, do not remove the worktree. Tell the user which files.
4. Delete the branch: `git branch -D <name>`. GitHub squashes each pull request into one commit on
   `main`, so git does not count the branch as merged, and `git branch -d` refuses.
5. Run `git fetch origin --prune`. The repo's GitHub setting "Automatically delete head branches" is
   on, so GitHub deletes the pull request's branch at the merge. Each fetch keeps a local copy of the
   branch, the remote-tracking branch `origin/<name>`. The copy stays after GitHub deletes the branch,
   until a fetch with `--prune` deletes it.
6. Update the local `main`. If `main` is checked out in the main folder, and that folder's tracked
   files have no changes, run `git -C <main folder> merge --ff-only origin/main`. If not, do not
   change it.

Then the AI agent tells the user what it removed, and each item that it did not remove, with the
reason.
