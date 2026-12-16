# LVGL Examples

The examples shown in the widget documentation live here. The fastest way to
add one is to **copy an existing example next to the one you're adding** and
adjust it — the surrounding files already follow every convention.

## Two kinds

- **XML (preferred)** — `lv_example_<module>_<feature>.xml` in its own
  `<module>/<feature>/` folder. Use for anything declarative: layout,
  styling, properties, data binding. The C examples are generated from it, see below.
- **C-only** — `lv_example_<module>_<feature>.c` directly in the `<module>/`
  folder. Use only when the point is imperative C that XML can't express
  (event callbacks, animations, draw events), or a feature XML doesn't
  support yet.

Most widgets need many XML examples and zero or one C-only example.

## Good examples to copy

- XML: [`widgets/arc/lv_example_arc_set_angles.xml`](widgets/arc/lv_example_arc_set_angles.xml)
- XML with data binding: [`widgets/slider/lv_example_slider_bind_value.xml`](widgets/slider/lv_example_slider_bind_value.xml)
- C-only: [`widgets/arc/lv_example_arc_event.c`](widgets/arc/lv_example_arc_event.c)

## Generating the C

You write `.xml`; a script produces the shipped `.c`. **Never hand-edit a
generated `.c`** — your changes will be overwritten.

```bash
python scripts/generate_examples.py [path ...]   # all examples if no path
```

Run it after every new or edited XML, then build to confirm it compiles.
The script formats the generated `.c` files with `scripts/code-format.py`, and
removes the project files the CLI generates in `examples/xml_project/`.

The generator uses the [LVGL Pro CLI](https://lvgl.io/docs/pro/cli). Install
(or update) it and sign in once:

```bash
npm install --global @lvgl/lvglpro
lvglpro login
```

The script picks up `lvglpro` from your `PATH`, or point at it explicitly:

```bash
python scripts/generate_examples.py --cli /path/to/lvglpro [path ...]
```

## Hard rules

- **Fit 320×240** — every example runs in that target (see
  [`xml_project/project.xml`](xml_project/project.xml)). Size widgets to fit.
- **Reuse shared resources** — subjects, consts, styles and images come from
  [`xml_project/globals.xml`](xml_project/globals.xml). Don't invent
  per-example subjects; add to `globals.xml` only if nothing fits.
- **One example = one feature.** Show a meaningful variation, not defaults.
- Each example is surfaced in the docs with `<LvglExample>`.

## Comments

Every XML example opens with a comment block directly above `<screen>`,
plus one in-view hint. Keep the layers distinct — never repeat a sentence:

- **`@title`** — short, capitalized; mirrors the on-screen label. No "XML".
- **`@brief`** — one sentence, less than 80 chars, ending with a period.
- **Description** — 2–3 sentences after `@brief`: name the *specific*
  attributes/values that vary and *why* it's interesting. Self-contained
  (readable without the doc page).
- **💡 hint** — first child of `<view>`: imperative and specific about what
  to do and what visibly changes ("Drag each arc; lower `change_rate` lags
  behind"), not a vague "Adjust the arc".

## XML syntax

Use the current syntax, not the legacy one:

| Legacy | Current |
| --- | --- |
| `$prop`, `#const` | `{prop}`, `{const}` |
| `<bind_flag_if_eq subject="x" flag="hidden" ref_value="0"/>` | `hidden="{x == 0}"` |
| `<bind_state_if_gt subject="x" state="disabled" ref_value="80"/>` | `disabled="{x GT 80}"` |
| `<bind_style name="s" subject="x" ref_value="1"/>` | `<style name="s" enabled="{x == 1}"/>` |
| `<bind_style_prop prop="bg_opa" subject="x"/>` | `style_bg_opa="{x}"` |
| `<subject_set_int_event>`, `<subject_toggle_event>`, `<subject_increment_event>` | `<set_subject_event subject="x" value="{x + 1}"/>` |

The XML format and the editor are documented at
<https://lvgl.io/docs/pro>. For the in-tree conventions, the best reference
is the existing examples — match the file you copied.
