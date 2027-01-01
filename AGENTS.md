# AGENTS.md — Darwinism (1:1 OS X 10.9.5 Mavericks on Linux)

## 1. Mission & Clean-Room / Zero-Apple-Assets Rule
- **Goal:** Achieve **1:1 functional, behavioral, and pixel-accurate visual parity** with **OS X 10.9.5 (Mavericks)** on modern Linux (Wayland/Wayfire, Quickshell/QML, Qt 6, C++, Python 3.14).
- **STRICT ZERO-APPLE-ASSETS POLICY:** NEVER commit copyrighted Apple binaries, `.icns`, `.png`, `.tiff`, `.car`, `.rsrc`, `.bin`, `.nib`/`.xib`, `.aiff`/`.caf` sounds, Apple fonts (`LucidaGrande`), `.dmg`/`.pkg` dumps, or data decoded from Apple's files, anywhere in git (including `tests/` and `data/`).
- **Theme-Installer & Migration Pipeline:** Proprietary OS X 10.9 artwork, icons, fonts, and sounds are extracted/generated locally on the user's machine by `src/apps/theme-installer/` from user-supplied OS X installers.
  - Repo themes like `data/themes/plain/theme.toml` and `data/config/plain.toml` must stay neutral (`DejaVu Sans`, generic app names, zero Apple artwork).
  - Whenever a feature or app port needs a new Mavericks asset or theme key: verify its exact source in the OS X 10.9.5 installer, update `src/apps/theme-installer/backend/` (`make_theme.py` + a `looks/sea-lion/updates.toml` migration with `import_brings` for new extracted files), expose it via `theme.toml` (`1x`/`@2x`, `Aqua`/`Graphite` where applicable), and NEVER hardcode asset filenames or fake SVG stand-ins in C++/QML.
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

Path-scoped rules live in `.claude/rules/*.md`. Claude Code loads them by path. For Mistral Vibe, `AGENTS.md` links in the code folders point to the same files and load when its `read_file` tool opens something there. **If the matching rules are not in your context yet (e.g. you read the code through the shell, or work in `data/`), read the file before editing:**
- `src/compositor/**` -> `.claude/rules/compositor-decoration.md`
- `src/shell/**`, `src/apps/**/qml/**` -> `.claude/rules/qml-and-fonts.md`
- `src/apps/theme-installer/**`, `src/session/**`, `data/themes/**`, `data/config/**` -> `.claude/rules/theme-and-assets.md`

Enforce strict separation:
1. **Generic Code (`src/compositor/`, `src/shell/`, `src/session/`, `src/apps/`):** Must remain theme-agnostic. Never hardcode Sea Lion / Mavericks colors, dimensions, durations, or asset paths. In `src/compositor/decoration/`, never cache theme metrics in `decoration_layout_t` constructors before `set_utility_window()` / `set_tool_bar_joined()` run — re-read them in layout/resize passes.
2. **Theme Schema (`data/themes/`, `docs/themes/`):** Visual metrics, colors, fonts, sounds, and animation curves belong in `theme.toml`. Extend the schema and update `tests/test-theme-file.cpp` / `tests/test_about_theme.py` if adding keys.
3. **Config (`data/config/`):** Behavior and layout toggles.
4. **Look Extraction (`src/apps/theme-installer/backend/`):** Installer asset mapping.

## 4. REA (Reverse Engineering Analysis: Ghidra & IDA) & Documentation
- **Start at `docs/re/README.md`**, and with `dev/re-tool`: it knows every database, decompiled code, file, screenshot and spec there is. All of 10.9.5 is unpacked in `../re-workspace/system/`; never change files there. Do not analyze again what already has a database, and do not write a script for what a command does:

  | Question | Command |
  |---|---|
  | What exists about X already? | `dev/re-tool find X` |
  | What does a port of X have to cover? | `dev/re-tool inventory X.app` |
  | Its menus with shortcuts and actions; one of its windows, or all | `dev/re-tool menus X.app`, `dev/re-tool nib X.app/NAME`, `dev/re-tool nib 'X.app/*'` |
  | Which of its texts and controls does our port lack? | `dev/re-tool missing X.app` |
  | Who has this class, method, text or picture? | `dev/re-tool objc`, `text`, `art --sheet OUT.png` |
  | What does this function do, with which numbers, who calls it? | `dev/re-tool decompile`, `asm`, `callers` with `X.app NAME` |
  | Settings and document types; open questions | `dev/re-tool plist X.app`, `dev/re-tool unknowns X` |
  | There is no database | `dev/re-tool analyze [--parts] X.app` |
  | Run the build, click, scroll, capture | `dev/test-session` |
  | How far is it from the reference? | `dev/compare-all WORD`, `dev/compare-images` |
- **Shared values** (fonts, title bars, colors, menus, timings) are in `docs/re/APPKIT_FACTS.md`. Check it before measuring, and add a value there when a second part needs it.
- **REA Scope & Purpose:** All REA using **Ghidra**, **IDA Pro**, and binary inspection tools targets legacy OS X 10.9.5 (Mavericks) system binaries and frameworks strictly for clean-room interoperability and 1:1 reimplementation on Linux (`Darwinism`).
- **Analysis Is Allowed; Committing the Material Is Not:** Decompiling, disassembling, unpacking and extracting from the user's own OS X 10.9.5 installer is expected work here. That includes decrypting binaries stored encrypted on disk (e.g. Apple-protected executables such as `loginwindow`) when the behavior cannot be learned from unencrypted resources. Do it locally in the external RE workspace, on copies. The zero-Apple-assets rule limits what enters git: never commit or publish decrypted binaries, keys, or decompiled/disassembled listings. Write the behavior in your own words in the spec (short facts such as addresses, selectors, constants and formulas are fine) and write new code from the spec, not by pasting or translating decompiler output.
- **Work Priority — REA First, References Second:** Default to this order: (1) perform autonomous REA of the original OS X 10.9.5 binaries, frameworks, `.nib`/`.xib`, CoreUI resources, and `Info.plist` files; (2) use reference screenshots or other visual references to supplement or confirm the REA findings. Do not start from visual references when binary/resource REA can answer the question.
- **Side-by-Side Visual Verification:** Whenever a reference screenshot or image is used to implement or assess UI, capture the current Darwinism version under comparable conditions and produce a labeled side-by-side comparison image (reference on the left, Darwinism on the right, with matched scale/crop where possible). Inspect the comparison before claiming visual parity and record relevant findings in `docs/`. Keep comparison artifacts in the external RE workspace or scratchpad and show them in the session; never commit reference screenshots or comparison images containing Apple artwork.
- **Autonomous Tooling Workflow:**
  - Use `dev/re-tool` first. For what it cannot do: the scripts named in `docs/re/README.md`, IDAPython, Ghidra headless, `llvm-objdump --macho --bind`, Python `plistlib`. Exhaust these before calling something `[UNKNOWN]`.
  - Run your own scripts in the external RE workspace and print concise parsed summaries, not raw disassembly.
  - In Objective-C code `objc_msgSend` takes the receiver in `RDI` and the selector in `RSI`; `objc_msgSendSuper2` and `_stret` calls shift that, and decompilers get them wrong.
- **Zero-Hallucination Policy:** Strictly label every REA finding as:
  - `[VERIFIED]` — directly observed in disassembly/decompilation, `class-dump`, strings, `.nib` dump, `CoreUI`/pixel probe, or reference OS X 10.9.5 inspection.
  - `[INFERRED]` — deduced from surrounding calls/data flow or visual observation (explicitly note uncertainty).
  - `[UNKNOWN]` — genuinely unrecoverable statically after exhausting autonomous REA tools. Never guess `[UNKNOWN]` behavior.
- **Save Findings Immediately to `docs/` (Compaction Survival):**
  - Write verified REA discoveries to Markdown documentation **as soon as they are uncovered** (never wait until the end of a long session):
    - Per-app/component binary specs (addresses, Obj-C classes/ivars/selectors, `NSUserDefaults` keys, exact px metrics, colors, animation curves, state machines, Linux API mappings) -> **`docs/re/RE_SPEC_<APP>.md`**.
    - Cross-cutting Mavericks behaviors, Cocoa quirks, or installer package/resource findings -> **`docs/mavericks-porting.md`**.
    - New theme or config keys -> **`docs/themes/*.md`** / **`docs/configuration.md`**.
- **Keep specs current, not long:** each begins with a short "Status and gaps". Correct a wrong finding where it stands instead of adding a second version, and leave out session history, test logs and `/tmp` paths; git has the history.
- **Artifact Hygiene:** Keep Ghidra/IDA databases (`.i64`, `.idb`, `.gzf`, `.rep/`), raw Mach-O binaries, `.dmg`/`.pkg` files, and temporary scratchpads (`*-findings.md`) strictly outside git. Never stage `packaging/arch/*.pkg.tar.zst` or build artifacts unless explicitly asked.

## 5. Repository Layout Quick Map
- `src/compositor/` — Wayfire C++ plugins (`decoration/`, `minimize/`, `dock-window-reflections/`, `fullscreen-spaces/`, `open-close/`, `scroll-momentum/`, `shake-to-find/`, `snap-keys/`, etc.; Meson).
- `src/shell/` & `src/shell/native/` — Quickshell QML UI (`Panel.qml`, `Dock.qml`, `MenuOverlay.qml`, `Dashboard*.qml`, etc.) + C++ QML native plugin (Meson).
- `src/session/` — Python 3.14 session startup & config generators (`make_wayfire_config.py`, `make_shell_config.py`, `make_app_theme.py`, `themes.py`, `bin/darwinism-*`; Meson).
- `src/apps/` —
  - Meson Qt6/QML/C++ system apps: `theme-installer/`, `installer/`, `system-information/`, `about/`, `app-store/`, `settings/`.
  - CMake subprojects: `darwin-apps/` (`aqua`, `app-styles`, `textedit`, `preview`, `quicktime`, `itunes`, `ical`, `mail`, `notes`, `stickies`, `terminal`, `gallery`, `activity-monitor`, `font-book`, `calculator`), `finder/`, `messages/`.
- `data/` — `themes/plain/`, `config/plain.toml`, `sddm/`, `icons/`.
- `docs/re/` — `PARITY.md` (status of every part against 10.9.5) and `RE_SPEC_*.md` reverse-engineering specifications.
- `tests/` — Meson test suite (C++ tests, Python `pytest` tests, QML `tst_*` tests).
- `dev/` — Containerized build/session helpers (`dev/run-in-container`).

## 6. Build, Lint & Verification
- Respect `.clang-format` (and `.clang-format-ignore`), `ruff.toml`, and `.editorconfig`. Follow "How we write code" in `CONTRIBUTING.md` (generic names, comments explain why, no dead code).
- **Meson (root):** compile via `meson compile -C build` and run tests via `meson test -C build`. If the source folder was moved and `build/` still names the old path, repair it with `meson setup --wipe build .`.
- **CMake apps (`src/apps/darwin-apps/`, `src/apps/finder/`, `src/apps/messages/`):** check each subproject's `CMakeLists.txt` (and `README.md` where present) first. The root Meson build does not cover them. Example: `cmake -S src/apps/darwin-apps -B build-darwin-apps && cmake --build build-darwin-apps && ctest --test-dir build-darwin-apps --output-on-failure` (`build*/` is git-ignored).
- **Python & QML:** run `ruff check` on modified Python files (`src/session/`, `src/apps/theme-installer/`, `tests/`) and `qmllint` on modified `.qml` files; finish with `git diff --check`.
- After edits, always run relevant build/test/lint commands (or `dev/run-in-container` if host dependencies require it) and report exact command results. If changes affect `src/compositor/`, `src/shell/`, or `theme-installer`, explicitly note when installing the package (`packaging/arch/build-local` on Arch; it installs by default, so pass `--no-install` to only build; `sudo meson install` only from a build folder whose prefix is the one in use) + theme refresh / Wayfire or `quickshell` restart is needed to test live. Do not leave `TODO` stubs or unverified assumptions.

## 7. Workflow: Porting an App or Making Something 1:1
Follow these steps in order for "port X", "make X 1:1", "check whether X is accurate" and visual bug reports. If the user asks only for a check or an explanation, stop after step 4 and report; do not edit code.

1. **Read what is already known.** `docs/re/PARITY.md` (where each part stands, and how to choose what to do next), `git status`, the matching `docs/re/RE_SPEC_<APP>.md`, `docs/mavericks-porting.md` (method, checklists, pitfalls), the current implementation and its tests. For a new spec copy `docs/re/SPEC_TEMPLATE.md`. Reuse existing findings, but re-check any that the task contradicts.
2. **Identify the artifact.** Look up which installer package holds it in `docs/re/INSTALLER_PACKAGES.md`; executables and resources of one bundle are often in different packages. Locate the original bundle in the external RE workspace; extract it from the installer only if it is missing. Record bundle version, path and SHA-256 in the spec. Check which process or framework really owns the behavior (e.g. AppKit, HIToolbox, CoreUI, a plug-in bundle) before analyzing the wrong binary.
3. **Recover facts, cheapest source first.** `Info.plist` and `.strings` -> nibs (menus, frames, autoresizing, selectors, key equivalents) -> Obj-C class/method metadata -> targeted disassembly of the methods that matter -> CoreUI/resource pixels -> screenshots to confirm. Decompiler output can be wrong: confirm constants, branches and floating-point values in the assembly. Write each finding to the spec with its label, address and artifact as you go.
4. **Check the whole app, not only its main window.** Go through every line of "What to check: the whole app" in `docs/mavericks-porting.md`: all windows and panels, Preferences, the menu bar with every item and submenu, context and Dock menus, toolbars, shortcuts, behavior, files, defaults, states, sounds. A line that does not apply is marked so in the spec, with the reason; one that was not checked is listed as open. Do not skip one silently. If the user asked for one part only, check that part completely and name the rest as not checked.
   **Write a gap table** in the spec: original behavior | evidence | current code (`file:line`) | change needed. Cover menus, shortcuts, enabled states, window metrics, fonts, colors, pressed/hover/inactive/disabled states, Aqua and Graphite, 1x and 2x, animation, sounds, and error/empty states.
5. **Implement in small slices.** Fix the cause in the right layer (§3), not one screenshot's symptom. Look at how a sibling app or component solves the same thing and reuse shared code (`src/apps/darwin-apps/aqua/`, `src/shell/`, `src/shell/native/`). For a new `darwin-apps` program use `calculator/` as the pattern: its `CMakeLists.txt`, the `option()` and `foreach(app ...)` list in the parent `CMakeLists.txt`, a `.desktop` file, the icon mapping in `theme-installer/backend/make_icons.py`, and tests. Artwork goes through `theme-installer` (§1).
6. **Test each slice.** Add tests that pin the recovered facts (values, geometry, state machines), and make sure they pass without Apple files. Test drawing with small synthetic pictures; full screenshots are for the comparison in step 7, not for the test suite. Build, run the related tests, then the full suite.
7. **Run it and look at it.** Start the changed build in an isolated headless session (below), exercise it with real pointer/keyboard input, capture it, build the side-by-side image and actually open that image. List every visible difference, fix it, capture again. Repeat until the remaining differences are explained.
8. **Report honestly.** Update the spec's gap table and the part's row in `docs/re/PARITY.md`. State what was changed, exact test results, what was only inferred, and what is still missing. Never write "1:1" for a part that is unverified, stubbed or greyed out as a placeholder.

### Isolated test session
- **Use `dev/test-session`, `dev/compare-all` and `dev/compare-images`** (`dev/README.md`) instead of a script of your own; if something is missing, extend them. They keep the test away from the user's desktop: private headless Wayfire, buses, HOME and environment, and stubs for commands with side effects. Give each run its own `--name`, and `--build` when another agent may be rebuilding `build/`.
- When a part can be compared with a reference, add a case to `dev/comparisons.toml`.
- Confirm that the log shows no QML errors. An installed copy under `/usr` proves nothing about the change.
- Stop only processes you started, by PID. Never `pkill wayfire`, `qs` or `quickshell`: the user's own desktop runs them.

### Comparison images
- Which references exist, their scale and what they lack: `docs/re/REFERENCES.md`.
- Capture at the reference's scale, window size, state and appearance. Crop both to the same region and place them side by side with labels (reference left, Darwinism right). Resize with nearest-neighbour when zooming in on pixels, and add a zoomed crop for small details.
- A screenshot may come from another 10.9.x build, be rescaled or be color-converted. When it disagrees with the binary or resources, say so and trust the shipped artifact.

### Working habits
- Other agents may be working in this tree at the same time. Re-read a file right before editing it, make targeted edits, and never revert, reformat, stash or delete changes you did not make.
- When the same approach fails twice, stop and find the cause instead of retrying variations.
- Commit, push, install or restart the user's session only when asked.
