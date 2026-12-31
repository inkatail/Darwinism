# RE_SPEC_DisplaysPane — System Preferences > Displays, OS X 10.9.5

Reverse-engineering spec for the Displays preference pane. Facts carry the
labels required by `AGENTS.md` §4: `[VERIFIED]` (observed in the shipped
artifact), `[INFERRED]` (deduced, uncertainty noted), `[UNKNOWN]`.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). All three tabs, both warnings, the countdown and the profile list are built and tested.

- Shown without effect: Gather Windows, mirroring, moving screens in Arrangement, color profiles (Wayfire has no color management), Calibrate…, AirPlay, Help.
- Not built: a window for each display (put off by the user), the composed picture for built-in Retina screens, "Show low resolution modes", overscan, the tabs Geometry, Info and Options.
- The countdown appears at once and not on the next load of the pane. Kept on purpose.
- The parent's title bar stays active under a sheet. The sheet's shadow is [INFERRED].

The full table is §7; the history of the work, with test evidence, is §9.

## 1. Artifacts (all outside git, in `/mnt/ziom2/re-workspace/mavericks/displays-rea/`)

Extracted from `Essentials.pkg` Payload (ascii cpio) of
`Install OS X Mavericks.app/Contents/SharedSupport/InstallESD.dmg` with
`cpio -idm "*Displays.prefPane*" "*MonitorPanels/...*"`.

| Artifact | Version | SHA-256 (x86_64 slice) |
|---|---|---|
| `System/Library/PreferencePanes/Displays.prefPane/Contents/MacOS/Displays` | 3.0 (Build 13A561) | `20a24f1755b872a62f76d747a67ee80faa12c212d32a08e177e8ccc61d61e972` (fat file `35d051ac…c8277f`) |
| `System/Library/MonitorPanels/Display.monitorPanel/Contents/MacOS/Display` | 4.1 | `f818ca6066f82837b2147cd3ffb348bf1dbf472738c20390972fa07334517ec2` |
| `.../Profile.monitorPanel/Contents/MacOS/Profile` | 4.0 | carved, see workspace |
| `.../Arrange.monitorPanel/Contents/MacOS/Arrange` | 4.0 | carved, see workspace |
| `.../AppleDisplay.monitorPanels/.../Brightness.monitorPanel/Contents/MacOS/Brightness` | 3.1 (350.2.7) | carved, see workspace |

All are universal (x86_64 + i386) Mach-O bundles; the x86_64 slices were
carved for analysis. Nibs are keyed archives (bplist00); dumps made with
`displays-rea/nibdump.py` (kept beside this spec's sources).

Reference screenshot: `/mnt/ziom2/re-workspace/mavericks-screenshots/10-9-Mavericks-System-Preferences-Displays.png`
(1564×1178, 2x Retina; MacBook with built-in Retina display, single display,
no Option key held).

## 2. Architecture [VERIFIED — Ghidra decompilation of Displays.x86_64]

- `DisplaysPref` (principal class of the prefPane, `NSMainNibFile=DisplaysPref`)
  owns one `MonitorPanelController` **per display**
  (`createWindowControllers` @0x5043). The controller of the display that has
  the menu bar (else the main display) is *main*: `setIsMain:mainWindow:` puts
  its view inside the System Preferences window (`setMainView:`) and retitles
  that window to the display's `titleName` (`updateWindowTitle` @0x43e3:
  `[window setTitle:[display titleName]]`, "Unknown" if the display is gone).
  Every other display gets its own window (the nib's `NSWindowTemplate`,
  668×410, titled "Display"), ordered front, titled with its display name.
- `MonitorPanelController` loads `MonitorPanelController.nib`, then
  `secondaryInit` @0x24f6 asks `DisplayPManager` for every family, picks per
  type the bundle whose principal class has the highest
  `+fidelityForDisplayID:` for this display, instantiates it
  (`initWithDisplayID:`, `setController:`, `setBundle:`, loads its `MPNib`),
  sorts panels (`sortUsingFunction:context:`) and builds one `NSTabViewItem`
  per family (`layoutPanel:` @0x2e84).
- Tab families and their order [VERIFIED — `allFamiliesInOrder` @0x2b84 moves
  pref, colr, geom, arrn, disp to the front in that sequence, so the final
  order is]: **disp, arrn, geom, colr, pref**. Tab labels come from
  `Displays.prefPane/English.lproj/Localizable.strings`:
  `disp`="Display", `arrn`="Arrangement", `geom`="Geometry", `colr`="Color",
  `pref`="Options", `info`="Info".
- Monitor panel registry [VERIFIED — each bundle's `Info.plist` `MP*` keys]:

  | Panel bundle | MPFamily | MPType | MPMajorOrder | MPMinorOrder | MPNib | Principal class |
  ||---|---|---|---|---|---|---|
  | Display.monitorPanel | disp | dspm | 200 | 100 | Display | `Display` |
  | AppleDisplay…/Brightness.monitorPanel | disp | brgt | 500 | 500 | BrightnessPanel | `BrightnessPanel` |
  | Profile.monitorPanel | colr | prof | 500 | 500 | ProfilePanel | `ProfilePanel` |
  | Arrange.monitorPanel | arrn | arrn | 150 | 100 | Arrange | `ArrangePanel` |
  | AppleDisplay…/PowerMode.monitorPanel | pref | pmdp | 100 | 100 | ExtendedPowerModePanel | `PowerModePanel` |
  | AppleDisplay…/ExtendedTouchSwitch.monitorPanel | pref | etsw | 200 | 100 | BrightnessTouchSwitchPanel | `ExtendedTouchSwitchPanel` |
  | AppleDisplay…/Authorization.monitorPanel | pref | auth | 1000 | 100 | AuthorizationPanel | `AuthorizationPanel` |

- Fidelity (whether a panel appears on a given display's window)
  [VERIFIED — decompiled `+fidelityForDisplayID:`]:
  - `Display`: always 0x208 → the Display tab is on every window.
  - `ProfilePanel`: always 500 → the Color tab is on every window.
  - `ArrangePanel`: 500 only when **more than one display** is attached, this
    display **has the menu bar**, and it is **not forced to mirror** → the
    Arrangement tab appears only on the main display's window, only with
    several displays.
  - `BrightnessPanel`: 1000 when `DisplayServicesCanChangeBrightness`,
    0x44c (1100) when additionally `DisplayServicesHasAmbientLightCompensation`,
    else 0 → no brightness UI on displays without software brightness.
- `layoutPanel:` stacks a family's panel views inside the tab item view,
  grouped by `majorOrder` (same majorOrder shares a row), 12 pt between
  rows, views get autoresizing mask 10; panels of type `brgt` (0x62726774)
  are skipped there — the Display panel places brightness itself
  (`placeBrightness:`). The tab item view takes the tab view's contentRect
  minus 24 pt of height; the window height follows the tallest tab
  (`setTabViewContentHeight:`).

## 3. Main window layout [VERIFIED — MonitorPanelController.nib]

Window "Display": content 668×410, style mask 1 (titled). Content view
668×410, subviews (Cocoa coordinates, origin bottom-left):

| Outlet | Class | Frame | Contents |
|---|---|---|---|
| `_tabView` | NSTabView (custom view in nib) | {{20, 82}, {628, 313}} | tabs added in code |
| `_airPlayOptionsView` | NSView | {{20, 49}, {628, 30}} | AirPlay row |
| `_showMirrorMenuCheckbox` | NSButton (switch) | {{18, 22}, {372, 18}} | "Show mirroring options in the menu bar when available" |
| `_gatherWindowsButton` | NSButton | {{479, 13}, {142, 32}} | "Gather Windows" |
| `_helpButton` | NSButton | {{625, 17}, {25, 25}} | "?" (action `a_showHelp:`) |

AirPlay row (`_airPlayOptionsView`, 628×30) contains:
- NSTextField "AirPlay Display:" {{−1, 7}, {102, 17}} (13 pt Lucida Grande UI),
- NSPopUpButton {{104, 1}, {222, 26}} (`_airPlayDevicePopup`) whose menu has
  "Off" (tag −1, state 1) and "No Devices Detected" (tag −2, disabled),
- NSButton "Overscan correction" {{339, 6}, {148, 18}} (`_overscanCheckbox`,
  action `overscanCheckboxHit:`).

Actions wired in the nib: `airPlayDeviceSelected:`, `overscanCheckboxHit:`,
`a_gatherWindows:`, `a_toggleShowMirrorMenu:`, `a_showHelp:`; tab view
delegate = the controller.

**AirPlay row visibility** [VERIFIED — `initWithDisplayID:preference:`
@0x1867]: `_showAirplay` = main display AND `_HasAirPlayScreenHardwareEncoder()`.
Otherwise `_airPlayOptionsView` is removed from the superview and the tab view
and window grow by its height (30 pt). *Project decision (user, 2026-12-30):
Darwinism shows the row as on the reference screenshot; the popup offers "Off"
(selected) and disabled "No Devices Detected", since there is no AirPlay stack
on Linux. The original's hardware rule is recorded here for later refinement.*

**Gather Windows / Detect Displays** [VERIFIED — `showHideGatherWindows`
@0x64e0, `createWindowControllers`, option-key monitor block @0x6a4b,
`a_gatherWindows:` @0x7bd6]:
- `setGatherWindowsHidden:` count<2 → the button is hidden with fewer than two
  displays.
- A local event monitor (flagsChanged, mask 0x1000) watches the Option key
  (modifierFlags bit 19). While Option is down the button is shown even if
  hidden, its title swaps between "Gather Windows" and "Detect Displays"
  (both titles captured in `initWithDisplayID:`; "Detect Displays" =
  localized `DETECT_DISPLAYS`), and its action becomes `a_detectDisplays:`
  instead of gathering.
- `a_detectDisplays:` @0x7c3d calls `IOServiceRequestProbe` on every display
  service (kernel re-probe) and logs `com.apple.extendeddisplays.detectDisplays`.
- `a_gatherWindows:` (Option up) calls `-[DisplaysPref moveWindowsTo:]`.

**Mirror menu checkbox** [VERIFIED — nib + `a_toggleShowMirrorMenu:`
@0x7ce0 / `updateMenuExtraState:` @0x7dda]: present only on the main
display's window (`initWithDisplayID:` removes it otherwise); toggles the
displays menu extra ("Show mirroring options in the menu bar when available").

## 4. Display tab [VERIFIED — Display.nib + decompiled Display.x86_64]

Panel view (`_view`) 609×586. Subviews (design-time frames; `finishSetup:`
@0x40b7 re-stacks the visible groups from the top, 16 pt first offset, each
group's height accumulated downward; groups keep x=223, width 386):

| Outlet | Frame (nib) | Contents |
|---|---|---|
| `_mirrorMasterGroup` | {{223, 555}, {386, 31}} | "Optimize for:" label {{-3, 11}, {108, 17}} + popup {{109, 5}, {252, 26}} — only when mirrored |
| `_bestForGroup` | {{223, 514}, {386, 42}} | "Resolution:" label {{-3, 23}, {108, 17}} right-aligned + NSMatrix radios {{110, 2}, {266, 38}}: "Best for display" / "Scaled" (action `bestForRadioHit:`) |
| `_retinaGroup` | {{223, 386}, {386, 129}} | 5 `ResolutionButton`s (50×50, tags 1–5, x=18…270, y=23) in a `ResolutionRadioButtonGroup`, "Larger Text"/"More Space" labels, fade line; the Scaled picker for Retina |
| `_tableGroup` | {{223, 258}, {386, 129}} | "Resolution:" label + NSTableView in NSScrollView (`_resolutionTable`, `_tableScroller`) — the resolution list for non-Retina displays |
| `_lowResModesGroup` | {{223, 232}, {386, 27}} | checkbox "Show low resolution modes" {{129, 2}, {194, 18}} (`showLowResHit:`) |
| `_brightnessGroup` | {{223, 170}, {386, 63}} | "Brightness:" label {{-3, 38}, {108, 17}} + slider {{114, 35}, {246, 21}} (0…1, action `underscanSliderHit:` in nib — wired to brightness in code) + checkbox "Automatically adjust brightness" {{114, 13}, {277, 18}} |
| `_refreshGroup` | {{223, 140}, {386, 31}} | "Refresh Rate:" label + popup (`refreshHit:`); shown only when the display `hasMultipleRates` |
| `_rotateGroup` | {{223, 110}, {386, 31}} | "Rotation:" label + popup (`rotateHit:`); shown only when `canChangeOrientation` (and not AirPlay, etc.) |
| `_videoBestGroup` | {{223, 84}, {386, 27}} | "Best for video" checkbox; only when `supportsBestForVideoMode` |
| `_underscanGroup` | {{223, 26}, {386, 59}} | underscan slider + labels; only for TV/projector with `supportsUnderscan` |
| `_overscanGroup` | {{223, 0}, {386, 27}} | overscan checkbox; only for TV/projector with `supportsOverscan` |
| `_displayImage` | {{8, 311}, {226, 226}} | the display's picture (NSImageView, scale 3 = proportion) |
| `_looksLikeLabel` | {{21, 286}, {201, 17}} | "Looks like %@ × %@" (11 pt, disabled color) |

Also in the nib: `_4KGroup` (386×129, five buttons + "Using a scaled
resolution may affect performance." warning), `_mini4KGroup`,
`_miniRetinaGroup` ("Best (Retina)" bold label) — swapped in by
`finishSetup:` for 4K / small-built-in-Retina machines
(`MPDisplayMgr hasSmallBuiltinRetina`, userModes count 5 → 4K group, 4 →
mini 4K).

Stacking order in `finishSetup:` (top → bottom): mirrorMaster, bestFor,
retina/table, lowResModes, brightness, refresh, rotate, videoBest,
underscan/overscan; then `setDisplayPicture` and the image + looks-like label
are placed bottom-left; the panel view's height becomes
max(accumulated, image + label + 20). Mirrored displays show
`_mirrorMasterGroup` instead of the resolution radios (Retina/Ivy Bridge:
label hidden, radios kept).

Strings [VERIFIED — Display.monitorPanel English.lproj/Localizable.strings]:
`BestForFormat`="Best for %@", `BestForInternal`="Best for Built-in Display",
`BestForRetina`="Best for Built-in Retina Display",
`ResolutionString`="%@ × %@", `BlackScreenWarning`="If your display becomes
black, wait 15 seconds or press the Return key to return the display's
settings to what they are now.", `ModeChangeTitle`="About to change the
display mode…", `CountdownString`="Will automatically revert in %@ second.",
`CountdownsString`="Will automatically revert in %@ seconds.",
`ResolutionWarning`="When using this scaled resolution, some applications may
not fit entirely on screen.", `ResolutionWarningTitle`="Are you sure you want
to switch to this scaled resolution?", `DepthWarning`="Some software may not
display correctly with fewer than millions of colors."

### Mode change confirmation [VERIFIED — ConfirmationPanel.nib + decompiled methods, CORRECTED 2026-12-31 Round 5]

**The flow, corrected after full disassembly of `setDisplayResolution:`
@0x8d79, `confirmNewMode` @0x8f0e, `_setupDone:` @0x68c6 and
`displayDidReconfigure` @0x8320** (an earlier draft of this section had the
countdown sheet appearing directly on list click — that was wrong):

- **List click / refresh popup** → `selectResolutionAtIndex:` @0x7c09 /
  `refreshHit:`: if the mode is the current one, return. If the mode is
  **not** marked safe (neither the ioModeInfoFlags safe bit nor
  `isModeMarkedSafelyVisited:`), **alert #1** appears first:
  `NSBeginAlertSheet` with title `ModeChangeTitle` ("About to change the
  display mode…"), default button "OK", alternate "Cancel", message
  `BlackScreenWarning` ("If your display becomes black, wait 15 seconds or
  press the Return key to return the display's settings to what they are
  now."). Cancel/Escape applies nothing.
- On OK (or when the mode **is** marked safe): a width/height check —
  thresholds **1024×720, swapped for 90/270 rotation**; width < min OR
  height < min → **alert #2** (`NSBeginAlertSheet`, title
  `ResolutionWarningTitle` = "Are you sure you want to switch to this scaled
  resolution?", message `ResolutionWarning` = "When using this scaled
  resolution, some applications may not fit entirely on screen.", OK/Cancel).
  Big enough modes apply **silently**.
- Both alerts' `didEnd` → `setDisplayResolution:returnCode:contextInfo:`
  @0x8d79: returnCode 1 (OK) or 1000 (0x3e8) → apply path @0x8df1 (reads
  contextInfo keys 'MPDisplay' 0x10c80, 'TargetMode' 0x10ca0,
  'ConfirmModeChange' 0x10f20; `storePersistentObject:forKey:` @0x10118;
  `isMirrored` @0x10130 → `isMirrorMaster` @0x10310 → `setMirrorMode:`
  @0x105d8 or `setMode:` @0x10638). Any other returnCode → @0x8ea5
  `synchNativeMode` @0x10410 + `synchUIWithCurrentMode:YES` @0x10418 (revert
  UI). contextInfo == nil forces returnCode 1001 (0x3e9, the revert path).
- **The ConfirmationPanel countdown sheet is reached ONLY from `_setupDone:`
  @0x68c6** (deferred via `performSelector:withObject:afterDelay:0` after
  every nib load): it reads `persistentObjectForKey:'ConfirmModeChange'`
  (cfstring 0x10f20) → `confirmNewMode` @0x8f0e → `handleSafeModeSwitch:`
  @0x8fce → `beginSheet:completionHandler:`. `displayDidReconfigure`
  @0x8320 just calls `synchNativeMode` + `synchUIWithCurrentMode:NO` — NO
  sheet, NO pane reload. **On real Mavericks the countdown therefore appears
  on the NEXT pane load, not immediately after OK.** Darwinism shows it
  immediately after apply — a deliberate practical adaptation [INFERRED],
  supported by the BlackScreenWarning text ("wait 15 seconds or press
  Return") which implies the countdown runs while the new mode is live.
- `confirmNewMode` @0x8f0e: `currentMode` @0x10148 → `isSafeMode` @0x10478
  → `modeNumber` @0x10470 → `isModeMarkedSafelyVisited:` @0x105b0. If safe
  or marked, the mode is written to prefs directly; otherwise
  `handleSafeModeSwitch:` runs the confirmation.
- The confirmation window (ConfirmationPanel.nib): NSPanel 390×158, style mask
  65 = NSTitledWindowMask (1) | **NSDocModalWindowMask (64)** — a document-modal
  panel AppKit presents as a sheet (`sheetParent`, `endSheet:returnCode:`);
  NSUtilityWindowMask is 1<<4 = 16 and is NOT set. Contents: title "Confirm new
  display setting" {{18, 121}, {195, 17}} (.LucidaGrandeUI-Bold **13 pt** →
  top-origin y=20); body "Click Confirm to use the new display setting.
  Click Revert to revert to the previous display setting." {{18, 87}, {354, 26}}
  (.LucidaGrandeUI **10 pt**, wraps at 350 → top-origin y=45); countdown field
  {{18, 63}, {354, 17}} (**10 pt** → top-origin y=78); buttons "Revert"
  {{192, 13}, {92, 32}} (action `confirmationCancel:` → sheet code 0, Return key
  equivalent → top-origin (192,113)) and "Confirm" {{284, 13}, {92, 32}}
  (`confirmationOK:` → code 1 → top-origin (284,113)).
- `timeOut:` @0x9580 ticks the countdown (`_confirmationSecs`, from 15):
  text = CountdownString (singular, <2) / CountdownsString with a localized
  number; at <1 the sheet ends with code −1000 (revert). *Return reverts*
  per BlackScreenWarning.
- **No icon in the countdown sheet** [VERIFIED — ConfirmationPanel.nib
  bplist class counts: NSImageView=0, NSImage=0, NSImageCell=0,
  NSBitmapImageRep=0]. **NSBeginAlertSheet alerts DO show the presenting
  application's icon** at the left of the texts (AppKit behavior); the
  theme's System Preferences icon (`preferences-system`) is that icon here.

## 5. Color tab [VERIFIED — ProfilePanel.nib + Profile.monitorPanel REA]

Panel view 600×277: "Display profile:" label {{8, 243}, {306, 17}};
NSScrollView with NSTableView {{11, 45}, {300, 192}} (one column `profile`,
width 295, no header, rows sized by `tableView:heightOfRow:`); right column of
156×32 buttons at x=424: "Open Profile" (top y=36), "Delete Profile" (69),
"Calibrate…" (102), "Projector…" (135, shown only for projector displays with
the AmbientDisplay framework); checkbox "Show profiles for this display only"
{{9, 21}, {236, 18}} (`filterCheckboxHit:`). Actions: `calibrateHit:`,
`projectorHit:`, `openHit:`, `deleteHit:` (with `deleteSheetDidEnd:code:info:`).

Full behavioral REA (list source, names, current profile, selection-applies,
delete flow, filter criterion and persistence, row heights, initial state) is
in `/mnt/ziom2/re-workspace/displays-pane/color-rea-findings.md`; the facts
implemented in this round:

- List = installed profiles of class 'mntr' in 'RGB ' (`ColorSyncIterateInstalledProfiles`);
  row name = the ICC description tag (`ColorSyncProfileCopyDescriptionString`),
  tooltip = the tilde-abbreviated file path; current row marked only by selection.
- Clicking a row applies the profile immediately (`makeProfileForDisplay:` →
  `ColorSyncDeviceSetCustomProfiles`); no Apply button.
- Delete acts on the profile currently applied to the display, only when its
  file's realpath is under the user's home and writable; confirmation =
  `NSBeginAlertSheet` (verified import `_NSBeginAlertSheet` at the `deleteHit:`
  call @0x4469; AppKit 10.9.5's own prologue maps arg2/arg3/arg4 to the
  first/second/third buttons and arg5 to the docWindow) with title
  "Are you sure you want to delete the profile “%@”?", buttons Delete/Cancel,
  informative text "This action can't be undone."; deletion = file removal plus
  unassignment; failure shows a second alert sheet ("The profile “%@”
  couldn't be deleted.").
- **Keys vs displayed values** [VERIFIED — Profile.monitorPanel
  English.lproj/Localizable.strings]: the binary's cstring keys use straight
  quotes ("Are you sure you want to delete the profile '%@'?", "This action
  cannot be undone.", "The profile '%@' could not be deleted.") but are
  looked up with `localizedStringForKey:value:table:` (fallback value ""),
  and the English .strings VALUES are what displays: curly quotes “%@”,
  "This action can't be undone.", "The profile “%@” couldn't be deleted."
  The look tomls and code fallbacks carry the displayed values; any other
  word source must match them too.
- **Default button = Delete** [VERIFIED — `deleteHit:` passes localized
  "Delete" as arg2 (first button) and "Cancel" as arg3; AppKit's
  `buildAlertStyle:title:message:first:second:third:oldStyle:args:` takes
  them in that order; `deleteSheetDidEnd:code:info:` @0x4096 deletes iff
  code == 1 == NSAlertDefaultReturn]. So Return activates Delete and deletes
  the profile; Cancel/Escape does not. Delete sits rightmost, as Aqua
  places the default button.
- Filter criterion = the profile's 'mmod' tag against the display's
  vendor/product/serial (zero = wildcard) OR membership in the device's
  factory/custom lists; persisted per display in `com.apple.preference.displays2`.
  List construction splits matching/other around a literal empty-string
  separator row (3pt, drawn as a 1px gridColor line); with the filter on,
  non-matching profiles not in the device lists are hidden.
- Row height is font-based (`cellSize.height`); separator rows 3.0.
- Calibrate… scans `Library/ColorSync/Calibrators` for `CSDisplayCalibrator`
  apps and launches via LaunchServices; Projector… dlopens AmbientDisplay.

## 6. Arrangement tab [VERIFIED — Arrange.nib]

Panel view 585×321: `DisplayProxy` custom view {{6, 48}, {574, 224}} (the
drag area; `DisplayProxy` draws display rectangles, `mouseDown:` /
`selectDisplay:` / `slamDisplayConfiguration` drag them and the menu bar);
"Mirror Displays" checkbox {{4, 21}, {118, 18}} (`mirrorSwitchHit:`,
`mirrorState:`); 11 pt note {{3, 276}, {594, 30}}: "To rearrange the
displays, drag them to the desired position.\nTo relocate the menu bar, drag
it to a different display."

## 7. Gap table — original vs current Darwinism (updated after the 1:1 rebuild)

| Original (10.9.5) | Evidence | Current code | Status |
|---|---|---|---|
| Window retitled to the display's name ("Unknown" if gone) | §2 | `display-pane.cpp` `window()->setWindowTitle(title)` | done [VERIFIED — captures show "Headless output 1"] |
| One window per display, main display's panel inside the System Preferences window | §2 | single window for all screens | deferred (user decision: next round) |
| Tabs Display/Arrangement/Color as a centered segmented strip overlapping the tab border | §2, §3 | tab strip in `display-pane.cpp` | done [VERIFIED visually, 1- and 2-screen captures] |
| Display tab: picture + looks-like, resolution list, brightness, refresh, rotation, stacked per `finishSetup:` | §4 | `display-pane.cpp` + shared `pane-parts.cpp` | done; picture wired through the theme (`[settings.display]`, §10) with the EDID vendor/product → global fallback chain; brightness only with backlight hardware |
| Resolution list (non-Retina table) with the current mode selected | §4 | `QListWidget`, modes sorted by pixels descending | done [VERIFIED — d11/d12 captures, blue selection row] |
| Confirmation sheet 390×158: Revert {{192,13},{92,32}} left, Confirm {{284,13},{92,32}} right, 13 pt bold title, 10 pt body/countdown, 15 s countdown, Return/Escape revert, safe-mode memory | §4 | `ConfirmSheet` (`confirm-sheet.cpp`) via `DisplayModes::keepAsked` + `chooseMode` | done [VERIFIED — d18 stages A–E and the 2026-12-31 harness: in-window sheet overlay, no separate toplevel, nib-exact field geometry and fonts; parent title bar stays active and content undimmed (compositor-level sheet support open); slide on AppKit's `animationResizeTime` — min(0.35, 181·ln(d/100+1)/750) s on the sin²(tπ/2) curve = `QEasingCurve::InOutSine`, 229 ms for the 158 pt panel, docs/re/APPKIT_FACTS.md "Animation of windows and sheets" [VERIFIED from AppKit assembly; no metal 1.5× factor: plain panel, narrower than its window]] |
| Mode-change warning alert #1 (NSBeginAlertSheet, "About to change the display mode…" + BlackScreenWarning, OK/Cancel, app icon) BEFORE applying an unmarked mode; Cancel applies nothing | §4 (Round 5 REA) | `DisplayModes::warningAsked(host, false)` via shared `AlertSheet` (`confirm-sheet.cpp`) | done 2026-12-31 [VERIFIED — scale-1 and 2x captures `v1`/`x1`: gear icon left, bold title, body, Cancel+OK (OK blue/default rightmost); OK applies, Cancel/Escape applies nothing] |
| Scaled-resolution warning alert #2 (NSBeginAlertSheet, ResolutionWarningTitle + ResolutionWarning, OK/Cancel) for marked-safe modes under 1024×720 (swapped on 90/270 rotation) | §4 (Round 5 REA) | `DisplayModes::warningAsked(host, true)`; thresholds in `modeChangeAction()` | done 2026-12-31 [VERIFIED — unit test `tests/test_display_modes.cpp` pins all threshold/rotation/marked combinations] |
| Marked-safe big modes apply silently (no dialog) | §4 (Round 5 REA) | `ModeChangeAction::ApplySilently` path in `chooseMode` | done 2026-12-31 [VERIFIED — unit test + code path] |
| Countdown sheet appears on NEXT pane load (via `_setupDone:` reading the pending ConfirmModeChange pref), not immediately after OK | §4 (Round 5 REA) | Darwinism shows it immediately after apply | **divergence kept** [INFERRED — practical adaptation; BlackScreenWarning implies the countdown runs while the new mode is live; strict 1:1 would defer to next pane load] |
| Built-in Retina/4K picture = composed resolution preview (board TIFF + desktop picture + menu bar/document/Dock overlays) | §10 | reserve left empty on built-in HiDPI (`showPicture()` `hidden` rule) | open — needs board-id detection, Models tiffs + preview rects in the theme, and the composition; generic artwork must not be substituted |
| A kept mode becomes the current one; the list selection follows it | §4 | `chooseMode` updates the cached `ModedScreen::current` on keep | done [VERIFIED — d12: highlight moved row 0 → 1 → 2 across keeps] |
| AirPlay row: "Off" + disabled "No Devices Detected" | §3 | bottom row + popup menu | done, static (user decision: always shown; no AirPlay stack on Linux) |
| "Show mirroring options in the menu bar when available" checkbox, main window only | §3 | checkbox → `[display] mirror_menu` | done [VERIFIED — writes config] |
| Gather Windows ⇄ Detect Displays while Option is held | §3 | Option watched via a qApp event filter; button title/action swap | UI done [VERIFIED — 2-screen capture]; Gather Windows backend inert, Detect Displays re-probes DRM (documented in §9) |
| Help "?" button | §3 | shared `HelpButton` from `nib-controls.hpp` | done; logs a warning when no help URL is configured |
| Color tab: profile list (description-tag names, separator groups, font-based row heights), selection applies, current profile appended when missing, filter checkbox, Delete alert sheet (Delete = default button, Return deletes; displayed .strings values; auto-sized to the title; app icon via shared `AlertSheet`), Open/Calibrate/Projector | §5 | `display-pane.cpp` + `icc-profile.cpp` + shared `AlertSheet` (`confirm-sheet.cpp`) | done [VERIFIED — d19 ALL PASS: rows parsed from real colord ICCs + synthetic profiles, click applies to config, filter 10→1 rows, appended current profile survives filtering, delete removes file + unassigns; Round 6: shared-AlertSheet delete flow re-verified at scale 1 and 2 (`c*`/`y*` captures, ALL PASS): gear icon, bold title, message, Cancel+Delete (Delete blue/default), file removed + unassigned]; assignment kept in config — applying ICC to the screen needs compositor support (open); colord backend and device factory/custom lists open; Calibrate…/Projector… inert/hidden |
| Arrangement tab: display proxies + "Mirror Displays" | §6 | tab with proxies + checkbox → `[display] mirror_displays` | UI done [VERIFIED — 2-screen capture, checkbox writes config]; proxy dragging and mirroring backend inert |
| Detect Displays = `IOServiceRequestProbe` kernel re-probe | §3 | not implemented | open |
| "Show low resolution modes", "Best for video", overscan/underscan, Geometry/Info/Options tabs, 4K/mini-Retina groups | §2, §4 | not implemented | open (hardware-conditional in the original; none apply to the test outputs) |
| Confirmation sheet chrome: an Aqua panel that merges into the parent's title bar, Revert as the glowing default button (Return) | §4 nib (style mask 65, Return key equivalent on Revert); rim contract docs/themes/window-frame.md, `[dialog]`/`[menu]` contracts docs/themes/menus-and-dialogs.md | `ConfirmSheet` (`confirm-sheet.cpp`) paints the body in `[controls] window_color` with the `[window.frame]` bottom corner radius, strokes the `[window.frame] rim` as one hairline just outside the edge in its per-edge colours (beside/below; none above), reuses `[menu].shadow` for the drop shadow ([INFERRED] — no sheet shadow was measured), and paints the buttons itself from the `[dialog] button*` fills so Revert keeps the default glow Kvantum cannot draw | done 2026-12-31 [VERIFIED — pixel probes at scale 1 and 2 in `/mnt/ziom2/re-workspace/confirm-sheet/` (`v1-sheet.png`, `x1-sheet.png`): side hairline value 122, bottom 111, 2 physical px wide at 2x, shadow core 165 for the 10 px offset then a fade reaching the pane background exactly at offset+blur (14 px), body #ededed over pane #e5e5e5, no line above the panel; `@2x` button artwork loaded via `settings_toolbar::picture()`] |
| The UI scale does not flip when a resolution mode changes (on a Retina panel macOS keeps the 2x UI across its scaled modes) | [INFERRED — macOS behavior; not covered by the nib or decompiled methods] | `screen_scale()` now uses the panel's own dpi only, so a mode change never flips the auto scale | done 2026-12-31 [VERIFIED — `TestScreenScale` pins native/stretched/explicit cases]; the underlying propagation bug (a running Qt app keeps its old buffer scale across an output scale change) is NOT fixed and stays reachable through an explicit `[display] scale` change — see the note below |

### Confirmation-sheet scaling investigation (2026-12-31)

Reproduced headlessly in `/mnt/ziom2/re-workspace/confirm-sheet/` (isolated
Wayfire, settings app from `build/`, output scale flipped by config reload
while the sheet was up). Captures `s1-sheet-scale1.png` (scale 1) and
`s2-sheet-scale2.png` (scale 2, same 1600x1000 mode):

- The sheet panel measures 390x158 physical px at scale 1 and 780x316 at
  scale 2 — but the scale-2 capture is a **pixel-exact 2x nearest-neighbor
  upscale** of the scale-1 rendering (mean abs diff 0.0 over the title
  region against a PIL NEAREST upscale; bilinear/bicubic do not match).
  The countdown text had advanced (14 → 11 s), so the app was repainting —
  only damaged regions, still at the old buffer scale.
- Conclusion: on an output scale change the Qt app does not adopt the new
  scale; wayfire upscales the stale buffer with nearest-neighbor filtering.
  The window and sheet visibly keep the previous resolution's size
  (blocky doubled or halved) — the reported bug. An earlier visual read of
  these captures as "rescales correctly" was wrong.
- Secondary, also reproduced: wayfire never resizes or re-clamps the window
  when the logical screen shrinks, so the window can hang off-screen and
  the sheet's Confirm button can be cut off at the screen edge.
- Auto scale cannot be exercised headlessly as-is: `connected_screens()`
  reads `/sys/class/drm` EDID, which a headless output does not have, so
  `auto` always yields scale 1 there; the flip was driven by editing the
  output's `scale` in the wayfire config directly.
- **Fix (2026-12-31): the trigger removed.** `screen_scale()` no longer
  multiplies the dpi by chosen/native width; auto scale depends on the
  panel's own density alone, as on macOS, so picking a mode never flips the
  output scale mid-session. The propagation bug itself (a running Qt app
  keeps its old buffer scale across an output scale change, and wayfire
  nearest-neighbor-scales the stale buffer) is unfixed and still reachable
  through an explicit `[display] scale` change while a program runs; which
  side fails to propagate the new scale (wayfire surface scale events vs
  Qt) remains UNKNOWN. The off-screen window issue above is also open.

## 8. Linux mapping decisions (slice 1, 2026-12-30)

- Modes/refresh: compositor IPC `screen-modes/list` (existing
  `src/compositor/screen-modes/`), written as `[display] screens.NAME.mode`
  and applied with `darwinism-reconfigure` (existing flow).
- Scale ("Best for display" / "Scaled"): existing `[display] screens.NAME.scale`
  stops; "Best for display" = `auto`.
- Rotation: `[display] screens.NAME.transform` (existing config key read by
  `make_wayfire_config.py`).
- Brightness: `/sys/class/backlight` + logind `SetBrightness` (existing code);
  "Automatically adjust brightness" only when an ambient light sensor exists
  (`/sys/bus/iio`), mirroring the original's capability rule.
- Detect Displays: force a DRM re-probe by reading
  `/sys/class/drm/card*-*/status`, then re-read screens.
- AirPlay row: shown per user decision; popup static (Off / No Devices
  Detected disabled).
- Display picture: no Apple artwork may be committed; the picture comes from
  `theme-installer` (Sea Lion updates revision 65, `[settings.display]` keys,
  §10) with the EDID vendor/product → vendor → global fallback chain; themes
  imported before that revision keep the empty reserve until re-imported.
  Built-in Retina/4K composed previews are open (§10).
- Color tab: list, names, grouping, filter and delete flow are implemented
  (§5); profile *assignment* is config-only (compositor ICC support open),
  and a colord backend plus the device factory/custom profile lists are open
  items. Arrangement drag proxies, mirroring, Gather Windows and
  secondary-display windows remain open for later rounds.

## 9. Implementation and verification log (1:1 rebuild)

### Word audit against the nibs [VERIFIED]

Every user-visible string was checked against the nib dumps and
`.strings` files; the code fallbacks and the look files
(`looks/sea-lion/sea-lion.toml`, `looks/mojave/mojave.toml`) now carry:
"AirPlay Display:", "Off", "No Devices Detected" (disabled menu item,
tag −2), "Gather Windows", "Detect Displays", "Show mirroring options in
the menu bar when available", "Mirror Displays", the two-line arrangement
note, "Resolution:", "Refresh Rate:", "Rotation:", rotation items
"Standard"/"90°/180°/270°" (tags 0/90/180/270), "Brightness:",
"Automatically adjust brightness", "Best for display", "Scaled",
"Looks like %@ × %@", "Display profile:", "Show profiles for this display
only", "Calibrate…", tab names Display/Arrangement/Color, "Unknown", the
confirmation sheet strings (title, body with its double space, "Revert",
"Confirm", "Will automatically revert in %1 second(s).") and the
delete-profile strings. For the delete strings the binary's cstring KEYS
(straight quotes, "cannot") differ from the displayed English .strings
VALUES (curly quotes “%1”, "can't") — the look tomls, plain.toml and the
code fallbacks all carry the displayed values (§5). Fixes applied during the audit:
`display_resolution` was "Display mode:" → "Resolution:" (Display.nib
#187); dead `display_keep*` keys (not present in any 10.9 nib, read by no
code) were replaced with the live nib-verified keys
(`display_confirm_title/body/button`, `display_revert_button`,
`display_countdown`, `display_countdown_one`).

### Fixes made during verification

- **Confirmation sheet button order.** `QDialogButtonBox` reorders buttons
  per platform style and put Confirm left of Revert; the nib has Revert at
  {{192,13},{92,32}} and Confirm at {{284,13},{92,32}}. Replaced with an
  explicit `QHBoxLayout` (spacing 0, two fixed 92×32 buttons, right margin
  14) — the rendered positions now match the nib exactly [VERIFIED —
  capture `d12-b-sheet-zoom.png`, label centers at sheet-x 238/330].
- **Kept mode not becoming current.** `DisplayModes` cached each screen's
  `current` only from the compositor's `screen-modes/list` answer, so after
  a confirmed change the resolution list kept its selection on the old
  mode. `chooseMode` now updates the cached `current` on both keep paths
  (preferred/safe and confirmed); the revert path leaves it untouched
  [VERIFIED — d12: selection highlight followed row 0 → 1 → 2].
- **ODR violation crash.** A file-local `HelpButton` class in
  `display-pane.cpp` collided with the shared `HelpButton` in
  `nib-controls.cpp` (same mangled `paintEvent` symbol) and segfaulted;
  the local class was deleted and the shared one is used
  (`general-pane.cpp` pattern).
- **VRR popup restored.** The 1:1 rebuild had dropped the "Variable
  refresh rate:" popup — a Darwinism extension (VRR did not exist in
  10.9, so it has no nib position) that writes
  `[display.screens.NAME] vrr` and is documented in
  `docs/configuration.md`. Re-added below Rotation, shown only when the
  compositor reports `vrr_supported`, and refreshed from the `changed` /
  `modeKept` handlers (the first `pick()` runs before the async
  `screen-modes/list` answer arrives). Verified with the fake compositor
  reporting VRR support (driver `d16.py`, `FAKE_VRR=1`): "Off" removes
  the key, "For full-screen games" writes `games`, "Always" writes
  `always`. Its label is wider than the standard 108 px column labels,
  so its box grows leftwards from the same right edge; on a VRR-capable
  screen with picture artwork installed the long label may graze the
  picture reserve's right edge (cosmetic, extension row only).

### Verified interaction chain (headless session, fake compositor)

Harness: `/mnt/ziom2/re-workspace/displays-pane/run3.sh` + `fake_compositor.py`
(a UNIX-socket server speaking the `compositor-call.cpp` protocol; it
offers fabricated modes for HEADLESS-1 and derives the "current" mode from
`plain.json`, simulating the reconfigure chain). Driver `d12.py`, all
checks PASS:

- **A** pick 1280×800 → config `mode` written immediately → sheet appears →
  click Revert → `mode` removed, `safe_modes` empty.
- **B** pick 1280×800 → sheet → click Confirm → mode kept, `safe_modes`
  gains `1280x800@60000`.
- **C** pick 1024×768 → sheet → Return → sheet closes, mode reverted to
  `1280x800@60000`, `safe_modes` unchanged (Return activates the default
  Revert button, as the original's BlackScreenWarning promises).
- **D** pick 1024×768 → sheet → Confirm → both modes in `safe_modes`.
- **E** pick the safe 1280×800 (not current) → **no sheet**, mode applied
  directly (safe-mode skip).

Also verified in earlier captures: tab switching, rotation popup
(Standard ticked; choosing 90° writes `transform` and runs
`darwinism-reconfigure`), AirPlay popup (Off ticked, "No Devices
Detected" grayed), 2-screen Arrangement tab with proxies and Mirror
Displays checkbox (writes `mirror_displays`), Option-key swap of
Gather Windows → Detect Displays, arrangement note rendering.

### Harness note (not a product bug)

`stipc/feed_key` parses key names with
`libevdev_event_code_from_name(EV_KEY, …)`, i.e. kernel
`input-event-codes.h` names: Return is **KEY_ENTER** (28) and Escape is
**KEY_ESC** (1); `KEY_RETURN`/`KEY_ESCAPE` do not exist and fail silently.
Early "Return does not revert" results were this harness bug, not a pane
bug [VERIFIED — ctypes probe of libevdev + key-event debug logging].

### Round 2 log (picture, sheet chrome, Color tab)

- **Picture** (`showPicture()` + `edid_numbers()` in `display-pane.cpp`,
  `make_display_pane_pictures()` in `make_theme.py`, `[settings.display]`
  keys, needed-files.txt lines for `com.apple.led-cinema-display-24.icns`
  and `Displays/Overrides/Icons.plist`, updates.toml revision 65): the pane
  reads the screen's EDID vendor/product and walks picture_products →
  picture_vendors → picture; the extraction function was run against the
  real extracted Icons.plist + CoreTypes icns (checksums verified against
  needed-files.txt entries) and emitted the expected table and 226/452 px
  PNGs. Driver `d18.py` stage P: the reserve shows the generic LCD artwork
  (21489 dark px) for the EDID-less headless screen.
- **Sheet chrome** (`ConfirmSheet`, then in `display-modes.cpp`; moved to
  its own `confirm-sheet.cpp` in the 2026-12-31 pass, see the Round 4 log):
  the QDialog
  toplevel was replaced by an in-window overlay (no separate toplevel, no
  title bar, no traffic lights, nib-exact field geometry at panel-y
  20/45/78/113). Driver `d18.py` stages A–E all PASS: no new toplevel while
  the sheet is up, Revert click / Confirm click / Return / Escape all
  behave as before, safe-mode skip intact. Button label clusters land at
  the nib's deterministic centers (ox+377 / ox+469).
- **Color tab** (`icc-profile.cpp`, rewritten `buildColorTab()` /
  `reloadProfiles()` / `applyProfileRow()` / `deleteCurrentProfile()` /
  `AlertSheet` in `display-pane.cpp`, words added to both look tomls and
  plain.toml): driver `d19.py` all PASS against synthetic ICCs
  (desc-named, mmod-tagged, wrong-class) plus the machine's real colord
  profiles — rows parsed with description-tag names, separator group
  structure verified (`Home Made Profile | SEP | Other Screen Profile | …`),
  click applies to config, filter writes the per-screen key and hides
  non-matching rows (10 → 1), delete alert sheet removes the home file and
  unassigns the config key. ICC parser unit-checked standalone against the
  synthetic files and real colord profiles.

### Round 3 log (final audit fixes)

- **Sheet fonts** (`display-modes.cpp`): body and countdown now use
  `scaled_font(..., 10.0 / 13.0)` — the nib fields are 10 pt, not the default
  13 px label font; the title stays 13 pt bold (§4).
- **Color row height** (`ProfileDelegate::sizeHint()`): font-based
  (`QFontMetrics(option.font).height() + 2`), replacing a hardcoded 18 that
  was only right for the 13 pt font (13 pt → 16+2; 10 pt → 12+2). Separator
  rows stay 3 pt with 2 pt intercell spacing (§5).
- **Current Color profile append** (`reloadProfiles()`): an assigned current
  profile missing from the installed/filter iteration is appended after the
  separator, mirroring `selectCurrentDisplayProfile` @0x3c1f; programmatic
  selection keeps `internal_select` set so the append does not reapply.
- **Preferred ≠ safe mode** (`DisplayModes::chooseMode()`): the sheet is
  bypassed only for `modeMarkedSafe(name, wanted)`, never for
  `mode.preferred`. Apple's safe bit is `ioModeInfoFlags` bit 1 (struct
  offset 0xc0, `MPDisplayMode::isSafeMode` @0x2801) and compositor IPC does
  not expose it, so first-time changes conservatively ask even when wlroots
  calls the mode preferred [VERIFIED — d18 stages C/D with a preferred
  non-current mode still asking].
- **Tab panel origins** (`display-pane.cpp`): panel x=40 (tab-item origin 28
  + the 12 pt first-panel offset in `layoutPanel:` @0x2e84) with per-page
  widths 609 (Display) / 600 (Color) / 585 (Arrangement); previously all
  pages used x=28, width 609.
- **plain.toml delete strings**: the Color-tab words added to
  `data/config/plain.toml` paraphrased the delete confirmation ("Delete the
  profile “%1”?", "This cannot be undone.", "could not be deleted.") and
  overrode the correct code fallbacks in no-theme runs (the d19 capture
  showed the wrong title). Corrected to the displayed English .strings
  values (§5); the look tomls were already right.
- **Delete alert auto-sizes** (`AlertSheet` in `display-pane.cpp`): the
  fixed 390 px panel clipped long profile names mid-word; NSBeginAlertSheet's
  alert sizes itself to its text, so the panel now grows from the 390 floor
  to fit the title (clamped to the host width). Exact AppKit margins are
  unmeasured [INFERRED]. Verified by d19: panel detected at 475 px for
  "Home Made Profile", title fully rendered, Delete click lands via
  detected panel edges (C6b/C7/C8 PASS).
- **Delete-sheet default button** [VERIFIED this round]: `deleteHit:` calls
  `_NSBeginAlertSheet` (import resolved through the indirect symbol table)
  with "Delete" as the first/default button and "Cancel" as alternate;
  AppKit 10.9.5's own `NSBeginAlertSheet` prologue (disassembled from
  `basesystem/extracted/AppKit` @0x3b1f1d) maps arg2/3/4 to
  first/second/third buttons and arg5 to the docWindow;
  `deleteSheetDidEnd:` deletes iff code == 1 (NSAlertDefaultReturn). The
  implementation already matched: Delete rightmost + default, Return
  deletes, Escape/Cancel does not.
- **d18 ALL PASS** (Display page + confirmation sheet; run after resetting
  `display.screens`): generic picture reserve 19965 dark px, sheet creates
  no new toplevel (views 1 → 1), Revert/Confirm/Return/Escape, safe-mode
  skip, preferred-still-asks, config behavior.
- **d19 ALL PASS** (Color tab): rows from real + synthetic ICCs, filter
  writes the per-screen key and hides non-matching rows (10 → 1), click
  applies to config, appended current profile survives filtering (2 rows),
  Delete sheet removes the home file and unassigns. The earlier sole
  failure (C5c) was a driver detector bug — it looked only for dark text
  and missed the selected white-on-blue row; the capture always showed both
  rows.
- **Aligned comparison inspected**
  (`displays-pane/compare-display-content-aligned.png`): shared 668×410 page
  geometry, tab strip, AirPlay row, mirroring checkbox and help button align
  between the reference and the capture. The reference is a built-in Retina
  page (laptop preview, Best-for-display/Scaled radios, brightness) while
  the capture is a headless generic display (monitor artwork, resolution
  list, refresh, rotation), so the control sets differ by display class —
  this verifies chrome/geometry only, not like-for-like controls. No Color
  tab reference screenshot exists; Color verification is nib/REA-based.

### Round 4 log (2026-12-31, confirmation-sheet visual accuracy)

The sheet's chrome was invented (box border, fake shadow rings, stock
buttons); this pass replaced it with theme-driven painting in a new
`src/apps/settings/confirm-sheet.cpp` (+ `.hpp`, `tests/test_confirm_sheet.cpp`),
rewired through `DisplayModes::keepAsked`. Harness:
`/mnt/ziom2/re-workspace/confirm-sheet/run-new.sh` (isolated headless
Wayfire, real output scale, fake compositor socket for the mode list;
`run-new.sh` resets the test HOME's `display` table before every run so the
pane state is deterministic).

- **Theme-driven chrome.** Body `[controls] window_color`, bottom corner
  radius `[window.frame] bottom_corner_radius`, buttons `[dialog] button*`
  fills painted by `SheetButton` (Kvantum has no default-button state, so
  the glow on Revert is the theme's `button_default` picture), shadow
  `[menu].shadow` ([INFERRED] parameters — no sheet shadow was measured;
  the menu's is the closest contract an attached overlay has).
- **Rim contract misreading fixed.** `[window.frame] rim` is ONE 1px
  hairline just outside the frame whose list entries colour the edge
  above/beside/below (docs/themes/window-frame.md, `deco-theme.hpp`
  `rim_part_t`, `deco-subsurface.cpp` `RIM_WIDTH = 1.0` stroked half a pixel
  outside) — not three concentric rings. The sheet strokes it the same way:
  side lines in the "beside" colour, the bottom edge and rounded corners in
  the "below" colour, no line above (the sheet hangs from the title bar).
- **Invisible rim/shadow root cause [VERIFIED].** During the slide Qt
  repaints only the damaged strips and `QPainter` is clipped to the paint
  event's rect; the rim and shadow live outside the panel's rect, so they
  were never painted in their final position. The slide's `valueChanged`
  now calls a full `update()` after moving the panel, and `paintEvent`
  returns early while the panel is still fully under the title bar.
- **Slide timing [VERIFIED from AppKit assembly]** — `animationResizeTime`:
  min(0.35, 181·ln(d/100+1)/750) s with d the sheet's height, curve
  sin²(tπ/2) = `QEasingCurve::InOutSine` (docs/re/APPKIT_FACTS.md); 158 pt →
  229 ms, implemented as `confirmSheetSlideMs()`. No metal 1.5× factor (plain
  panel, narrower than its window). This replaces the earlier
  "[INFERRED] 200 ms OutCubic" note.
- **Pixel verification at scale 1 and 2** (captures `v*` and `x*` in the
  external workspace; the 2x sheet is raised through the refresh-rate popup,
  because a HiDPI screen's resolution list holds scale stops whose clicks
  write the scale directly without asking — `display-pane.cpp` `writeScale`):
  side hairline value 122 and bottom 111 (the exact scale-1 values, 2
  physical px wide at 2x), shadow core 165 uniform for the 10 px offset then
  a fade reaching the pane background exactly at offset+blur below and at
  blur at the sides, body #ededed (237) over pane #e5e5e5 (229), no line
  above the panel (the dark row there is the title bar's own bottom edge,
  logically identical at 1x and 2x), `@2x` button artwork loaded through
  `settings_toolbar::picture()`'s device-pixel-ratio check. Revert removes
  the written mode key again; `settings.log` shows no Qt warnings.
- **Tests**: `meson test` in the isolated build — confirm-sheet,
  settings-frame, session-config and the full suite 33/33 OK.

### Round 5 log (2026-12-31, two-dialog flow per REA)

Full disassembly of `setDisplayResolution:` @0x8d79, `confirmNewMode`
@0x8f0e, `_setupDone:` @0x68c6 and `displayDidReconfigure` @0x8320
corrected the mode-change flow (§4): the list-click path shows
**NSBeginAlertSheet alerts, not the ConfirmationPanel countdown sheet**.
The countdown sheet is reached only from `_setupDone:` on the next pane
load. Implementation:

- **Shared `AlertSheet`** (`confirm-sheet.hpp`/`.cpp`): an OK/Cancel alert
  hosted like the confirmation sheet — theme-driven body/rim/shadow via the
  shared `paintSheetChrome()`, `SheetButton` when the theme describes
  buttons, slide on `confirmSheetSlideMs()` + InOutSine, auto-size from a
  390 floor, 64 px app-icon slot at the left (alert_text_inset=18,
  alert_title_top=20, alert_icon_size=64, alert_icon_gap=16), 92×32 buttons
  14 from right/bottom, 12 between. `exec()` returns the clicked index or
  −1 for Escape; the default (rightmost) button takes Return.
- **`modeChangeAction()`** (pure function in `display-modes.cpp`): the
  decision which dialog precedes applying a mode — None (current mode),
  ApplySilently (marked-safe, big enough), AskScaledWarning (marked-safe,
  under 1024×720 swapped on rotation), AskModeChangeWarning (unmarked).
  `chooseMode` was restructured around it.
- **`warningAsked(host, scaled)`**: builds the AlertSheet with the
  `preferences-system` theme icon (NSBeginAlertSheet shows the presenting
  app's icon; the countdown sheet has none [VERIFIED — nib class counts]).
- **Color tab delete alert** rewired from a local `AlertSheet` class in
  `display-pane.cpp` to the shared one (local class deleted).
- **`hide()` in both `finish()` methods**: `deleteLater()` does not hide
  immediately, so the alert was bleeding through behind the countdown
  sheet; both now hide before `deleteLater()`.
- **Words added** to `plain.toml`, `sea-lion.toml`, `mojave.toml`:
  `display_mode_change_title`, `display_black_screen_warning`,
  `display_scaled_warning_title`, `display_scaled_warning` (values from
  Display.monitorPanel English.lproj .strings, plistlib-verified).
- **Unit tests** (`tests/test_display_modes.cpp`): `modeChangeAction`
  pinned for current-mode no-op (incl. same_rate_millihertz tolerance),
  unmarked→AskModeChangeWarning, marked-big→ApplySilently (threshold
  inclusive), marked-small→AskScaledWarning (1px under trips), all four
  rotated transform names swapping thresholds, `written()` format.
- **Headless verification** (scale 1 and 2, driver5.py, captures `v*`/`x*`):
  alert #1 renders with gear icon + bold title + body + Cancel/OK (OK blue
  default rightmost); OK applies the mode (config written); countdown
  ConfirmSheet follows cleanly (hide() fix verified — no alert bleed-through);
  Revert restores the previous mode. `settings.log` clean, no Qt warnings.
- **Full suite 34/34 OK** (33 previous + new display-modes test).

### Round 6 log (2026-12-31, Color tab delete alert verified at 1x and 2x)

The shared `AlertSheet` delete flow on the Color tab was verified end-to-end
in the isolated headless session (`driver-color.py`, captures `c*` scale 1
and `y*` scale 2). The earlier `driver-color.py` failure was a driver bug —
wrong tab coordinates (`wy+238` instead of the measured `wy+106`); the old
`d19.py` constants (`COLOR_TAB=(366,106)`, `PANE_TOP=84`, `COLOR_PAGE_TOP=40`,
`PANEL_LEFT=40`) were re-measured against `c1-color.png` pixel scans and
match exactly. All checks PASS at both scales:

- Color tab switches (segmented strip, Color selected), profile list shows
  10 rows (the synthetic `other.icc` "Other Screen Profile" plus the colord
  system profiles); clicking a row writes the config assignment.
- Delete Profile raises the shared `AlertSheet`: gear `preferences-system`
  icon at left, bold title "Are you sure you want to delete the profile
  “Other Screen Profile”?", message "This action can't be undone.", Cancel +
  Delete buttons with Delete blue/default rightmost. Panel detected at
  ~563 px wide (auto-sized from the 390 floor to fit the title).
- Clicking Delete removes the home ICC file and clears the config
  assignment (`C5`/`C6` PASS). `settings.log` clean at both scales.
- Full suite 34/34 OK; `git diff --check` clean.

**Known divergences kept** (documented, not fixed):
- Countdown timing: immediate after apply vs next pane load on real
  Mavericks (§4) — practical adaptation [INFERRED].
- Countdown number localization: plain `%1` vs NSNumberFormatter.
- Escape presses the Revert button (default) rather than being inert.
- Alert sheet exact AppKit margins unmeasured [INFERRED]; parent window not
  dimmed behind sheets (compositor-level sheet support open).

### Open questions and inert controls (honest status)

- `[INFERRED]` `BestForInternal`/`BestForRetina`/`BestForFormat`
  ("Best for Built-in (Retina) Display", "Best for %@") exist in
  monitorPanel's Localizable.strings but no usage site was found in the
  decompilation; the reference screenshot shows the literal nib
  placeholder "Best for display", which is what the code falls back to.
- Inert pending backends: Gather Windows (logs a warning), mirroring (state
  kept in config only), Calibrate… (no calibrator apps on Linux) and
  Projector… (hidden; needs a projector display + AmbientDisplay), AirPlay
  (static), help "?" (logs without a URL), automatic brightness (needs a
  `/sys/bus/iio` sensor). Detect Displays re-probes DRM connectors.
- Color tab backends: the profile list, names, grouping, filter and delete
  flow are implemented (§5); the profile *assignment* is kept in the session
  config (`[display.screens.NAME] profile`) because applying an ICC profile
  to a screen needs compositor color-management support, which Wayfire does
  not have yet. colord registers no display devices on this machine and the
  headless test bus has no colord, so a colord backend is untested open work;
  the device factory/custom profile lists (part of the filter criterion) are
  likewise not consulted yet. The delete alert sheet uses the shared
  `AlertSheet` with the `preferences-system` icon and theme-driven chrome
  (Round 5); its exact AppKit margins remain unmeasured [INFERRED]; the
  parent window is not dimmed behind it.
- Confirmation sheet [VERIFIED fixed in this round, d18 A–E; chrome and
  timing verified 2026-12-31, Round 4 log]: now an
  in-window overlay attached under the title bar — no title bar, no traffic
  lights, empty title, nib-exact field geometry, theme-driven chrome
  (body/rim/buttons from `[controls]`/`[window.frame]`/`[dialog]`, shadow
  reusing `[menu].shadow` [INFERRED]), slide-down on AppKit's verified
  `animationResizeTime` (229 ms InOutSine for 158 pt). Remaining open: the
  shadow's parameters are inferred, not measured from the original; one
  detail stays out of reach without compositor-level sheet support: the
  parent window keeps its **active** title bar while the sheet is up (AppKit
  deactivates it). The original is an NSPanel with style mask 65 =
  NSTitledWindowMask (1) | **NSDocModalWindowMask (64)** — a document-modal
  panel AppKit presents as a sheet (`sheetParent`/`endSheet:returnCode:`).
  (An earlier draft of this note misread 65 as titled+utility;
  NSUtilityWindowMask is 1<<4=16.)
- Display picture [VERIFIED fixed in this round, §10 + d18 P]: wired through
  `[settings.display]` (theme-installer revision 65); themes imported before
  that revision keep the empty reserve until they re-import. The mojave look
  does not emit the keys yet (open). Built-in Retina/4K panels keep an empty
  reserve: the original shows a composed resolution preview there (§10), and
  implementing it (board-id detection, Models tiffs + preview rects in the
  theme, desktop-picture composition) is open work — the old spec claim
  that the original "hides the picture entirely" on Retina was wrong.
- Separate per-display windows: deferred by user decision.
- Not implemented (hardware-conditional in the original): "Show low
  resolution modes", "Best for video", overscan/underscan groups,
  Geometry/Info/Options tabs, 4K/mini-Retina resolution groups.
- Out of scope but seen: `printers-pane.cpp:149` logs
  `QFont::setPointSize: Point size <= 0 (0)`.

## 10. Display picture source chain [VERIFIED — MonitorPanel.framework + IOGraphicsFamily.kext + BaseSystem.dmg rootfs, 2026-12-30]

How the original builds the 226×226 picture in `_displayImage`:

1. `-[MPDisplay initWithCGSDisplayID:]` @0x3db0 (MonitorPanel.framework,
   x86_64 slice of the fat binary) calls
   `IODisplayCreateInfoDictionary(CGSServiceForDisplayNumber(displayID), 0)`
   (IOKit) to get the display's IODisplay info dictionary, then:
   - `path = [info objectForKey:@"display-icon"]`; if non-nil,
     `_displayIcon = [[NSImage alloc] initByReferencingFile:path]`;
   - otherwise `_displayIcon = [[NSImage imageNamed:NSImageNameComputer]
     retain]` (generic computer icon fallback);
   - same pattern for `display-resolution-preview-icon` plus the
     `resolution-preview-x/y/width/height` integers (preview overlay rect).
2. `-[Display setDisplayPicture]` @0x3065 (Display.monitorPanel): if
   `[display isBuiltInRetina]` @0x100b0 or `[display is4K]` @0x10088 →
   `doHideResolutionPreview:` @0x299a; else
   `[_displayImage setImage:[display displayIcon]]` @0x10210.
   **Despite its name, `doHideResolutionPreview:` does not hide the picture**:
   on Retina/4K it calls `displayImageForWidth:` @0x21db and then
   `setImage:` on `_displayImage`. `displayImageForWidth:` uses
   `displayResolutionPreviewIcon` @0x10190 (nil → returns nil at 0x2988, the
   only true hide path) and `displayResolutionPreviewRect` @0x101b8, and
   composes the current desktop picture into the panel rect via
   `DesktopPictureCopyDisplay` @0xab9e / `DesktopPictureCopyValue` @0xaba4,
   drawing `PreviewMenubarLeft`, `PreviewMenubarRight.png`,
   `PreviewMenubarStretch.png`, `PreviewDocument.png` and `PreviewDock.png`
   over it — a composed laptop-style preview, not a simple icon swap.
3. The `display-icon` property is merged into the IODisplay registry entry
   by `IODisplayWrangler` (IOGraphicsFamily.kext, which carries the
   `DisplayVendorID`/`DisplayProductID` strings) from
   `/System/Library/Displays/Overrides/Icons.plist` (bundle
   `com.apple.AppleDisplays` v1170.3.27, inside BaseSystem.dmg's rootfs —
   NOT in the pkg payloads, whose DisplayVendorID-* dirs are empty
   skeletons). Icons.plist structure:
   - `vendors/<vendorID>/products/<productID>/display-icon` → image path
     (Apple vendor 0x610: products 9226/9227 →
     `CoreTypes.bundle/.../com.apple.led-cinema-display-27.icns`, 9236 →
     `com.apple.led-cinema-display-24.icns`);
   - `vendors/<vendorID>/display-icon` → vendor fallback (Apple →
     `com.apple.cinema-display.icns`);
   - `vendors/display-icon` → global fallback `public.generic-lcd.icns`;
   - `board-ids/<board-id>/display-resolution-preview-icon` →
     `/System/Library/Displays/Overrides/Models/Mac-<board-id>.tiff` plus
     `resolution-preview-x/y/width/height` (built-in panel rect inside the
     picture). Models/ ships 5 tiffs, each exactly **226×226 RGBA** —
     identical to the nib's `_displayImage` frame {{8, 311}, {226, 226}}.
     MonitorPanel also binds `ASI_CopyComputerModelName` (AppleSystemInfo),
     consistent with the board-id lookup.
4. The per-vendor `DisplayVendorID-XXXX/DisplayProductID-YYYY` files in
   the same Overrides dir are EDID override plists (`IODisplayEDID` data),
   not images.
5. The merge itself happens in **IOKit.framework**'s
   `IODisplayCreateInfoDictionary` @0x1c5d3 (helper @~0x1af00–0x1b3a0;
   lookups via `CFDictionaryGetValueIfPresent`/`ContainsKey`/`SetValue`,
   keys `board-ids`/`vendors`/`products`/`display-icon`/
   `display-resolution-preview-icon`/`resolution-preview-x/y`). Verified
   fallback order for the `display-icon` value:
   - `vendors/<VID>/products/<PID>` entry (product-specific; only Apple
     0x610 products 9226/9227/9236 exist);
   - loose files `Overrides/DisplayVendorID-%x/DisplayProductID-%x.icns`
     (and `-%s.icns`, year/week variants) — file-based overrides;
   - `vendors/<VID>` entry's own `display-icon` (vendor fallback; Apple →
     `com.apple.cinema-display.icns`);
   - loose file `Overrides/DisplayVendorID-%x.icns`;
   - **`vendors/display-icon` — the global fallback
     `public.generic-lcd.icns`, applied when the vendor ID has no entry**
     (path @0x1b311→0x1b390: `CFDictionarySetValue(info, "display-icon",
     vendors["display-icon"])` when the key is not yet present);
   - only if Icons.plist or its `vendors` dict is missing entirely is no
     `display-icon` key set, and only then does MonitorPanel fall back to
     `NSImageNameComputer`.
   - `board-ids/<boardID>` entries merge `display-resolution-preview-icon`
     + `resolution-preview-x/y/width/height` (built-in panels; board ID
     from `ASI_CopyComputerModelName`).

Consequences for Darwinism:
- Even on real Mavericks, a display with no matching vendor/product entry
  gets the generic `public.generic-lcd.icns` picture (via the
  `vendors/display-icon` fallback), and built-in Retina/4K panels get the
  **composed resolution preview** (board TIFF + desktop picture + menu bar /
  document / Dock overlays), not "no picture". Our headless test display has
  no EDID, so the generic fallback is the faithful behavior there.
- **Open gap**: Darwinism currently leaves the picture reserve empty on
  built-in HiDPI panels (`showPicture()`'s `hidden` rule). Implementing the
  Retina path needs board-id detection (DMI), theme-installer emission of
  the Models tiffs + preview rects, and the desktop-picture composition
  itself; substituting the generic LCD artwork there would be wrong. The
  reference screenshot's laptop preview is this composed path.
- The artwork already partially exists in the theme pipeline:
  `theme-installer/backend/make_theme.py` extracts
  `com.apple.cinema-display.icns`, `com.apple.led-cinema-display-27.icns`
  and `public.generic-lcd.icns` from CoreTypes for the About pane
  (`ABOUT_PICTURE`/`ABOUT_DISPLAY_PICTURE`/`ABOUT_GENERIC_DISPLAY_PICTURE`).
  Wiring the Displays pane picture needs new theme keys + a `looks/` /
  `updates.toml` migration reusing those extractions (plus optionally the
  Models tiffs for built-in panels) — no rebuild of the pane alone and no
  theme re-run alone can make the picture appear; the theme-installer
  extraction rule and the pane's theme lookup must both exist first.
