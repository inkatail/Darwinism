# Finder — OS X 10.9.5 compatibility specification

> Scope: clean-room interoperability and behavioral/visual parity with the
> Finder shipped in OS X 10.9.5. This is a living evidence ledger, not a claim
> that the port is already 1:1. Sections 1 to 11 were written from
> the application's resources, AppKit/CoreUI where explicitly cited, and the
> read-only Mavericks reference captures. Section 12 was read from the Finder
> executable itself and **wins wherever the two differ**.

## Status and gaps

Level 1 (see [PARITY.md](PARITY.md)). Menus and their actions, tool bar artwork and tabs are built; Preferences and the side bar have specs of their own.

- Next, in the order of §7: the tool bar's remaining states, the views, panels and dialogs.
- [UNKNOWN] tool bar: inactive, Graphite, pressed; see §10.
- No reference for a plain List view, context menus, View Options or Graphite (§6).
- Entries Mavericks never had (Run, Extract, Convert, New Terminal …) are optional (§8).

§12, read from the program itself, wins over the sections before it.

## 1. Evidence roots and integrity

Read-only installer:

- `/home/inkatail/Pobrane/Install OS X Mavericks.app`
- `Contents/SharedSupport/InstallESD.dmg`

Extracted analysis copy (outside git):

- `REA=/mnt/ziom2/re-workspace/mavericks/finder-rea/System/Library/CoreServices/Finder.app/Contents`
- `SHOTS=/mnt/ziom2/re-workspace/mavericks-screenshots`

The following resource hashes identify the exact artifacts used in this pass:

| Artifact | SHA-256 |
|---|---|
| `Resources/English.lproj/MenuBar.nib` | `822ed8d3d129ebab7265b738a5ef1dc9c66cd3e882cd07bb616caec3e934ab55` |
| `Resources/English.lproj/Localizable.strings` | `e61143ecd6e497a92a5eca18f217e0f32e962a9f3c7a3757106eced50a843be6` |
| `Resources/English.lproj/Toolbar.nib` | `2c6bbddb7ba87a713f66f1fac8e8a1ef9196f7d3ad92ba3c00f00992852b17bc` |
| `Resources/English.lproj/ListView.nib` | `76ee61b69520dc0def1070d75772ca7c1820fdbf087d80329cc33eadc5264253` |
| `Resources/English.lproj/ViewOptionsWindow.nib` | `262a63c55dd501cc74e1da5ccf033e4d71b0b5e24e40e5ec284ac26cc6a9cea4` |
| `Resources/English.lproj/PreferencesWindow.nib` | `295e42b7ab76312ea9b99cdf079f1361395f745810b26c5f55689b6a3f52276c` |
| `Resources/English.lproj/Sidebar.nib` | `381f380675480ad0504bfb6509102400ac9b52a4f9e9bc768625f05b6aecde6f` |

`MenuBar.nib` and the other nibs are Apple binary keyed archives and were
parsed with Python `plistlib`; `Localizable.strings` is a binary plist with
1721 entries. The encoded Finder executable was not used to infer selectors or
drawing behavior.

## 2. Confidence labels

- **[VERIFIED]** — directly observed in the identified resource, reference
  image, or a cited disassembly/pixel probe.
- **[INFERRED]** — a conclusion from those facts or from the port's established
  modifier convention; the uncertainty is stated with the item.
- **[UNKNOWN]** — the available evidence does not establish the behavior. No
  value in this column may be replaced by a guess.

A string in `Localizable.strings` proves that the original application has a
localizable string; by itself it does **not** prove the exact context-menu
order, enablement, or the state in which the string is shown. A nib menu proves
its archived items and key equivalents, but dynamic items can still be changed
by the original controller at runtime.

## 3. Component evidence matrix

| Component | Original evidence | Current port | Status / next action |
|---|---|---|---|
| Regular and inactive window chrome | `RE_SPEC_Mavericks_Chrome.md`; Home, Copy, Quick Look and Command-Tab captures | Custom frameless Qt chrome in `Chrome.cpp` / `FinderWindow.cpp` | Chrome metrics have a separate spec; main-not-key, zoomed, minimized, full-screen and every interactive state remain unverified. |
| Title-bar tabs | Home (3 tabs), Cover Flow/Quick Look (4), Search; `AW*`, `IW*`, `SingleTabAddButton*`, `AddTab.pdf`, `TabView.nib` resources | `TabBar` in `Chrome.cpp`; strip is shown only for multiple tabs unless forced | Steady-state coverage exists. Close/hover/pressed/add/pulled/overflow states and exact artwork mapping are **[UNKNOWN]**. |
| Toolbar | `Toolbar.nib`; Home, Search, Network, Cover Flow, Applications captures | `TitleToolbar` and `SegButton` in `Chrome.cpp`; revision-43 native glyph masks in `Glyphs.cpp` | **[VERIFIED]** archived view segment is 112×25 with 26/26/26/25 widths; back/forward segment is 53×25 with 23/23 widths; search field is 112×22. Native glyph shapes/origins and per-glyph fallback are implemented and tested in §11; final compositing, control backgrounds, interactive states and the state-dependent layout remain open. Action/Path/Share menus contain dynamic `Item` placeholders in the nib. |
| Path and status bars | `StatusBar.nib`, `BottomBar.nib`; no viewed reference isolates them | Hand-laid `PathBar` and `StatusBar` | **[UNKNOWN]** exact visibility defaults, path-component shrinking, progress/popover geometry and all states. Do not infer them from the window chrome spec. |
| Sidebar artwork and metrics | `RE_SPEC_FinderSidebar.md`; Home and Applications captures; `Sidebar.nib`; CoreTypes `Sidebar*.icns`; SArtFile eject entries | Native 16/18/32 artwork, 20/24/34 rows and 11/13/13 labels were implemented in the preceding slice | Medium is directly referenced. Small/Large visual references, selected/hover/pressed eject, Trash and several device types remain open. Shared model-specific selection is still unresolved; generic GVFS→network artwork is **[VERIFIED]** wrong for the four referenced Shared rows. |
| Icon view | Home, Search, Copy, Applications, Utilities captures | `FinderIconView` in `Views.cpp` | Grid/labels/badges have visual coverage; exact grid metrics, label plates, all badge states and drag/drop animation are not fully specified. |
| List view | `ListView.nib`, `NameColumnView.nib`, `DateColumnView.nib`, `NumberColumnView.nib`; embedded list in Cover Flow only | `FinderListView` | Pure list-mode geometry, header state, alternating rows, column resizing and sort-indicator behavior are **[UNKNOWN]** until measured from the nib/AppKit or a new capture. |
| Column view | Network and Command-Tab captures; `ColumnView.nib`, `ColumnPreview.nib` | `FinderColumnView` | Active/inactive columns and disclosure triangles have coverage. Preview pane, resizing, and every column-cell variant remain open. |
| Cover Flow | Cover Flow and Quick Look captures; `FlowView.nib` | Bespoke `CoverFlow` plus hidden list | Basic stage/reflection/selection is covered; exact projection, animation timing, scroller and embedded-list metrics are not certified. |
| Global menus | `MenuBar.nib` (15 archived menus, 144 titled items), `Localizable.strings`; menu screenshots exist but need resized copies for visual inspection | `FinderWindow::buildActions`, `buildMenuBar`, `updateMenus`; `DesktopMenu.cpp` | Archived structure resolves several former unknowns. The baseline superset/missing-item defects were addressed in the current slice (§8); alternate items and exact dynamic behavior remain open. |
| Context/action menus | `Localizable.strings`; `Toolbar.nib` Action menu has a dynamic `Item`; AppKit context-menu drawing snippets are not Finder controller evidence | `FinderWindow::populateMenu`, `showContextMenu`; sidebar and panel menus are separate | Exact per-selection context-menu order/enablement is **[UNKNOWN]**. Presence of individual strings is verified; non-Mavericks additions are verified in current source and absent as corresponding original menu strings. |
| Search and Smart Folders | Search capture; `SearchCriteria.nib`, `SearchForSlice.nib`, `SearchScopeSlice.nib`, `NavSaveSearch.nib`, `CannedSearches/` | Filename walk in `Models.cpp`, scope UI and INI `.savedSearch` in `SmartFolders.cpp` | Basic scope/rule/results coverage exists. Spotlight semantics, content search, saved-search format, tokens and recents behavior are not 1:1. |
| Get Info | Get Info capture; ten `InfoWindow*.nib` files | `InfoDialog` in `Dialogs.cpp` | Single-file sections have visual coverage. Locked state, folder/multi-item summary, tag editor, Apply to Enclosed and all permission states need separate comparisons. |
| Quick Look | Quick Look capture | `QuickLook` in `Dialogs.cpp`, optional multimedia backend | Basic panel is covered. PDF/folder/multi-file/index/full-screen and exact chrome controls are incomplete or unverified. |
| Open/Save panels | `BrowserWindow.nib`, `Nav*.nib`, `FFK*`; no dedicated reference capture assessed | `FilePanel.cpp`, portal integration | Three views, panel search and Save-tags behavior are port-specific until compared with the original panel controller/resources. |
| Copy/conflict/delete UI | Copy, Copy-Replace, Empty Trash, Eject Warning captures; 17 `Progress*.nib` files | `CopyProgress.cpp`, `FileOps.cpp`, `Alert.cpp` | Only the captured variants have visual evidence. Other progress/conflict/password states remain open. |
| Finder Preferences | `PreferencesWindow.nib`; captures of the General and Tags panes | `Preferences.cpp` (Mavericks), `PreferencesDialog` in `Panels.cpp` (other looks) | Four original panes; see `RE_SPEC_FinderPreferences.md` for what is measured, inferred and unknown |
| View Options | `ViewOptionsWindow.nib`; no reference capture | `ViewOptions::buildMavericks` in `Preferences.cpp` (Mavericks), `Panels.cpp` (other looks) | **[VERIFIED]** frames, titles and order are the nib's. Label position, Background, Version, Comments, Show icons and Show preview column are drawn but off: the port has nothing behind them. How far the original shortens its window for the column view is **[UNKNOWN]**. |
| Desktop integration | Desktop and adjacent captures; Finder resources | `DesktopMenu.cpp`, D-Bus/portal/Wayland integration | Linux desktop integration is necessarily an interoperability layer. It must not be used as evidence of Finder.app behavior. |

## 4. Global menu facts recovered from `MenuBar.nib`

The archived main menu contains Finder, File, Edit, View, Go, Window and Help.
The following facts are **[VERIFIED]** from the nib unless explicitly marked
otherwise. Modifier masks are Cocoa masks: Command `0x100000`, Control
`0x40000`, Option `0x80000`, Shift `0x20000`. Darwinism's established application
convention maps Command to Ctrl; Option is represented by Alt in existing
Finder shortcuts. The Control mapping was cross-checked rather than guessed:
QuickTime Player's original `Base.lproj/MainMenu.nib` (SHA-256
`5fb6d6d6735cd6fd3c91d8bd6c61f57d8f3a0949c64768aca3cfc61822013f27`, extracted
outside git) archives Enter Full Screen as `f` with mask `1310720`
(Command+Control), while the existing port at
`src/apps/darwin-apps/quicktime/src/PlayerWindow.cpp:873` uses `Ctrl+Meta+F`.
Thus the source facts are **[VERIFIED]** and applying that same Ctrl+Meta
convention to Finder's Command+Control items is **[INFERRED]** from the established
cross-application mapping, not a new Finder-specific guess.

### Finder menu

Archived order: About Finder; Return to Simple Finder; separator; Preferences…;
separator; Empty Trash (with alternate); Secure Empty Trash (with alternate);
separator; Services; separator; Hide Finder; Hide Others; Show All; separator;
Quit Finder.

This directly resolves two earlier audit statements:

- **Quit Finder is present in the original 10.9 nib, but `configureMenuBar`
  removes it at launch (section 12).** In the nib it is `q`, Command mask.
- **Hide Others and Show All are present** and are currently missing from the
  port's Finder menu.

### File menu

Archived normal/alternate items include: New Finder Window; New Folder; New
Folder with Selection; New Smart Folder; New Burn Folder; New Tab; Open; Open
in New Window; Open in New Window And Close; Open With; Always Open With;
Print; Close Window; Close All; Close Tab; Get Info; Show Inspector; Get
Summary Info; Compress; Duplicate; Duplicate Exactly; Make Alias; QuickLook;
Slideshow; Show Original; Add to Sidebar; Add to Dock; Show Package Contents;
Move to Trash; Eject/Eject One/Eject All; Burn Disc; Find/Find by Name…; Tags….

Notable verified key equivalents include New Smart Folder = Command+Option+N,
New Folder with Selection = Command+Control+N (archived hidden/alternate), Make
Alias = Command+L, QuickLook = Command+Y, Show Original = Command+R, Add to
Sidebar = Command+Control+T, Move to Trash = Command+Delete, Eject = Command+E,
Find = Command+F, and Connect to Server (Go menu) = Command+K (mask 0x100000;
an earlier revision of this file wrongly said Command+Option+K).

### Edit menu

Archived order: Undo; Redo; separator; Cut; Copy; Paste; Move Items Here
(alternate); Paste Exactly (alternate); Select All; Deselect All (alternate);
separator; Show Clipboard. At the baseline the port had a permanently disabled
empty Redo callback and singular `Move Item Here`; both were source-observed
defects or deviations, not evidence about the original controller. The current
window and desktop menus now have distinct Undo/Redo actions and the plural
`Move Items Here` title; exact dynamic titles and enablement still require
controller/runtime evidence.

### View menu

Archived items include the four view modes; Clean Up / Clean Up Selection /
Clean Up By; Arrange By / Sort By; Hide Tab Bar; Hide Path Bar; Hide Status Bar;
Hide Sidebar; Toolbar; Customize Toolbar…; Show View Options; Enter Full Screen.
The current additional Appearance, Refresh and Show Hidden Files entries are
not in this archived menu.

### Go and Window menus

Go includes Back, Forward, Enclosing Folder variants, All My Files, Documents,
Desktop, Downloads, Home, Library (alternate), Computer, AirDrop, Network,
Applications, Utilities, Recent Folders, Go to Folder… and Connect to Server….
Before the current slice the port omitted AirDrop and Utilities and added
Trash. The normal AirDrop/Utilities items are now present (disabled where no
backend exists), and Trash is extension-gated; alternate Go items remain open.

Window includes Minimize, Zoom, Cycle Through Windows, previous/next tab
variants, Move Tab to New Window, Merge All Windows and Bring All to Front.
Cycle Through Windows was added in the current slice. Dynamic window entries
are a separate controller-owned section.

## 5. Source defects confirmed during the audit (baseline and status)

These were facts about the port at the start of the slice, independent of any
claim about exact original runtime behavior. The first three and the README
claim have been addressed in the current working tree as recorded in §8:

1. **Duplicate action ID `hide`** — `FinderWindow.cpp` registered Hide Finder and
   file Hide under the same `QHash` key. `QHash::insert` replaced the first
   pointer, so menu lookup and enablement could address the wrong action.
2. **Duplicate `Ctrl+Alt+N`** — New Smart Folder and New Folder with Selection
   both received the same window shortcut. The original nib assigns different
   modifier masks to them.
3. **Redo was a permanent placeholder** — the action had an empty callback and
   was disabled forever, despite Redo being present in the original Edit menu.
4. **Unsupported README claim** — `src/apps/finder/README.md` said the chrome
   “matches Mavericks pixel for pixel” and that the right-click menu was laid out
   like 10.9 while also listing non-Mavericks additions. The evidence matrix
   did not support either unqualified claim.
5. **Stale porting-doc unknowns** — the previous statement that Cut/Copy/Paste,
   New Folder with Selection, Open in New Tab, Rename, Show Original, Services
   and trash items had no Finder 10.9 artifact is no longer true: the extracted
   `English.lproj` resources are now available. Presence is verified as described
   above; exact dynamic context-menu composition remains unknown.

## 6. Reference coverage and explicit gaps

Fourteen `10-9-Mavericks-Finder-*.png` captures were inventoried. They cover
Home/icon view, Cover Flow, Search, Network/column view, Get Info, Quick Look,
Copy, Copy-Replace, Empty Trash, Eject Warning, Go to Folder, Connect to Server,
and two menu captures. The contact sheet is `/tmp/finder-reference-contact.png`
(analysis artifact, not committed).

Important limits:

- No viewed reference isolates a pure List view, context menus, View Options,
  Finder Preferences' Sidebar and Advanced panes, tab interactive states, Small/Large sidebar artwork,
  Graphite appearance, or most dialog variants.
- The large menu PNGs must be resized/cropped into external analysis copies
  before their contents are used as evidence; filenames alone are not proof.
- Reference PNGs can carry display profiles. Color comparisons must convert to
  sRGB and record the conversion; a raw RGB difference is not automatically a
  geometry or artwork error.
- The old user screenshot is historical and predates the latest sidebar build;
  it is not a test of current source or the current live installation.

## 7. Implementation order

1. **Menu/action integrity slice (implemented in the current working tree):** unique action IDs and shortcuts;
   restore verified Finder/Edit/File/View/Go/Window structure; remove or gate
   non-Mavericks menu additions without deleting useful Linux backends; add an
   offscreen structural regression harness. Record every dynamic/unsupported
   item as disabled or explicitly optional rather than inventing behavior.
2. **Toolbar/tab slice (next):** decode `Toolbar.nib` and tab artwork, compare offscreen
   renders with Home/Cover Flow/Network, then change metrics only where the
   comparison isolates a mismatch.
3. **Views slice:** pure List, Column preview, icon grid and Cover Flow metrics
   from their nibs plus reference captures; add per-view comparison tests.
4. **Panels/dialogs slice:** View Options, Get Info variants,
   Quick Look and progress/conflict states, one referenced variant at a time.
5. **Shared devices:** recover model metadata/selection evidence. Until then
   retain an explicit fallback and **[UNKNOWN]**, never reference hostnames or a
   guessed model mapping.

No slice may be described as completing full Finder parity until every row in
§3 has either a passing comparison or an explicit, evidence-backed blocker.

## 8. Current working-tree slice ledger

The following changes are implemented in the current working tree; the test
scope is stated separately for each item. They do not close the remaining rows
in §3:

- **[VERIFIED source facts / tested port behavior]** Hide Finder and file Hide
  have distinct action IDs (`hideFinder` and `hideFiles`). Hide Finder uses
  Ctrl+H, Hide Others uses Ctrl+Alt+H, and the old ambiguous `hide` key is gone.
  The menu harness also exercises the duplicate-ID guard.
- **[VERIFIED nib + INFERRED cross-app modifier mapping]** New Smart Folder is
  Ctrl+Alt+N; New Folder with Selection is Ctrl+Meta+N; Connect to Server is
  Ctrl+Alt+K; Toolbar is Ctrl+Alt+T; Add to Sidebar is Ctrl+Meta+T. The harness
  checks these cited shortcut pairs and their distinctness; a complete audit of
  every action remains open.
- (Superseded by section 12: the Mavericks look has no Quit Finder.) Quit Finder invokes
  `QApplication::quit()` rather than only closing windows. Hide Others, Show
  All, Return to Simple Finder, Secure Empty Trash, New Burn Folder, Print,
  Close Tab, Burn Disc, Show Clipboard, Customize Toolbar, Enter Full Screen,
  AirDrop, Utilities, Cycle Through Windows, Help Center and What’s New are
  represented. Items without a local backend are explicitly disabled; this is
  not a claim that their original runtime enablement has been recovered.
- **[VERIFIED current-source change]** Linux-only menu/context additions are
  gated by `Theme::mavericks()` and remain available in non-Mavericks designs.
  The gate is now positive (`design() == 1` plus the Mountain Lion distinction),
  so an unknown future design does not silently receive the strict Mavericks
  menu. Mavericks Services no longer contains the port's terminal/desktop/
  permission pseudo-services. The exact original empty-services runtime
  presentation is **[UNKNOWN]**, so the strict menu currently leaves that
  dynamic submenu empty.
- **[TESTED port behavior]** Redo has separate history stacks for Created,
  Renamed, Moved and Trashed steps. New operations clear redo; failed steps are
  retained for retry. Explicit renames and `QFileSystemModel` notifications use
  different entry points, with duplicate suppression and expected-path handling
  for delayed history notifications. The external harness covers happy paths,
  partial failure, retry, multiple items, an empty-path failure, synthetic
  delayed notifications and inline model rename deduplication. In the Qt
  6.12.1 harness, inline `setData()` emitted one `fileRenamed`, while external
  `QDir::rename()` emitted zero; the latter test is therefore not evidence that
  every Qt backend delivers queued notifications.
- **[VERIFIED current-source limitation]** Cross-device asynchronous undo still
  starts a separate job and can replace the original history entry when that
  job completes; redo has no equivalent cross-device fallback. This is **open**,
  not a claim of complete cross-device Undo/Redo parity. Permanent deletion and
  Put Back also still need history invalidation/rebasing tests.
- **[VERIFIED current-source change / runtime UNKNOWN]** Hide/Show All tracks
  only Finder windows minimized by this process. Foreign-application Hide Others
  reuses the wlr-foreign-toplevel helper through the Finder CMake target.
  Wayland has no distinct application-hidden state, so this is a minimized-state
  interoperability approximation, not proof of Cocoa hide semantics. Live
  compositor appId matching, initially unavailable protocol retry and foreign
  Xwayland/empty-appId windows remain untested.
- **[VERIFIED current-source change]** `DesktopMenu` now has Undo and Redo,
  refreshes their titles/enablement and Hide Others/Show All during its poll,
  and uses the same Show All availability query as FinderWindow. Dynamic menu
  pointers in `refreshDynamicMenus()` are guarded. The process-global native
  menu-bar attribute is no longer mutated from each window construction.

Verification artifacts (all outside git):

- `cmake --build /tmp/darwinism-finder-build -j2` — passed after the latest
  menu/history edits; only the existing deprecated Qt warnings in `Models.h`
  and `FinderWindow.cpp` were emitted (plus CMake's existing GuiPrivate warning
  on reconfigure).
- `/tmp/darwinism-menu-harness mavericks`, `extensions` and `hidden` — **0 failures**; the desktop Undo/Redo and availability checks are included.
- `/tmp/darwinism-menu-design-switch-harness` — **0 failures**, including live
  Mavericks↔Mojave extension and Services visibility changes.
- `/tmp/darwinism-history-harness` modes `created`, `renamed`, `moved`,
  `trashed`, `clear-redo`, `retry`, `partial`, `multi`, `empty`, `queued`,
  `inline`, `model` — **0 failures in every mode** after the latest history
  changes.
- Offscreen `darwinism-finder --no-shadow --screenshot
  /tmp/finder-menu-smoke.png /tmp` was rerun after the latest edits: exit 0,
  167884-byte capture. It used fallback/no native theme assets and is not
  artwork evidence.
- `meson test -C /tmp/darwinism-meson-build --print-errorlogs` — **19/19 passed**;
  `ruff check src tests` and `git diff --check` passed. Sidebar, glyph, theme,
  legacy (Snow Leopard/Mountain Lion/Mojave) and live design-switch harnesses
  also passed after rebuilding against the latest Finder objects.

Still open in this slice: archived alternate-item visibility and selectors,
exact dynamic context-menu order/enablement, original Services placeholder,
full shortcut audit for every menu item, committed Finder test integration,
cross-device and destructive-operation history semantics, live Wayland Hide
Others/Show All verification, and all visual/view/panel rows marked open in §3.
No system install, live theme refresh, sudo, commit or live-session restart was
performed.

## 9. Independent review disposition

The read-only review of the working tree found the following; this table
records what was changed rather than treating every static suspicion as proof
of runtime behavior:

| Review finding | Disposition in this pass |
|---|---|
| History notifications could be recorded after the synchronous guard | Added `recordModelRename()` plus expected-path consumption and duplicate suppression; synthetic delayed-notification and inline-model tests pass. Actual external-rename delivery remains backend-dependent as noted above. |
| Cross-device async completion can lose the original history/redo entry | **Open**; explicitly documented above. No silent claim of parity. |
| Empty trash paths could drop or stale-history entries | Fixed in synchronous Undo/Redo and `RemoveJob::ToTrash`; empty-path failure regression passes. |
| Permanent deletion/Put Back can leave stale history | **Open**; requires a separate invalidation/rebasing design and tests. |
| DesktopMenu lacked Redo and refreshed Hide Others only once | Fixed with stored actions and poll-time title/enablement refresh. |
| Dynamic menu pointers could be null after future gating | Added guards for Open With, Recent Folders and Window menus; existing New Document/Convert/Services guards retained. |
| Negative Mavericks gate could include unknown designs | Replaced with the positive design gate; live design-switch harness passes. |
| Wayland appId/availability and CMake feature coupling | **Open** for live protocol behavior and appmenu/toplevel build-gate separation. The Qt5 Multimedia target guard was corrected. |
| Documentation overclaimed test coverage | This ledger now distinguishes source facts, external harness coverage, earlier smoke results and open runtime checks. |

## 10. Toolbar and tab evidence recovered in the next slice

### Archived geometry and artwork — [VERIFIED]

- `TabView.nib` (SHA-256 `95b259ecfb8c6bbc2671021423267285a36451a49788968c9b23f28ea0421e1f`) archives `TTabView` at **480×24 pt** and `TTabViewSingleLineView` at **480×1 pt**. These separate archived sizes do not by themselves prove a stacked 25 pt strip; their relative placement and drawing order require pixel evidence. Before the native renderer, the procedural `TabBar` was 23 pt high and painted a 22 pt strip plus one line.
- Native tab PNGs have logical sizes 64×24 for Fill, 11×24 for LeftCap/RightCap, 12×13 for Close and 32×21 for SingleTabAddButton; each `@2x` file is exactly twice those dimensions. `AddTab.pdf` (SHA-256 `70252c17a8d250fd20500d9604f4959d2ab58610581031df5e3120c27252ca8f`) is an 8×8 pt black plus mask.
- `Toolbar.nib` archives the view segment at 112×25 with segment widths 26/26/26/25, back/forward at 53×25 with widths 23/23, search at 112×22, and the action/arrange/path/share/quick-look button templates at 40×25. These are control frames, not permission to change the current paint height without a pixel comparison.

### Reference pixel measurements — [VERIFIED]

The reference PNGs and native PNGs were converted to sRGB before comparison. Exact native-template matches in Home (3 tabs) and Cover Flow (4 tabs) occur at native y=178. The measured cap/fill origins are:

| Capture | Tab | Left cap | Fill start | Right cap |
|---|---|---:|---:|---:|
| Home | first inactive | clipped at the left edge; fill starts x=134 | 134 | boundary x=766 |
| Home | second inactive | 766 | 788 | boundary x=1408 |
| Home | selected active | 1408 | 1430 | 2050 |
| Cover Flow | first inactive | clipped at the left edge; fill starts x=134 | 134 | boundary x=606 |
| Cover Flow | second inactive | 606 | 628 | boundary x=1088 |
| Cover Flow | third inactive | 1088 | 1110 | boundary x=1568 |
| Cover Flow | selected active | 1568 | 1590 | 2050 |

The selected tab uses `AW ActiveTab*`; unselected tabs in the same active window use `AW InactiveTab*`. This verifies the AW/IW (window active/inactive) and Active/InactiveTab (selected/unselected) resource distinction for the captured states. The add plus has its 8×8 logical mask origin at native `(2078,194)`, 14 pt right and 8 pt below the final right-cap origin `(2050,178)`.

Both captures contain exactly 48 native rows of tab artwork at y=178…225. At y=226 the Home capture immediately shows the Favorites/view header and Cover Flow immediately shows its content; there is no additional full-width tab row. The Fill images themselves contain the bottom edge pixels at rows 46/47. Therefore the verified steady-state strip is **24 pt**, not 25 pt. An initial 25 pt production render was rejected because its extra line covered that content.

### Steady-state rendering model — [INFERRED from the verified pixels]

An external clean-room compositor was fitted to both captures, without copying any artwork into git:

1. Tile the window-active-appropriate inactive-tab Fill from the tab strip origin as the background.
2. Use equal tab boundaries with a 5 pt left inset and 32 pt add-button reserve, rounding each boundary to the nearest whole point. At 1000 pt width this gives Home boundaries 5/326/647/968 and Cover Flow boundaries 5/246/487/727/968, matching the measured native positions after the 2× scale and window origin are applied.
3. Draw each center Fill from left-cap origin +11 pt to the next boundary. The first tab's artwork is offset 6 pt left (its cap is clipped at the window edge); subsequent tabs use their boundary directly. Draw the left cap for every tab and the right cap only for the final tab.
4. Put the 8×8 add mask at final-boundary +14 pt, y=8 pt.

With text and the add foreground excluded, this initial external model matched **96.4% of compared Home pixels exactly** and **95.2% of Cover Flow pixels exactly** (mean absolute errors 0.56 and 0.73 on the 0–255 scale). In the add-button region outside the plus mask it matched **98.1% exactly** (MAE 0.29). Production comparisons are recorded separately below. Generalization to other widths, window-inactive artwork, dark/Graphite appearances and interactive states remains **[INFERRED]** until tested.

### Revision 42 and the production renderer — [VERIFIED implementation; INFERRED layout generalization]

- Theme revision 42 lists 25 installer sources: 12 AW/IW × Active/InactiveTab × Fill/LeftCap/RightCap PNG pairs (24 files) and `AddTab.pdf`. The extractor writes 26 generated files under `app-assets/finder/tabs/`, including both rasterized add-mask densities. A real read-only extraction produced all 26 files in `/tmp`; no Apple artwork was written into git.
- `TabBar` loads native artwork only for a complete 26-file set, Mavericks light appearance and multiple tabs. Missing/incomplete assets, dark mode, legacy designs and the single-tab case retain the procedural 23 pt fallback. Live light/dark and Mavericks/ML changes reload the gate without recreating the widget.
- The consumer implements the fitted boundaries, 6 pt first-tab offset, 11 pt caps, tiled 64 pt fills, final right cap and 24 pt height. IW resources use the same layout only as an **[INFERRED]** generalization; no inactive-window reference has verified it. The add mask uses its verified origin, but its flat existing theme text colour is deliberately only a placeholder for the unrecovered final compositing.
- Reference title bounding boxes showed a systematic 5.5 pt horizontal and 1 pt vertical offset in the old symmetric text rectangle. The native text rectangle now accounts for that offset. After rendering, every measured title bounding box aligns within 2 native pixels; exact Lucida Grande rasterization and colour remain separate residuals.

### Production verification — [VERIFIED tests; INFERRED pixel model]

The external tab harness passed all checks at both 1× and 2×: exact three/four-tab boundaries, add-reserve and tab hit-testing, 24 pt native geometry, single-tab fallback, live dark/light and Mavericks/ML transitions, and render dimensions. Separate fallback runs passed with one deleted density, no tab assets, initial dark mode and initial ML; each retained the legacy boundaries and 23 pt height. `about-theme` also passed its synthetic source-list, pair-copy, PDF-conversion, missing-source and revision-42 tests. An integrated `FinderWindow` smoke test passed with three real tabs: the 1000 pt strip kept 5/326/647/968, the native bar was 24 pt, and content began immediately after it. Its outer window was 1002 pt because the existing frame contributes 1 pt on each side; no frame-margin change was made without evidence.

Actual `TabBar::grab()` renders were compared with the sRGB Home and Cover Flow references at 2×:

| Comparison | Home | Cover Flow |
|---|---:|---:|
| Production vs external cap/fill model, outside title/add regions | 99.78% exact; MAE 0.0022; max 1 | 99.79% exact; MAE 0.0021; max 1 |
| Production vs reference, external-style compared mask | 96.14% exact; MAE 0.774 | 95.11% exact; MAE 0.822 |
| Production vs reference, complete 1998×48 crop | 94.23% exact; MAE 1.154 | 92.60% exact; MAE 1.218 |
| Title regions only | MAE 1.182 | MAE 1.313 |

The complete-crop residual is dominated by font rasterization/colour and the add plus, not by a known cap/fill displacement. In the isolated 16×16 native-pixel add-mask rectangle, MAE is **17.25** and only **35.94%** of channel values are exact, so the placeholder plus is explicitly **not** claimed as pixel-accurate. These are offscreen Qt production-widget comparisons, not a live Wayland session test.

The post-tab regression also passed: Finder CMake build; Meson **19/19**; menu modes `mavericks`, `extensions` and `hidden`; menu design-switch; all 12 history modes; sidebar, glyph, theme, legacy (`0`, `ml`, `mojave`) and design-switch harnesses; `ruff check` over `src` and `tests`; and `git diff --check`. No harness reported a failure. No system install, live theme refresh or live-session restart was performed.

### Still unknown — [UNKNOWN]

Close normal/hover/pressed placement and artwork composition, pulled tabs, overflow/scrolling, single-tab add-button behavior, the exact add-plus tint/emboss compositing, exact title colour/rasterization, the archived single-line view's relative placement/drawing order, inactive-window layout, and dark and Graphite tab variants are not established by the viewed references. They must not be guessed from the steady-state model. Toolbar resource evidence and its separate unknowns are recorded in §11. The current procedural fallbacks remain available when native assets are absent or their state is not covered.

## 11. Toolbar glyph resources and reference geometry

This section records evidence only. No production toolbar renderer or theme
revision has been changed on the basis of it yet.

### Name-to-resource route — [VERIFIED disassembly]

- AppKit `NSCoreUIImageRep initWithCocoaName:` replaces a leading `NS` with
  `image.`. It tries the full template name first and, when that is unavailable,
  retries without the `Template` suffix. `CUIImageConstantToMapID` also strips
  `Template` for names of at least 15 characters.
- For the inspected backing-type-1 entries, the third 32-bit value is
  `20000 + resourceID`. This route was validated independently by
  `image.NavEjectButton.normal`: raw value 20257 resolves to SArtFile resource
  257, the already verified normal Eject artwork. The second column in the
  textual CoreUI name inventory is a map ID, **not** the SArtFile resource
  number.
- The archived Finder names in `Toolbar.nib` include `NSGoLeftTemplate`,
  `NSGoRightTemplate`, `NSIconViewTemplate`, `NSListViewTemplate`,
  `NSColumnViewTemplate`, `NSFlowViewTemplate`, `NSActionTemplate`,
  `NSQuickLookTemplate`, `NSPathTemplate`, and the corresponding view/search
  selectors `backForwardClicked:`, `cmdViewAsIcons:`, `cmdViewAsList:`,
  `cmdViewAsColumns:`, `cmdViewAsFlow:` and `searchTextChanged:`.

The following SArtFile candidates were decoded outside git. Dimensions are
logical 1× and exact @2x pixel dimensions. A resource/dimension row does not by
itself prove where Finder displays that resource; the reference-evidence column
keeps that distinction explicit.

| Glyph | CoreUI candidate names | Resource | 1× | @2x | Reference evidence |
|---|---|---:|---:|---:|---|
| Back | `image.GoBack`, `image.GoLeft`, `image.LeftFacingTriangle` | 134 | 9×9 | 18×18 | Main triangle directly overlaid in Home |
| Forward | `image.GoForward`, `image.GoRight`, `image.RightFacingTriangle` | 165 | 9×9 | 18×18 | Main triangle directly overlaid in Home |
| Icon view | `image.IconView`, `image.ViewIcons` | 353 | 11×10 | 22×20 | Selected Home segment directly overlaid |
| List view | `image.ListView`, `image.ViewList` | 354 | 11×10 | 22×20 | Home segment directly overlaid |
| Column view | `image.ColumnView`, `image.ViewColumns` | 351 | 13×10 | 26×20 | Home segment directly overlaid |
| Cover Flow | `image.FlowView`, `image.ViewCoverFlow` | 148 | 15×10 | 30×20 | Home segment directly overlaid |
| Action | `image.Action`, `image.SmartBadge` | 169 | 14×14 | 28×28 | Home gear directly overlaid |
| Quick Look | `image.QuickLook`, `image.QuickLookStart` | 178 | 21×16 | 42×32 | Resource candidate only; visible placement **[UNKNOWN]** |
| Path | `image.Path` | 277 | 13×10 | 26×20 | Resource candidate only; visible placement **[UNKNOWN]** |
| Share | `image.Share` | 298 | 18×16 | 36×32 | Home glyph directly overlaid |
| Arrange | `image.ToolbarArrangeBy` | 331 | 16×12 | 32×24 | Home grid directly overlaid |
| New Folder | `image.ToolbarNewFolder` | 188 | 18×18 | 36×36 | Resource candidate only; visible placement **[UNKNOWN]** |

These are predominantly black alpha templates, not final tinted/embossed
artwork. In particular, resource 134 is a solid triangle mask; treating the
reference Back control as an outline chevron is contradicted by the pixels.
Resource 200 is a DatePicker arrow and resource 324 is `image.AutoTab`; neither
is a Finder toolbar mapping despite high normalized-correlation scores caused
by crop edges/backgrounds. Raw byte searches in `SArtFile.bin` are not mapping
evidence: the file contains no PNG signatures and the searched RGBA patterns
produced false positives in ASCII/PDF data.

### Home reference mask origins — [VERIFIED pixel overlays]

The compared toolbar crop is 2000×110 native pixels, from original reference
rectangle `(116,70,2116,180)`, converted to sRGB. The existing aligned Home
capture matched that original crop location at approximately 99.785% exact
channels. Main alpha-mask origins in this crop are:

| Glyph | Resource | Origin (native px) |
|---|---:|---:|
| Back | 134 | `(32,61)` |
| Forward | 165 | `(84,61)` |
| Icons, selected | 353 | `(300,60)` |
| List | 354 | `(356,60)` |
| Columns | 351 | `(408,60)` |
| Cover Flow | 148 | `(460,60)` |
| Arrange grid | 331 | `(534,58)` |
| Action gear | 169 | `(630,56)` |
| Share | 298 | `(734,54)` |

The overlays establish the principal shapes, not the complete final control:
Arrange and Action also have dropdown affordances, Tags remains unresolved,
and antialiasing/gradient/emboss pixels extend beyond a simple flat mask fill.
Quick Look, Path and New Folder must not be placed from these Home origins.

### Home versus Cover Flow layout — [VERIFIED discrepancy; algorithm UNKNOWN]

The two references have the same window/tab geometry but different control-group
positions. Targeted normalized-correlation fits using only the already identified
masks give these exact native-pixel canvas origins:

| Glyph | Resource | Home | Cover Flow | Delta |
|---|---:|---:|---:|---:|
| Back | 134 | `(32,61)` | `(32,61)` | 0 |
| Forward | 165 | `(84,61)` | `(84,61)` | 0 |
| Icons | 353 | `(300,60)` | `(412,60)` | +112 x |
| List | 354 | `(356,60)` | `(468,60)` | +112 x |
| Columns | 351 | `(408,60)` | `(520,60)` | +112 x |
| Cover Flow | 148 | `(460,60)` | `(572,60)` | +112 x |
| Arrange | 331 | `(534,58)` | `(646,58)` | +112 x |
| Action | 169 | `(630,56)` | `(742,56)` | +112 x |
| Share | 298 | `(734,54)` | `(846,54)` | +112 x |
| Arrange dropdown | 336 | `(574,66)` | `(686,66)` | +112 x |
| Action dropdown | 336 | `(670,66)` | `(782,66)` | +112 x |
| Tags PDF canvas | PDF | `(826,54)` | `(938,54)` | +112 x |

Thus a single global translation of the production toolbar cannot match both
captures. The identified view/arrange/action/share/tags glyph canvases move by
exactly 112 native pixels (56 pt) between these states while navigation stays
put; Search also stays at the right. This supersedes the earlier approximate
118-pixel visual estimate. The original controller's layout algorithm, the reason
for the state-dependent positions, the outer-frame positions, and the rules at
other widths remain **[UNKNOWN]**. Archived NIB item widths are not automatically
painted widths and do not authorize changing `SegButton` geometry on their own.

### Compositing probes — [INFERRED, not recovered AppKit source]

`/tmp/analyze_toolbar_compositing.py` estimates each row's background from a
median outside a glyph region expanded by 5 px, then measures residuals under
the main mask and under shifted copies outside that mask. These are heuristic
pixel measurements, not a recovered drawing algorithm.

- For normal dark glyphs, the strongest tested emboss-only shift is consistently
  `dx=0, dy=1` **native pixel** at 2× (0.5 logical pt): Back mean 12.625,
  Forward 13.562, List 16.614, Columns 18.182, Cover Flow 20.273,
  Arrange 16.739, Action 14.733 and Share 8.577 on the 0–255 scale. Sample
  counts vary substantially, especially for Share (13), so these values are not
  a universal opacity constant.
- Estimated main-foreground grayscale changes by row rather than remaining a
  single flat colour. For example Back rises from roughly 107.5 at native y=62
  to 171.3 at y=74 before falling near the bottom; Action and Share show
  different row profiles. Selected Icons instead rises from roughly 245 to 255
  against row backgrounds around 127…136. This supports separate normal and
  selected compositing fits, not one global glyph colour.
- The existing `Glyph::paintEmbossed()` translates by 1 **logical point**, which
  is 2 native pixels at 2×. The heuristic `dy=1` native-pixel result means the
  current offset must be fitted and tested rather than assumed correct or
  replaced solely from these scores.

### Dropdown and Tags disambiguation — [VERIFIED pixels; INFERRED runtime lookup]

- AppKit disassembly contains `NSPopUpButtonCell _coreUIDefaultIndicatorImage`
  loading `NSDropDownIndicator`, and `NSSegmentedCell
  _drawMenuIndicatorForSegment:withRect:inView:` doing the same. CoreUI maps
  `image.DropDownIndicator` to SArtFile resource **336** (7×5 pt, 14×10 at @2x).
  Its alpha shape fits both reference dropdowns at the origins tabulated above.
  Resource 325 (`image.ManualTab`) contains the same triangle with two blank
  rows above it, so shape matching alone cannot distinguish the padded canvases;
  the AppKit name route is the reason for choosing 336. `image.TokenPopDownArrow`
  is resource 275 and is a different, wider mask.
- `TagToolbarIconTemplate.pdf`, rasterized outside git at 72/144 dpi, is a
  22×16 pt black alpha canvas whose visible pill occupies y=3…12. Its alpha
  shape fits Home at `(826,54)` with score 0.94527 and Cover Flow at `(938,54)`
  with score 0.97275. `titlebar_tag_icon.png/@2x.png` is instead a diagonal tag
  and scores only about 0.41–0.43 in the same probe; it is not the referenced
  horizontal toggle. The PDF is an alpha template, not final tinted artwork.
- Back/Forward patches are pixel-identical between Home and Cover Flow. List,
  Columns, Arrange, Action and their dropdowns differ only by at most 6 channel
  values after the +112 px alignment. Share differs substantially (patch MAE
  14.897; Home is lighter), and Tags is visibly light in Home but dark in Cover
  Flow. This is consistent with Share/Tags being disabled for the empty Home
  selection and enabled for the Cover Flow selection, but the controller reason
  is **[INFERRED]**. Selected Icons and selected Cover Flow necessarily have
  different light-on-dark compositing. These state differences must be represented
  in the comparison harness rather than hidden by one universal tint.

### Control-background candidates from the independent REA review — [INFERRED]

The read-only `finder-toolbar-rea` review inventoried ArtFile tiles separately
from glyph masks. Candidates include `2412-tbsegments-regular.png` (32×23 /
64×46, three columns), `2400-tbsegments-on-regular.png`,
`2406-tbsegments-pressed-regular.png`, `2413-tbsegments-regular-rollover.png`,
separator `2328-tbsegments-active-regular-separator.png`, pop-down `2273` and
round search field `2443-textfieldround-active-fortoolbars-regular.png`.
Their dimensions and grids are **[VERIFIED]** from the external ArtFile indexes;
their assignment to Finder controls is only **[INFERRED]** until production
pixel comparisons are made. Pop-down tiles can have baked arrows and must not be
combined blindly with resource 336. These backgrounds are a later slice, not part
of the glyph-only change.

### Toolbar unknowns that remain open — [UNKNOWN]

Final gradient/tint/emboss equations; exact normal versus selected/pressed/
disabled/rollover compositing; inactive-window, dark and Graphite variants;
Quick Look/New Item/Path visibility and placement; Search glyph lookup,
recents/cancel presentation; native control-background assignment; and the
state-dependent layout algorithm. No normalized-correlation winner that is an
edge/background artifact may be promoted to evidence. Missing native assets
must continue to use the procedural fallback cleanly.

### Revision 43 glyph-only implementation — [VERIFIED implementation; INFERRED compositing]

- Theme revision 43 extracts ten SArtFile mask pairs (Back, Forward, four view
  modes, Arrange, Action, Share and Dropdown) and rasterizes
  `TagToolbarIconTemplate.pdf` at 1×/2×: **22 generated files** under
  `app-assets/finder/toolbar/`. A real read-only extraction produced `written
  22 files 22` in `/tmp/darwinism-toolbar-theme`; no Apple artwork was written
  into git. `needed-files.txt` adds the Tags PDF with SHA-256
  `a493852c40671829a90634933f6ab40c0f6ca1c1ace39f31e5296cbe6d4d40e6`;
  SArtFile.bin was already listed.
- `Glyph::paintToolbar()` is called only by `SegButton`. It requires light
  Mavericks and a complete 1×/@2x pair for the individual glyph, centers the
  native canvas in the existing glyph box, and otherwise returns false so the
  caller uses the unchanged procedural `paintEmbossed()`. Other dialog users of
  `paintEmbossed()` are unaffected. The cache key includes the theme directory
  and both source mtimes.
- Production-grab comparisons against both sRGB references led to native-only
  x corrections of +1 pt for Icons/List, −1 pt for Cover Flow/Action and +0.5 pt
  for Dropdown. Back, Forward, Columns, Arrange, Share and Tags need no x
  correction. After normalization of Cover Flow's separate +112 native-pixel
  group position, the same relative origins apply to both captures. These are
  **[INFERRED] pixel fits**, not recovered controller constants; frames and the
  procedural fallback were not changed.
- The renderer currently applies the existing flat theme tint and a 0.5 pt
  downward emboss. The offset is **[INFERRED]** from the one-native-pixel 2×
  probes. It is not a recovered AppKit gradient/emboss equation. Quick Look,
  Path, New Item and Search remain unmapped and procedural.

The external chrome harness now models the referenced states instead of leaving
every control enabled: Back/Forward are disabled in both fresh-history captures;
Share/Tags are disabled in Home and enabled in Cover Flow; Arrange/Action have
menus so their dropdowns are painted. It saves Home with selected Icons and
Cover Flow with selected Cover Flow. The previous invalid toolbar comparisons
that left `m_checked == -1` remain rejected.

After the origin corrections, production mask fits include Back `(32,61)`,
Forward `(84,61)`, Icons `(300,60)`, List `(356,60)`, Flow `(460,60)`,
Arrange `(534,58)`, Share `(734,54)`, dropdowns `(574,66)`/`(670,66)` and Tags
`(826,54)` in Home coordinates. Columns and Action were also checked directly
as ASCII/pixel overlays at `(408,60)` and `(630,56)`; their flat-tint normalized
correlation can select a neighboring origin and is not used as geometry proof.
Cover Flow has the same relative origins after subtracting its verified +112 px
group shift. This does **not** implement that group shift in production.

The remaining colour residual is substantial and is reported rather than hidden:

| Aligned production/reference patch | Mask MAE (0–255) |
|---|---:|
| Home selected Icons | 3.00 |
| Cover Flow selected Flow | 2.24 |
| Home disabled Back / Forward | 15.88 / 15.83 |
| Home disabled Share | 17.70 |
| Home disabled Tags | 17.23 |
| Home Arrange | 33.01 |
| Home Action | 66.44 |
| Home unselected Flow | 65.82 |
| Home dropdown | 49.36 |
| Cover Flow enabled Share | 43.12 |

Thus the slice verifies native **shapes, origins, asset piping and fallback**,
not final pixel parity. Some full-canvas MAE values also remain worse than the
procedural fallback where the old drawing happened to approximate the reference
gradient better; no blanket “all metrics improved” claim is made. Shape
correlation scores around 0.98–0.998 for several masks are not pixel-equality
metrics.

Verification completed:

- `cmake --build /tmp/darwinism-finder-build -j2` — passed; only the existing
  deprecated Qt warnings were emitted.
- `ABOUT_THEME_BACKEND_DIR=... python3 -m pytest tests/test_about_theme.py -q` —
  **55 passed, 299 subtests passed**, including synthetic toolbar pairs, Tags
  conversion, missing density, missing source and revision-43 checks.
- `meson test -C /tmp/darwinism-meson-build --print-errorlogs` — **19/19 passed**.
- New `/tmp/darwinism-toolbar-harness`: complete set, per-glyph missing @2x,
  missing all, initial Dark, legacy ML, unmapped Search and live Dark→Light all
  reported **0 failures**.
- The corrected chrome harness rendered native and fallback toolbars at both
  1× and 2×; saves passed and dimensions were exactly 1000×55 and 2000×110.
- Rebuilt external tab (1×/2× and four fallback modes), glyph, theme, sidebar,
  menu (`mavericks`/`extensions`/`hidden`), all 12 history modes, menu/design
  switch and legacy (`0`/`ml`/`mojave`) harnesses — **0 failures in every run**.
- `ruff check src tests` and `git diff --check` — passed.

The harnesses and reference-derived fixtures remain outside git; committed
Finder test integration is still open. No system install, sudo, live theme
refresh, live-session restart or commit was performed. Next evidence slices are
native control backgrounds, final normal/disabled/selected compositing and the
state-dependent layout algorithm; they must not be inferred from this glyph-only
pass.

## 12. The executable itself (IDA, December 2026)

The Finder binary (sha256 `929d1b20…a96492`) is now read in IDA, protected
segments included. Addresses are of its x86_64 slice. This section replaces
the older statements above where they differ. Everything is **[VERIFIED]**
unless marked.

### Menu bar at run time

- `configureMenuBar` (0x10001EB36) takes **Quit Finder and the line above it
  out** unless a default is set ([INFERRED] `QuitMenuItem`), and Return to
  Simple Finder in the normal mode. The nib has both; the running menu, and the
  reference capture, have neither.
- Empty Trash and Secure Empty Trash end in "…" while Finder is set to warn
  first, and have none otherwise. Both are off while the Trash is empty.
- Option turns: Close Window into Close All, Get Info into Show Inspector, Quick
  Look into Slideshow, Paste into Move Items Here, Select All into Deselect All,
  Open With into Always Open With, Arrange By into Sort By, Move to Trash into
  the silent form, Clean Up into Clean Up Selection. Library is in the Go menu
  only while Option is held.
- Titles follow the selection: "New Folder with Selection (^0 Items)" for two or
  more, else plain and off; Copy “x” / Copy ^0 Items; Paste Item / Paste ^0
  Items; Move Item Here / Move ^0 Items Here; Compress “x”; Quick Look “x”. In
  search results Show Original reads Show in Enclosing Folder.
- The Go menu's places have 16 px icons (`configureGoMenuIcons`).

### `ArrangeByMenu.nib`

| Arrange By | key | Sort By (Option) | key |
|---|---|---|---|
| Name, Kind | ⌃⌘1, 2 | None, line, Snap to Grid, line | ⌃⌥⌘0 |
| Application, Application Category | | Name, Kind | ⌃⌥⌘1, 2 |
| Date Last Opened, Added, Modified | ⌃⌘3, 4, 5 | Date Last Opened, Added, Modified | ⌃⌥⌘3, 4, 5 |
| Date Created, Size, Tags | —, ⌃⌘6, 7 | Date Created, Size, Tags | —, ⌃⌥⌘6, 7 |
| line, None | ⌃⌘0 | | |

`-[TNodeViewSettings groupBy]` (0x10001DD2D): None by default, **Kind for All My
Files**. `sortBy` (0x10001E3DF): Date Last Opened if nothing is stored.
[INFERRED] Application Category is only shown for applications.

### Groups

Kinds come from `GroupByKind.plist` (type to group): Folders, Images, PDF
Documents, Music, Movies, Presentations, Spreadsheets, Applications, Documents,
Source code, Fonts, Contacts, Mail Messages, System Preferences, Other
Documents; Other for the rest. Dates: Today, Yesterday, Previous 7 Days,
Previous 30 Days, Earlier, No Date. No Tags for untagged files.

### Context menus

`+[TContextMenu buildContextMenu…]` (0x10010973F) holds one table; each entry has
a mask of the places it is for (1 items, 2 background, 4 the Action button, 8
sidebar, 16/32 [INFERRED] smart folders and path bar, 64 tabs, 128 all tags).
Entries that do not apply are **left out**, not greyed. In order (mask):

New Folder with Selection (5), New Folder (2, 4), line, Open (61), Open With
(45), Show Original (5), Show in Enclosing Folder (40), Show Package Contents
(13), line, Move to Trash (5), line, Empty Trash (7), line, Eject (47), line, Get
Info (63), Compress (5), Burn (5), Duplicate (5), Make Alias (5), Quick Look (5),
Share (1), line, Copy (5), Cut (7), Paste (7), line, Change Desktop Background…
(14), View (2), Clean Up Selection / Clean Up, Clean Up By and Arrange By (2, 4),
Show View Options (7), line, search criteria (30), Save Search (4), sidebar name
(8), Remove from Sidebar (24), Add to Dock (24), line, Tags… (5), colours (141),
line, New Tab, Close Tab, Close Other Tabs, Move Tab to New Window (64).

There is no Rename. A folder's second entry is Open in New Tab, or Open in New
Window with the tabs preference off; Option swaps them.

### Status bar (`TStatusTextFldController`)

"0 items", "1 item", "^0 items"; "1 of 1 selected", "1 of ^0 selected", "^0 of ^1
selected"; ", ^1 available"; "More than ^0 items" and "^0 selected; more than ^1
found" when a search stopped at its limit; "Searching “scope”…" with nothing
found yet.

### Search

`default_smart.plist`: Kind is Any, This Mac, `SearchNameOnly` false: names **and
contents**. The window's title is "Searching “scope”" (FF31).

### View defaults

Icon view: icons 48 (16 to 512), grid spacing 100, text 12, labels below, icon
preview on (0x10002B7A6). List view: icons 16, text 12, sorted by name, relative
dates on, folder sizes off, icon preview on (0x10002DCD8). Sidebar 192 wide
(0x100078FD7). The status bar is off until it is switched on (0x10009E1E1), as is
the tab bar (0x10009A937). Tool bar: Back, flexible, view, arrange, Action, Share,
Tags, flexible, search (0x10007117D).

### Grouped views

- Arranging by Name makes a single group titled "Name" (`sub_100114088`, strings
  N220 to N227). A heading is 23 points high, its text has a white shadow one
  point below. The titles of the size groups are "Under ^0", "From ^0 to ^1" and
  "---"; their limits are under "Size groups" below.
- Cut is off for files unless a hidden preference (register 57) allows it:
  `validateCut:` (0x10010FA5F). The port's is `Advanced/AllowCut`.
- Clean Up is off while the view is grouped (0x100148201).

### Clipboard window (`TClipboardController`)

Title "Clipboard"; status "Clipboard contents: ^0" (CW1) with none, unknown,
picture, text, styled text, sound (CW3 to CW8) or "^0 / items" for files (CW9).

### The Go menu's pictures

[INFERRED] from the reference capture, by comparing it with CoreTypes'
pictures: `ToolbarDocumentsFolderIcon`, `ToolbarDesktopFolderIcon`,
`ToolbarDownloadsFolderIcon`, `ToolbarAppsFolderIcon`,
`ToolbarUtilitiesFolderIcon`, `HomeFolderIcon`, `AirDrop`, and `allMyFiles.icns`
of `myDocuments.cannedSearch`; `ToolbarLibraryFolderIcon` for Library by analogy.
Rows with a picture are 21 points apart, those without 19 [VERIFIED capture].

### How the port does it

- `OptionMenu` holds what Option turns an entry into. For the shell's menu bar
  `DBusMenuExporter` adds these properties to `com.canonical.dbusmenu`:
  `x-darwinism-option` (id, label, enabled, shortcut), `x-darwinism-when`
  ("option", "no-option") and `x-darwinism-no-quit` on the Finder menu.
- A grouped folder is listed by `ResultsModel`, fed from the folder's model;
  columns are grouped by `FinderModel` itself, which knows every open folder.
- "This Mac" searches the home folder and other mounted disks, not the system's
  files. Names are looked up on the disk each time; contents come from Baloo's
  index if it is on, else from small text files. A search stops at 4000 items.
- Not there: Back to My Mac.

### Size groups (`TSizeGroupManager`, 0x100326382)

**[VERIFIED]** The limits are powers of one hundred: 0, 100, 10 000, 1 000 000,
100 000 000 bytes and so on, largest group first. The first is "Under ^0"
(GV10), the others "From ^0 to ^1" (GV11). What has no size (a folder that has
not been measured) is in the last group, "---" (GV9).

### Path bar (`TBottomBarController`)

**[VERIFIED]** It shows the path of what is selected, the folder's own with
nothing selected (`updateSelection:forceUpdate:`, 0x1001D6624), and opens a
component on a **double** click (`setDoubleAction:`, 0x1001D6239). Its context
menu is the common one: the entries of the table above whose mask has 32, so
Open, Open With, Show in Enclosing Folder, Eject and Get Info.

### Tool bar items (`TToolbarController`)

**[VERIFIED]** Allowed, in the order of the Customize sheet (0x1001F4235): Back,
Path, Arrange, View, Action, Eject, Burn, Customize, Separator, Space, Flexible
Space, New Folder, Delete, Connect, Get Info, Search, Quick Look, Share, Edit
Tags. Default (0x10007117D): Back, flexible, View, Arrange, Action, Share, Edit
Tags, flexible, flexible, Search. Labels are TL8 to TL33, help tags TL_HELP_*.

### Grouping in columns

**[VERIFIED]** `setGlobalGroupingForAllColumns:` (0x1000FDB7F): every column is
grouped at once, down to `lastContainerColumn`.

### Burning (`TBurnController`, `Burn.nib`, `PBFNewMediaWindow.nib`)

**[VERIFIED]** File > "Burn “x” to Disc…" (BN50); a burn folder is burned from
its own banner ("Burn Folder", BN20, with a Burn button, BN7). With no disc in
the drive the panel "Burn Disc" says "To begin, insert a blank disc." and which
capacity is needed (BN30). Then the sheet: "Are you sure you want to burn the
contents of “^0” to a disc?" (BN21), BN22 below it, Disc Name, Burn Speed
(Maximum Possible first), Eject, Cancel, Burn; 488 by 274 points. An empty
folder asks BN33/BN34 first.

### AirDrop (`TAirDropLayoutController`)

**[VERIFIED]** Circles around "me" at the bottom, a third of the first radius
apart, twenty of them, fading in over the second 34 points (0x1001403E2). The
first radius is between 175 and 400 (0x100140830, 0x10014083E). Up to 5 people
stand on circles, more in rows. A person appears over 0.6 s through the scales
2.5, 1, 1.3, 1, 1.05, 1 at 0, 0.5, 0.6, 0.75, 0.85 and 1 (0x100144554). The words
are MR3, MR8, MR100, MR202 and MR203.

### How the port does these

- **Version** is the version of the package a program's `.desktop` file belongs
  to, asked of pacman, rpm or dpkg in the background, or what an AppImage says.
- **Tool bar pictures:** eject, delete and Get Info are SArtFile 157, 150 and
  153, told apart by what they show, **[INFERRED]**; burn and connect are
  Finder's own PDFs. The sheet's own size and spacing are AppKit's in 10.9 and
  were not read, **[UNKNOWN]**; the port's are its own.
- **Burning** is xorriso's work. A disc that is not blank is refused, so
  nothing on one can be lost. The strip above a burn folder is 26 points high,
  **[INFERRED]**.
- **AirDrop** speaks LocalSend's protocol, version 2, as Apple's needs its
  hardware and certificates. A peer is only talked to if its certificate is the
  one it announced; names of received files are reduced to a path below
  Downloads, and nothing there is written over. The shade of the circles is the
  port's, **[INFERRED]**: the colour is set outside `drawCircles`.

## Sidebar tags, services, servers (December 2026)

### Shortcut menus of the sidebar

**[VERIFIED]** `+[TContextMenu buildContextMenu…]` (0x10010973F) goes through one
table; bit 8 of an entry is the sidebar, 0x80 the column of all tags. Order in
the sidebar: Open, Open in New Tab (Open in New Window with Option), Show in
Enclosing Folder, Eject, Get Info, Rename “^0” (N169.6), Remove from Sidebar,
Delete Tag “^0”…, Add to Dock, the tag colours. The colours follow the table at
0x100391180: 0, 6, 7, 5, 2, 4, 3, 1 (No Color, Red, Orange, Yellow, Green, Blue,
Purple, Gray), drawn 17 points large. Deleting asks with TG13 to TG15; a name
already taken is PW38.

### Hiding a section

**[VERIFIED]** The headers are `NSOutlineView`'s text outline cells
(`_makeTextOutlineCell`): "Hide" or "Show" in the bold small system font, seen
while the pointer is over the header's row (`_addOutlineCellTrackingAreas`,
AppKit 0x16B8F1). Finder remembers `SidebarPlaces/Devices/Shared…DisclosedState`
and, spelled so, `SidebarTagsSctionDisclosedState`. The gap at its right is the
port's, **[INFERRED]**.

### Services

**[VERIFIED]** With nothing that fits: "No Services Apply", then "Services
Preferences…", which opens the services of the Keyboard pane
(`-[NSServicesMenuHandler _configureServicesMenu:]`, AppKit 0x7C83A4). In a
shortcut menu up to four services stand by themselves; from five on they are in
a submenu. Services for files in a new system: Set Desktop Picture (images),
Encode Selected Audio Files, Encode Selected Video Files, Folder Actions Setup
(AppleScript, not in the port).

### Connect to Server (`ConnectToWindow.nib`, `TConnectToWindowController`)

**[VERIFIED]** 501 by 267, not below 353 by 217, no zoom. From the top left:
label "Server Address:" in 11 points, a field of 376 by 22 at 20, the + button
and a pull-down of 45 with the recent-items picture; "Favorite Servers:", a
table of 461 by 132; help, Remove, Browse, Connect. The pull-down has "Recent
Servers", the servers and "Clear Recent Servers…", which asks MN3/MN4 unless
Option is held (0x1002CC7E0). + and Connect need a text (0x1001FF73F). Browse
opens Network. Something that is no address gives MN20/MN21; vnc goes to Screen
Sharing (0x1001FF837).

### How the port does these

- **Computers of the network** come from `avahi-browse` (`_smb._tcp`,
  `_afpovertcp._tcp`, `_sftp-ssh._tcp`, `_device-info._tcp`); it needs the avahi
  daemon. A click connects at once and asks for the volumes, where Mavericks
  first shows the computer in the window with "Connect As…".
- **Back to My Mac** stays greyed: the service no longer exists.
- **Add to Dock** starts `darwinism-keep-in-dock`, which tells the shell.
- **Encode** asks for the format in a panel and uses ffmpeg.
