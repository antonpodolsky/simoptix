# Versions, the changelog and releases

Terms: `reference\terms.md`. SimOptix has one version for all its parts, a changelog for its users,
and releases on GitHub that tie them together. This file has what carries the version, when to bump
it, how a pull request feeds the changelog, the steps of a release, and the voice model's own release.

## What carries the version

`version.txt` at the repo's root holds the version as major.minor.patch (SemVer), starting at 0.1.0.
`tools\build\version.cmake` reads it for every build. It adds the commits since the release tag,
from `git describe --tags`, and writes the version into `simoptix_version.h` in
`build\generated\`, only when the version changed. Both plugins, the speech program, the OpenXR layer
and SimOptix Setup include this header, which is never committed. The `.rc` of each DLL and of the speech
program holds the file name and includes `tools\build\version_info.rc`.

| Build | Version |
|---|---|
| Exactly on the release tag `v<version>`, nothing changed | `0.2.0` |
| Commits after the newest release tag | `0.2.0+12.gabc1234`: 12 commits after the tag, at commit `abc1234` |
| Before the first release tag | The same, with the commits counted from the first |
| Changes to tracked files that aren't committed | `.dirty` added: `0.2.0+0.gabc1234.dirty` |
| A copy of the repo without git | `0.2.0+unknown` |

The build stops when the commit carries the release tag of another version, such as `v0.1.0` on a
commit whose `version.txt` says 0.2.0.

| Where | What it shows |
|---|---|
| The version resource of each DLL and of the speech program (`tools\build\version_info.rc`) | The file version `major.minor.patch.<commits since the tag>` and the full string as the product version, in the file's Properties, under Details |
| Each plugin's `manifest.json` (the build writes it into `bin\`, `cmake --install build` copies it to the plugin's `data` folder) | The full string as `version`. OBS 32.2.2 keeps it and shows it nowhere (`findings\obs_plugin.md`, "OBS's plugin manifest") |
| The layer's manifest in `bin\` | `implementation_version`, one decimal number: major × 1000000 + minor × 1000 + patch, so 0.2.0 is 2000. The OpenXR loader skips a layer whose number isn't a whole number |
| The OBS log | `[simoptix_vr_mirror] loaded, version 0.2.0`, and the same for `[simoptix_overlays]` |
| The layer's log, written while an OpenXR Mirror or Performance Overlay source has Debug on | `XR_APILAYER_SIMOPTIX_frame_source 0.2.0 loaded into Le Mans Ultimate.exe, ...` |
| SimOptix Setup (`setup\`) | Its own version in the exe's version resource, after its window's title, and as `DisplayVersion` in its entry in Windows' installed apps. Each row shows the installed part's version, read from that DLL's version resource |

The version identifies a build for people, and decides nothing at run time. Whether parts fit
together is checked by the layout versions of the memory they share, which change only with that
layout (`openxr_share::kVersion`, `TelemetryArea::kVersion` and `performance_share::kVersion`).

## When to bump

Bump the version only in a release's pull request, by what changed for users since the last release.

| Bump | When | Example |
|---|---|---|
| Patch, 0.2.0 to 0.2.1 | Fixes only. Nothing a user has to do or set differently | `cmake --install build` makes the plugin's folders on a PC that has none |
| Minor, 0.2.0 to 0.3.0 | Something added or changed. While the major is 0, also anything that breaks | A new setting. A setting removed or with a new meaning. A plugin and the layer that must be updated together, because their shared memory's layout changed. A new OBS version needed |
| Major, 0.x to 1.0.0 | When the maintainer calls SimOptix stable. After that, any change that breaks | |

## The changelog, from each pull request

`CHANGELOG.md` is the one document that holds history, written for users: the root README's reader,
a VR sim racer (docs skill, "The changelog"). It changes only at a release, by the release script.

Its lines come from the Changelog section of each pull request's description. Each pull request
carries exactly one type label, the same labels issues take. The label decides the types the pull
request's title may start with (`TITLE_TYPES` in `release.py`), and if its Changelog section has
lines:

| Label | The pull request | Types for the title | Its description's Changelog section |
|---|---|---|---|
| `feature` | Adds something users notice: a source, a setting, a game, a headset | `feat` | One to three lines |
| `change` | Changes or removes what users see, set or install, or changes how well it works | `feat`, `perf`, `docs` | The same |
| `bug` | Fixes something users noticed | `fix` | The same |
| `deprecation` | Marks something users have to be removed in a later release. It still works | `feat` | The same |
| `security` | Fixes a security problem | `fix` | The same |
| `documentation` | Changes only contributors' docs, the skills or findings | `docs` | Empty |
| `maintenance` | Changes nothing users notice: tests, refactors, the build, the checks, a release | `refactor`, `test`, `build`, `ci`, `chore`, `perf`, `style` | Empty |

A change to a README that users read, such as a corrected install step, is `change`. A release's own
pull request is `maintenance`. A pull request with changes of two types takes the label of the change
that users notice most.

The Changelog section specifies the heading of each line in `CHANGELOG.md` (`HEADINGS` in `release.py`).
Each line starts with `- `, under a `###` line with one of these headings:

| Heading | Its lines |
|---|---|
| Added | Something new that users notice |
| Changed | A change to what users see, set or install, or to how well it works |
| Deprecated | Something users have, which a later release removes. It still works |
| Removed | Something users had, which is not there now |
| Fixed | A bug that is fixed |
| Security | A security problem that is fixed |

```markdown
## Changelog

### Added
- <a line about what users can do now>
### Removed
- <a line about what users had, which is not there now>
```

The template (`.github\pull_request_template.md`) has the section. An agent opens the pull request
with `gh pr create --label <label> --body-file <file>`.

`.github\release.yml` leaves the `documentation` and `maintenance` pull requests out of the list of
merged pull requests that GitHub can add under a release's notes.

## The release script

`.agents\skills\dev\release.py` writes the release's section of `CHANGELOG.md`. It needs the GitHub
CLI (`gh`), signed in.

```
python -I .agents\skills\dev\release.py
```

It takes the commits after the newest release tag up to `HEAD`, on the first-parent line, and the pull
request that each one merged. It puts each Changelog line of each user-facing pull request under its
heading, in the order they were merged. Then it writes the section above the newest one, with
its link, and prints it.

It refuses and changes nothing when:
- a pull request has no type label, or more than one
- a user-facing pull request has no Changelog lines, more than three, or a line that isn't a bullet
- a Changelog line has no heading above it, or a heading that isn't one of the six
- a `documentation` or `maintenance` pull request has Changelog lines
- no pull request has a change for users
- `CHANGELOG.md` already has a section for the version in `version.txt`, or `version.txt` isn't after the
  newest release tag

It lists the commits that came from no pull request and leaves them out.

| Option | What |
|---|---|
| `--dry-run` | Print the section, and change nothing |
| `--since <tag>` | Start after another release, for notes that cover several releases |
| `--date YYYY-MM-DD` | The release's date, today without it |
| `--prs <file>` | Read the pull requests from a file that `gh pr list --state merged --json number,title,body,labels,mergeCommit,url` wrote |
| `--notes` | Print the notes of the version in `version.txt` from `CHANGELOG.md` again, and change nothing |
| `--notes-file <file>` | Also write the notes to a file, in UTF-8. PowerShell's `>` would write UTF-16 |
| `--check-pr <number>` | Check one pull request's label and Changelog section as a release would, and its title's form and type (pull-requests skill, "The title"). Print the lines a release takes from it, and change nothing. The checks on GitHub run it on each pull request, each time its title, description or label changes |

## Making a release

Work in a worktree from `main` (`SKILL.md`, step 0), named `release_v<version>`.

1. Check the pull requests since the last release:
   `python -I .agents\skills\dev\release.py --dry-run`. Fix each one it lists on GitHub: its label,
   or the Changelog section of its description. Then choose the bump ("When to bump").
2. Write the new version into `version.txt`. Run `python -I .agents\skills\dev\release.py`, and read the
   section it wrote.
3. Commit `version.txt` and `CHANGELOG.md` as `chore(release): v<version>`, and open the pull
   request with the same title and the label `maintenance`. Merge it after its checks.
4. Tag the merged commit on GitHub's `main`, annotated, and push the tag:

   ```
   git fetch origin
   ```

   ```
   git tag -a v<version> origin/main -m "SimOptix <version>"
   ```

   ```
   git push origin v<version>
   ```

   Check first that the newest commit of `main` on GitHub is the release's, with the new `version.txt`.
5. Build the layer from the tag in a new worktree, so the version is exactly the release's
   (`git worktree add .claude/worktrees/build_v<version> v<version>`, then
   `tools\build\build.ps1 -Target openxr_layer`). Each build prints `SimOptix <version>`, with no `+`.
   The first build in a new worktree needs an internet connection (`reference\build.md`).
6. Sign the layer with the user's own signing skill (`reference\openxr.md`, "Signing"). The version
   resource changed the DLL, so the release's layer is signed even if an earlier build was. Run its
   check program before the layer goes into the game.
7. Build SimOptix Setup in the same worktree, `tools\build\build.ps1 -Target setup`. It builds both
   plugins and the speech program too. SimOptix Setup carries them and the signed layer. The build ends
   with "The OpenXR layer in setup is signed (Valid)." and no warning. The PC needs LMU's headers, or
   the plugins read no game. Then sign `setup\bin\simoptix_setup.exe` the same way as the layer, with
   the same certificate, because Windows warns about a downloaded program that is unsigned.
8. Pack the built files, write the notes, and create the GitHub Release, all in a folder outside the
   repo:

   ```
   powershell -NoProfile -ExecutionPolicy Bypass -File .agents\skills\dev\release_files.ps1 <folder>
   ```

   ```
   python -I .agents\skills\dev\release.py --notes --notes-file <folder>\notes.md
   ```

   ```
   gh release create v<version> --title "SimOptix <version>" --notes-file <folder>\notes.md --generate-notes <folder>\SimOptixSetup-<version>.exe <folder>\SimOptixOBSPlugins-<version>.zip <folder>\SimOptixOpenXRLayer-<version>.zip
   ```

   `release_files.ps1` copies setup as `SimOptixSetup-<version>.exe` and makes two zips.
   `SimOptixOBSPlugins-<version>.zip` holds both plugins, laid out as in OBS's plugin folder, each with
   its `manifest.json` in its own `data` folder and its sources' icons in `data\icons`. The Overlays
   plugin's `data` also has the speech program, in its `speech` folder.
   `SimOptixOpenXRLayer-<version>.zip` holds the layer and its manifest in `bin\`, beside `install.ps1`,
   `uninstall.ps1`, `uninstall.bat` and `installed_layer.ps1`. `release_files.ps1` refuses when a file's
   version isn't exactly the release's, or when the layer or setup isn't validly signed.
   `--generate-notes` adds GitHub's list of the merged pull requests under the notes, without the
   `documentation` and `maintenance` ones.

## The voice model's release

The voice model has its own GitHub release, with the tag `kokoro-v1.0`. The speech program downloads the
model from it. This release is not a version of SimOptix. The scripts and the builds look only for tags
like `v0.2.0`, so they ignore it. `src\overlays\speech\model_files.cpp` has the size and the SHA-256 of each
of the model's 5 files, and `src\overlays\speech\speech_main.cpp` has the default address. The release also
has the text of the model's licence.

Never change or remove a file of this release, because each installed speech program accepts only these
files. A new voice model gets these items:
- a new release with a new tag, created with `--latest=false`, so that GitHub's "Latest" stays on
  SimOptix's own release
- a new default address in `src\overlays\speech\speech_main.cpp`
- a new folder name in `src\overlays\speech\model_files.h`, and in `src\overlays\e2e\speech_model.cpp` for the
  tests
- new sizes and SHA-256 values in `src\overlays\speech\model_files.cpp`.
