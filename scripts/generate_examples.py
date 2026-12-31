#!/usr/bin/env python3
"""Generate C files for every XML example with the LVGL Pro CLI (`lvglpro`).

The CLI only operates on a project, so this script copies the example XMLs to
`examples/xml_project/screens/`, runs `lvglpro generate` once, and copies each
generated `_gen.c` back beside its source XML. It then runs the
`cleanup_examples.py` transformations and wraps each file in an
`#if LV_USE_<topic> && LV_BUILD_EXAMPLES` build guard.

Finally the script rewrites each touched topic's `lv_example_<topic>.h` (one
prototype per `.c` on disk), runs `code-format.py examples` to astyle the
output, and removes everything the CLI generated from `examples/xml_project/`
so it can't collide with the host project's source globbing.

USAGE
-----
    python scripts/generate_examples.py [--cli /path/to/lvglpro] [paths...]

Install the CLI with `npm install --global @lvgl/lvglpro` and sign in with
`lvglpro login`.

Without paths, every XML under `examples/` is processed except those inside
`examples/xml_project/` and the top-level `project.xml` / `globals.xml`.
Paths may be individual XML files or directories to recurse into.
"""

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

# Reuse the transformation pipeline from the sibling cleanup script instead
# of shelling out — calling `process()` directly is faster and avoids a full
# walk of `examples/` on every generated file.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import cleanup_examples  # noqa: E402

REPO_ROOT = Path(__file__).resolve().parent.parent
EXAMPLES_DIR = REPO_ROOT / "examples"
PROJECT_DIR = EXAMPLES_DIR / "xml_project"
SCREENS_DIR = PROJECT_DIR / "screens"
CODE_FORMATTER = REPO_ROOT / "scripts" / "code-format.py"

# Files at the examples/ root that are project metadata, not examples.
ROOT_METADATA = {"project.xml", "globals.xml"}

# Topic folders whose name has no matching `LV_USE_<TOPIC>` macro: LVGL always
# builds scroll handling, the style system, and the base `lv_obj` widget in, and
# `get_started` is a mix of widgets. An undefined macro would make the `#if`
# false and silently drop every example in these folders, so they are gated on
# the widgets each example uses instead.
TOPICS_WITHOUT_LV_USE = {"scroll", "styles", "obj", "get_started"}

# Categories that group several independent topics, each with its own
# `LV_USE_<TOPIC>` macro and `lv_example_<topic>.h` header. For these the
# topic folder is `examples/<category>/<topic>`. Every other category is
# itself a single topic (e.g. `scroll`, `styles`), so its topic folder is
# `examples/<category>`.
#
# Widget examples are flat (`widgets/<topic>/lv_example_*.xml`); `layouts`
# and `libs` still nest a feature folder
# (`<category>/<topic>/<feature>/lv_example_*.xml`). Resolving the topic by
# category rather than by directory depth handles both layouts uniformly.
MULTI_TOPIC_CATEGORIES = {"widgets", "layouts", "libs"}


def find_example_xmls() -> list[Path]:
    """Return every example XML under `examples/` worth processing.

    Excludes the working project tree (`examples/xml_project/`) and the
    top-level metadata XMLs.
    """
    targets = []
    for xml in EXAMPLES_DIR.rglob("*.xml"):
        if PROJECT_DIR in xml.parents:
            continue
        if xml.parent == EXAMPLES_DIR and xml.name in ROOT_METADATA:
            continue
        targets.append(xml)
    return sorted(targets)


def resolve_cli(cli_arg: str | None) -> str:
    """Return the path of the LVGL Pro CLI: `--cli` if given, else from PATH."""
    found = shutil.which(str(Path(cli_arg).expanduser()) if cli_arg else "lvglpro")
    if found:
        return found
    sys.exit(
        f"{cli_arg or 'lvglpro'} not found. Install the LVGL Pro CLI with "
        "`npm install --global @lvgl/lvglpro`, or pass --cli /path/to/lvglpro"
    )


def run_generator(cli_path: str) -> bool:
    """Run `lvglpro generate` on the working project. Return True on success.

    `--force` is needed because the generated files are removed after each run,
    which the CLI's change detection doesn't know about.
    """
    result = subprocess.run(
        [cli_path, "--plain", "generate", "--force", str(PROJECT_DIR)],
        cwd=REPO_ROOT,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
    )
    if result.returncode != 0:
        sys.stderr.write(
            f"  ! lvglpro failed (exit {result.returncode}):\n{result.stdout}\n"
        )
    return result.returncode == 0


def generate_all(xmls: list[Path], cli_path: str) -> int:
    """Generate the C file of every XML. Return the number of generated files."""
    # The stem becomes the C function name, so it has to be unique anyway.
    stems = [xml.stem for xml in xmls]
    duplicates = sorted({s for s in stems if stems.count(s) > 1})
    if duplicates:
        sys.exit(f"duplicated example names: {', '.join(duplicates)}")

    shutil.rmtree(SCREENS_DIR, ignore_errors=True)
    SCREENS_DIR.mkdir(parents=True)
    for xml in xmls:
        shutil.copyfile(xml, SCREENS_DIR / xml.name)

    if not run_generator(cli_path):
        return 0

    ok = 0
    for xml in xmls:
        generated_c = SCREENS_DIR / f"{xml.stem}_gen.c"
        if not generated_c.exists():
            sys.stderr.write(f"  ! {generated_c.name} was not generated\n")
            continue
        target_c = xml.with_suffix(".c")
        shutil.copyfile(generated_c, target_c)
        cleanup_examples.process(target_c)
        wrap_with_build_guard(xml, target_c)
        ok += 1
    return ok


def _topic_dir_for(xml: Path) -> Path:
    """Return the topic folder for an example XML.

    The topic folder owns the shared `lv_example_<topic>.h` header and maps
    to the `LV_USE_<TOPIC>` build guard. For a multi-topic category
    (`widgets`/`layouts`/`libs`) it is `examples/<category>/<topic>`;
    otherwise the category folder itself is the topic. Computed from the
    category, not the directory depth, so flat widget examples
    (`widgets/<topic>/lv_example_*.xml`) and still-nested layouts/libs
    (`<category>/<topic>/<feature>/...`) both resolve correctly.
    """
    if EXAMPLES_DIR not in xml.parents:
        return xml.parent
    parts = xml.relative_to(EXAMPLES_DIR).parts
    if parts[0] in MULTI_TOPIC_CATEGORIES and len(parts) >= 3:
        return EXAMPLES_DIR / parts[0] / parts[1]
    return EXAMPLES_DIR / parts[0]


def _guard_expr_for(xml_path: Path) -> str:
    """Return the `#if` expression for an example, derived from its topic.

    The topic folder name maps to `LV_USE_<TOPIC>` (e.g. `canvas` →
    `LV_USE_CANVAS`, `flex` → `LV_USE_FLEX`). Topics in
    `TOPICS_WITHOUT_LV_USE` have no such macro and are gated on the widgets
    the example uses.
    """
    topic = _topic_dir_for(xml_path).name
    if topic in TOPICS_WITHOUT_LV_USE:
        widgets = sorted(set(re.findall(r"<lv_([a-z0-9]+)", xml_path.read_text())) - {"obj"})
        return " && ".join([f"LV_USE_{w.upper()}" for w in widgets] + ["LV_BUILD_EXAMPLES"])
    return f"LV_USE_{topic.upper()} && LV_BUILD_EXAMPLES"


# First `#include` line in the cleaned file. `cleanup_examples` collapses the
# include block to a single relative `lvgl.h`, so the first match is it; the
# `#if` is inserted right after so the guard wraps everything below the
# include (mirroring the hand-written examples).
_FIRST_INCLUDE_RE = re.compile(
    r"^#include[ \t]+[\"<][^\">\n]+[\">][ \t]*\n", re.MULTILINE
)
# Idempotency probe: an existing top-level guard already mentioning
# LV_BUILD_EXAMPLES means this file is already wrapped.
_EXISTING_GUARD_RE = re.compile(r"^#if\b.*\bLV_BUILD_EXAMPLES\b", re.MULTILINE)


def wrap_with_build_guard(xml_path: Path, c_path: Path) -> None:
    """Wrap a cleaned example C file in its `#if … #endif` build guard.

    Inserts `#if <expr>` directly after the include line and appends
    `#endif` at EOF. Idempotent: a file that already carries a
    `LV_BUILD_EXAMPLES` guard is left untouched.
    """
    text = c_path.read_text()
    if _EXISTING_GUARD_RE.search(text):
        return

    m = _FIRST_INCLUDE_RE.search(text)
    if not m:
        sys.stderr.write(
            f"  ! no #include found in {c_path.name}, skipping build guard\n"
        )
        return

    guard = f"#if {_guard_expr_for(xml_path)}\n"
    text = text[: m.end()] + guard + text[m.end():]
    c_path.write_text(text.rstrip() + "\n#endif\n")


# The per-widget header is rewritten wholesale on every run. Every prototype
# comes from a `.c` file actually present in the widget's folder — there is
# no marker / preserved-region machinery.
#
# Convention used to map `.c` file → prototype. Both forms map to
# `void lv_example_<stem>(void)`:
#   * `<topic>/lv_example_<stem>.c`            → directly in the topic folder
#     (every widget example, plus C-only examples anywhere).
#   * `<topic>/<feature>/lv_example_<stem>.c`  → still-nested layouts/libs.
HEADER_TEMPLATE = """\
/**
 * @file {header_name}
 *
 */

#ifndef {guard}
#define {guard}

#ifdef __cplusplus
extern "C" {{
#endif

{prototypes}

#ifdef __cplusplus
}} /*extern "C"*/
#endif

#endif /*{guard}*/
"""


def _collect_prototypes(topic_dir: Path) -> list[str]:
    """Return prototype lines for every `.c` example under `topic_dir`.

    Examples sit either directly in the topic folder (every widget example
    and any C-only example) or in a feature subfolder (still-nested
    layouts/libs). Both globs are unioned so the header lists them all,
    each using the bare file stem as the function name (`void <stem>(void)`).
    """
    nested_stems = {c.stem for c in topic_dir.glob("*/lv_example_*.c")}
    direct_stems = {c.stem for c in topic_dir.glob("lv_example_*.c")}

    return [f"void {stem}(void);" for stem in sorted(nested_stems | direct_stems)]


def write_topic_headers(touched: list[Path]) -> list[Path]:
    """Rewrite `lv_example_<topic>.h` from the `.c` files on disk.

    No markers, no preserved region. Adding or removing a `.c` file
    (XML- or hand-written) automatically reshapes the header on the next
    run.
    """
    topic_dirs = {_topic_dir_for(xml) for xml in touched}
    written: list[Path] = []
    for topic_dir in sorted(topic_dirs):
        if not topic_dir.is_dir() or EXAMPLES_DIR not in topic_dir.parents:
            continue
        topic = topic_dir.name
        prototypes = _collect_prototypes(topic_dir)
        if not prototypes:
            continue
        header_path = topic_dir / f"lv_example_{topic}.h"
        guard = f"LV_EXAMPLE_{topic.upper()}_H"
        header_path.write_text(
            HEADER_TEMPLATE.format(
                header_name=header_path.name,
                guard=guard,
                prototypes="\n".join(prototypes),
            )
        )
        written.append(header_path)
    return written


def cleanup_project_files() -> None:
    """Remove everything the CLI generated under `examples/xml_project/`.

    The generated `.c`/`.h` files would collide with the host project's source
    globbing, and the CLI re-creates whatever it needs on the next run.
    """
    shutil.rmtree(SCREENS_DIR, ignore_errors=True)
    shutil.rmtree(PROJECT_DIR / "preview-build", ignore_errors=True)
    for pattern in ("*.c", "*.h", "*.cmake", "CMakeLists.txt", ".cache.json"):
        for f in PROJECT_DIR.rglob(pattern):
            f.unlink()


def format_examples() -> None:
    """Run the project's astyle wrapper on the examples tree."""
    if not CODE_FORMATTER.exists():
        sys.stderr.write(
            f"  ! formatter not found at {CODE_FORMATTER}, skipping format step\n"
        )
        return
    subprocess.run(
        [sys.executable, str(CODE_FORMATTER), "examples"],
        cwd=REPO_ROOT,
    )


def collect_targets(paths: list[str]) -> list[Path]:
    """Expand user-supplied paths into a flat list of XML files."""
    out: list[Path] = []
    for raw in paths:
        p = Path(raw).resolve()
        if p.is_dir():
            out.extend(sorted(p.rglob("*.xml")))
        elif p.suffix == ".xml" and p.is_file():
            out.append(p)
        else:
            sys.stderr.write(f"skipping (not an XML or directory): {p}\n")
    return out


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        description="Generate C files for XML examples with the LVGL Pro CLI."
    )
    parser.add_argument(
        "--cli",
        help="path to the lvglpro executable (defaults to a PATH lookup)",
    )
    parser.add_argument(
        "paths",
        nargs="*",
        help="specific XML files or directories to process; defaults to every "
             "example under examples/",
    )
    args = parser.parse_args(argv)

    cli_path = resolve_cli(args.cli)
    targets = collect_targets(args.paths) if args.paths else find_example_xmls()

    if not targets:
        print("No XML examples found.")
        return 0

    # `finally` guarantees the cleanup runs even if generation raises, so the
    # tree never keeps globbable xml_project `.c`/`.h` files behind.
    ok = 0
    try:
        print(f"generating {len(targets)} example(s)")
        ok = generate_all(targets, cli_path)
        if ok == 0:
            return 1

        headers = write_topic_headers(targets)
        for h in headers:
            rel = h.relative_to(REPO_ROOT) if REPO_ROOT in h.parents else h
            print(f"wrote header: {rel}")

        print("formatting examples/ via scripts/code-format.py")
        format_examples()
    finally:
        cleanup_project_files()

    print(f"\n{ok} of {len(targets)} examples generated.")
    return 0 if ok == len(targets) else 1


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
