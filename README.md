# TemplateBuild

A visual editor for GoldenNugget `.batter` templates. Make switches, sliders,
text boxes and choice lists without writing JSON by hand. The editor checks the
template with GoldenNugget's rules while you type, previews it the way
GoldenNugget's own tweaks list draws it, and writes the `.batter` file.

The interface uses GoldenNugget's design: the dark palette, the blue accent, the
bundled Inter font, 14 px cards and the same button metrics.

![Editor](docs/editor.png)
![Preview](docs/preview.png)

## Run from source

```bash
python -m venv .venv
source .venv/bin/activate          # Windows: .\.venv\Scripts\activate
python -m pip install -r requirements.txt
python main.py
```

Python 3.10 or newer is needed. Qt Quick is loaded through PySide6.

## What it does

- Edits the format 3 header: title, author, description.
- Adds four kinds of tweak: an iOS-style switch, a slider, a text box and a
  choice list.
- Edits the control, its limits, its default and its optional iOS version range.
- Edits writes while the switch is on and while it is off:
  - `plist` keys with real plist values (text, numbers, true/false, JSON)
  - a whole file, packed into the `.batter`
  - an empty file
  - owner `501` (mobile) or `0` (root)
- Shows the risk of every write, the way GoldenNugget rates it.
- Checks the template after every change: required fields, IDs, versions,
  allowed paths, protected files, write shapes, file sizes and conflicts.
- "Check in GoldenNugget" runs GoldenNugget's own loader
  (`src/tweaks/posterboard/community_tweaks.py`) on the current template. Set
  `GOLDENNUGGET_DIR` if GoldenNugget is not the sibling folder of this app.
- Opens and saves `.batter` archives. Other files in a loaded archive are kept.
- Previews the template the way GoldenNugget's Tweaks page draws it, with a
  working search box and All/Enabled/Disabled filters.

Saving is blocked while the template has errors. Warnings do not block a save.

## Format notes

A `.batter` file is a zip archive with `config.json` inside. TemplateBuild
writes format version 3 with a `tweaks` list, as described in GoldenNugget's
[documentation.md](../GoldenNugget/documentation.md). Paths must point into a
backup domain GoldenNugget knows, such as `/var/Managed Preferences/`.

A loaded template with format 2 keeps its other fields, but the builder edits
format 3 tweaks. It shows a warning on such a file.

## Design

Colors and metrics come from GoldenNugget's `src/gui/theme/` and
`awesomeui/liquid/`: `#1e1e1e` page, `#1C1C1E` cards, `#2C2C2E` raised rows,
`#007AFF` accent, 14 px card and button radius, Inter.

The Inter font files are in `assets/` and are licensed under the SIL Open Font
License 1.1 (see `assets/OFL.txt`). Inter is by Rasmus Andersson.

GoldenNugget is by the GoldensHQ team. TemplateBuild follows its template rules
and its look.
