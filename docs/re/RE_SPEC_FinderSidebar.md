# Finder sidebar — Mavericks 10.9.5 REA

Scope: clean-room verification of the Finder sidebar artwork and General's
Sidebar icon size setting. Most evidence below comes from AppKit,
Finder/CoreTypes resources and the reference screenshot. The Finder executable
is encrypted on disk and is read in IDA since December 2026: see "The code".

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Row and icon sizes, artwork, Eject and the icons of other computers (by their model, `ComputerKind.h`) are built and tested.

- Not built: hover and pressed pictures of Eject (entries 259 and 260, small ones 261 to 264).
- [UNKNOWN] Whether Trash has a side bar picture. There is no `SidebarTrash.icns`; without one the Finder draws the ordinary icon as a template.
- Only Eject at the Medium size was compared with a reference; Small and Large come from the code.
- After importing a theme again, restart the Finder: its pictures are cached by path.

## Sources

- Essentials payload extracted outside git to
  `/mnt/ziom2/re-workspace/mavericks/finder-rea/`.
- `CoreTypes.bundle/Contents/Resources/Sidebar*.icns`, `TrashIcon.icns`,
  `FullTrashIcon.icns`, `StatusBarTrashIcon.icns`, `EjectMediaIcon.icns`.
- `Finder.app/Contents/Resources/English.lproj/Sidebar.nib`, SHA-256
  `381f380675480ad0504bfb6509102400ac9b52a4f9e9bc768625f05b6aecde6f`.
- AppKit 1265.21 disassembly, SHA-256
  `d15fb07fd24e45437384563b7e7b3aaa34ff367a8fde35fb2cea12ac002f2d40`.
- Reference: `mavericks-screenshots/10-9-Mavericks-Finder-Home.png` (read-only).

## Sidebar icon size [VERIFIED — AppKit disassembly]

`-[NSTableView effectiveRowSizeStyle]` at `0xe1fab` reads
`NSTableViewDefaultSizeMode`. At `0xe2026`–`0xe2037` it accepts only integer
values 1, 2 and 3; every other value falls back to 2. The default is also 2.

`-[NSTableView _updateForSizeModeChange]` at `0x10b096` writes these row
heights to `_rowHeight` at `0x10b1c5`–`0x10b1cc`:

| Mode | General label | Row height | Immediate constant |
|---|---|---:|---:|
| 1 | Small | 20 px | `0x4034000000000000` at `0x10b1bb` |
| 2 | Medium | 24 px | `0x4038000000000000` at `0x10b149` |
| 3 | Large | 34 px | `0x4041000000000000` at `0x10b17f` |

`-[NSTableView _defaultRowSizeStyleChanged:]` at `0x6dac21` invalidates the
cached default and updates only views whose own `rowSizeStyle` is `-1`.
`Sidebar.nib` object UID 10 is a `TSidebarView`/`NSOutlineView` with
`NSRowHeight = 17.0` as its design-time value and no explicit row-size-style
key; the runtime default therefore applies. The nib also records source-list
selection style 1 and indentation 9.0 as design-time values.

`-[NSTableView setRowSizeStyle:]` at `0x10af25` registers for the distributed
notification `AppleSideBarDefaultIconSizeChanged` at `0x10afd5`, confirming the
live-update path used by General.

`-[NSTableCellView _imageViewFrame]` at `0x8ce503` independently gives the
vertical padding: 2 pt for style 1, 3 pt for style 2 and 1 pt for style 3
(constants at `0xa3f090`, `0xa3f358`, `0xa3f078`; the multiplier is -2 at
`0xa3f060`). Thus 20−2×2=16, 24−2×3=18 and 34−2×1=32 pt image frames.
`-[NSImageTextFieldCell imageSize]` at `0x335fba` reads the table at `0xa4ef80`:
`16, 16, 18, 32` for styles 0–3. Its `_currentFontSize` at `0x33bca7` reads
`11, 11, 13, 13` from `0xa4ef60`; `NSTableCellView _updateFont` at `0x14aa5d`
likewise uses 11 pt for Small and 13 pt for Medium/Large. Large must therefore
not inherit the port's old interpolated 17 px font.

## Native artwork sizes [VERIFIED — ICNS chunks and Finder PNG resources]

Every inspected `Sidebar*.icns` contains three distinct PNG representations,
not merely three copies of one scale:

| ICNS chunk | Pixel dimensions | Meaning at 2x |
|---|---:|---:|
| `ic11` | 32×32 | 16 pt artwork |
| `icsB` | 36×36 | 18 pt artwork |
| `ic12` | 64×64 | 32 pt artwork |

The shapes are separately drawn: for example All My Files has different line
weights and tray proportions in all three chunks. Finder additionally ships
`AirDrop-radarSweep 16.png`, `... 18.png`, `... 32.png` and their `@2x`
variants, plus corresponding sidebar outer-circle resources. This independently
corroborates the 16/18/32 pt size series.

[VERIFIED — logical point sizes and placement] The chunk dimensions are retina
pixels, so the three General modes use 16, 18 and 32 pt icons respectively. In
the 2x reference, Medium rows have a 48 px pitch (24 pt), and the native 36×36
`icsB` image is placed at y = row top + 6 px (3 pt), exactly centred. For All My
Files, AirDrop, Applications, Desktop, Documents, Downloads, Internal Disk,
Optical Disk and Time Machine, the reference dark-pixel bounding boxes equal the
native `icsB` alpha bounding boxes after that placement. Examples: All My Files
native alpha `(2,2)–(34,34)` appears at `(152,276)–(184,308)`; AirDrop native
`(0,0)–(36,36)` appears at `(150,322)–(186,358)`. Reference darkness correlates
with native alpha at offset zero at 0.993–0.995. Small and Large therefore use
20/16 and 34/32 row/icon sizes, centred at 2 pt and 1 pt vertical padding.

Examples of source hashes:

- `SidebarAllMyFiles.icns`:
  `64d249dad67b0df9baa30f789d2c25a2a9496d67a4ae0b8ea4fc09c19715aa5d`.
- `SidebarRecents.icns`:
  `a71749711da8abf16750f4a2f1170aea8a39c3169a115760150c2c92882fc6c5`.
- `SidebarAirDrop.icns`:
  `708979c9469dfdd89641fd8ef113859154f3861d0c9405b35fe6f972ae376205`.

## Artwork identification [VERIFIED — native resources + reference pixels]

These rows are directly visible in the reference and match the named resources:

| Sidebar row | Mavericks resource | Observed shape / match |
|---|---|---|
| All My Files | `SidebarAllMyFiles.icns` | stack of documents and tray; **not** a clock |
| AirDrop | `SidebarAirDrop.icns` | parachute |
| Applications | `SidebarApplicationsFolder.icns` | crossed pencil/ruler/A |
| Desktop | `SidebarDesktopFolder.icns` | desktop screen |
| Documents | `SidebarDocumentsFolder.icns` | overlapping documents |
| Downloads | `SidebarDownloadsFolder.icns` | downward arrow |
| Internal root disk | `SidebarInternalDisk.icns` | internal hard disk |
| Remote Disc / optical | `SidebarOpticalDisk.icns` | optical disc |
| Time Machine | `SidebarTimeMachine.icns` | disk with clock arrow |
| Shared row 1 | `SidebarMacMini.icns` | best full-canvas RGB MAE 1.27 at `(150,814)` |
| Shared row 2 | `SidebarLaptop.icns` | MAE 1.84 at `(150,862)` |
| Shared row 3 | `SidebariMac.icns` | MAE 1.65 at `(150,910)` |
| Shared row 4 | `SidebarLaptop.icns` | MAE 1.89 at `(150,958)` |

The Shared matches are distinct from the alternatives: generic `SidebarNetwork`
scores about 27, TimeCapsule about 8 for Shared row 1, and Display about 18 for
Shared row 3. Thus the reference uses model-specific artwork, not one generic network
icon. The current generic GVFS→`SbNetwork` mapping does **not** reproduce these
rows [VERIFIED — source inspection + pixel comparison]. Finder's actual model
detection/selection algorithm remains [UNKNOWN]; the reference hostnames must
not be hardcoded as a substitute.

`SidebarRecents.icns` is verified as a clock resource, but Recents is not a row
in this reference. Music, Movies, Pictures and Home are also absent from its
sidebar, so this screenshot does not verify their row mappings. Exact selection
of PC, iPhone, external/removable/server-drive and generic-network resources is
likewise not established by this image [UNKNOWN].

## Normal and selected artwork [VERIFIED — nested ICNS chunks + reference pixels]

The outer `ic11`/`icsB`/`ic12` images are black alpha templates. The nested
`sbpp` chunk is a chunk sequence containing a second set of those images: the
actual normal sidebar artwork, already tinted with Mavericks' vertical grey
gradient and white emboss. Comparing the reference at the verified placement
with `sbpp/icsB` shows the same shapes, alpha and gradient. It is not a claim of
pixel-identical colour: in the current offscreen comparison, opaque-pixel RGB
MAE against the reference is 2.39 for All My Files, 1.44 for Applications,
2.66 for Desktop, 2.28 for Documents and 1.03 for Downloads (channel levels out
of 255). The same render differs from the native files by less than 0.07 MAE.
The small residual may include display-profile conversion and rasterisation
[INFERRED]; its exact cause has not been isolated. The **pre-fix** port ignored
`sbpp` and drew the outer black template unchanged in light mode, losing the
grey colour and emboss.

A user-supplied pre-rebuild screenshot independently shows the old symptoms:
All My Files as a clock, Applications as a single A, and very dark/monochrome
Downloads and other icons. The reference and the current clean extraction show
the document stack, crossed tools and grey gradient instead. The current outer
templates also contain the stack/crossed-tools shapes, so the old single-A and
clock cannot be explained merely by choosing the outer template; the historical
mapping-or-import cause is [UNKNOWN]. That old screenshot does not test the
current code or the current live installation.

The outer `slct` chunk contains the black template set (for the inspected All
My Files and Downloads files its PNGs duplicate the outer template), suitable
for generating the selected white treatment. Exact Finder selected-state
compositing remains [INFERRED] from that template and the reference's normal
state; no selected-sidebar reference screenshot was available.

## Eject button [VERIFIED — CoreUI/AppKit disassembly + exact reference pixels]

The sidebar eject glyph is **not** `EjectMediaIcon.icns`. CoreUI's image-name
array (`_CUIGetImageConstantKeysArray`, `0x1bc3`) assigns map IDs 491–498 to
`image.NavEjectButton.normal`, `normalSelected`, `pressed`, `rollover` and the
four `small` variants. `CUIGetImageIDForMapID` at `0x1a99` reads the shared-art
image ID from `kCUIImageEntries` (`0xc5a50`, 16 bytes per entry).
`CUISharedArtReaderGetImageHeader` at `0x5057f` subtracts `0x4e20` from that ID
and indexes the SArtFile entry-offset table. This gives a direct, static
name-to-artwork mapping:

| AppKit image name | CoreUI image ID | SArtFile entry | Logical size |
|---|---:|---:|---:|
| `NSNavEjectButton.normal` | `0x4f21` | 257 | 18×18 pt |
| `NSNavEjectButton.normalSelected` | `0x4f22` | 258 | 18×18 pt |
| `NSNavEjectButton.pressed` | `0x4f23` | 259 | 18×18 pt |
| `NSNavEjectButton.rollover` | `0x4f24` | 260 | 18×18 pt |
| `NSNavEjectButton.small.normal` | `0x4f25` | 261 | 17×17 pt |
| `NSNavEjectButton.small.normalSelected` | `0x4f26` | 262 | 17×17 pt |
| `NSNavEjectButton.small.pressed` | `0x4f27` | 263 | 17×17 pt |
| `NSNavEjectButton.small.rollover` | `0x4f28` | 264 | 17×17 pt |

`-[NSNavCell _imageForEjectType:]` at `0x878120` uses the regular names;
`-[NSNavBrowserCell _imageForEjectType:]` at `0x5ad50e` uses the small names.
`-[NSNavCell setHighlighted:]` at `0x87822e` changes the button image to type 1
(`normalSelected`). `-[NSNavCell ejectButtonFrameForCellFrame:]` at `0x8781b4`
uses the image's width and adds the verified `-3.0` constant at `0xa3f600` to
the right-edge calculation; the returned button frame retains the cell's
height.

For comparison, `image.EjectMedia` and `image.IconEjectMedia` are kind-2 entries
with creator `ceje`, not the NavEject shared-art series. `image.ToolbarEjectMedia`
points to SArtFile entry 157, also a different drawing. Neither is the sidebar
button's source.

The 2x Finder reference provides an exact pixel check. SArtFile entry 257's
36×36 Retina image, composited over the row background at canvas origin
`(328,712)`, reproduces every tested reference pixel exactly (mean/max absolute
difference 0). Its black alpha-166 interior over `(218,223,230)` produces the
reference's `(76,78,80)`. The Time Machine row starts at y=706 and its main
18 pt icon canvas is at `(150,712)`, so Eject uses the same vertically centred
18 pt canvas, not the port's old fixed 16×16 box. The reference canvas's right
edge and AppKit's -3 pt cell margin imply an 8 pt cell-frame inset from the
sidebar's right edge.

Small and Large reference screenshots are unavailable. The Finder's own cell
gives the button the same 16 pt frame at every size (see "The code") [VERIFIED].
NSNavCell sizes the button from the regular
image independently of table row height, so the port keeps the regular 18 pt
Eject canvas centred in all three row modes rather than inventing 16/32 pt
variants. The native `normalSelected` mapping is verified; no selected-sidebar
reference screenshot was available for an additional visual comparison.

## Confirmed port discrepancies fixed by this change [VERIFIED — original source inspection]

These were the discrepancies in the port before the fix; the implementation and
verification results are recorded below.

- `Glyphs.cpp::sidebarArt()` mapped `SbRecents` to `recents` even when the
  Mavericks row is labelled All My Files; no `allmyfiles` mapping exists.
- `SbDrive` and `SbRemovable` both map to `harddisk`, but the extractor has no
  `harddisk` output. `SbNetwork` maps to nonexistent `server` instead of an
  extracted resource; `SbPhone` maps to nonexistent `phone`.
- `SIDEBAR_ICNS` names nonexistent `SidebarTrash.icns`; the payload instead has
  `TrashIcon.icns`, `FullTrashIcon.icns` and `StatusBarTrashIcon.icns`.
- The extractor reduces everything to one 16 px/32 px pair from the outer
  `ic11`, ignoring the native `icsB` and `ic12` artwork and the pre-tinted
  `sbpp` set. `paintSidebar()` then draws that pair at
  `box.width() * 20/18`, so Medium does not use the native 18 pt drawing and
  Large cannot use the native 32 pt drawing.
- In light mode `sidebarImage()` returns the outer black template unchanged;
  the passed `sidebarIcon` colour and `sidebarEmboss` are not used on the image
  path. This is visibly darker than the reference's `sbpp` artwork.
- The old row heights were derived as `iconSize + 6`, producing 22/24/30 rather
  than AppKit's verified 20/24/34.
- The old Large mapping was 24 px; the verified native resource series is 32 px.
- Eject used the detailed `EjectMediaIcon.icns` in a fixed 16×16 box at
  `r.right()-25`; Medium instead uses SArtFile 257's regular 18×18 canvas at
  the same Y as the row's main icon and the NSNavCell right-margin geometry.

## Implementation and verification

- `make_app_assets.py` copies SArtFile 257/258 at both native densities as the
  size-specific normal, template and selected Eject pairs. `EjectMediaIcon.icns`
  remains only the old 16 px legacy pair for older designs and pre-revision-41
  imports; it never overwrites the size-specific Mavericks artwork.
  `make_theme.py` passes the decoded artwork directory and `needed-files.txt`
  lists both verified sources.
- Finder uses 16/18/32 px main icons in 20/24/34 px rows and 11/13/13 px fonts
  only when `usesMavericksSidebar()` is true. Eject becomes a centred regular
  18 pt canvas with native normal/selected images and a 21 pt hit rectangle
  (18 pt image plus the verified 3 pt trailing cell margin). The text reserve is
  30 pt, leaving a 1 pt gap before the canvas. Snow Leopard, Mountain Lion and
  Mojave retain their old QSettings icon size, row/font metrics, mappings,
  20/18 image scaling, geometry and legacy artwork transforms. Missing files
  still use the legacy/procedural fallbacks.
- A clean extraction wrote 344 files: 336 non-Eject size-specific/legacy files,
  two unchanged legacy Eject files and six size-specific Eject files. The six
  native outputs' SHA-256 values equal their SArtFile sources; both legacy
  outputs are pixel- and SHA-256-identical to the old ICNS export.
- The full Meson suite passed 19/19, including `about-theme`, `settings-frame`
  and `session-config`; the standalone Finder CMake build passed, Ruff and
  `git diff --check` were clean. The offscreen sidebar harness passed 3/3 live
  mode checks and the menu harness 8/8. All 29 direct glyph pixel comparisons
  had zero changed pixels, including Eject normal and selected; the missing
  asset procedural fallback also passed. A separate contrast-fixture harness
  passed for Snow Leopard, Mountain Lion and Mojave: all three kept QSettings
  icon size 18 despite config Large and used legacy normal/selected artwork.
  `Theme::watchDesign()` now treats a `g_lion` flip as a change and Sidebar
  stores `m_builtMavericksSidebar`, so design-1↔design-1 switches rebuild too.
  The live harness passed Mavericks→ML→Mavericks with exactly two `changed()`
  signals and correct 32/34→18/24→32/34 icon/row metrics.
- Render measurements at 2x confirm the geometry. Medium's third device row has
  its main icon at `(36,582)` and Eject at `(212,582)`, exactly like the
  reference's shared Y. Small has main/Eject origins `(36,500)`/`(212,498)` and
  Large `(36,778)`/`(212,792)`, exactly the respective 20/34 pt row centring.
  Eject's origin is 58 px (29 pt) from the right edge in every mode, matching
  the Medium reference's right-margin geometry.

## The code

[VERIFIED — IDA, x86_64 slices, unless marked]

**Picture of a row** (Finder 0x1000a413c, 0x1000a5506). The Finder asks the item's
node in `DesktopServicesPriv` for its sidebar icon (property `sbic`), then:

1. selected: its variant `slct`, if there is one;
2. not selected, enabled and at 1x: its variant `sbpp`, if there is one, drawn as it is;
3. else the icon itself.

1 and 3 are drawn as templates. Tags are drawn dots, in pictures of 12 / 14 / 20 pt
for Small / Medium / Large. AirDrop is `AirDrop-sidebarOn-OuterCircle` while it
searches, with a turning radar of 120 frames. Drop Box pictures of 16, 18 and 32
replace the icon only in the tags' section's path of the code [INFERRED: unused].

**Shared computers.** The type is chosen in `Sharing` (`NetworkNode::loadCurrentInfo`
0x8a0c), and `DesktopServicesPriv` (0x15830) takes the type's sidebar icon from
Launch Services:

| What is known of the computer | Type |
|---|---|
| a model code, such as `Macmini6,2` | the type Launch Services has for the code (CoreTypes' `Info.plist`); `com.apple.mac` if it has none |
| no model, found by Bonjour | `com.apple.mac` |
| no model, found as a Windows computer | `public.generic-pc` |
| a person | `com.apple.user` |
| Remote Disc | `public.optical-storage-media` |
| all of the network | `com.apple.network-neighborhood` |
| anything else | `com.apple.mac` |

`Sharing` and `sharingd` look for the Bonjour service `_device-info._tcp.` and read
`model` and `osxvers`; [INFERRED] from its TXT record. On Linux `avahi-browse -rt _device-info._tcp` shows the same record.

The port's rule is `finder/src/ComputerKind.h` (test `finder-computer-kind`), with the
pictures from revision 66 of the look on; older imports show the ordinary Mac. A model
newer than Mavericks gets its family's picture, as `Macmini7,1`; that Launch Services
does the same is [INFERRED] from the bare family codes it lists.

**Trash.** The Trash's node has the system icon `trsh` of creator `macs`
(DesktopServicesPriv 0xaecdd), not a picture for sidebars.

**Button at the right** (0x1000ac3dc, 0x10007ba1a, 0x10030eda3). 1 is Eject, 2 is Burn,
3 is a turning progress picture. Eject's frame is 16 x 16, 1 pt from the cell's right edge
and centered in the row, whatever the row's height. Its picture is
`NSNavEjectButton.normal`, `.normalSelected` in a selected row, `.pressed` while pressed
and `.rollover` under the pointer. A row with a button is wider by 6 + the button + 2
(0x10007db80), which counts for the sidebar's best width.

## Menu audit

No new menu discrepancy was found. `RE_SPEC_GeneralPane.md` sections 6–7 verify
that menu highlighting follows Appearance, not Highlight color; Finder reads the
joined appearance-specific `[menu].highlight` and `highlight_text_color`.
