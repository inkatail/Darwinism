# RE SPEC — Mavericks Window Chrome (NSThemeFrame / CoreUI 10.9.5)

Verified against OS X 10.9.5 (build 13F34) AppKit and CoreUI binaries by
Ghidra headless decompilation + Mach-O ObjC metadata resolution
(`objc_find.py`/`objc_class.py` selector→IMP and selref→name resolvers) +
raw `__DATA` constant reads + `llvm-objdump` disassembly. All addresses are
AppKit `__TEXT` vmaddrs (vmaddr == fileoff for this binary). Evidence tags
follow AGENTS.md §4: **[VERIFIED]** directly observed in
disassembly/decompilation/data reads; **[INFERRED]** deduced from
surrounding evidence, uncertainty noted; **[UNKNOWN]** not resolved.

Binary SHA-256 (AppKit): `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`
Binary SHA-256 (CoreUI): `b928618c86c56e8c083fdc81d9f97e99d3741ba58e53737a2bf18fe7d6a08881`

Selector names below were resolved by reading the `__objc_selrefs` entry at
each cited address and following its pointer into `__TEXT,__objc_methname`;
class references were resolved through `__objc_classrefs` + the nlist symbol
table (e.g. `0xd12748` = `_OBJC_CLASS_$_NSThemeFrame`).

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Title bars, buttons, borders, fonts and colors are recovered and built.

- No state of its own for a main window that is not key; the port draws the key one (§7).
- The gradient of a joined title and tool bar is close, not exact (§7).
- One font key serves the classic About panel and the tabbed window, though the original has two faces (§4).
- The programs' Aqua style has its colors in code, by design (§14).
- Not compared with a running Mac: title and emboss colors.

## 1. Title bar height — [VERIFIED]

`+[NSThemeFrame _windowTitlebarTitleMinHeight:]` @`0x3e923` (class method,
switch on styleMask):
- `styleMask & 0x240` → 0.0
- `styleMask & 0x2000` → 19.0 (`DAT_00a3f140`)
- `styleMask & 0x10` (NSUtilityWindowMask) → **16.0** (`DAT_00a3f818`)
- regular → **22.0** (`DAT_00a3f860`)
- fullscreen (`& 0x4000`) with `_hidesChromeWhenFullScreen` → 0.0

`+[NSTitledFrame _titlebarHeight:]` @`0x74a64b` takes
`max(buttonCellHeight, titleCellHeight) + 2.0` (regular) or
`max(buttonCellHeight + 2.0, titleCellHeight)` (utility), then the max with
the minimum above. With the verified button cells (20×18 regular, 13×14
utility) the bar is exactly **22.0 regular / 16.0 utility**.

Port: `TITLEBAR_HEIGHT = 22`, `UTILITY_TITLEBAR_HEIGHT = 16` — both now
[VERIFIED].

## 2. Corner radius — [VERIFIED]

`-[NSThemeFrame roundedCornerRadius]` @`0x15c8c7`:
```
cVar1 = [_isDarkWindow];                    // YES for regular Aqua windows
return *(float *)(&DAT_00a44e70 + (cVar1 == 0) * 4);
```
`DAT_00a44e70` = `[4.0f, 8.0f]` (read from AppKit `__DATA` @`0xa44e70`).
- Regular Aqua window (`_isDarkWindow` = YES): index 0 = **4.0**
- HUD/custom-drawing window (`_isDarkWindow` = NO): index 1 = **8.0**

Matches `CORNER_RADIUS = 4` in `make_theme.py`.

**Utility windows (NSUtilityWindowMask) [VERIFIED against reference
screenshot 2026-12-27, raw-pixel measurement]:** the classic About This Mac
panel (`re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png`,
2880×1800 Retina, window at physical x=1132..1745, y=250..1007) is a
**perfect rectangle — all four corners square, 0px radius**. The frame's
left edge sits at x=1132 on *every* row from the first titlebar row
(y=250: desktop `237c60` → window `f2f2f2` in one pixel) to the last
content row (y=1007: desktop shadow `314d5d` → window `ededed` in one
pixel); the right edge likewise at x=1745. No inward curve at any corner,
not even 1px — unlike the regular window's 4px. The drop shadow hugging
the frame (the darkened-desktop column at x=1131) follows the same square
shape. The port therefore sets `corner_radius_utility = 0` and
`bottom_corner_radius_utility = 0` for Sea Lion (revision 28; revision 27
had guessed ~1px for the top corners only). Both keys are `std::optional`
in the parser because 0 (square) is a real value, not "unset".

## 3. Title colour — [VERIFIED: #000000, active AND inactive]

### The color source

`-[NSThemeFrame _currentTitleColor]` @`0x16e959` (raw disassembly, all
selectors resolved):
```
active = [window _hasActiveAppearanceIgnoringKeyFocus]   // selref 0xce0b30
hud    = [self _isHUDWindow]                             // selref 0xcebdb8
if (!hud) {
    if (active)  return [NSColor windowFrameTextColor];  // selref 0xce1838
    // inactive:
    if ([window _isDarkWindow])                          // selref 0xce6058
        return [NSColor windowFrameTextColor];
    return [NSColor colorWithCalibratedWhite:0.0 alpha:0.63]; // 0xcdda30, DAT_00a44e80
} else {
    if (active)  return [NSColor whiteColor];            // selref 0xcdda88
    return [NSColor colorWithCalibratedWhite:1.0 alpha:0.63];
}
```

### `_isDarkWindow` is YES for every regular themed window [VERIFIED]

`-[NSWindow _isDarkWindow]` @`0x50c3d` (raw disassembly):
```
bl = 0
if (__NSUseLeopardWindowValues() == 0) return 0;   // @0x3e709: movl $1,%eax; ret → always 1
styleMask = [self styleMask];
if (styleMask & 0x2000) return 0;
return ![self _usesCustomDrawing];                 // selref 0xcf8620
```
`-[NSWindow _usesCustomDrawing]` @`0x50c89` returns NO when the border view
`isMemberOfClass:` any of **NSThemeFrame** (class ref `0xd02828` →
`_OBJC_CLASS_$_NSThemeFrame` @`0xd12748`), **NSGrayFrame** (`0xd02e30` →
`0xd0b948`) or **NSNextStepFrame** (`0xd031b0` → `0xd0d7e8`), YES otherwise.
A regular window's border view IS an NSThemeFrame → `_usesCustomDrawing` = NO
→ **`_isDarkWindow` = YES** (no `0x2000` style bit).

→ **The inactive branch returns `windowFrameTextColor` too: a regular
themed window draws its title in the SAME color active and inactive.** The
inactive look comes from the lighter inactive titlebar pattern (CoreUI state
3, §7) and the greyed traffic-light artwork — not from dimmed text. The
black@0.63 path (`DAT_00a44e80` = 0.63) serves only non-dark custom-drawing
windows; white@0.63 only HUD windows.

### `windowFrameTextColor` resolves to device black [VERIFIED]

On screen, `-[NSDynamicSystemColor set]` @`0x1a47be` first asks CoreUI
(`_CUISetCustomColorInContext` @`0x371e0` → renderer chain;
`CUIArtFileRenderer::SetCustomColorInContextCore` @`0x30266` **returns 0
unconditionally** — 10.9.5 has no `.car`, only ArtFile.bin/SArtFile.bin), then
`-[NSDynamicSystemColor recacheColor]` @`0x6434a`: the mapping table built in
`+[NSDynamicSystemColor initialize]` @`0x3320` has only 5 entries (highlight
colors), no `windowFrameTextColor`; no matching NSUserDefaults key; so it
performs the selector of the same name on the NSDynamicSystemColor class:

`+[NSDynamicSystemColor windowFrameTextColor]` @`0x799c2` → tail-call
`+[NSColor blackDeviceColor]` (selref `0xce17e8` = `blackDeviceColor`) →
cached block `___block_literal_global24`, invoke @`0x6479e` →
`NSCachedDeviceWhiteColor initWithWhite:0.0 alpha:1.0` (selref `0xce1560` =
`initWithWhite:alpha:`, xmm0 = 0.0, xmm1 = `DAT_00a3f078` = 1.0).

→ **windowFrameTextColor = device black #000000.** System.clr's
windowFrameTextColor = white 1.0 is the legacy catalog color, used only on
the non-screen path (`[super set]` → NSCatalogColor).

`+[NSColor(NSTitledFrameColors) notActiveWindowTitlebarTextColor]` @`0x53cfa4`
= blend(windowFrameTextColor, 0.5, windowFrameColor=#aaaaaa) = **#555555**,
but has **no callers** (no selref; not in the 40-name `_systemColorNames`
list) — legacy/dead code in 10.9.5.

### Port values

- `TITLE_COLOR = "#000000"` — [VERIFIED].
- `title_color_inactive = "#000000"` (same; the old 0.63-alpha mechanism is
  removed for regular windows) — [VERIFIED].
- HUD/custom-drawing windows are not drawn by the port's decoration.

## 4. Title font — [VERIFIED: .LucidaGrandeUI 13pt regular / 11pt utility]

`+[NSFrameView _defaultTitleFontForWindowWithStyleMask:]` @`0x64c29`:
tail-call with size 0.0; selector `titleBarFontOfSize:` (selref `0xcdf3f8`)
when `(styleMask & 0x2010) == 0`, else `paletteFontOfSize:` (selref
`0xce7ae0`).

- `+[NSFont titleBarFontOfSize:]` @`0x64c58` → `___NSGetMetaFontInstance`
  @`0x474f0` with meta font index **3**; `paletteFontOfSize:` @`0x50a596` →
  index **7**.
- `___NSSpecialFontTable` @`0xd1ef40`, 32-byte entries
  {name CFString@+0, cached@+8, defaultSize double@+0x10, @+0x18}:
  idx1 "Helvetica" 12.0; idx2 "Menlo-Regular" 11.0; **idx3 (titleBar) unnamed,
  13.0**; **idx4 ".LucidaGrandeUI" 13.0**; **idx7 (palette) unnamed, 11.0**;
  idx8 ".LucidaGrandeUI-Bold" 13.0; idx13 ".LucidaGrandeUI-Bold" 11.0
  (boldSystemFont).
- Unnamed meta fonts fall back to idx4's name **".LucidaGrandeUI"**;
  `+[NSFont initialize]` @`0x5fd1` keeps that name for apps linked on/after
  ~10.7 (all system apps); NSUserDefaults can override only idx1/idx2 names.
- `systemFontOfSize:` @`0x7a34e` cascade (raw disassembly): size == idx19's
  12.0 → font 19; == idx12's 11.0 → font 12; == idx14's 9.0 → font 14;
  otherwise → font **4** (so `systemFontOfSize:0` = .LucidaGrandeUI 13.0).

### Every general-UI selector traced [VERIFIED]

`___NSGetMetaFontInstance` @`0x474f0` indexes `___NSSpecialFontTable`
1-based (entry = table + (idx−1)×32; fields {name CFString@+0, cachedFont@+8,
defaultSize double@+0x10, @+0x18}); an unnamed entry falls back to entry
idx4 (0-based 3) = ".LucidaGrandeUI" 13.0. Full table (0-based idx: name,
defaultSize): 0 Helvetica 12.0 | 1 Menlo-Regular 11.0 | 2 (unnamed) 13.0 |
3 .LucidaGrandeUI 13.0 | 4 (unnamed) 13.0 | 5 (unnamed) 11.0 | 6 (unnamed)
11.0 | 7 .LucidaGrandeUI-Bold 13.0 | 8 (unnamed) 12.0 | 9 (unnamed) 10.0 |
10 (unnamed) 11.0 | 11 (unnamed) 11.0 | 12 .LucidaGrandeUI-Bold 11.0 |
13 (unnamed) 9.0 | 14 .LucidaGrandeUI-Bold 9.0 | 15 (unnamed) 14.0 |
16 (unnamed) 11.0 | 17 (unnamed) 10.0 | 18 (unnamed) 12.0.

Selector → meta index (1-based) → resolved face [VERIFIED via each IMP's
disassembly]:

- `titleBarFontOfSize:` @`0x64c58` → idx3 → **.LucidaGrandeUI 13**
- `paletteFontOfSize:` @`0x50a596` → idx7 → **.LucidaGrandeUI 11**
- `menuFontOfSize:` @`0x125a33` → idx5 → **.LucidaGrandeUI 13**
- `controlContentFontOfSize:` @`0x946f4` → idx10 → **.LucidaGrandeUI 12**
- `messageFontOfSize:` @`0x474c1` → idx6 (idx19 if size == 12.0) →
  **.LucidaGrandeUI 11/12**
- `systemFontOfSize:` @`0x7a34a` → cascade above, else idx4 →
  **.LucidaGrandeUI**
- `boldSystemFontOfSize:` @`0x69bf8` → idx13/8/15 → **.LucidaGrandeUI-Bold**
- `labelFontOfSize:` @`0x50a569` → idx11 → **.LucidaGrandeUI 10**
- `toolTipsFontOfSize:` @`0x50a5a5` → idx9 → **.LucidaGrandeUI 12**

→ **All general UI controls, menus, buttons and labels in 10.9.5 use the
hidden .LucidaGrandeUI face (LucidaGrande.ttc face index 2), NOT the public
"Lucida Grande" face (index 0); bold UI text uses .LucidaGrandeUI-Bold
(face 3).** (idx1 Helvetica / idx2 Menlo-Regular are the user /
userFixedPitch fonts, NSUserDefaults-overridable.)

→ **Regular title: .LucidaGrandeUI 13.0pt regular weight. Utility title
(styleMask & 0x2010): .LucidaGrandeUI 11.0pt regular.** On this machine
fontconfig resolves the family **".Lucida Grande UI"** to exactly that face
(LucidaGrande.ttc index 2, whose own family names include "System Font" and
".Lucida Grande UI"; `fc-match '.Lucida Grande UI'` verified). PIL advance
measurements at 13px ("About This Mac"): Lucida Grande 97.98px vs System
Font (.LucidaGrandeUI) 96.91px — the hidden face is ~1 % **narrower**, not
wider.

Port:
- `fonts.window_title = { family = ".Lucida Grande UI", size = 13 }` —
  [VERIFIED].
- `fonts.window_title_utility = { family = ".Lucida Grande UI", size = 11 }`
  (new optional key; the compositor falls back to `window_title`) —
  [VERIFIED].
- The other UI font keys (`interface`, `menu`, `panel`, dock labels, …)
  now use `UI_FONT_FAMILY = ".Lucida Grande UI"` — [VERIFIED] every
  general-UI meta font selector was traced (below); the theme copies
  LucidaGrande.ttc whole, and fontconfig resolves the family ".Lucida
  Grande UI" — regular to face 2 (.LucidaGrandeUI) and bold to face 3
  (.LucidaGrandeUI-Bold) — from it (`fc-match` verified on the target
  machine).
- The classic About panel's fields archive plain "Lucida Grande" 10/11/12
  explicitly in AboutThisMac.nib ([VERIFIED]
  docs/re/RE_SPEC_SystemInformation_About.md), so `ABOUT_FONT_FAMILY` stays
  "Lucida Grande"; System Information's SPInfo*.nib fields archive
  ".LucidaGrandeUI" explicitly (same spec) — the port's `about_label` /
  `about_value` keys are shared by the classic panel and the tabbed window
  and still use the public face for both; splitting them is a known
  limitation (§14).

## 5. Title emboss — [VERIFIED: #ffffff66, 1pt below, both states]

- `-[NSFrameView initTitleCell:]` @`0x64965`: alignment center, font =
  titleFont, **setBackgroundStyle:2 (Dark)** for dark windows, wraps = NO.
- Title drawn via `-[NSThemeFrame _drawTitleBar:]` @`0x188c5b` →
  `_drawTitleStringInClip:` @`0x188d5e` (resolved selectors:
  `saveGraphicsState`, `layer`, `currentContext`, `graphicsPort`,
  `_currentTitleColor` `0xcf4c88`, `_drawTitleStringIn:withColor:`
  `0xcf4d08`, `restoreGraphicsState`) → `__NSDrawTextCell` @`0x189010`.
  `_drawTitleBar:` draws the background first and the title string LAST —
  no post-text overlay exists, so nothing else dims the inactive title.
- In `__NSDrawTextCell`, interiorBackgroundStyle == 2 (Dark) → emboss color
  = `+[NSColor _engravedOffsetTextColor]` @`0x1a718d` → block global154
  invoke @`0x1a71c9` → `NSCachedWhiteColor initWithWhite:1.0
  alpha:DAT_00a3f098` = **0.4** → **#ffffff66**.
- Offset: `_NSOffsetRect(0, DAT_00a40320[cVar4 != isFlipped], …)`;
  `DAT_00a40320` = [−1.0, 1.0]; backgroundStyle 2 → cVar4 = 0; the title
  view is not flipped → index 0 → **y −1.0 = 1pt BELOW the glyphs** on
  screen, drawn BEHIND the main text.
- The cell keeps backgroundStyle 2 in both active and inactive states: the
  only other `setBackgroundStyle:` caller near the title code is
  `-[NSThemeFrame _updateTitleTextField]` @`0x7430a0`, which is the HUD-only
  path (creates the title text field view once, when `_titleTextFieldView`
  is nil) — regular windows draw through the cell directly.

Port: `TITLE_EMBOSS_COLOR = "#ffffff66"`, emitted for
`title_emboss_color`, `title_emboss_color_inactive` and
`title_emboss_color_joined` (all [VERIFIED]); the compositor draws the
emboss copy 1px below, behind the text (already correct).

## 6. Traffic-light button geometry — [VERIFIED cell model]

### Widget cells

`+[NSThemeFrame sizeOfTitlebarButtons:]` @`0x5256e` and
`_[NSThemeWidgetCell cellSizeForBounds:]` @`0x4c520`:
- Regular close/min/zoom (CoreUI button IDs 0x19/0x1a/0x1b, 0x7f–0x81):
  **20.0 × 18.0** (`DAT_00a3f568` / `DAT_00a3f820`).
- Utility (0x23/0x24/0x25, 0x9f): **13.0 × 14.0** (`DAT_00a3f130` /
  `DAT_00a3f1b8`); utility v2 (0x94): 8.0 × 9.0; toolbar pill (0x26):
  21.0 × 11.0; lock (0x9d): 19.0 × 20.0.
- Button IDs from `+[NSWindow standardWindowButton:forStyleMask:]` @`0x46055`:
  close 0x19 regular / 0x7f textured / 0x23 utility / 0x94 utility&0x400 /
  0x9c &0x2000; miniaturize 0x1a/0x80/0x24; zoom 0x1b/0x81/0x25; pill
  0x1c/0x82/0x26; lock 0x9d.

### Layout

- `_minXTitlebarWidgetInset` @`0x50a1f`: regular **5.0** (`DAT_00a3f038`);
  utility 5.0 (side-utility 2.0, `DAT_00a450b0`); textured 7.0.
- `_windowTitlebarButtonSpacingWidth` @`0x52644`: regular **1.0**
  (`DAT_00a3f078`); utility **5.0**.
- `_minYTitlebarButtonsOffset` @`0x50b32`: regular **−1.0**
  (`DAT_00a3f0a0`); utility 0.0; HUD −2.0.
- `_closeButtonOrigin` @`0x505f8`: x = titlebarRect.x + inset;
  y = titlebarRect.y + 1.0 − offset (bottom-left origin). Min/zoom x =
  previous x + cell width + spacing (`_collapseButtonOrigin` @`0x524b7`,
  `_zoomButtonOrigin` @`0x526ef`).

→ **Cell origins x = 5, 26, 47 (pitch 21) regular; x = 5, 23, 41 (pitch 18)
utility.** The 16×16 (regular) / 14×14 (utility) pictures are centred in
their cells: picture origins x = **7, 28, 49** regular (integer) and
**4.5, 22.5, 40.5** utility (half-pixel — the 14px picture overhangs the
13pt cell by 0.5pt per side). Vertically: regular cell top at 2px from the
window top (22 − (2 + 18)), picture top at 3; utility cell top at 1
(16 − (1 + 14)), picture top at 1.

Port emission (picture-based, whole pixels): regular `edge_inset = 7`,
`spacing = 5` (origins 7, 28, 49, pitch 21 — exact); utility
`edge_inset_utility = 5`, `spacing_utility = 4` (origins 5, 23, 41, pitch
18 — the verified cell origins; the true centred picture x = 4.5 is rounded
to the cell origin because the theme format and compositor lay pictures out
on whole pixels — [INFERRED] rounding of a [VERIFIED] half-pixel position).
Vertical placement in the compositor ((bar − picture)/2 = 3 regular, 1
utility) matches the verified picture tops exactly.

### Button image sizes and states (ArtFile.bin) — [VERIFIED]

- Regular window buttons: **16×16** (images 2454/2467/2470 etc.); visible
  circle bbox (1,2)–(14,15) within the image.
- Utility window variant1 buttons: **14×14**; solid (α≥200) circle 8×8 at
  offset (3,3) — too small vs the reference screenshot.
- Utility window variant2 buttons: **17×17**; solid (α≥200) circle **11×11
  at offset (3,3)** — matches the reference screenshot's measured 11pt
  visible circles exactly. **The port uses variant2** (revision 27).

**ArtFile naming caveat [VERIFIED by pixel inspection 2026-12-27]:** for
regular windows the `active-...-regularwin` entries are the key-window
(coloured) buttons; for utility windows the `active-...-utilwin` entries
(2455/2468/2471) are the **main-NOT-key** variants and draw **grey**
buttons. The utility key-window (coloured) variants are the
`...-key-utilwin` entries. **Variant2** (used by the port since revision
27): red close **2500**, yellow minimize **2580**, green zoom **2582**
(pixel-verified: 17×17 artwork, 11×11 solid circle at offset (3,3)).
Variant1 (superseded): red close 2499, yellow minimize 2579, green zoom
2581 (14×14 artwork, only 8×8 solid circle). The no-prefix entries are
byte-identical artwork.

**Reference screenshot measurements [VERIFIED 2026-12-27]** from
`re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png`
(2880×1800 Retina, window at physical x=1132..1746, y=250..1008 → logical
307×379 at 2x): utility traffic-light visible circles are **11×11 logical
px** at x=6.0/24.0/42.0 from the window's left edge (pitch 18), y≈2.0..12.5
from the window top. Variant2 artwork (17×17, solid circle at offset 3,3)
placed at picture origins x=3/21/39 puts the solid circles at exactly
x=6/24/42. Emitted as `size_utility = [17, 17]`, `spacing_utility = 1`,
`edge_inset_utility = 3`.

| Button  | State    | Regular | Utility v2 (key) | Utility v1 (key, superseded) |
|---------|----------|---------|------------------|------------------------------|
| close   | normal   | 2454    | **2500**         | 2499                         |
| close   | hover    | 2504    | 2506             | 2505                         |
| close   | pressed  | 2501    | 2503             | 2502                         |
| close   | inactive | 2496    | 2498             | 2497                         |
| close   | disabled | 2493    | 2495             | 2494                         |
| minimize| normal   | 2467    | **2580**         | 2579                         |
| minimize| hover    | 2586    | 2588             | 2587                         |
| minimize| pressed  | 2583    | 2585             | 2584                         |
| minimize| inactive | 2573    | 2575             | 2574                         |
| minimize| disabled | 2567    | 2569             | 2568                         |
| maximize| normal   | 2470    | **2582**         | 2581                         |
| maximize| hover    | 2594    | 2596             | 2595                         |
| maximize| pressed  | 2591    | 2593             | 2592                         |
| maximize| inactive | 2576    | 2578             | 2577                         |
| maximize| disabled | 2570    | 2572             | 2571                         |
| maximize| disabled | 2570    | 2571             | —                                |

### Window border widths — [VERIFIED]

`-[NSThemeFrame _minXWindowBorderWidth]` @`0x50955`,
`_maxXWindowBorderWidth` @`0x5095e`, `_minYWindowBorderHeight` @`0x143fb7`,
`_maxYWindowBorderHeight` @`0x33df30` — all return **0.0**.

## 7. Titlebar background — [VERIFIED end-to-end: mechanism AND exact rows]

- `-[NSThemeFrame _drawNormalTitleBar]` @`0x742b32` makes exactly ONE fill
  call: `_normalTitleBarFillColor` (a pattern color) over
  `_normalTitleBarFrame`, phase (0,0), fraction 1.0 (helper @`0x317b3c`).
  **No second pass, no noise overlay** — the bar is exactly the pattern.
- `-[NSThemeFrame _normalTitleBarFrame]` @`0x742a2d` = the window `bounds`
  with height set to `_[NSTitledFrame _titlebarHeight]` (22 regular /
  16 utility) and y adjusted so the bottom edge stays — the bar is anchored
  at the window's top and is exactly 22/16pt tall, **separator row
  included** (the pattern's last row is the separator line; content starts
  at y = 22/16, not 23/17).
- `-[NSThemeFrame _normalTitleBarFillColor]` @`0x742ac0` =
  `__NSGetThemePartPattern(partID, _currentThemeState)`:
  part **0x14 (20)** regular, **0x1e (30)** utility, **0x93 (147)**
  side-utility (`styleMask & 0x200`); state from `_currentThemeState`
  @`0x264993`: **0** key, **1** main-not-key, **3** inactive.
- `__NSGetThemePartPattern` @`0x7b8ffe` tail-jumps to the AppKit-local
  `_GetThemePattern` @`0x7b8e41` with patternID = `part << 19 + 0x2000 +
  state` (AppKit imports no Carbon `GetThemePattern` — the earlier
  "HIToolbox → CoreUI" mechanism note was wrong). `_GetThemePattern` →
  cache `_gPatternCache` → miss → `_GetThemeImage` @`0x99356` → cache
  `_gImageCache` → miss → scans **`_gThemeResourceTable`** @`0xa45fc0`
  (AppKit `__DATA`, 1944 entries × 16B: {u64 key, i16 imageID@+8,
  i16 variant@+0xa, i16 @+0xc, i16 @+0xe}) for key == patternID.
- Table hits [VERIFIED]: `0xa02000` (regular, key) → image **2005**
  variant 0; `0xa02001` (main-not-key) → 2005 variant 2; `0xa02003`
  (inactive) → 2005 variant 1; `0xf02000`/`0xf02003` (utility) → image
  **2210** variants 0/1; `0x4982000`/`0x4982003` (side-utility) → image
  **2216** variants 0/1.
- `_GetThemeImage` → `__NSReadThemeImageFromRsrc` @`0x38cbf3(imageID,
  variant)` → `__NSOpenThemeFile` @`0x997f9` → HIToolbox
  `OpenThemeResFileMapped` → `MakeThemeFSRef` @`0x289fc`, which looks up
  the CFString **"Extras2.rsrc"** in the HIToolbox bundle:
  `/System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/
  HIToolbox.framework/Versions/A/Resources/Extras2.rsrc`, resource type
  **'pxm#'**, resource ID = imageID.
- 'pxm#' format [VERIFIED from the parsing code @`0x38cd5f`–`0x38cf16`]:
  header 24B (u16 version=3 @0, u16 flags @2 — bit0 shared mask, bit2
  force bpp=32; Rect top/left/bottom/right u16 @4; u16 bpp @12; u16
  imageCount @22), then masks ((flags&1 ? 1 : count) × h × 16-bit-aligned
  1bpp rows), then count × RGBA32 images (rowBytes = ((bpp×w+15)>>3)&~1,
  rows top→bottom). Variant selects the image. Resources: 2005
  "Document Window Titlebar Stretch" 8×22 count 3; 2004 endcaps 24×22;
  2210 "Util Window Title w/Text" 8×16 count 2; 2208 8×12; 2216 side-util
  12×8; 2217 16×8.

### Exact rows [VERIFIED from the artwork pixels]

Regular 22pt bar, pxm# 2005 (row = y from the window top; the last row is
the separator line):

- **Active (variant 0)**: `#f9f9f9 #efefef #e8e8e8 #e6e6e6 ×3 #e4e4e4
  #e3e3e3 #e2e2e2 #e0e0e0 #dfdfdf #dddddd #dbdbdb #d9d9d9 #d7d7d7
  #d6d6d6 #d3d3d3 #d1d1d1 #cfcfcf #cccccc #cacaca`, row 21 `#8c8c8c`.
- **Inactive (variant 1)**: `#fafafa #f1f1f1 #ececec`, then alternating
  2-row stripes `#f0f0f0`/`#ececec` (rows 3–20), row 21 `#8c8c8c`. The
  stripes are baked into the artwork (this is what
  `_drawTitleBarBackgroundInClipRect:` @`0x2647b3` "disabling dithering
  for non-key windows" relates to).
- **Main-not-key (variant 2)**: smooth `#fefefe`→`#e3e3e3` rows 0–20,
  row 21 `#9d9d9d`. (The port has no main-not-key state; its "active" is
  the key variant — documented limitation.)

Utility 16pt bar, pxm# 2210:

- **Active**: `#f7f7f7 #ebebeb #e6e6e6 ×2 #e5e5e5 #e3e3e3 #e1e1e1
  #dfdfdf #dddddd #dadada #d7d7d7 #d4d4d4 #d2d2d2 #cfcfcf ×2`, row 15
  `#8e8e8e`.
- **Inactive**: 2-row stripes `#f0f0f0`/`#ececec` (rows 0–14), row 15
  **`#b3b3b3`** — lighter than the active separator.

Side-utility, pxm# 2216 (12×8, horizontal gradient): active `#f5f5f5` →
`#d1d1d1` with an `#8e8e8e` right edge column; inactive `#f0f0f0`/`#ececec`
columns with a `#b3b3b3` right edge. (Side-utility windows are not
implemented in the port.)

### Port

- `make_theme.py` encodes each row run as a pair of gradient stops at the
  run's row boundaries (positions = row/22 or row/16, top = 0.0); shared
  boundary positions render as hard edges in cairo (verified with a
  pixel-exact render test: all 76 rows of the four fills come out in their
  exact colours at 1x). The bottom row (separator) and top row (highlight)
  are baked into the bands, so the theme's `separator`/`highlight` keys are
  empty and the bar is exactly 22/16pt tall — the earlier port drew a 22pt
  gradient PLUS a separator row below (23pt total), one pixel too tall.
- The earlier stops (CoreUI colour table idx 234–239: #ebebeb/#d2d2d2/
  #c3c3c3/#b4b4b4 active, #fafafa/#e1e1e1 inactive, at positions
  1.0/0.5/0.25/0.0 and 1.0/0.0) **do not match this artwork** — those
  table entries belong to other theme parts. The CoreUI colour-table
  extraction (`coreui_colors.py`) was removed from the import pipeline;
  the titlebar no longer derives from it.
- The earlier noise overlay (SArtFile entry 112 at 0.3, "overlay" blend)
  was an artifact of the misread stops: the pattern artwork carries no
  noise and `_drawNormalTitleBar` makes a single fill. Removed;
  `titlebar-noise.png` is no longer extracted. SArtFile entry 47 remains
  unconfirmed and unneeded.
- Utility windows got no distinct bar before (the decorator painted the
  regular 22pt fill and used the regular height for the top margin); the
  theme now carries `background_utility`/`background_utility_inactive`
  and the decorator uses `get_title_height()` for the bar and the top
  margin, so utility windows (e.g. the classic About panel) draw the
  verified 16pt bar.
- The unified/joined toolbar path is now traced (see below): the real
  artwork is Extras2.rsrc 'pxm#' 5900 + 5910, both smooth opaque gradients
  with no separator row, so a joined window must never paint the regular
  bar's baked bottom row. `background_joined*` keeps its earlier approximate
  endpoints; revision 23 made the About toolbar continue the joined title
  bar's slope so the 42-row ramp renders as one continuous gradient.

### Unified title+toolbar artwork [VERIFIED]

- `-[NSThemeFrame _drawUnifiedToolbar:]` @`0x2649ee` forwards to
  `_drawUnifiedToolbarWithState:inFrame:` @`0x264b30`, which calls
  `_drawUnifiedToolbarBackgroundInRect:withState:` @`0x742781` with the
  FULL unified frame (title bar + tool bar together).
- The background comes from theme parts **150** and **151**
  (`__NSGetThemePartImages`), resolved through `_gThemeResourceTable`
  @`0xa45fc0` (key = `part << 19 + 0x2000 + state`): part 150 → image
  **5900** (8×80, variants 0 key / 1 main-not-key), part 151 → image
  **5910** (8×62, variants 0/1). State 3 (inactive) takes a different path
  in the caller (part 0x98 = 152, not traced further).
- Both artworks are smooth, fully opaque vertical gradients with **no
  separator row and no hard bands** — unlike the regular title bar pattern
  (pxm# 2005), whose last row is the separator:
  - pxm# 5900 variant 0 (key): row 0 `#eaeaea` → row 79 `#c7c7c7`/`#c8c8c8`;
    variant 1: `#fcfcfc` → `#d7d7d7`.
  - pxm# 5910 variant 0 (key): row 0 `#ebebeb`/`#ececec` → row 61
    `#d6d6d6`/`#d7d7d7`.
- Compositing [INFERRED from the disassembly, not pixel-verified]: for a
  frame shorter than 62pt, pxm# 5900 is drawn stretched into the frame with
  `NSCompositeCopy`, then pxm# 5910 stretched into the same frame with
  `NSCompositeSourceOver` at fraction = frameHeight/62, but only when the
  frame is taller than `_titlebarHeight`. The visual result is one
  continuous ramp across title bar and tool bar — which is why the port's
  two-gradient approximation must keep one slope across the boundary
  (revision 23) and why a joined window must never show the regular bar's
  baked separator row.

## 8. Utility window detection — [VERIFIED]

`-[NSThemeFrame _normalTitleBarFillColor]` @`0x742ac0` selects the theme
part by window kind (§7). `-[NSThemeFrame _wantsSideUtilityTitleBar]`
@`0x55415`: YES when `styleMask & 0x200 != 0` and not hiding the titlebar.
`-[NSThemeFrame _tileTitlebarAndRedisplay:]` @`0x5005b`: for
`styleMask & 0x200`, sets `setObscured:1` on the minimize and zoom button
cells — only close stays fully enabled on side-utility windows.

## 9. Classic About This Mac panel — [VERIFIED from nib]

`loginwindow.app/Contents/Resources/English.lproj/AboutThisMac.nib`
(keyed archive, decoded in earlier audits — see
RE_SPEC_SystemInformation_About.md V5):
- `NSWindowClass = NSPanel`
- `NSWindowStyleMask = 147` = Titled(1) | Closable(2) | **Utility(16)** |
  **NonactivatingPanel(128)** — no Miniaturizable, no Resizable
- Design frame `{{412, 449}, {307, 377}}`
- Title "About This Mac"; text fields archive plain **Lucida Grande**
  10/11/12 (+ LucidaGrande-Bold 11) explicitly.

Consequences implemented in the port:
- `darwinism-about --classic` uses app_id `darwinism-about-classic`
- `utility_panel_apps = ["darwinism-about-classic"]` in sea-lion.toml
  → compositor draws the compact utility title bar (16pt) with 14×14
  traffic-light buttons and the 11pt utility title font
- Only the close button is enabled.

## 10. Toolbar metrics (NSToolbarView) — [VERIFIED values]

`__NSToolbarMetricsGetDefault` @`0x1380e6` returns an 8-double struct by
window type; `showsBaselineSeparator` selects the baseline variant:

| Struct | Address | Values |
|--------|---------|--------|
| defaultAquaMetrics | `0xa45330` | **{4, 4, 1, 0, 0, 3, 1, 1}** |
| defaultAquaMetrics_nobaseline | `0xa45510` | {4, 4, 0, 0, 0, 3, 1, 1} |
| defaultMetalMetrics | `0xa453d0` | {4, 4, 3, 0, 0, 3, 1, 1} |
| defaultMetalMetrics_nobaseline | `0xa455b0` | {4, 4, 2, 0, 0, 3, 1, 1} |
| defaultFullScreenMetrics | `0xa45470` | {4, 4, 3, 12, 0, 3, 1, 1} |
| defaultFullScreenMetrics_nobaseline | `0xa45650` | {4, 4, 2, 12, 0, 3, 1, 1} |

Field semantics [INFERRED]: [0] = left margin 4, [1] = right margin 4,
[2] = baseline separator height (1 aqua / 3 metal; 0/2 nobaseline),
[3] = fullscreen top inset 12, [4..7] = {0, 3, 1, 1}.
`-[NSToolbarView _baselineViewFrame]` @`0x2b9c20`: baseline separator 1.0pt
high (2.0 for dark windows), y offset `DAT_00a3f0a0` (−1).

Port note: the About window's `toolbar_left_margin = 8` is the SPInfo tab
well's leading margin (empirically verified against the 10.9.5 appearance),
NOT an NSToolbarView metric — it stays 8. No port key currently consumes the
NSToolbarView margins; they are recorded here for unified-toolbar work.

## 11. System.clr decoded (legacy catalog reference only)

Decoded with the `typedstream` package. Named colors (group "System"):
windowFrameTextColor = calibrated white 1.0 (legacy catalog; NOT the
on-screen value — see §3), windowFrameColor = black, controlColor /
knobColor / controlBackgroundColor = white 0.6667 (#aaaaaa),
controlShadowColor / disabledControlTextColor = white 0.3333 (#555555),
gridColor / scrollBarColor / windowBackgroundColor = white 0.5,
controlHighlightColor / textBackgroundColor / highlightColor = white 1.0,
textColor / controlTextColor / headerTextColor = black. Treat catalog values
as legacy reference only — the on-screen colors resolve through
NSDynamicSystemColor (§3).

## 12. AppKit `__DATA` constants read

| Address    | Value         | Used by                              |
|------------|---------------|--------------------------------------|
| `0xa3f038` | 5.0           | `_minXTitlebarWidgetInset` (regular) |
| `0xa3f060` | −2.0          | `_minYTitlebarButtonsOffset` (HUD)   |
| `0xa3f070` | 0.5           | blend fraction (notActiveWindowTitlebarTextColor) |
| `0xa3f078` | 1.0           | button spacing (regular), y formula, blackDeviceColor alpha |
| `0xa3f098` | 0.4           | `_engravedOffsetTextColor` alpha     |
| `0xa3f0a0` | −1.0          | `_minYTitlebarButtonsOffset` (regular) |
| `0xa3f130` | 13.0          | utility button cell width            |
| `0xa3f1b8` | 14.0          | utility button cell height           |
| `0xa3f140` | 19.0          | titlebar min height (& 0x2000)       |
| `0xa3f818` | 16.0          | titlebar min height (utility)        |
| `0xa3f860` | 22.0          | titlebar min height (regular)        |
| `0xa3f568` | 20.0          | regular button cell width            |
| `0xa3f820` | 18.0          | regular button cell height           |
| `0xa3f270` | 7.0           | `_minXTitlebarWidgetInset` (textured) |
| `0xa40320` | [−1.0, 1.0]   | emboss offset table                  |
| `0xa40618` | 0.6667        | lightGrayDeviceColor (windowFrameColor) |
| `0xa44e70` | [4.0f, 8.0f]  | `roundedCornerRadius`                |
| `0xa44e80` | 0.63          | inactive title alpha (HUD/non-dark only) |
| `0xa450b0` | [2.0, 5.0]    | `_minXTitlebarWidgetInset` utility   |
| `0xa45330` | {4,4,1,0,0,3,1,1} | defaultAquaMetrics               |

## 13. Remaining [UNKNOWN]s

1. ~~Exact gradient stop positions~~ **RESOLVED [VERIFIED]** — §7: the
   pattern is AppKit-internal → `_gThemeResourceTable` → HIToolbox's
   Extras2.rsrc 'pxm#' 2005/2210/2216; every row's colour is decoded and
   encoded in the port.
2. ~~Which rendition serves theme part 0x14~~ **RESOLVED [VERIFIED]** —
   §7 (pxm# 2005, variants 0/1/2 for key/inactive/main-not-key). SArtFile
   entry 47 is not the titlebar pattern and is not needed.
3. ~~General-UI meta font selectors~~ **RESOLVED [VERIFIED]** — §4: every
   general-UI selector (menu, controlContent, message, system, label,
   toolTips, palette, titleBar) resolves to the hidden **.LucidaGrandeUI**
   face; the port's `UI_FONT_FAMILY` is now ".Lucida Grande UI".
4. ~~The title's exact baseline within the bar~~ **RESOLVED [VERIFIED
   algorithm, INFERRED numbers]** — §15 below: `_titlebarTitleRect` →
   `_defaultTitlebarTitleRect` @`0x14d1f7` fully traced; with the verified
   line heights (16px @13pt, 13px @11pt) the title cell is vertically
   centred, baseline ≈ 15.57px from the top in the 22pt bar and ≈ 11.63px
   in the 16pt utility bar (0.5px above naive centering). The cell height
   itself (NSTextFieldCell padding path) remains [INFERRED].
5. Live-Mac pixel sampling of the title/emboss colors would confirm the
   static chains in §§3–5 end-to-end (all links are [VERIFIED] statically).
6. ~~The unified/joined toolbar artwork (`_drawUnifiedToolbar`)~~
   **RESOLVED [VERIFIED]** — §7 below: pxm# 5900 + 5910, smooth opaque
   gradients, no separator row. The port's `background_joined*` endpoints
   remain an approximation; the exact compositing (stretch + SourceOver
   fraction) is [INFERRED] (§7).

## 14. App-wide typography/color audit (item 4)

Audited `make_theme.py`, `src/session/make_app_theme.py`,
`src/session/write_interface_settings.py`, `src/apps/darwin-apps/app-styles/`,
`src/apps/darwin-apps/aqua/`, and `src/apps/system-information/` for 10.9.5
typography, control sizes, and colors.

### Fixed in this pass

- **`make_theme.py`**: title color #404040 → **#000000** [VERIFIED §3];
  inactive title = same black (0.63-alpha mechanism removed for regular
  windows) [VERIFIED §3]; emboss #ffffffcc → **#ffffff66** (alpha 0.4),
  same for active/inactive/joined [VERIFIED §5]; title font family
  "Lucida Grande" → **".Lucida Grande UI"** for `window_title` +
  new `window_title_utility` (11pt) [VERIFIED §4]; other UI font keys split
  to `UI_FONT_FAMILY = "Lucida Grande"` (untraced selectors, §4);
  `about_version`/`about_footer` moved to `ABOUT_FONT_FAMILY` (nib archives
  plain Lucida Grande 12/10); button constants to the verified cell model
  (inset 5 / cell 20 / gap 1 regular; 13 / 5 utility) emitting edge_inset 7,
  spacing 5, edge_inset_utility 5, spacing_utility 4 [VERIFIED §6];
  titlebar heights 22/16 comments upgraded to [VERIFIED §1].
- **`AquaTheme.cpp` `mavericksLight()`**: `titleText`/`titleTextInactive` →
  `g(0)` (black, both states), `titleShadow`/`toolLabelShadow` → white at
  alpha 102 (0.4); new `Theme::titleFamily()`/`Theme::titleFont()` using the
  ".Lucida Grande UI" face with fallbacks, used by `AquaWindow`'s TitleBar
  (which already used 11pt for utility titles).
- **Compositor** (`theme-file.cpp`/`deco-theme.cpp`/`theme-file.hpp`): new
  optional `fonts.window_title_utility` key; `render_text` uses it for
  utility windows.
- **`updates.toml` revision 21**: corrections bringing already-imported
  themes to the verified values (only where the old value is still present)
  + settings adding `fonts.window_title_utility` and the emboss keys where
  lacking.

### Verified correct (no change needed)

- **`make_app_theme.py`**: reads all colors from the theme's `[controls]`
  table; no hardcoded Mavericks values. Correctly theme-driven.
- **`write_interface_settings.py`**: reads fonts/colors from the theme;
  converts pixel sizes to points at 96 DPI (`POINTS_PER_PIXEL = 72/96`).
- **`system-information/session.cpp`**: `applyApplicationFont()` sets
  `QFont::PreferNoHinting` per AGENTS.md §2. Font family/size read from
  theme.
- **`Mavericks.qml`**: tab label color/emboss read from the theme's
  `tab_label_color`/`tab_label_emboss_color` — picks up the verified values
  automatically; no hardcoded titlebar colors.
- **`make_dark_theme.py`**: reads title colors from ProKit (the dark
  variant's color source). Intentionally keeps its own design. Not a
  Mavericks-light parity target.

### Known limitations (documented, not fixed)

- The Aqua theme (`AquaTheme.cpp`) hardcodes Mavericks colors rather than
  reading them from theme.toml. This is by design (the style encodes
  multiple design variants: Snow Leopard, Mavericks, Mojave).
- `system-information/window.cpp` has some hardcoded colors (selection
  gradients, header sort colors) verified against the 10.9.5 binary in
  earlier audits (see mavericks-porting.md, "Menu drawing").
- The `about_label`/`about_value`/`about_heading` font keys are shared by
  the classic About panel (whose nib archives plain "Lucida Grande") and
  the tabbed System Information window (whose SPInfo*.nib fields archive
  ".LucidaGrandeUI") and still use the public face for both; splitting the
  keys is pending (§4).
- The port has no main-not-key window state; its "active" titlebar is the
  key variant (pxm# 2005 variant 0), not variant 2 (§7).
- The unified/joined toolbar artwork is traced (§7): pxm# 5900 + 5910.
  `background_joined*` endpoints remain an approximation; revision 23 made
  the About toolbar continue the joined title bar's slope so the unified
  ramp renders continuously.

## 15. Title rect and baseline inside the bar — [VERIFIED algorithm, INFERRED numbers]

`-[NSThemeFrame _titlebarTitleRect]` @`0x14d0ac`: NSZeroRect if the window
hides its title; else `-[NSWindow _customTitleFrame]` @`0x14d1a3` (forwards
to the border view's `_defaultTitlebarTitleRect`, else zeros); else
`_defaultTitlebarTitleRect` directly.

`-[NSThemeFrame _defaultTitlebarTitleRect]` @`0x14d1f7` (stret):
- NSZeroRect if `(styleMask & 0x200) == 0 && titleCell == nil`.
- `cellSize` = `_[NSThemeFrame _titleCellSize]` @`0x14d5a5` (title cell's
  stringValue sized via `_size:ofCell:withTitle:`, cached; width clamped
  ≥ 10.0); `maxRect` = `_[NSTitledFrame _maxTitlebarTitleRect]` @`0x14d9aa`
  = the titlebar rect (§1) inset by the decoration min widths and the
  button spacing width.
- `cellH'` = min(maxRect.h, cellH); **vertOffset = ceil(snap(round(
  (maxRect.h − cellH')/2)))** measured from the bar's BOTTOM, where
  snap(x) = round(x) when |x − round(x)| ≤ 0.125 else x (helpers:
  `0x9b3eb2`=round, `0x9b3b46`=ceil, `0x9b3c3c`=floor).
- centeredX = floor(snap(round((bounds.w − cellW − fileBtnW −
  autosaveW)/2))); y = maxRect.oy + vertOffset (−1.0 for HUD windows);
  x = max(maxRect.ox, fileBtnW + centeredX); width = ceil(min(maxRect.w,
  cellW)).

Font line height [VERIFIED] — `___NSFontInstanceInfoInitializeMetricsInfo`
@`0x6e785`: `_defaultLineHeightForUI = floor(CTAscent + 0.5) +
floor(CTDescent + 0.5)`; `_defaultLineHeight = _defaultLineHeightForUI +
typLeading` (typLeading = floor(leading + 0.5) when leading > 0).
LucidaGrande.ttc face 2 (.LucidaGrandeUI) metrics [VERIFIED from the font
tables]: upm 2048, hhea asc 1980 / desc −432 / lineGap 0, fsSelection bit7
clear (hhea metrics used). At 13pt: ascent 12.5684, descent 2.7422 → line
height floor(13.0684) + floor(3.2422) = **16**. At 11pt: 10.6348 / 2.3203
→ **13**.

Baseline [INFERRED numbers on a VERIFIED algorithm]: the title cell height
(NSTextFieldCell padding path in `cellSizeForBounds:`) is not fully
resolved — all padding-adding paths violate the hard constraint that the
utility bar is exactly 16pt, so the primary hypothesis is cellH = line
height (zero-padding path). Then:
- Regular 22pt bar: vertOffset = ceil(snap(round((22−16)/2))) = 3 → title
  rect rows 3–19; baseline = 3 + 12.5684 ≈ **15.57px from the window top**
  (exactly centred).
- Utility 16pt bar: vertOffset = ceil(snap(round((16−13)/2))) = ceil(1.5)
  = 2 (round(1.5) = 2, |1.5 − 2| = 0.5 > 0.125 so the raw 1.5 would be
  kept — the ceil of the snapped value gives 2) → title rect rows 1–14;
  baseline = 1 + 10.6348 ≈ **11.63px from the bar top** — 0.5px HIGHER
  than naive centering (12.13).

The port centres the title text in `get_title_height()` (22/16), which
matches the regular bar exactly and the utility bar within 0.5px
([INFERRED]; sub-pixel, documented, not fixed).

### Utility button origin and the layout-ordering bug [VERIFIED]

- `-[NSThemeFrame _closeButtonOrigin]` @`0x505f8`: X = titlebarRect.x +
  `_minXTitlebarWidgetInset`; for normal and utility windows Y =
  titlebarRect.y + 1.0 − `_minYTitlebarButtonsOffset` (bottom-left
  coordinates). `_minYTitlebarButtonsOffset` @`0x50b32`: **utility window
  = 0.0**, regular Aqua = −1.0 (via `_drawsBaroloFrame` = NO), HUD = −2.0.
  So AppKit places the 14pt utility button cell at top-down row 1 of the
  16pt bar — the cell is NOT naively centred ((16−14)/2 = 1 coincides).
- The extracted utility button PNGs (14×14) carry the circle at image rows
  2–12 (rows 0–1 and 13 empty), so the circle lands at bar rows 3–13.
- **Port bug found and fixed [VERIFIED live]:** `decoration_layout_t`
  cached `titlebar_size`/`border_size` in its constructor, but the
  decorator sets `theme.set_utility_window(true)` only AFTER the layout is
  constructed (`simple_decorator_t`'s ctor, deco-subsurface.cpp). Utility
  windows therefore laid out their widgets for the regular 22pt bar inside
  a correctly painted 16pt bar: buttons at y = (22−14)/2 = 4 (circle rows
  6–16, overlapping the separator row) and the title area 22pt tall
  (baseline at bar row 15, one row above the separator — the "title touches
  the bottom separator" glitch). Fix: `decoration_layout_t::resize()`
  re-reads `theme.get_title_height()`/`get_border_size()` (deco-layout.cpp),
  which runs after the setters. Live-measured after the fix (headless
  Wayfire + build-tree plugin, sea-lion theme): utility circle at bar rows
  3–13 exactly as AppKit places it, title glyphs at bar rows 3–11 with
  baseline at row 12.0 (AppKit 11.63; the 0.37px is Pango's line-height
  rounding, sub-pixel), three clear rows above the separator.

## 16. Menu bar title drawing (HIToolbox) and the Linux font-matching root cause [2026-12-27 session]

### HIToolbox menu title drawing

- `-[HIMenuBarView DrawTextTitle:...]` @`0x2662c` (HIToolbox.framework,
  unencrypted) draws menu bar titles with CoreText. Its attribute dictionary
  comes from `-[HIMenuBarView GetTextTitleAttributes]` @`0x26800`, which
  builds `{kCTBaselineReferenceInfoAttributeName: {kCTBaselineReferenceFont:
  kCTBaselineOriginalFont}}` — [VERIFIED] by resolving the GOT slots with
  `llvm-objdump --macho --bind`: 0x2AB3D8 = `_kCTBaselineReferenceFont`,
  0x2AB3D0 = `_kCTBaselineOriginalFont`, 0x2AB3E0 =
  `_kCTBaselineReferenceInfoAttributeName` (CoreText); the neighbouring slot
  0x2AB3E8 = `_kCTFontAttributeName` carries the font itself.
- DrawTextTitle calls the text-drawing helper @`0x2688a` **twice**, with the
  1.0pt constant @`0x28f360` added to the y coordinate between the passes —
  [VERIFIED] structure, [INFERRED] meaning: an emboss pass one point below
  plus the main pass, the same engraved style as the verified window-title
  emboss (§5). The emboss colour is not isolated in the trace; the port uses
  the window title's verified white-at-0.4 (`#ffffff66`) [INFERRED].
- [UNKNOWN] the exact CTFont creation for menu titles (MeasureMenuTitle
  @`0x2389a` reads the title style from MenuData through a `'shor'` FourCC
  call @`0x23e5d`; the font object itself was not traced to its name/size).
  The port keeps the theme's verified general-UI face at 14px bold for the
  app name (app_name_bold) — consistent with 10.9.5's appearance.
- Dock.app's hover label has since been traced: RE_SPEC_Dock_MenuBar.md.
  Only its font's face is still [UNKNOWN].

### Linux/Qt font-matching root cause (why bold looked bloated)

- [VERIFIED] Qt 6.12 reads only the FIRST family value of each font
  (nameID 1). LucidaGrande.ttc's hidden UI faces (2/3) give "System Font"
  there; the ".Lucida Grande UI" entry lives in alternate name records that
  fontconfig exposes but Qt's family enumeration does not
  (QFontDatabase::families() lacks it; styles() is empty; exactMatch = 0).
- [VERIFIED] the request therefore fuzzy-matched to "System Font [APPL]" —
  the San Francisco fonts of the mojave theme, visible because both themes'
  font folders are symlinked into ~/.local/share/fonts and the generated
  fontconfig isolation conf (make_app_theme.write_fontconfig_isolation) is
  written under a XDG_CONFIG_DIRS directory that fontconfig never reads
  (Arch's /etc/fonts/fonts.conf includes only /etc/fonts/conf.d; no
  FONTCONFIG_FILE is set). Measured: "Finder" at 14px bold rendered at
  44.73px (SF metrics) instead of the Lucida UI face's 45.80px.
- [VERIFIED] fix: the theme installer now cuts faces 2/3 out of
  LucidaGrande.ttc as standalone fonts (fonts/LucidaGrandeUI.ttf,
  fonts/LucidaGrandeUI-Bold.ttf) whose name tables really carry the family
  ".Lucida Grande UI" (and usWeightClass normalised 500/600 → 400/700 so a
  bold request matches exactly instead of risking synthetic emboldening).
  Re-probed after install: the unchanged QML spec now resolves
  family=".Lucida Grande UI" style=Bold exactMatch=1 at 45.80px.
- [VERIFIED] QML Text also used Qt's default distance-field rendering with
  default hinting; PanelTitle.qml and DockLabel.qml now use
  Text.NativeRendering with Font.PreferNoHinting, matching 10.9.5's
  unhinted native rasterisation of Lucida Grande.

## 17. Dragging a zoomed window — [VERIFIED 2026-12-27 session: no snap-back, size kept]

Question: when a zoomed (maximized) window is dragged by its title bar, does
OS X 10.9.5 snap it back, unzoom it, or move it freely? Traced in AppKit
10.9.5 (`basesystem/extracted/AppKit`, sha256 4d2ea961…; tools: objc_class.py /
objc_find.py / selref.py / disas.py from re-workspace/mavericks):

- [VERIFIED] the title-bar drag moves the window through
  `-[NSWindow _dragWindowRelativeToMouseDown:]` @0x798212, a thunk that reads
  `windowNumber` and tail-calls the Window Server's
  **`_CGSDragWindowRelativeToMouse`** @0x7d6e2c with the mouse point — a pure
  move; the server drags the window relative to the mouse.
- [VERIFIED] the client-side move loop `-[NSWindow _startClientSideMove]`
  @0x7954a8 (with `_stopClientSideMove` @0x795354) installs an event monitor
  and tracks the grab; its code loads `setFrameOrigin:` / `setFrame:display:`
  — origin/frame setters, never a size change.
- [VERIFIED] nothing in the drag path consults the zoom state: the
  `isZoomed` selref (0xcf8f78) is referenced from exactly three places —
  `-[NSWindow isZoomed]` @0x79b042 itself, `-[NSWindow setIsZoomed:]`
  @0x7ac994, and `-[NSWindow setVisible:]` @0x92a260 — none of them in the
  drag path. `setIsZoomed:` has no `__objc_selrefs` entry at all, i.e. no
  AppKit code calls it via objc_msgSend. `zoom:` (selref 0xcf8ce0) is called
  only from the zoom-button handler @0x79846c, `_batchZoom` @0x79dc85 and
  `setIsZoomed:`; `windowShouldZoom:toFrame:` only from `zoom:` @0x79b192.
- [VERIFIED] `-[NSWindow setFrameOrigin:]` @0x1590eb forwards to
  `_setFrame:display:allowImplicitAnimation:stashSize:` @0x1446b3; neither
  reads `isZoomed` nor restores a saved frame.

**Consequence**: dragging a zoomed window in 10.9.5 moves it freely at its
current size and it stays where it is dropped — no snap-back, no unzoom, no
resize. [INFERRED] the zoom flag itself survives the drag (nothing clears
it), so the green button's next click still toggles back to the saved user
frame.

### Port fixes that follow (2026-12-27)

- [VERIFIED root cause] the session config tied Wayfire's
  `move/enable_snap_off` to `window.snap_to_edges` (off on this desktop), so
  a dragged tiled window stayed tiled and the drop re-applied the tile — the
  window snapped back to its maximized position. `make_wayfire_config.py`
  now always writes `enable_snap_off = true` (Wayfire's own default);
  `enable_snap` still follows `snap_to_edges`.
- [VERIFIED root cause] the classic About panel's utility Close button
  rendered grey although the theme on disk already carried the red
  key-window artwork: the decoration plugin caches the parsed theme per
  directory forever (`shared_theme()` in deco-theme.cpp), so a theme
  re-imported while the session ran kept drawing the old artwork until the
  next login. Live pixel forensics proved it: the running compositor drew
  ArtFile 2455 (grey main-not-key close, centre 233,233,233) while no file in
  the current theme directory contains that picture; the on-disk
  `close-utility-normal.png` is 2499 (red, centre 253,122,117) and renders
  red through the repo's own parser/painter. Fixes: `shared_theme()` now
  re-stats `theme.toml` and reloads when its mtime changed; a new
  `themed-decoration/reload-theme` IPC method drops the cache and
  redecorates all views; the Theme Installer calls it after a successful
  import (import-job.cpp) so a re-import shows immediately.
- [VERIFIED] the classic panel's push buttons were emitted at 122x22 — the
  reference screenshot's visible bevel read as the button's size — which
  squeezed the 44x27 ArtFile artwork and faded its borders. AboutThisMac.nib
  archives both buttons as 133x28 frames at x=87; drawn 1:1 that frame shows
  exactly the reference's 122x18 bevel at frame x+5, y+3. `make_theme.py`
  now emits the nib frame model (button_width 133, button_height 27,
  update_button_top 169, more_button_gap 6, footer_gap 12,
  button_text_baseline_row 15.5); updates.toml revision 26 corrects themes
  that already took revision 25's values at the next login. See
  RE_SPEC_SystemInformation_About.md "Metrics (V5b)".
- The decoration's MOVE action now floats a tiled (not fullscreen) view at
  its current geometry before requesting the move
  (deco-subsurface.cpp handle_action), so a title-bar drag of a maximized
  window keeps its size exactly as the 10.9.5 Window Server drag does.
  [INFERRED] the super+drag binding path still uses Wayfire's stock
  snap-off, which untiles to the saved pre-maximize geometry after the
  10-pixel threshold; only the title-bar path is size-preserving.
