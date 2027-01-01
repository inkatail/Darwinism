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
- Get Info, the desktop's menus, New Folder, View Options and names of two lines were compared with the recordings of 2027-01-01 (section "Windows and desktop from the recordings"). No reference for an ungrouped List view or Graphite (§6).
- View Options, the sheet that saves a search and Customize Toolbar follow the recording of 2027-01-01 14-43-39 (section "Panels and sheets from the recording").
- All My Files agrees with 10.9.5 captures in its four views (§12). The bars beside columns and lists are 10.9's only with `interface.scroll_bars = "always"`; the default here is overlay bars, where a Mac without a trackpad shows the others.
- Entries Mavericks never had (Run, Extract, Convert, New Terminal …) are optional (§8).

§12, read from the program itself, wins over the sections before it.

## 1. Evidence roots and integrity

Read-only installer:

- `/mnt/ziom2/re-workspace/Install OS X Mavericks.app`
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
| Global menus | `MenuBar.nib` (15 archived menus, 144 titled items), `Localizable.strings`; menu screenshots exist but need resized copies for visual inspection | `FinderWindow::buildActions`, `buildMenuBar`, `updateMenus`; `DesktopMenu.cpp` | Archived structure resolves several former unknowns. What the port has is in §8; alternate items and exact dynamic behavior remain open. |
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
separator; Show Clipboard. The port's window and desktop menus have distinct Undo/Redo actions and the plural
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
In the port, items without a backend are disabled and Trash shows only outside
the Mavericks look; alternate Go items remain open.

Window includes Minimize, Zoom, Cycle Through Windows, previous/next tab
variants, Move Tab to New Window, Merge All Windows and Bring All to Front.
Dynamic window entries
are a separate controller-owned section.

## 6. References

Fourteen `Finder-*` pictures: Home (icons), Cover Flow, Search, Network (columns), Get Info, Quick Look, Copy, Copy-Replace, Empty Trash, Eject Warning, Go to Folder, Connect to Server and two menus. None shows a plain list, context menus, View Options, the Sidebar and Advanced preferences, tabs under the pointer, small or large side bar pictures, or Graphite. Convert them to sRGB before comparing colors.

## 7. Order of work

1. Tool bar: backgrounds, remaining states, and the layout that depends on the state (§11).
2. Views: plain list, column preview, icon grid and Cover Flow, measured from their nibs, each with a comparison.
3. Panels: View Options, the kinds of Get Info, Quick Look, copying and conflicts.
4. Shared computers: how the picture for a model is chosen is **[UNKNOWN]**; keep the plain fallback.

## 8. Menus and Undo in the port

- Action ids are unique: `hideFinder` and `hideFiles` are two actions. Shortcuts: Hide Others Ctrl+Alt+H, New Smart Folder Ctrl+Alt+N, New Folder with Selection Ctrl+Meta+N, Connect to Server Ctrl+K, Toolbar Ctrl+Alt+T, Add to Sidebar Ctrl+Meta+T. The keys are the nib's, the mapping of the modifiers is the port's **[INFERRED]**.
- Entries 10.9 never had show only in looks other than Mavericks (`Theme::mavericks()`, a positive test, so an unknown look does not get the strict menus by accident).
- Undo and Redo have their own stacks for created, renamed, moved and trashed items; a new operation clears Redo, a failed step stays for another try. `QFileSystemModel` reports a rename in the window but not one made by another program.
- Hide and Show All act on minimized windows, since Wayland has no hidden state. For other programs it goes through wlr-foreign-toplevel.
- **Open:** undoing a move to another disk starts a new job and can lose the entry; deleting for good and Put Back do not clean up the history; Hide Others is untested with XWayland windows and with programs without an id; not every shortcut was checked.
- **Seen beside the references:** Go to Folder has title bar buttons and OK, the original none and Go; Connect to Server is 545×392 pt instead of 486×231; Show All is enabled with nothing hidden.

## 10. Tabs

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

Both captures contain exactly 48 native rows of tab artwork at y=178…225. At y=226 the Home capture immediately shows the Favorites/view header and Cover Flow immediately shows its content; there is no additional full-width tab row. The Fill images themselves contain the bottom edge pixels at rows 46/47. Therefore the verified steady-state strip is **24 pt**, not 25 pt.

### Steady-state rendering model — [INFERRED from the verified pixels]

An external clean-room compositor was fitted to both captures, without copying any artwork into git:

1. Tile the window-active-appropriate inactive-tab Fill from the tab strip origin as the background.
2. Use equal tab boundaries with a 5 pt left inset and 32 pt add-button reserve, rounding each boundary to the nearest whole point. At 1000 pt width this gives Home boundaries 5/326/647/968 and Cover Flow boundaries 5/246/487/727/968, matching the measured native positions after the 2× scale and window origin are applied.
3. Draw each center Fill from left-cap origin +11 pt to the next boundary. The first tab's artwork is offset 6 pt left (its cap is clipped at the window edge); subsequent tabs use their boundary directly. Draw the left cap for every tab and the right cap only for the final tab.
4. Put the 8×8 add mask at final-boundary +14 pt, y=8 pt.

With text and the add foreground excluded, this initial external model matched **96.4% of compared Home pixels exactly** and **95.2% of Cover Flow pixels exactly** (mean absolute errors 0.56 and 0.73 on the 0–255 scale). In the add-button region outside the plus mask it matched **98.1% exactly** (MAE 0.29). Generalization to other widths, window-inactive artwork, dark/Graphite appearances and interactive states remains **[INFERRED]** until tested.

### In the port

- Theme revision 42 brings 24 cap and fill pictures and the add mask, 26 files in `app-assets/finder/tabs/`. `TabBar` uses them only when all are there, in the light Mavericks look and with several tabs; otherwise it draws a 23 pt strip itself.
- The title's rectangle is shifted by 5.5 pt and 1 pt to agree with the references; titles are within 2 pixels.
- At 2x, 99.8 % of the pixels outside titles and plus equal the model above, and 94 % (Home) and 93 % (Cover Flow) of the whole strip equal the reference. The rest is the text and the plus, whose color is a placeholder.

### Still unknown — [UNKNOWN]

Close normal/hover/pressed placement and artwork composition, pulled tabs, overflow/scrolling, single-tab add-button behavior, the exact add-plus tint/emboss compositing, exact title colour/rasterization, the archived single-line view's relative placement/drawing order, inactive-window layout, and dark and Graphite tab variants are not established by the viewed references. They must not be guessed from the steady-state model. Toolbar resource evidence and its separate unknowns are recorded in §11. The current procedural fallbacks remain available when native assets are absent or their state is not covered.

## 11. Toolbar glyph resources and reference geometry

What the port uses of this is under "In the port" below.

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
put; Search also stays at the right. The original controller's layout algorithm, the reason
for the state-dependent positions, the outer-frame positions, and the rules at
other widths remain **[UNKNOWN]**. Archived NIB item widths are not automatically
painted widths and do not authorize changing `SegButton` geometry on their own.

### Compositing probes — [INFERRED, not recovered AppKit source]

A script estimated each row's background from a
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

### In the port

- Theme revision 43 brings ten pairs of masks and the Tags PDF, 22 files in `app-assets/finder/toolbar/`. `Glyph::paintToolbar()`, called only by `SegButton`, uses a mask when both densities are there and the look is light Mavericks; otherwise the old drawing stays. Quick Look, Path, New Item and Search have no mask yet.
- Corrections in x to agree with both references **[INFERRED]**: +1 pt for Icons and List, −1 pt for Cover Flow and Action, +0.5 pt for the drop-down arrow.
- Shape and place agree. Enabled glyphs are shaded (`shaded()` in `Glyphs.cpp`), over a 0.5 pt emboss. Read off captures **[INFERRED]**, not AppKit's formula: grey 104 at a glyph's top to 138 at its foot; the first three device rows under an upper edge at 31, 54 and 83 percent of that; one point at the left and right edges at 68 percent. Coverage of partly clear masks (Tags, Share) is raised to 1 − (1 − a)^1.5. Mean difference (0–255) of each glyph's area in the 1x All My Files capture: 5 to 8, Tags 11.
- The line between two raised buttons ends 2 pt before the frame at both ends **[VERIFIED, 2x Home capture]**.
- Title and tool bar are 55 pt high with the dark line at their foot **[VERIFIED, 1x and 2x captures]**.
- The shift of 56 pt between Home and Cover Flow is not built.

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

### All My Files

- **[VERIFIED]** New windows show it: `-[TBrowserWindowController defaultWindowTarget]`
  (0x100067DEA) falls back to `PfAF`.
- **[VERIFIED, captures]** It has view settings of its own: icons 64, arranged by
  kind, sorted by Date Last Opened with the newest first; the columns are Name, Kind
  and Date Last Opened. All four views can be chosen, the column view too.
- The port keeps these per place (`FinderWindow::viewDefaults`, `columnKey`); the
  header's menu and View Options change only the place's own columns.

### Selection, headings and the preview, from captures

**[VERIFIED]** in 1x captures of 10.9.5, unless marked.

- List: a selected file is a rounded bar, 12 from both sides among groups, that joins
  a selected neighbour's (`-[TListRowView selectionFrame]`). The header shows the
  current group's title instead of "Name"; that the next one pushes it out while
  scrolling is [INFERRED].
- Columns: 205 wide. The bar starts 1 from the left and ends 15 before the right edge.
  The first file is 3 below the heading's line (18 high rows); that this is so under
  every heading is [INFERRED].
- Icons, 64 among groups: cells 140 × 121, the picture 19 below the top.
- Preview (`ColumnPreview.nib`): it takes the width the columns leave. The facts are
  the lower 147, names right-aligned up to two fifths of the width.
- Cover Flow: half the height at first. The cover's square is 16 below the top; the
  name's line is 16 under it; a dim light comes from the middle of the lower edge. The
  divider is dragged by a grip of three lines; there is no scroller. The reflection, 0.37
  at the cover's foot and falling evenly, runs on behind the name.
- With bars that are always shown, every column has a strip of 15 at its right, without a knob
  when nothing scrolls, and at its foot a grip that drags the width: two lines at 5 and 9,
  7 high, 4 above the foot. Port: `ColumnScrollBar`, `ColumnGrip` in `Views.cpp`.
- A name shows its extension unless the file's own "Hide extension" is set (`InfoWindowNameView.nib`)
  and "Show all filename extensions" is off. Port: the attribute
  `user.darwinism.hide-extension`, set in Get Info and when a name is typed without it.
- Tags in the sidebar: tags without a colour that nobody chose are only under All Tags….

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

## Windows and desktop from the recordings (January 2027)

Recordings: `2027-01-01 02-16-32.mp4` and `02-03-06.mp4`, see [REFERENCES.md](REFERENCES.md).

- **Get Info:** sections, frames and texts are those of Finder's InfoWindow nibs **[VERIFIED]**; port `src/apps/finder/src/InfoWindow.cpp`. Names of a column end where the longest ends, starting at 14; values end at 253. The places Finder itself keeps (Home, Desktop …) have no name, tags or comments to change. It opens from Finder, from the desktop's menu and with Command-I.
- **Small controls** of Get Info, View Options and Preferences come from `PaneControls.h`, which lays out by the nib's frames.
- **Desktop menu** **[VERIFIED, recording]:** New Folder; Get Info; Change Desktop Background…; Clean Up, Clean Up By ▸; Sort By ▸ (None, Snap to Grid, then the orders); Show View Options. With "None" icons stay where they are put.
- **New Folder** appears where the menu was asked for, with its name open for typing.
- **Names** take two lines, the last with its middle left out; one line when the grid is at 25 or closer. Item info is `#b6d7ff`.
- **Desktop View Options** and **Quick Look** are Finder's own windows: `darwinism-finder --desktop-view-options`, `--quick-look`.
- **Saving a search** (`NavSaveSearch.nib`): name, place, and "Add To Sidebar".

## Speed (January 2027)

Of the port; measured on folders of 10,000 and trees of 200,000 files, optimised build.

- Each file is asked once for what it is sorted by (`SortKey` in `Models.h`), and again only when the file system's model reports a change. Sorting 10,000 files by name fell from 8.4 s to 0.09 s, by kind from 6.7 s to 0.1 s; the order is the same as before.
- Walks through folders use `FolderReader`, which takes folder and link from the directory itself and asks the disk about a file only for its size, dates or tags. Names of 200,000 files take 0.15 s, so there is **no index of names**.
- `Volumes` listens to `/dev` and `/proc/self/mountinfo` and asks `lsblk` and `gio` only then, and every 30 s, instead of every 2.5 s. The first window no longer waits half a second for `gio`.
- Words inside files: `darwinism-search-contents` asks Baloo only while Baloo runs; its index stays on the disk after it is switched off and would hide newer files. Otherwise text files are read, 4 s at most. PDF and office documents are then not searched: Baloo is needed for those.

## A window opens [VERIFIED]
- **Out of its icon** (`-[TBrowserWindowController showOnOpen:]` 0x1000a21c5, `sub_1000D4202`): a window opened from an item (a browser's or the desktop's) grows from the item's picture to its frame, without transparency. Time: 150 ms, and 120 ms × clamp((d − 1700) / 4000, 0, 1), d the sum of the four corners' ways in points. Each side of the rectangle follows ½ − ½cos(πt) (`sub_1000D4C6B`; the window server warps the window, 0x1000d4d54).
- **Back into it** (`close` 0x1000d5ca7) the same way, unless the window was closed without its close action.
- Get Info does it too (`showInfoWindowForInfoNodes:spawnOriginDelegate:zoomFrom:` 0x10015dd9b), also for an item's clipping.
- **Without an item** (⌘N, the Dock, a Go menu place) it is there at once: `makeKeyAndOrderFront:` only, and AppKit animates no such window ([APPKIT_FACTS](APPKIT_FACTS.md#windows-opening)).
- Defaults: `DisableAllAnimations` (off), `AnimateWindowZoom`, `AnimateInfoPanes`, `AnimateSnapToGrid` (on), `FXEnableSlowAnimation` (with Shift ten times as slow). Table at 0x1000093a4.
- Port: the effects `pop` and `return` in `src/compositor/open-close/`, theme `[animation.window_open] from_icon_ms`. Finder (`WindowOrigin.cpp`) and the desktop (`DesktopIcons.qml`) name the icon's place with `themed-open-close/open-from` just before. **Differs:** the window goes back to where the icon was, not to where it is now; slow motion with Shift is missing.

## Get Info's sections [VERIFIED]
- `-[TInfoWindowViewController setExpanded:]` 0x10012744a, `setFrameHeight:` 0x10017508c: only the section's height moves, in 0.15 s, and the window with it; the contents are there from the start and go at the end (`animationDidStop:finished:` 0x1001768ff). The curve is the animator's own [INFERRED: ease-in-ease-out].
- Port: `InfoDialog::Slice` in `InfoWindow.cpp`.

## Return and Enter [VERIFIED]
- On the desktop both (characters 13 and 3) start renaming (`-[TDesktopViewController keyDown:]` 0x10033bb55), as in a browser. Opening is ⌘O and ⌘↓. Arrow keys pick the next icon.

## Where a search looks [VERIFIED]
- `sub_1001D56A8` reads the scope from Preferences, Advanced: This Mac unless changed (`FileUtil::searchScopePreference()`).

## Clean Up [VERIFIED]
- `cmdCleanUp:` 0x1002e7971: each icon goes to the nearest free cell (0x1000cc544) in 0.25 s, ease-in-ease-out. Snap to Grid moves them the same way. No order is ticked at first.

## Panels and sheets from the recording

Recording `2027-01-01 14-43-39`, 1x, and the nibs named.

- **View Options' place [VERIFIED, nib and recording]:** `ViewOptionsWindow.nib` has its lower left corner at 736, 310 with no struts (`NSWTFlags` bits 19 to 24 are 0), so AppKit keeps the numbers on a screen of any size and only moves the window to where it shows (`_NXPositionWindowOnScreen` 0x3fcfc). On 1280x800 that is x 736, its top at the menu bar. Port: `opensAt` in `WindowOrigin.cpp`, the compositor's `program-rules/open-at`. Changing the folder opens the port's panel anew, so one that was moved goes back there.
- **Save Search [VERIFIED nib and strings; the sheet's message INFERRED]:** a sheet of the window with "Specify a name and location for your Smart Folder", and "Add To Sidebar" from `NavSaveSearch.nib`. Port: `FilePanel::execAsSheet`.
- **The tool bar's menu [VERIFIED, `+[NSToolbarView defaultMenu]` 0x7671ea and recording]:** Icon and Text, Icon Only, Text Only, Hide Toolbar; line; Customize Toolbar…, no shortcuts. Remove Item over an item only **[INFERRED]**.
- **Customize Toolbar [VERIFIED, recording; fonts and order `NSToolbarConfigPanel.nib`]:** 632 wide; it slides flat (the bending is off while the tool bar is customized). Two rows, nothing grey: Back, Path, Arrange, View, Action, Eject, Burn, Space, Flexible Space; New Folder, Delete, Connect, Get Info, Search, Quick Look, Share, Edit Tags. Customize and Separator are allowed items but not offered. Headings and "Show" are bold 13, names 11. Names stand under the default set too.
- Not compared with the port yet: the menus of the side bar's places, disks and tags, All Tags in columns, Open With and its Choose Application panel, all of which the recording shows.
