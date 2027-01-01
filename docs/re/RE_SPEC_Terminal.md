# Terminal: 10.9.5 against the port

Status: audited on 2026-12-30 (static REA). Slice 1 (menus, shortcuts, behaviors, escaping, behavior defaults) implemented and pinned by `terminal-menu-tests` on 2026-12-30. Slice 2 (2026-12-30): profile-data theme pipeline (all ten original profiles decoded from the `.terminal` keyed archives into `theme.toml` `[terminal.profiles]` by `make_theme.py`, merged over the port's built-ins by `Profiles::loadThemeProfiles()`), "Declare terminal as" list order, prefs/inspector initial sizes — 8/8 tests pass. Gaps open: tab-bar artwork/unified title bar, panel compact layouts + Keyboard prefs tab, .terminal import/export, split panes, window groups, alternate screen, emulator parity (see §3).

## Status and gaps

Level 1 (see [PARITY.md](PARITY.md)). Menus, shortcuts, escaping and the ten profiles are done; the rest is open:

- Tabs belong into the title bar, with artwork from the theme.
- Preferences follow `TTAppPreferences.nib` and agree with a recording of 10.9.5; what the port cannot do stands greyed in its place: Command key in the title, Run inside shell, ambiguous characters as wide, window groups, key mappings. Blinking text (0.5 s, `TTBlinker`), Control-V before each byte above 127 (`dataByEscapingEightBitCharacters` 0x10007d44d) and the keypad mode (`StrictVTKeypad`; its default is [UNKNOWN], off in the port) work, pinned by `terminal-menu-tests`. The Inspector has the right size but not the compact layout.
- Split panes: the window keeps its size on a split `[INFERRED]`.
- Not built: window groups, Show Alternate Screen, `.terminal` files, the background picture of Solid Colors, settings for new windows.
- [UNKNOWN] details of the emulator.
- Compared: the window of a new shell (picture of 2027-01-01) and Preferences (recording `02-03-06`).

The table is §3.

## 1. Artifacts

| Artifact | Version | SHA-256 | Where |
|---|---|---|---|
| Terminal.app executable | 2.4 (build 326, `version.plist`) | `b1c84e536adad6c08c33b29a5947f9c3fff8f6bd34005bb578c4806ee7a70d3e` | `/mnt/ziom2/re-workspace/system/Applications/Utilities/Terminal.app` (package `BaseSystemBinaries`, BaseSystem.dmg; also extracted under `/mnt/ziom2/re-workspace/mavericks/terminal/`) |
| IDA database + decompiled text | same binary | same | `/mnt/ziom2/re-workspace/ida/Terminal.app.i64`, `Terminal.app.c.txt` (partial decompile, ~2.7 MB) |
| Nibs, `.terminal` profiles, `.strings` | 2.4 resources | — | `Contents/Resources/Base.lproj/*.nib`, `Contents/Resources/Initial Settings/*.terminal`, `Contents/Resources/English.lproj/*.strings` in the same bundle |

The behavior is owned by the Terminal.app process itself (classes `TTWindow`, `TTTabController`, `TTView`, `TTVT100Emulator`, `TTShell`, `TTLogicalScreen`); AppKit supplies window chrome, menus and panels. Established via Obj-C class list in the binary and nib `NSWindowClass` values.

Port: `src/apps/darwin-apps/terminal/` (~4000 lines of Qt C++ on libvterm: `main.cpp`, `TermWindow.cpp`, `TermView.cpp`, `Prefs.cpp`, `Profiles.cpp`).

## 2. What the original does (recovered facts)

Menus and windows below come from `MainMenu.nib`, `TTWindow.nib`, `TTAppPreferences.nib`, `TTInspector.nib` (keyed archives; titles resolved from `NSLocalizableString.NS.string`). Modifier masks decoded as Cmd=0x100000, Opt=0x80000, Ctrl=0x40000, Shift=0x20000; a capital letter in `NSKeyEquiv` implies Shift.

### Menus (MainMenu.nib) — [VERIFIED]

- **Terminal**: About Terminal; Preferences… ⌘,; Secure Keyboard Entry; Services; Hide Terminal ⌘H; Hide Others ⌥⌘H; Show All; Quit Terminal ⌘Q.
- **Shell**: New Window ▸ (per-profile items; template items `Built-in` ⌘N tag 10, `Built-in with Same Command` ⌃⌘N tag 11); New Tab ▸ (same pattern, ⌘T / ⌃⌘T); New Command… ⇧⌘N; New Remote Connection… ⇧⌘K; Import… ⌘O; Close Window ⇧⌘W (tag 1) with an Option-alternate also archived as ⇧⌘W (tag 0, localization key `1062.title`); Close Tab (tag 2, no archived key equivalent) with Option-alternate Close Other Tabs; Use Settings as Default; Export Settings…; Export Text As… ⌘S; Export Selected Text As… ⇧⌘S; Show Inspector ⌘I; Edit Title ⇧⌘I; Send Reset ⌘R; Send Hard Reset ⌥⌘R; Print Selection… ⌥⌘P; Print… ⌘P.
- **Edit**: Undo ⌘Z; Redo ⇧⌘Z; Cut ⌘X; Copy ⌘C; Paste ⌘V; Paste Escaped Text ⌃⌘V; Paste Selection ⇧⌘V; Paste Escaped Selection ⌃⇧⌘V; Select All ⌘A; Clear All ⌘K; Clear Scrollback ⌥⌘K; Find ▸ (Find… ⌘F, Find Next ⌘G, Find Previous ⇧⌘G, Use Selection for Find ⌘E, Jump to Selection ⌘J).
- **View**: Show Tab Bar ⇧⌘T; Show Alternate Screen ⌘L; Split Pane ⌘D; Close Split Pane ⇧⌘D; Bigger ⌘+; Smaller ⌘−; Scroll to Top ⌘Home (`\uf729`); Scroll to Bottom ⌘End; Page Up ⌘PgUp; Page Down ⌘PgDn; Line Up ⌘↑; Line Down ⌘↓; Enter Full Screen ⌃⌘F.
- **Window**: Minimize ⌘M; Zoom; Cycle Through Windows ⌘`; Open Window Group ▸; Save Windows as Group…; Return to Default Size; Select Next Tab ⌘}; Select Previous Tab ⌘{; Move Tab to New Window; Merge All Windows; Bring All to Front.
- **Help**: Terminal Help ⌘?; Open man Page for Selection ⌃⌘?; Open man Page for "%@" ⌃⌘?; Search man Page Index for Selection ⌃⌥⌘/; Search man Page Index for "%@" ⌃⌥⌘/.
- Context menus (TTWindow.nib): text area (Open URL, New Window/T Tab at Folder, Open man Page, Search man Page Index, Look Up, Search the Web, Copy, Paste, Show Inspector); tab (New Tab with these settings, New Tab with Same Command, Inspect Tab, Close Tab, Close Other Tabs, Move Tab to New Window); tab-bar background (New Tab ▸, Show Inspector).
- **Context menus** `[VERIFIED]` (`-[TTView menuForEvent:]` @0x1000609e5, `-[TTTabView menuForEvent:]` @0x10005272b): a right click outside the selection selects the path under the pointer, or else the word. Then only what fits is shown: for an address Open URL (for a file's also the two Folder items), for a path the two Folder items and Search man Page Index, for a word the two man items; with any text Look Up "…" (cut after 24 characters) and Search with the web search's name. Copy, Paste and Show Inspector are always there. Beside the tabs and on the scroller: New Tab ▸ and Show Inspector. The port takes a path for one only with a slash in it `[INFERRED]`, and has no Dictionary, so Look Up is grey.
- `[INFERRED]` Close Tab/Close Window titles and key equivalents are swapped dynamically at runtime (the nib archives both items with tags 1/2 and Option-alternates; the ⇧⌘W/⌘W pairing seen in the running app is assembled in code). Not confirmed in the partial decompile.

### Windows and panels (nibs) — [VERIFIED]

- **TTWindow.nib**: class `TTWindow`, style mask 271 = titled|closable|miniaturizable|resizable|**unified title and toolbar** (0x100) — the tab bar lives in the title-bar area, not below it. Design frame {{159, 495}, {524, 327}} on a 1920×1178 screen; min size {213, 129}, content min {213, 107}; frame autosave name `TTWindow`; restorable.
- **TTAppPreferences.nib**: `NSPanel`, style 3 (titled|closable, **not resizable**), rect {{424, 382}, {637, 456}}, content min {637, 456}, autosave `TTAppPreferences`. Toolbar (not user-customizable, size mode 1) with exactly four items: **Startup, Settings, Window Groups, Encodings**. Outer tab view ids: `StartupPane`, `WindowSettingsPane`, `WindowGroupsPane`, `EncodingsPane`. The Settings pane contains an inner tab view with **five** items (ids `1`, `Item 2`, `Item 3`, `Item 4` ×2) — Text, Window, Shell, **Keyboard**, Advanced. Profile list action menu (gear): Duplicate Settings, Restore Defaults, Use Settings for Copy, Import…, Export…. "When the shell exits" popup: Close the window / Close if the shell exited cleanly / Don't close the window. "Declare terminal as" popup list begins: ansi, dtterm, nsterm, rxvt, vt52, … (alphabetical; full list not dumped).
- **TTInspector.nib**: `NSPanel` utility window (style 27 = titled|closable|resizable|utility), rect {{848, 380}, {262, 435}}, min {261, 413}, autosave `TTInspector`, contains a tab view.
- **TTFindPanel.nib**, **TTRunCommand.nib**, **TTGenericPickerPanel.nib**, **TTGenericSavePanel.nib**, **TTProfileSaveAccessory.nib**, **TTWorkspaceSaveAccessory.nib**, **ServiceBrowser.nib** also exist — the original has dedicated nibs for run-command, pickers, save panels and window-group saving that the port replaces with `QInputDialog`/`QFileDialog`.

### Defaults registered in the binary — [VERIFIED] (decompiled `+[… initialize]` + pointer resolution in the Mach-O data segment)

- `StartupAction` = 1; `NewWindowSettingsBehavior` = 1 (Default Settings); `NewWindowWorkingDirectoryBehavior` = 1 (Default Working Directory); `NewTabSettingsBehavior` = **2 (Same Settings)**; `NewTabWorkingDirectoryBehavior` = **2 (Same Working Directory)**. (Behavior values match the tag=1/tag=2 popup items in TTAppPreferences.nib.)
- `FocusFollowsMouse` = 0; `FocusFollowsMouseInBackground` = 1; `MouseCopyPasteUsesClipboard` = 0 (mouse selection does not go to the general clipboard); `PasteSelectionMouseButton` = 2 (middle button pastes the selection).
- `ShouldLimitRestoreScrollback` = 1; `RestoreScrollbackLines` = 10000; `RestoreScrollbackANSIColor` = 9 (window-restoration scrollback, not the live profile limit).
- `WarnAboutQuarantinedSSHURLs` = 1; `WarnAboutQuarantinedTelnetURLs` = 1; `ApplePressAndHoldEnabled` = 0; `HasMigratedDefaults` = 0.
- `+[TTView trustedFontFamilyNames]` = `("Monaco")`.

### Profiles (Contents/Resources/Initial Settings/*.terminal) — [VERIFIED] (keyed archives decoded)

Original ships **ten** profiles: Basic, Grass, Homebrew, Man Page, Novel, Ocean, Pro, Red Sands, Silver Aerogel, **Solid Colors**. `settings.plist` there says `Default Settings = Basic`. Decoded values:

| Profile | Font | Antialias | Notable decoded values |
|---|---|---|---|
| Basic | Menlo 11 | yes | no color keys (system defaults); `ProfileCurrentVersion` 2.01 |
| Pro | Monaco 10 | **no** | bg black **alpha 0.85**, text white 0.948, bold white 1.0, selection gray 0.254, cursor gray 0.302; `shellExitAction` 2; `ShowWindowSettingsNameInTitle` false; `BackgroundBlur` 0 |
| Homebrew | Andale Mono 12 | **no** | bg black alpha 0.9; text (40,254,20); **bold (0,255,0)**; selection (9,0,233) **alpha 0.65**; cursor (56,254,39); `CursorBlink` **true**; `CursorType` 0 |
| Grass | Courier 12 | yes | bg (19,119,61); text (255,240,165); bold (255,176,59); selection (182,73,38); cursor (142,40,0) |
| Novel | Courier 12 | yes | bg (223,219,195); text (59,35,34); **bold (128,42,25)**; selection (116,115,80) **alpha 0.76**; cursor (58,35,34) **alpha 0.65** |
| Ocean | Menlo 11 | yes | bg (34,79,188); text/bold white; selection (33,109,255) |
| Red Sands | Menlo 11 | yes | bg (122,37,30) **alpha 0.85**; text (215,201,167); bold (223,189,34); selection (61,25,22); cursor white; `CursorType` **1 (underline)** |
| Silver Aerogel | Menlo 11 | yes | bg gray 0.5 **alpha 0.5** + `BackgroundBlur` **1.0**; bold white; **selection (101,102,138)**; cursor gray 0.85 |
| Man Page | Menlo 11 | yes | bg (254,244,156); **`rowCount` 48** |
| Solid Colors | Menlo 11 | yes | uses `BackgroundImageBookmark` (background image) |

Several profiles use **translucent colors and background blur**, which the port does not model at all.

### What a profile has where its file is silent — [VERIFIED] (`-[TTBuiltinProfile init]` 0x100003da5)

- Window: 24 rows, 80 columns; title with the active process's name and the dimensions, nothing else.
- Cursor: block (0), no blinking, its color halfway between text and background. Text: bold fonts on, bright colors for bold off, blinking text on, ANSI colors on.
- Scrollback: kept without limit by the settings, 10,000 lines in the built-in value; scrolls down on input.
- Shell: `shellExitAction` 2, `warnOnShellCloseAction` 1, not run as a shell command.
- Keyboard: Option is not Meta (accepted difference: on in the port), Delete does not send Backspace. Bell audible, not visual.
- Advanced: `xterm-256color`, UTF-8 (4), East Asian ambiguous characters narrow, locale variables set, newlines converted on paste, non-ASCII characters not escaped.
- ANSI colors, black to white without the greys: normal red 0.6, green and blue-green 0.65, yellow 0.6/0.6, blue and magenta 0.7, grey 0.75; bright grey 0.4, red, yellow, magenta, cyan, white 0.9, green 0.85, blue 1.0. Code: `Profiles.cpp`.

### Profile data pipeline (slice 2, 2026-12-30) — [VERIFIED]

Repo §3 forbids hardcoding these values in `src/apps/`, so they travel through the theme pipeline instead of being edited in place:

`make_theme.py` (`terminal_profiles_theme_text()`, decoder helpers `_archive_class`/`_archive_floats`/`_archive_color`/`_archive_font`) reads the ten `.terminal` keyed archives from `TERMINAL_PROFILES_DIR` (`Initial Settings`) plus `settings.plist` (`Default Settings`) and appends `[terminal] default_profile` + `[terminal.profiles."Name"]` tables to the generated `theme.toml` (colors as `#rrggbb` + `<key>_alpha`, font as an inline table, plus antialias/blink_cursor/cursor_shape/rows/columns/on_exit). The Sea Lion look declares the eleven source files in `looks/sea-lion/needed-files.txt` (part `BaseSystem`, checksums verified against the installed system) with an `import_brings` note in `looks/sea-lion/updates.toml` revision 67 — existing imported themes need a re-import to gain the profile tables. The port reads them via `Aqua::Theme::shellTheme()` (the whole `theme.toml` embedded in the shell settings JSON) and `Profiles::loadThemeProfiles()` (`Profiles.cpp:164`), which merges theme profiles key-by-key over the built-ins and falls back to the built-ins when no theme data exists (no-asset runs degrade gracefully). Schema documented in `docs/themes/programs.md` ("Terminal settings profiles"). Verified standalone against `/mnt/ziom2/re-workspace/system`: emitted values match the decoded originals exactly (e.g. Homebrew bold `#00ff00`, selection `#0900e9` alpha 0.65, bg alpha 0.9, Andale Mono 12, antialias false, blink true; Pro Monaco 10, on_exit 2, bg alpha 0.85; Man Page rows 48; Red Sands cursor_shape 1; Novel bold `#802a19`; Silver Aerogel selection `#65668a`, bg alpha 0.5).

### Process spawning — [VERIFIED]

- The binary contains `/usr/bin/login`, `loginCommand`, `_loginCommand`: the "Default login shell" option runs `/usr/bin/login` (which itself prints the `Last login: … on ttysNNN` line — the string `Last login` appears **nowhere** in Terminal.app's binary or `.strings`; it comes from `login(1)`, confirmed present in `/mnt/ziom2/re-workspace/system/usr/bin/login`).
- `[Process completed]` is a `CFSTR` in the binary (decompiled line 35012) — printed when the shell exits.
- `ApplicationShouldTerminateAfterLastWindowClosed:` selector present (document-app survival is configurable).

### Resources the port does not use — [VERIFIED] (file listing)

`TabClose*.tiff` (normal/pressed/rollover/busy variants), `TabAlert.tiff`, `splitopen.tiff`/`splitclose.tiff`, `ShadowedIBeam.tiff` (Terminal's own text cursor), `Startup.tiff`, `WindowGroups.tiff`, `Encodings.tiff`, `keyMappings.plist`, `Terminal.sdef` (AppleScript dictionary), per-profile `.terminal` files.

### The window — [VERIFIED]

- Padding 0x100012756, cell size 0x1000669ff. 80 x 24 in Menlo 11 gives a content of 585 x 365, a scroller of 15 included.
- Title 0x10001ac7f; the folder's icon and path behind it 0x10001b4c7.
- Split pane (0x100056c58), close it (0x10005714d): one divider of 7 (0x1000192f2). The upper pane shows what was scrolled away, the lower one goes on. `setActivePane:` (0x10001cba2) is called only when a tab is made (0x10004ae25), split or unsplit, so typing and the cursor stay in the lowest pane. Each pane has a selection of its own (`_textSelectionRanges`), and menu commands act on the one clicked last (`-[TTWindowController _targetPane]` 0x10002c051) [VERIFIED].

## 3. Gap table

Shortcut notation: original ⌘ maps to Ctrl in Darwinism by project convention (PARITY.md "Accepted differences"). Shortcut policy for shell-conflicting keys was the user's decision on 2026-12-30: conflicting ⌘X stay on the shipped Ctrl+Shift+X, their ⇧⌘X partners on Ctrl+Shift+Alt+X; safe combinations map directly (⌥⌘X → Ctrl+Alt+X, ⌃⌘X → Ctrl+Meta+X, ⌘+navigation keys → Ctrl+same). "Port shortcut" lists what `TermWindow.cpp buildMenus()` registers now.

| Original | Evidence | Port (`file:line`) | Change needed | Done |
|---|---|---|---|---|
| Tab bar inside unified title bar (style 271); tab artwork from `TabClose*.tiff`/`TabAlert.tiff` | TTWindow.nib style mask; Resources listing | Separate 23 px `TabStrip` widget below the title bar, custom-painted, hardcoded gradient colors, emoji 🔔 bell, drawn × and + (`TermWindow.cpp:44-175`) | Move tab strip into the title-bar area; artwork via theme-installer; colors via theme, not code | no |
| Hardcoded Mavericks colors in generic code (tab strip gradients, `kMacAnsi`) | `TermWindow.cpp:63-100`, `Profiles.cpp:9-12` | Profile colors/fonts/metrics moved to the theme pipeline (slice 2, see §2); tab-strip gradients and ANSI defaults still hardcoded | Tab-strip colors and `kMacAnsi` still need theme keys | **partial** (profiles done via pipeline; tab strip + ANSI open) |
| Ten built-in profiles incl. **Solid Colors** | Initial Settings listing | Pipeline emits all ten from the original `.terminal` files (`make_theme.py`); Solid Colors' `BackgroundImageBookmark` (background image) is not modeled | Background-image support for Solid Colors | **partial** (all ten present; background image open) |
| Per-profile fonts: Menlo 11 (Basic/Ocean/Red Sands/Silver Aerogel/Man Page), Monaco 10 (Pro), Andale Mono 12 (Homebrew), Courier 12 (Grass/Novel); Pro/Homebrew `FontAntialias` = false | `.terminal` Font archives | Theme pipeline emits per-profile font family/size/antialias; `Profiles::loadThemeProfiles()` applies them (family resolved via `Aqua::firstInstalled` with Menlo/Monaco/Andale Mono/Courier fallbacks) | — | **yes** (slice 2, pinned by themeProfiles test) |
| Profile colors incl. alpha: Homebrew bold (0,255,0) vs port (40,254,20); Homebrew selection alpha 0.65; Novel bold (128,42,25) vs port (139,0,0); Silver Aerogel selection (101,102,138) vs port (194,194,194); Grass bold (255,176,59) vs port (255,182,61); translucent backgrounds (Pro 0.85, Red Sands 0.85, Silver Aerogel 0.5 + `BackgroundBlur` 1.0) | `.terminal` color archives | Exact colors with alpha now emitted by the pipeline and applied by the port (pinned by themeProfiles test) | Translucency/blur itself needs compositor support or an accepted-difference entry | **partial** (colors exact; translucency/blur open) |
| Homebrew `CursorBlink` true; Red Sands `CursorType` 1 (underline); Pro `shellExitAction` 2 (Don't close) | `.terminal` | Defaults were blink false / block / CloseIfClean for all | Set per-profile behavior defaults in `Profiles::builtIns()` | **yes** (slice 1; also emitted by the pipeline) |
| Man Page `rowCount` 48 | `.terminal` | 24 rows for all | Per-profile rows via the profile data pipeline (dimension data) | **yes** (slice 2, pinned by themeProfiles test) |
| New tabs default to **Same Settings** (`NewTabSettingsBehavior`=2) | registered defaults | Default was false → Default Settings | Flip default in `Prefs::newTabsSameSettings()` | **yes** (slice 1) |
| New windows: Default Settings + Default Working Directory (`NewWindowSettingsBehavior`=1, `NewWindowWorkingDirectoryBehavior`=1) | registered defaults | New window uses the startup-profile setting; directory defaults to home (`main.cpp:66-77`, `TermView.cpp:327-330`) | Separate startup action from new-window behavior | no |
| "Default login shell" runs `/usr/bin/login`; `Last login:` printed by login(1) | binary strings; `login` in extracted system | Port execs `$SHELL` directly and **synthesizes** `Last login: … on ttysNNN` itself (`TermView.cpp:395-415`) | Linux login(1) needs root for a user session — recorded as accepted difference in PARITY.md | accepted difference |
| Shell menu order/titles: Import… ⌘O; Export Settings…; Export Text As… ⌘S; Export Selected Text As… ⇧⌘S; Print Selection… ⌥⌘P; Send Reset ⌘R; Send Hard Reset ⌥⌘R | MainMenu.nib + connectors (`open:`, `exportSettings:`, `saveTextAs:`, `saveSelectedTextAs:`, `printTerminalSelection:`, `sendSoftReset:`, `sendHardReset:`) | Items added in nib order with policy shortcuts; Import…/Export Settings… deferred to the .terminal I/O slice; Print… now prints all, Print Selection… only the selection | Import/Export need .terminal plist read/write | **partial** (all but Import/Export Settings) |
| Show Inspector ⌘I toggles (`toggleInspectorPanel:`); Edit Title ⇧⌘I focuses the Inspector title field (`selectTitleField:`) | MainMenu.nib connectors | Show Inspector now toggles; Edit Title reveals the Inspector and focuses its title field (was a QInputDialog) | — | **yes** (slice 1) |
| Close Window ⇧⌘W / Close Tab ⌘W with runtime title swap | MainMenu.nib (tags 1/2 + alternates) | Both items present with policy shortcuts; no dynamic title swap | Dynamic swap needs the runtime menu validation pass | no (approximation documented) |
| Edit menu: Undo ⌘Z, Redo ⇧⌘Z, Cut ⌘X (first-responder `undo:`/`redo:`/`cut:`), Paste Escaped Text ⌃⌘V (`pasteEscaped:`), Paste Escaped Selection ⌃⇧⌘V (`pasteSelectionEscaped:`), Clear All ⌘K (`clearAll:`), Clear Scrollback ⌥⌘K in **Edit** (`clearScrollback:`) | MainMenu.nib + connectors + decompiled semantics | All added in nib order with policy shortcuts; Undo/Redo/Cut forward to a focused QLineEdit; Clear Scrollback moved from View to Edit; Paste Selection moved off Shift+Insert | — | **yes** (slice 1) |
| `pasteEscaped:` applies `-[NSString escapedFilename]` = `stringByEscapingPathAndInitialTilde:`(1), set `\!|&;<>()$'` 	\n*?[]#~=%{},:"` | decompiled @0x100046c08/0x100046d59 | `TermView::escapePath()` implements the exact set (old set wrongly had `^`, missed `\n` and `:`); pasteEscaped writes raw (no \n→\r, no bracketed markers) so backslash-newline survives as a line continuation; drops use the a3=0 form (leading ~ kept) | — | **yes** (slice 1, pinned by escaping test) |
| Clear All `clearAll:`: clears selection, wipes visible lines + scrollback, keeps the cursor line | decompiled `-[TTView clearAll:]` @0x10005e8db + `-[TTLogicalScreen clearScrollback]` @0x10005a195 | `TermView::clearAll()`: ED 2J + re-emits the cursor line with autowrap off + CUP restore; **approximation**: the re-emitted line loses its rendition until the shell redraws (libvterm cells are read-only) | Exact cell writing needs emulator-layer work | **partial** (approximation documented) |
| Jump to Selection ⌘J = `centerSelectionInVisibleArea:` (centers selection, else cursor line, only when not fully visible) | MainMenu.nib connector + decompiled @0x10005f86b | Was an empty lambda; now implemented in `TermView::centerSelectionInVisibleArea()` | — | **yes** (slice 1) |
| View menu: Show Tab Bar ⇧⌘T; Bigger ⌘+/Smaller ⌘−; scroll keys ⌘Home/⌘End/⌘PgUp/⌘PgDn/⌘↑/⌘↓; Enter Full Screen ⌃⌘F (`toggleFullScreen:`) | MainMenu.nib | All present with direct/policy shortcuts; Enter Full Screen toggles `showFullScreen()`; **removed port inventions**: Default Font Size Ctrl+0, hidden Ctrl+=, Shift+Home/End/PgUp/PgDn scroll handling in keyPressEvent, Ctrl+PgDn/PgUp tab-cycling extras | — | **yes** (slice 1) |
| Show Alternate Screen ⌘L = `toggleShowAlternateDisplay:` → `activateAlternateScreen:clearing:` with clearing=0 | MainMenu.nib connector + decompiled @0x10005f9ef | Not ported; libvterm owns the alternate buffer and exposes no view of the inactive one | Emulator-layer buffer work | no |
| Split Pane ⌘D / Close Split Pane ⇧⌘D (`splitActivePane:`/`closeActivePane:`), `splitopen.tiff`/`splitclose.tiff` | MainMenu.nib + Resources | `src/apps/darwin-apps/terminal/src/TermView.cpp`: one split, each pane with its own selection (`panesSelectOnTheirOwn()` in the tests) | — | **yes** |
| Window menu: Cycle Through Windows ⌘` (`_cycleWindows:`), Return to Default Size, Select Next/Previous Tab ⇧⌘]/⇧⌘[, Move Tab to New Window, Merge All Windows, Bring All to Front; Minimize ⌘M | MainMenu.nib + shared `addWindowMenu` | All present in nib order; Cycle Through Windows implemented; Minimize moved to Ctrl+Shift+M (⌘M is physical ^M = Return); tab-cycling extras removed | — | **yes** (slice 1) |
| Open Window Group ▸ / Save Windows as Group… (`saveWorkspace:`), `TTWorkspaceSaveAccessory.nib` | MainMenu.nib + Resources | Not ported; prefs Window Groups pane is a placeholder label | Large feature | no |
| Help menu: man-page items (`openManPageForSelection:`/`searchManPagesForSelection:`, ⌃⌘? and ⌃⌥⌘/, dynamic “%@” titles) | MainMenu.nib + Localizable.strings | Added; run `man`/`man -k` in a new window with the selected word (shell-escaped); titles update on menu show | — | **yes** (slice 1, Linux backend adaptation) |
| Secure Keyboard Entry (`toggleSecureKeyboardEntry:`) | MainMenu.nib connector | Not ported — no Wayland equivalent | Recorded as accepted difference in PARITY.md | accepted difference |
| Preferences: NSPanel 637×456, **not resizable**; Settings has **five** tabs incl. **Keyboard**; Encodings | TTAppPreferences.nib; recording | `Prefs.cpp`, by the nib's frames with the original's small controls; encodings can be chosen | Key mappings, window groups and the background picture stand greyed | **yes** (layout), no (those functions) |
| Inspector: utility NSPanel 262×435 (min 261×413) with tab view; find panel, run-command, pickers, save panels have own nibs | TTInspector.nib, TTFindPanel.nib, TTRunCommand.nib… | Initial size now `resize(262, 435)` (`TermWindow.cpp:988`), still resizable; custom panels (find/run-command use QInputDialog) | Compact-layout port, then fixed size/style masks; dedicated panels | **partial** (initial size only) |
| Terminal's own text cursor `ShadowedIBeam.tiff` | Resources | `Qt::IBeamCursor` | Cursor artwork via theme-installer | no |
| `.terminal` import/export format (profile plists) | Initial Settings; `open:`/`exportSettings:` | QSettings-only storage | Read/write `.terminal` plists (needs a plist + keyed-archive codec) | no |
| "Declare terminal as" list includes dtterm, nsterm, rxvt, vt52 | TTAppPreferences.nib Menu#1605 | Now the original nib order: ansi, dtterm, nsterm, rxvt, vt52, vt100, vt102, xterm, xterm-16color, xterm-256color (`Prefs.cpp:427`) | — | **yes** (slice 2) |
| Shortcut firing: one owner per key | found by `terminal-menu-tests` | **Bug found and fixed in slice 1**: hidden window-level actions duplicated Ctrl+Shift+N/T with the submenu first items → ambiguous, never fired (pre-existing). Now the submenu item owns the shortcut and is associated with the window via `addAction` | — | **yes** (slice 1, pinned by newWindowShortcutFires) |
| Emulator: original `TTVT100Emulator` (own VT parser) vs port libvterm | binary classes | libvterm | Escape-sequence/mouse-reporting parity unverified [UNKNOWN] — needs a sequence-by-sequence comparison | no |
| Scrollback reflow: original 2.4 does not reflow scrollback on resize [INFERRED] — port enables libvterm reflow | `TermView.cpp:107` (`vterm_screen_enable_reflow`) | reflow on | Verify against 10.9 behavior; likely disable | no |
| Minimum-contrast color adjustment (`readable()`, 4.0 ratio) | `TermView.cpp:577-606` | implemented | Verify whether 10.9.5 Terminal 2.4 has this at all [UNKNOWN]; if not, remove | no |
| Dark-theme variant of Basic profile (`Profile::resolved()`) | `Profiles.cpp:31-41` | implemented | 10.9 has no dark mode — decide whether this stays as a Darwinism theme integration | no |
| ANSI color defaults | `TTBuiltinProfile` (§2) | `Profiles.cpp` | Move them to the theme | **yes** (values) |
| Default profile values not in `.terminal` files | `TTBuiltinProfile` (§2) | `Profiles.h`, pinned by `terminal-menu-tests` | — | **yes** |
| About box | port said "Drawn after Terminal 2.1 for Mac OS X 10.6" | now "Drawn after Terminal 2.4 for OS X 10.9" | — | **yes** (slice 1) |

Matches found (no change needed): toolbar pane names Startup/Settings/Window Groups/Encodings; "When the shell exits" three options; middle-click paste selection and selection-not-on-clipboard (`MouseCopyPasteUsesClipboard`=0, `PasteSelectionMouseButton`=2 vs `TermView.cpp` mouse handling); `[Process completed]` on shell exit; default profile Basic; default term type xterm-256color [INFERRED].

## 4. States covered

| | Spec | Port | Compared |
|---|---|---|---|
| Menus, shortcuts, enabled states | yes (nib-dumped) | yes, slice 1 | pinned by terminal-menu-tests (structure + shortcut values); no visual comparison |
| Window size, resizing, layout | partial (nib frames) | yes | no |
| Fonts, colors | yes (profiles decoded) | yes | no |
| Active and inactive window | no | yes | no |
| Pressed, hover, disabled, focused | no | partial | no |
| Aqua and Graphite | no | no | no |
| 1x and 2x | no | no | no |
| Animations, sounds | no | partial | no |
| Empty and error states | no | partial | no |
| Settings kept (`NSUserDefaults`) | partial (registered defaults) | yes (QSettings) | no |

## 5. Checks

- `terminal-menu-tests` (`src/apps/darwin-apps/terminal/tests/TermMenuTests.cpp`, added 2026-12-30, run via ctest with `QT_QPA_PLATFORM=offscreen`): 8/8 pass — menu titles and order for Shell/Edit/View/Window/Help against the nib, ~40 shortcut values against the policy table, the app-menu overrides, `escapePath` against the recovered character set, `newWindowShortcutFires` (which caught the pre-existing ambiguous-shortcut bug), and `themeProfiles` (slice 2: writes a fake shell-settings JSON with `[terminal.profiles]` tables, asserts Homebrew bold `QColor(0,255,0)`, bg alpha ≈0.9, selection alpha ≈0.65, font size 12, antialias off, blink on, Man Page rows 48, an added "Test Profile", `defaultName()` == "Pro", and that Basic keeps its built-in values). Build: `cmake -S src/apps/darwin-apps -B <build> && cmake --build <build>`; the app binary also smoke-ran headless without `DESKTOP_SHELL_SETTINGS` (stays up — no-asset fallback OK; run with a foreign `USER` so the single-instance socket cannot reach a live desktop instance).
- Python suites after slice 2: `tests/test_about_theme.py` 65 passed (imports the modified `make_theme.py`); `tests/test_session_config.py` — the 26 failures are byte-identical on a pristine `git archive HEAD` copy (pre-existing environment issues, not caused by these changes; the working tree passes one test more than HEAD); `TestSeaLionUpdates` 9/9 pass with the revision-67 `updates.toml` entry; `ruff check make_theme.py` clean; `check_theme.py --collect docs/themes` accepts the new `terminal`/`terminal.profiles` keys with `unknown_keys()` empty.
- No side-by-side comparison has been run yet. Audit method: keyed-nib dumps (`/mnt/ziom2/re-workspace/terminal-audit/nibdump.py`, output `MainMenu.txt`), `.terminal` keyed-archive decoding, Mach-O pointer resolution for `registerDefaults` keys, strings inspection, and the existing partial IDA decompile. All artifacts stay outside git.
- Reference screenshots for Terminal: none in `/mnt/ziom2/re-workspace/mavericks-screenshots` (per `dev/re-tool find Terminal`: "reference screenshots: 0") — a side-by-side comparison needs a capture source first.
