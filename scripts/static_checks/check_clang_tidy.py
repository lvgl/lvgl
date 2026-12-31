#!/usr/bin/env python3
"""
Run clang-tidy on LVGL's own sources.

The checks are configured in `.clang-tidy`.
clang-tidy requires a build as it scans the code based on the build configuration
as such this script will run the configure step (not a full build) of each test
configuration listed in DEFAULT_BUILD_OPTIONS and runs clang-tidy on that configured build.
Error reported multiple times from different builds are deduplicated.

Usage:
    check_clang_tidy.py [--build-options NAME ...] [--clang-tidy-version VERSION]
                        [--report FILE]

    With no arguments the configurations in DEFAULT_BUILD_OPTIONS are scanned.
    They are only configured, not built:

        check_clang_tidy.py
        check_clang_tidy.py --build-options OPTIONS_TEST_VG_LITE

Exit codes:
  0 - no findings
  1 - one or more findings
  2 - clang-tidy couldn't scan every file
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

sys.path.insert(0, str(ROOT / "scripts"))
sys.path.insert(0, str(ROOT / "tests"))
import main as lvgl_tests
from pr_report import write_report

# Add a configuration here once it has no findings
DEFAULT_BUILD_OPTIONS = [
    "OPTIONS_TEST_SYSHEAP",
    "OPTIONS_TEST_VG_LITE",
    "OPTIONS_TEST_NANOVG",
]

# LVGL's own files: src/ and include/, without the third party sources
OWN_FILES = (
    r"(?:include|src)/(?!"
    # Only the lv_* files are LVGL's own
    r"libs/(?:.*/)?(?!lv_)[^/]*$"
    r"|debugging/vg_lite_tvg/"
    r"|drivers/opengles/glad/"
    r")"
)

# A pull request comment has a size limit
MAX_REPORTED_FINDINGS = 50

LOCATION_RE = re.compile(r"^(/[^:]+):(\d+:\d+: .*)$")
FINDING_RE = re.compile(r"^([^:]+):(\d+):\d+: (warning|error): (.*) \[([^\]]+)\]$")


def find_tool(name: str, version: str | None) -> str:
    if version:
        name = f"{name}-{version}"
    path = shutil.which(name)
    if not path:
        print(f"{name} not found")
        sys.exit(2)
    return path


def normalize(line: str) -> str:
    """Make the path at the start of a line relative to the repository.

    A header is reported with the path it was included with
    (src/core/../misc/lv_log.h), which is different in every file."""
    match = LOCATION_RE.match(line)
    if not match:
        return line
    path = os.path.normpath(match[1])
    if path.startswith(f"{ROOT}{os.sep}"):
        path = os.path.relpath(path, ROOT)
    return f"{path}:{match[2]}"


def parse(output: str) -> dict[str, list[str]]:
    """Return the findings, each with the lines that explain it."""
    findings: dict[str, list[str]] = {}
    context: list[str] = []
    for line in map(normalize, output.splitlines()):
        match = FINDING_RE.match(line)
        if match:
            context = []
            # Third party headers are reported too. They only matter if they don't compile
            if match[3] == "warning" and not re.match(OWN_FILES, match[1]):
                continue
            # The same finding can come with a different explanation
            findings.setdefault(line, context)
        elif line.strip():
            context.append(line)
    return findings


def scan(options_name: str, version: str | None) -> tuple[dict[str, list[str]], bool]:
    """Return the findings of a build configuration, and if every file was scanned."""
    # Not the build directory of the tests, it can belong to a container
    build_dir = lvgl_tests.get_build_dir(options_name) + "_clang_tidy"
    try:
        lvgl_tests.configure_tests(options_name, "Debug", build_dir)
    except subprocess.CalledProcessError:
        return {}, False

    result = subprocess.run(
        [
            find_tool("run-clang-tidy", version),
            "-clang-tidy-binary",
            find_tool("clang-tidy", version),
            "-quiet",
            "-hide-progress",
            "-p",
            build_dir,
            f"^{re.escape(str(ROOT))}/{OWN_FILES}",
        ],
        cwd=ROOT,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        errors="replace",
    )
    # Warnings don't change the exit code: it's only set if a file can't be compiled
    if result.returncode != 0:
        print(result.stderr)
    return parse(result.stdout), result.returncode == 0


def sort_key(finding: str) -> tuple[str, int, str]:
    match = FINDING_RE.match(finding)
    return match[1], int(match[2]), finding


def report(path: str, findings: list[str], complete: bool) -> None:
    count = f"{len(findings)} finding" + ("" if len(findings) == 1 else "s")
    if not complete:
        icon, summary = "fail", f"the scan failed, {count}"
    elif findings:
        icon, summary = "fail", count
    else:
        icon, summary = "ok", "no findings"

    lines = []
    for finding in findings[:MAX_REPORTED_FINDINGS]:
        file, line, _, message, check = FINDING_RE.match(finding).groups()
        lines.append(f"- `{file}:{line}`: {message} (`{check}`)")
    if len(findings) > MAX_REPORTED_FINDINGS:
        lines.append(
            f"- and {len(findings) - MAX_REPORTED_FINDINGS} more, see the job log"
        )

    write_report(
        path,
        section="clang-tidy",
        icon=icon,
        summary=summary,
        details="\n".join(lines),
    )


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    parser.add_argument(
        "--build-options",
        nargs="+",
        default=DEFAULT_BUILD_OPTIONS,
        choices=[*lvgl_tests.build_only_options, *lvgl_tests.test_options],
        help="the build configurations of tests/main.py to scan",
    )
    parser.add_argument(
        "--clang-tidy-version",
        help="run clang-tidy-<version> instead of the default clang-tidy",
    )
    parser.add_argument(
        "--report", type=os.path.abspath, help="write a PR report file"
    )
    args = parser.parse_args()

    findings: dict[str, list[str]] = {}
    complete = True
    for options_name in args.build_options:
        found, scanned = scan(options_name, args.clang_tidy_version)
        complete = complete and scanned
        for finding, context in found.items():
            findings.setdefault(finding, context)

    ordered = sorted(findings, key=sort_key)
    print()
    for finding in ordered:
        print("\n".join([finding, *findings[finding], ""]))

    if args.report:
        report(args.report, ordered, complete)

    if not complete:
        print("clang-tidy couldn't scan every file, see above")
        sys.exit(2)
    if ordered:
        print(f"Found {len(ordered)} clang-tidy finding(s)")
        sys.exit(1)
    print("OK: no clang-tidy findings")


if __name__ == "__main__":
    main()
