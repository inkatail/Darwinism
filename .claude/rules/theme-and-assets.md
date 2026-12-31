---
paths:
  - "src/apps/theme-installer/**"
  - "src/session/**"
  - "data/themes/**"
  - "data/config/**"
---
# Theme Installer, Session & Theme Rules
- **Nothing of Apple's in git**, including data decoded from Apple's files and pasted into source or tests (`CONTRIBUTING.md`). Offsets, picture numbers and checksums are fine. This limits commits, not analysis: decompiling and extracting locally is allowed (`AGENTS.md` §4). Tests use small files made for the test.
- **`plain` stays neutral.** `data/themes/plain/theme.toml` and `data/config/plain.toml` must work, and tests must pass, on a machine where the Theme Installer never ran.
- **Existing users need a migration.** Changing keys or extracted files that `backend/make_theme.py` writes also needs a new `[[update]]` at the end of `backend/looks/sea-lion/updates.toml`, with `revision` one higher than the last. The file's header explains the fields: `settings` for new keys, `corrections` (`was`/`now`) for changed values, `import_brings` when new files must be extracted, `themes` when only some themes are affected. Mojave has its own generator and look folder; do not change it by accident.
- **Dark and Graphite.** Check whether a new value also needs a Sea Lion Dark or Graphite variant.
- **Font trap.** The UI faces in `LucidaGrande.ttc` call themselves "System Font", so Qt can match the wrong font. Keep `extract_ui_typeface()` writing separate `.Lucida Grande UI` faces with rewritten names and `usWeightClass` 400/700.
- **Trying a whole import without touching the user's themes:** set `XDG_DATA_HOME`, `XDG_CACHE_HOME`, `XDG_STATE_HOME` and `XDG_CONFIG_HOME` to a folder outside the repository, make `WORK` and `STAGING` there, then `python3 import_theme.py build INSTALLER.app WORK STAGING looks/sea-lion` with absolute paths. It takes some minutes. Only this shows whether `make_dark_theme.py` still finds every key.
- **Checks.** Document keys in `docs/themes/*.md` or `docs/configuration.md`; cover them in `tests/test_about_theme.py`, `tests/test_session_config.py` or `tests/test-theme-file.cpp`; run `ruff check` on modified Python and `darwinism-check-theme FOLDER` on a generated theme (use the copy in `src/session/bin/`; an installed one may be older).
