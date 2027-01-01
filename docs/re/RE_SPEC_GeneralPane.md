# RE_SPEC_GeneralPane — System Preferences › General (OS X 10.9.5)

**Target:** `/System/Library/PreferencePanes/Appearance.prefPane` (`com.apple.preference.general`, version 7.0, from `Essentials.pkg`), x86_64 slice, `English.lproj/LookPref.nib`, `highlightColors.plist`.
**Reference picture:** `10-9-Mavericks-System-Preferences-General.png` (double density; the page begins at pixel 114, 180).
**Port:** `src/apps/settings/general-pane.cpp`, theme table `[settings.general]`.

## 1. Status and gaps

Level 1 (see [PARITY.md](PARITY.md)). **Appearance, Highlight color and Sidebar icon size work** (§7, §8). The page has the original's layout and defaults.

| Open | Where to start |
|---|---|
| These change and keep nothing: where a click in the scroll bar jumps, ask to keep changes, close windows, recent items, font smoothing; Help | `src/apps/settings/general-pane.cpp`; keys and values in §6 |
| The bar and the Dock restart when Appearance or Highlight color changes | `GeneralPane::applyLook`, `src/session/bin/darwinism-reconfigure`, `src/session/configure-desktop` |
| Other Qt and GTK programs show a new color only after a restart | `src/session/make_app_theme.py` |
| Side bars of other Qt programs follow Highlight color; Kvantum has one look for a selected row | the same; needs a Qt style of our own |
| "Other…" opens Qt's color dialog | `general-pane.cpp` |
| iTunes takes no colors from an album's artwork | `src/apps/darwin-apps/itunes/src/Views.cpp`, `AlbumPanel` |
| Pop-up buttons of other Qt programs have square left corners | `make_theme.join_popup_buttons`, `[controls.popup_button]` |
| Not seen in a running session: Graphite in the Dock's menus, App Store's Update buttons | There is no reference for Graphite |

Decided by the user:
- **Highlight color does not color menus, checkboxes, buttons, side bars or the Dock.** In 10.9 those follow Appearance, which is only Blue or Graphite. Colored menus are macOS 10.14's accent color.
- The Theme pane stays beside General until General can replace it. It stands at the end of the third group, so the first one matches Mavericks' Personal row.

Files: the pane is `src/apps/settings/general-pane.{cpp,hpp}` and `choices.cpp`; laying the choices over a theme `src/session/themes.py` (`find_theme`, `highlight_changes`, `selection_for`); other programs `make_app_theme.py`, `src/apps/finder/src/Theme.cpp`, `AquaTheme.cpp` (`shellLook`); the import `make_theme.py` (`GRAPHITE_THEME_TEXT`, `make_graphite_appearance`, `CONTROL_PICTURES`). Tests: `test_about_theme.py`, `test_session_config.py`.

Pitfalls:
- A key renamed in `make_theme.py` can break `make_dark_theme.py`; only a whole import shows all cases. How to run one without touching your themes: `.claude/rules/theme-and-assets.md`.
- A changed value needs both the template and a revision in `updates.toml`; the tests compare them.
- `configure-desktop look` and `darwinism-reconfigure --look` change the running session.
- After importing a theme again, restart the Finder: its pictures are cached by path.
- Disassemblies and scripts of this work are in `../re-workspace/general-pane-tools/`.

## 2. Bundle [VERIFIED — Info.plist, strings]
| Key | Value |
|---|---|
| `NSPrincipalClass` / nib | `LookPref` / `LookPref.nib` |
| `CFBundleIconFile` | `General.icns` |
| `NSPrefPaneIconLabel` | `General` |
| `NSPrefPaneSearchParameters` | `Appearance` (7 titles: highlight color, recent items, look, scroll bars, font smoothing, sidebar icons, restore windows) |

## 3. Layout [VERIFIED — nib frames, checked against the picture]
Page 668×442. Frames below have their origin in the upper left corner (nib: `442 - y - height`). Text baselines are the frame's top + 14 for 13 pt and + 11 for 11 pt, 14 from line to line.

| Control | Frame | Text |
|---|---|---|
| Label | right edge 246, top 25 | `Appearance:` |
| `aquaColorPopUp` | 249,22 141×26 | Blue (tag 1), Graphite (tag 6) |
| Note, 11 pt | 392,28 | `For Buttons, Menus, and Windows` |
| Label | top 57 | `Highlight color:` |
| `highlightColorPopUp` | 249,54 141×26 | section 4 |
| Label | top 89 | `Sidebar icon size:` |
| `sidebarIconSizePopupButton` | 249,86 141×26 | Small, Medium, Large (tags 1–3) |
| `Divider.tiff` | 37,124 594×2 | |
| Label | top 138 | `Show scroll bars:` |
| `showScrollBarsMatrix` | 249,138 rows of 18 + 2 | Automatically based on mouse or trackpad, When scrolling, Always (tags 0–2) |
| Label | top 201 | `Click in the scroll bar to:` |
| `clickScrollbarMatrix` | 249,201 rows of 18 + 2 | Jump to the next page, Jump to the spot that’s clicked |
| `Divider.tiff` | 37,253 594×2 | |
| `talAskToKeepChangesButton` | 249,267 | Ask to keep changes when closing documents |
| `talRestoreWindowsButton` | 249,291 | Close windows when quitting an application |
| Note, 11 pt | 268,313 345×28 | When selected, open documents and windows will not be restored when you re-open an application. |
| `recentItemsBox` | 5,353 658×39 | `Recent items:` top 359; pop-up 249,356 93×26; `Documents, Apps, and Servers` 345,359 |
| `Divider.tiff` | 37,394 594×2 | |
| `fontSmoothingEnabledButton` | 249,406 | Use LCD font smoothing when available |
| `appearanceHelpButton` | 625,400 25×25 | help anchor `mchlp1225` |

- `Divider.tiff` is 626×2 and is scaled down to its view.
- Words of radio buttons and checkboxes begin 20 points right of the frame [VERIFIED — picture].
- `initialFirstResponder` is `aquaColorPopUp`.
- The box of recent items is hidden, and the page 39 points shorter, under Simple Finder (`_runningSimpleFinder`) [INFERRED — the branch's condition was not traced]. Not ported.

## 4. Menus [VERIFIED — disassembly]
- `-populatePopUp:withNamedColors:` adds `highlightColors.plist` in its order: Graphite, Silver, Blue, Gold, Red, Orange, Green, Purple, Other…, without a separator. The last one takes the user's own color, 0.5 grey at first.
- `-addNamedColor:toPopUp:` (`0x1e06`): a 24×12 image, `-drawSwatchInRect:`, then `NSFrameRect` in calibrated black at 0.4. `NSFrameRect` copies, so the line replaces the color: `#929292` over the bezel in the picture, not a darker blue.
- The plist's numbers are calibrated (Generic) RGB. The theme holds them converted to sRGB: Blue `0.7098 0.8353 1.0` is `#c1deff`; the picture shows `#c2defe`.
- Appearance's swatches are `aqua_blue.tiff` and `graphite.tiff`, 24×12.
- Recent items: `None` from the nib, then 5, 10, 15, 20, 30, 50 (`__const` `0x3b60`), written by `NSNumberFormatter`; the number is the tag.
- The menu's row height and tick are the theme's `[menu]`; the original's open menu is on no picture we have [UNKNOWN].

## 5. Artwork
- Pop-up buttons are two ArtFile pictures: `popup-labelend-regular-rightsidebutton` for the round left end and `popup-clear-regular-rightsidebutton` for the rest [VERIFIED — no pixel of the bezel differs visibly from the picture]. `make_theme.join_popup_buttons` joins them. `[controls.popup_button]` still has the second one alone, so other programs' pop-up buttons have square left corners.
- Help button: `roundbutton-help-regular`, 21×22, at 627,401.5.

## 6. Preferences and notifications [VERIFIED — `AppearanceShared` strings and selectors]
| Control | Key | Notification |
|---|---|---|
| Appearance | `AppleAquaColorVariant` (1, 6) | `AppleAquaColorVariantChanged` |
| Highlight color | `AppleHighlightColor` (`"r g b"`; without it `0.709800 0.835300 1.000000`) | `AppleColorPreferencesChangedNotification` |
| Sidebar icon size | `NSTableViewDefaultSizeMode` (1–3) | `AppleSideBarDefaultIconSizeChanged` |
| Show scroll bars | `AppleShowScrollBars` (`Automatic`, `WhenScrolling`, `Always`) | `AppleShowScrollBarsSettingChanged` |
| Click in the scroll bar | `AppleScrollerPagingBehavior` (bool) | `AppleNoRedisplayAppearancePreferenceChanged` |
| Ask to keep changes | `NSCloseAlwaysConfirmsChanges` | `AppleNoRedisplayAppearancePreferenceChanged` |
| Close windows | `NSQuitAlwaysKeepsWindows`, the opposite of the checkbox [INFERRED — from its title] | `AppleNoRedisplayAppearancePreferenceChanged` |
| Recent items | `LSSharedFileList` item counts, the same for all three lists | — |
| Font smoothing | `AppleFontSmoothing`; the checkbox has a mixed state for values other than 0 and -1 | `AppleAquaAntiAliasingChanged` |

The defaults the port shows (Blue, Blue, Medium, Automatically, next page, off, on, 10, on) are the picture's. That a new account has all of them is [INFERRED].

## 7. Appearance and Highlight color

### What the pane does [VERIFIED — `AppearanceShared`, disassembly]
- `setAquaInterface:` (0x2881) makes any tag but 1 and 6 a 1, writes only `AppleAquaColorVariant` and posts the notification. It doesn't touch the highlight colour.
- `setHighlightColor:` (0x2aa6) writes `AppleHighlightColor`. "Other…" opens `NSColorPanel` (not continuous, action `applyColorClicked:`); its colour is kept in `AppleOtherHighlightColor`.
- [VERIFIED] "Other…" (0x299f): `NSColorPanel` gets every picker (`setPickerMask:0xffff`) and `otherHighlightColor`, which becomes the highlight colour at once; then `setContinuous:NO`, the action and `makeKeyAndOrderFront:`. There is no OK, each picked colour counts. Loading the pane stores 0.5 grey if no colour was kept (0x1876–0x18ab), so there always is one. Here a pick counts 250 ms after the last change, as `QColorDialog` doesn't tell when the button is released.

- The two are independent. Every highlight colour can be chosen with Graphite: the pane's code has no `setEnabled:` at all, and its one `setHidden:` (0x1603) belongs to the "simple" layout of the page. In the nib both pop-up buttons are enabled.

### Highlight color [VERIFIED — AppKit]
- Selected text is `AppleHighlightColor` as it is, with black letters.
- Selected rows are `+[NSDynamicSystemColor alternateSelectedControlColor]` (0x9c526), which follows the **highlight**, not the appearance. Two tables (0xa40900, 0xa40920) pair them:

| | Text | Rows |
|---|---|---|
| Graphite | `#c7d0db` | `#738499` |
| Silver | `#c6c6c6` | `#7f7f7f` |
| Blue | `#b5d5ff` | `#3875d7` |
| Gold | `#fbed73` | `#ffc11f` |
| Red | `#ffb18c` | `#f34648` |
| Orange | `#ffd281` | `#ff8a22` |
| Green | `#c3f991` | `#66c547` |
| Purple | `#e9b8ff` | `#8c4eb8` |

- Any other colour: in HSB, saturation + 0.2 if it has any (at most 1), brightness - 0.2 (at least 0). `themes.selection_for`.

- Selected rows of an ordinary list are flat, without lines (`-[NSTableRowView drawSelectionInRect:]`, `primarySelectionColor`). In a window that isn't the key one, rows and selected text are `_defaultSecondaryColor`, white 0.8314 (`#d4d4d4`).

### What follows which setting [VERIFIED — every reader of the two preferences in AppKit, HIToolbox and CoreUI]
| | Highlight color | Appearance |
|---|---|---|
| Read by | AppKit `+[NSDynamicSystemColor initialize]`, HIToolbox `GetHiliteColor`, CoreUI `_CUIGetSystemHighlightColor` | AppKit `_NSDefaultControlTint`, HIToolbox `TTheme::SetVariantFromPrefs`, CoreUI `_CUIGetTheme` |
| Selected text | yes | |
| Selected rows, drop marks on rows, path and icon view cells | yes, through `alternateSelectedControlColor` | |
| Source lists' selected row | | yes, `NSSourceListBackgroundColor`'s gradients |
| Check boxes, radio buttons, push buttons, tabs, steppers, scrollers, progress bars | | yes, `_realControlTint` and `_CUIGetTheme` |
| The item under the pointer in a menu, the menu bar's open title | | yes, `selectedMenuItemColor` and `DrawMenuTitle` |
| Focus ring | | yes, `BeginFocus`: colour 62 for Graphite, 61 for Blue |
| Every second row, window buttons | | yes |

- CoreUI has the highlight as colour `0xcd` of `__CUIColorGet`. One thing asks for it: `DrawStyledRects`, the plates behind the names of labelled (tagged) files, whose table (`kPairs`, 0xcb910) has the seven labels and `0xcd` as an eighth. It is the plain colour (`#b5d5ff` for Blue), not the rows'. **No control and no menu changes with Highlight color**.

### Finder, Dock and menu bar
- The programs of the Finder, the Dock and SystemUIServer are encrypted on disk; since December 2026 their code is read in IDA.
- Dock [VERIFIED, imports]: no `NSColor`, no `HITheme` and no theme brush. Its menus are HIToolbox's (`CreateNewMenu`, `_HandlePopUpMenuSelection7`), so they follow Appearance; of CoreUI's widgets it names only `kCUIWidgetDockBadge`. It imports nothing for a menu definition of its own. HIToolbox draws items in `_HIThemeDrawMenuItemInternalWithRenderer` (`kCUIWidgetMenuItem`), which has no call of `GetHiliteColor`; CoreUI's `DrawGradient` then asks `_CUIGetTheme`. [VERIFIED, code] Nothing in it names Highlight color; `AppleAquaColorVariant` is read in one function.
- Menu bar [VERIFIED]: titles and menus are HIToolbox's and AppKit's, by Appearance. The menu extras' programs, which aren't encrypted, name neither preference; User and Bluetooth ask for `selectedMenuItemTextColor`. SystemUIServer itself [VERIFIED, code]: only `selectedMenuItemTextColor`, neither preference.
- Finder [VERIFIED, imports]: `NSOutlineView`, `NSTableRowView` and ImageKit's `IKImageBrowserView`, whose selection is `alternateSelectedControlColor`, so the rows' shade of Highlight color. The reference picture of Cover Flow has rows of `#3875d7`. [VERIFIED, code] The Finder uses `alternateSelectedControlColor` for list, column and tag rows (0x100114f6b, 0x10011dc5f, 0x1002e47c3) and for the outline of a row whose context menu is open (0x1002f45ad, 0x1002febda). The plate behind a selected icon's name on the desktop has that shade too, and `#d0d0d0` when the window isn't active (0x1000bc216, from `TDesktopTitleBubbleView` 0x100049921).

### Appearance [VERIFIED unless noted]
- `_CUIGetTheme()` is 1 only if `AppleAquaColorVariant` is 6.
- ArtFile has a twin for every coloured picture: the same tags with `graphite` for `blue` or `colorsryg`. The menu bar's highlight is SArtFile 49 (Blue) and 50 (Graphite), the menus' 107 and 108.
- CoreUI's gradients (`kPairs`, 0xcbbb0):

| | Blue | Graphite |
|---|---|---|
| Menu item | `#6389f8` to `#2160f6`, lines `#587fee`, `#0d52eb` | `#7e868e` to `#68717c`, lines `#727b83`, `#54616c` |
| Source list | `#6ab1e5` to `#3586d2`, line `#5ca4df` | `#8193a6` to `#405770`, line `#68788c` (Generic RGB) |
| Source list, window not key | `#bdc7dd` to `#9ba9c5`, line `#bbc5d7` | `#abb8c5` to `#7d8d9f`, line `#95a3b0` (Generic RGB) |

- CoreUI's colours up to `0xe7` are Generic RGB, those above are sRGB (`__CUIColorGetComponents`, 0x50bd4). Generic RGB ones have to be converted.
- Source list, whole: the blue row has five parts, line `#5ca4df`, a lighter row `#71b9ea`, the gradient `#6ab1e5` to `#3586d2`, and a last row `#327ac2`. When another list is in use: `#bbc5d7`, `#c3cce0`, `#bdc7dd` to `#9ba9c5`, `#93a0ba`. Graphite has only the line and the gradient. In a window that isn't the key one CoreUI doesn't ask for the theme (0x3c991), so Graphite has the blue-grey ones there too.
- Focus ring: CoreUI's colour 61 (Generic `#4b89d0`, sRGB `#599bd7`) and 62 (`#5e6b79`, `#707e8b`). Outwards it fades by 16 % of its strength per half point. AppKit's `_blueKeyboardFocusColor` `#7eadd9` and `_graphiteKeyboardFocusColor` `#9babbd` are not what is seen around a field.
- Every second row: AppKit `#f3f6fa` and `#f6f7f9` (0xa407a0, 0xa407c0, sRGB). HIToolbox has `#ecf3fe` and `#f0f0f0` for Carbon lists.
- No Graphite pictures were found for the Dock or Mission Control.

### Spotlight's menu [VERIFIED — `Search.bundle`, AppKit, CoreUI, disassembly]
- It follows **Appearance**: `Search` takes up `NSControlTintDidChangeNotification` (0x359ef) and draws with AppKit's `NSDrawSearchAreaBar` (0x16a84) and `NSDrawSearchAreaMenuItemBackground` (0x173df). Nothing in it reads the highlight colour.
- The bar is CoreUI's `kCUIWidgetBanner` of the type Search. `DrawBanner` (0x3c334) asks `_CUIGetTheme` and takes SArtFile 110 (Blue) or 111 (Graphite), 31 points high:

| | Bar | Last row |
|---|---|---|
| Blue | `#6485f5` to `#275bf2` | `#174ce8` |
| Graphite | `#7e868d` to `#68727d` | `#3f4e5c` |

- A marked row is `kCUIWidgetMenuItem`, pressed: the menus' gradient, as in the table above.
- The field is an `NSTokenField` with the round bezel (`setBezelStyle: 1`, 0xc1de; its cell class doesn't draw), CoreUI's `textfieldround-active-regular` (ArtFile 2446). Its edge is black at 0.349 above and 0.278 below (2x), over the bar:

| | Upper edge | Shade inside | Lower edge |
|---|---|---|---|
| Blue, computed | `#3d539f` | `#e0e0e0`, `#e7e7e7`, `#f1f1f1`, `#f8f8f8`, `#fdfdfd` | `#2145af`, `#2752d0` |
| Blue, in the reference picture | `#3d539f` | the same | `#2145ae`, `#2652cf` |
| Graphite, computed | `#50565a` | the same | `#4c545c`, `#5b646c` |

- The magnifier's plate in the menu bar is the menu bar's own highlight, SArtFile 49 or 50.

### Check against the reference pictures
- The pictures carry their display's profile. Converted to sRGB they show the values above to within 1: Spotlight's bar, the menu bar's highlight, source lists (Finder, Network, Console), rows `#3875d7`, selected text `#b5d5ff`, stripes `#f3f6fa`, focus rings. Read without converting, blues come out wrong by up to 14.
- All of them are Blue. No picture of Graphite was at hand, so Graphite rests on the code and the artwork alone.

### The port
- `make_theme.make_graphite_appearance` writes `appearances/graphite/`; `themes.find_theme` lays it and the highlight colour over the theme. The dark theme takes over only what it shares with the light one.
- [INFERRED] The strengths of the lock field's ring in Graphite. The accents of windows OS X doesn't have. The shade of the plate behind a picked desktop icon's name.
- **Not as the original:** Kvantum has one look for a selected row, and it is an ordinary list's. Source lists in other Qt programs follow the highlight colour too; in OS X they follow the appearance. The Finder and the darwin-apps keep them apart.

### Programs with colours of their own

| Program | What | Follows |
|---|---|---|
| Preview | selected thumbnail | [VERIFIED] Highlight color: Preview sets no `IKImageBrowserSelectionColorKey`, and ImageKit's own is `alternateSelectedControlColor` (0x1107d0) |
| Calendar | today | [VERIFIED] neither: `todayDarkColor`, red. Only the hidden `CalUIUseSystemHighlightColorForToday` changes that (0x10000588f) |
| Calendar | drop mark | [VERIFIED] neither: `CalUIDropIndicatorOverlayView` strokes its bounds in `blackColor`, 3 points wide (0x1001d758a), over the whole view (0x1000c42bf). Calendar asks for no selection colour. [INFERRED] Here the frame goes round the day |
| iTunes | the frame colour `#3875d7` (colour 0x26, drawn at 0x1007c3496 and 0x1007c8d8a) | [VERIFIED] neither. [INFERRED] It is the selected album's |
| iTunes | row stripe, source list, focus ring | [VERIFIED] Appearance: `AppleAquaColorVariant` 6 swaps colour 0x0e for 0x11 (`#f1f4f7`, `#f6f7f9`), 0x31, 0x33, 0x37, 0x39 for the next one (0x100034c14); colour 0x24 is theme brush 0x13, the focus ring's |
| iTunes | selected rows | [VERIFIED] Appearance: pictures 300 and 301, `#5da1da`, `#7cb9e6`, `#6cafe1` to `#418ad1`, `#367dc9`; Graphite `#8091a3`, `#9eadbc`, `#90a1b1` to `#566f86`, `#4a6077`. iTunes has no reader of the highlight colour: of the theme brushes it takes only 0x0e (drag) and 0x13 (focus). [INFERRED] That the list of songs uses 301 |
| iTunes | selected track of an opened album | [VERIFIED] neither: `ITSelectionIndicationPainter` (0x10089d83e, 0x10069f83c) takes the colour found in the artwork, in a list that isn't in use black or white (by the ground) at 0.15; without artwork colours white 0.333, `#555555` (0x10128ce00), which is what we draw, as we take no colours from artwork |
| iTunes | Clear in Up Next | [VERIFIED] neither: `PlayQueueHeaderView` (0x100b73676) makes the button `clrq` with string 249102371 ("Clear") and picture 8316, which is empty, a faint outlined box, and a dark box when pressed. Buttons' words are black by default (colours 0x45, 0x47, 0x48, 0x100074c82). [INFERRED] That Clear keeps the default |
| iTunes | pictures | [VERIFIED] 817 entries; the field at +0x24 is the Graphite one, taken when `AppleAquaColorVariant` is 6 (0x10096dab6). Only 300 (12300) and 301 (12301) have it, so shuffle, repeat and the note stay blue |
| App Store | everything | [VERIFIED] neither: StoreUI has no reader of the tint, and of the highlight only `alternateSelectedControlColor` at 0x1f4de. `FRUpdateButtonCell` draws the Updates page's buttons from pictures: seen as flat `#858784` with the edge `#646666`, pressed `#696a70` to `#a3a5af` (`install-button-active.png`) |
| Finder | selected files | Highlight color, see "Finder, Dock and menu bar" above; [VERIFIED, code] |

## 8. Sidebar icon size in the port

- General keeps the pop-up's original tags 1–3 as `[appearance].sidebar_icon_size` in the user's choices. Finder watches that file and re-lays out open sidebars when it changes; this does not require a new joined theme or a shell restart.
- [VERIFIED — AppKit disassembly and native artwork, `RE_SPEC_FinderSidebar.md`] Small/Medium/Large use 16/18/32 px icons in 20/24/34 px rows, with 11/13/13 px labels. The port reads the same tags and updates open Finders live. Theme revision 41 supplies the native size-specific `sbpp`/template artwork and NSNavEjectButton; older imports retain a clean legacy fallback. Eject remains a centred regular 18 pt button in all modes; that per-mode behavior is [INFERRED] for Small/Large because only Medium has a reference screenshot.
- Finder's context menus read `[menu].highlight` and `highlight_text_color` from the joined theme. Sea Lion's Blue and Graphite appearances therefore use their own `menu-highlight` artwork, rather than a hardcoded blue gradient. Highlight color still does not affect menus.
