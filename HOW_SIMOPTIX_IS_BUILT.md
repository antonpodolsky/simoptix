# How SimOptix is built

## The dev workflow

The workflow is tailored to a wide type of coding agents.
- **The dev skill** (`.agents\skills\dev\SKILL.md`) holds the rules for the whole repo and the order
  to work in. The rules cover using only the game's official interfaces, a minimal footprint beside the
  game, and one name for each item everywhere. `AGENTS.md` points every coding agent at the skills.
- **The code practices skill** (`.agents\skills\code-practices\SKILL.md`) holds the rules for how the
  code is built: the code's layers and which way they depend, and stages that can be swapped, with
  examples from the repo.
- **The code style skill** (`.agents\skills\code-style\SKILL.md`) holds the rules for how the code
  reads, with examples from the repo.
- Each change is made in its own git worktree, built and tested.

## Quality and correctness gates

A change is done when it passes the gates that apply to it.
- **Code rules.** The code passes the formatters, and follows the rules of the code practices and
  code style skills.
- **End-to-end tests** (`src\vr_mirror\e2e\` and `src\overlays\e2e\`). Many of them run VR Mirror's desktop
  app (`simoptix_vr_mirror.exe`) against a simulated Pimax headset and game, or against a simulated game
  with the OpenXR layer. These tests capture the app's window the way OBS does and measure what a viewer
  would see. A change to `src\vr_mirror\core\` or the desktop app ends with a run of all of them. Others run
  the plugins in OBS. They check, for example, the files that the plugins write, the numbers that the
  Performance Overlay shows, and what the Coach Overlay logs and speaks after each corner. Some run
  without OBS, for example the tests of the program that speaks for the Coach Overlay. A test's limits
  are never loosened to get a pass without the author's approval.
- **Real recordings.** A problem seen in a real recording first becomes a test that plays the recorded
  session back.
- **The refactor guard.** A change meant to keep behaviour, such as moving code or splitting it into
  stages, must reproduce every output of the build before it, byte for byte
  (`.agents\skills\dev\reference\e2e.md`).

## Measurements

- Decisions rest on numbers: e2e measures, logs, recordings analysed frame by frame, and screenshots
  measured by script. A new method becomes the default only when its measurements are better.
- What was measured, and every approach tried and dropped with the measured reason, is recorded per
  part in `.agents\skills\dev\findings\`.

## Review

- The author reviews the code.
- GitHub Copilot reviews each pull request when it opens and after a push, but not after each push.
  It does not review a draft. The author answers each comment by the rules of the repo.
- Before each push of a change to code, two separate AI agents review the change
  (`.agents\skills\code-review\SKILL.md`). One checks it against the rules of the dev, code
  practices and code style skills, and the other verifies it for correctness. A push that only
  corrects the pull request after a check, a conflict or a review needs no such review. When the
  author asks, AI agents also audit a file, a folder or the whole repo in the same way. In an audit,
  the author decides which findings are acted on.
- The agent that checks the change against the rules also proposes a rule for each problem that no
  rule covers, clearer text for each rule that can be read two ways, and a script check for each rule
  that a script can enforce. The author accepts or rejects each proposal. Each accepted proposal goes
  into the skills. An accepted script check also goes into a setting of the formatters or the
  compiler, a check on GitHub, or a hook.
