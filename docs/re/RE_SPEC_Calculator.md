# RE SPEC — Calculator.app (OS X 10.9.5 Mavericks)

Clean-room reverse-engineering spec for porting `Calculator.app` 1:1 to
Darwinism. Method and evidence tags follow AGENTS.md §4:
**[VERIFIED]** directly observed in a shipped artifact (binary metadata,
keyed-nib decode, plist/XML parse, disassembly, reference screenshot);
**[INFERRED]** deduced from surrounding evidence, uncertainty noted;
**[UNKNOWN]** not yet recovered statically.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). All modes, sheets, tape and menus are built; the Scientific mode was compared with the reference.

- Grey: speech (no voice) and currency update (the service is gone).
- The conversion sheet is a window of its own, since the compositor has no sheets.
- No reference for the other modes, Graphite, 1x, pressed and disabled keys.
- Undecided: whether `data/conversions.json`, made from the original's files, may stay in git.

Details: "Port status" and "Open items" at the end. Where an early section and "Second pass" differ, the second pass counts.

## Artifact identity

- **[VERIFIED]** Source: `Essentials.pkg` (xar, Payload = bzip2 odc-cpio)
  inside `InstallESD.dmg` of the local read-only reference installer
  `Install OS X Mavericks.app`. Extraction workspace (outside Git):
  `/mnt/ziom2/re-workspace/mavericks/Calculator.app/` and
  `/mnt/ziom2/re-workspace/mavericks/Calculate.framework/`; working notes in
  `/mnt/ziom2/re-workspace/mavericks/calc-rea/`.
- **[VERIFIED]** `Contents/Info.plist`: `CFBundleIdentifier = com.apple.calculator`,
  `CFBundleVersion = 123`, `CFBundleShortVersionString = 10.8`,
  `NSMainNibFile = Calculator`, `NSPrincipalClass = NSApplication`,
  `LSMinimumSystemVersion = 10.8.0`, built with Xcode 5.0.2 / SDK 13A561.
  App version string is "10.8" — the Calculator bundle was not revved for
  10.9; the binary in the 10.9.5 installer is the authoritative artifact.

### Reference hashes (SHA-256)

| Artifact | SHA-256 |
|---|---|
| `Contents/MacOS/Calculator` | `c2ff9f04f3188f802bd2b03bfc809b4a7175f0d240d8f13bf3cc262c0ea18445` |
| `PlugIns/BasicAndSci.calcview/.../MacOS/BasicAndSci` | `083bbb3b256bd68d849aca915d23c978c7bc9500decc49dcf27bd211f59cdcaa` |
| `PlugIns/Hexadecimal.calcview/.../MacOS/Hexadecimal` | `643adf94ad4819e8990858ea883ef30354d0352419cd1d6b1a57dbe1190e0e90` |
| `PrivateFrameworks/Calculate.framework/Versions/A/Calculate` | `f4db23d3097a5377a71c05344c7ceee4a94f624e87374799d8a5ccb0d0dd6552` |
| `Resources/English.lproj/Calculator.nib` | `cba82352b95a5c68400824bf90c0150ce6506e2fca8fe6a42653de275c43dbbf` |
| `BasicAndSci .../English.lproj/BasicAdvanced.nib` | `359acf7444f51f964615846a1b701738664b124f02e435da93af89b5e3c1bc03` |
| `Hexadecimal .../English.lproj/Hexadecimal.nib` | `1e418a96514a3bc6952bf88143cfb60b56e9328c65ca18a4b058e6502c31d51d` |
| `Resources/English.lproj/ConversionSheet.nib` | `df74589dce0408533a347029b4a68a5526a02638c178362f9f7d6c06b026f1a8` |

**Artifact hygiene:** all original binaries, nibs, TIFFs, fonts and packages
remain outside Git. Only clean-room reimplementation code goes into
`src/apps/darwin-apps/`; extracted artwork must go through
`src/apps/theme-installer/` (see §Theme assets below).

## Architecture

- **[VERIFIED]** Three Mach-O x86_64 binaries + one private framework:
  - `Calculator` (main app, PIE executable): window/menu controller, LCD
    controller, paper tape, speech, conversion UI.
  - `BasicAndSci.calcview` (plug-in bundle, CFBundleIdentifier
    `com.apple.calculator.BasicAndSci`): Basic + Scientific modes
    (`BasicAdvancedController`, `CalculatorEngine`, `AlgebraicEngine`,
    `RPNEngine`, `Token`, `Stack`, `Function`, `EngineNumber`).
  - `Hexadecimal.calcview` (`com.apple.calculator.Hexadecimal`): Programmer
    mode (`HexadecimalController`, `HexadecimalEngine`).
  - `Calculate.framework` (fat x86_64+i386 dylib): C API
    `_CalculatePerformExpression`, `_CalculateExpression`,
    `_CalculateExpressionError` — NSDecimalNumber-based expression
    evaluator used when typing full expressions into the LCD.
- **[VERIFIED]** Main binary links
  `/System/Library/PrivateFrameworks/Calculate.framework` plus
  `SpeechDictionary.framework` / `SpeechObjects.framework` (speech feature).
- **[VERIFIED]** Mode plug-ins are loaded at runtime by
  `-[CalculatorController pathsToPlugins]` / `loadView:`; each controller
  conforms to an informal `CalculatorView` protocol (`viewNames`,
  `normalSize:`, `minimumSize:`, `maximumSize:`, `addView:toWindow:atPoint:`,
  `supportsRPN`, `supportsConversions`, `supportsSpeech`,
  `supportsIEEEMode`, `setPrecision:`, ...). Only **two** `.calcview`
  plug-ins exist in 10.9.5: `BasicAndSci` (view names "Basic" and
  "Scientific") and `Hexadecimal` (view name "Programmer" —
  `Localizable.strings` key `'Programmers' = 'Programmer'`).
- **[VERIFIED]** Reference screenshot
  `/mnt/ziom2/re-workspace/mavericks-screenshots/10-9-Mavericks-Calculator.png`
  shows Scientific mode: brushed-metal window titled "Calculator", greenish
  LCD panel with "Deg" mode indicator bottom-left and right-aligned value,
  8-column key grid (4 scientific + 4 basic columns).

## Menu bar (decoded from `Calculator.nib`, English)

**[VERIFIED]** Main menu `Calculator`: About Calculator (tag 1,
`showAbout:`), Hide Calculator ⌘H, Hide Others ⌥⌘H, Show All, Quit ⌘Q.
**File**: Close ⌘W, Save Tape As… ⇧⌘S, Page Setup… ⇧⌘P, Print Tape… ⌘P.
**Edit**: Undo ⌘Z (tag 21), Redo ⇧⌘Z (22), Cut ⌘X (23), Copy ⌘C (24),
Paste ⌘V (25), Clear (26), Select All ⌘A (27).
**View**: (separator), Show Thousands Separators, (separator), RPN Mode ⌘R,
(separator), Decimal Places ▸ (submenu items tagged 1..16 for 0..15 places).
Mode items (Basic/Scientific/Programmer) are inserted dynamically into the
View menu at runtime (`_ViewsMenu` outlet, `menuViewSelectionDidChange:`).
**Convert**: Recent Conversions ▸ (tag 2000; contains "Clear Menu"),
then a separator; conversion category items are populated at runtime
(`populateConvertMenu`, `mConvertMenu`).
**Speech**: Speak Button Pressed (tag 55), Speak Result (tag 55).
**Window**: Minimize ⌘M, Zoom, Show Paper Tape ⌘T, Bring All to Front.
**Help**: Calculator Help ⌘?.
**Debug** (hidden menu, present in nib): Log State.
Context menu on LCD (Menu#397): Large Type (tag 10), RPN.

## Main window / LCD geometry (from `Calculator.nib`, 1x points)

**[VERIFIED]** Window template `WindowTemplate#205`, title "Calculator",
style mask 263 = titled 1 + closable 2 + miniaturizable 4 + textured 256
(`CustomWindow`). It is **not** resizable, so the zoom button is greyed and
there is no full-screen button. Paper Tape window `WindowTemplate#479` (228x270
content: Clear button {{161,3},{58,28}}, scroll text view {{10,35},{208,225}}).
Large Type window `WindowTemplate#433` (style 15, borderless) with
`CustomView#441` {242,176}.

**[VERIFIED]** LCD display box (`mDisplayBox`, View#248) frame
{{9,129},{205,132}} inside content template View#210 {273,261}; inside it
`Box#265` {205,132} containing `LCDBackgroundView#269` {{3,3},{198,126}}
(the LCD artwork surface) and these text fields (all Lucida Grande UI):
- `_RightLCD` TextField#271 {{10,33},{165,18}}, font 14, right-aligned value.
- `_LeftLCD` TextField#307 {{10,9},{35,18}}, font 14 (RPN left display).
- `_CalcModeTextField` TextField#274 {{9,8},{37,15}}, font 11 ("Deg"/"Rad").
- `_MemoryTextField` TextField#295 {{31,8},{30,15}}, font 11 ("M").
- `_OperandTextField` TextField#285 {{109,8},{30,15}}, font 11.
- `_RPNModeIndicator` TextField#297 {{62,8},{28,15}}, font 11 ("RPN").
- `_ParenIndicator` TextField#300 {{82,8},{28,15}}, font 11 ("( )").
- TextField#287 {{144,8},{43,15}}, font 11, hidden (wide-RPN indicator).
- RPN stack: `RPNTableView#320` inside hidden ScrollView#316
  {{20,20},{185,82}}; RPN roll buttons `View#212` {{214,133},{52,128}}
  (sci: R↑/R↓/x↔y/drop, 49x30 buttons) and hidden `View#250`
  {{-1,-35},{205,30}} (basic RPN row below the basic box).

**[VERIFIED]** LCD artwork = nine `@2x` LZW TIFF fragments in
`Contents/Resources/` (names carry `@2x` in their TIFF description):
corners `lcd-topleft/topright/bottomleft/bottomright.tiff` 20x30 (@2x) =
10x15 pt; edge tiles `lcd-topmid/bottommid.tiff` 12x30 = 6x15 pt,
`lcd-leftmid/rightmid.tiff` 20x20 = 10x10 pt; center `lcd-mid.tiff` 2x2 =
1x1 pt. **[INFERRED]** `-[LCDBackgroundView drawRect:]` tiles them
nine-patch style across the 198x126 pt LCD surface (corners fixed, edges
and center repeated) — exact tiling math still to be confirmed by
disassembly. The greenish LCD gradient color comes from these TIFFs.

## Basic & Scientific mode layout (from `BasicAdvanced.nib`, 1x points)

**[VERIFIED]** Panel content View#91 {449,235} with two boxes:
- `_AdvancedFunctionsBox` Box#90 {{3,35},{205,197}} — scientific keys,
  4 columns x 6 rows, buttons 49x32 at x = 3/53/103/153, y = 1/33/65/97/129/161:
  row y=161: ⇧ (second function), ( , ) , % ; y=129: 1/x, x², x³, yˣ ;
  y=97: x!, √, Rad/Deg mode, log₂ ; y=65: sin, cos, tan, log₁₀ ;
  y=33: sinh, cosh, tanh, ln ; y=1: π, e, Rand, EE.
- `_BasicFunctionsBox` Box#191 {{235,35},{204,197}} — basic keys,
  4 columns, buttons 49x32 (0 key is 99x32 double-wide, `enter` is 49x64
  double-height spanning two rows):
  y=161: MC, M+, M−, MR ; y=129: C, ±, ÷, × ; y=97: 7, 8, 9, − ;
  y=65: 4, 5, 6, + ; y=33: 1, 2, 3 ; y=1: 0 (wide), ., enter (tall).
- All button titles use `.LucidaGrandeUI 13`; alternate (speech) titles
  exist for every key (e.g. "one over x", "x squared", "Negate", "Divided
  By"). `CalculatorKeys.ttf` holds only the three root signs; superscripts
  and subscripts are attributed Lucida Grande text (see "Key caps").
- Actions: digits → `digit:`, `.` → `decimal:`, operators →
  `handleOperatorPress:`, memory keys → `handleMemoryOperatorPress:`,
  mode key → `handleModePress:`, ⇧ → `handleSecondFunctionPress:`,
  EE → `handleEEPress:`. Full nextKeyView chain is archived in the nib.
- **[VERIFIED]** Basic mode = same panel with `_AdvancedFunctionsBox`
  hidden and the window resized (see `normalSize:` below); Scientific
  shows both boxes side by side (matches reference screenshot).
- **[VERIFIED]** Second-function (⇧) mode swaps titles to inverse
  functions: `Localizable.strings` keys `SIN-1/COS-1/TAN-1/SINH-1/COSH-1/
  TANH-1`, `TWOTOX` (2ˣ), `TENTOX` (10ˣ), `ETOX` (eˣ), `CUBED` (x³),
  plus `XROOTY_TOOLTIP` (nth root) — the ⇧ key toggles
  `_inSecondFunctionMode` (defaults key `inSecondFunctionMode`).

## Programmer mode layout (from `Hexadecimal.nib`, 1x points)

**[VERIFIED]** Panel View#576 {374,314}; `o_ViewBox` Box#634
{{13,25},{346,274}} containing:
- `o_ButtonBox` Box#420 {{-1,-2},{346,197}} with keys (53x29 / 41x29 /
  47x29 buttons, Lucida Grande UI 10–13): left cluster AND/OR/XOR/NOR,
  <</>>, X<<Y/X>>Y, RoL/RoR, Byte Flip (108x29), Word Flip (108x29),
  1's / 2's complement; hex digit keys 0–9, A–F (41x29); FF, 00 (10pt
  font); operators ÷ × − + (47x29); AC, C; `enter` (95x29, font 12).
- `o_BinaryBox` Box#174 {{-1,195},{346,56}} (hidden until "Show Binary"):
  64 bit toggle buttons 10x13 in two rows of 32 (bit 63..0), with blue
  9pt bit-index labels (fields tagged 63/47/32/31/15/0) and a
  `binaryButtonPress:` action per bit.
- `o_BinaryDisclosure` Button#153 {{128,253},{103,20}} "Show Binary"
  (`hideShowBinary:`), `o_AltDisplayModeControl` SegmentedControl#150
  {{2,253},{99,19}} with exactly two 48 pt segments: **ASCII** (tag 4) and
  **Unicode** (tag 5, selected in the nib), and `o_InputModeControl`
  SegmentedControl#463 {{256,253},{87,19}} with exactly three segments:
  **8** (tag 8), **10** (tag 10, selected in the nib), and **16** (tag 16).
  There is no binary-input segment and no Dec/Hex/Oct/IEEE popup.
- Actions: digits, including **FF** and **00**, → `digit:`; operators →
  `handleOperatorPress:`; bit ops → `handleBitManipulation:`; enter →
  `enter:` (the title/action changes to `=` / `equals:` outside RPN);
  AC → `allClear:`; C → `clear:`.

## Conversion sheet and conversion controller

### Nib geometry and actions

**[VERIFIED]** Sheet panel View#10 is 326x192 pt (window style 3 = sheet).
Top-down Qt coordinates below are `192 - CocoaY - height`:

| Control | Top-down frame (pt) |
|---|---|
| Category popup | `(86,18,223,26)` |
| From popup | `(86,57,223,26)` |
| To popup | `(86,83,223,26)` |
| Convert / From / To labels | `(26,21,58,17)` / `(38,60,41,17)` / `(54,86,25,17)` |
| Update / Cancel / Convert | `(14,143,90,32)` / `(132,143,90,32)` / `(222,143,90,32)` |
| Last Updated | `(94,112,185,14)`, font 11 |
| Legal text | `(98,177,155,11)`, font 9, `Actual conversion rates may vary.` |
| Yahoo attribution | `(76,174,22,16)`, NormalImage `Yahoologo` (44x34 @2x TIFF) |

Actions archived in the nib: `conversionTypePopupDidChange:`,
`conversionFromPopupDidChange:`, `conversionToPopupDidChange:`,
`okayConvertSheet:`, `cancelConvertSheet:`, `updateCurrencyRates:`, and
`browseRatesWebsite:`. The attribution URL is
`http://finance.yahoo.com/currency-converter/#from=USD;to=EUR;amt=1`.
Update, Last Updated, legal text, and attribution are currency-only.
There are no input-echo or result fields in the original sheet.

**[VERIFIED]** Controller callbacks (Ghidra `0x10000e2d3`, `0x10000e5a2`,
`0x10000e6d5`, `0x10000e740`, `0x10000e7f1`; related batch):
- Non-currency population selects From index 0 and To index 1. Currency
  selects the localized USD name in From and then applies the From callback.
- Category change repopulates From/To and updates currency caveats.
- If From selects the current To index, To selects index 1 when its current
  index is 0, otherwise current index - 1. The To callback is empty.
- Convert compares the selected **titles**. Identical titles skip execution
  but still close the sheet; different titles execute and close.
- Last Updated uses short date style and the localized key `last updated` =
  `Last Updated: `. The whole string turns red when the rates are more than
  one hour old. Downloaded rates are stored at
  `Application Support/Calculator/FinancialRates.xml` before the bundled file.

### Resources and exact operation lists

**[VERIFIED]** Parsed resources:
- `ConversionCategories.plist`: 11 categories — weights and masses,
  currency, length, area, volume, speed, power, pressure, energy or work,
  temperature, time.
- `ConversionsFromBase.plist` and `ConversionsToBase.plist`: 77 non-currency
  units total. Ordinary values are decimal strings, but the controller emits
  `value * fromValue * toValue`; the to-base values are independent decimal
  approximations, not necessarily exact reciprocals. Do not replace them with
  one factor and a division.
- Temperature values are operation arrays, concatenated in from-base then
  to-base order. Examples: Fahrenheit from = `['-', '32', '*',
  '.5555555555555556']`, to = `['*', '1.8', '+', '32']`; Kelvin from =
  `['-', '273.15']`, to = `['+', '273.15']`; Celsius is identity in both.
- `UnitNames.strings`: exactly 88 English names = 11 categories + 77 units.
- `FinancialRates.xml`: timestamp `1353023698` and **40 actual conversion
  elements**. Its list metadata says count/total 45, but only 40 nodes exist;
  the original XML-node enumeration sees those 40 nodes.
- `Speakable.plist`: speech names for keys (`ce`, `ee`, `Deg`/`Rad`, …).

**[VERIFIED]** Ordinary operation construction is at `0x10000ce90`:
both varargs operators reference CFString `0x100019c18` = `*`. Temperature
uses `addObjectsFromArray:` for the two archived arrays. Thus the clean-room
JSON schema stores decimal operands as strings and separate `from`/`to`
operation pairs instead of lossy JSON floating-point factors.

**[VERIFIED]** Currency arithmetic was confirmed at instruction level in
`executeConversion:` (`0x10000ca9e`; external assembly
`calc-rea/executeConversion.asm`):
- Both `objectAtIndex:` calls use index **2** (`0x10000cbe8` and
  `0x10000cc47`), selecting `convertedamount` from the XQuery-created
  `<conversion>{to, amount, convertedamount}</conversion>` nodes.
- Both added operators are `*` (`0x10000ccaa`–`0x10000ccde`).
- The exact operation order is
  `value * toRate * roundPlain(1 / fromRate, scale 16)`.
  The decimal handler uses rounding mode 0 and scale `0x10`
  (`0x10000cae3`–`0x10000caff`).

### Ordering, menu, and recent conversions

**[VERIFIED]** Comparator `FUN_10000df9e` and menu controllers (batch):
- Categories and ordinary units sort by localized case-insensitive display
  name. Currency also sorts by localized currency name.
- The special comparator case is **time**, not temperature: context object 0
  is compared with CFString `time` (`0x10001a138`), and units sort by the
  integer value of their from-base factor. Actual order: seconds, minutes,
  hours, days, weeks, years.
- Category menu titles append the localized ellipsis and open the sheet.

**[VERIFIED]** Recent conversions:
- Stored under `RecentConversionsDefaultsKey_2` as dictionaries with literal
  keys `typeKey`, `fromKey`, and `toKey`.
- Maximum 20 entries. Repeating an entry moves it to the front; repeating the
  already-first entry does not rewrite or rebuild the menu.
- Recent menu titles are `fromLocalizedName to toLocalizedName` (`%@ to %@`).
- Choosing a recent item calls `executeConversion:` **immediately**; it does
  not open the sheet (`CalculatorController::convert:`, `0x100009580`).
- Choosing a category opens the sheet and restores the most recent unit pair
  for that category, if one exists (`prepareConversion:`, `0x10000e2d3`).

**[INFERRED]** English currency display names in the derived JSON are
generated with the host ICU `ucurr_getName(..., "en", UCURR_LONG_NAME)`.
Rates, IDs, ordering inputs, and timestamps are verified from Mavericks;
byte-for-byte equality of every currency name with 10.9.5 `NSLocale` remains
unverified. The original update endpoint
`http://wu-calculator.apple.com/dgw?imei=APPLE&apptype=finance` is recovered,
but no working replacement service has been verified; the port disables the
Update button rather than claiming a successful refresh.

## Calculation engine (from `Functions.xml` + class dumps)

**[VERIFIED]** `BasicAndSci.calcview/Contents/Resources/Functions.xml`
defines 48 operators with numeric codes, parameter counts, precedence and
Objective-C selectors — the authoritative operator table for the port:

| name | op | params | precedence | selector |
|---|---|---|---|---|
| clear | 4 | – | – | – |
| enter | 6 | – | – | – |
| = | 7 | – | – | – |
| + | 8 | 2 | 3 | `plus:` |
| − | 9 | 2 | 3 | `minus:` |
| * | 10 | 2 | 4 | `times:` |
| / | 11 | 2 | 4 | `divide:` |
| y^x | 12 | 2 | 5 | `power:` |
| sqrt | 13 | 1 | 99 | `sqrt:` |
| ( / ) | 14/15 | 0 | 0 | – |
| ± | 16 | 1 | 99 | `changeSign:` |
| % | 17 | 1 | 99 | `percent:` |
| x^2 | 18 | 1 | 99 | `squared:` |
| x^3 | 19 | 1 | 99 | `cubed:` |
| sin/cos/tan | 20/22/24 | 1 | 99 | `sin:`/`cos:`/`tan:` |
| asin/acos/atan | 21/23/25 | 1 | 99 | `asin:`/`acos:`/`atan:` |
| log (base 10) | 26 | 1 | 99 | `log:` |
| 10^x | 27 | 1 | 99 | `tentox:` |
| 1/x | 28 | 1 | 99 | `oneOverX:` |
| e^x | 29 | 1 | 99 | `etox:` |
| ln | 30 | 1 | 99 | `ln:` |
| x! | 31 | 1 | 99 | `factorial:` |
| sinh/cosh/tanh | 32/34/37 | 1 | 99 | `sinh:`/`cosh:`/`tanh:` |
| asinh/acosh/atanh | 33/35/38 | 1 | 99 | `asinh:`/`acosh:`/`atanh:` |
| rand | 39 | 0 | – | `random` |
| RPN drop/roll↑/roll↓/x↔y | 42/43/44/45 | – | – | – |
| M+/M−/MC/MR | 46/47/48/49 | – | – | – |
| π / e | 50/51 | 0 | – | `pi`/`e` |
| cbrt | 52 | 1 | 99 | `cuberoot:` |
| log2 | 53 | 1 | 99 | `log2:` |
| 2^x | 54 | 1 | 99 | `twoToPow:` |
| xrooty | 36 | 2 | 5 | `xrooty:` |

- **[VERIFIED]** Engine classes: `CalculatorEngine` (base), `AlgebraicEngine`
  (classic immediate-execution with precedence), `RPNEngine` (RPN mode,
  4-level stack with roll/drop/exchange), `EngineNumber` (wraps
  NSDecimalNumber — **[INFERRED]** 38-digit decimal arithmetic like
  NSDecimalNumber; exact error/rounding behavior to be confirmed).
- **[VERIFIED]** `Calculate.framework` exports `CalculatePerformExpression`
  (C API) — parses and evaluates full expression strings typed into the
  LCD using NSDecimalNumber + NSScanner; errors via
  `CalculateExpressionError`. Clean-room reimplementation target.
- **[VERIFIED]** Error/localization strings (`Localizable.strings`, 96
  entries): 'Over' = Overflow, 'Under' = Underflow, 'value too high',
  'NaN' = Not a number, 'Inf' = Infinity, '-Inf' = -Infinity, plus ~40
  `*_TOOLTIP` help tags per key.
- **[VERIFIED]** Programmer mode engine `HexadecimalEngine` works on
  64-bit integers (`ullFromString:withBase:`), with input radix
  (hex/dec/oct/bin) and alternate display modes (Dec/Hex/Oct/Binary/
  ASCII/Unicode/IEEE Hex); bit-wise ops AND/OR/XOR/NOR, shifts, rotates,
  byte/word flip, 1's/2's complement (`handleBitManipulation:`).

## NSUserDefaults keys (strings recovered from binaries)

**[VERIFIED]** `Calc_Main_Window`, `Calc_History_Window` (window
autosave), `ViewDefaultsKey` / `__CurrentViewName` (last mode),
`SeparatorsDefaultsKey` (thousands separators), `SpeaksButtonPressedDefaultsKey`,
`SpeaksTotalDefaultsKey`, `inSecondFunctionMode`, `eeMode`, `ieeeMode`,
`degrees` (Deg/Rad), `show_binary`/`hide_binary`, `ascii_view`,
`unicode_view`, `hex_input`, `dec_input` (programmer radix/display mode).
Exact key strings are the literal identifiers above (they appear as
standalone C strings in the binaries).

### State restoration

**[VERIFIED]** `-[CalculatorController initItemsWithStoredDefaults]`
@0x100009ffb reads `PrecisionDefaultsKey_2` (integer, clamped to ≤ 15),
`ViewDefaultsKey`, `LCDStringValueKey`, `PaperTapeVisibleDefaultsKey`,
`RPNDefaultsKey`, `SeparatorsDefaultsKey` from `standardUserDefaults` and
applies them: precision, the view named by `ViewDefaultsKey`, the tape
(`toggleTape:`), RPN, separators, and finally the last value —
`setLCDStringValue:input:` with `input:` = NO @0x10000a35e plus
`setInitialValue:` on the engine.

**[VERIFIED]** writes: `setPrecision:` @0x100009559 → `PrecisionDefaultsKey_2`;
`toggleSeparators:` @0x100009704 → `SeparatorsDefaultsKey`;
`toggleRPNMode:` @0x1000098f8 → `RPNDefaultsKey`; `setCurrentView:` @0x1000038da
→ `ViewDefaultsKey`; `hideTape:` @0x10000babd / `showTape:` @0x10000bb27 →
`PaperTapeVisibleDefaultsKey` false/true; `saveRecentConversions` @0x10000d1c7
→ `RecentConversionsDefaultsKey_2`.

**[VERIFIED]** `-[CalculatorController window:willEncodeRestorableState:]`
@0x10000521e saves the LCD's `actualValue` under `LCDStringValueKey` and
synchronizes; `-[PaperTapeController window:willEncodeRestorableState:]`
@0x1000052c1 saves the tape text view's `string` under
`PaperTapeRestorableValue`. `-[CalculatorController
applicationShouldTerminateAfterLastWindowClosed:]` @0x10000acb7 **removes both
keys**, synchronizes and returns YES — so a menu quit (Cmd-Q) preserves the
value and tape text for the next launch, while closing the last window clears
them. `toggleTape:` @0x10000bda2 reads `PaperTapeRestorableValue` and
`setString:`s it into the tape text view, gated by a restoration-class global
(@0x10001a908, set by `+restoreWindowWithIdentifier:state:completionHandler:`
@0x10000c434) — the tape text returns through the system window-restoration
path.

**[VERIFIED]** the parse behind the restored value: `decimalNumberWithString:`
@0xec85b (Foundation) → `initWithString:locale:` @0xec4f0 → `NSScanner
scanDecimal:` @0xedecb → the C function `__NSCStringToDecimal` @0xee41a. There
is **no `isAtEnd` check** after `scanDecimal:` — the scanned prefix is
accepted as-is, and `scanDecimal:` returns YES whenever the parser advanced
past the start position (return logic @0xee42c–0xee4c1). **[INFERRED]**
`__NSCStringToDecimal` stops at the first character that cannot continue a
decimal, so a pasted mid-string minus ("123-4.5") parses as 123 — the same
longest-prefix result the port's `Decimal::fromString` gives; the earlier
delta candidate is resolved as a match.

Port: `loadSettings()` restores the value (`LCDStringValueKey`, decimal modes
only — the programmer representation is not recovered) and the tape text
(`PaperTapeRestorableValue`); `closeEvent` saves both on a menu quit
(`darwinismMenuQuit` property set by the Quit action in `AquaApp.cpp`, because
`QApplication::quit()` closes windows synchronously inside the action) and
clears both on a plain window close; `PaperTape::closeEvent` no longer reports
a quit-time close as a user close (`darwinismQuitting`), so
`PaperTapeVisibleDefaultsKey` survives quits. Verified live (three launches:
quit → restore → close → fresh) and pinned in `testRestoredValue`.

## Paper tape, speech, large type

- **[VERIFIED]** Paper Tape window (⌘T): 228x270 panel, NSTextView tape
  (208x225) + Clear button; File menu items Save Tape As… (default
  filename `tape.txt` per `Localizable.strings` key `tapeSavedFileName`),
  Page Setup…, Print Tape…; `PaperTapeController` with
  `tapeRepresentation`/`_tapeStringForNumber`.
- **[VERIFIED]** Speech via SpeechObjects/SpeechDictionary frameworks:
  Speak Button Pressed / Speak Result menu items (tag 55), per-key
  alternate titles double as speech strings (incl. VSpeech markup like
  `[[emph -]] plus,` in Functions.xml `speechName`).
- **[VERIFIED]** Large Type (LCD context menu, tag 10): borderless window
  (style 15) with CustomView 242x176; `-[LCDController drawLargeType:]`
  and `contentRectForString:` render the value big.

## Theme assets required from theme-installer (zero-Apple-assets policy)

**[VERIFIED]** Artwork that must be extracted by
`src/apps/theme-installer/` from the user's installer, never committed:
- 9x `lcd-*.tiff` fragments (@2x; 1x = half sizes) — LCD background.
- `comma.tiff` (8x42 @2x = 4x21 pt) — cap of the decimal key when the
  locale's decimal separator is a comma. It is not used in the LCD.
- `Yahoologo.tiff` (44x34 @2x) — currency attribution logo.
- `Calculator.icns` — app icon.
- `CalculatorKeys.ttf` — root-sign key font (Apple font; extracted locally).
- CoreUI `metalbutton-*` key art and SArtFile entry 112 (the metal grain);
  see "Metal window and key art".

## Runtime window metrics (Ghidra decompilation, REA MCP — [VERIFIED])

Decompiled with Ghidra 12.2 via REA MCP (`batch_decompile`) from the shipped
binaries; pseudocode is decompiler output, not original source.

- **`-[BasicAdvancedController normalSize:]`** returns
  `CGSizeMake(basicBox.frame.width + (viewName == "Basic" ? 0 : advancedBox.frame.width) + 14.0,
  basicBox.frame.height)`. With the nib frames (basic 204x197, advanced
  205x197): **Basic panel = 218x197 pt, Scientific panel = 423x197 pt**.
  `minimumSize:` returns CGSizeZero; `maximumSize:` = `normalSize:`.
  The +14 is the horizontal margin (7 pt each side).
  **[VERIFIED]** Cross-checked against the reference screenshot (2x retina
  capture): window spans 846 px = 423 pt wide — exact match.
- **`-[HexadecimalController normalSize:]`** returns
  `CGSizeMake(o_ViewBox.frame.width + 14.0, height)` where height =
  `274.0 - o_BinaryBox.frame.height` (56) = **218 pt when the binary
  inspector is hidden**, 274 pt when shown; it also resizes `o_ViewBox`
  accordingly. View box width 346 → **Programmer panel = 360 pt wide**.
- **`-[CalculatorController setCurrentView:]`** looks up the mode controller
  in `__ViewControllerDict`, calls `normalSize:`, then sizes the window
  content to `panelHeight + displayBox.frame.height + 8.0` (8 pt gap between
  the LCD display box and the mode panel; LCD box on top, panel below).
  Non-RPN display box height is **56 pt**: the nib's 132 pt minus the 76 pt
  RPN table. Content height 197 + 8 + 56 = 261 pt, plus the standard 22 pt
  title bar = 283 pt, which matches the reference (566 px at 2x).
- **RPN transitions** (`LCDController _showWideRPNView` / `_showRegRPNView`):
  growing the display box (`_parentLCDView`) by **+76 pt** (wide/scientific
  RPN, also shows `_sciRPNButtons`) or **+111 pt** (regular/basic RPN, grows
  `_LCDView` by +35 pt and shows `_basicRPNButtons`), resizing the window
  content by the same amount, with NSViewAnimation fade in/out (duration
  0.25 s — `0x3fd0000000000000`) when the window is visible.
- **`-[LCDBackgroundView drawRect:]`** is a single `_NSDrawNinePartImage`
  call with the nine `lcd-*.tiff` fragments (topLeft, topMid, topRight,
  leftMid, center, rightMid, bottomLeft, bottomMid, bottomRight) —
  AppKit tiles the edge/center pieces; corners draw at fixed size.
- **`-[BasicAdvancedController addView:toWindow:atPoint:]`** repositions the
  boxes at runtime: for view name "Basic" it places `_BasicFunctionsBox`;
  for "Advanced" (Scientific) it sets the basic box origin relative to the
  advanced box frame + the passed point, which is why the runtime column
  gap differs from the raw nib frames: the basic box starts right after the
  205 pt scientific box.
- **`-[HexadecimalController addView:toWindow:atPoint:]`** sets
  `o_ViewBox` frame origin to the passed point and adds it to the window
  content view.
- **`-[CalculatorController adjustWindowPosition]`** nudges the window back
  onto a screen if its frame corners fall off-screen (3 pt margins).
- **`minimumSize:`/`maximumSize:`** of both plug-in controllers return
  zero / normalSize — the window is effectively fixed-size per mode.

## Engine and Programmer details

All **[VERIFIED]** unless a line says otherwise. What "Second pass" says about the same subject is not repeated here.

### Entry and engine (`BasicAndSci`)

- Digits have no 15-digit limit. The decimal separator is ignored while an exponent is entered. Delete edits the exponent if there is one, else the mantissa; deleting its last character gives zero.
- EE is completed by `decimalNumberByMultiplyingByPowerOf10:`. Operator 16 (`changeSign`) flips the exponent's sign without completing EE; every other operator completes it first.
- Operator 4 sends `clear`: the algebraic engine drops the last token and function, the parentheses, both stacks and the display; the RPN engine clears only the current value. Basic `C` (`Button#250`) goes to `handleOperatorPress:`; `handleAllClearPress:` is empty and connected to nothing.
- `userEnteredToken:` keeps a postfix array and an operator stack. A number replaces the previous item when the last token was a number or the operator stack is empty. Equals (operator 7) closes open parentheses, empties the stack and runs `evaluateTOS`; with an empty stack, one postfix item and a remembered operator and number, it appends both first (repeated equals).
- `percent:` peeks at the number before its operand without removing it: `200 + 10 %` leaves `[200, 20]`, then 220.
- `xrooty:` with a negative base takes only odd whole indices: `-pow(-base, 1/index)`; a fraction or an even index gives NaN. `power:` and `xrooty:` use `pow` on doubles and `%.16g`.
- RPN keeps X apart from a stack of Y/Z/T. Enter inserts X at 0; typing a digit after a result pushes the result first. Roll up: new X = old T; roll down: new X = old Y.
- The angle key and field (`0x1790`): `radMode` false shows `Deg` in the LCD and `Rad` on the key, true the reverse.

### Programmer (`Hexadecimal`)

- `supportsRPN` yes, `supportsConversions` no. Outside RPN the presses build an equation, evaluated as a whole by `sendDataToCalcEngine:`; in RPN a binary operator works at once.
- Operator tags: 100 `+`, 101 `−`, 102 `×`, 103 `÷`, 104 two's complement, 105 AND, 106 OR, 107 NOR, 108 XOR, 109 / 110 shift left / right by one, 111 `X<<Y`, 112 `X>>Y`, 113 Byte Flip, 114 Word Flip, 117 one's complement, 118 RoL, 119 RoR.
- Byte Flip and Word Flip reverse only the significant 8 or 16 bit groups: they stop when the rest is zero.
- `setInputMode:` takes 8, 10 or 16 and sets LCD mode 3, 8 or 1. Mode 1 is `0x%llX`, 3 is `%llo`, 8 is decimal with separators. More than 16 hexadecimal digits show `OVERFLOW`.
- Left LCD, mode 4 (ASCII): up to eight bytes from the lowest, stopping at a zero byte, shown in reverse. Mode 5 (Unicode): one UTF-16 unit below `0x10000`, a surrogate pair up to `0x10FFFF`, above that one unit cut to 16 bits. Empty text hides it; mode 7 turns it off.
- `FF` and `00` append their title as digits. Hexadecimal entry starts with `0x`.
- `okToProceed` (`0x2381`) is asked for digits and for tags 100 and 102 only. Octal and decimal refuse when `value >> 62` is not zero or bit `0x2000000000000000` is set; hexadecimal when the entry has 18 characters. In states 2 and 4 a refusal clears the operator and goes to state 4.
- `keyDown:`: A–F, `R` for the next base (10, 16, 8), backspace deletes a character, forward delete is all clear, `=` is equals or, in RPN, enter.
- Digits, backspace, bit keys and bit clicks store 64 bits in `mCurrentValue`. `handleOperatorPress:` (`0x4702`) and `handleStringFromCalcEngine:` store the LCD text's `intValue` instead, which is 32 bits, stops at `INT_MAX`, and reads `0x…` as 0. `setInputMode:` leaves the value alone.
- After an operator (state 2) the one-bit shifts replace it and append `<< 1) ` without submitting: `2 + <<` gives `2 << 1) `, and `3 =` then submits `2 << 1) 3`. That this shows an error is **[INFERRED]**.
- Key frames in the 197 pt high button box, from the top: AND (3,8), OR (58,8), NOR (3,39), XOR (58,39), `<<` (3,70), `>>` (58,70), `X<<Y` (3,101), `X>>Y` (58,101), Byte Flip (3,132,108x29), Word Flip (3,163,108x29). Digits in columns 118/160/202: D E F at 8, A B C at 39, 7 8 9 at 70, 4 5 6 at 101, 1 2 3 at 132, FF 0 00 at 163. Right: AC (249,8), C (297,8), ÷ (249,39), − (297,39), × (249,70), + (297,70), RoL (249,101), RoR (297,101), 2's (249,132), 1's (297,132), enter (249,163,95x29).

## LCD result formatting REA

- **[VERIFIED]** The finite-result formatter is the main Calculator binary's
  `CalculatorAdditions` category method
  `displayStringWithPrecision:useEE:separatorIsShowing:` at `0x1000028db`.
  It reads `doubleValue` and `stringValue`, recreates an `NSDecimalNumber`
  from the string, and selects `NSNumberFormatterScientificStyle` (style 4)
  when `abs(value) >= 1e16`, otherwise `NSNumberFormatterDecimalStyle`
  (style 1). It applies the grouping-separator flag and
  `setMaximumFractionDigits:` with the requested precision before
  `stringFromNumber:`. A non-null EE argument appends using the exact format
  `" E %@"` (CFString `0x1000196f8`).
- **[VERIFIED]** `LCDController::init` initially sets precision 14 and
  `awakeFromNib` sets 12, but
  `CalculatorController::initItemsWithStoredDefaults` at `0x100009ffb`
  subsequently defaults it to **15** and accepts a saved integer only when it
  is below 16. The defaults key is **`PrecisionDefaultsKey_2`**
  (`0x1000197d8`). `setPrecision:` at `0x100009466` stores the zero-based menu
  index directly, so valid menu values are 0 through 15 even though nib tags
  are 1 through 16.
- **[VERIFIED]** `displayStringForActualValue` at `0x100002484` adjusts
  precision for values in `(-1,1)`. Its helper at `0x10000273d` formats with
  `"%.100f"` and counts leading fractional zeros. Only when
  `leadingZeroCount > precision` (strictly greater) does it use
  `leadingZeroCount + 1`, capped at 15. External assembly:
  `calc-rea/displayStringForActualValue.asm`.
- **[VERIFIED]** CoreFoundation maps style 4 directly to ICU
  `UNUM_SCIENTIFIC` (4). The original Mavericks `icudt51l.dat` root resources
  contain `scientificFormat = "#E0"`, `decimalFormat = "#,##0.###"`, and
  exponential symbol `"E"`. Foundation's `init` does not set significant-digit
  or rounding attributes. `CFNumberFormatterSetProperty` maps maximum fraction
  digits to ICU attribute 6 and grouping to attribute 1. External evidence:
  `foundation/CFNumberFormatterCreate.asm`,
  `foundation/CFNumberFormatterSetProperty.asm`,
  `foundation/NSNumberFormatter-init.asm`, and
  `foundation/icu/root-dump.txt`.
- **[VERIFIED — probe]** A clean-room probe built from public ICU 51.2 and run
  with the original Mavericks `icudt51l.dat` reports rounding mode 4
  (half-even), significant digits disabled, decimal max fraction digits 3, and
  scientific max fraction digits 0. With maximum fraction digits `N > 0`, the
  scientific result has at most `N` significant digits (`N-1` fractional
  digits), trims trailing zeros, and uses `E16`/`E-5` without a plus sign or
  zero padding. At `N = 0`, scientific formatting preserves all normalized
  input digits. Examples: precision 2 maps `1.25` to `1.2E0` and `1.35` to
  `1.4E0`; precision 15 maps `1.2345678901234567e16` to
  `1.23456789012346E16`; carry maps `9.999999999999995e16` to `1E17`.
  Decimal style instead keeps `N` digits after the decimal point and trims
  trailing zeros. Probe source and complete output are in
  `foundation/icu/icu51_decimal_probe.cpp` and
  `foundation/icu/icu51-decimal-probe.txt`.
- **[INFERRED]** Apple labels its ICU library as 51.1 while the runnable probe
  uses public ICU 51.2 with Apple's original data; no Cocoa runtime was
  available. The static call path and data match, but bit-for-bit equivalence
  of every Apple 51.1 formatting edge is not claimed. Exact `NSDecimalNumber`
  arithmetic beyond the port's round-trip decimal text and non-`en_US`
  localization remain **[UNKNOWN]**.

## Calculate.framework grammar and Programmer backend REA

Target: thin x86_64 slice `calc-rea/Calculate.x86_64`, SHA-256
`75e21f3643824ef23a20cae07b1eaa736e890c53e2a04412cc163f304b130be1`.
The parser tables and semantic actions were decoded locally from
`_calc_yyparse` and `_calc_yylex`. External recovered tables, productions, and parse trees are
in `calc-rea/recover_grammar.py`, `recovered-grammar-all.txt`, and
`operator-matrix.txt`.

- **[VERIFIED]** `_CalculateExpression` and `_CalculatePerformExpression` are
  thin wrappers around `_CalculateExpressionError`. The main controller calls
  `_CalculateExpression(utf8, 16, mode, output, 1024)`. Mode mapping is
  `mode & 7`: 4 -> preferred type 1, 2 -> preferred type 4, 1 -> preferred
  type 2 plus decimal mode, other -> preferred type 2.
- **[VERIFIED]** `HexadecimalController::setupResponderStatus:` tail-calls
  `setBackEndMode:` with **2** at `0x79a9`–`0x79c6`. Programmer equations therefore
  use preferred integer type 4. The main controller special-cases a string
  beginning with `fact` to mode 4; otherwise it uses this saved backend mode.
- **[VERIFIED]** Parser geometry: 224 states, 74 real semantic productions,
  maximum parse-table index `0xe21`, four nonterminals numbered 74–77, and
  final state 99. `yypact`/`yycheck` are signed 16-bit; `yytable`,
  `yydefgoto`, and `yypgoto` are signed 8-bit; rule/default/state arrays are
  unsigned 8-bit. Nonterminal goto tables are indexed by `yyr1[rule] - 74`.
  `yytable` contains shifts/gotos and `yydefact[state]` supplies default
  reductions. The trailing five zero rule entries are padding, not rules.
- **[VERIFIED]** UI equation strings use decimal `%llu ` operands and these
  exact operator strings: `+ `, `- `, `* `, `/ `, `AND `, `OR `, `NOR `,
  `XOR `, `<< `, `>> `. Immediate one-bit shifts use `(%llu ` followed by
  `<< 1) ` or `>> 1) `. Tags are 100/101/102/103 for arithmetic,
  105/106/107/108 for AND/OR/NOR/XOR, 109/110 for immediate one-bit shifts,
  and 111/112 for binary shifts. CFString evidence is in
  `calc-rea/hex-cfstrings.txt` and `stringForOperator.asm`.
- **[VERIFIED]** Integer helpers use 64-bit wrapping add/subtract/multiply and
  negation, unsigned `div` for division, logical `shr` for right shift, and
  hardware CL shifts (therefore count masked to 6 bits on x86_64). Division
  by zero produces error code 1. Addresses: add `0x3c9b`, subtract `0x3d13`,
  multiply `0x3d8b`, divide `0x3e04`, negate `0x3e96`, AND `0x5932`, OR
  `0x59a9`, NOR `0x5a20`, XOR `0x5a9a`, left shift `0x5b11`, right shift
  `0x5b8a`. External assembly: `integer-arithmetic.asm`,
  `integer-bitops.asm`, and `requireInteger.asm`.
- **[VERIFIED]** Recovered expression productions include binary
  AND/OR/NOR/XOR, `+`, `-`, `*`, implicit multiplication (`expr expr`), `/`,
  binary `%` and `mod` (both `fmod`), `^` and `**` (power), binary shifts,
  postfix `%` (division by 100), unary `-`, numbers, `pi`, `e`, parenthesized
  expressions, and an accepted unclosed `(expr`. Function forms require their
  closing `)`; `sqrt(4` is rejected. Postfix `!` and `fact(expr)` are separate
  productions. `pow`, `root`, `fmod`, `hypot`, and `rem` take two comma-separated
  arguments. The Flex DFA also verifies spellings including `cbrt`, `sind`,
  `asind`, `sinh`, `asinh`, `ceil`, `floor`, `fabs`, `j0/j1/y0/y1`, `rint`,
  `lgamma`, `erf/erfc`, `fact`, upper/lowercase bitwise names, `decimal_string`,
  and `thousands_separator`. Numeric-scanner edge cases are not fully recovered.
- **[VERIFIED]** The grammar's conflict behavior is **not** a conventional
  transitive precedence hierarchy. For three operands `a op1 b op2 c`, the
  table-derived matrix below says whether the parse is left-heavy `L`
  (`(a op1 b) op2 c`) or right-heavy `R` (`a op1 (b op2 c)`):

  ```text
       +  -  *  / AND OR NOR XOR << >>
    +  L  L  R  R   L  L   L   L  R  R
    -  L  L  R  R   L  L   L   L  R  R
    *  L  L  L  L   L  L   L   L  R  R
    /  L  L  L  L   L  L   L   L  R  R
  AND  R  R  R  R   L  L   L   L  R  R
   OR  R  R  R  R   L  L   L   L  R  R
  NOR  R  R  R  R   L  L   L   L  R  R
  XOR  R  R  R  R   L  L   L   L  R  R
   <<  R  R  R  R   R  R   R   R  R  R
   >>  R  R  R  R   R  R   R   R  R  R
  ```

  Examples verified from the LR tables: `1+2+3` is left-associated;
  `2^3^4` is right-associated; `1<<2+3` parses as `1<<(2+3)` while
  `1+2<<3` parses as `1+(2<<3)`; bitwise operators are left-associated with
  one another. Do not replace this with an assumed C-like precedence table.
- **[VERIFIED]** Non-RPN controller submission is incremental as well as
  whole-expression. State 2 removes the penultimate space-separated component
  (the pending operator) when another operator is pressed without an intervening
  digit, implementing operator replacement. After a completed operand, pressing
  `+` or `-` submits the current equation early if its space-separated component
  count is not 2; other binary operators do not take this early-submit path.
  Immediate one-bit shifts append their operator and submit at once. `equals:`
  appends the current/repeated operand and submits the full equation. See
  `handleOperatorPress.asm` at `0x448d`–`0x4535` and `0x455f`–`0x46ec`, and
  `equals:` at `0x36fb`. **[INFERRED]** The early submissions can change the
  intermediate LCD/tape behavior; live Cocoa runtime confirmation is still
  unavailable, and the current Qt port does not yet model these submissions.

## Second pass: IDA decompile of Calculator, BasicAndSci, Hexadecimal, Foundation

Everything here is **[VERIFIED]** in the shipped x86_64 code, nibs or
resources unless a line says otherwise. Where it disagrees with an earlier
section, this section wins.

### Metal window and key art

- Textured windows use CoreUI greys. Active top bar, bottom to top at
  0 / .25 / .5 / 1: 180, 195, 210, 235. Content below it: flat 180.
  Inactive: 225 to 250 over the bar, flat 225 below.
- SArtFile entry 112 (128 pt grain tile) is laid over both with Overlay at
  0.3; the flat area then averages 176. The recipe correlates 0.989 with the
  reference capture and differs from it by about 1 level.
- The gradient is 97 pt high in every mode: 22 pt title + 75 pt content
  border. `-[NSThemeFrame _texturedComputeHeightOfTop:bottom:]` (AppKit
  `0x55e17`) looks for opaque views in the first 55 pt below the title; the
  first that covers more than 75 % of the width sets the border, otherwise it
  is the default 75. The Paper Tape's text view qualifies, so its border is
  10 pt [INFERRED].
- The tile is aligned to the window's left edge and to the lower edge of the
  gradient. One bright row (about 242) runs along the top. No line separates
  title and content.
- Keys use bezel style 8 (textured square), drawn with the nine-part CoreUI
  `metalbutton-{active,inactive,disabled,pressed,on}-regular` art. The art
  fills the whole key frame: columns 6/16/6 pt, rows 6/10/7 pt. Tape Clear is
  bezel 1. The Programmer segments and "Hide Binary" use the small variant.

### Geometry (points, top-down)

- Display box: x 9, y 0, width = content width - 17 (201 Basic, 406
  Scientific; measured in the reference), 56 pt high, LCD art inset 3 on every side. The panel sits 7 pt from the left and bottom.
- `awakeFromNib` moves every Basic/Scientific key by y+2, h-2 (bottom-up), so
  keys are **49x30** (enter 49x62) at y 4/36/68/100/132/164. Scientific x =
  3/53/103/153. Basic x = 2/52/102/152 (0 key: x 2, 99 wide).
- Wide RPN (Scientific, Programmer): display box +76 high and 52 narrower; a
  52x128 column to its right holds x-y, R-down, R-up, drop from top to bottom,
  49x30 each, 32 pt apart. Regular RPN (Basic): +111 (76 LCD, 35 strip); the
  strip under the LCD holds x-y, R-down, R-up, drop at x 2/52/102/152.
- `_MemoryTextField` moves 2 pt right at run time. Field 287 shows
  Hex/Dec/Oct in Programmer mode only. Deg/Rad shows in Scientific only.
- The stack table shows at least four rows, blank when missing.

### Key caps

- Lucida Grande 13. "M-" has an ASCII hyphen; operators are U+2212, U+00D7,
  U+00F7, U+00B1.
- Superscript caps (x2, x3, yx, ex, 10x, 2x, sin-1...): base offset 4; raised
  part bold 8, superscript attribute, offset 6. Subscripts (log2, log10): bold
  8, offset 5.
- `.CalculatorKeys` (2048 upem): U+E900 cube root, U+E901 y-th root of x,
  U+E902 square root; 13 pt, offset -3.
- Second function swaps y^x/root (36), x^3/cube root (52), log10/10^x (27),
  log2/2^x (54), ln/e^x, and the trigonometric keys with their inverses. The
  key toggles; holding Shift alone switches it on until release.
- The angle key's title names the mode it switches to.

### Behaviour

- The LCD hides its value for 0.07 s on an operator or `=`. A typed key lights
  its button for 0.07 s. Refused input beeps.
- Typed keys: Esc, c, C and keypad Clear clear; `^` is power; `,` and `.`
  are the point; Cmd-Up / Cmd-Down roll the RPN stack. View modes are Cmd-1..3.
- The program quits when its window closes. First launch: Basic, precision 15.
- Copy takes the displayed text. Paste **[VERIFIED]**
  (`-[BasicAdvancedController paste:]` @0x296a in BasicAndSci.calcview): keeps
  only digits, "-" and the locale separator, keeps only the first separator
  (appending "0" when it is the last character), rewrites the separator to
  ".", parses with `NSDecimalNumber` and refuses NaN; the value goes through
  `userEnteredNumber:`. Programmer paste (`-[HexadecimalController paste:]`
  @0x1e8c) lowercases, drops the grouping separator and a currency symbol at
  position 0 or 1, accepts an `o` octal prefix, and formats per radix. What
  `NSDecimalNumber` makes of a mid-string "-" (pasting "12a3-4.5x") remains
  **[INFERRED]**, untested against Foundation. The Convert items need a mode
  that supports conversions and a finite value without EE.
- LCD context menu: Large Type, separator, RPN.
- "Show/Hide Paper Tape" toggles its title. The tape opens 20 pt right of the
  main window. Save and Print need a visible, non-empty tape.
- Large Type: borderless, black at 64 % alpha, radius 20, white bold system
  font with a shadow. Size fits (screen width - 160), at most 200 pt; window is
  60 pt wider than the text and centred. It closes on a key, click or focus
  loss.

### Basic / Scientific engine

- `+ - x / x^2 x^3 1/x` and EE use NSDecimalNumber: 128-bit mantissa, exponent
  -128..127. Its behaviour object rounds **half up to scale 14** and raises
  nothing, so division by zero, overflow and underflow return NaN and the LCD
  shows "Not a number". 1/3 is 0.33333333333333.
- Other functions use `double` and re-read `%.16g`. Factorial: above 170 is
  Overflow, negative is NaN, fractions use gamma. Cube root and odd roots
  accept negatives. Infinities show "Infinity" / "-Infinity".
- Degrees: sin and tan of multiples of 180 are 0, cos at 90+180k is 0, tan
  there is NaN. Radians make the same tests on x/pi.
- Percent: one operand x/100; two operands a*(b/100).
- Token rules: a number replaces the last one when nothing separates them; a
  binary operator replaces a preceding one; reduction happens while the stacked
  precedence is >= the new one (power included). A unary function right after
  a binary operator first repeats the last number. "(" needs an operator or
  nothing before it and ")" an open one, else beep. Repeated `=` repeats the
  last operator and number.
- EE exponents hold three digits; the sign key flips the exponent's sign while
  EE is active. The LCD shows it as `1.5 E 12`.
- After an error, operators beep until a number or clear.
- Toggling RPN carries over the shown number; memory is lost.

### Tape

- Forms: `a + b`, `a - b`, `a * b`, `a / b`, `pow(x,2)`, `pow(x,1/2)`,
  `pow(y,1/x)`, `pow(2,x)`, `pow(10,x)`, `1/x`, `n!`, `%x`, `sin(xº)` (no sign in
  radians), `asin()`, `log_10()`, `log_2()`, `ln()`. The result is a line
  `= value` followed by an empty line. Numbers use precision 16.

### Programmer

- States: 0 initial, 1 entering, 2 operator pending, 3 enter, 4 equals,
  5 immediate. The LCD value and the controller's current value are separate.
- `-[LCDController intValue]` (`0x1000055ac`) is `strtoull` base 10 of the
  actual value. Default input mode is 16 when unset, alternate display none.
- One-bit shifts wrap the entry as `(value << 1)` and submit it. `+` and `-`
  submit early when the pending equation does not have two parts.
- The binary box is shown on first run; the button reads "Hide Binary" then.

### Menus, keyboard, tool tips

- Edit: Copy is answered by the main controller (`copy:` @0x10000a84f), Paste
  by both calcview controllers, and Clear **only by the Programmer view**
  (`-[HexadecimalController clear:]` @0x3a7a, which clears the entry like the
  C key), so Clear is grey in Basic and Scientific but enabled in Programmer.
  Undo, Redo, Cut and Select All are implemented nowhere and stay grey.
  **[VERIFIED]** class dumps of all three binaries; the main controller's
  `validateMenuItem:` @0x100002da2 whitelists exactly these actions.
- File has a separator before Page Setup; Window has one before and one after
  Show Paper Tape. Zoom is grey (the window cannot be resized).
- `keyDown:` runs first, then the key equivalents of the visible buttons, then
  a beep. Equivalents, Scientific: `!` `%` `(` `)` `p` (pi) `E` (EE), and `e`,
  which two keys claim; ln comes first. Option-`-` is the sign key, Return is
  enter. Programmer: Esc C, Option-Esc AC, `&` `|` `~` (XOR), `<` `>` one-bit
  shifts, `!` RoR, `R` next base. RPN: Cmd-E exchange, Cmd-Delete drop,
  Cmd-Up/Down roll, `\` R-up (wide buttons only). In RPN a typed `=` does
  nothing in Basic and Scientific.
- Only `=` and operators blink the LCD; memory and roll keys do not.
- Tool tips come from the nib help texts and `*_TOOLTIP` strings.
- The equals key's title is set by `setRPNMode:` (@0x5848, BasicAndSci):
  RPN off sets the title `EQUALS` (tag 7), RPN on sets `ENTER` (tag 6) and
  the clear-all tool tip. `Localizable.strings` maps `'EQUALS' = '='` and
  `'ENTER' = 'enter'` (lowercase), `'CLEAR_TOOLTIP' = 'Clear (Esc)'`,
  `'CLEAR_ALL_TOOLTIP' = 'Clear (Esc); Clear All (Opt-Esc)'`, and the view
  name `'Advanced' = 'Scientific'`. So the original shows "=" in every
  non-RPN mode and "enter" only in RPN; a button reading "enter" outside
  RPN is a bug, not a variant. **[VERIFIED]** disassembly of `setRPNMode:`
  plus the binary-plist `Localizable.strings` of BasicAndSci.calcview.

### Mode changes

- Every change of mode calls `setRPNMode:` (`0x5848`) of the new view. If the
  engine already has the right type it gets the LCD's double as a new number;
  otherwise a new engine starts with the old one's `displayNumber`, the
  parenthesis sign, exponent and operator are cleared and the memory is lost.
- The first use of the Basic/Scientific keys presses Clear once. Returning from
  Programmer resets the display mode. Programmer keeps whole numbers only.
- Window resizes are animated with the upper edge fixed and the old keys
  removed; the display box takes its new size at once.
  **[VERIFIED]** `-[CalculatorController setCurrentView:]` @0x1000030e4
  calls `normalSize:` and then `setFrame:display:animate:` with
  display=YES and animate=YES (@0x100003671), so a mode switch animates
  the window to its new size instead of leaving empty space. The duration
  is AppKit's 0.2 s per 150 pt **[INFERRED]**. The stack table fades in
  over 0.25 s.
- The original never fills leftover space — it shrinks the window, and the
  window cannot stay large: `-[BasicAdvancedController maximumSize:]`
  @0x4fa9 is a tail call to `normalSize:` and `minimumSize:` @0x4f9d
  returns CGSizeZero, so AppKit constrains the window to exactly the
  current mode's normal size. `setCurrentView:` also calls `isVisible`
  on the window and, when visible, shifts the frame origin by the height
  delta so the upper edge stays fixed, then `addView:toWindow:atPoint:`,
  `adjustWindowPosition` and `setShowsResizeIndicator:` with NO
  **[VERIFIED]** disassembly @0x1000030e4–0x1000036fc, selectors named
  with selref.py. The port matches: `CalculatorWindow::resizeContent`
  animates the content size with a QVariantAnimation (InOutSine,
  200/150 ms per point of distance, duration 0 when the window is
  hidden), and live geometry tests show Basic 218x283 ↔ Scientific
  423x283 ↔ Programmer 360x360 resizing in both directions.
- Basic entered while RPN is on puts the keys 10 pt above the bottom, not 7
  (`0x10000f728`). Toggling RPN inside Basic keeps 7.

### LCD fields and stack

- In a 205 pt wide box, bottom-up; `w` = extra width: value {10,33,165+w,18},
  left value {10,9,35+w,18}, Deg/Rad {9,8,37,15}, M {33,8,30,15} centred, RPN
  {62,8,28,15}, "( )" {82,8,28+w,15} right, operator {109+w,8,30,15}, base
  {144+w,8,43,15} right. Measured against the reference, the value is drawn
  1 pt lower than its frame suggests.
- Stack table {10,33,w-20,82}: 1 pt bezel, 20 pt rows, 14 pt right-aligned
  text, paper 241,250,202, horizontal grid lines. The last row is the entry.

### Programmer panel details

- Bits are borderless "0"/"1" titles (10 pt, black), 10x13, toggled by a click;
  bits 22 and 9 are 12 wide. Their box is an NSBox group. Position labels 63,
  47, 32, 31, 15, 0 are 9 pt blue.
- Failed equations and a division by zero show 0 outside RPN; RPN shows the
  error. The result of a one-bit shift is kept as decimal text and read again
  in the current base. Enter in RPN clears the entry to 0. The tape shows
  nothing in this mode.

### Formatting and engine corrections

- `CFNumberFormatterCreateStringWithNumber` (CF `0xc58b0`) formats the exact
  decimal digits, half-even, without a 15-digit limit.
  `-[NSDecimalNumber doubleValue]` (`0xa5714`) scales by repeated tens, so its
  last bit can differ from the correctly rounded value.
- Exceptions are caught in `evaluateTOS` (`0xb988`), `immediateFunction`
  (`0xbd97`), the RPN apply (`0xced3`) and `completeEEMode` (`0xb06f`). On the
  tape e^x is `pow(e,x)`; RPN writes X first.
- Conversions run their operation list through a temporary RPN engine: every
  step is rounded to 14 places, nothing is written to the tape. Currency is
  value * toRate * round16(1 / fromRate).

### Large Type and tape

- Large Type shadow: CGStyle elevation 45, azimuth 136.87, ambient 0.318,
  height 7.19, radius 6.88, which gives an offset of about (5.25, 4.9) and
  alpha 0.68 **[INFERRED]** formula. The text starts 30 pt from the left.
- Large Type window **[VERIFIED]**, `CustomWindow initWithContentRect:styleMask:backing:defer:`
  @0x10000b37e: borderless (style mask 0), level `CGWindowLevelForKey(9)`
  (status window), alpha 1.0, opaque NO, `setHasShadow:` NO — the shadow is
  drawn by the view itself. `canBecomeKeyWindow` @0x10000b480 returns YES;
  `resignKeyWindow` @0x10000b48b, `keyDown:` @0x10000b4cd and `mouseDown:`
  @0x10000b4e2 all call `orderOut:` — any key, any click or losing key status
  dismisses it.
- `-[LCDController drawLargeType:]` @0x100006edb **[VERIFIED]**: a zero value
  shows the literal "0", otherwise the LCD's `stringValue`; the window frame is
  set to `contentRectForString:`, then `orderWindow:NSWindowAbove relativeTo:nil`,
  `makeKeyWindow`, `display`.
- `-[LCDController contentRectForString:]` @0x100007013 **[VERIFIED]**, constants
  @0x10000f648–0x10000f678 (0.5, 72, −100, −60, 200, −30, 60): the sample font
  is bold 72; the size is `min(200, (visW − 100 − 60) × 72 / sampleWidth)`
  computed in single precision; the window rect on the screen's `visibleFrame`
  is x = visX + visW/2 − textW/2 − 30, y = visY + visH/2 − textH/2,
  w = textW + 60, h = textH — centred on the **screen**, independent of the main
  window's position. The port's formula matches this exactly; on Wayland the
  compositor instead centres a transient window on its parent, so the port
  re-centres Large Type through the compositor IPC (`placeLargeTypeCentered`,
  verified live: with the main window parked at (100,100) the window lands at
  the screen centre, first open and reopen alike).
- Tape window: style mask 263, title and minimize button, no zoom. The text
  view has no font set, so it is Helvetica 12 **[INFERRED]**. Its visibility is
  stored under `PaperTapeVisibleDefaultsKey`; RPN under `RPNDefaultsKey`.

## Port status (`src/apps/darwin-apps/calculator/`)

| Area | Where | State |
|---|---|---|
| Decimal arithmetic, formatting | `Decimal`, `CalcDisplay` | Done, `calculator-engine` |
| Algebraic and RPN engine, tape text | `CalcEngine`, `TapeText` | Done, `calculator-engine` |
| Programmer engine and grammar | `ProgrammerEngine` | Done, `calculator-programmer-engine` |
| Metal, keys, LCD, fields | `Metal`, `KeyButton`, `LcdWidget` | Done, `calculator-widgets`; compared |
| Keys, frames, equivalents, tool tips | `BasicSciPanel`, `ProgrammerPanel` | Done, `calculator-widgets` |
| Modes, RPN, sizes, menus, settings | `CalculatorWindow` | Done, `calculator-widgets` |
| Tape, Large Type | `PaperTape`, `LargeType`, `CompositorPlace` | Done; both are placed through the compositor's IPC |
| Conversions | `ConversionData`, `ConversionSheet` | Done except the rate update |

**Compared with the reference:** Scientific mode, active, Aqua, 2x, value 42. Window and LCD have the same place and size, 2.3 % of the pixels differ by more than 30, and all of that is the antialiasing of text, which 10.9 draws slightly heavier. The other modes, RPN, pressed and disabled keys, the tape and Large Type were run and looked at; there is no reference for them.

Window sizes: Basic 218x283, Scientific 423x283, Programmer 360x360, Scientific with RPN 423x359, Basic with RPN 218x394 pt.

### Not ported or different

- Speech (Speak Button Pressed, Speak Result): grey, there is no voice.
- Currency update: grey. The original service is gone; rates are those of the
  installer (2012-11-16).
- Wayland ignores a client's own `move()`, so the tape and Large Type are
  placed through the compositor's IPC socket (`window-rules/list-views` +
  `configure-view`, `src/CompositorPlace.cpp`, the pattern of
  `src/apps/settings/compositor-call.cpp`): the tape 20 pt right of the main
  window with lower edges in line, matched by title and own pid only; Large
  Type centred on the screen's visible frame, matched as the own-pid transient
  toplevel of the expected size (the compositor would otherwise centre it on
  its parent).
- State restoration is ported (see "State restoration" below): a menu quit
  keeps the last value and the tape text for the next launch; a plain window
  close clears them. The conversion sheet still opens as a separate centered
  dialog instead of attaching to the window — sheet attachment is a
  compositor feature (no sheet support in `src/compositor/`), and the sheet's
  exact geometry has no reference.

### Open items

1. Without reference: inactive text colours, text on the lit segments, the
   conversion sheet as attached to the window, the 1x look on screen.
2. Button and pop-up frames of the sheet and the tape are reduced by the usual
   AppKit alignment insets **[INFERRED]**.
3. Currency names come from ICU **[INFERRED]**.
4. `data/conversions.json` was generated from the original's resource files.
   Whether it may stay in the repository under the zero-Apple-assets rule is
   undecided. The alternative is to generate it in theme-installer.
