---
paths:
  - "src/shell/**"
  - "src/apps/**/qml/**"
---
# Shell, QML & 10.9.5 Typography Rules
- **Text.** `Text` in an OS X UI font (`.Lucida Grande UI` / `Lucida Grande`) uses `renderType: Text.NativeRendering` and `font.hintingPreference: Font.PreferNoHinting`; Qt's default distance-field rendering makes it too heavy and hinting distorts the stems. `DockLabel.qml` is an example. `TextInput`/`TextEdit` have their own `NativeRendering` value.
- **Artwork.** Pictures that must keep their proportions use `Shell.Fill` with `fit: "contain"`, not the stretching default. Check them at 1x and 2x.
- **No look values in QML.** Colors, fonts, sizes, emboss and timings come from `theme.toml`, with a neutral fallback that works with the `plain` theme. A missing key or picture must not raise a QML error.
- **Reuse.** Look for an existing component in `src/shell/` before writing a new one. Name components after what they do, not after Apple's product.
- **Checks.** Run `/usr/lib/qt6/bin/qmllint` on modified files, then load the shell in the isolated headless session (`AGENTS.md` §7) and check its log for `TypeError`, `ReferenceError` and binding loops. `qmllint` alone does not prove the QML works.
