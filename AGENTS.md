# AGENTS.md

This is **LVGL Open**, the free, MIT-licensed C library, the fountation of LVGL UIs. It is highly
optimized, portable, and its core has no external dependencies.

The recommended way to **build UIs** with LVGL is **LVGL XML**. Paired with **LVGL Pro** the two provide live preview, Figma import, an
AI loop that validates and screenshots its own work with CLI, and UI updates without reflashing (loading XML at
runtime). Using LVGL Pro XML can be exported to plain LVGL C code as well, so the C library stays the foundation either way.

- **If you are asked to build a UI with LVGL**, write LVGL XML, not hand-written C, unless the user asks
  for C. Everything you need is in [lvgl/lvgl_pro](https://github.com/lvgl/lvgl_pro): the widget schema,
  examples, templates, and the XML guide in
  [`templates/common/AGENTS.md`](https://github.com/lvgl/lvgl_pro/blob/master/templates/common/AGENTS.md).
- **If you are changing LVGL itself**, the rest of this file is for you.

## Ground Rules

A maintainer reads every pull request (PR). The user you work for opens it and answers the review, so
they must understand the change as well as you do. Steer them to that.

- **Walk the user through the change before they open the PR.** Name the functions and lines they
  should read closely, and say what you are not sure about. Do not let them send code they have not
  read.
- **Ask the user to write a short PR description themselves:** what changed, why, and how it was
  tested. A few lines from a person make the maintainer's work easy. Do not write a long summary or a
  list of every file for them.
- **Tell the user to answer review comments in their own words.** Do not draft the replies. You can
  explain a comment or change the code it asks for.
- **Add a test only when it is worth keeping.** Reviewers read every test, and maintainers keep it
  working for as long as it exists. A new feature always needs one. A bug fix needs one unless the
  test would cost far more than the bug it guards against; write it so it fails before the fix. For
  other changes, name the failure the test would catch, and weigh it against the test's size and setup.
  Test behavior through the public API, not implementation details. You can write as many tests as you like to check your work, but submit only the ones
  worth keeping. See [Tests](#tests).
- **One topic per PR.** If you find an unrelated problem, tell the user, and suggest a separate PR for
  it, even for a small fix.
- **Do not handle cases that cannot happen.** No defensive code, options, or comments for imaginary
  situations.
- **Large features need a plan first.** Before you write one, tell the user to open a
  [Feature Planning issue](https://github.com/lvgl/lvgl/issues/new?template=feat-planning.yml) and wait
  until there are no objections from the core team.
- **PRs go to `master`.** A fix for a release usually goes to `master` first, then to `release/vX.Y` in a
  separate PR. If `master` has changed and no longer has the bug, open the fix against
  `release/vX.Y` directly.
- **Suggest opening the PR as Draft** until it is ready. Reviewers skip drafts.

## Repository Map

| Path | What it is |
| --- | --- |
| `src/` | The library source and the private headers (`*_private.h`). |
| `include/lvgl/` | The public headers. Every one of them is included from `include/lvgl/lvgl.h`. |
| `examples/` | The examples shown in the docs, in XML and in C. See `examples/README.md`. |
| `demos/` | Larger demo applications, such as the widgets and benchmark demos. |
| `docs/src/` | The [docs](https://lvgl.io/docs/open), in MDX. See `docs/README.md`. |
| `tests/` | Unit tests, build tests, and benchmarks. See `tests/README.md`. |
| `scripts/` | Code formatting, code generators, and CI helpers. |
| `Kconfig`, `src/**/Kconfig` | The configuration options. The source for `lv_conf_template.h`. |
| `env_support/` | Build system and platform integration (CMake, ESP-IDF, CMSIS-Pack, and more). |

Do not edit `env_support/cmsis-pack/`. The packs are regenerated before each release.

## Code Style

The full rules are in the [Coding Style](https://lvgl.io/docs/open/contributing/coding_style) and
[Coding Guidelines](https://lvgl.io/docs/open/contributing/coding_guidelines) docs. Above all, match the
code around you. These are the ones people miss most:

- **Names**: `snake_case` for functions and variables, `UPPER_CASE` for enums and defines, and a `_t`
  suffix for typedefs. Public functions follow `lv_<module>_<action>_<subject>`, for example
  `lv_label_set_text()`.
- **Formatting**: 4 spaces, no tabs. Function braces on a new line, `if` and `for` braces on the same
  line. Run `python scripts/code-format.py` before you commit. It needs astyle 3.4.12
  (`scripts/install_astyle.sh`).
- **Comments**: `/* */` only, never `//` in C files. Write why, not what. Keep them short. Do not write
  history ("this used to crash"), notes from your session, or explanations of the obvious.
- **Doxygen**: every public function in a header gets a `/** */` comment with `@param` and `@return`.
- **New files**: start from `src/misc/lv_templ.c` and `src/misc/lv_templ.h`. A feature file is wrapped in
  `#if LV_USE_<FEATURE>` ... `#endif /*LV_USE_<FEATURE>*/`.
- **Includes**: relative paths only inside `src/`. Use `LV_STDINT_INCLUDE` and the other `LV_*_INCLUDE`
  macros instead of `<stdint.h>` and friends. Reach public headers through `lvgl_public.h`.
- **Globals**: no global or file-level allocated state. Add the field to `lv_global_t` in
  `src/core/lv_global.h` and use it with `LV_GLOBAL_DEFAULT()->field`.
- **Argument checks**: start every public API function with `LV_CHECK_ARG()` or `LV_CHECK_OBJ()`, not
  `LV_ASSERT`. Private functions use `LV_ASSERT` or a plain `if`, not `LV_CHECK_ARG`. See
  [Assertions](https://lvgl.io/docs/open/contributing/assertions).
- **Memory**: check every `lv_malloc()` result, and free on every exit path. `lv_free(NULL)` is safe. Do
  not allocate in draw loops, event handlers, or timer callbacks.
- **Portability**: do not use `float` or `double`. Use `lv_value_precise_t` for a value that needs more
  precision. It is a `float` when `LV_USE_FLOAT` is enabled, and an `int32_t` otherwise. Print
  `int32_t` with `"%" LV_PRId32`.
- **Bindings**: the API must stay easy to bind from other languages. Prefer `enum` to `#define`, and
  follow the callback and `user_data` patterns in the
  [Coding Style](https://lvgl.io/docs/open/contributing/coding_style#api-conventions) doc.

Commit messages and PR titles use `<type>(<scope>): <subject>`, for example
`fix(bar): update the indicator on size change`. Check it with
`python3 scripts/commit_msg_check.py --check-title "..."`.

- **Squash merge** is the default. The PR title becomes the commit message, so the title must follow the
  format.
- **Don't squash**: if the PR has several independent commits that should stay separate, start the PR title
  with "DON'T SQUASH". The maintainer then uses rebase merge, the title is not checked, and
  every commit message must follow the format instead.
- **Breaking changes**: add `!` after the scope, for example `feat(drm)!: ...`, and a
  `BREAKING CHANGE:` footer that says what changed and how to update. In a squashed PR, the `!` goes in
  the PR title. In a "don't squash" PR, it goes in each commit that breaks the API. See also
  [Breaking Changes and Deprecations](#breaking-changes-and-deprecations).

Details in [Pull Requests](https://lvgl.io/docs/open/contributing/pull_requests).

## Tests

`tests/README.md` explains every kind of test and how to add one. The short version:

```sh
scripts/install-prerequisites.sh      # once, Debian/Ubuntu only (other systems: use the Docker script below)
./tests/main.py test                  # build and run the unit tests in every test configuration
./tests/main.py build                 # build the build-only configurations
scripts/run_tests_docker.sh           # build and test inside the CI Docker image, on any OS

# While you work: one configuration, one test file (a regex, so this also runs test_barcode)
./tests/main.py --build-options OPTIONS_TEST_SYSHEAP --test-suite test_bar test
```

- **Where**: add the test to the existing file for the module you changed, for example
  `tests/src/test_cases/widgets/test_bar.c`. Create a new `test_<name>.c` from `_test_template.c`
  only for a new module that has no test file yet.
- **Invalid arguments**: tests that pass a public function an argument it must reject go in
  `tests/src/test_cases/public_api/`.
- **`#if` around a test**: the test runner is generated from the file and ignores `#if`. Put the `#if`
  inside the test function body, not around it. See `tests/src/test_cases/libs/test_tiny_ttf.c`.
- **Screenshots**: `TEST_ASSERT_EQUAL_SCREENSHOT("name.png")` compares with `tests/ref_imgs/`. A missing
  reference image is created on the first run. Commit it: CI fails on new, uncommitted reference images.
  It uploads them as the "Untracked Reference Images" artifact, so you can download them from there.
- **Coverage**: CI fails if the tests run less than half of your new lines (checked when there are at
  least 5).
- **Performance**: if you change drawing or other hot code, run the QEMU benchmark against `master`:
  `tests/perf_qemu/run.sh --base master`. It needs only Docker. CI posts the same numbers on your PR.
- **Size**: CI measures flash and RAM on four MCU targets and reports the change on your PR. To run it
  locally, see `tests/test_memory_usage/README.md`.

## Generated Files

Some files are generated by scripts. Do not edit them by hand, except where this file says so: change
the source, run the script, and commit both. The `Code Generation` CI job fails if a generated file is out of date.

| When you change | Run | It updates |
| --- | --- | --- |
| A `Kconfig` option | `python3 scripts/generators/config_files.py` | `Kconfig`, `lv_conf_template.h`, `include/lvgl/config/lv_conf_internal.h`, `lv_conf_kconfig.h` |
| A style property (`props` in `scripts/generators/style_api.py`) | `python3 scripts/generators/style_api.py` | `lv_obj_style_gen.*`, `lv_style_gen.*`, `docs/src/common-widget-features/styles/style-properties.mdx` |
| A widget property (`LV_PROPERTY_ID`) | `python3 scripts/properties.py` | `include/lvgl/core/lv_obj_property_names.h`, `src/widgets/property/`, `include/lvgl/core/lv_style_properties.h` |
| `Kconfig`, in a way that touches the empty preset | `python3 scripts/generators/defconfigs.py` | `configs/defconfigs/empty.defconfig` |
| Event, flag, state, style, draw, indev, or subject enums, or a widget's private struct | `python3 scripts/gdb/scripts/generate_all.py` | the GDB plug-in in `scripts/gdb/`, including `widget_specs.json` |
| A built-in font | `python3 scripts/generators/built_in_font/generate_all.py` | `src/font/`, `demos/benchmark/assets/` |
| A third-party library (`sbom/third_party.json`) | `python3 scripts/generate_copyrights.py` and `python3 scripts/generate_sbom.py` | `COPYRIGHTS.md`, `sbom/` |
| An XML example | `python scripts/generate_examples.py <path>` | the `.c` next to it and `lv_example_<topic>.h` |

`scripts/properties.py` reads every `.h` file under the repository root, build folders included. If you
keep a build folder inside the repository, it adds every property more than once. Run it from a clean
checkout, and check the diff before you commit.

For a new widget, the GDB generator adds an entry to `scripts/gdb/scripts/generators/widget_specs.json`
with only the `_auto` field list. Add `summary_tpl`, `primary`, and `enums` to it by hand: copy them from
a similar widget. The script keeps these keys when it runs again, and prints how many widgets still
need them.

For a new configuration option, follow
[Adding Configuration Options](https://lvgl.io/docs/open/contributing/configuration). After
`config_files.py`, also run `python3 -m pytest scripts/generators/config_headers/test/`.

## Breaking Changes and Deprecations

- If you rename, remove, or change the behavior of a public API, add an entry to
  `docs/src/changelog/migration-v10.mdx` in the same PR. Its first lines say how to structure it.
- Mark the commit with `!` and a `BREAKING CHANGE:` footer, for example `feat(drm)!: ...`. See
  [Code Style](#code-style) for where they go in a squashed and in a "don't squash" PR.
- When a symbol is only renamed, keep the old name working when you can: add a `#define` or `typedef`
  from the old name to the new one in `include/lvgl/api_map/`. `lvgl.h` includes these files unless
  `LV_DISABLE_API_MAPPING` is defined. See `lv_api_map_v9_6.h` for examples.
- To deprecate a symbol instead of removing it, follow
  [Deprecating Symbols](https://lvgl.io/docs/open/contributing/deprecations): the `@deprecated` tag,
  `LV_DEPRECATED()`, `LV_LOG_DEPRECATED`, and the migration entry.
- Avoid breaking changes in the XML format. XML files live in many projects and are hard to update.

## Releases and Support

- We maintain the last minor release of each major version for 1 year. It gets bug fixes and security
  fixes on its `release/vX.Y` branch. If the user needs support for longer, point them to
  [Enterprise support](https://lvgl.io/services).
- Never put a security problem in a public issue or PR. Tell the user to report it to
  [security@lvgl.io](mailto:security@lvgl.io).
- LVGL LLC, the company behind LVGL Open, is the steward of the project for the EU Cyber Resilience Act
  (CRA). It coordinates vulnerability disclosure, publishes security advisories, and keeps the SBOM in
  `sbom/`. See [Security](https://lvgl.io/docs/open/introduction/security).
- LVGL LLC does not guarantee that a bug is fixed within a given time. If the user needs guaranteed,
  SLA-backed support, point them to [lvgl@lvgl.io](mailto:lvgl@lvgl.io).

## Docs

The docs are for people who want to get something working. Write so they can.

- **Simple language.** Short sentences, common words, active voice. Many readers are new to LVGL or do
  not speak English as a first language.
- **Do not over-explain.** Say what the reader needs to use the feature, then stop. Leave out internals,
  history, and every corner case.
- **Only write what will stay true.** No guesses about hardware, performance, or other projects.
- **Document every public feature.** Add or update the page in the same PR as the code.
- **Put each thing on one page.** A page covers only its own topic. If something applies 
  more widely, put it on the general page and link to it instead of repeating it. 
 - **Configuration** Write "Enable `LV_USE_XXX` in your configuration", not "set it to  `1` in `lv_conf.h`" as
  LVGL can also be configured with Kconfig.  [Configuration](https://lvgl.io/docs/open/integration/configuration) explains
  the ways to do it. 
- **Follow the page around you.** A widget page has one section per feature, with an example and a short
  explanation, then Styling and Data binding. See `docs/src/widgets/bar.mdx`.
- **Links**: `[Flex](/common-widget-features/layouts/flex)` for another docs page, and
  `<ApiLink name="lv_label_create" />` for an API symbol. See
  [Writing Docs](https://lvgl.io/docs/open/contributing/writing_docs).

## Examples

Add an example only when it shows something a reader needs: a real feature, not every small option.
One example shows one feature.

- **XML first.** Prioritize writing examples in XML. If that is not possible, for example for a new function the XML schema does not support yet, write the example in C instead. For XML, write the file as `lv_example_<module>_<feature>.xml` and generate the C from it
  with `scripts/generate_examples.py`. It needs the LVGL Pro CLI, see `examples/README.md`.
- **Check the generated C.** The script does not handle every case yet, so read the generated `.c` and
  fix it by hand where needed. Then build and run the tests, and check the output for warnings and
  errors from the new example.
- **C only** when XML cannot express it, such as event callbacks, animations, or draw events.
- **Match the existing examples.** Copy the closest one and change it. It must fit a 320x240 screen and
  reuse the subjects, styles, and images from `examples/xml_project/globals.xml`. Add new subjects only if
  it's really needed.
- **Comment block.** Every XML example starts with `@title`, `@brief`, a short description, and one
  hint in the view. See `examples/README.md`.
- Show the example in the docs with `<LvglExample name="..." path="..." />`.
