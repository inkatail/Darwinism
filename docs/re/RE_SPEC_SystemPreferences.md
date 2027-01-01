# RE_SPEC_SystemPreferences — OS X 10.9.5 System Preferences App Shell

**Scope:** Application shell only — overview, toolbar, navigation, animations, search, assets/icons, window chrome, menu bar, lifecycle. **Pane interiors are explicitly out of scope** (separate pass).

> **Corrected 2026-12-27.** A second pass over the disassembly and the raw screenshot pixels overturned four claims of the first one: the stripes (5.4, 5.5), the resize time (7.2), what Customize... does (2.4) and the Command key (P1 item 7). The text below is the corrected one; section 10 says what is implemented.

**Target binary:** `/Applications/System Preferences.app` (CFBundleVersion 13.0, build 13C10) + `/System/Library/Frameworks/PreferencePanes.framework` (PrefPanesFramework-197)

**Extraction path:** `/mnt/ziom2/re-workspace/mavericks/sysprefs/`
**Ghidra project:** `/mnt/ziom2/re-workspace/mavericks/sysprefs/ghidra/SysPrefsProject`

---

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). This spec is the window; panes have their own.

- Not built: opening a search result at its place inside a pane (6.6).
- Panes have the original's names (`NSPrefPaneIconLabel` of each `.prefPane`: Dock, Mission Control, Desktop & Screen Saver, App Store) [VERIFIED]. The Dock's also holds the menu bar's settings. Bluetooth is always listed. App Icons & Names, App Style, Default Apps, Extensions, Login Items, Theme and Windows are the port's own; Dictation & Speech, iCloud, Ink, Internet Accounts, Parental Controls, Startup Disk and Time Machine are missing.
- [UNKNOWN] The exact style mask, some constants of the overview's grid, the tool bar's height from the code (§11).

What was found and done is in §10.

## 1. Application Identity & Lifecycle [VERIFIED]

### 1.1 Info.plist
| Key | Value |
|-----|-------|
| `CFBundleIdentifier` | `com.apple.systempreferences` |
| `CFBundleExecutable` | `System Preferences` |
| `NSPrincipalClass` | `PreferencesApp` |
| `NSMainNibFile` | `MainMenu` |
| `CFBundleShortVersionString` | `13.0` |
| `CFBundleVersion` | `13.0` |
| `LSMinimumSystemVersion` | `10.9.0` |
| `NSSupportsSuddenTermination` | `True` |
| `NSDockTilePlugIn` | `SystemPreferencesDockTile.docktileplugin` |
| `NSDockTilePlugInMenuOnly` | `True` |
| `QuartzGLEnable` | `True` |
| `LSEnvironment` | `OBJC_DISABLE_GC=YES` |
| `NSAppleScriptEnabled` | `True` |

### 1.2 Termination behavior [VERIFIED — disassembled]
`-[ApplicationDelegate applicationShouldTerminateAfterLastWindowClosed:]` @ IMP `0x10000b7c1`:
```
mov $0x1,%eax    ; return YES (1)
ret
```
**System Preferences quits when the last window closes** — it is NOT a document-based app that survives in the Dock. Darwinism: `main.cpp` sets `quitOnLastWindowClosed` explicitly; tested in `tests/test_settings_frame.cpp`.

**Gap target:** `src/apps/settings/main.cpp` — need `QApplication::setQuitOnLastWindowClosed(true)` (Qt default is already true, but verify the window close actually triggers app quit, matching the `ERR_CANT_QUIT_BKG_PREF` = "System Preferences is busy and can't be closed." string for the case where a background task is running).

### 1.3 Window title format [VERIFIED — screenshot + Localizable.strings]
- Overview: `"System Preferences"` [VERIFIED — screenshot]
- Pane selected: **just the pane name** (e.g., `"Dock"`) [VERIFIED — screenshot 10-9-Mavericks-System-Preferences-Dock.png]
- The Localizable.strings key `System Preferences - %@` exists but is NOT used for the window title — likely used for the Window menu item or Dock tile menu [INFERRED]
- 32-bit pane: `"%@ (32-bit)"` (key `WINDOW_TITLE_32BIT`)

**Darwinism status:** `settings-window.cpp` `showPlace()` already does `setWindowTitle(is_overview ? program_name : pane_titles.value(name))` — this is **CORRECT** [VERIFIED].

---

## 2. Menu Bar (MainMenu.nib) [VERIFIED — parsed from NSKeyedArchive]

### 2.1 Menu bar structure
```
System Preferences  Edit  View  Window  Help
```

### 2.2 System Preferences (application) menu
| Item | Key Equivalent | Notes |
|------|---------------|-------|
| About System Preferences | — | `orderFrontStandardAboutPanel:` |
| — (separator) | | |
| Services | — | submenu |
| — (separator) | | |
| Hide System Preferences | Cmd+H | |
| Hide Others | Cmd+Option+H | |
| Show All | — | |
| — (separator) | | |
| Quit System Preferences | Cmd+Q | `terminate:` |

### 2.3 Edit menu
| Item | Key Equivalent |
|------|---------------|
| Undo | Cmd+Z |
| Redo | Cmd+Shift+Z |
| — (separator) | |
| Cut | Cmd+X |
| Copy | Cmd+C |
| Paste | Cmd+V |
| Clear | — |
| Select All | Cmd+A |

### 2.4 View menu [VERIFIED — exact items, tags, key equivalents]
All items use `NSKeyEquivModMask = 1048576` (0x100000 = `NSCommandKeyMask`).

| Item | Key | Tag | Action |
|------|-----|-----|--------|
| Back | Cmd+[ | 100 | history back |
| Forward | Cmd+] | 101 | history forward |
| Show All Preferences | Cmd+L | 1 | show overview |
| Customize... | — | 104 | choose which panes the overview shows (not the toolbar) |
| — (separator) | | | |
| Organize by Categories | — | 2 | grouped overview |
| Organize Alphabetically | — | 3 | alphabetical overview |
| Search | Cmd+F | | focus search field |
| — (separator) | | | |

**Customize... [VERIFIED — disassembled]:**
- `validateMenuItem:` (`0x10000a56c`) checks tag 104 while the mode is on, tag 3 while alphabetical, tag 2 while not.
- `organizeFavorites:` (`0x10000b916`) turns Show All into Done (`showDoneButton:`, `DONE_LABEL`), disables the search field and the history control, clears the search and rebuilds the overview.
- `addFavoriteButton:` (`0x10000bb95`) puts a check box (`setButtonType:` 3) on each icon, at the icon button's origin + (50, 28).
- `toggleFavoriteState:` (`0x10000f393`) adds or removes the pane in the `HiddenPreferencePanes` default.
- `[UNKNOWN]` whether an icon can still be opened in this mode; Darwinism opens it and ends the mode.

The two Organize actions (`0x10001408c`, `0x100014101`) do nothing while the mode is on, and clear the search otherwise [VERIFIED].

### 2.5 Window menu
| Item | Key Equivalent |
|------|---------------|
| Close | Cmd+W |
| Minimize | Cmd+M |

### 2.6 Help menu
| Item | Key Equivalent |
|------|---------------|
| System Preferences Help | Cmd+? |

---

## 3. Window Chrome [VERIFIED + cross-ref RE_SPEC_Mavericks_Chrome.md]

### 3.1 Window class hierarchy
- `NSPrefWindow` (subclass of `NSWindow`) — the main preferences window
- `PreferencesApp` (subclass of `NSApplication`) — principal class
- Window frame autosave name: `"Main Window Frame SystemPreferencesApp 8.0"` [VERIFIED from __cstring]

### 3.2 Style mask [INFERRED]
The main window is created programmatically (not from a NIB template). The NIB contains only two `NSWindowTemplate` objects for auxiliary panels:
- "Panel": styleMask=1 (`NSBorderlessWindowMask`)
- "Window": styleMask=271 (0x10F = `NSTitledWindowMask|NSClosableWindowMask|NSMiniaturizableWindowMask|NSResizableWindowMask|NSTexturedBackgroundWindowMask`)

The main preferences window uses a **unified title+toolbar** style (textured background with joined toolbar). Based on the chrome spec (RE_SPEC_Mavericks_Chrome.md §7), the unified toolbar path is `_drawUnifiedToolbar:` which draws the FULL unified frame (title bar + tool bar together) with no separator row.

**Style mask [INFERRED]:** `NSTitledWindowMask | NSClosableWindowMask | NSMiniaturizableWindowMask | NSResizableWindowMask | NSTexturedBackgroundWindowMask | NSUnifiedTitleAndToolbarWindowMask` = 1 | 2 | 4 | 8 | 256 | 512 = **783 (0x30F)**

**Zoom button:** [VERIFIED — screenshot] The zoom button (rightmost traffic light) is **greyed out/disabled** on both the overview and pane views, because the window height is fixed to the content and cannot be zoomed.

**Fullscreen button:** [VERIFIED — screenshot + binary analysis]
- No `collectionBehavior`, `setCollectionBehavior:`, or `toggleFullScreen:` selectors exist in the System Preferences binary
- Reference screenshot shows only 3 standard traffic lights (close/minimize/zoom), NO fullscreen button
- **System Preferences 10.9.5 does NOT support fullscreen mode**
- Darwinism fix: add `"darwinism-settings"` to `no_fullscreen_button_apps` in `sea-lion.toml`

**Gap target:** `src/apps/settings/settings-window.cpp` constructor — verify the window flags match: titled, closable, minimizable, resizable, textured/unified toolbar, **no fullscreen button**.

### 3.3 Title bar height [VERIFIED from RE_SPEC_Mavericks_Chrome.md §7]
- Regular windows: **22pt** (includes separator row)
- Utility windows: **16pt**
- The unified toolbar draws title bar + toolbar as one continuous surface

### 3.4 Toolbar height [VERIFIED — disassembled]
`-[NSPrefWindow heightOfToolbar]` @ IMP `0x100010fd3` returns a `double`.
The method reads toolbar view geometry and computes the height. Based on the Sea Lion theme config (`make_theme.py` line ~2431):
```
[settings.toolbar]
height = 33   # the bar under the title bar
```
This 33pt is the toolbar area **below** the 22pt title bar, its line included: 55pt in all, on the 2x screenshot and on one of a running 10.9.5 at 1x.

**Controls [VERIFIED — raw pixels of 10-9-Mavericks-System-Preferences-0.png, 2x], from the content's top (y = 180), window's left edge at x = 114:**

| What | Pixels | Points |
|---|---|---|
| Capsules and field, border to border | -62 to -19 | 2 under the bar's top (24 under the window's), 22 tall, and 1 of light under them |
| Pair | x 16 to 121 | 53 wide |
| Show All | x 138 to 297 | 80 wide, 8 after the pair |
| Search field | x 990 to 1319 | 165 wide, 8 from the edge |
| Focus ring | 3 px outside the field to 6 px inside | strongest on the rim |

- AppKit's pictures (`tbsegments-*`, `textfieldround-*`) are 23 tall, light included. The first pass squeezed them into 22, with the field 167 wide and the ring inside it.
- Arrows: SArtFile 134 (back) and 165 (its mirror), 9x9 points, not the App Store's 127 and 128. Engraved: a gradient, an inner shadow, a light edge below; at about half strength when disabled. The shading's numbers are fitted to the screenshots, mean error 2.8 of 255 against a grain of 1.0 [INFERRED].

---

## 4. Toolbar [VERIFIED]

### 4.1 Toolbar identifier & items [VERIFIED from __cstring]
- Toolbar ID: `com.apple.SystemPrefsToolbar`
- Item IDs: `com.apple.prefpane.backfront`, `com.apple.prefpane.search`
- `searchField` — `NSSearchField` (ivar `_searchField`)
- `showAllSegment` — `NSSegmentedControl` (ivar `mShowAllSegment`)
- `historySegment` — `NSSegmentedControl` (ivar `mToolbarHistoryControl`)

### 4.2 Toolbar layout (left to right) [VERIFIED]
```
[8pt margin] [Back/Forward segmented control: 53×22] [8pt gap] [Show All segment: 80×22] [spring] [Search field: 167×22] [8pt margin]
```

### 4.3 Back/Forward history control [VERIFIED]
- Class: `NSPrefHistoryManager` (implements `NSAnimationDelegate`)
- Single `NSSegmentedControl` with 2 segments (Back, Forward)
- Methods: `traverseHistory:`, `_traverseHistoryBack:`, `_finishPaneSwitch:`, `_cancelPaneSwitch:`, `_updateButtons`
- Ivars: `mHistoryControl`, `mBackMenuItem`, `mForwardMenuItem`, `mCurrentIndex`, `mOldCurrentIndex`, `mHistoryArray`, `mTraversingHistory`, `mWasGoingBack`
- Accessibility label: `"History controls"`
- Back/Forward menu items (View menu) are kept in sync: `mBackMenuItem`, `mForwardMenuItem`

### 4.4 Show All button [VERIFIED]
- `NSSegmentedControl` (single segment), ivar `mShowAllSegment`
- Label: `"Show All"` (Localizable.strings key `SHOWALL_LABEL`)
- Action: returns to overview
- Tag in View menu: `Show All Preferences` has tag=1

### 4.5 Search field [VERIFIED]
- Class: `NSPrefSearchField` (subclass of `NSSearchField`)
- Delegate: `NSPrefSearchManager` (implements `NSTextFieldDelegate`, `NSControlTextEditingDelegate`, `NSTableViewDelegate`, `NSTableViewDataSource`)
- Placeholder/label: `"Search"` (keys `SEARCH_LABEL`, `SEARCH_PALLETE_LABEL`)
- Width: 167pt, height: 22pt [VERIFIED from theme config matching binary constants]
- Send action on Enter: opens first matching pane (`firstWith:` equivalent)
- Escape clears the field

---

## 5. Overview Grid (Show All view) [VERIFIED + INFERRED]

### 5.1 Group structure [VERIFIED from NSPrefPaneGroups.xml]
| Group ID | Localized Name | Panes (bundle IDs) |
|----------|---------------|-------------------|
| `personal` | Personal | general, desktopscreeneffect, dock, expose, Localization, security, spotlight, notifications |
| `hardware` | Hardware | digihub.discs, displays, energysaver, keyboard, mouse, trackpad, printfax, sound, ink, hardware, fibrechannel |
| `net` | Internet & Wireless | icloud, internetaccounts, internet, network, Bluetooth, sharing |
| `system` | System | users, parentalcontrols, appstore, speech, datetime, startupdisk, backup, universalaccess, configurationprofiles, xsan |
| `addons` | Other | (catch-all, dynamic) |

Group names from `NSPrefPaneGroups.strings` [VERIFIED]:
- `personal` = "Personal"
- `hardware` = "Hardware"
- `net` = "Internet & Wireless"
- `system` = "System"
- `addons` = "Other"
- `digitalHub` = "Digital Hub"

### 5.2 Layout managers [VERIFIED from __cstring]
- `NSPPLayoutManager` with methods:
  - `createShowAllViewWithGroups:target:` — grouped/categories layout
  - `createShowAllViewInAlphabeticalOrder:target:` — alphabetical layout
  - `addPanesFromArray:atPoint:inView:hideList:` @ IMP `0x10000579b` — places pane icons in the view
- Target must respond to `openPrefPaneFromShowAllViewIcon:` @ IMP `0x100008058`

### 5.3 Layout constants [VERIFIED from disassembly of addPanesFromArray:]
Double constants referenced in the layout method:
| Address | Value | Likely meaning |
|---------|-------|---------------|
| `0x100021638` | -20.0 | margin offset |
| `0x100021610` | 27.0 | ? |
| `0x100021640` | 6.0 | padding/gap |
| `0x100021648` | 22.0 | row height component |
| `0x100021650` | 25.0 | divisor (columns calc?) |
| `0x100021658` | 1.64 | scaling factor |
| `0x100021580` | 5.0 | padding |

### 5.4 Visual layout [VERIFIED — raw pixels of 10-9-Mavericks-System-Preferences-0.png]
- 4 group rows, no text headers, up to 8 columns.
- The background **does alternate**. Read at x = 130, 1000 and 1430 (2x pixels), the same in each:

| Rows (2x) | Colour | What |
|---|---|---|
| 180-401 | `#ededed` | Personal |
| 402-403 / 404-405 | `#d4d4d4` / `#efefef` | line, lighter line |
| 406-625 | `#e5e5e5` | Hardware |
| 626-627 / 628-629 | `#cdcdcd` / `#f4f4f4` | line, lighter line |
| 630-849 | `#ededed` | Internet & Wireless |
| 850-851 / 852-853 | `#d4d4d4` / `#efefef` | line, lighter line |
| 854-1075 | `#e5e5e5` | System |

- Icon button origin in a row: (82 * column + 6, row top + 22) [VERIFIED — `addPanesFromArray:`, constants at `0x100021640` and `0x100021648`, and `imul $0x52`].
- Alphabetical (`0x1000109fb`): all panes sorted into one list and laid from the same origin; `addBackGroundFrame:` is called only from the grouped layout (`0x1000052f8`), so there are no stripes [VERIFIED]. It sets `kIconRowTotalHeight` to **100** (`0x100010a23`), where the grouped layout sets 112 (`0x100004f86`); the next row starts that much less 20 lower, so **80** points against 92, and the view ends 20 under the last row's 100 (`0x100010cac`) [VERIFIED]. Its scroll view draws no background (`0x1000028ed`), so what shows is the window's, `#ededed` in every pane's screenshot [VERIFIED].
- The stripes are drawn, not pictures (`drawRect:` @ `0x100007a90`): black at 3% on every second group, a line of black at 10%, and one of white at 40% under it [VERIFIED]. Over `#ededed` that gives the colours in the table.
- Groups are 112 points apart, with the two lines on their edge: 448 in all for four. The first pass had 113 and 450.
- A name of one line has its baseline half a point lower than Darwinism drew it, one of two lines half a point higher [VERIFIED — pixels].

### 5.5 Darwinism's overview
`[settings.overview]` in `make_theme.py` holds exactly the colours above. The first pass called this alternation too strong; it is the original's, so it stays, and `tests/test_about_theme.py` pins it.

---

## 6. Search & Spotlight [VERIFIED]

### 6.1 Search manager
- Class: `NSPrefSearchManager`
- Search as you type: `controlTextDidChange:` filters the overview
- Non-matching panes are **dimmed** (not hidden)
- Return key opens the first match
- Search results can also appear in a separate result table (`mSearchResultTable`, `mSearchResultScrollView`, `mSearchResultWindow`)

### 6.2 Spotlight dimming assets [VERIFIED]
| File | Size | Purpose |
|------|------|---------|
| `spotlight.png` | 110×110 RGBA | Highlight glow around matching pane icon |
| `spotlight@2x.png` | 220×220 RGBA | Retina variant |
| `spotlightdim.png` | 110×110 RGBA | Dimmed overlay for non-matching panes |
| `spotlightdim@2x.png` | 220×220 RGBA | Retina variant |

### 6.3 Spotlight view [VERIFIED from method names]
- Class: `SpotlightView` (subclass of `NSFlippedView`)
- Methods: `addSpotlightWithCenter:`, `removeSpotlights`, `selectSpotlightPref:`, `selectSpotlightWithCenter:`, `animateSpotlight`, `animateSpotlightPref`, `spotlightPrefs:animate:`, `fadeInWithAnimation:`, `fadeOutWithAnimation:`, `addBackGroundFrame:`
- Ivars: `mSpotlightView`, `mHighlight`, `mBackgroundRects`, `mBackgroundRectCounter`
- The spotlight is an animated highlight that moves between pane icons

### 6.4 Search behavior [VERIFIED from method names]
- `spotlightPrefs:animate:` @ IMP `0x10000a164` — the main search filtering entry point
- `switchAndShowSearch` — switches to overview and focuses search
- `searchMenuAction:` — View > Search menu item handler
- `isSearchFieldVisible` — tracks search field visibility
- `HideSearchForNotification` — notification to hide search
- `_delayedShowSearchWindow:` — delayed search results window

### 6.5 How the spotlight is drawn [VERIFIED — disassembled, `-[SpotlightView drawRect:]` @ `0x10000db42`]
1. A mask the size of the view is filled with black.
2. For each pane found, `spotlightdim` is drawn centred on the light with `NSCompositeSourceIn`, so the mask's alpha is multiplied by the picture's: 89/255 in the middle, 1 at the edge. `spotlight` is drawn the same way for the selected one, and is 0 in the middle.
3. The mask is drawn over the view with `NSCompositeSourceOver` at fraction **0.25** (`0x100021670`).

- A light's middle: the icon button's x + width/2, y + **34** (`0x1000215c0`), so 22 + 34 = 56 under the row's top.
- Fade in and out: **0.2 s** (`0x100021708`), `(sin(pi * (t - 1/2)) + 1) / 2`, that is ease-in-out sine. `spotlightPrefs:animate:` removes the lights before fading out, so the shade fades evenly.
- Selected as you type: the first result if its title equals the text (case-insensitive), or if it is the only one (`0x10000ce5b`-`0x10000cf05`).
- Choosing a result blinks its light first (`animateSpotlight` @ `0x10000eb51`): a timer of 0.1 s (`0x100021568`) that fires at once, turning the light off, on, off and on (`mClickAnimCounter` up to 4); only then does the pane open. An icon clicked in the overview doesn't blink.

### 6.6 The list of results [VERIFIED — disassembled, `_controlTextDidChange:` @ `0x10000c130`]
- A borderless window with a shadow, alpha **0.9** (`0x100021748`), under the field's lower left corner, a child of the main window; the keyboard stays in the field.
- As wide as the field, or the widest title + 30; as tall as its rows, at most the screen's height - 100. One column, rows of **20**, no grid or header, scroller hidden until needed.
- Text 6 from the left and 1 from the top (`NSSearchResultTableCell` @ `0x10000d4f3`).
- Order (`0x10000cfbc`): titles that start with the text, shorter first; then those that contain it; then the rest.
- Up and Down move the selection from the field; Return opens the selected row and does nothing without one (`0x1000176c8`). Moving the selection moves the bright light.
- Opening a pane hides the list and leaves the text; Show All, Customize and Organize clear it. Coming back to a field with text shows the list again after 0.2 s (`0x100007412`).
- [INFERRED] the font's size (12, a cell's default) and the selection's `#3875d7`.
- Darwinism's results open the pane; the original can also go to a place inside it (`NSPrefPaneAnchor`), which belongs to the panes' interiors.

### 6.7 What a search matches [VERIFIED — disassembled, `NSPrefPaneSearchCenter` in PreferencePanes.framework]
- Each pane's `NSPrefPaneSearchParameters` names a `.searchTerms` property list: groups, each with `localizableStrings` of `title` and `index` (synonyms). The English ones hold 280 titles in 30 panes.
- Every title is one document of a Search Kit index, its text being `title` and `index`; the pane's label is another. `searchString:inPreferencePane:` (`0x104d3`) asks for the text with `*` after it and no options: every word must be there, the last one as a word's beginning. The middle of a word finds nothing.
- Darwinism has its own terms for its own panes (`[settings.search_terms]`). Apple's name features that aren't there, and their text can't be in the repository.

### 6.8 The keyboard on the overview [VERIFIED — disassembled]
- Typing (`keyDown:` @ `0x1000118ee`, no pane open, no modifier but Shift): the letters collect, and the first pane by name whose title starts with them gets the keyboard (`selectPrefPaneByName:` @ `0x100014206`). They are forgotten 0.5 s after the last one (`0x1000215b8`), or at once when nothing matches.
- Up and Down go to the icon above or below in the same column, past lines that have none there and round at the ends (`setUpKeyResponder:` @ `0x100006880`). Left and Right go through the window's key loop (`selectPreviousKeyView:`, `selectNextKeyView:`).
- The original's arrows need Full Keyboard Access (`fkaMode & 2`). Darwinism has no such setting and Tab always reaches the icons, so the arrows always work, too.
- With no icon selected an arrow hands the keyboard to the scroll view and selects none.

---

## 7. Window Resize + Crossfade Animation [VERIFIED — disassembled]

### 7.1 Animation classes (PreferencePanes.framework) [VERIFIED]
| Class | Role |
|-------|------|
| `NSPrefCrossFadeWindow` | Snapshot window shown during transition |
| `NSPrefCrossFadeView` | View that draws the crossfading content |
| `NSPrefCrossFadeWindowMoveHelper` | Helper for window frame animation |
| `_NSPrefCrossFadeWindowPlaceHolder` | Placeholder during transition |
| `NSPrefAnimatedView` | View registered for animation |

### 7.2 Resize timing [VERIFIED — disassembled]
**PreferencePanes.framework `animationResizeTime:`** @ IMP `0x653e`:
1. Reads `[[NSUserDefaults standardUserDefaults] floatForKey:@"NSWindowResizeTime"]`
2. If value > 0, uses it as the duration
3. Otherwise [VERIFIED — constants at `0x164c0`, `0x16400`, `0x164c8`, `0x164d0`, `0x164d8`]:

```
seconds = max(250, trunc(80 * ln(|new height - old height| * 0.25 + 1))) / 1000
```

**System Preferences app override `animationResizeTime:`** @ IMP `0x100009c04` multiplies that by **0.777** (`0x1000216c8`).

| Change in height | Framework | System Preferences |
|---|---|---|
| up to about 88 pt | 250 ms | 194 ms |
| 150 pt | 292 ms | 227 ms |
| 300 pt | 346 ms | 269 ms |

The first pass's 155 ms was 200 ms * 0.777, with AppKit's 0.2 s for 150 points assumed for the framework's own time. That would only hold if `NSWindowResizeTime` were set to 0.2; AppKit registers none and uses its own formula, with a velocity of 750 instead of 150 / that value [VERIFIED, AppKit 0x37b692; [shared facts](APPKIT_FACTS.md)].

**Curve** [VERIFIED — timer callback at `0x6c0d`-`0x6cb8`]: `percent = (sin((2t - 1) * sPI) + 1) * 0.5`, ease-in-out sine; `sPI` is pi/2, stored at `0x6313`-`0x631d` (`0x3ff921fb54442d18`). The same `percent` drives the frame and the crossfade.

### 7.3 Crossfade mechanism [VERIFIED — disassembled]
**`setFrame:display:animate:`** @ IMP `0x378b` (PreferencePanes.framework):
1. Reads window `alphaValue`
2. Sets `setAlphaValue:1.0`
3. If `animate` flag is set AND window `isVisible`:
   - Creates a `NSPrefCrossFadeWindow` snapshot of current content
   - Calls `_resizeWindow:toFrame:display:` @ IMP `0x632e`
   - The crossfade window fades out while the real window fades in

**`_doAnimation:`** @ IMP `0x665d` — the animation step function, driven by `_NSMoveTimerRunLoopMode` [VERIFIED from __cstring]

**`createCGImageOfView:rect:superview:windowRect:`** @ IMP `0x5e16` — captures the snapshot for crossfade

### 7.4 Darwinism
`page-motion.cpp` computes the time from `[animation.settings_page]` (`growth_ms`, `growth_per_point`, `shortest_ms`, `factor`, `curve`); `changePage()` uses one time and one curve for the resize and the fade.

---

## 8. Assets & Icons [VERIFIED]

### 8.1 App icons (in bundle Resources/)
| File | Purpose |
|------|---------|
| `PrefApp.icns` | Application icon (CFBundleIconFile) |
| `PrefFile.icns` | .prefPane document icon |
| `Document-Config.icns` | Configuration Profile document |
| `Document-Provision.icns` | Provision Profile document |
| `ICDocument.icns` | Internet Connect document |
| `ScreenSaverIcon.icns` | Screen Saver document |

### 8.2 Overview pane icons
Pane icons come from each `.prefPane` bundle's `CFBundleIconFile` / `NSPrefPaneIconFile` key, loaded by `NSPrefPaneBundle`. The overview displays them at the size dictated by the layout manager.

**Gap target:** `src/apps/theme-installer/backend/` — verify that pane icons are extracted from the Mavericks installer's `/System/Library/PreferencePanes/*.prefPane/Contents/Resources/` and mapped to the correct theme keys.

### 8.3 Toolbar assets
The toolbar uses ProKit/AppKit artwork for:
- Back/Forward segmented control capsule (normal, pressed, inactive)
- Show All segment capsule
- Search field (rounded rect with magnifier)
- Navigation arrow glyphs (back, forward, disabled variants)

These are already extracted by theme-installer per `make_theme.py` `[settings.toolbar]` config.

---

## 9. PreferencePanes.framework [VERIFIED]

### 9.1 Key classes
| Class | Role |
|-------|------|
| `NSPreferencePane` | Base class for all preference panes |
| `NSPrefPaneBundle` | Represents a .prefPane bundle |
| `NSPrefPanesCenter` | Central registry of available panes |
| `NSPrefPaneSearchCenter` | Search index (SearchKit-based) |
| `NSPreference` | Individual preference item |
| `NSPrefTabsController` | Tab view controller for tabbed panes |
| `NSAdminPreference` | Admin-authenticated preference |
| `NSProxyPreferencePane` | XPC-based remote pane proxy |
| `NSPrefRemoteViewService` | Remote view service for out-of-process panes |

### 9.2 Notifications [VERIFIED from __cstring]
- `NSPreferencePaneSwitchToPaneNotification`
- `NSPreferencePaneDoUnselectNotification`
- `NSPreferencePaneCancelUnselectNotification`
- `NSPreferencePrefPaneIsAvailableNotification`
- `NSPreferencePrefPaneUnavailableNotification`
- `NSPreferencePaneUpdateHelpMenuNotification`
- `NSPreferencePaneDidStartBackgroundTaskNotification`
- `NSPreferencePaneDidFinishBackgroundTaskNotification`
- `NSPreferencePaneDidCrashNotification`
- `NSPreferencePaneSuddenTerminationStateShouldChangeNotification`

### 9.3 Pane search paths [VERIFIED]
- `/System/Library/PreferencePanes/`
- `/Library/PreferencePanes/`
- `~/Library/PreferencePanes/` (implied)

### 9.4 Search index [VERIFIED]
- Cache: `com.apple.preferencepanes.searchindexcache`
- Uses SearchKit (`SKIndexCreateWithURL`, `SKDocumentCreate`, `SKIndexAddDocumentWithText`)
- Debug flag: `com.apple.systempreferences.debug`

---

## 10. Status of the mismatches

| Item | Status |
|---|---|
| Quits with its last window | Done, tested |
| No fullscreen button | Done: `no_fullscreen_button_apps` in `sea-lion.toml` |
| Window title | Was right already |
| Edit menu; Customize..., Organize by Categories, Organize Alphabetically; Close before Minimize | Done, tested |
| "Show All Preferences" | Done: Sea Lion's `menu_show_all` |
| Command as Super (first pass's item 7) | Rejected: Command is Ctrl in all of Darwinism's programs (Finder, About, System Information, darwin-apps), so Ctrl+[ ] L F stay |
| Stripes too strong (first pass's item 8) | Rejected: the colours are the original's to the pixel (5.4) |
| Zoom button greyed | Was right already: the size is fixed, and `deco-layout.cpp` greys zoom for fixed-size windows; tested on the window's side |
| Resize time and curve | Done, with the framework's formula instead of 155 ms (7.2) |
| Spotlight pictures and effect | Done: `updates.toml` revision 29; needs a new import |
| Unified title and tool bar | Was right already |
| Application menu and Help | Done, as in the desktop's other programs: the menu bar adds Quit; Help is greyed, as there is no help to open |
| List of results, blinking light | Done, tested (6.5, 6.6) |
| Alphabetical layout, group pitch, names' baselines | Done, tested (5.4) |
| Toolbar's sizes, focus ring, arrows | Done (3.4); the arrows need a new import |
| Search terms, matching from a word's start | Done, tested (6.7) |
| Arrow keys and typing a name on the overview | Done, tested (6.8) |

Not done: going to a result's place inside its pane (6.6).

---

## 11. [UNKNOWN] Items Requiring Further REA

1. **Exact main window styleMask** — The window is created programmatically; the exact styleMask value passed to `initWithContentRect:styleMask:backing:defer:` needs to be found at the call site. [UNKNOWN — call site not yet identified]

2. **Exact overview grid metrics** — The `addPanesFromArray:atPoint:inView:hideList:` method is large; the full set of layout constants (icon size, padding, columns, group header height) needs complete disassembly. Partial constants found: -20.0, 27.0, 6.0, 22.0, 25.0, 1.64, 5.0.

3. **Toolbar height exact value** — `heightOfToolbar` @ `0x100010fd3` disassembly was partial; the exact return value needs completion. Theme config uses 32pt which matches the visual layout.

4. **`NSWindowResizeTime` system default** — solved: AppKit registers none [VERIFIED, 0x37b692], so the framework uses the formula in 7.2.

---

## Appendix A: Method IMP Addresses [VERIFIED]

### System Preferences app (x86_64 slice)
| Method | IMP |
|--------|-----|
| `applicationShouldTerminateAfterLastWindowClosed:` | `0x10000b7c1` |
| `animationResizeTime:` | `0x100009c04` |
| `heightOfToolbar` | `0x100010fd3` |
| `initWithContentRect:styleMask:backing:defer:` | `0x100003cfb` |
| `applicationDidFinishLaunching:` | `0x100004b44` |
| `addPanesFromArray:atPoint:inView:hideList:` | `0x10000579b` |
| `openPrefPaneFromShowAllViewIcon:` | `0x100008058` |
| `spotlightPrefs:animate:` | `0x10000a164` |
| `_updateButtons` | `0x100003501` |
| `traverseHistory:` | `0x10000bda8` |
| `prefPanesWindow` | `0x1000039d0` |
| `preferencesWindow` | `0x1000115e7` |

### PreferencePanes.framework (x86_64)
| Method | IMP |
|--------|-----|
| `animationResizeTime:` | `0x653e` |
| `setFrame:display:animate:` | `0x378b` |
| `_resizeWindow:toFrame:display:` | `0x632e` |
| `setAnimationEffect:` | `0x1176c` |
| `_doAnimation:` | `0x665d` |
| `createCGImageOfView:rect:superview:windowRect:` | `0x5e16` |

## Appendix B: Key String Constants [VERIFIED]

### System Preferences app __cstring
- `com.apple.SystemPrefsToolbar` — toolbar identifier
- `com.apple.prefpane.backfront` — back/forward toolbar item ID
- `com.apple.prefpane.search` — search toolbar item ID
- `Main Window Frame SystemPreferencesApp 8.0` — window autosave name
- `NSQuitAlwaysKeepsWindows` — quit behavior default key
- `ShowAllMode` — overview mode identifier
- `spotlight`, `spotlightdim` — spotlight image names
- `HideSearchForNotification` — search visibility notification
- `History controls` — accessibility label
- `com.apple.systempreferences.debug` — debug flag
- `swicthToShowAllInBetween` — self-test option (sic, typo in original)

### PreferencePanes.framework __cstring
- `NSWindowResizeTime` — resize animation duration default key
- `_NSMoveTimerRunLoopMode` — animation run loop mode
- `com.apple.frameworks.preferencepanes` — framework bundle ID
- `com.apple.preferencepanes.searchindexcache` — search index cache
- `/SourceCache/PrefPanesFramework/PrefPanesFramework-197/` — source path

### Localizable.strings (English)
- `SHOWALL_LABEL` = "Show All"
- `SEARCH_LABEL` = "Search"
- `SEARCH_PALLETE_LABEL` = "Search"
- `BACK_AXDESCRIPTION` = "Back"
- `FORWARD_AXDESCRIPTION` = "Forward"
- `System Preferences - %@` = window title format for panes
- `FAVORITE_LABEL` = "Favorites"
- `ERR_CANT_QUIT_BKG_PREF` = "System Preferences is busy and can't be closed."
- `WINDOW_TITLE_32BIT` = "%@ (32-bit)"

### NSPrefPaneGroups.strings (English)
- `personal` = "Personal"
- `hardware` = "Hardware"
- `net` = "Internet & Wireless"
- `system` = "System"
- `addons` = "Other"
- `digitalHub` = "Digital Hub"
