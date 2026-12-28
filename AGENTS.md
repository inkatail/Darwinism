# AGENTS.md — Darwinism (1:1 OS X 10.9.5 Mavericks on Linux)

## 1. Mission & Clean-Room / Zero-Apple-Assets Rule
- **Goal:** Achieve **1:1 functional, behavioral, and pixel-accurate visual parity** with **OS X 10.9.5 (Mavericks)** on modern Linux (Wayland/Wayfire, Quickshell/QML, Qt 6, C++, Python 3.14).
- **STRICT ZERO-APPLE-ASSETS POLICY:** NEVER commit copyrighted Apple binaries, `.icns`, `.png`, `.tiff`, `.car`, `.rsrc`, `.bin`, `.nib`/`.xib`, `.aiff`/`.caf` sounds, Apple fonts (`LucidaGrande`), or `.dmg`/`.pkg` dumps anywhere in git (including `tests/` and `data/`).
- **Theme-Installer & Migration Pipeline:** Proprietary OS X 10.9 artwork, icons, fonts, and sounds are extracted/generated locally on the user's machine by `src/apps/theme-installer/` from user-supplied OS X installers.
  - Repo themes like `data/themes/plain/theme.toml` and `data/config/plain.toml` must stay neutral (`DejaVu Sans`, generic app names, zero Apple artwork).
  - Whenever a feature or app port needs a new Mavericks asset or theme key: verify its exact source in the OS X 10.9.5 installer, update `src/apps/theme-installer/backend/` (`make_theme.py` + `updates.toml` migration with `import_brings` for new extracted files), expose it via `theme.toml` (`1x`/`@2x`, `Aqua`/`Graphite` where applicable), and NEVER hardcode asset filenames or fake SVG stand-ins in C++/QML.
  - **No-Asset CI/Test Safety:** Code must never crash if `theme-installer` has not been run yet; missing extracted assets must log cleanly and degrade gracefully so `tests/` pass headless without Apple files.

## 2. Strict 1:1 Mavericks Fidelity Rules (NO Modernizations)
- **Visual Freeze = OS X 10.9.5:** DO NOT flatten or modernize UI toward OS X 10.10+ (Yosemite) or newer macOS. Preserve authentic Mavericks skeuomorphism: Aqua/Graphite bevels, textured/brushed gradients, `1px` inner highlights, Lucida Grande metrics, multi-layer window shadows, Utility (`NSPanel` / `NSUtilityWindowMask`) vs Regular (`NSWindow`) chrome distinctions, and `CAMediaTimingFunction` animation curves.
- **Qt 6 Typography & Artwork Rendering:**
  - QML `Text` using OS X UI fonts (`.Lucida Grande UI` / `Lucida Grande`) must use `renderType: Text.NativeRendering` and `font.hintingPreference: Font.PreferNoHinting` to prevent SDF bloat and FreeType distortion. Keep `extract_ui_typeface()` handling `LucidaGrande.ttc`'s `nameID 1 = "System Font"` quirk cleanly.
  - Use `Shell.Fill` with `fit: "contain"` (`PreserveAspectFit`) for proportional artwork instead of `BorderImage` stretch.
- **Behavior Freeze & Shortcuts:** Match original Cocoa/AppKit behavior 1:1 (global menu bar via `src/shell/native/application-menu.cpp` & `menu-registrar.cpp`, document-app survival in Dock after closing last window, sheet attachment, focus rings, overlay scrollbars, sound triggers). Before altering `Cmd` vs `Ctrl` shortcuts in any app, verify how the rest of `Darwinism` maps modifiers so shortcuts stay consistent system-wide.
- **Pure Wayland Boundaries:** Never use X11-only Qt hacks (`QWidget::move()` global positioning, `XGrabKeyboard`, `QX11Info`). Desktop-level behaviors belong in `src/compositor/` Wayfire C++ plugins, `src/shell/`, or compositor IPC (`compositor-socket.cpp` / `compositor-call.cpp`).

## 3. Architecture & Layer Separation (Read Repo Docs First)
Before modifying themes, looks, shell, or apps, read the relevant spec in `docs/`:
- `docs/architecture.md`, `docs/looks.md`, `docs/configuration.md`, `docs/mavericks-porting.md`
- `docs/themes/README.md` and `docs/themes/*.md` (theme keys contract)
- `CONTRIBUTING.md` (repo conventions)

Enforce strict separation:
1. **Generic Code (`src/compositor/`, `src/shell/`, `src/session/`, `src/apps/`):** Must remain theme-agnostic. Never hardcode Sea Lion / Mavericks colors, dimensions, durations, or asset paths. In `src/compositor/decoration/`, never cache theme metrics in `decoration_layout_t` constructors before `set_utility_window()` / `set_joined_tool_bar()` run — re-read them in layout/resize passes.
2. **Theme Schema (`data/themes/`, `docs/themes/`):** Visual metrics, colors, fonts, sounds, and animation curves belong in `theme.toml`. Extend the schema and update `tests/test-theme-file.cpp` / `tests/test_about_theme.py` if adding keys.
3. **Config (`data/config/`):** Behavior and layout toggles.
4. **Look Extraction (`src/apps/theme-installer/backend/`):** Installer asset mapping.

## 4. REA (Reverse Engineering Analysis: Ghidra & IDA) & Documentation
- **REA Scope & Purpose:** All REA using **Ghidra**, **IDA Pro**, and binary inspection tools targets legacy OS X 10.9.5 (Mavericks) system binaries and frameworks strictly for clean-room interoperability and 1:1 reimplementation on Linux (`Darwinism`).
- **Autonomous Tooling Workflow:**
  - Always perform REA autonomously using local installers, extracted workspace binaries, Ghidra headless (`analyzeHeadless`), IDA Pro headless/IDAPython, `llvm-objdump --macho --bind`, `otool`, `nm`, `strings`, and Python NIB/CoreUI/`plistlib` scripts before giving up.
  - Run targeted scripts in the external RE workspace and emit concise parsed summaries rather than dumping huge raw disassembly into context.
  - For OS X 10.9 Objective-C / Cocoa binaries, explicitly account for Mach-O Obj-C metadata (`__objc_classlist`, `__objc_selrefs`, ivar offsets, `class-dump`), `objc_msgSend`/`objc_msgSendSuper2` (`RDI` receiver / `RSI` selector), `.nib`/`.xib`/`ArtFile.bin`/`SArtFile.bin`/`.car`, `NSUserDefaults`, `Info.plist`, and `CoreAnimation` timing.
  - If a Mach-O binary is encrypted at rest on disk (e.g., `loginwindow`), do NOT attempt decryption or guess code paths; inspect unencrypted `.nib`/`.strings`/receiver frameworks instead and mark unrecoverable binary paths `[UNKNOWN]`.
- **Zero-Hallucination Policy:** Strictly label every REA finding as:
  - `[VERIFIED]` — directly observed in disassembly/decompilation, `class-dump`, strings, `.nib` dump, `CoreUI`/pixel probe, or reference OS X 10.9.5 inspection.
  - `[INFERRED]` — deduced from surrounding calls/data flow or visual observation (explicitly note uncertainty).
  - `[UNKNOWN]` — genuinely unrecoverable statically (e.g., encrypted binary) after exhausting autonomous REA tools. Never guess `[UNKNOWN]` behavior.
- **Save Findings Immediately to `docs/` (Compaction Survival):**
  - Write verified REA discoveries to Markdown documentation **as soon as they are uncovered** (never wait until the end of a long session):
    - Per-app/component binary specs (addresses, Obj-C classes/ivars/selectors, `NSUserDefaults` keys, exact px metrics, colors, animation curves, state machines, Linux API mappings) -> **`docs/re/RE_SPEC_<APP>.md`**.
    - Cross-cutting Mavericks behaviors, Cocoa quirks, or installer package/resource findings -> **`docs/mavericks-porting.md`**.
    - New theme or config keys -> **`docs/themes/*.md`** / **`docs/configuration.md`**.
- **Artifact Hygiene:** Keep Ghidra/IDA databases (`.i64`, `.idb`, `.gzf`, `.rep/`), raw Mach-O binaries, `.dmg`/`.pkg` files, and temporary scratchpads (`*-findings.md`) strictly outside git. Never stage `packaging/arch/*.pkg.tar.zst` or build artifacts unless explicitly asked.

## 5. Repository Layout Quick Map
- `src/compositor/` — Wayfire C++ plugins (`decoration/`, `minimize/`, `dock-window-reflections/`, `fullscreen-spaces/`, `open-close/`, `scroll-momentum/`, `shake-to-find/`, `snap-keys/`, etc.; Meson).
- `src/shell/` & `src/shell/native/` — Quickshell QML UI (`Panel.qml`, `Dock.qml`, `MenuOverlay.qml`, `Dashboard*.qml`, etc.) + C++ QML native plugin (Meson).
- `src/session/` — Python 3.14 session startup & config generators (`make_wayfire_config.py`, `make_shell_config.py`, `make_app_theme.py`, `themes.py`, `bin/darwinism-*`; Meson).
- `src/apps/` —
  - Meson Qt6/QML/C++ system apps: `theme-installer/`, `installer/`, `system-information/`, `about/`, `app-store/`, `settings/`.
  - CMake subprojects: `darwin-apps/` (`aqua`, `app-styles`, `textedit`, `preview`, `quicktime`, `itunes`, `ical`, `mail`, `notes`, `stickies`, `terminal`, `gallery`, `activity-monitor`, `font-book`), `finder/`, `messages/`.
- `data/` — `themes/plain/`, `config/plain.toml`, `sddm/`, `icons/`.
- `docs/re/` — `RE_SPEC_*.md` reverse-engineering specifications.
- `tests/` — Meson test suite (C++ tests, Python `pytest` tests, QML `tst_*` tests).
- `dev/` — Containerized build/session helpers (`dev/run-in-container`).

## 6. Build, Lint & Verification
- Respect `.clang-format` (and `.clang-format-ignore`), `ruff.toml`, and `.editorconfig`.
- **Meson (root):** compile via `meson compile -C build` and run tests via `meson test -C build`.
- **CMake apps (`src/apps/darwin-apps/`, `src/apps/finder/`, `src/apps/messages/`):** check each subproject's `CMakeLists.txt` and `README.md` before building/testing changes there.
- **Python & QML:** run `ruff check` on modified Python files (`src/session/`, `src/apps/theme-installer/`, `tests/`) and `qmllint` on modified `.qml` files; finish with `git diff --check`.
- After edits, always run relevant build/test/lint commands (or `dev/run-in-container` if host dependencies require it) and report exact command results. If changes affect `src/compositor/`, `src/shell/`, or `theme-installer`, explicitly note when system install (`sudo meson install -C build` / package) + theme refresh / Wayfire or `quickshell` restart is needed to test live. Do not leave `TODO` stubs or unverified assumptions.