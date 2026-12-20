# Copyright (C) 2026 Anton Podolsky
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compares two of pipeline_replay's golden files (--golden) run by run, as the refactor guard of
.agents\\skills\\dev\\reference\\e2e.md does.

A golden file holds every output of the pipeline over a fixed set of runs. A run starts at its
`# <input> <settings>` line. The Pipeline output test (pipeline_output_test.cpp) compares a golden file with
the expected output in golden_expected.txt.

Usage:
  python -I src\\vr_mirror\\e2e\\pipeline_replay\\golden_compare.py <before> <after>

The exit code is 0 when the outputs are the same, 1 when they differ, and 2 when a file can't be read.
"""

import argparse
import sys


def read_runs(path):
    """Returns {run label: its lines} and the labels in the file's order."""
    runs = {}
    order = []
    label = None

    with open(path, encoding="utf-8") as file:
        for line in file:
            if line.startswith("# "):
                label = line[2:].rstrip("\n")
                order.append(label)
                runs[label] = []
            elif label is not None:
                runs[label].append(line)

    return runs, order


def first_difference(before, after):
    """The number of the first line of a run (1 = the line after its label) that differs."""
    for number, (old, new) in enumerate(zip(before, after), start=1):
        if old != new:
            return number

    return min(len(before), len(after)) + 1


def compare_files(before_path, after_path):
    """The report's lines, and whether nothing changed."""
    before, before_order = read_runs(before_path)
    after, after_order = read_runs(after_path)

    changed = [
        (label, first_difference(before[label], after[label]))
        for label in after_order
        if label in before and before[label] != after[label]
    ]
    added = [label for label in after_order if label not in before]
    removed = [label for label in before_order if label not in after]
    total = len(after_order)

    if not changed and not added and not removed:
        return [f"pipeline_replay --golden: identical to the other file, all {total} runs."], True

    lines = [
        (
            f"pipeline_replay --golden: {len(changed)} of {total} runs changed against the other file, "
            f"{len(added)} new, {len(removed)} gone."
        )
    ]
    lines += [f"- changed: `{label}`, from its line {line}" for label, line in changed]
    lines += [f"- new: `{label}`" for label in added]
    lines += [f"- gone: `{label}`" for label in removed]
    return lines, False


def main():
    parser = argparse.ArgumentParser(description="Compares two pipeline_replay golden files, run by run.")
    parser.add_argument("before")
    parser.add_argument("after")
    args = parser.parse_args()

    try:
        lines, same = compare_files(args.before, args.after)
    except OSError as error:
        print(f"cannot read a file: {error}")
        return 2

    print("\n".join(lines))
    return 0 if same else 1


if __name__ == "__main__":
    sys.exit(main())
