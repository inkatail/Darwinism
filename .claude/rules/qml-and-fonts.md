---
paths:
  - "src/shell/**"
  - "src/apps/**/qml/**"
---
# QML Rendering & 10.9.5 Typography Rules
- Qt 6 QML `Text` elements using OS X UI fonts (`.Lucida Grande UI` / `Lucida Grande`) MUST use `renderType: Text.NativeRendering` and `font.hintingPreference: Font.PreferNoHinting` to avoid SDF distance-field bloating and Linux FreeType stem distortion.
- Never use `Shell.Fill` stretch mode (`BorderImage` slice 0) for proportional artwork (e.g., About icons); use `fit: "contain"` (`PreserveAspectFit`) when proportions must be preserved.
- Keep all colors, fonts, dimensions, and emboss colors driven by `theme.toml` keys with neutral `plain` fallbacks; never hardcode Sea Lion metrics in QML.
- Run `qmllint` on all modified QML files.
