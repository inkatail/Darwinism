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

- Bars, buttons, the full screen button and the titles were compared with 10.9 screenshots and a video of a running system: grey steps within 4 of 255, titles within 4.
- The compositor's joined bar has one fixed slope without grain; the original's depends on the height of the tool bar (§7).
- The programs that draw their own bar use the greys with the grain averaged in, not the grain.
- Tab and tool bar labels have the middle grey of the title's gradient, not the gradient.
- The pressed full screen button was not compared. Graphite was, with a screenshot of a running 10.9.5: its bars, titles and the active full screen button are the same as in Aqua.
- The row of white above a unified tool bar's line is drawn in About This Mac and in the programs with a bar of their own, not in other programs' tool bars.
- One font key serves the classic About panel and the tabbed window, though the original has two faces (§4).
- The programs' Aqua style has its colors in code, by design (§14).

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

## 3. Title colour — [VERIFIED: a gradient, #2e2e2e to #4d4d4d]

The cell's color is black, as traced below, but the letters on the screen are
not: CoreUI draws the title as styled text (`_updateStyledTextOptions:`
@`0x18aad2`; in CoreUI `DrawStyledGlyphsWithAdvances` 0x8ea4 and
`CUITextEffectStack` 0x5bfcb, 0x5d3bd). Fonts up to 14pt use the effects
named "TB Segment Effects":

| | Letters, top to bottom of the ink | Drop, 1pt below |
|---|---|---|
| Active | `#2e2e2e` to `#4d4d4d` | white at 0.55 |
| Inactive | the same at opacity 0.58 | white at 0.30 |

Measured in five screenshots: 48 to 70-75. Inactive in the video: 128, with
129 calculated. The labels of the About window's tabs have the same gradient.
On many screenshots the letters are smoothed for an LCD, with coloured edges,
and look heavier; the port smooths in grey.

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

`title_color`, `title_color_bottom` and their `_inactive` forms carry the
gradient; the compositor lays it over the ink of the whole title. HUD and
custom-drawing windows are not drawn by the port's decoration.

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

## 5. Title emboss — [VERIFIED: white, 1pt below; 0.55 active, 0.30 inactive]

What is seen is the drop of CoreUI's text effect (§3). The cell's own emboss,
traced here, has white at 0.4 and is not what a title bar shows.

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

Port: `title_emboss_color` and `title_emboss_color_joined` are `#ffffff8c`,
`title_emboss_color_inactive` is `#ffffff4d`; the compositor draws the copy
1px below, behind the text.

## 6. Traffic-light button geometry — [VERIFIED cell model]

### Widget cells

`+[NSThemeFrame sizeOfTitlebarButtons:]` @`0x5256e` and
`_[NSThemeWidgetCell cellSizeForBounds:]` @`0x4c520`:
- Regular close/min/zoom (CoreUI button IDs 0x19/0x1a/0x1b, 0x7f–0x81):
  **14 × 16**. `_drawsBaroloFrame` @`0x46ba2` answers YES for them, which
  picks the second entry of the tables (0xa45040 {20, 14}, 0xa45030 {18, 16}).
- Utility (0x23/0x24/0x25, 0x9f): **13.0 × 14.0** (`DAT_00a3f130` /
  `DAT_00a3f1b8`); utility v2 (0x94): 8.0 × 9.0; toolbar pill (0x26):
  21.0 × 11.0; lock (0x9d): 19.0 × 20.0.
- Button IDs from `+[NSWindow standardWindowButton:forStyleMask:]` @`0x46055`:
  close 0x19 regular / 0x7f textured / 0x23 utility / 0x94 utility&0x400 /
  0x9c &0x2000; miniaturize 0x1a/0x80/0x24; zoom 0x1b/0x81/0x25; pill
  0x1c/0x82/0x26; lock 0x9d.

### Layout

- `_minXTitlebarWidgetInset` @`0x50a1f`: regular **7.0** (0xa450c0 {5, 7});
  utility 5.0 (side-utility 2.0, `DAT_00a450b0`).
- `_windowTitlebarButtonSpacingWidth` @`0x52644`: regular **6.0** (0xa450a0
  {1, 6}); utility 5.0.
- `_minYTitlebarButtonsOffset` @`0x50b32`: regular **−2.0** (0xa45060
  {−1, −2}); utility 0.0; HUD −2.0.
- `_closeButtonOrigin` @`0x505f8`: x = titlebarRect.x + inset;
  y = titlebarRect.y + 1.0 − offset (bottom-left origin). Min/zoom x =
  previous x + cell width + spacing (`_collapseButtonOrigin` @`0x524b7`,
  `_zoomButtonOrigin` @`0x526ef`).

→ **Regular: cells at x = 7, 27, 47, pitch 20.** The 16×16 pictures are
centred in them, at x = **6, 26, 46** and 3 below the window's top; the
circles start at 8, 28, 48 and 5 below. Seen so in the screenshots.
**Utility: cells at x = 5, 23, 41, pitch 18**; the 14×14 pictures are at
x = 4.5, 22.5, 40.5 and 1 below the top, which the port rounds to 5, 23, 41.

### Full screen button [VERIFIED]

- Place: `_fullScreenButtonOrigin` @`0x5fc9f`. The arrows are 14×14, their
  right edge 4 from the window's and their top 4 below it. The port's picture
  is 16×16, 3 from the right and 3 from the top.
- Shape: SArtFile entry 329, a mask, drawn with CoreUI's "Fullscreen Control
  Effects" (`g_EffectStyleLibrary` 0x1195d0, style 2). All parts are black
  except the drop, white at 0.5, 1 below:

| | Fill | Inner shadow | Inner glow |
|---|---|---|---|
| Active: normal, hover, pressed | .25, .40, .55 | .30, .35, .40 | .20, .25, .30 |
| Inactive: normal, hover, pressed | .15, .30, .45 | .15, .20, .25 | .20, .25, .30 |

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

## 7. Titlebar background — [VERIFIED]

Every standard and utility window is a "dark" one (§3), and for those
`_drawTitleBarBackgroundInClipRect:` @`0x2647b3` finds `_wantsUnifiedToolbar`
@`0x2648c8` true, with a tool bar or without. The way from there:
`_drawUnifiedToolbarWithState:inFrame:` @`0x264b30`, `_NSDrawThemeBackground`
@`0x1880fa`, `CUIDraw`, and in CoreUI
`CUIArtFileRenderer::DrawWindowFrameStandard` 0x254ee with
`CopyWindowTitlebarImage` 0x24d90.

`_drawNormalTitleBar` @`0x742b32` with the pxm# pictures 2005, 2210, 5900 and
5910 of `Extras2.rsrc` (stripes when inactive, `#cacaca` at the end, a line of
`#8c8c8c`) is the old branch, and these windows never take it.

| | Active | Inactive |
|---|---|---|
| Greys (color table 234-239), from the top | `#ebebeb` 0, `#d2d2d2` .5, `#c3c3c3` .75, `#b4b4b4` 1 | `#fafafa` 0, `#e1e1e1` 1 |
| Lowest row | black at .4 | black at .25 |
| Row above it | white at .1 | white at .2 |

- The gradient runs over the title bar **and** the tool bar together.
- Grain: SArtFile entry 112, blended "overlay" at 0.3
  (`CreateBlendedTextureImage` 0x3793b). It darkens the greys on average to
  234, 207, 191, 176 and 250 to 223.
- Highlight: SArtFile entries 86, 88 and 90, one *device* pixel of white at
  0.4 at the top, at both densities.
- The two lines belong to the bar when there is no tool bar
  (`_needsTitlebarSeparator` @`0x264e42`); otherwise the tool bar has them.
- State (`_currentThemeState` @`0x264993`): inactive only when the window is
  neither key nor main. A main window behind a panel looks active.

Checked: a calculated bar differs from Force Quit, Notes, a Finder window and
the utility About panel by 1 or 2 of 255. In 14 screenshots of 10.9 bars
without tool bar the rows are alike.

### Port

- `make_theme.py` writes the four greys, the lines and the grain
  (`images/titlebar-noise.png`, blended by the compositor) for regular and
  utility windows. The lowest rows are part of the fill, so the bar is
  exactly 22 or 16pt tall. `highlight_hairline` makes the highlight one device
  pixel.
- `background_joined*` is one slope that the tool bar carries on. The
  original's slope depends on the height of the tool bar. For a program whose
  tool bar's height is known, `background_joined_for` gives the title bar's
  part of it (About This Mac, App Store); others differ by up to 6 of 255 or more.
- A title that does not divide evenly stands half a pixel to the left
  `[INFERRED — About This Mac in the recording]`.
- Utility windows never count as joined, whatever color their page has.
- Side-utility windows (`styleMask & 0x200`) are not implemented.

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
| `0xa450c0` | {5, 7}        | `_minXTitlebarWidgetInset` (regular uses 7) |
| `0xa450a0` | {1, 6}        | button spacing (regular uses 6)      |
| `0xa45060` | {−1, −2}      | `_minYTitlebarButtonsOffset` (regular uses −2) |
| `0xa45040` | {20, 14}      | button cell width (regular uses 14)  |
| `0xa45030` | {18, 16}      | button cell height (regular uses 16) |
| `0xa3f060` | −2.0          | `_minYTitlebarButtonsOffset` (HUD)   |
| `0xa3f070` | 0.5           | blend fraction (notActiveWindowTitlebarTextColor) |
| `0xa3f078` | 1.0           | y formula, blackDeviceColor alpha    |
| `0xa3f098` | 0.4           | `_engravedOffsetTextColor` alpha     |
| `0xa3f130` | 13.0          | utility button cell width            |
| `0xa3f1b8` | 14.0          | utility button cell height           |
| `0xa3f140` | 19.0          | titlebar min height (& 0x2000)       |
| `0xa3f818` | 16.0          | titlebar min height (utility)        |
| `0xa3f860` | 22.0          | titlebar min height (regular)        |
| `0xa3f270` | 7.0           | `_minXTitlebarWidgetInset` (textured) |
| `0xa40320` | [−1.0, 1.0]   | emboss offset table                  |
| `0xa40618` | 0.6667        | lightGrayDeviceColor (windowFrameColor) |
| `0xa44e70` | [4.0f, 8.0f]  | `roundedCornerRadius`                |
| `0xa44e80` | 0.63          | inactive title alpha (HUD/non-dark only) |
| `0xa450b0` | [2.0, 5.0]    | `_minXTitlebarWidgetInset` utility   |
| `0xa45330` | {4,4,1,0,0,3,1,1} | defaultAquaMetrics               |

## 13. Still open

1. The height of the title's text cell (padding of `NSTextFieldCell`) is **[INFERRED]**, see §15.

## 14. Known limits of the port

- The programs' Aqua style (`AquaTheme.cpp`) has its colors in code, because it draws several designs.
- `about_label`, `about_value` and `about_heading` serve both the classic About panel (Lucida Grande in its nib) and System Information (`.LucidaGrandeUI`); separate keys are open (§4).
- `make_dark_theme.py` takes its title colors from ProKit and is no Mavericks look.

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
  = 0.0**, regular = −2.0 (via `_drawsBaroloFrame` = YES), HUD = −2.0.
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

## 16. Menu bar title drawing (HIToolbox) and the Linux font-matching root cause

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

## 17. Dragging a zoomed window — [VERIFIED: no snap-back, size kept]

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

### In the port

- Wayfire's `enable_snap_off` is always on, or a dragged maximized window would snap back; `enable_snap` follows `window.snap_to_edges`.
- The title bar's MOVE action (`deco-subsurface.cpp`, `handle_action`) floats a tiled window at its current size first. Dragging with Super uses Wayfire's own way and restores the old size **[INFERRED]** from its source.
- The decoration reads `theme.toml` again when the file's time changed, or when `themed-decoration/reload-theme` is called, as the Theme Installer does. Both also drop the pictures it keeps in memory; a new import writes new ones under the same names.
