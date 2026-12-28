# General pane, Appearance and Highlight color: where the work stands

As of 2026-12-28. For whoever goes on with it, person or assistant. The facts about OS X and their sources are in [RE_SPEC_GeneralPane.md](RE_SPEC_GeneralPane.md); the rules of the repository are in `AGENTS.md`.

**Nothing of this is committed.** It lies in the working tree with other uncommitted work. Don't reset, stash or check files out over it.

## Rules the user has set
- 1:1 with OS X 10.9.5. Verify by reverse engineering first; values worked out from code are preferred to values measured on pictures.
- **Highlight color does not colour menus, checkboxes, buttons, sidebars or the Dock in 10.9.** Those follow Appearance, which is only Blue or Graphite. This was asked several times and checked in the disassembly. Coloured menus are macOS 10.14's Accent color, a different setting. Sea Lion stays as 10.9 is.
- General is to replace the Theme pane later, not yet.
- Commit or push only when asked. Never run `sudo` unannounced. `/home/inkatail/Pobrane/` is read-only. No Apple files in git.

## Done
- The General pane, laid out as the original's nib has it.
- Appearance, Blue and Graphite: the Theme Installer makes `appearances/graphite/`.
- Highlight color: eight colours and "Other…", each with a shade for text and one for rows.
- Finder's context menus use the joined theme's `[menu].highlight`, including the distinct Blue and Graphite artwork.
- Sidebar icon size keeps tags 1–3 in `[appearance].sidebar_icon_size`; Finder watches the user's choices and re-lays out open sidebars without a shell restart. AppKit and the native resources verify 16/18/32 px icons in 20/24/34 px rows, with 11/13/13 px labels. Revision 41 adds the native artwork and NSNavEjectButton to new imports.
- Colours corrected from code: Spotlight, source lists, focus ring, row stripes, menus, default button, sorted column header.
- iTunes, Calendar, Preview and the App Store's Updates page follow what their originals follow.
- Look revisions 33 to 41 in `looks/sea-lion/updates.toml`. Revisions 40 (Spotlight's field) and 41 (Finder's native sidebar artwork and Eject) come only with a new import; the others also reach themes already imported, at login.
- Fixed on 2026-12-28: the import stopped with "the Sea Lion theme has no key top_line in [controls.selected_item]". `ThemeText.put` in `make_dark_theme.py` adds a key the light theme lacks. A whole import from the 10.9.5 installer then ran through, light and dark.

## How it is checked
- 19 of 19 Meson tests passed in a fresh `/tmp` build after these changes; `ruff check src tests`, the General pane's `clang-format --dry-run --Werror`, and `git diff --check` are clean. Finder's standalone CMake build also passed.
- Offscreen harnesses against the real Finder code verified Blue and Graphite menu pixels, a live Blue → Graphite switch in an open menu, preservation of the artwork's `slice`, and live sidebar row heights 24 → 20 → 34 px for Medium → Small → Large. Native glyph comparisons passed with zero changed pixels, including Eject normal and selected; Medium/Small/Large renders were inspected and Eject's centred 18 pt geometry was measured. Contrast fixtures also confirmed that Snow Leopard, Mountain Lion and Mojave keep their legacy QSettings size and artwork paths. A live Mavericks→Mountain Lion→Mavericks harness verified `changed()` and rebuilds in both directions (32/34→18/24→32/34).
- After an in-place theme re-import, restart Finder: its sidebar image cache is path-keyed and has no asset-mtime invalidation.
- Finder: an offscreen run of the installed program with Green, in icon, list and column view, and a switch from Blue to Green while open.
- **Not seen in the live session:** Graphite in the Dock's menus, the App Store's new Update buttons, the new Spotlight field after an import.

## The user's next steps
1. Build and install the package. The import fix is only in the source until then.
2. Import the Mavericks installer again in the Theme Installer.
3. Log out and in.
4. Pick Green, bring a Finder window to the front and click a file. In a window behind another the row is grey, as in OS X.

## Open
| What | Where to start |
|---|---|
| The other controls of General change nothing: scroll bars (two), ask to keep changes, close windows, recent items, font smoothing; the help button | `src/apps/settings/general-pane.cpp`; keys and values in the spec, section 6 |
| The bar and the Dock restart when Appearance or Highlight changes; the shell would have to read the theme again by itself | `GeneralPane::applyLook`, `src/session/bin/darwinism-reconfigure`, `src/session/configure-desktop` |
| Other Qt and GTK programs show a new colour only after they are started again | `src/session/make_app_theme.py` |
| Other Qt programs' side bars follow Highlight color; Kvantum has one look for a selected row | the same; would need a Qt style of our own |
| "Other…" opens Qt's colour dialog, not a panel like OS X's | `general-pane.cpp` |
| iTunes takes no colours from artwork for an opened album; the original does | `src/apps/darwin-apps/itunes/src/Views.cpp`, `AlbumPanel` |
| Pop-up buttons of other Qt programs have square left corners | `make_theme.join_popup_buttons`, `[controls.popup_button]` |
| The import logs "Not in the theme format" for keys of `[about]`, `[music]`, `[animation]` and others. Harmless; the format doesn't list them | `docs/themes/`, `darwinism-check-theme` |
| Finder, Dock, SystemUIServer and loginwindow are encrypted on disk: only imports can be read | stays [UNKNOWN] |
| No picture of Graphite to compare with | |

**Idea, not agreed:** accent colours for the Mojave theme, where they are authentic (10.14). It was offered; the user has not said yes. It would need its own reverse engineering of 10.14 first.

## Files
| Part | Files |
|---|---|
| Pane | `src/apps/settings/general-pane.{cpp,hpp}`, `choices.cpp` |
| Laying Appearance and Highlight over a theme | `src/session/themes.py` (`find_theme`, `highlight_changes`, `selection_for`) |
| Qt and GTK programs | `src/session/make_app_theme.py` |
| Theme Installer | `make_theme.py` (`GRAPHITE_THEME_TEXT`, `make_graphite_appearance`, `CONTROL_PICTURES`), `make_dark_theme.py`, `looks/sea-lion/updates.toml` |
| Finder, other programs | `src/apps/finder/src/Theme.cpp`, `src/apps/darwin-apps/aqua/src/AquaTheme.cpp` (`shellLook`) |
| Theme and config keys | `docs/themes/README.md`, `docs/themes/other-applications.md`, `docs/themes/programs.md`, `docs/configuration.md` |
| Tests | `tests/test_about_theme.py`, `tests/test_session_config.py` |

## Pitfalls
- A key removed from or renamed in `make_theme.py` can break `make_dark_theme.py`. `test_dark_theme_changes_only_keys_the_light_theme_has` catches the plain cases; only a whole import catches all.
- A changed value needs both the template in `make_theme.py` (or `GRAPHITE_THEME_TEXT`) and a revision in `updates.toml`; the tests hold them to each other.
- `build/` was set up for the old path `/home/inkatail/Darwinism` and doesn't rebuild. Use a fresh folder: `meson setup BUILD_DIR && meson compile -C BUILD_DIR && meson test -C BUILD_DIR`. The tests get their paths from Meson; run by hand they fail.
- Don't run `configure-desktop look` or `darwinism-reconfigure --look` to try things out: they change the live session.
- A whole import without touching the user's themes: set `XDG_DATA_HOME`, `XDG_CACHE_HOME`, `XDG_STATE_HOME` and `XDG_CONFIG_HOME` to a folder outside the repository, make `WORK` and `STAGING` there, then `python3 import_theme.py build "INSTALLER.app" WORK STAGING looks/sea-lion` with absolute paths. It takes some minutes.

## Reverse engineering material, outside git
- `/mnt/ziom2/re-workspace/general-pane-tools/`: `dis/` has disassemblies (AppKit, CoreUI, HIToolbox, ImageKit, Search, StoreUI, iTunes, Calendar, Preview, the pane), `h/` the scripts (`fn.py LIB REGEX` prints functions, run in `dis/`; `plates.py` finds selection colours in the reference pictures), `pre/` the helpers for offscreen pictures. Scripts that made themes or pictures (`looks.py`, `run.sh`) relied on temporary builds and themes and need those made again.
- `/mnt/ziom2/re-workspace/mavericks/`: extracted programs (`apps-accents/`, `apps-shell/`, `basesystem/extracted/`), decoded artwork (`artfile-1x`, `artfile-2x`, `sartfile`).
- `/mnt/ziom2/re-workspace/mavericks-screenshots/`: reference pictures. They carry their display's profile; convert to sRGB before reading colours.
