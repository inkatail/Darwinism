# RE_SPEC_DisplaysPane — System Preferences > Displays, OS X 10.9.5

Reverse-engineering spec for the Displays preference pane. Facts carry the
labels required by `AGENTS.md` §4: `[VERIFIED]` (observed in the shipped
artifact), `[INFERRED]` (deduced, uncertainty noted), `[UNKNOWN]`.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). All three tabs, both warnings, the countdown and the profile list are built and tested.

- Without a program behind them: Calibrate… (OS X opens Display Calibrator, a program of its own, which is not ported) and Open Profile for the display's own row, which has no file here and is greyed. AirPlay shows "Off" only.
- Not built: a window for each display (put off by the user), the composed picture for built-in Retina screens, "Best (Retina)" with four or five sizes, "Show low resolution modes", overscan, the tabs Geometry, Info and Options.
- In Arrangement, the red frames on the screens themselves and Option-dragging one screen onto another to mirror them.
- Kept different: the countdown appears at once and not on the next load of the pane; "Loading Displays…" is not shown, as the pane opens at once.
- The sheet's background alpha, its shadow's blur and the pressed look of small buttons are [INFERRED].

The full table is §7; how the port does it and what is open, §9.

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
- `a_gatherWindows:` (Option up) calls `-[DisplaysPref moveWindowsTo:]`
  @0x6006. It moves only the Displays windows of the *other* displays to this
  one, cascaded by (−22, +22) and ordered behind; it touches no other
  program's window. With one window for all screens there is nothing to
  gather, so the port's button rightly does nothing.

**Mirror menu checkbox** [VERIFIED — nib + `a_toggleShowMirrorMenu:`
@0x7ce0 / `updateMenuExtraState:` @0x7dda]: present only on the main
display's window (`initWithDisplayID:` removes it otherwise); toggles the
displays menu extra ("Show mirroring options in the menu bar when available").

**Heights** [VERIFIED — `secondaryInit`, `setTabViewContentHeight:` @0x6be8,
`layoutPanel:` @0x2e84, and the reference]: the tab view's content is as high as
the tallest tab's panel, once, before the tabs are added. The window therefore
keeps its size when another tab is chosen. With the Display and Color tabs it is
Color's 277, so the box is 614×297 at (27, 31) and the page 420 high; with
Arrangement it is 321. Every panel begins at (42, 48), 12 right of the tab
view's content.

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
retina/table, lowResModes, brightness, rotate, refresh, videoBest,
underscan/overscan; then `setDisplayPicture` and the image + looks-like label
are placed bottom-left; the panel view's height becomes
max(accumulated, image + label + 20). Mirrored displays show
`_mirrorMasterGroup` instead of the resolution radios (Retina/Ivy Bridge:
label hidden, radios kept).

Distances in `finishSetup:` [VERIFIED — decompiled; the reference's Brightness
row agrees]: the groups touch. Brightness is moved up 11; what follows it moves
down 3, or up 20 if there is no "Automatically adjust brightness". On a Retina
screen the 27 of the hidden low-resolution group stay. The table without radio
buttons is 20 wider to the left ({112, 246}); its rows are 17 + 2. The picture is
placed so that its first row with alpha above 0.2 (every tenth column is looked
at) is 20 under the panel's top. The looks-like line goes 10 under the picture's
frame, or 29 up into it on a built-in screen or 4K one.

**Radio buttons** [VERIFIED — `bestForRadioHit:` 0x83f8, a recording of
10.9.5]: every screen has them, also a plain one. Scaled only opens the sizes;
Best for display applies the default mode without a question. `BestFor…`
titles appear only with the "Optimize for" pop-up of mirrored screens. When the
sizes close, the groups below move up by the group's height − 15
(`syncCollapsed` 0x30fd).

**Resolution buttons** [VERIFIED]: `-[ResolutionButtonCell awakeFromNib]`
0x9f3a takes the picture `Resolution<tag>`; tag 1 is at the right (most
space). `drawInterior…` 0xa1d3 puts the Selected ring behind it when on, else
the Hover ring when pointed at or focused; disabled it draws at 0.333
(0xae30). The box is {28, 28, 330, 94} in the group. While a button is
pointed at, "Looks like" shows its size (`doShowResolutionPreview:` 0x2c85),
until 0.33 s after the pointer left (`hideResolutionPreview:` 0x2c30, 0xada0).
"Using a scaled resolution may affect performance." shows for every size but
the native one. The port always offers five sizes (2 to 1 pixels per point).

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

### Mode change confirmation [VERIFIED — ConfirmationPanel.nib + decompiled methods]

**The flow, from the disassembly of `setDisplayResolution:`
@0x8d79, `confirmNewMode` @0x8f0e, `_setupDone:` @0x68c6 and
`displayDidReconfigure` @0x8320**:

- **List click / refresh popup** → `selectResolutionAtIndex:` @0x7c09 /
  `refreshHit:`: if the mode is the current one, return. If the mode is
  **not** marked safe (neither the ioModeInfoFlags safe bit nor
  `isModeMarkedSafelyVisited:`), **alert #1** appears first:
  `NSBeginAlertSheet` with title `ModeChangeTitle` ("About to change the
  display mode…"), default button "OK", alternate "Cancel", message
  `BlackScreenWarning` ("If your display becomes black, wait 15 seconds or
  press the Return key to return the display's settings to what they are
  now."). Cancel/Escape applies nothing.
- OK in alert #1 applies at once, without alert #2 (`selectResolutionAtIndex:`
  @0x7c09). When the mode **is** marked safe: a width/height check —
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
that matter:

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
- Row height is font-based (`cellSize.height`); separator rows 3.0
  (`tableView:heightOfRow:` 0x4601), plus 2 between rows: a pitch of 19 and 5.
  The line is 1 px of gridColor at the separator's offset 2 (0x4a18). Both
  groups are sorted by name (`comparator` 0x23b7).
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

Drawing and dragging [VERIFIED — Arrange.monitorPanel]:
- Scale = min(588 / (widest + sum of widths), 224 / (tallest + sum of
  heights)) (`DefaultDrawAllDisplaysProc` 0x46f1, `initAll` 0x2095). The menu
  bar is 7 high; edges snap within 32 while dragging, not after it.
- `DrawRectProc` 0x210f, as sRGB: background white at 0.5, border `#bfbfbf` at
  0.7, screen `#639dd6` with a black line of 1, menu bar white. While held: two
  red lines `#ff2600` inside, menu bar `#91c6fb`. No names are drawn.
- Mirrored screens are stacked, 3 apart. Dragging with Option puts one onto
  another and mirrors them. While a screen is held, its own picture gets a red
  frame of 10 (`selectDisplay:` 0x2b94).

## 7. Gap table — original vs current Darwinism (updated after the 1:1 rebuild)

| Original (10.9.5) | Evidence | Current code | Status |
|---|---|---|---|
| Window retitled to the display's name ("Unknown" if gone) | §2 | `display-pane.cpp` `window()->setWindowTitle(title)` | done [VERIFIED — captures show "Headless output 1"] |
| One window per display, main display's panel inside the System Preferences window | §2 | single window for all screens | deferred (user decision: next round) |
| Tabs Display/Arrangement/Color as a centered segmented strip overlapping the tab border | §2, §3 | tab strip in `display-pane.cpp` | done [VERIFIED visually, 1- and 2-screen captures] |
| Display tab: picture + looks-like, resolution list, brightness, refresh, rotation, stacked per `finishSetup:` | §4 | `display-pane.cpp` + shared `pane-parts.cpp` | done; picture wired through the theme (`[settings.display]`, §10) with the EDID vendor/product → global fallback chain; brightness only with backlight hardware |
| Best for display / Scaled on every screen, the list under Scaled with the current mode selected | §4 | `expanded`, `chooseBest()`; `TableList` (`nib-controls.cpp`) | done [VERIFIED — next to the 10.9.5 recording at 1x; `tests/test_display_modes.cpp`] |
| Five pictures for the sizes of a Retina screen | §4 | `ResolutionButtons` (`resolution-buttons.cpp`), pictures from the theme; without them a list | done [VERIFIED in 2x captures; `tests/test_resolution_buttons.cpp`]; no picture of the original to compare with |
| Confirmation sheet 390×158: Revert {{192,13},{92,32}} left, Confirm {{284,13},{92,32}} right, 13 pt bold title, 10 pt body/countdown, 15 s countdown, Return/Escape revert, safe-mode memory | §4 | `ConfirmSheet` (`confirm-sheet.cpp`) via `DisplayModes::keepAsked` + `chooseMode` | done [VERIFIED in captures at 1x and 2x; the parent's title bar stays active; slide: §9] |
| Mode-change warning alert #1 (NSBeginAlertSheet, "About to change the display mode…" + BlackScreenWarning, OK/Cancel, app icon) BEFORE applying an unmarked mode; Cancel applies nothing | §4 | `DisplayModes::warningAsked(host, false)` via shared `AlertSheet` (`confirm-sheet.cpp`) | done 2026-12-31 [VERIFIED — scale-1 and 2x captures `v1`/`x1`: gear icon left, bold title, body, Cancel+OK (OK blue/default rightmost); OK applies, Cancel/Escape applies nothing] |
| Scaled-resolution warning alert #2 (NSBeginAlertSheet, ResolutionWarningTitle + ResolutionWarning, OK/Cancel) for marked-safe modes under 1024×720 (swapped on 90/270 rotation) | §4 | `DisplayModes::warningAsked(host, true)`; thresholds in `modeChangeAction()` | done 2026-12-31 [VERIFIED — unit test `tests/test_display_modes.cpp` pins all threshold/rotation/marked combinations] |
| Marked-safe big modes apply silently (no dialog) | §4 | `ModeChangeAction::ApplySilently` path in `chooseMode` | done 2026-12-31 [VERIFIED — unit test + code path] |
| Countdown sheet appears on NEXT pane load (via `_setupDone:` reading the pending ConfirmModeChange pref), not immediately after OK | §4 | Darwinism shows it immediately after apply | **divergence kept** [INFERRED — practical adaptation; BlackScreenWarning implies the countdown runs while the new mode is live; strict 1:1 would defer to next pane load] |
| Built-in Retina/4K picture = composed resolution preview (board TIFF + desktop picture + menu bar/document/Dock overlays) | §10 | reserve left empty on built-in HiDPI (`showPicture()` `hidden` rule) | open — needs board-id detection, Models tiffs + preview rects in the theme, and the composition; generic artwork must not be substituted |
| A kept mode becomes the current one; the list selection follows it | §4 | `chooseMode` updates the cached `ModedScreen::current` on keep | done [VERIFIED in captures] |
| AirPlay row: "Off" + disabled "No Devices Detected" | §3 | bottom row + popup menu | done, static (user decision: always shown; no AirPlay stack on Linux) |
| "Show mirroring options in the menu bar when available" checkbox, main window only | §3 | checkbox → `[display] mirror_menu` | done [VERIFIED — writes config] |
| Gather Windows ⇄ Detect Displays while Option is held | §3 | Option watched via a qApp event filter | done; Gather Windows does nothing, as in the original with one Displays window; Detect Displays re-probes DRM |
| Help "?" button | §3 | shared `HelpButton` from `nib-controls.hpp` | done; logs a warning when no help URL is configured |
| Color tab: profile list (description-tag names, separator groups, font-based row heights), selection applies, current profile appended when missing, filter checkbox, Delete alert sheet (Delete = default button, Return deletes; displayed .strings values; auto-sized to the title; app icon via shared `AlertSheet`), Open/Calibrate/Projector | §5 | `display-pane.cpp` + `icc-profile.cpp` + shared `AlertSheet` (`confirm-sheet.cpp`) | done [VERIFIED in captures at 1x and 2x]; the profile is applied by Wayfire's `vk-color-management` [VERIFIED — the captured colors change]; colord backend and device factory/custom lists open; Calibrate… without a program, Projector… hidden |
| Arrangement tab: screens, dragging, menu bar, "Mirror Displays" | §6 | `screen-arrangement.cpp`; `mirror_source()` in `make_wayfire_config.py` | done [VERIFIED — two headless screens: a drag moves the screen, mirroring turns the second into a copy and back]; not built: red frames on the screens, Option-drag |
| Detect Displays = `IOServiceRequestProbe` kernel re-probe | §3 | reads `/sys/class/drm/card*-*/status` | done, untested with hardware |
| "Show low resolution modes", "Best for video", overscan/underscan, Geometry/Info/Options tabs, mini-Retina groups | §2, §4 | not implemented | open (hardware-conditional in the original; none apply to the test outputs) |
| Sheets: the default button pulses, the window's close button is greyed | [APPKIT_FACTS](APPKIT_FACTS.md) | `SheetButton::pulseAt()`; `themed-decoration/set-close-enabled` (`decoration.cpp`) | done [VERIFIED in captures] |
| Questions in the other panes are sheets, too | AppKit | `askOnSheet`, `tellOnSheet` (`confirm-sheet.cpp`) | done; the Wi-Fi password question is still a window |
| Sheets: place under the toolbar, square corners, translucent blurred body, shadow, the bar's shadow on it, slide down and up; alerts with NSAlert's distances | [APPKIT_FACTS](APPKIT_FACTS.md), "Sheets" and "Alerts" | `SheetOverlay`, `AlertSheet`, `ConfirmSheet` (`confirm-sheet.cpp`), look from `[dialog.sheet]` | done [VERIFIED — the Empty Trash alert drawn by `AlertSheet` at 2x has its text and buttons on the reference's pixels, within one; looked at in Aqua, Graphite and dark] |
| Tab strip and box, one height for all tabs, places of all groups | §3, §4 | `TabStrip`, `PushButton` (`nib-controls.cpp`), `relayout()` | done [VERIFIED — compared with the reference at 2x; the rows of a plain screen have only the nib as evidence] |
| The UI scale does not flip when a resolution mode changes (on a Retina panel macOS keeps the 2x UI across its scaled modes) | [INFERRED — macOS behavior; not covered by the nib or decompiled methods] | `screen_scale()` now uses the panel's own dpi only, so a mode change never flips the auto scale | done 2026-12-31 [VERIFIED — `TestScreenScale` pins native/stretched/explicit cases]; the underlying propagation bug (a running Qt app keeps its old buffer scale across an output scale change) is NOT fixed and stays reachable through an explicit `[display] scale` change — see the note below |

### Changing the scale while a program runs — open

A running Qt program keeps drawing at its old scale when the output's scale changes, and Wayfire enlarges or shrinks that picture without smoothing. Whether Wayfire fails to announce the scale or Qt ignores it is **[UNKNOWN]**. Choosing a resolution no longer causes it, because `screen_scale()` depends only on the panel's density, as in 10.9; an explicit `[display] scale` change still does. Wayfire also does not move a window back when the screen gets smaller, so a sheet's buttons can end up off the screen. A headless output has no EDID, so automatic scale is always 1 there.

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
  (§5); the chosen profile becomes `icc_profile` of the Wayfire output, and
  `vk-color-management` is loaded once a screen has one. A colord backend and
  the device factory/custom profile lists are open items.
- Mirroring: `[display] mirror_displays` gives every screen but the one with
  the menu bar `mode = mirror NAME`. While it is on, Do Not Disturb can be on,
  too (`quiet_when_mirroring`; `screen-mirroring.cpp`).

## 9. How the port does it, and what is open

- **Words** come from the nibs and the English `.strings` values, not the keys in the binary (which have straight quotes and "cannot"). Look files, `plain.toml` and the fallbacks in the code carry the same text.
- **Which dialog comes first** is decided by `modeChangeAction()` in `display-modes.cpp`: none for the current mode, silent for a safe one of at least 1024×720 (swapped when rotated), the scaled warning for a smaller safe one, the mode warning for the rest. The compositor does not tell which modes the system calls safe (`ioModeInfoFlags` bit 1), so only modes the user confirmed count, not the preferred one.
- **Sheets** (`confirm-sheet.cpp`) are drawn inside the window by `SheetOverlay`: `ConfirmSheet` with the nib's frames, `AlertSheet` for the two warnings and for deleting a profile. Body, blur, shadows and corners come from `[dialog.sheet]`, buttons from `[dialog]`. The page behind is rendered into a picture and blurred, since a widget cannot blur what is under it. While a sheet is up the window refuses to close.
- **Slide:** min(0.35, 181·ln(d/100+1)/750) s for height d, sin² curve (`APPKIT_FACTS.md`), 229 ms for 158 pt.
- **Keys:** Return and Escape press Revert in the countdown. In an alert Return presses the default button and Escape cancels; an alert with only OK ignores Escape.
- **Deleting a profile** **[VERIFIED]**: `deleteHit:` calls `NSBeginAlertSheet` with Delete as the default and Cancel as the alternate button; `deleteSheetDidEnd:` deletes only for code 1.
- **Color list:** row height is the font's height + 2, a separator row 3 pt. A current profile that the filter hides is appended after the separator, as `selectCurrentDisplayProfile` (`0x3c1f`) does.
- **Tab pages** begin at x = 42 (30 + 12, `layoutPanel:` `0x2e84`), 609 wide for Display, 600 for Color, 585 for Arrangement.
- **Variable refresh rate** is an addition of the port, shown only when the compositor reports it.
- **Not the same:** the countdown's number is not localized, and Escape works in it.
- **Compared:** page, tabs, AirPlay row, check box and Help button agree with the reference, which shows a built-in Retina screen; a plain screen and the Color tab agree with a recording of 10.9.5 in QEMU ([REFERENCES](REFERENCES.md)), apart from the AirPlay row, which that machine hides.

### Open questions and inert controls (honest status)

- Calibrate… needs Display Calibrator, a program of its own. Projector… is
  hidden; it needs a projector display and AmbientDisplay. Automatic brightness
  needs a `/sys/bus/iio` sensor. Help logs without a URL.
- Colord registers no display devices here, and the device factory/custom
  profile lists (part of the filter criterion) are not consulted.
- Display picture: wired through
  `[settings.display]` (theme-installer revision 65); themes imported before
  that revision keep the empty reserve until they re-import. The mojave look
  does not emit the keys yet (open). Built-in Retina/4K panels keep an empty
  reserve: the original shows a composed resolution preview there (§10), and
  implementing it (board-id detection, Models tiffs + preview rects in the
  theme, desktop-picture composition) is open work.
- Separate per-display windows: deferred by user decision.
- Not implemented (hardware-conditional in the original): "Show low
  resolution modes", "Best for video", overscan/underscan groups,
  Geometry/Info/Options tabs, mini-Retina resolution groups.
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
