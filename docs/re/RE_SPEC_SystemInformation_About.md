# RE_SPEC_SystemInformation_About — About This Mac, OS X 10.9.5

Two windows and the menu that opens them: the **classic panel** (loginwindow's, `darwinism-about-classic`) and the **tabbed window** (System Information's `SPInfoWindow`: Overview, Displays, Storage, Memory, Support, Service). The report window is in [RE_SPEC_SystemReport.md](RE_SPEC_SystemReport.md). Labels as in `AGENTS.md` §4. The code names some sections by their old numbers (U2b, U9), so those stay in the headings.

**Port:** `src/apps/about/` (`qml/Main.qml` classic panel, `qml/Mavericks.qml` tabbed window, `machine.cpp`, `storage_scanner.cpp`, `wellitem.cpp`), `[about]` and `[about_classic]` in the theme and config. **Tests:** `tests/test_about_*`, `tests/tst_about_separator.qml`.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)).

All six pages, the bar and a pressed tab were measured against the recording `2026-12-31 18-06-12` (1x, Aqua, active): places of texts, pictures, boxes and lines agree within a pixel, greys within 3 of 255. Small white text on the memory badge and tiles looks bolder there (font smoothing).

| Gap | Original | Port |
|---|---|---|
| Overview's picture | `imageNamed:@"NSComputer"`, fitted and centred | A Cinema Display (`ABOUT_PICTURE`). `NSComputer` is the Mac's model: a Mac Pro shows its tower `[VERIFIED — recording]`; a PC has none |
| Classic panel while a program starts | Progress bar and "Opening %@…" instead of the button; the panel closes | Nothing |
| Classic panel's tooltips, disabled buttons without the program | `AboutThisMac.strings` | Not shown |
| Classic panel, third click on the version | Serial Number | Version and Build only |
| License link | Opens `License.lpdf`, and the warranty if there | Plain text |
| Service: list of countries, sheet for the serial number | See Service | Box always shown, no sheet |
| Memory: the button for instructions | Hidden on Macs with soldered memory | Shown when a command is configured |
| Storage's scroll bar | Classic 15 pt bar when bars are always shown | Only the overlay state |
| Storage's resize indicator | AppKit's own at the bottom right | Not drawn |
| Zoom | Animated | Geometry only; timing not recovered |
| Tab labels' grey | Darkest 44 to 52 in the recording | `#3e3e3e` with `#ffffff8c` below `[INFERRED]` |
| Data Linux does not have | Built-in and Retina display, video memory, coverage | General wording, never invented |
| Not compared | Tabbed window beside a reference in inactive and Graphite | Reference pictures |

## Artifacts

| Artifact (in `../re-workspace/system/`) | SHA-256 |
|---|---|
| `System Information.app/Contents/MacOS/System Information` | `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b` |
| AppKit | `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37` |
| CoreUI | `b928618c86c56e8c083fdc81d9f97e99d3741ba58e53737a2bf18fe7d6a08881` |
| `loginwindow.app/.../English.lproj/AboutThisMac.nib`, `AboutThisMac.strings` | Essentials.pkg |
| HIToolbox `StandardMenus.nib`, `Extras2.rsrc` (`19b1c4e4ca09407af081f607e0d97e0ea65ebf9ef44ecd4aa66d6cd025ca6557`) | BaseSystem |

Databases: `ida/System Information.app.i64`, `ida/loginwindow.app.i64`, `ida/AppKit.framework.i64`.

# The classic panel

## What it is (V5) [VERIFIED — nib, disassembly]

- Apple menu › About This Mac sends the Apple event `aevt`/`abtm` to the system process (HIToolbox `SendCoreAppleEventToSystemProcess` 0x19f5ab), which is **loginwindow**. Its `AboutThisMacController` shows the panel: init 0x1000235bd, `showAboutWindow` 0x100023b64. With the default `NewAboutThisMac` it opens the tabbed window instead.
- `NSPanel`, style mask 147 (titled, closable, utility, non-activating), title "About This Mac", design frame 307×377, smallest 213×129. It can't be minimized.
- **No Dock icon**, and it is neither in the application switcher nor in Force Quit, since loginwindow is a program without a Dock icon. In the port: `[window] panel_app_ids`, `src/shell/PanelWindows.js`.
- Opening or clicking it leaves the front program as it is, and the menu bar with it.
- It is above ordinary windows (`kCGModalPanelWindowLevelKey`), below the Dock, the menu bar and menus, and stays when its program is not active.
- Asked for again while open, it closes and comes up anew where it was; otherwise it is centred.

## Rows, buttons and texts (V7, U1) [VERIFIED — `AboutThisMac.strings`, IDA]

- **Version**: a click goes round `Version %@`, `Build %@`, `Serial Number %@` (`toggleBuildField:` 0x10003ede4).
- **Processor**: the CPU description of AppleSystemInfo, in one of two formats by the number of CPUs. **Memory**.
- **Startup Disk**: the display name of `/`. Hidden, and the panel 28 pt shorter, when `/Volumes` has fewer than two entries.
- **L3 cache**: in the nib, but `l3CacheFieldString` 0x100024f86 always returns an empty text, so the row never shows and the panel is 14 pt shorter than in the nib.
- **Layout** (0x100023c76): labels and fields are sized to their text; the label column is as wide as its widest label, 5 pt before the fields; the block is centred with at least 40 pt at the sides, and the panel widens if it must.
- **Software Update...** and **More Info...** have three periods, not the ellipsis character. Tooltips `Open %@ to check for updated software`, `Open %@ for more information about your computer`. Each is off with a tooltip of its own when its program is missing (`This button is disabled because there is no System Information application.`).
- While the program starts, a progress bar and `Opening %@…` replace the button.
- **Footer**: `TM and © 1983-2014 Apple Inc.` (fixed text of `SystemVersion.plist`, with a hyphen) and `All Rights Reserved.  %@` (two spaces) with `License Agreement`, or `License and Warranty` when `/Library/Documentation` has a Warranty.pdf or .rtf. The link (0x10003f292) opens `License.lpdf` there, and the warranty too.
- Fonts: Lucida Grande 10, 11 and 12, labels bold 11.

**More Info… opens the tabbed window**, not the report: loginwindow (0x10003ee39) sends `messagestring = showProfileWindow` over XPC to `com.apple.systemprofiler` and closes the panel. System Information's `handleXPCMessage:` 0x100001870 accepts only that and shows `SPInfoWindow`, Overview first. A normal launch shows the report window. In the port: `[about_classic].more_command`, `[about].report_command`.

## Metrics (V5b) [VERIFIED — reference picture and nib]

Measured pixel-by-pixel from
`re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png`
(2880×1800 Retina; window at physical x=1132..1746, y=250..1008 → logical
307×379 at 2x). All values below are **logical pixels from the window's
top-left corner** (the 16pt utility title bar occupies y=0..16; content
coordinates are window-y minus 16). The nib archives bottom-left origins
within a 307×377 content view; the runtime window is 2px taller (window
border), and the controller repositions subviews at runtime — the reference
screenshot is the ground truth for the runtime layout.

| Element | Window-y (logical) | Content-y | Notes |
|---|---|---|---|
| Window size | 307 × 379 | — | nib design: 307×377 (+2 border) |
| Title bar | 0..16 | — | utility 16pt bar (pxm# 2210) |
| Close button (red) | x=6.0..16.5 | — | key-window variant2, ArtFile 2500 (17×17, 11×11 solid circle) |
| Minimize button (grey) | x=24.0..35.0 | — | disabled (no Miniaturizable bit), variant2 ArtFile 2569 |
| Zoom button (grey) | x=42.0..53.0 | — | disabled (fixed size), variant2 ArtFile 2572 |
| Apple logo | y=45..122.5 | 29..106.5 | within MacOSX.tiff (214×124) |
| "OS X" wordmark | y=135.5..155 | 119.5..139 | within MacOSX.tiff |
| "Version 10.9.5" | y=167.5..175.5 | 151.5..159.5 | Lucida Grande 12, grey #808080 |
| Software Update... button | y=188..205 | 172..189 | visible bevel 18pt tall, 122 wide, centred x=92.5..214.5; item = the nib's 133x28 frame at x=87, top at content 169 |
| Processor row | y=227.5..235.5 | 211.5..219.5 | label bold 11, value regular 11 |
| Memory row | y=255.5..264.5 | 239.5..248.5 | pitch 28 from Processor |
| Startup Disk row | y=283.5..293.5 | 267.5..277.5 | pitch 28 from Memory |
| More Info... button | y=306..323 | 290..307 | same metrics as Software Update; item top at content 287 |
| Footer line 1 | y=342.. | 326.. | Lucida Grande 10, grey #808080 |
| Footer line 2 | y=~355..364.5 | ~339..348.5 | footer pitch 13 |

**Button frames and artwork** [VERIFIED, nib re-decoded this
audit]: AboutThisMac.nib (loginwindow English.lproj) archives BOTH buttons
as **133x28 frames at x=87** — `softwareUpdateButton` NSButton#101
`{{87, 27}, {133, 28}}` inside the topHalfGroupView, `moreInfoButton`
NSButton#38 `{{87, 49}, {133, 28}}` in the content view (bottom-left
origins; 87 = (307-133)/2, centred). The NSSmallControlSize push button
artwork (`pushbutton-clear-small`, ArtFile 1460) is **44x27 px**: fully
transparent padding in columns 0..4 and 39..43 and rows 0..2 and 22..26,
the visible bevel in **rows 3..20 (18px) and columns 5..38 (34px)**, one
soft shadow row (21, alpha 15) below it. The ArtFile index lists the
picture as three columns of widths **[17, 10, 17]** — the 9-slice caps.
Drawn 1:1 in the nib's 133-wide frame (caps 17+17, middle stretched), the
bevel lands at frame x+5..x+127 = **122 wide**, exactly the reference's
121.5-122pt span at absolute x=92..214; vertically the bevel sits at frame
rows 3..20, so a frame top at content 169 puts the bevel's top border on
the reference's 172 (More Info: frame top 287, bevel 290). The label
baseline sits on the frame's row **15.5** (reference glyphs: caps on rows
7..15.5, centred in the bevel). The port therefore emits
`button_width = 133`, `button_height = 27` (the artwork's own rows — the
nib frame's 28th row is transparent slack — so the BorderImage renders
1:1 and the 1px border stays crisp), `update_button_top = 169`,
`more_button_gap = 6`, `footer_gap = 12` (footer column still starts at
content 326, window still 379 tall) and `button_text_baseline_row = 15.5`.

**Title bar buttons**: the pictures of the key utility window are ArtFile 2500 (close, red), 2580 and 2582, 17×17 with a circle of 11×11; here minimize and zoom are disabled (2569, 2572). All of them: [Chrome](RE_SPEC_Mavericks_Chrome.md) §6.

# The Apple menu

## The template (V6) [VERIFIED — `StandardMenus.nib`, menu -21629]

1. About This Mac (`abtm`, dynamic)
2. System Information… (`spro`, dynamic)
3. Software Update… (`swup`)
4. Mac OS X Software… (`soft`)
5. — separator —
6. System Preferences… (`sysp`)
7. Dock (`dock`) + submenu (Turn Hiding On `dokh`, Turn Magnification On
   `dokm`, sep `dpos`, Position on Left/Bottom/Right `dlft`/`dbtm`/`drig`,
   sep `dpfs`, Dock Preferences… `dokp`)
8. Location (`loca`) + submenu (sep, Network Preferences… `nprf`)
9. — separator —
10. Recent Items (`rcnt`) + submenu (Applications `apps`, sep `apsp`,
    Documents `docs`, sep `dcsp`, Servers `serv`, sep `srsp`, Clear Menu `clri`)
11. — separator (`rctd`) —
12. Force Quit… (`apwn`, dynamic) / Force Quit %@ (`exit`, dynamic)
13. — separator —
14. Sleep (`slep`)
15. Restart… (`rrst`, dynamic) / Restart (`rest`, dynamic)
16. Shut Down… (`rsdn`, dynamic) / Shut Down (`shut`, dynamic)
17. — separator —
18. Log Out %@… (`logo`, dynamic) / Log Out %@ (`rlgo`, dynamic)

- `soft` is titled **App Store…** at runtime (`Menus.strings`), and Location carries the location's name.
- There is no Lock Screen item in 10.9.
- `dynamic` items form groups of which one shows, by the held keys (`UpdateMenuDynamicItems` 0x8e047). System Information… needs Command and Option (`keyEquivalentModifier` 0x180000), so it takes the place of About This Mac while they are held and opens `com.apple.SystemProfiler`.

What the port does with these items is in [RE_SPEC_Dock_MenuBar.md](RE_SPEC_Dock_MenuBar.md).

# The tabbed window

## Window, tabs and zoom [VERIFIED]

- `SPInfoWindow.nib`: 586×502, title "About This Mac", style mask 4103 (titled, closable, miniaturizable, unified title and toolbar). Never a full screen button. Not in the Window menu. Its application menu is "System Information".
- Toolbar `AboutThisMacToolbar`: labels only in the system's own face (`.LucidaGrandeUI` 11, narrower than Lucida Grande; the tabs' places in the recording fit only it), regular size, order Overview, Displays, Storage, Memory, flexible space, Support, Service.
- `viewForCategory:` 0x100002506: Support is `SPInfoDiagnosticView`, Service is `SPInfoAppleCareView`.
- From the recording (1x): the well has 18 rows from the toolbar's top, darkest between the 9th and 10th, and ends above the bar's last three; labels begin 5 from their tab's left edge; a tab held down has white letters over the dark shadow, without emboss, and no well. `[VERIFIED — recording]`
- Heights of the pages: Overview 290, Displays 387, Storage by its disks (see Storage, Heights), Memory 167 + 58 × rows, Support 310, Service 372.
- **Only Storage can be resized, and only in height** (`showCategory:animateResize:` 0x100002352 gives it `NSResizableWindowMask` and the resize indicator; `windowDidLoad` 0x100001c3b sets equal smallest and largest widths). Smallest height 226.0 (constant at 0x100018bf8).
- The only `setEnabled:` in the program turns the minimize button off in the installer.
- On Wayland, `showMaximized()` ignores the fixed width and `QWindow::resize()` does not reach the compositor. The port zooms with the compositor's `window-rules/configure-view`, keeps the width, restores the earlier frame, and gives each request a number and a time limit.

## The selected tab (U2b) [VERIFIED — AppKit and CoreUI, disassembly]
The well behind the selected tab is **drawn by code**, five vertical strips with gradients; there is no picture to extract. (`pxm#` 5470 `ToolbarSelectionWell` in `Extras2.rsrc`, nine parts of 7×7, is only for HUD windows and windows that draw themselves; the theme keeps it as the fallback for themes without the `tab_well_*` keys.)

**Entry point.** `-[NSToolbarItemViewer drawSelectionIndicatorInRect:]`
@`0x760efb` intersects the rect with `[self bounds]` and calls
`-[NSToolbarItemViewer _drawSelectionIndicatorInRect:clipRect:]` @`0x7608f7`
(also called from the `updateLayer` block @`0x760f92`). The private method
returns immediately when the intersected rect is empty
(`NSIntersectionRect`/`NSIsEmptyRect`), then branches three ways:

1. **Leopard/CoreUI well path** — taken when
   `[self _useLeopardToolbarSelectionHighlight]` @`0x760891` returns YES.
   That method returns `[window _isDarkWindow]` (selector `window` then
   `_isDarkWindow`; window nil → `__NSUseLeopardWindowValues` @`0x3e709`,
   which always returns 1).
   - `-[NSWindow _isDarkWindow]` @`0x50c3d` =
     `(styleMask & 0x2000) == 0 && ![self _usesCustomDrawing]`.
     Bit `0x2000` is **NSHUDWindowMask** — verified via
     `-[NSThemeFrame _isHUDWindow]` @`0x45a51` = `(styleMask >> 13) & 1`.
   - `-[NSWindow _usesCustomDrawing]` @`0x50c89` returns YES only when the
     window's border view is not a member of the standard frame classes
     (`NSThemeFrame`, `NSGrayFrame`, and a third standard frame class;
     `isMemberOfClass:` checks). A plain `NSWindow` → NO.
   - The path computes `flags = 1`, or `flags = 4` when the window exists and
     `[window _hasActiveAppearanceIgnoringKeyFocus]` returns NO
     (`sete` + `lea rdi,[rax+2*rax+1]` @`0x7609e9`–`0x7609ef`), then calls
     **`_NSDrawToolbarSelectionWell`** @`0x8732ef`.
2. **Square path** — when the Leopard check fails and
   `[self _useSquareToolbarSelectionHighlight]` @`0x7608ce` returns YES
   (that method returns `[toolbarView _windowWantsSquareToolbarSelectionHighlight]`
   @`0x767900` = `(_tbvFlags >> 28) & 1`). Draws three
   `NSRectFillUsingOperation(..., NSCompositeSourceOver)` fills with
   `[NSColor colorWithCalibratedWhite:0 alpha:A]` (`set`): black α=**0.25**
   on the rect, black α=**0.25** again on the rect shifted by
   `(width − 1, −1)` (constants @`0xa3f0a0` = −1.0), then black α=**0.1**
   on the rect inset by `dx=1, dy=0` (`NSInsetRect`, constants @`0xa3f030` =
   0.1, @`0xa3f078` = 1.0).
3. **Default nine-part path** — otherwise. Nine calls to
   `__NSGetThemePartImages(0x77, 0, state)` @`0x7b8d4b` with
   `state ∈ {0x0000, 0x1000, …, 0x8000}` (one per part), then
   `__NSDrawNinePartImage` @`0x316e71` with the nine images, the rect, the
   `[self isFlipped]` byte (msgref @`0xd01e80`) and a 0 flag.
   `__NSGetThemePartImages(kind, variant, state)` tail-jumps to
   `_GetThemeImage @0x99356` with the packed id `(kind << 19) + variant +
   state`; `_GetThemeImage` looks the id up in `_gThemeResourceTable`
   @`0xa45fc0` (16-byte entries `{qword key; i16 rsrcID; i16 variant; …}`,
   sentinel-terminated, 1944 entries). **Verified table dump**: all nine
   kind-`0x77` keys map to **rsrcID 5470, variants 0–8** — i.e. the nine
   parts of HIToolbox pxm# 5470 (`ToolbarSelectionWell`, U2). Variant order
   vs state: `0x1000→0, 0x8000→1, 0x7000→2, 0x2000→3, 0x0000→4, 0x6000→5,
   0x3000→6, 0x4000→7, 0x5000→8`. No other table entry references rsrcID
   5470, and a full scan of every HIToolbox `.rsrc` resource fork
   (Extras2.rsrc + HIToolbox.rsrc, all types) finds **exactly one**
   `ToolbarSelectionWell` resource — there is no inactive pxm variant.

**`_NSDrawToolbarSelectionWell` @`0x8732ef`** (flags in `edi`, rect and
extra args on the stack): `flags & 4` selects between two CoreUI GOT slots
— `llvm-objdump --macho --bind` resolves them as `_kCUIStateActive`
(@`0xb78178`), `_kCUIStateInactive` (@`0xb78190`), `_kCUIStateKey`
(@`0xb78198`) and `_kCUIWidgetToolbarItemWell` (@`0xb78530`) — then
tail-calls `_drawNamedBackground3` @`0x871eaf` with
`(widget, key, value, 0, 0, 0, rect…, …)`. The CoreUI constants are
CFStrings (read from CoreUI's `__DATA`): `kCUIStateKey` = **"state"**,
`kCUIStateActive` = **"normal"**, `kCUIStateInactive` = **"inactive"**,
`kCUIWidgetToolbarItemWell` = **"kCUIWidgetToolbarItemWell"**. So the well
is CoreUI's named-widget rendition *ToolbarItemWell* with
`state=normal` (active window) or `state=inactive` (inactive window); the
pixels come from CoreUI's art stores
(`CoreUI.framework/Resources/ArtFile.bin`, `SArtFile.bin`,
`ArtFile200.bin`).

**Which path the About This Mac tabbed window takes — [VERIFIED]**:
`System Information.app/Contents/Resources/English.lproj/SPInfoWindow.nib`
(keyed archive, parsed with plistlib) archives `NSWindowStyleMask` =
**4103 (`0x1007`)** = titled|closable|miniaturizable|unifiedTitleAndToolbar
(no HUD bit), `NSWindowClass` = `NSWindow` (standard frame →
`_usesCustomDrawing` = NO), window rect `{{605, 388}, {586, 502}}`, title
"About This Mac", and an `NSToolbar` with identifier
**`AboutThisMacToolbar`**, `NSToolbarDisplayMode` = **3** (label only),
`NSToolbarSizeMode` = 1 (regular), `NSToolbarShowsBaselineSeparator` = YES,
`NSToolbarAllowsUserCustomization` = NO, and six selectable items
(Overview/Displays/Storage/Memory/Service/Support; the flexible space is
not selectable). Therefore `_isDarkWindow` = YES →
`_useLeopardToolbarSelectionHighlight` = YES → **the selected tab's well is
the CoreUI ToolbarItemWell rendition with state normal/inactive chosen by
`_hasActiveAppearanceIgnoringKeyFocus`** — not the pxm# 5470 nine-part
picture, which is only the fallback for HUD/custom-drawing windows (path 3)
and the square fills (path 2).

How CoreUI draws it:

1. **Renderer selection.** AppKit `_drawNamedBackground3` @`0x871eaf`
   builds a CFDictionary whose only effective entries are
   `widget`/`flipped`/`state` (the remaining 3 of 6 pairs are NULL and are
   trimmed by the backward NULL scan @`0x8720e0`). CoreUI
   `CUIRenderer::Create` @`0x53a0` picks `CUICoreThemeRenderer` only when
   `kCUIRendererThemeFileBundleIdentifierKey`/`kCUIRendererThemeFileURLKey`
   is present, and `CUIWhiteArtFileRenderer` only for the explicit
   alternate-white-controls key — neither is set here, so the renderer is
   **`CUIArtFileRenderer`** (vtable @`0x106100`). `__CUIUseArtFile`
   @`0x38d03` unconditionally returns 1.
2. **Dispatch.** `CUIRenderer::Draw` @`0x7e30` calls vtable+0x18 =
   `DecodeToCUIInfo` @`0x691a` (widget map ID **398** = `kCUIWidgetToolbarItemWell`,
   state map ID **207** `normal` / **210** `inactive` at CUIInfo offset
   0x50; rect at +0x8/+0x10/+0x18/+0x20; CGContext at +0x48; scale at
   +0xd0), then vtable+0x40 = `CUIArtFileRenderer::Draw` @`0x2b140`, whose
   switch sends case **0x18e (398)** to **`DrawToolbarItemWell` @`0x3df32`**.
   (The `CUIGetImageIDForMapID`→`kCUIImageEntries`→SArtFile image path is
   only for `image.*` widgets, e.g. map ID 362 — not for named widgets.)
3. **Procedural algorithm** (`DrawToolbarItemWell` @`0x3df32`, constants in
   CoreUI `__DATA` — all verified by raw disassembly + data dumps):
   - `px = (scale > 1.0) ? 1.0 : 0.0` (doubles @`0xcb900`=0.0,
     @`0xcb908`=1.0, compared against 1.0 @`0xcb680`);
   - `off = (state == 210) ? 96 : 0` bytes (`cmp [desc+0x50], 0xd2`;
     `lea r13,[rax+2*rax]; shl r13,5` = 3 × 32-byte colors) — i.e. the
     inactive state uses colors 3–5 of each 6-color blob;
   - five `ShadeRectMulti` @`0x3dae8` calls, each clipping to its rect and
     drawing a **vertical axial gradient** (`CGShadingCreateAxial` from
     `(rect.x, rect.y)` to `(CGRectGetMinX, CGRectGetMaxY)` — stubs resolved
     via the lazy-bind table: `0xb1d0e`=MinX, `0xb1cfc`=MaxY,
     `0xb1cf6`=MaxX, `0xb1d62`=CGShadingCreateAxial) with 3 stops at
     positions **(0.0, 0.5, 1.0)** (doubles @`0xcc230/0xcc238/0xcc240`),
     GenericRGB colorspace, extend=false. `MultiGradientEvaluate` @`0x3e2a2`
     linearly lerps non-premultiplied RGBA between adjacent stops; because
     positions[2] = 1.0 ≥ any clamped input, only stops 0–2 are ever
     evaluated (the count=6 over-read past the stack blobs is dead code).
   - Geometry (x, y, W, H = descriptor rect; all five strips are full
     height H and vertically symmetric, so context flip direction is moot):
     | # | rect | colors (normal → inactive) |
     |---|------|------------------------------|
     | 1 | `(x, y, 1, H)` left edge | A: `(0,0,0,0)` → `(48,48,48,176/255)` @50% → `(0,0,0,0)`; inactive α **88/255** |
     | 2 | `(x+W-1-px, y, 1, H)` right edge | same A |
     | 3 | `(x+1, y, 1, H)` left inner | B: `(0,0,0,0)` → `(48,48,48,96/255)` @50% → `(0,0,0,0)`; inactive α **48/255** |
     | 4 | `(x+W-2-px, y, 1, H)` right inner | same B |
     | 5 | `(x+2, y, W-4-px, H)` middle | C: `(80,80,80,0)` → `(96,96,96,96/255)` @50% → `(80,80,80,0)`; inactive mid `(96,96,96,48/255)` |
   - Color blobs (192 bytes = 6 × 32-byte CGRGBA of 4 doubles each) at
     CoreUI `0xcbff0` (A), `0xcc0b0` (B), `0xcc170` (C) — slices of the
     static `DrawGradient::kPairs` array; inactive alphas are exactly half
     the normal ones (176→88, 96→48). Metric doubles: `0xcb688`=−1.0,
     `0xcb6c8`=2.0, `0xcb6d8`=−2.0, `0xcb6c0`=−4.0.
   - Visual result: a soft, vertically symmetric dark band peaking at 50%
     height — strongest (α≈0.69 normal / 0.35 inactive) in the 1pt edge
     columns, α≈0.38/0.19 in the next columns, and a gray(96) α≈0.38/0.19
     middle fill fading to transparent gray(80) at top and bottom. No
     rounded corners, no white bottom highlight — unlike pxm# 5470.
4. **State selection** (re-verified): `_NSDrawToolbarSelectionWell`
   gets `flags=1` (active window) or `flags=4` (window exists and
   `-[NSWindow _hasActiveAppearanceIgnoringKeyFocus]` = NO);
   `flags & 4` picks `kCUIStateInactive` ("inactive") vs `kCUIStateActive`
   ("normal"). `__NSUseLeopardWindowValues` @`0x3e709` returns 1 always;
   `-[NSWindow _isDarkWindow]` @`0x50c3d` =
   `__NSUseLeopardWindowValues() && !(styleMask & 0x2000) &&
   !_usesCustomDrawing()` (raw disassembly re-checked); the About window
   (styleMask 0x1007, standard frame) therefore takes the CoreUI path in
   both window-active states.

**Port consequence**: both active and inactive selected-tab wells must be
painted with the procedural 5-strip gradient above (theme-key driven), not
with the pxm# 5470 bitmap (which remains correct only for the path-3
HUD/custom-drawing fallback) and not with the old inactive gradient keys.

## Labels, legend and capacity bar (U5) [VERIFIED — disassembly]

Resolved by disassembling AppKit 10.9.5 (`vmaddr == fileoff`) and
System Information.app with llvm-objdump plus Mach-O selref/classref
resolvers; Ghidra decompiles in `re-workspace/mavericks/decomp/ak1_*.c`.

**Label font.** `-[NSToolbarItemViewer _labelFont]` @`0x1355cb` =
`+[NSFont toolbarLabelFontOfSize:`
`+[NSFont toolbarLabelFontSizeForToolbarSizeMode: sizeMode]]`.
`toolbarLabelFontSizeForToolbarSizeMode:` @`0x12bae4` reads
`___NSSpecialFontTable` entry `0x10 | (sizeMode == 2)` at +0x10: entry 16 =
**11.0pt** for regular size mode (the nib's `NSToolbarSizeMode` = 1),
entry 17 = 10.0pt for small. `toolbarLabelFontOfSize:` @`0x12bb13` maps
the size to meta-font type `0x11` (or `0x12` when size == 10.0) via
`___NSGetMetaFontInstance` @`0x474f0` — the system UI font (Lucida
Grande on 10.9). The port uses 11.

**Item width.** `-[NSToolbarItem _interlabelPadding]` @`0x75e872` returns
**0.0** (`xorps xmm0`). `_widthRequiredForLabelLayout` @`0x75fa76`
(Ghidra: `decomp/ak1_75fa76.c`) = interlabelPadding + Σ over label views
of `[labelView cell] cellSize`.width (display-scale rounded), then the
max over `[item _allPossibleLabelsToFit]` (each candidate label is set on
the last label view's cell and measured). So the item's content width is
the widest possible label's cell size; the remaining per-item padding
comes from `NSToolbarView`'s metrics (`__NSToolbarMetricsGetDefault`
@`0x1380e6` → `defaultAquaMetrics` @`0xa45330`, {4, 4, 1, 0, 0, 3, 1, 1}):
an item is `ceil(text + 4) + 6` wide, 2 at each side from the cell and 3 from
the metrics [INFERRED which entries; the widths 59, 54 and 51 of Overview,
Displays and Storage are VERIFIED on a screenshot of a running 10.9.5].
`labelViewClass` @`0x134f3f` = `_NSToolbarItemViewerLabelView`; its cell
is `_NSToolbarItemViewerLabelCell`.

**Pressed state = text shadow only, no background.**
`-[_NSToolbarItemViewerLabelCell drawInteriorWithFrame:inView:]`
@`0x758f3f`: when `[self cellAttribute:5]` is true it wraps the super
draw in `saveGraphicsState`/`restoreGraphicsState` and calls
`__NSSetToolbarLabelShadowTextAttributes` @`0x758db3`. `cellAttribute:`
→ `__NXGetCellParam` @`0x3136e2`; param 5 = `_cFlags` **bit 1**, which
`-[NSToolbarItemViewer _setHighlighted:pieces:forItemAtIndex:displayNow:]`
@`0x7611d6` sets via `setCellAttribute:5 to:` — called from
`-[NSToolbarItemViewer mouseDown:]` @`0x30bbeb`, i.e. the flag is the
mouse-pressed state. `__NSSetToolbarLabelShadowTextAttributes` =
`CGStyleCreateShadow(&template)` (cached) then
`CGContextSetStyle([[[NSGraphicsContext currentContext] graphicsPort]],
style)`. The AppKit template @`0xd20758` =
`{0.0, 45.0, 90.0, 0.3, 1.0, 1.0, 1.0}`; decoding via CoreGraphics
`CGStyleCreateShadowWithColor` @`0x5fb3f` and `CGStyleCreateShadow2`
@`0x5fa5a` (which builds the same template from
`atan2(offset)`-in-degrees **+ 180**, the offset magnitude, and the blur):
style fields = const 45.0, angle 90.0 → raw direction **−90°** (1pt
below the glyphs in the view's y-up drawing space), magnitude **1.0**,
`1 − alpha` = **0.3** → shadow color **black @ 0.7**, blur **1.0**.
`-[_NSToolbarItemViewerLabelView _highlightColorForCell:]` @`0x75eddd`
returns **nil** — the original draws no pressed background. The port
draws a 1pt-down shadow copy of the label
(`tab_label_shadow_color`, hard-edged approximation of the blurred
original — the blur itself is not reproducible with plain QML Text).

**Legend swatches.** `-[SPInfoCapacityBarLabel drawRect:]` @`0x10000b9fd`:
saveGraphicsState; stroke color = `colorWithDeviceWhite:0.0 alpha:0.5`
(black @ 50%); fill = the shared color-table color for `[self
colorIndex]` (`FUN_10000b975`); `NSInsetRect(bounds, 0.5, 0.5)`;
`+[NSBezierPath setDefaultLineWidth:0.5]`; `fillRect:` then `strokeRect:`
on the inset rect; restoreGraphicsState. So each 10×10 swatch is the
category color with a **0.5pt black-50% hairline border** — in the port
`storage_swatch_border_color` = `#00000080`, drawn as a 1pt edge half
covered by the color and by the line.

**Capacity bar re-verified line-by-line** (`SPInfoCapacityBarView
drawRect:` @`0x10000aeb7`; `isFlipped` @`0x1000085c5` returns **NO** —
y-up coordinates, so the recipe reads as an inset groove: shadow at the
top inner edge, highlight at the bottom): track = rounded rect radius
3.0 filled `colorWithDeviceWhite:0.9 alpha:1.0` (**opaque #e6e6e6** —
white component 0.9, alpha 1.0); inset rect `{x+1, y+1, w−2, h−1}`
filled black @ 0.25 and used as the clip; segment loop over color
indices 0..6, each `_values[i] > 0` segment filled from the cursor to
`inset.x + inset.w × min(1, cumulativeFraction)`; then the "Other"
segment in color index 7 (#e7d741) from the cursor to
`inset.x + inset.w × _percentUsed` (clamped ≤ 1); if `_percentUsed <
1.0` the free remainder gets an NSGradient `white 0.8 → white 0.95`
(**opaque #cccccc → #f2f2f2**, angle −90° = 0.8 at the top) plus a 1pt
black @ 0.05 boundary line at its left edge; then the overlays: white @
0.2 line at `{ix+2, iy+1, iw−4, 1}`, black @ 0.025 line at
`{ix+2, iy+2, iw−4, 1}`, a 5pt top inner-shadow gradient black @ 0.33 →
clearColor at `{ix+1, iy+ih−5, iw−2, 5}` angle −90°, a 2pt right shade
black @ 0.2 → clear angle 180° at `{ix+iw−2, iy, 2, ih}`, a 3pt left
shade black @ 0.33 → clear angle 0° at `{ix, iy, 3, ih}`, and 1pt border
lines black @ 0.33 top/bottom (`{ix+1, iy, iw−2, 1}` and
`{ix+1, iy+ih−1, iw−2, 1}`) and black @ 0.2 left/right
(`{ix, iy+1, 1, ih−2}` and `{ix+iw−1, iy+1, 1, ih−2}`), all inside the
clip, then restoreGraphicsState. The port's Canvas recipe in
`Mavericks.qml` matches this element-for-element. _values[5]/[6] (black) and table index 8 (#e9e9e9)
are never set by `scanDone:` and unused by the loop.

## Title and toolbar as one ramp (U9) [VERIFIED — running session]

The original draws both with one gradient of CoreUI (`_drawUnifiedToolbarWithState:inFrame:` 0x264b30), without a line between them; see [Chrome](RE_SPEC_Mavericks_Chrome.md) §7. The bar has 43 rows, its line included, so the toolbar has 21 under the title bar's 22. In the port they are two gradients that meet at `#cecece` (inactive `#ececec`): Chrome §7's greys (234, 207, 191, 176 at 0, .5, .75, 1) over this window's 43 rows. The recording `2026-12-31 18-06-12` has the same ramp.

On that screenshot the first tab starts 4 from the window's left edge and the last ends 4 from its right one. The labels stand on row 12 of the toolbar.

## Separators [VERIFIED — `SPInfoSeparator drawRect:` 0x100006775]

One pixel at the top of the view (at the left of a vertical one), calibrated white 0.6 (`#aaaaaa` in sRGB; the recording agrees): the middle third with alpha 0.5, the outer thirds fading to alpha 0. In the port `InfoSeparator.qml`.

## Overview (U7) [VERIFIED — `SPInfoSystemView.nib`, 586×290]

From the top left:
- Picture (30, 21) 248×248, fitted up or down and centred.
- Heading (305, 25), model (305, 56), rows at y 97, 123, 149, 175, 201, each 14 high from x 306. On every page a text field's letters begin 2 in from its frame; the heading's stand one higher than Qt puts them (recording).
- `System Report…` (303, 238) 114×28 and `Software Update…` (419, 238) 125×28, 11 pt, with the ellipsis character.

## Displays [VERIFIED — `SPInfoDisplayView.nib`, `SPInfoDisplayCell.nib`, disassembly]

Decoded `SPInfoDisplayView.nib`, `SPInfoDisplayCell.nib` (compact keyed-archive
dump) and disassembled `SPInfoDisplayView updateDisplay:` @0x1000055c9,
`SPInfoDisplayCell setDevice:` @0x100018211, `+createViewForDevice:` @0x10001818a,
`SPInfoDisplayDevice displayName` @0x100005d24, `gfxDisplayName` @0x100005ebf,
`sizeString` @0x100005f22, and AppKit `NSView _autoSizeView:::::` @0xe1103
(the autoresizing algorithm). Binary SHA-256 822caed2… (see Artifact identity).

### View level [VERIFIED]
- View 586×387. Scroll view `_viewScroller` {{0,46},{592,341}} (top-left y=0,
  592×341) holding doc view `_viewHolder`; "No displays detected" `_noDisplaysText`
  {{108,207},{371,17}} → top-left (108,163), font .LucidaGrandeUI 13, color
  disabledControlTextColor (white 0.3333 = #555555); "Displays Preferences…"
  `_displayPrefsButton` {{393,12},{183,32}} → top-left (393,343), regular 32pt
  button, action `launchDisplayPrefs:`. Port matches all of these.
- Runtime cell geometry (updateDisplay:): `contentWidth = [scrollView contentSize].width`;
  cellWidth = contentWidth−50 (1 display) / floor((contentWidth−10)×0.5)−20 (2) /
  floor((contentWidth−10)×0.5)−30 (≥3); initial x = 20 (1–2 displays) / 0 (≥3);
  cells placed left-to-right (x += cellWidth), each `setFrame:{x, oldY, cellWidth,
  oldHeight}` then `layout` (NSView Auto Layout pass, 10.9 NSView has `-layout`)
  then added to the holder. Constants @0x100018af8=0.5, 0x100018b18=−10,
  0x100018b20=−30, 0x100018b28=−20, 0x100018b30=20, 0x100018b38=−40.
  The port's `displayCellWidth`/`displayInitialX` match exactly. [INFERRED]
  contentSize = full 592 under overlay scrollers (10.9 default); with
  always-show scrollers it would be 577 and cells 15pt narrower.

### Cell level [VERIFIED]
- Design cell 400×340; runtime height stays 340 (setFrame keeps old height), so
  vertical positions never move; only width-driven horizontal moves occur.
- Image `_displayImage` {{77,151},{246,174}} → top-left y=15, mask
  MinX|MaxX|MinY → centered (equal 77/77 margins), top-anchored.
- `SPInfoSeparator` {{3,124},{394,7}} → top-left y=209, mask WidthSizable|MinY →
  width = cellWidth−6, x=3, top-anchored.
- Text container {{51,8},{306,104}} → top-left y=228, mask MinX|MaxX|MinY.
  AppKit distributes width delta **proportionally to current flexible-part
  sizes** (`_autoSizeView:::::` pattern-5 block @0xe1281; equal 0.5 split only
  when the total is 0): containerX = (cellWidth−306) × 51/(400−306) =
  (cellWidth−306)×51/94.
- Texts inside the container (mask MaxX|MinY → left/top anchored): container-rel
  {{27,79},{272,19}} name, {{27,57},{272,14}} size, {{27,37},{272,14}} gfx,
  {{27,9},{100,20}} manual button → absolute top-left y = 234 / 261 / 281 / 303,
  x = containerX+27.

### Fonts [VERIFIED — setDevice: changes no fonts]
- `_nameField`: **.LucidaGrandeUI-Bold 16.0**.
- `_sizeField`/`_gfxField`: .LucidaGrandeUI 11.0.
- `_manualButton` (SPInfoLinkButton, image Arrow_Right, action `openManual:`):
  .LucidaGrandeUI 11.0.
- `_noDisplaysText`: 13.0, #555555 (the port uses the theme's secondary color).

### Texts [VERIFIED]
- name = `[device displayName]` (@0x100005d24): lowercased `_name` searched for
  "display"; if `_isBuiltIn`: `_isRetina` → DISP_BUILTIN_RETINA ("Built-in
  Retina Display"), else `[ASI_CopyComputerModelName() hasPrefix:"MacBook"]` →
  DISP_BUILTIN_STD ("Built-in Display"), else DISP_BUILTIN_DISP
  ("Built-in %@ Display") when "display" absent / DISP_BUILTIN ("Built-in %@")
  when present; else if `_isApple` and "apple" absent from the name:
  DISP_APPLE_DISP ("Apple %@ Display") / DISP_APPLE ("Apple %@") by the same
  "display" test; else if "display" absent: DISP_DISPLAY ("%@ Display");
  else the name is returned unchanged. Formats via
  `stringWithFormat:[self localizedString:key], _name`.
- size = `[device sizeString]` (@0x100005f22):
  `stringWithFormat(DISP_W_H="%@ x %@", localizedStringFromNumber(numberWithLong(round(hwBounds.size.width)), numberStyle:0 /*NoStyle*/), …height…)`;
  when `_isBuiltIn`, an inch number is scanned out of
  `ASI_CopyComputerModelName()` around "-inch" (digits/dots walked backward,
  validated 2.0 < inch < 50.0, constants @0x100018bb0/0x100018b60) and composed
  via DISP_INCH="%@-inch" + DISP_SIZE_RES="%@ (%@)" → "27-inch (2560 x 1440)"
  [final composition INFERRED from strings + nib placeholder "23-inch (1900 x
  1200)"; the tail has further model-specific branches — 1920×1080 comparisons
  @0x100018c28/0x100018c58, NSScanner with charset "0123456789,", "iMac"
  prefix check — not fully decoded].
- gfx = `[device gfxDisplayName]` (@0x100005ebf):
  `stringWithFormat(DISP_GFX="%@ %@ graphics", _gfxName, _gfxMemory)`.
- manual button hidden = `!isApple || isBuiltIn` (setDevice: @0x100018331-0x100018364).
- All DISP_* English values recovered from `SPInfo.strings` (see
  docs/about-this-mac-mavericks.md).

# Storage

## Views [VERIFIED — `SPInfoHardDiskView.nib`, `SPInfoDiskCell.nib`]
- `SPInfoHardDiskView` 586×494. Scroll view `_scrollView` {{-1,60},{587,435}}
  (top-left x=-1, y=-1, 587×435 — it overhangs the view by 1pt left/top) with a
  **visible classic 15pt vertical scroller** {{571,1},{15,433}} (design-time
  NSvFlags 256, not hidden — unlike the Displays scroll view); doc view
  `SPInfoDisksView _baseView` {569,435}; clip view {{1,1},{585,433}}.
- "Disk Utility…" `_diskUtilButton` {{450,12},{122,32}} → top-left (450,450),
  122×32, action `diskUtilPressed:`, font .LucidaGrandeUI 13.

### A disk [VERIFIED] (design 568×149)
- `_titleField` {{7,-13},{121,52}} — multiline capacity/type text, font
  .LucidaGrandeUI **11.0 regular** (the DISK_SIZE* formats: "%@\nDisk",
  "%@\n%@ Disk", "%@\nSolid State Drive", "%@\nSolid State %@ Drive",
  "%@\nRAID Storage", "%@\nFlash Storage", "%@\nFusion Drive", plus EXT_*).
- `_iconView` {{28,39},{80,80}} → top-left y=30, 80×80 drive icon, editable
  (drag-out pasteboard types archived).
- `_partitionsBox` NSBox {{124,3},{447,114}} → top-left y=32, 447×114
  (NSBoxType 0, NSBorderType 0, content view {447,114}).
- `_separatorLine` SPInfoSeparator {{0,132},{568,6}} → top-left y=11, 6pt.

## The title of a disk [VERIFIED — `SPInfoDisk displayName` 0x100009696, IDA]

The first that applies: `_isHybrid` → `DISK_SIZE_FUSION`; `_isOnboardFlash` → `DISK_SIZE_FLASH`; `_isRAID` → `DISK_SIZE_RAID`; `_isSolidState` → `DISK_SIZE_SSD`, or `DISK_SIZE_TYPE_SSD` with a protocol; else `DISK_SIZE`, or `DISK_SIZE_TYPE` with a protocol. Of these, only solid state and ordinary disks get `EXT_` in front when they are external: Fusion, Flash and RAID have no external wording.

| Key | Text (`SPInfo.strings`) |
|---|---|
| `DISK_SIZE` / `DISK_SIZE_TYPE` | `%@\nDisk` / `%@\n%@ Disk` |
| `DISK_SIZE_SSD` / `DISK_SIZE_TYPE_SSD` | `%@\nSolid State Drive` / `%@\nSolid State %@ Drive` |
| `DISK_SIZE_RAID`, `_FLASH`, `_FUSION` | `%@\nRAID Storage`, `%@\nFlash Storage`, `%@\nFusion Drive` |
| `EXT_DISK_SIZE…` | the same with `External ` in front |
| `DISK_FREE_CAPACITY` | `%1$@ free out of %2$@` |
| `DISK_ENCRYPTED` | `Encrypted Volume` |

## Heights [VERIFIED — IDA]

- A disk's box (`SPInfoDiskCell layoutSubviews` 0x10000a7a9) is as high as its partition cells together; without any it is 92, and at least 126 when the title needs more than its field. The cell is the box plus 30.
- The document (`SPInfoDisksView layoutSubviews` 0x100013d5c) is the cells' sum + 3. The **first disk starts at y = −5 and has no line above it** (`hideSeparator:`); the others follow.
- The page (`SPInfoHardDiskView loadData` 0x100006b27) is the document + 71, 494 at most: 358 with two disks, as in the recording of 10.9.5. The largest height (`maxHeight` 0x10000bb76) is the document + 50, so with few disks there is nothing to zoom: the zoom button is grey (recording).
- The list's scroll view has a one-pixel border. Its bottom (60 above the page's end) and right sides (x 585) are on the page: `#bebebe` in the recording.

## Which disks [VERIFIED — `+[SPInfoDisk diskListWithDocument:]` 0x100006c3d, `partionForDiskRef:` 0x100007bcc]

Every physical disk that is neither optical nor an image and has a partition that is a user's volume and mounted; the title has the whole disk's size, a partition its own. Optical drives follow in cells of their own (not in the port). One scan runs at a time (`_scanLock`). In the port: `Machine::disks()`, the startup disk first, without `/boot` and `/efi`; the protocol comes from the disk's place in `/sys` (SATA, USB, PCI; else none) `[INFERRED]`.

## The picture of a disk [VERIFIED — disassembly]

- **`SPInfoDiskCell setDisk:` @0x100007ffe**: if the disk has **no
  partitions**, `_iconView setImage:` `[NSImage imageNamed:@"HardDisk"]`;
  otherwise it iterates the partitions calling `image` and uses the
  **first non-nil** result, falling back to `imageNamed:@"HardDisk"` when
  all are nil.
- **`SPInfoDiskPartition image` @0x100008c30**: returns nil for an
  **encrypted and locked** partition; otherwise
  `[[NSWorkspace sharedWorkspace] iconForFile: _mountPath]` (cached in
  `_image`), and if that is nil the fallback
  `GetIconRef(kOnSystemDisk /*0x8000*/, 'macs', 'hdsk')` →
  `NSImage initWithIconRef:` — the **generic hard-disk icon**.
- **`SPInfoOpticalDisk image` @0x10000a4fc** (optical drives) calls
  `FUN_10000a5ad(_bsdName)` @0x10000a5ad: `IOBSDNameMatching` →
  `IOServiceGetMatchingServices` → `IOIteratorNext` →
  `IORegistryEntrySearchCFProperty(service, "IOService",
  CFSTR("IOMediaIcon"), …, 3)`; the property is a **dictionary** whose
  `CFBundleIdentifier` + `IOBundleResourceFile` values are resolved through
  `KextManagerCreateURLForBundleIdentifier` → `CFBundleCreate` →
  `CFBundleCopyResourceURL` → `NSImage initWithContentsOfFile:`; if that
  fails, `GetIconRef(kOnSystemDisk, 'macs', 'cddr')` (generic CD-ROM icon).
- **The IOMediaIcon property is composed by IOStorageFamily.kext**: its
  binary carries the strings `IOMediaIcon`, `Protocol Characteristics`,
  `CFBundleIdentifier`, `IOBundleResourceFile`, `Internal`, `External`,
  `Internal.icns`, `External.icns`, `Removable.icns` — it sets the property
  from the device's protocol characteristics. A volume's Workspace icon
  (iconForFile:) resolves through the same device property via IconServices.
- **Therefore an internal disk shows
  `System/Library/Extensions/IOStorageFamily.kext/Contents/Resources/Internal.icns`**
  (Essentials.pkg copy, 618,738 bytes, SHA-256
  `8d8a750fb65d932dbdf59cbc3a6bbffce1d6615a34653b76963029769d8b8028`;
  reps is32/il32/ic07…ic14 up to 1024×1024 — decodes to the silver internal
  HD artwork). External/removable disks use the same kext's
  External.icns/Removable.icns; protocol-specific icons
  (USBHD/FireWireHD/SASHD/FibreChannelHD/SCSIParallelHD/SuperDisk.icns,
  SD/CompactFlash/… for card readers) live in
  IOSCSIArchitectureModelFamily.kext. BaseSystem.dmg carries an older,
  smaller Internal.icns (81,969 bytes); packages overlay the base system, so
  the Essentials copy is authoritative and is the one pinned in
  `needed-files.txt`.

## A partition [VERIFIED — `SPInfoPartitionCell.nib`, 426×112]
The box is a group box (type 0): drawn 3 in from its frame with round corners of 4, filled black at 3.5 %, edge black at 12 %. It is AppKit's picture (`group-box`), whose inner shadow is darkest at the top; the port draws that one (`group_box`). Text fields hold their text 2 in from the frame; the capacity is right-aligned (recording). `SPInfoPartitionCell` 426×112 → **outer NSBox #59 {{10,2},{407,107}},
NSBoxType 0, NSBorderType 3 (groove)**, content view {{2,2},{403,103}} →
title {{16,77},{171,16}} 12pt regular, capacity field {{185,77},{203,16}},
capacity bar {{31,49},{348,20}}, spinner {{13,51},{16,16}}, infoBox NSBox
(border 0) {{21,7},{409,38}} (design-time overflow of the 403-wide content
view is intentional; runtime width differs) → content {409,38} with six
columns, each = 10×10 `SPInfoCapacityBarLabel` swatch (y=21) + Bold-10
name (y=18, h=13) + size field (y=4, h=12, 50 wide):
Audio x=9/23/24, Movies 67/81/82, Photos 128/142/143, Apps 191/204/204,
Backups 252/265/265, Other 314/328/327. Swatch `colorIndex` runtime
attributes: 0,1,2,3,4,7 respectively.

- **Legend order and colors** [VERIFIED — nib NSIBUserDefinedRuntimeAttributes
  `colorIndex` per swatch + the binary's color table]: the color helper
  @0x10000b975 builds `[NSColor colorWithDeviceRed:r/255 green:g/255 blue:b/255
  alpha:1.0]` from a 3-bytes-per-index RGB table at **0x100018d30**
  (divisor 255.0 @0x100018d20, alpha 1.0 @0x100018b98), cached per index at
  0x10002c260. Legend left→right:
  1. Audio — colorIndex 0 — **#6e9ed4**
  2. Movies — colorIndex 1 — **#a25fa5**
  3. Photos — colorIndex 2 — **#f58f62**
  4. Apps — colorIndex 3 — **#89d263**
  5. Backups — colorIndex 4 — **#d281c3**
  6. Other (swatch {{314,21}}) — colorIndex 7 — **#e7d741**
  - colorIndex 8 = **#e9e9e9** (light gray; free space — [INFERRED]).
  - Indices 5, 6 read as #000000 (unused/reserved).

The bar itself is drawn as described under "Capacity bar" above; `isFlipped` returns NO, so y goes up. Index 8 is never set.

## What the scan fills in [VERIFIED — `scanDone:` 0x1000091c2]

- Bar values, as parts of the capacity: music 0, video 1, image 2, apps 3, backups 4. Legend sizes in the lower row.
- **Backups**: when there is no value and the volume is a Time Machine disk, used − (music + image + video + apps), at least 0.
- **Other** = used − all five, at least 0. Its segment is drawn by the bar itself, never set.
- A locked volume shows only its size and no bar; the title of an encrypted one without a name is "Encrypted Volume".
- The spinner runs from `startProfiler:` until `scanDone:`.

## SPInfoDiskProfiler executeQuery: — where the category sizes come from [VERIFIED]

- `startForPath:` @0x100008bba copies the path, then
  `dispatch_async(dispatch_get_global_queue(0,0), block)`; the block invoke
  @0x100017fa0 calls `executeQuery:`. **The scan runs on a background
  queue** — the port's worker thread mirrors this.
- `executeQuery:` @0x100008d2b locks `diskScanLock`, creates an
  NSAutoreleasePool, then `MDItemCreate(NULL, path)` +
  `MDItemCopyAttribute(item, "kMDStoreAccumulatedSizes")` (CFString
  @0x10002b618) → a CFArray of CFNumbers: **Spotlight's per-volume
  accumulated category sizes**. `CFArrayGetValueAtIndex` +
  `CFNumberGetValue(..., kCFNumberLongLongType)` read them by index:
  - index **12** → `imageSize`/`imageDiskSpace` (Photos)
  - index **6** → `videoSize`/`videoDiskSpace` (Movies)
  - index **9** → `musicSize`/`musicDiskSpace` (Audio)
  - index **7** → `appsSize`/`appsDiskSpace` (Apps)
- **Backups** = `CSDiskSpaceGetRecoveryEstimate([NSURL fileURLWithPath:path
  isDirectory:YES])` (CarbonCore) → `backupsSize`/`backupsDiskSpace`.
  CarbonCore's implementation (@0x26286) caches per volume and, on a miss,
  sends **XPC to `com.apple.mtmd.xpc`** (string @0x2e367b) with keys
  `messageId`/`mountpoint`/`size` — mtmd is the local Time Machine snapshot
  daemon, so the Backups category is the **recoverable local-snapshot
  (mobile backup) space** on the volume.
- Results: an NSMutableDictionary (capacity 14) with `path`, `isTMDisk`
  @YES when a `Backups.backupdb` directory exists at the mount path, and
  the ten size keys; then `postNotificationName:"DiskScanCompleted"`
  object:self userInfo:dict, pool drain, unlock. `scanDone:` (main thread)
  applies the values and ends with `[spinner stopAnimation:]` +
  `[spinner setHidden:YES]`.
- **[UNKNOWN] server side**: the per-file UTI→category classification
  inside mds at index time. `kMDStoreAccumulatedSizes` exists only in the
  System Information client binary (grep across all of BaseSystem +
  Essentials Payload: mds, mds_stores and Metadata.framework do not contain
  it, ASCII or UTF-16), so the exact predicates cannot be extracted from
  the available binaries.

**Disk Utility…** (450, 450) 122×32 is never disabled (`diskUtilPressed:` 0x10000d566 just opens the program). In the port too; without a `storage_command` a click does nothing.

## The Storage page's right-edge strip [VERIFIED geometry + color chain]

Nib geometry (`SPInfoHardDiskView.nib`, page 586×494):
- scroll view `{{−1,60},{587,435}}` — overhangs the page 1pt left and top;
- clip view `{{1,1},{585,433}}` → page x **0..585**, `NSBGColor` =
  catalog color **'System'/'controlColor'** (NSColorSpace 6 = named);
- doc view `SPInfoDisksView` **569×435** at the clip origin → page x **0..569**;
- vertical scroller `{{571,1},{15,433}}` → page x **570..585**, design-time
  visible (classic 15pt scroller; NSvFlags 256);
- disk cell design width **568** (`SPInfoDiskCell.nib`).

So the original's right edge is: cells to x≈568, then the clip view's
controlColor background (1pt at 569..570 in classic-scroller mode, or
569..585 with an idle overlay scroller), then the 15pt scroller at
570..585 in classic mode, then 1pt of page background at 585..586.

**Runtime controlColor resolution chain [VERIFIED]**:
1. The nib's named color unarchives as an `NSDynamicSystemColor` with
   colorName `controlColor`.
2. `-[NSDynamicSystemColor recacheColor]` @0x6434a: the
   `_systemColorNameToDefaultNameMappingTable` has no entry for
   `controlColor` → fallback `[NSDynamicSystemColor
   performSelector:NSSelectorFromString(colorName)]`.
3. `+[NSDynamicSystemColor controlColor]` @0x9929d tail-calls
   `+[NSColor _controlColor]` @0x992b7.
4. `_controlColor` calls `__NSGetThemePatternImage(0x18, 8, 8)` →
   `_GetThemeImage` @0x99356: cache key `0x18 << 19 = 0xC00000`; the
   `_gThemeResourceTable` @0xa45fc0 entry with that key has qword1
   `0xfffe0001` → int16@+8 = 1 (resource id), int16@+0xA = **−2** →
   `__NSReadThemeImageFromplutEntry(1, 8, 8)`.
5. That reads **'plut'/'ppat'/'pxm#' resources from `CurrentTheme.qtr`**
   (AppKit strings: "CurrentTheme.qtr", "_NSOpenThemeFile - cannot find
   Themes folder", "could not find theme file in System directory. Trying
   home directory.", "_NSReadThemePatternFromRsrc - failed to read resource
   'ppat' %ld"), wraps the image with `_colorWithGradientImage:` → an
   **NSPatternColor**.
6. **`CurrentTheme.qtr` does not exist anywhere in the OS X 10.9.5
   installer** [VERIFIED: absent from the full BaseSystem.dmg extract and
   from the complete Essentials.pkg payload listing] → on a stock 10.9.5
   system the theme-file open fails, the pattern image is nil, and
   controlColor is an NSPatternColor with a nil image. System.clr's
   controlColor (calibrated white 0.6667, decoded with pytypedstream) is
   legacy NeXTSTEP data, **not** the Aqua runtime value.

- **[UNKNOWN]**: the exact paint semantics of a nil-image NSPatternColor
  (would need `-[NSPatternColor set]` disassembly). **[INFERRED]** it paints
  nothing, so the strip region shows whatever is behind the scroll view
  (the window background).
- In the port the list lies at x 0, 585 wide, so the cells span 0..568; no grey strip is painted.

## The Linux category scanner [INFERRED mapping of the verified flow]

`src/apps/about/storage_scanner.cpp` + `Machine::startStorageScan()` +
`Main.qml`'s merge implement the verified flow on Linux:

- Trigger: when the Storage tab appears (`activeTab === 2`, including
  `--tab storage` at launch) — mirroring `setDisk:` → `startProfiler:`.
- `Machine::startStorageScan(volumes)` runs `scan_storage_tree` for one volume after the other on a
  QtConcurrent worker (10.9.5: dispatch global queue) and emits
  `storageScanFinished(volume, categories)` on the main thread (10.9.5:
  DiskScanCompleted → `scanDone:`); `aboutToQuit` sets a cancel flag so a
  quit during the walk stops it instead of delaying the exit.
- Walk rules: the file system of the root only (skips /proc, /sys,
  /dev, /run and every other mount without a hardcoded list); symlinks
  neither followed nor counted; sizes are `st_size` (logical bytes,
  matching Spotlight's accumulation); unreadable entries skipped.
- Classification ([INFERRED] from the UTI families, since the mds-side
  predicates are [UNKNOWN] above): extension sets for Audio
  (public.audio), Movies (public.movie/public.audiovisual), Photos
  (public.image); `*.app` bundle directories and `*.AppImage` files count
  whole as Apps; `Backups.backupdb`, `.snapshots` and `timeshift`
  directories count whole as Backups (the mtmd local-snapshot analogue).
  Package-managed Linux applications have no per-file signature and stay
  in Other.
- **Other = used − sum(5 categories)**, clamped ≥ 0 — the verified
  `scanDone:`/drawRect: formula, computed in the QML
  (`storageSegments`/`storageLegendSizes`); sizes format through the
  verified NSLocalizedFileSizeDescription port (decimal SI).
- The spinner (`storage_spinner_picture`) shows and rotates while the scan
  runs — the verified `startAnimation:`/`setHidden:NO` →
  `stopAnimation:`/`setHidden:YES` lifecycle.
- Performance: 0.2 s (warm) for 70 GB here; a few threads share the folders, and only files that count are asked for their size. The last result is kept in `~/.cache/darwinism/storage-sizes.json` and shown at once, as Spotlight's index is. Btrfs subvolumes mounted from the same disk are counted too.
  Fully async, one time per window.
- Tests: `tests/test_about_storage.cpp` (mocked tmp trees only — never the
  real root): extension classification, app-bundle and backup-directory
  whole-subtree counting, AppImage, symlink skipping, nested walks,
  missing root, cancel, and the full Machine async signal path with
  QSignalSpy.

# Memory, Support, Service

## Memory tab (SPInfoMemoryView.nib 586×413 + runtime) [VERIFIED]

Nib geometry (top-left coords): primary NSBox (LINE border) at (37,93)
512×276; _slotsView absolute (60,115) 466×230; SPInfoMemoryBadgeView
(40,20) 99×55 with _memTotalText "32 GB" at badge-rel (5,10) — font
**.LucidaGrandeUI 18.0 REGULAR** (NSfFlags 1044, bit 0 clear; a bold face
archives as .LucidaGrandeUI-Bold, e.g. NSfFlags 3357) — and "Installed"
at (5,31), 11pt; _memInfoText (179,22) 375×28 and _slotsUsedText
(179,59) 375×14, 11pt black; _memHelpButton "Memory Upgrade Instructions"
(375,378) 191×20, autoresize MinX|MaxY.

Runtime (`loadData` @0x10000bbe2): _memInfoText = MEM_INFO_1/MEM_INFO_N
with localizedNumber(totalSlots) and dimmType; _slotsUsedText chooses
MEM_SLOTS_ZERO / MEM_SLOTS_FULL / MEM_SLOTS_N / MEM_SLOTS_1_N /
MEM_SLOTS_N_N by the total/unused/used logic (MEM_SLOTS_ZERO also when
unused==0 and the machine is soldered — platformFeature2, MacBookAir
prefix, or MacBookPro10 — with the help button hidden);
_memTotalText = totalMemoryString. Slot layout switch on totalSlots:
1→1×1, 2→2×1, 4→2×2, 6→2×3, 8→2×4, 12→3×4, else 2×0; tileWidth =
(slotsView.width−16)×0.5 (2 cols) or (width−32)/3 (12 slots); tiles 42
tall, row pitch 58, column pitch tileWidth+16, 1 column centred. Page
height = old + (rows×58 − 16) − slotsView.height → **167 + 58×rows** with
the nib's 413/230 — the port's memoryRows/memoryColumns switch and
memoryPageHeight match EXACTLY.

SPInfoMemoryModuleView: label NSTextField centred, font
systemFontOfSize:16.0 → .LucidaGrandeUI 16 regular, frame = bounds inset
(8,1). drawRect: @0x10000cf39 — roundedRect(bounds inset **1.0**, radius
**5.0**); EMPTY: fill white, dash **[5.0, 2.0]**, lineWidth **2.0**,
stroke **grayColor #808080**, label MEM_EMPTY ("Empty"), text colour
**lightGrayColor = #aaaaaa**; POPULATED: fill #808080, label =
capacityString, text white.

SPInfoMemoryBadgeView drawRect: @0x10000cccc — gradient
initWithStartingColor:**HSB(0.55, 0.8, 0.5) = #1a6180** (bottom)
endingColor:**HSB(0.55, 0.8, 0.8) = #299bcc** (top),
drawInBezierPath:angle:**90** in roundedRect(bounds, radius **5.0**);
then inset **3.0**, roundedRect radius **3.0**, stroke white alpha **0.9**
in the default line width. That is 1, but 0.5 once Storage's labels were drawn
(they set it for the whole program); the recording shows 0.5, and the port
draws that. In the recording the box is the group box picture, texts begin 2 in
from their frames, and `grayColor` is `#919191` on the screen.

SPInfoStrings [VERIFIED]: MEM_INFO_1="Your Mac contains a single memory
slot which accepts\na %@ memory module."; MEM_INFO_N="Your Mac contains
%@ memory slots, each of which accepts\na %@ memory module.";
MEM_SLOTS_ZERO="No user-installable memory slots exist.";
MEM_SLOTS_FULL="All memory slots are currently in use.";
MEM_SLOT_1="1 memory slot available"; MEM_SLOTS_N="%@ memory slots
available"; MEM_SLOTS_1_1="1 memory slot in use, 1 available";
MEM_SLOTS_1_N="1 memory slot in use, %@ available";
MEM_SLOTS_N_1="%@ memory slots in use, 1 available";
MEM_SLOTS_N_N="%@ memory slots in use, %@ available"; MEM_EMPTY="Empty".
Port wording matches all of these.

## Support tab (SPInfoDiagnosticView.nib 586×310) [VERIFIED]

"OS X Resources" header (60,67) 92×14, .LucidaGrandeUI-Bold 11
(NSfFlags 3357); _osIcon 'MacOSX' (211,26) 128×96; SPInfoSeparator (47,142)
492×4; "Macintosh Resources" (60,221) bold 11; computer icon 'NSComputer'
(211,180) 128×96. Five SPInfoLinkButtons (Arrow_Right image, 11pt) at
x=367, h=20: Help Center y=46 (osHelpPressed:), OS X Support y=82
(osSupportPressed:), User Manual y=182 (manualPressed:), Specifications
y=218 (specsPressed:), Hardware Support y=253 (supportPressed: →
SPInfoData openSupportURL). 'MacOSX' is drawn at its own size, not enlarged
to its frame (recording).

## Service tab (SPInfoAppleCareView.nib 586×372) [VERIFIED]

Main text (161,27) 398×112, 11pt black, lines 14 apart (recording), nib content (verbatim): "Every Mac comes with a one-year limited warranty and up
to 90 days of complimentary telephone technical support.\n\nIf you have
purchased an AppleCare Protection Plan, your coverage is extended to three
years from your computer's original purchase date.\n\nEven if your
coverage has expired, you may still be able to pay for any repairs you
need through an Apple-authorized technician.". _repairIconView (50,35) 64×64, icon from
GetIconRef(kOnSystemDisk,'macs','utll') in awakeFromNib (mapped to
ToolbarUtilitiesFolderIcon.icns). _checkWarrantyButton "Check my service
and support coverage status" (193,153) 281×20; _serviceOptionsButton
"Show my service and repair options" (193,184) 223×20.

_appleCareBox NSBox (17,224) 552×144, **NSBoxType 0, NSBorderType 0 = NO
BORDER** . Children
box-content-relative: SPInfoSeparator abs (45,227) 496×1; 'AppleCareBox'
image abs (18,237) 128×128; text abs (161,254) 398×42, nib content
(verbatim): "At any time within your initial
one-year warranty period, you can extend your service coverage up to three
years from your computer's original purchase date with the AppleCare
Protection Plan."; _appleCareInfoButton "Tell me more about the
AppleCare Protection Plan" abs (193,318) 300×20 (box-content-relative
(176,30) — the port's absolute (193,318) is correct).

`loadData` @0x10000d241: if the locale's country code is in
AppleCareCountries.plist "Countries" the nib content stays; otherwise the
box is **removed from its superview** and the page shrinks by its height
(144). Linux has no AppleCare country list — documented behavior gap; the
port keeps the box visible with the real strings. Serial-number sheet
(_allowSerialSheet, "To determine your coverage status and service
options, your serial number must be sent to Apple…" + Cancel/Allow,
actions allowSerialDone:) is not implemented — documented gap. Button
actions route via SPInfoData openSupportURL/openWarrantyURL (locale-
dependent URLs constructed in code); the port's configurable commands are
the Linux mapping.

## Storage "Apps" category scope [INFERRED recommendation, implemented]

Verified macOS flow (U6): Apps = Spotlight kMDStoreAccumulatedSizes index
7 — mds accumulated sizes for application-UTI items volume-wide; the
server-side UTI predicates are [UNKNOWN]. Backups =
CSDiskSpaceGetRecoveryEstimate (mtmd XPC).

The port's scanner (src/apps/about/storage_scanner.cpp) walks the root
(default "/", same st_dev only). Besides *.app directories
and *.AppImage files [INFERRED], the
child directories of a Flatpak `.../flatpak/app` directory (each a
self-contained installed application, the direct .app analogue; the
sibling `runtime` directory is not one) and the top-level directories of
`/opt` (self-contained optional-software prefixes) count whole as Apps.
**Not added:** parsing .desktop Exec lines — not reliably attributable by
a file walk; package-managed apps need the dpkg/rpm database, a different
data source (documented limitation, stays in "Other").

# Shared facts

## NSLocalizedFileSizeDescription algorithm [VERIFIED]

`__NSLocalizedFileSizeDescription(size, base, flags)` (Foundation
@0xb2914; wrapper `_NSLocalizedFileSizeDescription` @0xb28b3 tail-calls it).
Constants read from the binary: fraction-digit table `_numberOfFractionDigits`
@0x2ea660 = **[0,0,1,2,2,2,2,2,2]** (bytes,KB,MB,GB,TB,PB,EB,ZB,YB);
initial divisor 1.0 @0x2e0000; integer-division threshold 1e15 @0x2ea628;
pow base 10.0 @0x2e0610; adaptive range [1e-20, 100.0) @0x2ea620/0x2e0528.

- flags=0 (or base arg 0): **decimal base 1000** (1024 only when
  `(flags & 0x40000) == 0` and `(flags & 0x180000) != 0`).
- Zero (size==0 and `(flags & 0x70000000)==0`): localized "Zero KB"
  ("Zero bytes" if flags&1) from table "FileSizeFormatting".
- Unit selection loop: for unit i (divisor 1000^i), v = size/divisor;
  scale = 10^digits where digits = table[i] (flags bit 0x400000 clear) or
  adaptive `2 - floor(log10(v))` for 1e-20 <= v < 100 else 0 (bit set);
  rounded = C `round(v*scale)/scale` (half away from zero); **stop at the
  first unit whose rounded value < 1000**, else advance (max YB).
- Display: value = size/divisor as double (integer division only when
  value >= 1e15); NSNumberFormatter decimal style, **maximumFractionDigits
  = table[i] (or adaptive), NO minimum** (trailing zeros dropped),
  rounding mode **6 = NSNumberFormatterRoundHalfUp** (cVar1 =
  `((flags & 0x10000)==0)*3+3`), grouping separator YES, current locale.
- Unit string: localizedStringForKey(unit, table "FileSizeFormatting");
  when the value is **exactly 1.0** the key gets " Singular" appended
  (English singular values not present in either installer source —
  [INFERRED] identical to plural in English; edge case only).
- Format: `%@ %@` (number, unit); with flags&0x4000000 and unit>0:
  `%@ %@ (%@ bytes)`. English unit strings embedded in Foundation:
  bytes/KB/MB/GB/TB/PB/EB/ZB/YB, "Zero KB", "Zero bytes".

## Which call site passes which flags [VERIFIED — llvm-objdump stub 0x100018490 → lazy ptr 0x100020208]

- `SPInfoDisk displayName` @0x100009696: size = `_NSLocalizedFileSizeDescription(_capacity, 0, 0x440000)`
  — **adaptive ~3-significant-digit mode** (bit 0x400000) with forced
  decimal base (bit 0x40000). `mov edx, 0x440000` @0x10000096b4.
- `SPInfoPartitionCell setPartition:` @0x1000086a0: capacity field =
  DISK_FREE_CAPACITY with **both** args `…(x, 0, 0)` — fixed digits;
  locked partition → single size `…(capacity, 0, 0)`; capacity==0 → "".
  Bar: `resetValues`, `setPercentUsed(min(used/capacity, 1.0))`.
- `SPInfoPartitionCell scanDone:` @0x1000091c2: all six legend sizes
  `…(size, 0, 0)` — fixed digits. Bar `setValue:forColorIndex:` indices:
  **music=0, video=1, image=2, apps=3, backups=4** (fractions of
  capacity); percentUsed = used/capacity (unclamped here). Backups
  special case: if backupsDiskSpace == 0.0 **and** isTMDisk → backups
  size = used − (music+image+video+apps), clamped ≥ 0 (Time Machine
  local snapshots); Other = used − (sum + backups), clamped ≥ 0.
- `SPWindowController outlineView:objectValueForTableColumn:byItem:`
  @0x1000109f0: report properties with `_isByteSize` → `…(value, 0, 0)`
  — fixed digits.

## Highlight color [VERIFIED — AppKit, CoreUI, HIToolbox]

The system's named colors do not come from `System.clr`; that file has grey values from NeXT. `NSDynamicSystemColor` maps `selectedTextBackgroundColor` and `selectedControlColor` to the preference `AppleHighlightColor` ("r g b"), and without it CoreUI (`__CUIGetSystemHighlightColor` 0x39fce) and HIToolbox (`gHiliteRGB` 0x2d1240) both have **#b5d5ff** built in. The rest is in [General pane](RE_SPEC_GeneralPane.md) §7.

## The small window goes
More Info… (`-[AboutThisMacController moreInfoClicked:]` 0x10003ee39 in `loginwindow`) starts System Information and the small window, an `NSPanel`, fades in about 0.15 s, before the other appears (recording of 10.9.5: 0.6 s later) [INFERRED: the time]. While the program starts slowly the original shows a turning sign in place of the button (`launchingProfilerProgress`); the port does not.
