# Porting and repairing OS X 10.9 applications

The method, what to check, and how Mavericks and Cocoa behave in general. What is known about one program is in its spec in [re/](re/README.md); sizes, fonts, colors and timings that all programs share are in [re/APPKIT_FACTS.md](re/APPKIT_FACTS.md).

| Section | For |
|---|---|
| [Method](#method) | How to find out what the original does |
| [What to check: the whole app](#what-to-check-the-whole-app) | The list for every port and every check |
| [Definition of done](#definition-of-done-for-another-port) | Before saying it is finished |
| [Pitfalls](#pitfalls) | Mistakes that were made here before |
| [Text views' context menu](#text-views-context-menu), [Menu drawing](#menu-drawing), [Menu shortcuts](#menu-shortcuts), [Menu animation](#menu-animation) | Menus |
| [Shared controls](#shared-controls) | Splitters, path bars, hiding programs |

## Method

The steps are in `AGENTS.md` §7, the commands in [re/README.md](re/README.md).

1. Identify the exact build and bundle. Two programs of one name can differ between 10.9 updates.
2. Read what is known (`dev/re-tool find NAME`), then `Info.plist`, strings and nibs, then the code. `dev/re-tool inventory APP` lists all of a program's windows and parts.
3. Keep apart what was observed, what was concluded from it, and what is not known: `[VERIFIED]`, `[INFERRED]`, `[UNKNOWN]`.
4. Read constants and branches in the assembly (`dev/re-tool asm`). Decompilers get floating-point values, struct returns and message receivers wrong.
5. Keep nib frames in AppKit's coordinates, from the bottom left, until the whole chain of parents is converted. A frame inside an `NSBox` counts from its content view.
6. Look at who does it. Much of what a program shows is AppKit's or HIToolbox's.
7. A grey item can be right, or hide something that is not built. Only the validation method tells.

## What to check: the whole app

A port covers everything the original program has, not only the window seen first. Make the inventory from the program itself (all its nibs, `Info.plist`, `.strings`, classes, plug-ins), then go through this list for both the original and the port. Record each line in the spec as checked, not applicable (why) or open. "Looks right" in one screenshot covers one state of one window.

**Windows**
- Every window, panel, sheet, drawer, popover, inspector and alert, with its text, buttons and default button. List all nibs: one without a counterpart in the port is a gap.
- Size, smallest and largest size, resizing of each view, zoom, full screen, position and size kept between launches, several windows, tabs.
- Title, document icon, edited mark, toolbar (items, customizing, display modes, overflow), status bars, sidebars, split views.

**Preferences**
- Every pane and tab, and every control in it: title, position, choices, default value, when it is enabled.
- What each setting really changes, whether at once or later, and its `NSUserDefaults` key. A control that changes nothing is a gap.

**Menus**
- Menu bar: every menu, item, submenu and separator in order, including the application, Window, Help and Services menus.
- For each item: title, shortcut, alternate with Option, check mark, when it is enabled, titles that change (Show/Hide, Undo ...), and what it does. Choose every item.
- Context menus on every kind of content, pop-up and action-button menus, the Dock menu, menu extras.

**Behavior**
- Launch, reopening from the Dock, closing the last window, quitting with unsaved work, restoring windows.
- Mouse: click, double click, right click, modifiers while clicking, dragging within and between programs, scrolling, gestures.
- Keyboard: shortcuts outside the menus, Tab order, arrows, Return, Escape, Space, typing to select, first responder.
- Undo and redo, copy and paste (which formats), find, selection, sorting, printing, sharing, Services.
- Files: types opened and saved, open and save panels, autosave, versions, errors for damaged or missing files.
- Work in the background, notifications, Dock badge and progress, talking to other programs.

**Look**
- Fonts, colors, icons, spacing, cursors, tooltips; active and inactive window; normal, hover, pressed, selected, focused, disabled.
- Aqua and Graphite, 1x and 2x, animations with their durations and curves, sounds.
- First launch, empty, loading, much content, very long names, errors, no network.

**System**
- App icon, name, About panel, Info.plist document types and URL schemes, `.desktop` file, Help, translations.

What Linux cannot do, or what depends on a service that is gone, stays in the list with that reason.

## Definition of done for another port

- [ ] Every line of "What to check: the whole app" is recorded as checked, not applicable or open.
- [ ] Every nib of the original has a counterpart or a gap in the spec.
- [ ] Every Preferences control works and has the original's default.
- [ ] Original bundle version and artifacts identified.
- [ ] Menu titles, order, shortcuts and dynamic items checked against nibs/strings.
- [ ] Enabled states checked against validation methods, not guessed from editability alone.
- [ ] Text selection, keyboard behavior and first-responder routing tested.
- [ ] Every enabled action exercised; every disabled item has an evidence-based reason.
- [ ] Context menus checked per application; no assumption of a shared implementation.
- [ ] Visual metrics checked at narrow and wide sizes and after refreshes.
- [ ] Full build and tests pass in a private harness.
- [ ] Every remaining platform limitation is listed explicitly; no unsupported `1:1` claim.

## Pitfalls

- A picture's name does not prove that it is used. `menu-selection` in `ArtFile.bin` looks like the selected menu item, but that one is drawn by code. Follow the calls.
- A passing test proves only what it checks. Compare with a source that the port did not produce itself: a formula, the nib, the original's strings.
- Offscreen tests do not show Wayland's focus, resizing and activation. Use `dev/test-session`.
- Tests must not depend on the computer: no particular graphics card, serial number or sound service, and not the desktop's own palette (set one in the test).
- Fonts: know whether a function expects the regular or the small font. Scaling 11 pt by 11/13 again gave rows of 9 pt.
- Qt: `setReadOnly(true)` alone leaves `Qt::TextSelectableByKeyboard` unset; `QTreeWidget::sortItems()` sorts children too; a widget must not delete itself in its own click, use `deleteLater()`.
- Qt greys a window that loses the keyboard, though the compositor keeps it activated (`QWaylandDisplay::handleKeyboardFocusChanged`, 6.12). The plugin `src/compositor/window-stays-active/` tells the window that it still has the keyboard while it is dragged or a menu or overlay has it, so a window stays active as a whole, as in OS X.
- Speech needs an engine that really starts (`flite`, `speechd`); Qt's `mock` engine is no speech.

## Text views' context menu

[VERIFIED — `NSTextViewContextMenu.nib`, AppKit 10.9.5] `NSTextView` filters one archived menu for the view and the event:

```text
Cut, Copy, Paste, separator, Quick Look Attachments, Font,
Spelling and Grammar, Substitutions, Transformations, Speech,
Writing Direction, Layout Orientation
```

There is no Select All. Submenus:

```text
Font:           Show Fonts, Bold, Italic, Underline, Outline, Styles…, Show Colors
Spelling and Grammar: Show Spelling and Grammar, Check Document Now, separator,
                Check Spelling While Typing, Check Grammar With Spelling,
                Correct Spelling Automatically
Substitutions:  Show Substitutions, separator, Smart Copy/Paste, Smart Quotes,
                Smart Dashes, Smart Links, Data Detectors, Text Replacement
Speech:         Start Speaking, Stop Speaking
```

For text that can be selected but not edited (System Information's report) Transformations, Writing Direction and Layout Orientation are left out, and:

| Item | State | Decided by |
|---|---|---|
| Cut, Paste, Bold, Italic, Underline, Outline, Check Document Now, all toggles, **Show Substitutions** | off | `isEditable` |
| Copy | on with a selection | |
| Show Fonts, Styles…, Show Colors, **Show Spelling and Grammar** | on | `isSelectable` |
| Start Speaking | on with text; speaks the selection or everything | |
| Stop Speaking | on while speaking | |

Methods: `menuForEvent:` 0x70ba04, `validateMenuItem:` 0x384496, `validateUserInterfaceItem:` 0x3852af.

Programs change this menu on their own, so check each. TextEdit (`textView:menu:forEvent:atIndex:`) removes Layout Orientation and empty submenus in documents with pages.

## Menu drawing

[VERIFIED — HIToolbox and CoreUI 10.9.5, blue Aqua at 1x, unless marked]. More in [re/RE_SPEC_Dock_MenuBar.md](re/RE_SPEC_Dock_MenuBar.md).

- **Background**: ArtFile picture 0943 `menu-allround`, 20×20, sliced 4/12/4 and 5/11/4: `#F7F7F7` with alpha 251, rounded corners, no dark border. It reaches 4 pt above and below the items (`__HIThemeDrawMenuBackgroundWithRenderer` 0x6ddc8).
- **Selected item**, over the whole row, drawn by code (`CUIArtFileRenderer::DrawMenuItem` 0x14922 → `DrawGradient` 10051):

  | Part | Color |
  |---|---|
  | Top line, 1 px | `#587FEE` |
  | Between | `#6389F8` to `#2160F6` |
  | Bottom line, 1 px | `#0D52EB` |
  | Left and right edge | none |

  Picture 0948 `menu-selection`, with a border all round, is not used for it.
- **Heights**: separators 12 (`NSMenuItemCell calcSize` 0x1ac2bc). Items: the tallest of title, picture and mark, at least 14, plus 5; with the 14 pt menu font 22 `[INFERRED]`.
- **Separator**: one line, black at 10 %, centred, 1 px in from both sides.
- **Insets** (`_HIThemeGetMenuExtra` 0x75818): two points at the bottom, or one above and three below with an icon; 39 at the side of a submenu's arrow.
- **Submenu arrow**: 11×11, 10 from the edge, centred vertically and rounded up.
- **Width** is worked out from text, picture and shortcut of all items; there is no fixed one.

## Menu shortcuts

[VERIFIED] How Mavericks draws modifier keys in menus. AppKit 10.9.5
(`basesystem/extracted/AppKit`, `_NSMenuServicesView getKeyEquivalentCellForItem:`,
IMP `0x89a0b3`) walks a four-entry table at `0xa4f5a0` (modifier masks) and
`0xa4f5c0` (UTF-16 glyphs) and appends one glyph per set modifier, in this
order: Control `0x40000` -> U+2303 UP ARROWHEAD (⌃), Option `0x80000` ->
U+2325 (⌥), Shift `0x20000` -> U+21E7 (⇧), Command `0x100000` -> U+2318 (⌘).
HIToolbox `__const` (`0x297230`-`0x297278`) holds the same precomposed strings
(⌃⇧⌘, ⌃⌥⌘, ⌃⌥⇧⌘), so Carbon-drawn menus use the same glyphs. ASCII `^`
(U+005E) is never used in Mac menus; caret notation (`^M`) is an Emacs/terminal
convention, not menu notation. In Lucida Grande, U+2303 renders as a small
caret-like arrowhead, so a menu showing ⌃M reads visually as "^M".

[VERIFIED] Terminal 10.9.5's Window menu, from `MainMenu.nib` (Base.lproj)
of Terminal.app extracted from `BaseSystem.dmg` (Terminal binary SHA-256
`b1c84e536adad6c08c33b29a5947f9c3fff8f6bd34005bb578c4806ee7a70d3e`; kept in
`/mnt/ziom2/re-workspace/mavericks/terminal/`). The Window menu's first item
has key equivalent `m` with modifier mask `0x100000` (NSCommandKeyMask):
Minimize is ⌘M, not Control+M. The same nib shows the app menu's Hide Others
as `h` mod `0x180000` (⌥⌘H) and Help menu items with `0x1c0000` (⌃⌥⌘).

In the port, shortcuts are written the way Qt does on a Mac: Ctrl is ⌘ Command,
Meta is ⌃ Control, Alt is ⌥ Option. The exporters
(`src/apps/darwin-apps/aqua/src/DBusMenuExporter.cpp` `dbusShortcut()`,
`src/apps/finder/src/DBusMenuExporter.cpp`) and the menus drawn in windows
(`AquaStyle.cpp` `macShortcut()`, `system-information/menu_style.cpp`
`shortcutText()`) name the keys by role, Command as "Super" and Control as
"Control", in AppKit's order: Control, Option, Shift, Command. Pinned by
`tests/test-menu-shortcuts.cpp` and `tests/tst_quit_item.qml`. The key that is
pressed for Command stays Ctrl in programs; the compositor's own are on Super.

## Menu animation

REA of `basesystem/extracted/HIToolbox` (10.9.5; menus are Carbon-drawn even
for Cocoa apps, via NSCarbonMenuImpl).

- [VERIFIED] Dropdown menus **open** instantly. `ShowMenuWindow` (@0x77fe3)
  shows the menu window through `ShowHideWindows`, `BringToFront`,
  `HIWindowFlush`; no fade-in exists anywhere (the only `_FadePlatformWindows`
  callers are the menu close below, `DisposeHelpTag` @0x17d6a9 for help tags,
  and `BeginFadeTransition` @0x230772 for window transitions).
- [VERIFIED] Dropdown menus **close** with a 0.16 s fade, on every close —
  item chosen or dismissed. `TrackMenuCommon` exits through
  `SelectItemAndRestoreAllMenuBits` (@0x82014; callers @0x61a01, @0x79cc4,
  @0x79cd3), which — when no item was selected, via `je 0x821e1` @0x82044 —
  still reaches the fade: if `gMenuFlash` (@0x2d1c68, initial value 3, never
  written in the binary) is positive and flag 0x177 of the select data is set,
  it collects the menu tree's platform windows and calls
  `_FadePlatformWindows` (@0x82bdb; duration float 0.16 @0x2999d8, completion
  callback `MenuFaded` @0x82f8e), then runs the event loop in mode
  `com.apple.hitoolbox.windows.windowfadingmode` until the fade completes.
  The windows are hidden afterwards (`HideMenus` @0x8350f → `HideMenuWindow`
  @0x835ad), already transparent.
- [VERIFIED] When an item is **chosen**, it blinks first: dark 50 ms, lit
  50 ms. `FlashFeedback` (@0x82386, called @0x821dc before the fade check;
  also @0x7aa0c in `IsUserStillTracking`) drives the menu view's
  `SimulateHitSelf` — `HIMenuView::SimulateHitSelf` @0x82858 hilites,
  flushes, waits on the double 0.05 @0x296740, re-hilites, flushes, waits
  again. (The FlashFeedback → SimulateHitSelf link is virtual dispatch;
  [INFERRED] from the call chain, the 50/50 timings themselves are
  [VERIFIED].)
- [VERIFIED] Clicking a menu title gives a 0.1s highlight flash, nothing
  more. `HiliteMenuTitle` (@0x58ce9) hilites the title and arms a one-shot
  `UnhiliteTimer` (delay 0.1s, constant @0x298bb0; re-armed via
  `SetEventLoopTimer` if already pending). The timer callback
  `UnhiliteTimer` (@0x1a7906) tail-calls `HiliteMenuTitleOnDisplay(0, 0,
  display, 0)` — it clears the highlight. Explicitly un-hiliting
  (title NULL or flag 0) cancels the pending timer (@0x58d0d-0x58d25).
- [VERIFIED] The menu BAR slides, but only for auto-show/hide and
  full-screen. `MenuBarInstance::Show/Hide/Animate(MenuBarAnimationStyle)`
  (@0x103d8/@0x8a26c/@0x9795e) with `BarAnimationTimer` (@0x97b82) and
  `SetShowHideTimer`; callers are only `UpdateAutoShowVisibility`,
  `HandleAutoShowHide`, `SetMenuBarObscured`, `UpdateAggregateUIMode` —
  never title clicks or dropdowns.
- [VERIFIED] A submenu opens after 8 ticks (133 ms) of rest. It is a deadline
  and not a timer. `SetupMenuTracking`
  @0x62d19 stores the word 0x3C08 at +0x40 of the tracking data: byte +0x40 = 8,
  byte +0x41 = 60. Deadlines are `TickCount()` plus each (@0x62d26-0x62d3b);
  past the first, `OpenSubmenu` runs, and the second (1 s) limits
  `CheckDragging` @0x1ac3d3, which keeps it open while the pointer moves
  towards it. So `submenu_delay_ms = 133` in the themes is right.

In the port the shell opens menus at once and closes them by the theme's
`[animation.menu_close]` (160 ms fade, 50 ms blink of a chosen item). Wayfire's
`animate` plugin would add a fade of 400 ms to overlay windows of its own, so
`make_wayfire_config.py` writes `fade_enabled_for = none`.

## Shared controls

- **Splitters** [VERIFIED — `-[NSSplitView dividerThickness]` 0x112c17]: style 1 is 9 pt, style 2 is 1, style 3 is 10. Style 3 is CoreUI's mail variant: lines `#B1B1B1` around rows `FA F8 F5 F2 F0 ED EA E8`, with a small dimple in the middle (ArtFile 1987 and 1984). Do not stretch the 12×10 picture as a whole, since its side edges would become bands. Style 2 is one line, `#CCCCCC`. In the port `MacSplitterHandle`; `QStyle` does not go below 5 px by itself. Pressed, dark and 2x are not checked.
- **`NSPathCell`** shrinks the middle parts, the largest first, and keeps the last at its full width. It neither hides parts nor shows arrows.
- **Hide Others**: Wayland does not know hidden programs, so the port minimizes. Remember which windows this program hid, so that Show All leaves the user's own minimized ones. Known race: a request that comes before the compositor has confirmed the last one can lose track.
