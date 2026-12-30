# Dock and menu bar: 10.9.5 against the port

Audit of 2026-12-28. Sources: `Dock` (sha256 067591df…, x86_64, `__TEXT`
is Apple-protected and was read through IDA's Mach-O loader), `HIToolbox`,
`DockMenus.plist` with its English strings, and 2x screenshots of 10.9.
Databases and decompiled output stay outside git. Addresses are unslid.

## Menu bar

| What | 10.9.5 | Port (Sea Lion) | |
|---|---|---|---|
| Title pitch | `ceil(text width) + 18` [VERIFIED] `MeasureMenuTitle` @0x2389a, `GetThemeMenuTitleExtra` @0x23ca0 | the same since revision 47 (was + 20, not rounded) | matches |
| Apple title | starts at 10, 17 + 18 wide [VERIFIED] 0x23c48, table 0x296778 | first title lands at the same place | matches |
| Under the bar | the bar ends one device pixel short of its height; the window shadow shows there, no black line [VERIFIED on 2x screenshots], [INFERRED for 1x] | `separator = ["#00000090"]` since revision 48 (was black) | matches |
| Shadow below | darkens the desktop to about 0.65 at the bar | the same | matches |
| Apple menu | items, order, rows of 19, separators of 12, text inset 21, padding 4 [VERIFIED on screenshot] | the same | matches |

### Menus

All [VERIFIED] in HIToolbox unless marked.

- A submenu opens after 8 ticks (133 ms) of rest and closes as soon as its item is
  left, but not while the pointer moves towards it (60 ticks, `CheckDragging` @0x1ac3d3).
- Keys: arrows, Page Up and Down, Home and End (`HandleMenuNavigation` @0x1ad5d0).
  [UNKNOWN] when the mark wraps at the ends; the port always wraps.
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

Position, from the disassembly @0x75204–0x752e9 (constants read from the
binary: −10.0 @0x28f858, −11.0 @0x28f408, +10.0 @0x28f850):

- LTR: image **left** edge x = `ceil(itemRect.right − 10.0 − 11.0 − v68)`,
  where v68 = 0 for normal items (it is draw-info +20, used only by the
  scrolled-overflow version 1001). So the image starts 21pt left of the item's
  right edge.
- RTL: x = `itemRect.left + 10.0`.
- y = `itemRect.y + (itemRect.height − imageHeight) / 2` — vertically centred
  in the row, **not** rounded (only x is ceil'd).

The artwork [VERIFIED] is HIToolbox's `Extras2.rsrc` **`pxm#' 250
"MenuHierarchicalArrow"`, 8×10 px, 32 bpp, 6 parts** (decoded with
`re-workspace/mavericks/pxm.py`): parts 0–2 point right (0 = dark grey
#525253 normal, 1 = white for selected rows, 2 = dimmed ~50 % alpha
disabled), parts 3–5 are the left-pointing RTL mirrors in the same three
colorways. The triangle's ink fills the 8×10 box (the corner rows are faint).
The menu scroll arrows are `pxm#' 251/252` "MenuScrollingUpArrow" /
"MenuScrollingDownArrow" (12×12, 3 parts each). The check mark is a different
mechanism: `DrawItemContent` @0x764d0 draws the item's mark character (item
data +0x22, a UniChar) as text through `DrawMenuString` @0x8dbc1, and the
command key likewise (item data +36/+38, or a 2-UniChar CFString).

Reference-screenshot check [VERIFIED] (10.9.5 Retina capture, Apple menu open):
the arrow ink measures 16×18 device px (8×9 pt visible; the 8×10 image's faint
corner rows fall under the dark threshold), ink right edge 13 pt from the
menu's right edge, left edge 21 pt from it — exactly the formula above with an
8 pt wide image.

Port delta [VERIFIED]: the port draws a `Shape` triangle from the theme key
`submenu_arrow_shape = { width = 7, height = 9, end_inset = 13,
middle_above_baseline = 5 }` (`src/shell/MenuBox.qml`, arrow Shape ~line 660).
Measured in the sandboxed session (see RE_SPEC_MenuBar_Glass.md "Live
side-by-side verification"): port ink 13 device px wide vs the reference's 16,
and the port arrow sits ~0.75 pt lower relative to pixel-identical row text.
The original is an 8×10 image centred in the row; the port's 7×9
baseline-anchored triangle is an approximation. Documented as a known
difference (also listed under "Where the port still differs"); the user
chose to leave it unfixed — a future fix would either port pxm# 250 through
theme-installer as theme PNGs or retune the shape key.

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
  Menu Bar, Keyboard Preferences. The original shows a flag, the port two letters.

Not ported: Location, Browse Files, Wireless Diagnostics, and the extras for Time Machine,
displays and AirPlay.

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

## Dock: menus

From `DockMenus.plist` and the code that edits it. All [VERIFIED] unless marked.

- **Program** (`-[DOCKProcessTile createMenu:options:]` @0x1000c0845; one that is
  kept and runs, `-[DOCKFileTile ...]` @0x1000becb5): windows, the program's own
  items, Options (Keep in Dock, ticked when kept; Open at Login; Show in
  Finder), Show All Windows, Hide, Quit. Remove from Dock and Show Recents are
  dropped (below); 0x1000ce72b makes the ticked Keep in Dock remove it.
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
  Open.
- **Show Recents** (1044) is in the plist for both and always removed again:
  `sub_1000CE6EC(menu, 0x414)` at 0x1000c0905 and 0x1000bed52. No menu shows it.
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

## Where the port still differs

- An X11 program is only known to hang if it knows `_NET_WM_PING`; Mavericks asks the window server, which knows of every program.
- While files are held, a program's windows spring open, but a window in that
  view doesn't take them.
- Wayland has no hidden programs: Hide minimizes the windows, and the dock
  remembers which program it did that to.
- The submenu arrow is a drawn 7×9 pt triangle from the theme key
  `submenu_arrow_shape` instead of the original 8×10 px `pxm#' 250` image
  (see "The submenu arrow is a CoreUI image" above): measured 1 pt narrower
  and ~0.75 pt lower than the reference in the sandboxed side-by-side run.
  Documented as a known approximation; the user chose to leave it unfixed.

## Open

- Not audited: Graphite.

The label's font, once open here, is `.LucidaGrandeUI-Bold` 14: private type 0x3EA
[VERIFIED].

## Menu bar icons [VERIFIED]

SystemUIServer: `Autoload.plist`, `-[SUISStartupObject mapPosition:]` @0x10001bc45, `-[NSMenuToolbarView mouseDown:]` @0x100013ed3; HIToolbox for what menus share.

- Order, left to right: Time Machine, Bluetooth, Wi-Fi, Volume, Battery, input, clock, user, Spotlight, Notification Center. The user's own order is kept in `menuExtras`.
- Command and a drag move an icon; Escape puts it back; let go outside the bar it goes, with a poof. (The port draws no poof there.)
- The user's name is bold, 14 pt.
- A menu opens without an animation. The item chosen goes dark for 50 ms, is lit for 50 (`HIMenuView::SimulateHitSelf`), then the menu fades for 160 ms (`FadePlatformWindows`); the title stays lit until then. A menu that is dismissed fades too.
- Volume (`AppleVolumeItemView`): an upright slider, 21 x 100 in 30 x 104. Up and Down go 1/16, Page Up and Down to the ends, Command-Up and -Down unmute and mute. The wheel works in the open menu only. A change clicks once, about 0.2 s later; letting go of the mouse closes the menu. Shift or Option change the alert volume (not in the port).

## The menu bar over a full screen window [VERIFIED]

HIToolbox, `MenuBarInstance`: `UpdateAutoShowVisibility` @0x8a4f8, `SetShowHideTimer` @0x8a8d2, `Animate` @0x9795e, `BarAnimationTimer` @0x97b82, `_NSHooke1Transform` @0x97d25.

- Shows once the pointer is within 4 of the screen's top for 0.15 s.
- Hides once the pointer has left the bar, or the bar and the window's title bar with it (AppKit sets that height): after `0.15 + 0.35 * ((100 - d) / 100)^4` s for the distance d, at once beyond 100. Each movement starts the wait again.
- Not while a mouse button is down, a menu is open or the spaces are moving.
- Slides for 0.25 s along `(1 + sin(pi / 2 * (2t - 1))) / 2`, half a cosine wave ("Hooke 1"). The window's title bar follows the same value.

## Full screen [VERIFIED]

AppKit, `_NSFullScreenTransitionDuration` @0x31d2da, `-[_NSFullScreenTransitionOverlayWindow startEnter/ExitFullScreenAnimationWithDuration:...]` @0x8e3e2a, 0x8e47b4.

- 0.5 s (`NSFullScreenTransitionDuration` changes it) on Core Animation's default curve, (0.25, 0.1, 0.25, 1).
- A picture of the old window and one of the new both grow from the old frame to the new one; the old stays solid and the new fades in over it, for the whole time. Leaving is the same.
- [INFERRED] the spaces slide in the same time: the Dock runs that part, and it was not traced.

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
