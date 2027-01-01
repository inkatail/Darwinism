# RE spec: Dashboard (OS X 10.9.5)

Source: `Dock` (the Dashboard lives in it) from Essentials.pkg, the widgets in AdditionalEssentials.pkg (`/Library/Widgets`), reference `10-9-Mavericks-Dashboard.png` (1440 x 900 at 2x). Lengths are points, y grows downwards.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). What differs stays so, since it depends on services that are gone or on Linux:

- The services the widgets asked are gone or closed. Weather and Ski Report: Open-Meteo, so no trails or lifts (a dash) and snow by the model. Stocks: Yahoo's charts, without market value, P/E and yield. Unit Converter: the European Central Bank's rates. Dictionary: Free Dictionary API and Wiktionary, no Apple dictionary. Translation: MyMemory.
- Flight Tracker finds a flight by its number only; no timetables, no gates.
- Movies: Apple's list of films by country with trailers; no theatres and showtimes.
- Contacts reads vCard files.
- Web Clip is made in the widget (address, then place and size), not from Safari. Its page is drawn by `darwinism-web-clip`, a program of its own: Qt WebEngine cannot run within Quickshell (it ends it). Clicks reach the page, typing does not; there is no sound.

## Backdrop [VERIFIED]
`-[DBSpringboard newDesktopLayer]` 0x10020e28f, the same picture is given to the space by `DPDesktopPictureManager` 0x10000de8f.
- The space: `-[DPTiledPictureInfo gradientLayer]` @0x1000151c1, a radial `CAGradientLayer` from grey 0.284 to 0.147. `(0.251, 0.254, 0.284)` to `(0.132, 0.132, 0.147)` is not the picker's, as said here before, but the glow behind a full screen window and Mission Control. Both start at (0.5, 0.6) and end at (1.2, 1.5) in the screen's unit square (y upwards).
- These are "generic RGB" colours, gamma 1.8. On an sRGB screen they are `#5b5b5b` to `#323232` and `#51525b` to `#2d2d32`; the screenshot's 74 in the middle is the first of them under the grid.
- Over it `dbgrid.png` (Dock.app/Contents/Resources) repeated: a fine line grid.

## Widgets that are there at first [VERIFIED]
0x10000926a. With `x = int(width / 2 - 375)` and `y = int(height / 2 - 194.5 - 22)`: Calculator at (x, y + 65), Weather at (x + 235, y + 14), Calendar at (x + 210, y + 228), World Clock at (x + 579, y + 93). The screenshot has them exactly there.

## Adding, moving, closing [VERIFIED]
- A widget added from the picker is put at the centre of the screen (0x1000e100f). The last one touched is on top.
- Close box `closebox.png` / `closebox_pressed.png` (30 x 30) at the widget's top left corner, moved in by its `CloseBoxInsetX/Y`: Calculator 9, 5; Calendar 6, 3; Weather 13, 10; World Clock 14, 14; Stickies 11, 6. Shown on all widgets after the minus button, or on one while Option is held over it.
- `[VERIFIED]` A removed widget is sucked into its close box (`sub_1000EE5F1`): 500 ms, 5 s with Shift. With t from 0 to 1, f = ½ − ½cos(πt) and g = ½ − ½cos(πf), each point moves min(d, g·R) towards its place in a square of 2 in the close box's middle; d is its way there and R that of the farthest corner. The opacity is 1 − f. The close box does the same with an R of its own. Port: `SuckedIn` in `Dashboard.qml`, `shaders/suck-in.vert`, theme `remove_ms`; equal to the recording frame by frame.
- The minus button is dimmed while widgets can be removed (recording).
- The Dock comes out over the Dashboard when the pointer is at its edge of the screen (recording).
- Sizes: Calculator 172 x 248, Calendar 333 x 163, World Clock 172 x 172, Stickies 225 x 206.

## The ripple
- `[VERIFIED]` `-[DBRippleInfo run]` 0x1000dfc34: it takes 3 s, p = min(t / 3 s, 1). The widget swings about its centre at `1 + 0.2 exp(-6 p) sin(-25 p)`. The filter `CIShapedWaterRipple` gets `inputPhase` = 450 p, the widget's two corners and its corners' radius; its window reaches 175 beyond the widget. Off with the default `disable-ripple`, slower with Shift.
- `[UNKNOWN]` The filter's wave form (it is in Core Image, not in the Dock). `[INFERRED]` Here: rings outwards from the widget's edge that bend what is under them by up to 14, dying down behind the first and towards the 175 (`src/shell/shaders/ripple.frag`).

## Turning over

- A widget turns over in 0.7 s (`-[DBWidget runFlipAnimation]` @0x1000f14bb: window server transition 3, flip; option 1 to the back, 2 to the front, @0x1000f141d). The widget has 5 s to start it, else it starts by itself (`-[DBCWidget flipWindow:]`, DashboardClient.framework).

## Its space and windows
- `[VERIFIED]` The space is a `WVDashboardSpace` (`isDashboard` 0x100007fa9), created beside the user's spaces (`-[WVSpaces _initializeSpaces:]` 0x10000629f) and left out where a space's windows are looked at (`-[WVDisplaySpaces spaceModifedWhenNotFront:]` 0x100073d5a).
- `[INFERRED]` So a program that opens a window while the Dashboard shows gets it on the desktop shown before, and the screen goes there. Here: `program-rules/windowless_desktops = 1`.
- `[UNKNOWN]` Whether Escape leaves the Dashboard's space: Dock has no handling of its own for it that could be found. Here Escape does leave it, or ends removing widgets.

## The picker [VERIFIED]
The plus button does not open a tray: it opens a second Launchpad with widgets (`DBSpringboard`), over the Dashboard's own backdrop, blurred by 2. Plus stays a plus and is dimmed, and minus stays. The icons stand as in [Launchpad](RE_SPEC_Launchpad.md). "More Widgets..." is a pill at (100, 10) from the bottom left: Helvetica Neue Bold 14 white, 32 high, radius 16, 2.5 white border, black 50 % fill, text inset 16. It opened `MoreWidgetsURL`, http://www.apple.com/macosx/dashboard/ (0x1000e0568), a page that is gone; here `[desktops] more_widgets`, for Sea Lion the archived page of widgets.

## Buttons [VERIFIED from the screenshot]
Plus at (28, 27) from the bottom left, minus 45 to its right, both 35 across; the exit arrow (`exitarrow.png`) at (28, 28) from the bottom right, 34 across.

Drawn by code: a circle in (2, 2, 32, 32), black 50 %, its line 2.5 wide in white 80 %; the bars reach 10 to each side, 3 wide with round ends. Pressed: fill 80 %, lines grey.

## The widgets [VERIFIED: their own files]
- **Calendar**: 167, 333 or 485 wide for one, two or three cards, 163 high. A click on the day goes on to the next number of cards in 250 ms (cosine; Shift slows it down). Day card 148 x 147 at 9, month card 166 at 160, events 147 at 329 (131 of text), all 3 from the top. Lit colour `#ccff00`; days of other months `#333333`; six weeks. The month's name goes back to today.
- **Weather**: 284 wide; 71 high folded, 162 with six days, 182 with lows; a click folds it in 250 ms. City, state or ZIP code, degrees and "Include lows in 6-day forecast" on the back. The pictures' places are in `DashboardWeather.qml`.
- **Stickies**: text at (21, 13), 180 x 162, Marker Felt, the largest size from 18 down to 10 that fits. Back: ten colours, typeface, size.
- **World Clock**: day face from 6 to 17 o'clock, else the evening's, changing in 450 ms. The second hand's wobble is 0.3 of a second, then less, each 35 ms. A new city spins the hands after 800 ms, up to six minutes in each 15 ms.
- **Calculator**: takes the keyboard while it is in front; its display is lit then.

- **Tile Game**: 4 x 4. A click starts shuffling, a move each 100 ms, until the next click; Shift does it without animation. Solving it does nothing.
- **Unit Converter**: eleven categories, 8 places after the point (temperatures 5).
- **Translation**: 2 s after the last key; the fields grow from three to six lines in 250 ms.
- **Dictionary**: a bar of 381 x 49 that opens to 228 or more in 500 ms.
- **Stocks**: rows of 30, new prices each 120 s, pages turn in 250 ms (Shift: ten times as long), six symbols at first.
- **Ski Report**: asks hourly; snow on the sign by the base: 30, 15 and 3 inches.
- **ESPN**: the ticker goes 1 px in 35 ms.
- **Flight Tracker**: the map is Mercator, 1136 x 763, meridian 0 at 533.5 and equator at 522.25; it zooms to the flight in 3 s (Shift: five times as long); the arc's height is 0.4 of its width.
- **Movies**: 246 high, unfolded 418 in four steps of 400 ms (Shift: seven times as long); posters each 154, 1 px in 29 ms. The trailer lies under the lists; the widget is then its height + 214, changing in 300 ms, 418 for up to 204.
- **Contacts**: 88 high folded, 400 unfolded, at least 145, in 400 ms.
- **Web Clip** (`WebClip.plugin`): the frame is a window over the page (`-[Theme drawsInAttachedWindow]`; Torn Edge masks the page instead). The page's distance from the left, top, right and bottom: Glass 11, 6, 12, 16; Black Edge 18, 12, 18, 22; Vintage Corners 30 all round; Deckled Edge 27, 18, 27, 36; Pegboard 20, 14, 25, 26; Torn Edge 0. The pictures' places are from each `drawThemeInRect:`; `[INFERRED]` the lower row of Deckled Edge and the width of Pegboard's shine.
