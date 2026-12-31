# Facts every program shares

Values of 10.9.5 that several programs and the shell need, so nobody measures them twice. **This page is a summary: the linked spec has the evidence and wins if they differ.** Everything is `[VERIFIED]` there unless labeled here. Points, y down, unless noted.

Add a value only when more than one part uses it, with a link to where it is proven.

## Fonts

All interface text is the hidden face `.Lucida Grande UI` (bold: its bold face), not the public "Lucida Grande", unless a nib names another. [Chrome §4](RE_SPEC_Mavericks_Chrome.md)

| Use | Size |
|---|---|
| System, menus in Cocoa's own metrics, window titles | 13 |
| Controls' content, tool tips | 12 |
| Messages, palettes, utility window titles | 11 |
| Labels | 10 |
| Menu bar titles and menu items as HIToolbox draws them | 14 |

Line height for the interface is `floor(ascent + 0.5) + floor(descent + 0.5)`: 16 at size 13, 13 at size 11. [Chrome §15](RE_SPEC_Mavericks_Chrome.md)

## Windows

[Chrome §1-§7](RE_SPEC_Mavericks_Chrome.md)

| | Regular | Utility |
|---|---|---|
| Title bar, its separator included | 22 | 16 |
| Corner radius | 4 | 0 |
| Window buttons: x of the pictures | 7, 28, 49 | 4.5, 22.5, 40.5 |
| Window buttons: size of the pictures | 16 | 14 |
| Separator (last row), active | `#8c8c8c` | `#8e8e8e` |
| Separator, inactive | `#8c8c8c` | `#b3b3b3` |

- Title: black, active and inactive alike; behind it, 1 lower, white at 0.4.
- Title bar rows: `#f9f9f9` at the top to `#cacaca` when active; when inactive, stripes two rows high of `#f0f0f0` and `#ececec`. All rows are in §7.
- With a unified tool bar the gradient runs through both, with no line between them.

## Colors

[General pane, "Highlight color"](RE_SPEC_GeneralPane.md)

| Highlight color | Selected text | Selected rows |
|---|---|---|
| Blue (default) | `#b5d5ff` | `#3875d7` |
| Graphite | `#c7d0db` | `#738499` |

- The other six, and the formula for a custom color, are in the spec.
- Selected rows of an ordinary list are flat. In a window that is not key, rows and selected text are `#d4d4d4`.
- **Two settings, often mixed up.** *Highlight color* changes selected text and rows. *Appearance* (Blue or Graphite) changes controls, source lists' selection, menus' selection, focus rings, row stripes and window buttons.
- `System.clr` has old NeXT greys. Do not take colors from it. [System Information](RE_SPEC_SystemInformation_About.md)

## Menus

[Dock and menu bar](RE_SPEC_Dock_MenuBar.md), [menu drawing](../mavericks-porting.md#menu-drawing), [shortcuts](../mavericks-porting.md#menu-shortcuts), [animation](../mavericks-porting.md#menu-animation)

| | |
|---|---|
| Menu bar height | 22 |
| Title's box | text width rounded up + 18; the Apple menu's is 35 |
| Where a menu opens | flush under the bar, left edge at the title box's left edge |
| Selected item (Blue) | gradient `#6389f8` to `#2160f6`, line above `#587fee`, below `#0d52eb`, none at the sides |
| Menu background | `#f7f7f7`, alpha 251 of 255; 4 above the first and below the last item |
| Submenu arrow | 10 in from the item's right edge, in a space 11 wide |
| Modifier order | Control, Option, Shift, Command: ⌃⌥⇧⌘ |

Item height depends on who draws: menus of the menu bar have rows of 19 (measured in the 2x reference), and AppKit's `NSMenuItemCell` uses text height + 5 and 12 for a separator. Check which one applies before using either.

## Timing

| | |
|---|---|
| Menu opens | at once |
| Menu closes | 0.16 s fade, always |
| Item chosen | dark 50 ms, lit 50 ms, then the fade |
| Menu title flashes for a shortcut | 0.1 s |
| Submenu opens after | 133 ms (8 ticks of 1/60 s) of rest; stays open up to 1 s (60 ticks) while the pointer moves towards it |
| AppKit window changes size (`setFrame:display:animate:`) | `min(0.35, 181 ln(d / 100 + 1) / 750)` s, d the largest change of x, y, width or height; curve `sin²(t π / 2)`. See "Animation of windows" |
| Sheet | the same formula with d = the sheet's height. See below |
| Preference window changes size | `max(250, trunc(80 ln(change / 4 + 1)))` ms, sine ease in and out; times 0.777 in System Preferences. [System Preferences §7.2](RE_SPEC_SystemPreferences.md) |
| Dock hides after | 0.15 s, for `60 floor(ln(travel / 2 + 1) + 1)` ms. [Dock](RE_SPEC_Dock_MenuBar.md) |

### Animation of windows and sheets

[VERIFIED, AppKit assembly]

- `animationResizeTime:` 0x37b561. The 750 is `_windowAnimationVelocity` (0x37b692): with the default `NSWindowResizeTime` above 0 it is 150 / that value instead. AppKit registers no value for it.
- Curve `sin²(t π / 2)`: `_NSHooke1Transform` 0x37bcc0. The timer runs every 0.017 s (`_doAnimation` 0x37a94a).
- Sheet: `_startSheet` 0x37b0d5. Times 1.5 where the window has the metal sheet effect; longer still when the sheet is wider than its window or shifted. Examples: 100 pt high 167 ms, 200 pt 265 ms, 327 pt and more 350 ms.
- Control slows sheets down only if the default `NSSheetFactor` is set.

## Controls

[VERIFIED, AppKit assembly] Points. Sizes are regular / small / mini.

### Scroll bars

| | Always shown (legacy) | Overlay |
|---|---|---|
| Width, regular / small | 15 / 11 | 16 / 14 |
| Track, regular / small | same | 12 / 10 at rest, 16 / 14 with the pointer over it |
| Shortest knob, regular / small | 20 / 16 | 26 |
| Knob from the track's end | 2 | 1, and 1 at the sides |

| Overlay | s | Default that changes it |
|---|---|---|
| Hides after the last scroll | 0.5 | `NSOverlayScrollerHideDelay` |
| ... if the scroll was cancelled / the knob was held / it only flashed | 0.3 / 1 / 1 | flash: `NSOverlayScrollerHideAfterPulseDelay` |
| Fades out | 0.25 | `NSOverlayScrollerHideDuration` |
| Fades in when it flashes | 0.5 | `NSOverlayScrollerPulseFadeInDuration` |
| Grows and shrinks under the pointer | 0.125 | |

How an overlay one is drawn, by code and without pictures; across is from the edge of the contents, for a vertical one 16 wide:

| | At rest | Pointer over it |
|---|---|---|
| Knob with its outline, across | 6 to 15 | 2 to 15 |
| Track | none | 0 to 16 |

- Knob: a capsule filled 1 inside that box, sRGB black at 0.5 (0.55 under the pointer or pressed [INFERRED]), outline 1 wide in white at 0.15. Light knob, for dark contents: white 0.5 / 0.55, outline black at 0.1.
- Track: white at 0.75; over it a gradient from the contents' side, black 0.1 at 0, black 0.06 at 0.1, white 0.06 at 1; on that side a line 1 wide, grey 0.392 at 0.25. With the light knob: only a gradient from grey 0.255 to 0.294, both at 0.85, and the same line.
- It gets no clicks while hidden, so the pointer alone never brings it up. It grows only once shown, and stays wide until it is gone.
- Addresses: knob's box 0xab3c9, clicks 0x223df3, leaving 0x2438c8 (AppKit); knob 0x20cb8, track 0x21cb4 (CoreUI).
- Port: `darwin-apps/aqua/src/OverlayScrollBar.cpp`, for the darwin-apps, Finder and Messages. Missing: growing before the pointer arrives when it heads for the bar (within 10 points, 0x22960e).

Legacy ones light up 0.05 s after the pointer enters and fade over 0.125 s. Addresses: legacy width 0x85184 and 0x2ddc5c; overlay width 0x937aea and 0x937bb1, track 0x937b00 and 0x937bca.

### Focus ring

- `NSSetFocusRingStyle` (0x26c02b, 0x26c0f8) gives CoreGraphics alpha 0.8, radius 2 and a third value of 0.5; the names of the first and third are [INFERRED] from how `CGStyleCreateFocusRingWithColor` (CoreGraphics 0x97b3f) limits them to 0..1.
- The color is CoreUI's, by Appearance (`_CopyDefaultFocusRingCGColorRef` 0xc31de), unless the program set its own.
- [UNKNOWN] How CoreGraphics turns those into pixels. The measured ring of a search field is `focus_ring` in [programs.md](../themes/programs.md).

### Buttons, pop-up buttons and check boxes

| | Regular | Small | Mini |
|---|---|---|---|
| Push button (bezel 1), height of the cell | 32 | 28 | 16 |
| Pop-up button (bezel 1), height of the cell | 26 | 22 | 15 |
| Pop-up button without a bezel (bezel 1) | 26 | 22 | 15 |
| Check box picture, width x height | 18 x 18 | 14 x 16 | 10 x 11 |
| Radio button picture | 18 x 18 | 14 x 15 | 11 x 11 |
| Round help button | 25 | 22 | 19 |

- Pop-up button (bezel 1) is as wide as its widest item's cell + 22, or + 19 when the cell is lower than 17 (`_extraWidthForCellHeight:` 0x2619df, less 1). The bezel is 3 in from the sides; the text 6 in from the bezel and 6 from the arrows, which take 6 x 14 (5 x 11 in the smaller sizes).
- These are cell sizes, with the shadow's room in them; the drawn bezel is smaller. Heights: `cellSizeForBounds:` 0x5c420, `_preferredPopupHeight` 0xd3fe0; pictures 0x26973e.
- Bezel styles 12 and 13 (textured round) are 19, or 17 when small.

## Behavior

- Modifier glyphs are U+2303, U+2325, U+21E7 and U+2318, never ASCII `^`. Command is Ctrl in Darwinism's programs. [Menu shortcuts](../mavericks-porting.md#menu-shortcuts)
- A text view that cannot be edited still allows Show Fonts, Show Colors and Show Spelling and Grammar, but not Show Substitutions. [Text views](../mavericks-porting.md#text-views-context-menu)

## Not known yet

- How CoreGraphics draws the focus ring from its radius and alpha (above).
- The drawn edges of each bezel inside its cell. Measure the CoreUI picture, or look in the program specs with `dev/re-tool find`.
