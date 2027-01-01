# Finder Preferences — Mavericks 10.9.5 REA

Clean-room notes for the Finder Preferences window. No Apple artwork is stored
in git. The Finder executable's `__TEXT` is a protected segment (`flags 0x8`);
since December 2026 it is read in IDA. Its addresses below are of the x86_64 slice.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). The panes, their defaults and the spring delay follow the code.

- Between panes the old one goes, the window takes the new one's height along AppKit's resize curve, and only then the new pane appears `[VERIFIED]` (`selectPaneAtIndex:` @0x1001c14ac; time in [APPKIT_FACTS](APPKIT_FACTS.md)).
- The black-framed box of the Sidebar pane is not checked.
- No capture of the Sidebar pane or of Advanced was found.
- `[INFERRED]` Colour menu on a tag's dot, "Keep" giving the new name with the old
  extension, and the order in which a tag's box changes.
- Back to My Mac is listed but greyed: the service no longer exists. Bonjour
  computers needs `avahi-browse`.

## Sources

| Source | Used for |
|---|---|
| `English.lproj/PreferencesWindow.nib` (SHA-256 `295e42b7…276c`) | frames, titles, fonts, wiring |
| `TagsPrefCellView.nib` | Tags table cell |
| `English.lproj/Localizable.strings` | `TG*`, `SD8.*` strings |
| `CoreUI` 10.9.5 image table | toolbar icon names to icon codes |
| `CoreTypes.bundle` ICNS, `PrefToolbarTagsIcon_32*.png` | toolbar icons |
| TidBITS, `Finder-prefs-tabs.jpg` (355×448, 1×, kept outside git) | General pane pixels |
| OS X Daily, `yet-another-tag-hiding-option-mac-os-x.jpg` (kept outside git) | tag check box states beside the sidebar |
| `ArtFile.bin` | slider thumb and ticks, small check boxes |
| TidBITS, 14 Nov 2013, `Finder-tag-preferences.png` (357×523, 1×, kept outside git) | Tags pane and chrome pixels |

## Window and toolbar

- `[VERIFIED — nib]` `TPreferencesWindow`, style mask 3 (titled + closable; not
  miniaturizable, not resizable), title "Finder Preferences".
- `[VERIFIED — capture]` The title stays "Finder Preferences" on a selected pane;
  it does not change to the pane's name.
- `[VERIFIED — nib]` Default order: General, Tags, Sidebar, Advanced. Icon and
  label, regular size, no customization, baseline separator on.
- `[VERIFIED — nib]` Every pane view is 355 pt wide. Heights: General 370,
  Tags 443, Sidebar 528, Advanced 189.
- `[VERIFIED — capture]` Title bar + toolbar is 78 pt, its last row `#696969`;
  the pane is `#ededed`. The chrome runs `#e8e8e8` to `#b0b0b0`.
- `[VERIFIED — capture]` Items are contiguous. The selected Tags item spans 42 pt.
  `[INFERRED]` width = max(32, label width rounded up) + 10, first item at x = 4:
  this puts all four icons and labels on the captures' pixels.
- `[VERIFIED — capture]` The selected item is a darkening that is zero at the top
  and bottom and strongest near y = 50, with darker edge columns.

### Icons

CoreUI's map row is `(type, value)`; type 2 is an icon-services code.

| Item | Image | Code | File |
|---|---|---|---|
| General | `image.PreferencesGeneral` / `GeneralPreferences` | `gnrl` | `General.icns` |
| Tags | — | — | `PrefToolbarTagsIcon_32.png`, `@2x` |
| Sidebar | `image.SidebarPreferences` | `sdbp` | `SidebarPrefs.icns` |
| Advanced | `image.Advanced` / `AdvancedPreferences` | `tbav` | `ToolbarAdvanced.icns` |

The codes are `[VERIFIED — CoreUI]`; use of these pictures in Finder is
`[VERIFIED — capture]`. The nib itself only holds the `NSActionTemplate`
placeholder for the first three.

## Panes `[VERIFIED — nib]`

AppKit frames, origin bottom left: `x, y, w, h`. 13 pt unless noted.

### General (355×370)

| Control | Frame |
|---|---|
| Show these items on the desktop: | 27, 333, 219, 17 |
| Hard disks | 48, 309, 90, 18 |
| External disks | 48, 289, 111, 18 |
| CDs, DVDs, and iPods | 48, 269, 160, 18 |
| Connected servers | 48, 249, 139, 18 |
| New Finder windows show: | 27, 209, 194, 17 |
| pop-up | 48, 180, 259, 26 |
| Open folders in tabs instead of new windows | 28, 146, 304, 18 |
| Spring-loaded folders and windows | 28, 102, 247, 18 |
| Delay: | 47, 83, 43, 17 |
| slider, 0–6, 7 ticks, tick values only | 93, 71, 213, 26 |
| Short / Medium / Long (11 pt) | 87 / 182 / 279, 57, 33 / 47 / 31, 14 |
| Press the space bar to open immediately. (11 pt) | 47, 35, 228, 14 |

Pop-up: startup disk (blank in the nib, filled in at run time), —, Computer, —,
Home, Desktop, Documents, —, All My Files, —, Other…

### Advanced (355×189)

| Control | Frame |
|---|---|
| Show all filename extensions | 26, 153, 205, 18 |
| Show warning before changing an extension | 26, 129, 302, 18 |
| Show warning before emptying the Trash | 26, 105, 282, 18 |
| Empty Trash securely | 26, 81, 157, 18 |
| When performing a search: | 25, 48, 175, 17 |
| pop-up | 45, 16, 272, 26 |

Pop-up: Search This Mac, Search the Current Folder, Use the Previous Search Scope.

### Sidebar (355×528)

Label "Show these items in the sidebar:" at 25, 491, 210, 17. `TSidebarPrefsBG` at
20, 20, 315, 469 holds everything else: categories are 11 pt bold at x = 17, items
11 pt at x = 16, 281×18, 20 pt apart. From the top: FAVORITES (449): All My Files
429, AirDrop, Applications, Desktop, Documents, Downloads, Movies, Music,
Pictures, Home 249; SHARED (222): Back to My Mac 202, Connected servers, Bonjour
computers 162; DEVICES (135): Computer 115, Hard disks, External disks, CDs, DVDs,
and iPods 55; TAGS (28): Recent Tags 8. Hard disks, External disks and CDs carry
cell flag `0x1000000` (allows mixed state).

### Tags (355×443)

Label at 26, 406; table at 20, 132, 315, 272; 11 pt note at 25, 95, 303, 28;
favorites box at 55, 18, 250, 71. Cell: colour well 7, 7, 14, 14; name x = 26,
13 pt; check box 14×14 at 215 of 240, right-aligned. The favorites view is one row
of at most 7. Actions: `singleClickTableRow:`, `renameTag:`,
`changeItemSidebarVisibility:`.

`[VERIFIED — capture]` Rows are 20 pt, white and `#f3f6fa`; table edge `#bebebe`
with `#8e8e8e` on top; box fill `#f2f2f2`, edge `#999999`, soft shadow below;
greyed "Tags…"; caption "Favorite Tags" (`TG4`), replacing the nib's "Favorites".

`[VERIFIED — capture]` A tag's box is checked, clear or mixed (–). The sidebar beside
it lists the checked and the mixed tags, not the clear ones, and ends with "All
Tags…" (`SD10`). `[INFERRED]` Mixed means "as a recent tag".

`[VERIFIED — capture]` A renamed tag keeps its colour, and a tag without one is an
empty ring (`#aeaeae`). `[VERIFIED — strings]` `TG_DEFAULT_1–3` are Work, Home and
Important. Fill and edge of the seven colours:

| Red | Orange | Yellow | Green | Blue | Purple | Gray |
|---|---|---|---|---|---|---|
| `#fa8a8c` `#d57273` | `#fcc551` `#fa9f3d` | `#feed4c` `#e7d243` | `#c2ec49` `#a9ce46` | `#9ad4fc` `#76a8ce` | `#e8b7fc` `#d580fa` | `#c8c8c8` `#a6a6a6` |

## Measured on the captures

- Selected item, black alpha at its middle: 0.46 in the outer column, 0.25 in the
  next, 0.16 inside; linear to zero at top and bottom.
- Slider: track 3 pt in from the frame, ticks 32 pt apart and 4 pt tall, thumb
  `sliders-*-regular-south-thumb` (19×22). Medium is the middle tick.
- "Medium" starts at x = 178, not the nib's 184: it is centred on its tick.
- An unchecked small box is ArtFile's *clear* picture; the *blue* "off" one is not used.
- Extension alerts: `RN8`, `RN9`, `RN12`, `RN14`; buttons `RN19`–`RN22`, `RN30`.

## Controller code

`[VERIFIED — IDA]`

- **Spring delay**: the seven ticks 0–6 are `167 + 167 tick` ms: 167, 334, 501, 668,
  835, 1002, 1169 (0x1000ca4a0, 0x10022d24e, 0x1001c11ee). Default 668, on. Stored for all
  programs as `com.apple.springing.delay` = `(ms - 167) / 1002`, with
  `com.apple.springing.enabled`; a change is announced as
  `com.apple.springing.prefchanged`. The slider is off while springing is. The folder
  blinks every 0.084 s before it opens.
- **Defaults** (`sub_1000093A4`, table 0x1005BBDF0):

  | On | Off |
  |---|---|
  | hard disks, external disks and removable media on the desktop | connected servers on the desktop |
  | warn before changing an extension, warn before emptying the Trash | show all extensions, empty securely |
  | folders open in tabs, spring loading, sounds, sidebar and all its sections open | tab bar, path bar, status bar, path in the title, hidden files, Quit in the menu |

  New windows open All My Files (`PfAF`, `defaultWindowTarget` 0x100067DEA). Search looks in This Mac
  (`SCev`; `SCcf` is the current folder, `SCsp` the previous scope). The last pane is
  remembered; General at first.
- **Pane change** (0x1001c14ac): the old view goes, the window grows or shrinks with its
  top edge in place, then the new view appears. Time and curve are AppKit's, see
  [shared facts](APPKIT_FACTS.md). The first time the window opens 10 pt from the left
  and the top of the visible screen (0x1001bf870).
- **Sidebar pane**: `TSidebarPrefsBG` (0x1001c3f2a) is a 1 pt black frame filled with
  `sourceListBackgroundColor`, and is drawn again when the window's key state changes.
  An item has a 16 pt icon, 4 pt from the check box and 4 pt before the name
  (0x1001c42cf, 0x1001c44e0), drawn as the sidebar draws its own.
- **A tag's box** (0x1001c57f0) is on, off or mixed.

## In Darwinism

`src/apps/finder/src/Preferences.cpp`, for the Mavericks look only. Others keep the
older window in `Panels.cpp`, with the options Mavericks never had.

| Setting | Key |
|---|---|
| desktop items | `General/ShowHardDisksOnDesktop`, `ShowExternalDisksOnDesktop`, `ShowRemovableMediaOnDesktop`, `ShowServersOnDesktop` |
| new windows | `General/NewWindowPath`: a path, `computer:` or `recents:` |
| spring delay | `General/SpringDelay`, `SpringLoading`: the seven ticks above |
| tags | `Tags/List` (`colour:name`), `Tags/Favorites`, `Sidebar/Tags`, `Sidebar/ShowTags` |
| devices | `Sidebar/ShowComputer`, `ShowRootDisk`, `ShowExternal`, `ShowRemovableMedia` |
| Advanced | `Advanced/ShowExtensions`, `WarnExtensionChange`, `WarnEmptyTrash`, `EmptyTrashSecurely`, `SearchScope` |

Desktop items are `.desktop` files marked `X-Darwinism-Volume=`; only marked files are
ever removed. "Empty Trash securely" overwrites each file once; it can't reach older
copies on flash storage, copy-on-write file systems or snapshots, and it leaves files
with another hard link alone. The Dock's own Empty Trash doesn't read this setting.
