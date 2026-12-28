---
paths:
  - "src/apps/theme-installer/**"
  - "src/session/**"
  - "data/themes/**"
  - "data/config/**"
---
# Theme-Installer, Fonts & Migration Rules
- Zero Apple assets in git (`data/themes/plain/theme.toml` and `data/config/plain.toml` must stay neutral and pass headless CI without `theme-installer` having run).
- Qt 6.12 font matching gotcha: `LucidaGrande.ttc` UI faces declare `nameID 1 = "System Font"`, causing fuzzy matches against other installed themes. Keep `extract_ui_typeface()` extracting `.Lucida Grande UI` faces with rewritten `name` tables and normalized `usWeightClass` (`400`/`700`).
- Whenever adding, renaming, or correcting `[theme]` / `[about]` / `[panel]` / `[window.*]` keys or extracted files in `make_theme.py`, ALWAYS add a corresponding revision in `updates.toml` (with `import_brings` if new extracted files are needed) and test it in `tests/test_about_theme.py` / `tests/test_session_config.py`.
- Run `ruff check` on all modified Python files.
