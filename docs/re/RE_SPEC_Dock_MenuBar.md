# Dock and menu bar: 10.9.5 against the port

Audit of 2026-12-28. Sources: `Dock` (sha256 067591df…, x86_64, `__TEXT`
is Apple-protected and was read through IDA's Mach-O loader), `HIToolbox`,
`DockMenus.plist` with its English strings, and 2x screenshots of 10.9.
Databases and decompiled output stay outside git. Addresses are unslid.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Not audited: Graphite.

| Original | Port |
|---|---|
| Apple menu › Dock: the three positions can be chosen (`DOCKSeparatorTile createMenu:options:` 0x1000c0e7e) | Left and Right are grey, Bottom does nothing (`src/shell/PanelItems.qml`), though `Dock.qml` can stand at a side |
| Apple menu › Location, with Network Preferences… | Missing |
| Recent Items has a Servers part (when it shows is [UNKNOWN]) | Applications and Documents only |
| Extras: Time Machine, displays, AirPlay; Browse Files; Wireless Diagnostics | Missing |
| The bar over a full screen window does not hide while a mouse button is down or spaces move | Only an open menu keeps it (`Panel.qml`) |
| An icon dragged off the bar goes up in smoke; Escape puts it back | Neither |
| Volume with Shift and Option; Quit and Keep Windows | Missing |

- The Dock reads the installed programs once their list has come to rest
  (`SettledList.qml`, 0.1 s). Quickshell takes entries that change on disk out
  and puts them back one by one; the row was made anew at each step, and those
  programs' tiles went and grew in again. Launchpad, search and the menu bar
  still read the list directly.
- An X11 program is only known to hang if it knows `_NET_WM_PING`; Mavericks asks the window server, which knows of every program.
- While files are held, a program's windows spring open, but a window in that
  view doesn't take them.
- Wayland has no hidden programs: Hide minimizes the windows, and the dock
  remembers which program it did that to.
- The submenu arrow is a drawn 8×10 pt `Shape` triangle from the theme key
  `submenu_arrow_shape` instead of the original CoreUI image (see "The
  submenu arrow is a CoreUI image" below): position, size and colour now
  match the reference in a 2x capture; only the tip's rasterisation differs
  (bitmap at a fractional x vs an MSAA vector point), and the artwork's
  source in CoreUI is [UNKNOWN].

## Menu bar

| What | 10.9.5 | Port (Sea Lion) | |
|---|---|---|---|
| Title pitch | `ceil(text width) + 18` [VERIFIED] `MeasureMenuTitle` @0x2389a, `GetThemeMenuTitleExtra` @0x23ca0 | the same since revision 47 (was + 20, not rounded) | matches |
| Apple title | starts at 10, 17 + 18 wide [VERIFIED] `GetThemeAppleMenuTitleWidth` @0x23c49 | first title lands at the same place | matches |
| Under the bar | the bar ends one device pixel short of its height; the window shadow shows there, no black line [VERIFIED on 2x screenshots], [INFERRED for 1x] | `separator = ["#00000090"]` since revision 48 (was black) | matches |
| Shadow below | darkens the desktop to about 0.65 at the bar | the same | matches |
| Apple menu | items, order, rows of 19, separators of 12, text inset 21, padding 4 [VERIFIED on screenshot] | the same | matches |

### Menu position and title metrics (audit 2026-12-30)

Sources: 2x reference screenshots (`10-9-Mavericks-Desktop.png`,
`10-9-Mavericks-Apple-Menu.png`, `10-9-Mavericks-Finder-Menu.png`, 2880x1800 =
1440x900 pt) and HIToolbox `HIMenuBarView`.

- [VERIFIED on 2x screenshots] A dropdown menu hangs **flush** from the bar: its
  top edge is exactly at the bar's bottom (menu top y=44 device = 22 pt; the
  bar's glass ends one device row early at y=42 and the shadow row y=43 stays
  visible above the menu). No separation. Its **left edge aligns with the
  title's box left edge**, padding included: the Apple menu starts at x=10 pt
  (the Apple box is 10..45), the Finder menu at x=45 pt (the Finder box is
  45..109) — 9 pt left of the text ink.
- [VERIFIED on 2x screenshots] The open title's highlight fills its whole pitch
  box (Apple: x=10..45 pt) at the **full bar height** (y=0..42 device), a blue
  vertical gradient (117,147,245 at top to 38,90,241 at bottom), square edges,
  with the title's ink drawn white inside it.
- [VERIFIED on 2x screenshots] Title ink rows sit at y=10..32 device =
  5..16 pt in the 22 pt bar (caps; baseline about 15.75-16 pt from the bar's
  top). Ink gaps between neighbouring titles measure 19.5-21.5 pt, consistent
  with the pitch `ceil(advance) + 18` plus glyph side bearings.
- [VERIFIED] `HIMenuBarView::DrawTextTitle` @0x2662c draws the title through
  the text helper twice; one pass uses the title rect shifted **+1.0 pt down**
  (double 1.0 @0x28f360 added to the rect's y @0x2674e-0x2675f) — the emboss
  pass. `GetTitleBounds` @0x25fde reads precomputed layout arrays (x per title
  from the float array at +0x218, width as the next x minus x, y/height from
  the bar rect at +0x60/+0x80).
- Port (sea-lion): `[panel] height = 22`, `item_spacing = 18` with
  `textWidth = ceil(advanceWidth)` and `boxOverhang = spacing/2`,
  `fonts.panel = .Lucida Grande UI 14`, `app_name_bold = true`;
  `MenuOverlay.menuX = title.x - boxOverhang`, `menuY = panel.height`,
  `squareTop = true` — all matching the above. The label is anchored
  `verticalCenter` + `title_offset` and the emboss +1 more, so the two
  passes sit 1.0 pt apart as in the original.
- [VERIFIED] **Inter-title spacing matches the reference.** On the closed-bar
  captures the left titles' ink runs land within 0.5 pt of the reference
  (ink starts 20 / 55.5 / 119.5 / 161.5 / 204.5 / 255 / 291-291.5 / 363.5 pt
  in both; pitch deltas <= 0.5 pt = antialiasing-threshold noise), the open
  Finder title's highlight box is exactly 45..108.5 pt in both, and the
  clock's ink runs (1369.5..1383, 1399..1419.5 pt) are identical.
  Right-side status items are not comparable item-by-item (the sandbox runs
  fewer menu extras). Disassembly behind the pitch rule: `MeasureMenuTitle`
  @0x2389a ceils the `HIThemeGetTextDimensions` width and, when the
  add-extra flag (arg3) is set, adds `HIMenuBarView::GetMenuTitleExtra`
  @0x23c62 — a float-returning method whose default path calls
  `GetThemeMenuTitleExtra` @0x23ca0, which writes **18** (0x12; the
  alternate selector writes 10) to an out short; a custom-metrics flag
  (bit 0x2 at this+0x260 with iconType 0) instead reads a themed float from
  [this+0x238]+0x18. `GetThemeAppleMenuTitleWidth` @0x23c49 writes a flat
  **17** for the Apple title (17 + 18 = 35 pt box; measured 10..44.5 pt in
  the reference, 10..45.5 pt in the capture). The app-name title is measured
  specially: `_IsAppleMenuTitle` @0x23994 → `SetMenuTitleFont` (font id
  1001, stored as menu element data id 0x12 type 'rhors' @0x23d04) →
  `GetCurrentAppNameAsCFString` @0x23d48 (CFBundle name, cached in
  sProcessName). [UNKNOWN] which concrete font id 1001 maps to — this is why
  a raw hmtx sum of LucidaGrandeUI-Bold underestimates the Finder box by
  ~1.5 pt — but the capture matches the reference pixel-for-pixel on that
  box, so the port's measurement is right regardless.

### 2x capture audit (2026-12-30, sandbox vs the reference screenshots)

Headless Wayfire at 2880x1800 scale 2 (the references' exact geometry), the
repo shell with its built .qsb shaders (the glass path — the fallback path
draws a 1pt separator the glass path does not), sea-lion theme. Captures and
the comparison images are in `/mnt/ziom2/re-workspace/menubar-check/out/`.

- [VERIFIED] **Capture hygiene lesson: the sandbox must have the theme fonts
  in `$XDG_DATA_HOME/fonts`, or every text measurement is wrong.** The first
  audit runs had no fonts there, so fontconfig could not resolve
  ".Lucida Grande UI" and Qt rendered all text in a fallback face (Noto
  Sans). Two "defects" were read off those captures and both disappeared
  once the fonts were copied in: the title ink sat one device row low
  (the fallback's vertical metrics differ), and item text advanced 2–6 %
  narrower (different advances; the ellipsis dot pitch measured 7.5 px
  against the reference's 9.5 px). With `LucidaGrandeUI.ttf` resolvable,
  an offscreen Qt render of "System Preferences…" at 28 device px measures
  283 px wide against the reference's 282, and the sandbox capture matches
  the reference column-for-column.
- [VERIFIED] **`title_offset = 0.5` is correct; an earlier change to 0 was
  reverted.** With the real font, the bold app-name title ("Finder" via the
  config's desktop menus) measures ink cols 110..198, dark rows 10..31
  device — pixel-identical to the reference at offset 0.5, and one row high
  at offset 0. The horizontal placement is exact too: same ink columns as
  the reference. The emboss keeps its 1.0 pt gap under the label
  (PanelTitle.qml adds 1 to the label's offset), as `DrawTextTitle` does.
- [VERIFIED] Bar bottom on the glass path matches the reference exactly:
  glass rows 0..42 device (21.5 pt), one shadow row at 43, desktop from 44.
  (The 1pt `#00000090` separator only exists on the non-glass fallback path.)
- [VERIFIED] Apple menu open: menu top edge y=44 device (22 pt, flush with
  the bar), left edge x=20 device (10 pt = the title box's left edge),
  highlight x=10..45.5 pt at full bar height with the white logo — all as
  the reference. Menu height identical: both bottom at y=597 device
  (298.5 pt), 277 pt tall, item rows and separators aligned.
- [VERIFIED] Item text now matches the reference column-for-column:
  "System Preferences…" ink ends at x=345 device in both (ellipsis dots at
  324/334/343 in both), "App Store…" at 219 in both, "Software Update…" at
  308 in both; shortcut glyphs (⇧⌘Q, ⌥⌘⎋) measure the same widths
  (22/22/21 px). The Apple menu is 6 pt narrower in the port (214 vs 220 pt),
  which is **content, not metrics**: the widest row is "Log Out <user>… ⇧⌘Q"
  and the reference screenshot's user is "shackett" while the sandbox user
  is "inkatail". All layout metrics match: text ink starts at 32–32.5 pt in
  both (21 pt inset), the shortcut column keeps its right padding, row
  heights align.
- [VERIFIED fixed 2026-12-30] The **submenu arrow** now matches: theme key
  `submenu_arrow_shape = { width = 8, height = 10, color = "#404040",
  end_inset = 13 }` (was 7x9 with a baseline anchor), MenuBox.qml places it
  at `x = row width − 21` unrounded and `y = floor((row height − height)/2)`.
  The capture measures the port's arrow ink at rows 236..255 device px and
  41 px left of the menu's interior right edge — identical to the
  reference's. Only the tip's rasterisation differs (see "The submenu arrow
  is a CoreUI image" below).
- [VERIFIED] Small delta found, not fixed: the port's separator **line**
  sits 1 device px lower within its 12 pt separator row than the reference's
  (reference line rows 177..178, port 178..179 device px; row rects and text
  bands are identical). Tuning `separator_line_row` would close it.

### Menus

All [VERIFIED] in HIToolbox unless marked.

- A submenu opens after 8 ticks (133 ms) of rest and closes as soon as its item is
  left, but not while the pointer moves towards it (60 ticks, `CheckDragging` @0x1ac3d3; both numbers are the word 0x3C08 stored by `SetupMenuTracking` @0x62d19).
- Keys: arrows, Page Up and Down, Home and End (`HandleMenuNavigation` @0x1ad5d0).
  At the ends the mark stays where it is (`GetAdjacentMenuAndItem`
  @0x1aabaa); it goes round only while `HLTBIsUIEnhanced` @0x9c966 is true, a flag
  of the program set through accessibility ([INFERRED] VoiceOver). The port
  stops too.
- The Apple menu's Dock submenu has Hiding, Magnification, the three positions
  and Dock Preferences. Option turns About This Mac into System
  Information… and makes Restart, Shut Down and Log Out act at once
  (`StandardMenus.nib`; RE_SPEC_SystemInformation_About.md).

#### The submenu arrow is a CoreUI image, not a drawn triangle [VERIFIED]

`HIStandardMenuView::DrawItem` @0x75cb0 → `DrawThemeItem` @0x7638e →
`_HIThemeDrawMenuItemInternalWithRenderer` @0x74ebc (HIToolbox 10.9.5,
decompiled with IDA 9.3 from the existing `HIToolbox.i64`). When the item has a
submenu (draw-info flags low byte = 1; set in `DrawItem` when the item data's
hierarchical fields at +74/+76 are not both zero), the function builds a CoreUI
image draw: `kCUIWidgetImage` with `kCUIImageNameKey` =
`kCUIImageMenuSubmenu` (`kCUIImageMenuSubmenuLeft` when draw-info byte +5 has
0x20, the RTL case), state pressed/disabled/active from draw-info +6, and
background `kCUIBackgroundTypeMenu` (`MenuDark` when byte +5 has 0x10). It
measures the image with `CUICopyMeasurements` (`kCUIMeasureWidth`,
`kCUIMeasureHeight`) and draws it with `CUIDraw` at the measured size.

Position, from the disassembly (HIToolbox 10.9.5, constants read from the
binary with `read_data.py`):

- x, LTR @0x752ce–0x752e9: `itemRect.x + itemRect.width − 10.0 − 11.0 − v68`
  (constants −10.0 @0x28f858, −11.0 @0x28f408; v68 = draw-info +20 = 0 for
  normal items), so the image's left edge sits 21 pt left of the item's right
  edge. **No rounding** — the reference screenshot's leftmost arrow column
  covers 72 % of a device pixel, so x is fractional. RTL @0x75215: x =
  `itemRect.x + 10.0` (constant @0x28f850).
- y, light menu @0x75757–0x7577b: `itemRect.y + ceil((itemRect.height −
  measuredHeight) × 0.5)` (multiplier 0.5 @0x28f400, `callq _ceil` @0x7576e).
  The MenuDark path @0x7554f–0x755a7 instead uses
  `itemRect.y + floor((itemRect.height − measuredHeight) × 0.5) + 1.0`
  (1.0 @0x28f360) and centres x as `itemRect.x + floor((itemRect.width −
  measuredWidth) × 0.5)`.
- The image is measured with `CUICopyMeasurements` (`kCUIMeasureWidth`,
  `kCUIMeasureHeight`) and drawn with `CUIDraw` at the measured size.

Reference-screenshot check [VERIFIED] (10.9.5 Retina capture, Apple menu
open, Dock and Recent Items rows): the arrow's image rect is 8×10 pt; its
top sits **4 pt below the row top** in a 19 pt row (image rows 236..255
device px, row top 228) and its left edge 21 pt left of the item's right
edge. With a 19 pt row and a 10 pt image that is
`floor((19 − 10) / 2) = 4` — equivalently `ceil((18 − 10) / 2)`, i.e. the
item rect the formula centres in is 1 pt shorter than the row pitch.

The artwork: the draw asks CoreUI for the image named **"image.MenuSubmenu"**
[VERIFIED — `kCUIImageMenuSubmenu` is a CFString constant in CoreUI reading
exactly that, at _kCUIImageMenuSubmenu 0x1059f8]. That name is **not** in
CoreUI's ArtFile.bin/SArtFile.bin/ArtFile200.bin catalogs (raw and
component-table search) [VERIFIED], and no `pxm#` resource in Extras2.rsrc
matches the reference rendering's tones [VERIFIED — sweep of all 955 pxm#
resources against the screenshot pixels]. The reference arrow's *shape*
matches `pxm#' 250 "MenuHierarchicalArrow"` (8×10 px, 6 parts) upscaled 2x
with 167/169 dark-pixel overlap [VERIFIED — pixel comparison], but its tones
do not: the reference's interior is #404040 and its leftmost column a
constant ~72 % alpha, while pxm# 250 image 0 is #59595a with a varying left
column. Where CoreUI 10.9.5 actually gets "image.MenuSubmenu" pixels is
[UNKNOWN] — possibly the rsrc theme-file mechanism with a colour transform,
possibly the reference screenshot comes from a different 10.9.x build. The
menu scroll arrows are `pxm#' 251/252` "MenuScrollingUpArrow" /
"MenuScrollingDownArrow" (12×12, 3 parts each). The check mark is a
different mechanism: `DrawItemContent` @0x764d0 draws the item's mark
character (item data +0x22, a UniChar) as text through `DrawMenuString`
@0x8dbc1, and the command key likewise (item data +36/+38, or a 2-UniChar
CFString).

Port [VERIFIED fixed 2026-12-30]: the port draws a `Shape` triangle from the
theme key `submenu_arrow_shape = { width = 8, height = 10, color = "#404040",
end_inset = 13 }` (`src/shell/MenuBox.qml`), placed at
`x = row width − end_inset − width` (fractional, unrounded) and
`y = floor((row height − height) / 2)`. A 2x sandbox capture with the real
Lucida Grande UI installed measures the port's arrow ink at rows 236..255
device px and 41 px left of the menu's interior right edge — identical to
the reference in vertical extent, horizontal offset, size and colour
(#404040 in both). The remaining difference is the tip's rasterisation: the
original draws a bitmap at a fractional x with bilinear filtering (its tip
column covers ~84 % and the next ~25 %), while the port's MSAA vector
triangle ends in a mathematical point — a sub-pixel difference at the
triangle's point only. The artwork itself is not ported (source [UNKNOWN]
above); the Shape approximates it.

### Menu extras

From SystemUIServer and the bundles in Menu Extras; [VERIFIED] unless marked.

- **Clock** (`AppleClockExtra` @0x1000159f2): full date (with the time while analog),
  View as Analog, View as Digital, Open Date & Time Preferences…. Analog face 22 × 22;
  hour hand 4 long, 1 wide; minute hand 5.5 long, 0.75 wide. Separators can flash.
- **Volume** (`AppleVolumeExtra`): only an upright slider, 21 × 100 in a box of 30 × 104.
  With Option: Output Device:, Input Device:, Sound Preferences…. No Mute.
  The icon changes above 0.01, from 0.33 and from 0.66.
- **Battery** (`BatteryExtra` @0x100010adb): status, power source, applications using
  significant energy (at most 5 still running whose power score passed 60 s within the
  last 600 s, @0x100016f69; the port counts processor time, as what else goes into the
  score is [UNKNOWN]; choosing one opens Activity Monitor), Show Percentage, Open Energy Saver Preferences…. With Option also
  the condition when it is normal.
- **Bluetooth**: on or off, the switch, Devices (connected ones first [INFERRED] and
  bold, each with a submenu), Send File, Browse Files, Open Bluetooth
  Preferences…. A different icon while a device is connected. No nearby devices.
- **Wi-Fi** (`AirPortExtraImplementation` @0x91f8): state, the switch, networks (the
  current one first, then by name), Join Other Network…, Create Network…, Open
  Network Preferences…. With Option: Disconnect and, under the current network, PHY
  Mode, BSSID, Channel (band), Security, RSSI, Transmit Rate and MCS Index.
- **User** (`-[AppleUser createMenu:]` @0x2484): the users with their pictures, the
  current one greyed, those with a session behind this one ticked; Login Window…; Users
  & Groups Preferences…. The title is the full name, the account name or an icon.
- **Input** (TextInput.menu, strings only): the layouts, Show or Hide Name of Source in
  Menu Bar, Keyboard Preferences. The shipped English words are "Show Input Source Name",
  "Hide Input Source Name" and "Open Keyboard Preferences…" [VERIFIED] (TIMCore's `Localizable.strings`).
  The flags [VERIFIED] are in `AppleKeyboardLayouts-L.dat` of `AppleKeyboardLayouts.bundle`: 32-bit
  little-endian words, the count (142) in the second, from byte 36 twelve words a layout: word 0
  the name's offset, 3 the language's, 9 and 10 the length and offset of an `.icns` of 16 points at
  both densities. Five have none (KANA, 2SetHangul, CangjieKeyboard, Tamil99, Zhuyin Bopomofo; input
  methods bring their own). `keyboard_pictures.py` maps them to XKB's layouts. The flag stands left
  of the name when both are shown [INFERRED].
- **Order** [VERIFIED] (`-[SUISStartupObject mapPosition:]` 0x10001bc45, places counted from the right): user -1, clock -2, input -3, battery -4, volume -5, Eject -6, AirPort -8, PPP -10, Bluetooth -13, Time Machine -21. So the network stands left of Eject. An extra switched on later can land one place off when those before it are missing, and Command-drag moves any.
- **Eject** (`Eject.menu` 2.0.3, `EjectExtra`):
  - *When it is there* (`-[SUISStartupObject _ejectCanLoad]` @0x1000096f7): by itself with two or
    more internal disc drives, or when a keyboard ejects with F12 (`HIDKeyboardSupportsF12Eject`)
    and none has an Eject key. So not on a Mac with Apple's keyboard and at most one drive, but with
    a PC's keyboard, even without a drive: a virtual 10.9.5 shows it with "No Drives". Keyboard
    preferences have "Show eject in menu bar", only with two internal drives (`Keyboard.prefPane` @0x3d7e).
  - *Menu* (`menuNeedsUpdate:` @0x23fc): internal drives, a line, external ones; "No Drives", greyed,
    without any. Internal ones show the Eject key or F12; the lower or right one of two has Option.
  - *Each drive* (`validateMenuItem:` @0x2bbb), first match: busy "Eject NAME", greyed; with a disc
    `Eject "VOLUME"`, or the drive's name; tray open "Close NAME" if it can close, else "Eject NAME" with
    Option, else NAME greyed; empty "Open NAME" if it can eject, greyed if it can't open; else NAME greyed.
  - *In the port* (`status/eject.qml`, `darwinism-disc-drives`): always there, as with a PC's keyboard;
    dragged off with Command or switched off in Dock & Menu Bar. Missing: keys beside the
    drives, and leaving it out for a keyboard that has an Eject key.

Not ported: see "Status and gaps".

## Dock: what matches

Shelf slant 0.6; front corner 4 + 8 (h - 32) / 96
(`-[DOCKGlassFloorLayer updateFrame:iconOffset:]` @0x10005948f). Separator from
8 up, shelf height - 13 (`layoutSublayers` @0x10003073e). Small indicator below
size 28 (@0x10002eb62). Reflection opacity 0.315 (@0x100025360). Launch bounce:
350 ms up and down, 0.2 (S - 8) + 6 high, at most 120 s (@0x10006bc55,
`-[Tile updateRect]` @0x1000577d1). Reach of magnification 3 tiles. Autohide
delay 0.15 s (@0x100017318). Label: colour 0x1e at 0.6, radius 10, gap 5.
All [VERIFIED].

Hiding lasts `60 * floor(ln(0.5 d + 1) + 1)` ms for a travel of d
(@0x100060d07) [VERIFIED]: 240 for d from about 38 to 107, 300 above. It starts as
soon as the pointer leaves, with no wait (`DOCKMouseLeaveEvent` -> 0x100073608 ->
0x1000736c4) [VERIFIED].

## Dock: what differed, and is now as in 10.9.5

| What | 10.9.5 [VERIFIED] | Port before | Theme key |
|---|---|---|---|
| Asking for attention | cycles of 2000 ms: hops of 500, 326 and 212 ms at full, half and quarter height, then rest; full height is S + 1 (`-[Tile update]` @0x10005621e) | the launch bounce | `[dock.attention_bounce]` |
| How long it asks | 60 s, then 3 s in every 60 s (`_setWantsAttention:` @0x1000b37b8; defaults `bounce-duration`, `bounce-secondary-duration`, `bounce-secondary-interval`) | 120 s, then stopped | the same |
| Label fade | cosine, 300 ms; with autohide on, the hiding time (@0x10007378f) | 167 ms | `fade_out_ms`, `fade_out_curve` |
| Label padding | 10 each side (@0x100061b8a) | 11 | `padding` |
| Label pointer | 11 x 6 (@0x100061525) | 12 x 6 | `pointer_width` |
| Label text shadow | black, 1 down, blur 2 (@0x1000620b5) | none | `text_shadow` |
| Long names | cut in the middle at 600 (@0x100061e25) | not cut | `max_text_width` |
| Hiding time | the formula above | fixed 240 ms | `[animation.dock_hide] step_ms` |
| Wait before hiding | none | 300 ms | `hide_delay_ms` |

A tile's label is `.LucidaGrandeUI-Bold` 14: private type 0x3EA [VERIFIED]. Its
baseline is 14 below the bubble's top (1x capture).

Default size: `tilesize` without a valid value (1 to 256) is 64, or 52 on a main
display up to 800 points high (@0x1000244b5, table 0x100244cf8); `largesize` is 128
(@0x10002458b). The port has the same [VERIFIED].

The Finder's tile always runs. A click brings the Finder to the front without a
bounce (@0x1000c4892); it cannot be dragged or removed (flag 0x80 of its byte 9,
`isRemovable` 0), and no gap opens before it, so nothing lands to its left [VERIFIED].

## Dock: menus

From `DockMenus.plist` and the code that edits it. All [VERIFIED] unless marked.

- **Program** (`-[DOCKProcessTile createMenu:options:]` @0x1000c0845; one that is
  kept and runs, `-[DOCKFileTile ...]` @0x1000becb5): windows, the program's own
  items, Options (Keep in Dock, ticked when kept; Open at Login; Show in
  Finder), Show All Windows, Hide, Quit. Remove from Dock and, while it runs, Show
  Recents are dropped (below); 0x1000ce72b makes the ticked Keep in Dock remove it.
- **System Preferences' panes** head its menu. Running:
  `-[NSPrefPanesManager applicationDockMenu:]` @0x10000a54c returns what
  `_populatePrefPaneMenu` @0x1000074b3 fills together with the View menu: every
  visible pane by `shortName`, in the same order. `validateMenuItem:`
  @0x10000a56c ticks the open one (none on Show All) and greys all under a
  sheet; `openPrefPaneFromMenuItem:` @0x100014521 also activates the program.
  Closed: `SystemPreferencesDockTile.docktileplugin` (`NSDockTilePlugIn`,
  `NSDockTilePlugInMenuOnly` in Info.plist), `dockMenu` @0x1626, lists the same
  panes, and choosing one opens the program there. Both give the items 16 px
  icons; that the Dock leaves these out is [INFERRED], and the port has none.
- **Not running**: Options (Remove from Dock, Open at Login, Show in Finder),
  Show Recents, Open. The `fileapp` menu loses only Show All Windows (1043)
  [VERIFIED, also in a 10.9.5 capture].
- **Show Recents** (1044) is always enabled and, like Show All Windows, calls
  `-[WVExpose showForTile:allowSlow:]`: App Exposé of that tile, which closes
  again if it already shows it. Running programs lose the item
  (`sub_1000CE6EC(menu, 0x414)` at 0x1000c0905 and 0x1000bed52).
- **App Exposé's row of recents** (`-[WVExpose
  _setupMinimizedAndRecentsOnTile:duration:]` @0x10014c9e4): only if the program
  has minimised windows or recent documents; a cover flow 25 from the stage's
  edge, as wide as the stage, at least 128 high, with a separator line, fading in
  with the windows. See "App Exposé" below.
- **Windows** have a 16 px picture before the title: HIToolbox's
  `_CreateWindowMenuForDock` @0x239991 gives each a `system-icon`, CoreTypes'
  `GenericWindowIcon` (equal in a 10.9.5 capture). Its marks: tick for the front
  window, diamond for a minimised one, and a dot for unsaved changes (the port
  cannot tell). The arrow of a submenu and the tick are grey 178 in captures.
- **Recent documents** head the menu instead, running or not, with a separator
  under them (`-[Tile addRecentsToMenu:]` @0x1000b3423): icon and name, commands
  from 10001, from the shared file list
  `kLSSharedFileListApplicationRecentDocuments` of the program's bundle ID
  (@0x10016c2a2). The array's last comes first. That the array begins with the
  newest is [INFERRED], so the newest is nearest the options. The port takes them
  from `recently-used.xbel` by the program's name or command, ten at most
  [INFERRED: AppKit's default limit].
- **Hide or Show** @0x1000b2f99: Show if the program is hidden; Hide is greyed if
  no other program is visible. Open at Login's state: @0x1000b2ffe.
- **Hung or launching** @0x1000b305f: Force Quit instead of Quit without a key. A
  hung one (`CGSEventIsAppUnresponsive` @0x1000ce3d2) has a greyed Application Not
  Responding (2002) at the head and no entries of its own; opening the menu
  reports the hang.
- **Alternates**: `dynamic` 1 is Option (Hide Others, Force Quit), 2 is Command
  (Secure Empty Trash).
- **Finder's own entries** (capture): New Finder Window, New Smart Folder, Find…,
  a separator, Go to Folder…, Connect to Server…. The port's Finder gives them
  over the session bus from its background service, so they are there without a
  window, as is the rest of the menu.
- **Finder** (`-[DOCKDesktopTile createMenu:]` @0x1000c51f5): no Quit, and Options
  only for Assign To, removed when that adds nothing;
  Relaunch only if a modifier was held when the menu opened, or it hangs.
- **Assign To** is added to Options with several Spaces only (@0x1000b1b50): a
  separator if there are other options, the greyed heading (9000), All Desktops
  (9002), This Desktop (9003), the Desktop N it is bound to if that is another
  (9004), None. With several displays: `DESKTOP_ON` "Desktop on Display %@" and
  `OTHER_DESKTOP_ON` "Desktop %@ on Display %@" (`-[WVSpaces
  infoForBindingMenu:]` @0x10015d33a), each for the desktop that display shows;
  the whole part needs `hasMultipleUserSpaces`. The port does the same.
- **Separator** @0x1000c0e7e: Turn Hiding On/Off, Turn Magnification On/Off,
  Position on Screen, Minimize Using, Dock Preferences. Genie
  takes 0.5 s (`genie-speed`), scale 0.25 (0x100244d60, @0x1000c6701); with Shift ten
  times that.
- **Trash**: both empty commands are greyed when it is empty.
- **Folder**: Folder comes before Stack; Automatic is the fourth view.
  Automatic @0x100093959 is a fan if the items are at most the stage's height
  / 64, else a grid. A new folder is a stack, viewed as Automatic, by name.

## Dock: clicks and drops

- Program (@0x1000b0f7d, 0x10006b26f): Command shows it in Finder. Option brings it
  to the front and hides the one that was; the front one hides itself.
  Command and Option hide all the others.
- Folder (@0x10009288b): Command shows it, both open it in Finder.
- Minimized window (@0x1000aa089): Option restores all of that program's, Command
  brings it to the current Space.
- Files dropped on a program open with it (@0x1000b482a); its icon is darkened
  while they are over it.

## Dock: a folder's fan

All [VERIFIED] unless marked.

- The stage is 0.8 of the screen's width and of its height without the dock
  (`-[DOCKStack _stageFrame]` @0x100093751). The fan holds stage height / 64
  entries and never shrinks them (@0x10010adee).
- Entries are 64, 64 apart in height, on a circle of radius 3000 around a point
  level with the tile's middle, and turned along it (`-[DOCKStackFanLayer
  layout]` @0x10010aff9). It always bends to the right.
- Name: bold 12, at most 500 wide, 8 more each side, black at 0.5, its right end
  5 left of the icon, level with its middle (@0x100117fcd, 0x100118009,
  0x100118057). It grows and fades in (@0x10011aa9d).
- Shadow: `stackitemshadow.png` (1x only), 1.5 times the icon, 15 lower, at 0.4
  (@0x100117e09, 0x100118140, 0x1001181c3).
- It opens and closes in Core Animation's default 250 ms, ease in and out
  [INFERRED: no duration is set; five seconds with Shift].
- The grid's cells (@0x10009625f) are the port's: 128 + 28 on the stage, icons 28
  smaller than the cell.
- The poof is five frames in 250 ms (@0x1000b65f8, 0x1000b6493), as the port's.

## Dock: dragging

All [VERIFIED] unless marked.

- The dragged tile is drawn at 0.5 (@0x1000a2383). Let go over the dock it
  goes back to its place while it fades to 1 (`sub_1000A11E8`); the time was not
  read, the port uses a tile's slide [INFERRED].
- It leaves the dock no sooner than 0.5 s after the drag began and only further
  than the dock's own thickness beyond it (`sub_1000A3DE1`). From then the
  pointer is the one with the puff of smoke (HIServices' `poof`). Not for windows.
- **Springs** (`sub_1000A44EF`, `sub_1000CBD03`): `com.apple.springing.enabled`;
  0.668 s, or twice `com.apple.springing.delay` but at least 0.2. Moving more
  than 5 starts the wait again. The tile's darkening toggles four times, 84 ms
  apart, and it opens: a folder in Finder, a program as its windows in Mission
  Control, the Trash, a minimized window.
- **Control and Shift** held together, without Option or Command, switch
  magnification to the other state (`sub_100053C07`). That it switches back as
  they are let go is [INFERRED].

## Dock: at the left or right

All [VERIFIED] unless marked. 0x1002F3D88 holds the side: 0 bottom, 1 left, 2 right.

- Shelf (`DOCKSideGlassFloorLayer` @0x10021d3b0 to 0x10021e875): from the edge over
  the whole thickness, the two inner corners round by (thickness - 33) / 96 * 5 + 3.
  Grey 0.86 at 0.7, outline black 0.15, inner line white 0.125, at the top a
  highlight 1.25 thick, white 0.4 (@0x10021e96d). The port draws it.
- Icons stand 8 from the edge, 8 of headroom (bottom: 6, @0x100244f98), no margin
  between tiles (@0x100024411), end padding min(8, size / 2.5), nothing trimmed.
- Separator `separatorstraight-horizontal`, 5 in from both sides. Lights
  `indicator_side_medium`, `_small` under 28, their middle 3 from the edge
  (@0x10005b784). No reflections (@0x10005bcc0); no icon shadow [INFERRED].
- Label beside the tile with no pointer (@0x100061027, 0x10005c3e1). Menus open from
  the tile's inner side at its middle (@0x1000b30c0). A folder is never a fan
  there; the grid is 20 from the tile and 30 from the display's ends (@0x100096acc).
- Genie goes sideways: the window warp's direction is 3 at the right and 4 at the
  left, 1 or 2 at the bottom (@0x1001241f3 and on, `-[WAWindow
  genie:direction:genie:]`). A window under 5 px is scaled instead.
- With several displays the dock is at the outer side of the outermost one, and
  desktop icons keep clear of it at the right [INFERRED].

## Menu bar icons [VERIFIED]

SystemUIServer: `Autoload.plist`, `-[SUISStartupObject mapPosition:]` @0x10001bc45, `-[NSMenuToolbarView mouseDown:]` @0x100013ed3; HIToolbox for what menus share.

- Order, left to right: Time Machine, Bluetooth, Wi-Fi, Volume, Battery, input, clock, user, Spotlight, Notification Center. The user's own order is kept in `menuExtras`.
- Command and a drag move an icon; Escape puts it back; let go outside the bar it goes, with a poof. (The port draws no poof there.)
- The user's name is bold, 14 pt.
- A menu opens without an animation (`ShowMenuWindow` @0x77fe3). The item chosen goes dark for 50 ms, is lit for 50 (`FlashFeedback` @0x82386 → `HIMenuView::SimulateHitSelf` @0x82858, wait constant 0.05 @0x296740), then the menu fades for 160 ms (`SelectItemAndRestoreAllMenuBits` @0x82014 → `_FadePlatformWindows` @0x82bdb, duration float 0.16 @0x2999d8, gated by `gMenuFlash` @0x2d1c68 = 3, event-loop mode `com.apple.hitoolbox.windows.windowfadingmode`); the title stays lit until then. A menu that is dismissed fades too — the same path, where `je 0x821e1` @0x82044 skips only the blink. See docs/mavericks-porting.md, "Menu animation".
- Volume (`AppleVolumeItemView`): an upright slider, 21 x 100 in 30 x 104. Up and Down go 1/16, Page Up and Down to the ends, Command-Up and -Down unmute and mute. The wheel works in the open menu only. A change clicks once, about 0.2 s later; letting go of the mouse closes the menu. Shift or Option change the alert volume (not in the port).
- Right-click on an extra opens the same menu as left-click, not a separate one [VERIFIED]: `-[NSMenuToolbarView rightMouseDown:]` @0x10001fddf calls the same `-[NSMenuToolbar handleMouseDown:]` @0x1000143fc → `popUpMenu:menu:displayMenu:` @0x1000146cb as the left-click path in `mouseDown:` @0x100013ed3; only when the item under the point has no menu does it forward the event to the hit view as a left `mouseDown:` (kept in `_lastRightView`; `rightMouseUp:` @0x10001fef1 forwards `mouseUp:` to it). No extra implements its own right-click menu — `AppleVolumeExtra` and `AppleVolumeExtraTitle` have no `rightMouseDown:` — and `-[AppleVolumeExtra menu]` @0x100017956 returns the slider menu, or `buildDeviceMenu:` while Option is held (`+[NSEvent modifierFlags] & 0x80000`), so right-clicking Volume shows the upright slider (with Option, the Output/Input device menu), exactly like left-click. Control-click reaches the same path (Cocoa turns it into a right-mouse event) [INFERRED]. SystemUIServer's `__text` is encrypted on disk; the addresses come from the decrypted copy of the shipped binary (sha256 7d3b1a16a8ea32ff20a0baea51757d03e0463bf613e32e259defba7d2375dd9d, Essentials.pkg of the 10.9.5 InstallESD). The port opens the menu on left press only (`src/shell/PanelTitle.qml` MouseArea keeps the default left button) — a gap if parity is wanted.

## The menu bar over a full screen window [VERIFIED]

HIToolbox, `MenuBarInstance`: `UpdateAutoShowVisibility` @0x8a4f8, `SetShowHideTimer` @0x8a8d2, `Animate` @0x9795e, `BarAnimationTimer` @0x97b82, `_NSHooke1Transform` @0x97d25.

- Shows once the pointer is within 4 of the screen's top for 0.15 s.
- Hides once the pointer has left the bar, or the bar and the window's title bar with it (AppKit sets that height): after `0.15 + 0.35 * ((100 - d) / 100)^4` s for the distance d, at once beyond 100. Each movement starts the wait again.
- Not while a mouse button is down, a menu is open or the spaces are moving.
- Slides for 0.25 s along `(1 + sin(pi / 2 * (2t - 1))) / 2`, half a cosine wave ("Hooke 1"). The window's title bar follows the same value.

### The button that leaves full screen [VERIFIED]

At the far right of the bar over a full screen window: SArtFile entry 330 (21 x 15), coloured blue by CoreUI; HIToolbox sends `ExitFullScreenModeOnSpaceFromDockMenubarButton` (0x176ef1). The extras move 39 to the left. Its blues at rest, under the pointer and pressed were measured in the recording. Port: `src/shell/LeaveFullScreen.qml`, theme `[panel.leave_full_screen]`.

A full screen window has no title bar, not even while the menu bar is down: AppKit gives its chrome the height 0 (`_hidesChromeWhenFullScreen` @0x2c4e8c, default on). A tool bar that stays is a window of its own and moves down by the menu bar's 22 with it (`-[NSToolbarFullScreenWindowManager correctWindowTopTarget]` @0x3165d3). The bar itself is solid there; its greys were measured in the recording. Port: theme `[panel] full_screen_titles`, `background` and `background_translucent`; the tool bars of the aqua programs do not move yet.

## Full screen [VERIFIED]

The Dock runs it, not the window's own program:

- **1.0 s** in both directions, 5 s if the message says `slow` (Shift `[INFERRED]`): `-[WVSpaces _msgTakeFullscreen:dictionary:]` @0x10015e1f7, `_msgLeaveFullscreen:` @0x10015e946. AppKit's `_NSFullScreenTransitionDuration` (0.5 s, @0x31d2da) is not what one sees; what uses it instead is `[UNKNOWN]`.
- The spaces slide in the same time along half a cosine wave (`-[WVJumpSpaceSwitcher animateScrollPosition]` @0x1001bef1d), with 64 black between them.
- A picture of the old window and one of the new both grow from the old frame to the new one; the new fades in over the old, which stays solid (AppKit, `-[_NSFullScreenTransitionOverlayWindow startEnter/ExitFullScreenAnimationWithDuration:...]` @0x8e3e2a, 0x8e47b4).
- Behind the window its space has a glow, not the desktop's picture: `-[DPBackgroundDesktopPictureInfo gradientLayer]` @0x10000ef88, radial from (0.5, 0.6) to (1.2, 1.5) in the screen's unit square (y upwards), generic RGB (0.251, 0.254, 0.284) to (0.132, 0.132, 0.147).

Compared with the recording of 2026-12-31, entering and leaving. Port: `src/compositor/fullscreen-spaces/`, theme `[animation.fullscreen]` and `[desktops] full_screen_backdrop`.

## Mission Control [VERIFIED, unless marked]

Port: `src/shell/WindowOverview.qml`, theme `[window_overview]`. Compared with the recording at 1280 x 800 and a picture at 1440 x 900.

- **Places** (y down; H the screen's height, D the Dock's less 8): the stage's room begins at 0.1 · H + 28 and ends at H − D. Its height is that of the screen less D (`_setupDisplays` @0x10007b2d7), less the strip's 0.1 · H + 52 (`heightForDisplayBounds:` 0x10007e437) + 16 − 40 (0x10007dddc). The desktop keeps 5.5 % of it free at each side (`_scaledDesktopWindowForSpace:onDisplay:immediate:` 0x100085d23) and the screen's shape. So its size depends on the Dock's, and is no fixed share of the screen: 142 from the top at 1280 x 800 and 156.5 at 1440 x 900 with the Docks of the references, and measured so in both.
- The strip's pictures begin at 21, one apart from the mark of 2 around the chosen one; a picture and its gap take max(0.1 · W + 80, 0.1 · H + 52) (0x10007e95b, `spaceFrameForLayerFrame:withDisplayBounds:` 0x100081534).
- The windows' room in the original is the desktop's, 9 lower and 13 less high, and up to 32 from the screen's sides (0x100088817, 0x10008a040), before it is shared out. The port shares it out differently, and its own insets (22 and 85) are fitted to the recording `[INFERRED]`.

- The backdrop is the glow of a full screen space (above). The windows keep 5.5 % of the stage free at its sides; their shadow is black at 55 %. No window has a close button, and the programs' icons stay in front of the window under the pointer.
- Programs' icons (`-[WVAppIconWindow initWithPSN:showLabel:scaleFactor:small:]` @0x10019c055): 48 with a name of 13 on a screen up to 1280 wide, else 64 and 18.
- Mark of the window under the pointer: opacity 0.8, 10 beyond the window (0x100245ea8).
- Strip (0x100080dba): spaces at 0.1 of their size, shadow radius 16, 10 down, black at 55 %. Names Lucida Grande Bold 16 with a shadow of blur 3, 2 down (0x100083537). Dashboard's picture is the bare backdrop until it was shown once `[INFERRED]` from the recording.
- **Opened from Dashboard or a full screen window** (`_missionControlEnterOnDisplay:toUserSpace:fromNonUserSpace:dpSpaceChange:` @0x100146697): that space shrinks into its picture in the strip, while the first desktop is on the stage at once. The strip marks the space one came from.
- **Left to another space** (`_missionControlExitOnDisplay:toSpace:fromSpace:doSpaceChange:` @0x100147300): the chosen space grows from its picture to the whole screen, above the stage and below the Dock, in the overview's own time. Without a choice one returns to the space one came from (`exposeSpaceToSelect`, 0x10008fe49). Marks are off while it moves (`setDisableSelections:`).

## App Exposé [VERIFIED, unless marked]

Show Recents and Show All Windows. `_enterShowFrontWindowsForApplication:tile:duration:` @0x100143c47; port: `WindowOverview.qml` with `[window_overview.programs_only]`, `WindowOverviewDocuments.qml`, `WindowNamePlate.qml`.

- 0.25 s, ease-in-out. The desktop keeps its size and is darkened: `-[DPDesktopPicture setDarkened:]` @0x100202506 multiplies it by generic grey 0.4. The port lays a veil `#00000084` over it, from the picture of 2027-01-01, where the desktop is at 0.48 to 0.49 of itself. The menu bar is gone.
- The stage is the screen less the Dock, which it overlaps by 8 (0x10007b2d7); 5.5 % stay free (0x1000874be). It shows the program's windows of all desktops (0x10014846d).
- Grid (`_layoutWindows:createCells:` @0x100158f00): ceil(sqrt(n)) columns, then one row fewer as long as the windows' shown areas do not add up to less (0x10015413d). So three windows stand as two and one, four as two and two.
- Cell (0x100154571): 8 inside, the name on a plate 23 high, 8 above the cell's foot, and the window 12 above that. 12 bold on `expose-window-label.png`; no plate on a cell under 110 wide, and it goes while the pointer is on the window (0x100154aa6).
- Minimised windows, then recent documents, in a cover flow 25 above the stage's foot, max(128, min(200, 0.15 · height)) high (0x10014c9e4), under a line of dark and white at 20 % (0x10016895a).
- **More than fit** (`-[ECCoverFlowLayer _layoutGeometries]` 0x10017183b): floor(width / height) − 1 of them stand side by side; the next three at each end stand turned by 0.79 rad, seen from 420 away, 20 apart, without a name, the outermost of them invisible. The wheel moves the row by one, not with momentum (after 0x10016ef00); a click on a stack by a page (0x100173871). Ease-in-ease-out (0x1001724df) in 0.25 s, Core Animation's default `[INFERRED]`. The list of recent documents here ends at ten, so a stack is rarely seen.

## A shortcut lights its menu's title [VERIFIED]

HIToolbox, `HIMenuBar::HandleKeyboardEvent` 0x1731f8: when a key belongs to an item that is not disabled (`IsMenuKeyEvent`), the title of its menu is lit (`_HiliteMenuTitle`), the item's event is sent, and a timer that runs once puts the light out after 0.1 s (`UnhiliteTimer`). Not while a menu is open.

Port: `src/compositor/menu-keys/` watches the keys without taking them, `src/shell/native/menu-keys.cpp` and `MenuShortcuts.js` find the menu; theme `[panel] title_flash_ms`. **Differs:** a key held down does not light the title again.

## The Help menu's search [VERIFIED, unless marked]

`Shortcut.framework`, class `SCTSearchManager`. Port: `src/shell/MenuSearch*`, theme `[menu.search]`, config `[panel]`; compared with the picture of 2027-01-01.

- Nib: 350 x 31; label 46 x 17 at (55, 7), field 235 x 22 at (109, 5), size 12. The bar is `NSDrawHelpAreaBar` 0x5c6c: (100, 127, 245) to (40, 80, 242), last line (23, 62, 232).
- Results: the kind takes 30 % (11, grey 0.3, right), the name 70 % (12, with an icon of 16 at 7). Rows of 20, the first of a kind 24, later kinds 27. Behind the names black at 2 %, the line `#d6d6d6`.
- An item matches where the words begin a word of it; words in quotes match anywhere. Menus are read 10 deep, without hidden items and separators. The name shown is the last two parts of the path (0x4939).
- Marking a result opens the item's menu after 1 ms (0xd0bf) with a pointer of 100 x 32, 54 into the menu; it pops up in 0.2 s from a scale of 1.1 and then circles with a radius of 2, once in about 0.83 s `[INFERRED]`. Shadow 5 down, blur 18, 50 %.
- What was typed is forgotten 480 s after closing.
- The items below are smaller than in other menus: size 12, rows of 17 `[measured]`.
- ⌘? is a system-wide key that opens and shuts the menu (`_HandleHelpSymbolicHotKey` 0x1735e2, `SCTToggleHelpMenu`); an item that has this key does not show it (`SuppressValidatedItemCommandKey` 0x4fa48) [VERIFIED]. Port: the shell's action `help_menu`, on the Super key as for all system-wide keys. Ctrl+?, which is Command within programs here, still goes to the program.
- **Differs:** Help Topics are not searched, as there is no help index; more than ten results are cut off more simply.

## Quit in the application's menu [VERIFIED]

- It is the application's own item, last in its menu: `MainMenu.nib` of System Preferences has "Quit System Preferences", key `q`, mask 0x100000 (Command).
- AppKit looks it up by its action `terminate:` when the menu is set (`-[NSApplication setMainMenu:]`, block @0x3bc442) and, taking `q` with Command where the item has no key, puts an alternate after it for Option: "Quit and Keep Windows", or "Quit and Close All Windows" with `NSQuitAlwaysKeepsWindows` (also `validateMenuItem:` @0x2517bb). So there is one Quit to see, with its key.
- The port's panel provides the item, since many Linux programs export no such menu; a program's own is taken out of the list and is what choosing it runs (`src/shell/QuitItem.js`). The key shown is the one that quits, from `[shortcuts]`.
- Not in the port: the alternate, as windows are not restored.

## Which program a window belongs to (Linux)
Not from OS X, where a window belongs to its process's bundle. Here an entry is looked for by the window's app ID or WM_CLASS (`src/shell/ApplicationEntry.js`):

1. Quickshell's own lookup (entry ID, `StartupWMClass`).
2. The same without spaces, dots and dashes, then the entry's name, then its command if only one entry has it (`src/shell/EntryNames.js`). X11 programs made with Qt go by their full name: Free Download Manager's WM_CLASS is "Free Download Manager" under XWayland and `fdm` on Wayland.
3. A game's Steam number.
4. The systemd unit the window's process runs in, named after the entry (`src/shell/native/window-programs.cpp`). Only the process with the unit's first window counts, and never one started inside a unit of the session's own programs, so a game does not turn into its launcher.

## Force Quit [VERIFIED]

loginwindow's own window; addresses in `loginwindow.app`.

- `ProcessPanel.nib`; set up at 0x100020564, sorted at 0x100020b69, shown at 0x100020f57 with the program in front chosen. Finder stands last, and with it alone chosen the button says Relaunch.
- Force Quit (0x1000227ee) asks with a sheet first; the answer arrives at 0x100022efd.
- A program that hangs is red, with "(not responding)" behind its name.
- After the program in front is ended, the menu bar shows Finder's menus.
- Port: `src/shell/ForceQuitDialog.qml`, words and `restarted` in `[force_quit]`, measures in `[dialog.force_quit]`. **Differs:** the recording's sheet opens as a trapezoid, ours slides.
