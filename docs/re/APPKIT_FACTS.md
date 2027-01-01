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
| Window buttons: x of the pictures | 6, 26, 46 | 4.5, 22.5, 40.5 |
| Window buttons: size of the pictures | 16 | 14 |
| Window buttons: top of the pictures | 3 | 1 |
| Full screen button (16 x 16) | 3 from the right, 3 from the top | none |

- Title: from `#2e2e2e` at the top of the letters to `#4d4d4d` at their bottom, white at 0.55 behind it, 1 lower. Inactive: the same at opacity 0.58, white at 0.30.
- Title bar: `#ebebeb`, `#d2d2d2` in the middle, `#c3c3c3` at three quarters, `#b4b4b4` at the bottom; inactive `#fafafa` to `#e1e1e1`. A fine grain lies on it; averaged in: 234, 207, 191, 176 and 250 to 223.
- Lowest row black at 0.4 (inactive 0.25), the one above it white at 0.1 (0.2); one device pixel of white at 0.4 at the top.
- With a unified tool bar the gradient runs through both, with no line between them. About This Mac has 43 rows in all, System Preferences 55, the line at the bottom included.
- A window stays active as a whole while it is dragged, a menu is open or a picture of the screen is taken.

## Colors

[General pane, "Highlight color"](RE_SPEC_GeneralPane.md)

| Highlight color | Selected text | Selected rows |
|---|---|---|
| Blue (default) | `#b5d5ff` | `#3875d7` |
| Graphite | `#c7d0db` | `#738499` |

- The other six, and the formula for a custom color, are in the spec.
- Selected rows of an ordinary list are flat. In a window that is not key, rows and selected text are `#d4d4d4`.
- **Two settings, often mixed up.** *Highlight color* changes selected text and rows. *Appearance* (Blue or Graphite) changes controls, source lists' selection, menus' selection, focus rings, row stripes and window buttons.
- CoreUI's colour 207 is `#d6d6d6`, 208 is black at 2 %.
- Behind desktops, full screen spaces and the login window lies `kCUIWidgetUnderDesktopView`: a glow from `#51525b` to `#2d2d32`.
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
| Menu title flashes for a shortcut | 0.1 s, one timer that runs once. [Menu bar](RE_SPEC_Dock_MenuBar.md) |
| Submenu opens after | 133 ms (8 ticks of 1/60 s) of rest; stays open up to 1 s (60 ticks) while the pointer moves towards it |
| AppKit window changes size (`setFrame:display:animate:`) | `min(0.35, 181 ln(d / 100 + 1) / 750)` s, d the largest change of x, y, width or height; curve `sin²(t π / 2)`. See "Animation of windows" |
| Sheet | the same formula with d = the sheet's height. See below |
| Preference window changes size | `max(250, trunc(80 ln(change / 4 + 1)))` ms, sine ease in and out; times 0.777 in System Preferences. [System Preferences §7.2](RE_SPEC_SystemPreferences.md) |
| Dock hides after | 0.15 s, for `60 floor(ln(travel / 2 + 1) + 1)` ms. [Dock](RE_SPEC_Dock_MenuBar.md) |

### Animation of windows and sheets

[VERIFIED, AppKit assembly]

- `animationResizeTime:` 0x37b561. The 750 is `_windowAnimationVelocity` (0x37b692): with the default `NSWindowResizeTime` above 0 it is 150 / that value instead. AppKit registers no value for it.
- Curve `sin²(t π / 2)`: `_NSHooke1Transform` 0x37bcc0. The timer runs every 0.017 s (`_doAnimation` 0x37a94a).
- Sheet: `_startSheet` 0x37b0d5. Times 1.5 where the window has the metal sheet effect; where the sheet is wider than its window, plus the time for half the difference. Examples: 100 pt high 167 ms, 200 pt 265 ms, 327 pt and more 350 ms.
- Which sheets bend: `_hasMetalSheetEffect` 0x1b2b40 is true for a textured window (style 0x100, Terminal) and for one with a unified tool bar that is shown (0x1000: Mail, Preview, Calendar; not while the tool bar is customized). TextEdit's and most panels' windows have neither: there a sheet slides flat, unless it is wider than its window.
- How one bends (`_MetalSheetProgress` 0x104b94 in CoreGraphics; a recording of Get Info agrees). W and H are the sheet's size, p the eased progress, f the share of the time that is the fall (2/3 with the metal effect):
  - fallen u = (clamp(p, 0.03, f) - 0.03) / (f - 0.03); the length out of the slit is H u; depth D = 75 (1 - u²).
  - Along the sheet, s from the slit: the first D π/2 are a quarter of a circle of radius D, y = D (1 - cos(s/D)), towards the eye z = D sin(s/D). After it, t = s - D π/2, it hangs: y = D + t, z = D cos(t/H π/2).
  - The eye is 500 away: y and the distance from the middle are multiplied by 500 / (500 - z).
  - A sheet wider than its window comes out of a slit of the window's width; each side lacks m (1 - sin(s/H π/2)) (1 - w), m half the difference, w growing from 0 to 1 after the fall.
  - The rolled part is lit by white of alpha 0.75 (1 - cos(2π share))/2, times 1 - u/2; the hanging part darkened by black, 0.35 in the same wave over H, times 1 - u.
  - Port: `SheetMotion.cpp` (programs) and `shaders/sheet.vert` (Force Quit). Not ported: the thin dark slit under the title bar (`createSlitWindow`) and the sheet's own shadow while it moves.
- Control slows sheets down only if the default `NSSheetFactor` is set.
- A sheet slides back up the same way when it closes (`_closeSheet:andMoveParent:` 0x37e22e).

### Sheets

[VERIFIED, AppKit and CoreGraphics assembly, unless marked]

- Place: centred, under the title bar and the toolbar (`startRectForSheet:` 0x379f65). Square corners all round (`_topCornerSize` 0x15c409, `bottomCornerRounded` 0x167233). No rim is seen in the `Print` reference.
- Body: the theme's translucent sheet brush (`contentFill` 0x263d9b), with what is behind it blurred by radius 4 (`CGSCreateMetalSheetWindowAnimationWithParentAndShift` 0x1046d7). Fitted to `Print`: `#ececec` at alpha 0.90 [INFERRED].
- Shadow: type 4 (0x18eecf), 4 pt down (0x18f0f8), density 0.6 (`_setShadowParameters` 0x18ec41). `Print` fits a Gaussian of about 2 pt [INFERRED].
- The bar casts a shadow on the sheet: 10 rows of 1 pt, table `_shadowBits` in CoreGraphics 0x834860, drawn by `_createTopShadowWindow` 0x1073c4. Alphas from the top: .265 .24 .21 .175 .125 .09 .06 .035 .02 .005. `Print` measures about 0.88 of them.
- The window under a sheet keeps its active title bar; only its close button is greyed (`_attachSheetWindow:` calls `_updateButtonState`; `Print` shows it).

### Alerts

[VERIFIED, NSAlertPanel.nib, `buildAlertStyle:title:formattedMsg:first:second:third:oldStyle:` 0x373558 and its numbers at 0x376025, and the `Finder-Empty-Trash` reference] Points, from the top left of the content.

- At least 420 x 131. Long texts wrap and make it higher; only buttons make it wider.
- Icon 64 x 64 at (24, 16). Texts from x = 104 (words 2 further in) to 26 from the right, top 16, 8 between question and note. At least 6 between the texts or the icon and the buttons.
- Question 13 bold, 17 a line; note 11, 14 a line. The spare point of a line is above its letters.
- Buttons: frames 34 high, 14 from the right, 11 from the bottom, 2 apart. Width (`sizeButtonForThemeLayout` 0x377135): fitted width + 9, rounded up to a multiple of 6; 79 or more gets 12 added, less becomes 91. The fitted width is the title + 30 [INFERRED: 28 to 33 fit the reference].

### Tab views

[VERIFIED, the `System-Preferences-Displays` reference at 2x] The box begins 7 in from the sides of the view's frame and 16 under its top, and ends 10 above its bottom. The strip's capsule is 20 high, centred on the box's top edge; its segments touch and are 25 wider than their titles.

## Controls

[VERIFIED, AppKit assembly] Points. Sizes are regular / small / mini.

- The track of a scroller that is always shown, its 15 columns from the left, as greys: 228, 242, 244, 245, 248, 249, 250, 252, 252, 253, 253, 252, 250, 248, 239 (measured at 1x). Windows have no grip for resizing.

### Small controls and keyboard focus
`[VERIFIED]` in recordings of 10.9.5 at 1x, beside the nibs they come from.
- Small check box 12, regular 14; small radio button 13 drawn in 14, regular 16 in 17; a radio button's title starts 3 (small) or 5 after it.
- Out of use, a control is drawn half see-through, without the rim under it.
- With "Text boxes and lists only", which is the default, buttons, check boxes, radio buttons and pop-up buttons never get the focus ring.
- A Preferences tool bar is 78 high, 56 of it under the title; an item's title stands 18 above the lower edge; the chosen item's well is darkest in the middle and at its sides.

### Small progress wheel
`[VERIFIED]` CoreUI `DrawIndeterminateProgressIndicator` 0x49c4e, `GetAnimationAngle` 0x44a44: one drawing (`SArtFile.bin` 176, 32 x 32, twelve spokes), turned by 30 degrees a step, 24 steps a second, so two turns a second; the recording of the login window shows the same speed. Drawn at 16 in small places. In a look: `images/spinner.png`.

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

How a legacy one looks, measured in 1x captures of 10.9.5, from the contents to the edge: track of 15 in the greys 228, 242, 244, 245, 248, 249, 250, 252, 252, 253, 253, 252, 250, 248, 239; knob from 4 to 11, grey 191 to 195. Port: Finder's `styleSheet()` in `Theme.cpp`.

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
- The default button of the key window pulses: its blue picture fades into the brighter "pulsed" one and back, (1 − cos(2πt / 1 s)) / 2 (`heartBeat:` 0x37c5e6, period 0xd1e630; CoreUI 0x1a952). Not while pressed or disabled.
- Every push button is blue while pressed, not only the default one [VERIFIED — CoreUI picture and a recording of 10.9.5; the small size INFERRED].
- A table without stripes: rows of 17 with 2 between them, the selection's last row free, text 3 in. Edge 1 px, `#8e8e8e` above and `#bebebe` elsewhere.

## Behavior

- Modifier glyphs are U+2303, U+2325, U+21E7 and U+2318, never ASCII `^`. Command is Ctrl in Darwinism's programs. [Menu shortcuts](../mavericks-porting.md#menu-shortcuts)
- A text view that cannot be edited still allows Show Fonts, Show Colors and Show Spelling and Grammar, but not Show Substitutions. [Text views](../mavericks-porting.md#text-views-context-menu)

### The title's menu
`[VERIFIED]` AppKit, `NSThemeDocumentButton` and `NSPathCell`:
- Who has it: a window with a represented file. In 10.9.5 Finder, Terminal, TextEdit, Preview, QuickTime Player and Font Book's preview window; Mail's single message window has one of its own. iTunes, Calendar, Notes, Stickies, Calculator, Activity Monitor, App Store and System Preferences have none.
- It opens on a press with Command or Control alone (0x73e8e8) or with the right button (0x746ac7), over the title, 21 to its left and 1 up (0x7ded2a), with the first entry chosen and in the title's font (0x7ded40).
- Entries (0x806637): the file, its folders, the disk, the computer's name. For a path in `/Volumes` the disk is followed by the computer, without `Volumes` and `/`; on a network disk the computer is left out.
- Choosing one shows the entry above it in the menu selected in the Finder (0x7deea3). The first one does nothing.
- Mail (0x100220648): the message's subject, then its mailbox and each one that is in. Choosing a mailbox opens it. Not for conversations.
- Terminal lists a remote folder (ssh) too, all greyed (0x1000480c5); ours lists local ones only.

Here: `TitleBar::pathMenu()` in `aqua/src/AquaWindow.cpp`, `pathParts()` in `aqua/src/PathParts.cpp`, also used by the Finder. Disks mounted in `/mnt`, `/media` and `/run/media` stand for `/Volumes`. Open: the computer is listed for network disks too; Font Book's preview window does not exist here.

## Not known yet

- How CoreGraphics draws the focus ring from its radius and alpha (above).
- The drawn edges of each bezel inside its cell. Measure the CoreUI picture, or look in the program specs with `dev/re-tool find`.

### Windows opening
`[VERIFIED]` `-[NSWindow _effectiveAnimationBehaviorIfModal:]` 0x269f23: a window that asks for nothing else gets
- the document animation (it pops) only when its controller has an `NSDocument`;
- the utility animation (it fades) as a utility panel (style bit 0x10);
- the alert's when it is modal;
- none otherwise. So System Preferences, Terminal, Finder and its View Options are there in one frame, which the recordings of 10.9.5 show too.

Port: theme `[animation.window_open] programs`, `fading_programs`; dialogs pop in every program. **Differs:** utility panels of other programs do not fade.
