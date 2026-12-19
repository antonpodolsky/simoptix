# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes the tests of JUnit XML files as a Markdown table, for the job summary of a check on GitHub:
a row for each test, with its result, its time, and the start of what failed or why it was skipped.
GoogleTest (through CTest) and pytest write such files.

Usage, from the repo's root:
  python -I .agents\\skills\\dev\\junit_summary.py <title> <file or folder> ... [--markdown FILE]

A folder stands for each .xml file in it and below it. --markdown appends the table to FILE
($GITHUB_STEP_SUMMARY on GitHub); without it, the table is printed. The exit code is 0, also when a test
failed: the test run's own exit code fails the check. It is 2 when a file can't be read.
"""

import argparse
import os
import re
import sys
from xml.etree import ElementTree


def xml_files(paths):
    files = []

    for path in paths:
        if os.path.isdir(path):
            for folder, _, names in os.walk(path):
                files += [os.path.join(folder, name) for name in sorted(names) if name.endswith(".xml")]
        else:
            files.append(path)

    return files


def detail(text):
    """The start of a failure's or a skip's message, without the source line that GoogleTest puts first."""
    lines = [line.strip() for line in (text or "").strip().splitlines() if line.strip()]

    if lines and re.search(r":\d+$", lines[0]):
        lines = lines[1:]

    text = " ".join(lines)
    return text if len(text) <= 300 else text[:300] + "..."


def cell(text):
    """Text for a table cell: one line, with its | escaped, and with no HTML for GitHub to render."""
    text = text.replace("&", "&amp;").replace("<", "&lt;")
    return text.replace("\n", " ").replace("|", "\\|")


def test_rows(path):
    """Each test case of the file: its name, result, time and detail."""
    rows = []

    for case in ElementTree.parse(path).getroot().iter("testcase"):
        suite = case.get("classname", "").rsplit(".", 1)[-1]
        name = f"{suite}.{case.get('name', '')}" if suite else case.get("name", "")
        problem = case.find("failure")
        problem = case.find("error") if problem is None else problem
        skipped = case.find("skipped")

        if problem is not None:
            result, why = "failed", detail(problem.get("message") or problem.text)
        elif skipped is not None or case.get("result") == "skipped":
            result = "skipped"
            why = detail(skipped.get("message") or skipped.text) if skipped is not None else ""
        else:
            result, why = "passed", ""

        rows.append((name, result, case.get("time", ""), why))

    return rows


def summary(title, rows):
    counts = {
        result: sum(1 for row in rows if row[1] == result) for result in ("passed", "failed", "skipped")
    }
    lines = [
        f"### {title}: {counts['passed']} passed, {counts['failed']} failed, {counts['skipped']} skipped",
        "",
        "| Test | Result | Time (s) | Detail |",
        "| --- | --- | --- | --- |",
    ]
    lines += [f"| {cell(name)} | {result} | {time} | {cell(why)} |" for name, result, time, why in rows]
    return lines


def main():
    parser = argparse.ArgumentParser(description="Writes JUnit XML files' tests as a Markdown table.")
    parser.add_argument("title")
    parser.add_argument("paths", nargs="+")
    parser.add_argument("--markdown", help="append the table to this file")
    args = parser.parse_args()
    rows = []

    try:
        for path in xml_files(args.paths):
            rows += test_rows(path)
    except (OSError, ElementTree.ParseError) as error:
        print(f"cannot read a file: {error}")
        return 2

    text = "\n".join(summary(args.title, rows)) + "\n"

    if args.markdown:
        with open(args.markdown, "a", encoding="utf-8") as file:
            file.write(text)
    else:
        print(text, end="")

    return 0


if __name__ == "__main__":
    sys.exit(main())
