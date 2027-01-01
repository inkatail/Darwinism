# Launchpad: 10.9.5 against the port

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)), audited on 2027-01-01. Layout, search, keys and selection follow the code and agree with a 2x picture (1440 x 900) and a recording at 1x (1280 x 800).

- The fade on opening and closing follows the code; no recording shows it without lost frames.
- An open folder agrees with a 1x picture (1280 x 800). Its opening was not compared in motion, and a folder's icon does not blink when a program is dropped on it.
- In the choice of widgets a term may stand anywhere in the name, not only at a word's beginning.
- Graphite does not change anything here `[INFERRED]`: no part is tinted.

## 1. Artifacts

| Artifact | Version | SHA-256 | Where |
|---|---|---|---|
| `Dock.app/Contents/MacOS/Dock` | 1.8 (1314.12) | `067591df7b38ead3b0ae84f079350465024418007c1d6c6be3627ec673989c5d` | Essentials.pkg; `re-workspace/system/System/Library/CoreServices/` |

`Launchpad.app` only asks the Dock to show it `[INFERRED]`, as its program holds nothing of the grid: that is the Dock's class `Springboard` with the layers `ECSBLayer` and `ECSBItemLayer`. The Dashboard's choice of widgets is the same grid (`DBSpringboard`).

## 2. What it does

### Places [VERIFIED]

`-[Springboard layout]` 0x10001f138, `-[ECSBLayer layout]` 0x1000417e4, `+[ECSBItemLayer calculateIconFrame...]` 0x100042a90, `-[ECSBItemLayer layout]` 0x1000493fd. W and H are the screen's, 7 columns and 5 rows:

- c = W / (2 · columns + 1); x = H − dock − 30; spare = x − (c + 40) · rows.
- The page is W − c wide (c / 2 free at each side) and x − 30 − top − bottom high, with top = max(0.15 · spare, 35) and bottom = 0.25 · spare.
- Icon = the cell's shorter side − (26 + 24), down to a multiple of 8, from 20 to 128.
- The name has a box of 26 with its baseline 14 below the icon, and below it min(ceil(cell height / 8), 20). 12 bold.
- The icons' shadow is a picture, 2.609 times the icon.

### The selected icon [VERIFIED]
0x100047b4e. Black at 46 %, radius 9, a white border of 2. It reaches 15 to the sides, or 7 beside a name that is wider than the icon, 15 above the icon and 5 below the name.

### Search [VERIFIED]

- `filterUsingItems:` 0x1001ebb0f: typing narrows the icons on one page, and the first is selected. A term has to begin a word of the name (`_wordFromTitle:matchesTerm:` 0x10018d647).
- Nothing found: "No Results" in the middle of the page (0x1000417e4), Helvetica Neue Bold 40, white, with a shadow of blur 5, 2 down.
- A row that is not full stands in the middle (0x100046aef).
- Return opens the selected one (0x1001e9aa3), the arrows move the selection (0x1001e5d15).
- The field: loupe of 16 at x = 7; a button of 16 that empties it, 6 from the right, at 60 %; text 16, white at 60 %.

### Opening and closing [VERIFIED]
0x100065af7, 0x10006930f, 0x100064340. 0.25 s, or 5 s with Shift (defaults `springboard-show-duration`, `springboard-hide-duration`). Opening is an ease-in from a scale of 1.05 and nothing; closing goes back there as an ease-out.

### An open folder [VERIFIED]
0x1001e649e, 0x1001d9073, 0x1001d9d6c.

- A band of black at 25 % between `ecsb_border_top` and `ecsb_border_bottom`, with `ecsb_arrow_top` under the folder. It begins 20 above the foot of the folder's cell and lies over the rows below; they do not part.
- The title is 30 high. The folder's own name and the page's dots are hidden, the search field stays.
- All other icons go to an opacity of 0.2, in grey and 0.2 darker (`setFaded:` 0x1001dde95). All of it in 0.25 s.

### Icons [VERIFIED]
- Held down: `setDarkened:` 0x1001dbc3a, about 0.48 of its brightness.
- The badge is the Dock's (0x100051f4e).
- The dragged one itself is 1.1 times as large, icon and name at an opacity of 0.9, its shadow at 0.7 (`setMagnified:` 0x1001de25c), and leaves its place empty. Over another it is of its usual size and without its name (`setDarkenedForDrop:` 0x1001ddddd).
- Under what it is held over: `ecsb_highlight`, 0.744186 of the icon's width beyond it on each side, then 1.1 times as large; after 0.65 s it goes to an opacity of 0.4 and back twice, 0.11 s each way, or 0.55 s with Shift (`setHighlighted:` 0x1001dd76f). A folder's own picture is hidden meanwhile (0x1001dc3c5), as is the name.
- After 1 s, or 5 s with Shift, the folder opens with the program still held (0x1001cda37); a program first becomes a folder (`convertItemToGroupAtIndex:`).

### The choice of widgets
See [Dashboard](RE_SPEC_Dashboard.md).

## 3. Gaps

| Original | Evidence | Port | Change needed | Done |
|---|---|---|---|---|
| Places depend on the screen and the Dock | 0x10001f138 | `src/shell/AppGridPlaces.js`, theme `[app_grid.filling]` | none | yes |
| Selection, arrows, Return | 0x100047b4e, 0x1001e5d15 | `src/shell/AppGrid.qml`, `AppGridSelection.qml` | none | yes |
| Search field with a button to empty it | recording, 0x1001ebb0f | `src/shell/AppGrid.qml` | none | yes |
| "No Results" | 0x1000417e4 | `src/shell/AppGridNothingFound.qml` | none | yes |
| Dragged program, highlight, folder opening under it | 0x1001de25c, 0x1001dd76f, 0x1001cda37 | `src/shell/AppGrid.qml`, `AppGridDropHighlight.qml`, theme `[app_grid.dragged]`, `[app_grid.drop_highlight]` | none; that leaving the open folder shuts it is [INFERRED] | yes |
| Opening a folder | 0x1001d9073 | `[app_grid.folder_drawer]` | none | yes |
| Fade of the grid | 0x100065af7 | `[animation.app_grid]` | compare with a recording without lost frames | yes |
| Pressed icon, badge | 0x1001dbc3a, 0x100051f4e | `src/shell/AppGrid.qml`, `[app_grid] pressed_shade` | none | yes |

## 4. Tests

`tests/tst_overlay_places.qml` holds the formulas with their values for 1280 x 800.
