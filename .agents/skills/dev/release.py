# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
r"""Writes the next release's section of CHANGELOG.md from the merged pull requests, and prints it as the
GitHub Release's notes. reference\release.md, beside this script, has the whole release.

The release is the version in version.txt. Its changes are the pull requests merged into the commits since
the newest release tag (v<version>) before HEAD, on the first-parent line, so a patch branch gets only
its own. Each pull request carries exactly one type label, the labels issues take too:
  feature, change, bug, deprecation,        a change users notice. Its description's "Changelog"
  security                                   section has lines.
  documentation, maintenance                 a change only contributors notice. It is left out.
The Changelog section specifies each line's heading itself: a "### Added", "### Changed", "### Deprecated",
"### Removed", "### Fixed" or "### Security" line above its "- " lines. The release puts each line
under that heading.
The script refuses, and changes nothing, when a pull request has no type label or more than one, when
a user-facing one has no Changelog lines or more than three, when another one has some, when a line
has no heading above it or a heading that isn't one of the six, when no pull request has a change for
users, or when CHANGELOG.md already has a section for this version.
Commits that came from no pull request are listed, and left out.

Usage, from anywhere inside the repo:
  python -I .agents\skills\dev\release.py [--dry-run] [--since <tag>] [--date YYYY-MM-DD]
                                          [--prs <file>] [--notes-file <file>]
  python -I .agents\skills\dev\release.py --notes [--notes-file <file>]
  python -I .agents\skills\dev\release.py --check-pr <number>

  --dry-run      print the section without changing CHANGELOG.md
  --since        the release to start after (default: the newest release tag before HEAD, or the
                 first commit when there is none)
  --date         the release's date (default: today)
  --prs          read the pull requests from a file that `gh pr list --state merged --json
                 number,title,body,labels,mergeCommit,url` wrote, instead of asking GitHub
  --notes        print the notes of the version in version.txt from CHANGELOG.md again, changing nothing
  --notes-file   also write the notes to this file, in UTF-8 (for `gh release create --notes-file`)
  --check-pr     check one pull request's label and Changelog section as a release would, and that its
                 title is type(scope): what changed with a type its label allows. Print the lines a
                 release takes from it, changing nothing. The checks on GitHub run it on each pull
                 request

Asking GitHub needs the GitHub CLI (gh), signed in.
"""

import argparse
import datetime
import json
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
CHANGELOG = os.path.join(ROOT, "CHANGELOG.md")
VERSION_FILE = os.path.join(ROOT, "version.txt")

# The headings of a release's section, in this order. A pull request's Changelog section specifies
# the heading of each of its lines.
HEADINGS = ("Added", "Changed", "Deprecated", "Removed", "Fixed", "Security")
# The labels of changes users notice. Their pull requests have Changelog lines.
USER_LABELS = ("feature", "change", "bug", "deprecation", "security")
# The labels of changes only contributors notice. Their pull requests are left out.
INTERNAL = ("documentation", "maintenance")
MAX_ENTRIES = 3

# The Conventional Commits types a pull request's title may start with, by its label.
TITLE_TYPES = {
    "feature": ("feat",),
    "change": ("feat", "perf", "docs"),
    "bug": ("fix",),
    "deprecation": ("feat",),
    "security": ("fix",),
    "documentation": ("docs",),
    "maintenance": ("refactor", "test", "build", "ci", "chore", "perf", "style"),
}
TITLE_FORM = re.compile(r"^([a-z]+)\(([a-z0-9_.-]+)\): \S")

# gh lists at most this many pull requests. More than that since one release means the list was cut.
PR_LIMIT = 1000

VERSION_FORM = re.compile(r"^(0|[1-9]\d*)\.(0|[1-9]\d*)\.(0|[1-9]\d*)$")
SECTION_HEADING = re.compile(r"^## \[(\d+\.\d+\.\d+)\]")
LINK_LINE = re.compile(r"^\[\d+\.\d+\.\d+\]: ")
HEADING = re.compile(r"^#{1,6}\s")
CHANGELOG_HEADING = re.compile(r"^#{1,6}\s*changelog\s*$", re.I)
HTML_COMMENT = re.compile(r"<!--.*?-->", re.S)


class ReleaseError(Exception):
    """A reason to stop before anything is changed."""


def run(args):
    """The output of a command run in the repo, or ReleaseError with what it said."""
    try:
        result = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
    except FileNotFoundError:
        raise ReleaseError(f"{args[0]} was not found. Install it, or check that it is on PATH.")

    if result.returncode != 0:
        raise ReleaseError(f"{' '.join(args)} failed: {result.stderr.strip()}")

    return result.stdout


def read_version():
    with open(VERSION_FILE, encoding="utf-8") as f:
        version = f.read().strip()

    if not VERSION_FORM.match(version):
        raise ReleaseError(f"version.txt must hold one version, three numbers like 0.1.0, not {version!r}.")

    return version


def version_key(version):
    return tuple(int(part) for part in version.split("."))


def read_changelog():
    with open(CHANGELOG, encoding="utf-8") as f:
        return f.read().replace("\r\n", "\n")


def repo_url():
    """The repo's GitHub address, from the remote origin (git@github.com:o/r.git or https://...)."""
    remote = run(["git", "remote", "get-url", "origin"]).strip()
    match = re.match(r"^(?:git@github\.com:|https://github\.com/)(.+?)(?:\.git)?/?$", remote)

    if not match:
        raise ReleaseError(f"The remote origin isn't on GitHub: {remote}")

    return "https://github.com/" + match.group(1)


def newest_release_tag():
    """The newest v<version> tag before HEAD, or None before the first release."""
    result = subprocess.run(
        ["git", "describe", "--tags", "--match", "v[0-9]*", "--abbrev=0", "HEAD"],
        cwd=ROOT,
        capture_output=True,
        text=True,
    )

    if result.returncode != 0:
        return None

    return result.stdout.strip()


def first_parent_commits(since):
    """(sha, subject) of each commit after `since` up to HEAD on the first-parent line, oldest first."""
    span = f"{since}..HEAD" if since else "HEAD"
    out = run(["git", "log", "--first-parent", "--reverse", "--format=%H %s", span])
    return [tuple(line.split(" ", 1)) for line in out.splitlines() if line]


def merged_pull_requests(prs_file, since):
    fields = "number,title,body,labels,mergeCommit,url"

    if prs_file:
        with open(prs_file, encoding="utf-8") as f:
            return json.load(f)

    args = ["gh", "pr", "list", "--state", "merged", "--limit", str(PR_LIMIT), "--json", fields]

    if since:
        # A day early, so the time zone of the tag's date can't leave a pull request out.
        tagged = datetime.date.fromisoformat(run(["git", "log", "-1", "--format=%cs", since]).strip())
        args += ["--search", f"merged:>={tagged - datetime.timedelta(days=1)}"]

    prs = json.loads(run(args))

    if len(prs) >= PR_LIMIT:
        raise ReleaseError(f"gh listed {PR_LIMIT} pull requests, its limit here, so some may be missing.")

    return prs


def heading_level(line):
    """The number of "#" of a Markdown heading, or 0 for any other line."""
    return len(line) - len(line.lstrip("#")) if HEADING.match(line) else 0


def changelog_lines(body):
    """The lines of the description's Changelog section, comments removed, or None without one. The
    section ends at the next heading of its own level or higher, so its own headings stay in it."""
    lines = HTML_COMMENT.sub("", (body or "").replace("\r\n", "\n")).split("\n")
    start = next((i for i, line in enumerate(lines) if CHANGELOG_HEADING.match(line.strip())), None)

    if start is None:
        return None

    level = heading_level(lines[start].strip())
    section = []

    for line in lines[start + 1 :]:
        if 0 < heading_level(line) <= level:
            break

        section.append(line.rstrip())

    return section


def entries_of(lines):
    """One string per bullet ("- " or "* ") under one of HEADINGS. Indented lines continue the bullet
    above them. ({heading: [entries]}, problem): the problem quotes a line that is none of these."""
    entries = {heading: [] for heading in HEADINGS}
    heading = None
    last = None

    for line in lines:
        if not line.strip():
            continue

        if heading_level(line):
            heading = line.lstrip("#").strip()

            if heading not in HEADINGS:
                return entries, f"the heading {heading!r}, which isn't one of {', '.join(HEADINGS)}"

            last = None
        elif line.startswith(("- ", "* ")):
            if heading is None:
                return entries, f"a line with no heading above it: {line.strip()!r}"

            entries[heading].append(line[2:].strip())
            last = heading
        elif line.startswith(" ") and last:
            entries[last][-1] += " " + line.strip()
        else:
            return entries, f'a line that isn\'t a heading or a bullet starting with "- ": {line.strip()!r}'

    return entries, None


def sort_pull_requests(commits, prs):
    """(the pull request of each commit, oldest first; the commits that came from none)."""
    by_commit = {(pr.get("mergeCommit") or {}).get("oid"): pr for pr in prs}
    ordered, direct = [], []

    for sha, subject in commits:
        if sha in by_commit:
            ordered.append(by_commit[sha])
        else:
            direct.append(f"{sha[:7]} {subject}")

    return ordered, direct


def collect_entries(prs):
    """({heading: [entries]}, [problems]) for the pull requests, in their order."""
    entries = {heading: [] for heading in HEADINGS}
    problems = []

    for pr in prs:
        name = f"#{pr['number']} {pr['title']}"
        labels = [
            label["name"]
            for label in pr.get("labels", [])
            if label["name"] in USER_LABELS or label["name"] in INTERNAL
        ]
        lines = changelog_lines(pr.get("body"))
        found, bad_line = entries_of(lines or [])
        count = sum(len(lines_of_heading) for lines_of_heading in found.values())

        if len(labels) != 1:
            problems.append(f"{name}: needs exactly one of the labels {', '.join(USER_LABELS + INTERNAL)}")
        elif labels[0] in INTERNAL:
            if count or bad_line:
                problems.append(f"{name}: is labelled {labels[0]}, but its Changelog section has text")
        elif bad_line:
            problems.append(f"{name}: its Changelog section has {bad_line}")
        elif not count:
            problems.append(f"{name}: is labelled {labels[0]}, but its description has no Changelog lines")
        elif count > MAX_ENTRIES:
            problems.append(f"{name}: has {count} Changelog lines, at most {MAX_ENTRIES}")
        else:
            for heading in HEADINGS:
                entries[heading].extend(found[heading])

    return entries, problems


def notes_text(entries):
    """The groups of a release's section: what GitHub's Release shows under its title."""
    parts = []

    for heading in HEADINGS:
        if entries[heading]:
            parts.append(f"### {heading}\n\n" + "\n".join(f"- {entry}" for entry in entries[heading]))

    return "\n\n".join(parts) + "\n"


def with_section(changelog, version, date, notes, url):
    """The changelog with the new section above the newest one, and its link with the others."""
    lines = changelog.rstrip("\n").split("\n")
    links = [i for i, line in enumerate(lines) if LINK_LINE.match(line)]
    link = f"[{version}]: {url}/releases/tag/v{version}"

    if links:
        lines.insert(links[0], link)
    else:
        lines += ["", link]

    first = next((i for i, line in enumerate(lines) if SECTION_HEADING.match(line)), None)

    if first is None:
        first = links[0] if links else len(lines) - 2

        while first > 0 and not lines[first - 1].strip():
            first -= 1

        first += 1

    section = f"## [{version}] - {date}\n\n{notes}".rstrip("\n").split("\n")
    lines[first:first] = section + [""]
    return "\n".join(lines).rstrip("\n") + "\n"


def section_notes(changelog, version):
    """The notes of a version's section in the changelog, or ReleaseError without one."""
    lines = changelog.split("\n")
    start = next((i for i, line in enumerate(lines) if line.startswith(f"## [{version}]")), None)

    if start is None:
        raise ReleaseError(f"CHANGELOG.md has no section for {version}.")

    body = []

    for line in lines[start + 1 :]:
        if SECTION_HEADING.match(line) or LINK_LINE.match(line):
            break

        body.append(line)

    return "\n".join(body).strip("\n") + "\n"


def write_notes(notes, path):
    if path:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(notes)


def make_release(args):
    version = read_version()
    changelog = read_changelog()

    if any(line.startswith(f"## [{version}]") for line in changelog.split("\n")):
        raise ReleaseError(f"CHANGELOG.md already has a section for {version}. Bump version.txt first.")

    since = args.since or newest_release_tag()

    if since and since.startswith("v") and VERSION_FORM.match(since[1:]):
        if version_key(version) <= version_key(since[1:]):
            raise ReleaseError(
                f"version.txt says {version}, which isn't after {since}. Bump version.txt first."
            )

    commits = first_parent_commits(since)
    prs, direct = sort_pull_requests(commits, merged_pull_requests(args.prs, since))
    entries, problems = collect_entries(prs)

    if problems:
        raise ReleaseError(
            "Fix these pull requests on GitHub, then run this again:\n  " + "\n  ".join(problems)
        )

    if not any(entries.values()):
        raise ReleaseError(f"No pull request since {since or 'the first commit'} has a change for users.")

    for line in direct:
        print(f"not from a pull request, so left out: {line}", file=sys.stderr)

    notes = notes_text(entries)

    if not args.dry_run:
        updated = with_section(changelog, version, args.date, notes, repo_url())

        with open(CHANGELOG, "w", encoding="utf-8", newline="\n") as f:
            f.write(updated)

    write_notes(notes, args.notes_file)
    print(f"## [{version}] - {args.date}\n\n{notes}", end="")


def title_problems(pr):
    """The problems of a pull request's title: the form type(scope): what changed, and a type its label allows."""
    name = f"#{pr['number']} {pr['title']}"
    match = TITLE_FORM.match(pr["title"])

    if not match:
        return [f"{name}: the title must be type(scope): what changed, such as fix(telemetry): ..."]

    # A wrong number of type labels is collect_entries' problem. The type is checked against one label.
    labels = [label["name"] for label in pr.get("labels", []) if label["name"] in TITLE_TYPES]

    if len(labels) != 1:
        return []

    allowed = TITLE_TYPES[labels[0]]

    if match.group(1) not in allowed:
        return [f"{name}: the label {labels[0]} takes a title of type {', '.join(allowed)}"]

    return []


def check_pull_request(number):
    """Checks one pull request's label and Changelog section the way a release will."""
    pr = json.loads(run(["gh", "pr", "view", str(number), "--json", "number,title,body,labels"]))
    entries, problems = collect_entries([pr])
    problems += title_problems(pr)

    if problems:
        raise ReleaseError("A release would refuse this pull request:\n  " + "\n  ".join(problems))

    found = [(heading, entry) for heading in HEADINGS for entry in entries[heading]]
    print(f"#{number}: a release takes {len(found)} Changelog line(s) from it.")

    for heading, entry in found:
        print(f"{heading}: {entry}")


def print_notes(args):
    notes = section_notes(read_changelog(), read_version())
    write_notes(notes, args.notes_file)
    print(notes, end="")


def main():
    parser = argparse.ArgumentParser(description="Writes the next release's section of CHANGELOG.md.")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--since")
    parser.add_argument("--date", default=datetime.date.today().isoformat())
    parser.add_argument("--prs")
    parser.add_argument("--notes", action="store_true")
    parser.add_argument("--notes-file")
    parser.add_argument("--check-pr", type=int)
    args = parser.parse_args()

    # The notes go to a console that may not be UTF-8 (Windows' code page), and they hold × and –.
    sys.stdout.reconfigure(encoding="utf-8")

    try:
        if args.check_pr is not None:
            check_pull_request(args.check_pr)
        elif args.notes:
            print_notes(args)
        else:
            make_release(args)
    except ReleaseError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
