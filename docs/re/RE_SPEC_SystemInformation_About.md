# RE SPEC — System Information / About This Mac (1:1 verification audit)

Audit of the three About/System-Information views against OS X 10.9.5 (build 13F34):
(1) the classic About panel (`darwinism-about-classic`, `src/apps/about/`),
(2) the expanded tabbed About This Mac (Overview, Displays, Storage, Memory,
Support, Service), and (3) System Information / System Report
(`src/apps/system-information/`), plus the links between them and the
shell/settings. Method and per-artifact evidence tags follow AGENTS.md §4:
**[VERIFIED]** directly observed in a shipped artifact or a reproduced test;
**[INFERRED]** deduced from surrounding evidence, uncertainty noted;
**[UNKNOWN]** artifact absent or behavior not exercised — evidence needed listed.

The running evidence log for the tabbed window and classic panel is
[../about-this-mac-mavericks.md](../about-this-mac-mavericks.md); the System
Information report audit is in [../mavericks-porting.md](../mavericks-porting.md).

## Artifact identity — OS X 10.9.5

- **[VERIFIED]** The local reference is `BaseSystem.dmg` extracted from
  `/home/inkatail/Pobrane/Install OS X Mavericks.app/Contents/SharedSupport/InstallESD.dmg`,
  plus an Essentials.pkg audit extraction under
  `/home/inkatail/.cache/about-rea/essentials-audit/`.
- **[VERIFIED]** `System/Library/CoreServices/SystemVersion.plist` contains
  `ProductVersion = 10.9.5`, `ProductBuildVersion = 13F34`.
- **[VERIFIED]** The user-level file `~/.vibe/AGENTS.md` named in the audit
  request does not exist. The installer was located directly on the local
  filesystem; no path from that missing file was assumed.

### Reference hashes

| Artifact | SHA-256 | Status |
|---|---|---|
| `Applications/Utilities/System Information.app/Contents/MacOS/System Information` | `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b` | **[VERIFIED]** |
| `System/Library/Frameworks/AppKit.framework/Versions/C/AppKit` | `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37` | **[VERIFIED]** |
| `System/Library/PrivateFrameworks/SPSupport.framework/Versions/A/SPSupport` | `b637bae3b3dba03c7e39679d4ea7e29634d2a173fcd4a18f04a9466c6fe6d1ea` | **[VERIFIED]** |
| `System/Library/PrivateFrameworks/CoreUI.framework/Versions/A/CoreUI` | `b928618c86c56e8c083fdc81d9f97e99d3741ba58e53737a2bf18fe7d6a08881` | **[VERIFIED]** |
| `.../CoreUI.framework/Versions/A/Resources/ArtFile.bin` | `6be5c006ed828eeabdcaea80d94e3c0d581413dd05e5c49242b4a98e4bc00dbd` | **[VERIFIED]** |
| `.../CoreUI.framework/Versions/A/Resources/SArtFile.bin` | `bb2c8fe7975690da0c21ed9f67057c6cdb15b816e77a2a290d18c0a5912db194` | **[VERIFIED]** |
| `System/Library/CoreServices/loginwindow.app/Contents/Resources/English.lproj/AboutThisMac.nib` | (Essentials audit extraction) | **[VERIFIED]** decoded this audit |

Extracted reference files live under `/home/inkatail/.cache/about-rea/`.
**Artifact hygiene:** all original binaries, nibs, images, packages and disk
images remain outside Git.

## STAGE 1 findings (this audit)

### [VERIFIED] V1 — Apple-copyrighted artwork tracked in Git (zero-asset policy violation)

`src/apps/system-information/resources/menu-allround.png` (SHA-256
`6e19dbbc23f2c50e0ec54df355b5be425a3dce5e840aef7e7be47bab36d03438`) and
`resources/menu-selection.png` (SHA-256
`ac05f105c87d1ed36ff94eb5f556d5af2f8789081b463632ceaed3aea6f76bf4`) are
tracked in Git (committed in `cb416a1`) and referenced by
`src/apps/system-information/menu_assets.qrc`. This audit re-ran the repo's own
`src/apps/theme-installer/backend/artfile.py` on the reference
`ArtFile.bin`/`ArtFile200.bin` and proved both files **byte-identical** to
CoreUI images `0943-menu-allround.png` (20×20, interior #F7F7F7 alpha 251,
transparent corners; 40×40 at 2x) and `0948-menu-selection.png` (11×22; 22×44
at 2x) decoded from the user's own 10.9.5 installer. AGENTS.md §1 forbids
committing Apple `.png` artwork anywhere in Git; the sanctioned route is the
theme-installer pipeline (`ArtFile.bin` is already pinned in
`looks/sea-lion/needed-files.txt`). **Fixed in STAGE 2** (extraction moved to
`make_theme.py`, app loads the theme asset with a procedural fallback, qrc and
resources removed from Git).

### [VERIFIED] V2 — Working tree build break (accidental truncation)

The root `meson.build` and `README.md` were truncated to empty files in the
working tree (`meson compile` failed with "No statements in code"). Both
restored from HEAD this audit; no intended change was lost (the committed
versions were the working ones).

### [VERIFIED] V3 — Non-hermetic test: divider pixel checks depend on the ambient desktop palette

`meson test -C build` failed 1/15 at
`tests/test_system_information_window.cpp:1032`
(`divider.pixelColor(4, 0) == QColor(0xb1, 0xb1, 0xb1)`). Reproduced on a
clean HEAD worktree (same failure, same line) — pre-existing, not a regression
of the in-progress About work. Root cause: the test inherits the live
session's **dark** Qt palette (`QT_STYLE_OVERRIDE=kvantum`, dark `kdeglobals`;
`QPalette::Base` = #2e2e2e, lightness 46), so
`MacSplitterHandle::paintEvent` (`src/apps/system-information/window.cpp`)
takes its dark fallback branch (`Base.lightness() < 128` →
`QSplitterHandle::paintEvent`) and the light-facet RodMail assertions cannot
hold. On this machine Graphics/Displays also takes the text path
(`graphics_text=1`), which hides the Contents outline and the handle
(`isVisible()=false`); `QWidget::grab()` still renders it. **Fixed in STAGE 2**
by pinning an explicit light palette in the test before pixel grabs.

### [VERIFIED] V4 — Theme-key documentation gaps (AGENTS.md §4)

`docs/themes/programs.md` lagged the implementation:
- documents `os_picture` (renamed to `resources_picture`),
- documents `mini_button*` for Memory/Support/Service (the implementation uses
  the SPInfoLinkButton-style `LinkButton`),
- documents the Memory page height as fixed 413 (the implementation computes
  `167 + 58 × rows` from the slot count),
- documents `tab_selected`/`tab_selected_inactive` image keys (replaced by the
  `tab_selected_top`/`tab_selected_bottom`/`tab_selected_inactive_top`/
  `tab_selected_inactive_bottom`/`tab_selected_border` color
  keys and the `tab_label_shadow_color` pressed-label shadow key),
- lacks the new keys `generic_display_picture`, `resources_picture`,
  `link_arrow_right`/`link_arrow_left` (+ `_selected`), the changed
  `service_picture` source (now `ToolbarUtilitiesFolderIcon.icns`), and the
  `[about.words]` entries `display_name`/`display_graphics`.
**Fixed in STAGE 2** (docs updated; new `[system_information]` theme table
documented).

### [VERIFIED] V5 — What the 10.9.5  Apple menu's "About This Mac" opens

Decoded `loginwindow.app/Contents/Resources/English.lproj/AboutThisMac.nib`
(from the Essentials audit extraction) this audit. The  menu's panel is
loginwindow's `AboutThisMacController` panel — the **classic** panel, not the
tabbed window:
- window title "About This Mac"; design frame `{{412, 449}, {307, 377}}`;
  min size `{213, 129}`, content min `{213, 113}`;
- `osBrandImage` = NSImage named **MacOSX** (the OS X logo);
- rows: **Processor**, **Memory**, **Startup Disk** (+ an `l3CacheField`);
- buttons **More Info...** (`moreInfoClicked:`) and **Software Update...**
  (`softwareUpdateClicked:`);
- version field cycles build info on click (`toggleBuildField:`);
- `launchingProfilerTextField`/`launchingProfilerProgress` and
  `launchingSoftwareUpdateTextField`/`Progress` with the text **'Opening %@…'**;
- copyright fields 'TM and ©' + All Rights Reserved; fonts Lucida Grande
  10/11/12 and LucidaGrande-Bold 11.

Consequences:
- The Sea Lion `logo_menu` entry `["darwinism-about", "--classic"]` targets
  the correct panel **kind** — the earlier claim in `sea-lion.toml` and
  `docs/themes/programs.md` ("the original OS X logo panel from the Apple
  menu") is confirmed, not refuted.
- **[VERIFIED] mismatches** of the port's classic layout against this nib:
  the port has no L3-cache row, and no 'Opening %@…' launching feedback when
  More Info… starts System Information. The L3 row's show condition and the
  launching feedback's runtime text are controller-internal and remain
  **[UNKNOWN — hard blocked]** by the loginwindow encryption (see U1); the
  format strings themselves are verified (`%@ L3 cache` /
  `%@ L3 cache per processor`, and the `launchingProfiler*` outlets).
- **[INFERRED]** the port's classic default width (320) vs the nib's design
  frame width (307): the controller resizes at runtime from live hardware
  data, so the design frame is not proof of the runtime width. Needs a live
  10.9.5 measurement before changing.

### [VERIFIED — 2026-12-27] V5b — Classic panel runtime metrics from the reference screenshot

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

**Button frames and artwork** [VERIFIED 2026-12-27, nib re-decoded this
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
Revision 25 had misread the visible bevel as the button's size (122x22),
which squeezed the 27-row artwork into 22px and faded its borders;
revision 26 corrects existing themes at login (corrections only, no new
import).

**Utility button ArtFile indices** [VERIFIED by pixel inspection]: the
`active-...-utilwin` entries (2455/2468/2471) are the **main-NOT-key**
variants and draw **grey** buttons. The key-window (coloured) variants are
`...-key-utilwin`. **Variant2** (used by the port since revision 27,
matching the reference screenshot's 11pt visible circles): red close
**2500**, yellow minimize **2580**, green zoom **2582** (17×17 artwork,
11×11 solid circle at offset (3,3)). Variant1 (superseded — only 8×8 solid
circle, too small): red close 2499, yellow minimize 2579, green zoom 2581
(14×14 artwork). See RE_SPEC_Mavericks_Chrome.md §6 for the full table.

### [VERIFIED] V6 — The 10.9.5  Apple menu template (HIToolbox StandardMenus.nib)

Decoded `HIToolbox.framework/Versions/A/Resources/English.lproj/StandardMenus.nib/objects.xib`
(IB Carbon XML; menuID **-21629** is the Apple menu) from BaseSystem.dmg this
audit. The template's 22 items, in order (command fourccs; `dynamic` items are
updated at runtime; indented pairs are Option-alternates of the item above):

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

Further verified facts:
- **No Lock Screen item exists in the 10.9.5 template** (that -menu item
  arrived in macOS 10.13). The port's `Lock Screen` entry was removed from
  `sea-lion.toml`'s `logo_menu` this audit; the separate global
  `lock = "<ctrl> <super> KEY_L"` keybinding is unaffected.
- `HIToolbox`'s `English.lproj/Menus.strings` maps the key `App Store...` to
  **`App Store…`** (U+2026) — the runtime retitle of the template's
  `soft` item; the port's "App Store…" label is exact. The same file gives
  `Location (%@)` = `Location (%@)` (the Location item carries the current
  location's name at runtime) and `Log Out...` → `Log Out…`.
- `AppleMenuHandler` (HIToolbox) dispatches `abtm` (0x6162746D) via
  `SendCoreAppleEventToSystemProcess` (AppleEvent class `aevt`, id `abtm`) to
  PSN {0,1} = the system process = **loginwindow**, which shows the classic
  panel (V5).

Consequences applied to `sea-lion.toml` `logo_menu` this audit: added
`Software Update…` (`darwinism-settings update`) after About This Mac; moved
`App Store…` into the top group; moved `System Preferences…` after the first
separator (the template groups it with Dock and Location); removed the
separator that followed About This Mac; removed `Lock Screen`.

Remaining gaps (not implemented, evidence noted):
- **[VERIFIED — resolved this audit] the dynamic `spro` ("System Information…")
   menu item.** Disassembling HIToolbox's `AppleMenuHandler` (0x5189c) and
  the menu manager resolved it completely:
  - The StandardMenus.nib  template (menuID -21629) lists "System
    Information…" (command `spro`) immediately after "About This Mac"
    (`abtm`); both are marked `dynamic` + `updateSingleItem`, and `spro`
    carries `keyEquivalentModifier` 1572864 (0x180000 = Cocoa
    Command+Option).
  - `IBCarbonMenuItem::append` (0x5589e) converts that int to the menu
    modifier byte: Cocoa 0x80000 (Option) → byte 0x02, 0x40000 (Control) →
    0x04, 0x20000 (Shift) → 0x01, and 0x100000 (Command) clears byte bit
    0x08; `ItemModsToEventMods` (0x4fcaa) maps byte bit 0x02 → optionKey
    (0x800) and byte bit 0x08-clear → cmdKey (0x100). `spro` therefore
    requires **Command+Option**; `abtm` (no modifier key archived) requires
    nothing. The same encoding on the template's other dynamic pairs
    ("Force Quit…" ⌘⌥⎋ / "Force Quit %@" ⇧⌘⌥⎋, "Restart…"/"Restart",
    "Shut Down…"/"Shut Down") matches their real shipping shortcuts,
    validating the decode.
  - The menu manager shows exactly one member of each dynamic group:
    `DynamicKeyModifierObserver` (0x59e57, on kEventRawKeyModifiersChanged)
    → `UpdateOpenMenuArray` → `UpdateMenuDynamicItems` (0x8e047) scores each
    group member's required modifiers against the held keys and
    `ShowDynamicItem` (0x1abf71) unhides the winner and hides the rest
    (ChangeMenuItemAttributes 0x20). With no keys held the no-modifier item
    ("About This Mac") wins — **the default  menu does not show "System
    Information…"**; holding Command+Option swaps it in (the exact minimal
    combination is [INFERRED] — the scoring function was only partially
    decoded).
  - Selecting `spro` calls `HLTBOpenItemWithBundleID` with
    `com.apple.SystemProfiler` (CFString at 0x2dcee0, verified) — it opens
    System Information.app. The only unconditional hide of the item is the
    Simple Finder (Mac Manager) path (`MacManagerIsFinderForKidsEnabled`,
    0x52ccb).
  - **Port:** no change. The default menu state matches (no "System
    Information…" item); the Command+Option swap joins the documented
    Option-alternates gap — the config schema cannot express
    modifier-alternate menu items, same as `exit`/`rest`/`shut`/`rlgo`.
- **[VERIFIED gap]** the Location submenu: the port's config entries cannot
  express submenus (PanelItems.qml only supports `special = "dock"` /
  `"recent_items"` children). The settings app has a network pane
  (`darwinism-settings network`) for a future `special = "location"`.
- **[VERIFIED gap]** the Option-alternate items (`exit`/`rest`/`shut`/`rlgo`)
  have no port equivalent.

### [VERIFIED] V7 — Classic panel strings (AboutThisMac.strings + SystemVersion.plist)

Decoded this audit from the Essentials extraction
(`loginwindow.app/Contents/Resources/English.lproj/AboutThisMac.strings`) and
BaseSystem.dmg (`System/Library/CoreServices/SystemVersion.plist`):

- `ABOUT_BOX_VERSION_FORMAT_STRING` = `Version %@`;
  `ABOUT_BOX_BUILD_FORMAT_STRING` = `Build %@` — the version field toggles
  between them on click (nib action `toggleBuildField:`). SystemVersion.plist
  supplies `ProductUserVisibleVersion = 10.9.5` and
  `ProductBuildVersion = 13F34`.
- `ABOUT_BOX_ALL_RIGHTS_RESERVED_FIELD_FORMAT` = **`All Rights Reserved.  %@`**
  (two spaces after the period), with `%@` = `ABOUT_BOX_LICENSE_AGREEMENT` =
  `License Agreement` (or `ABOUT_BOX_LICENSE_AND_WARRANTY` = `License and
  Warranty`; which of the two the controller picks is **[UNKNOWN — hard
  blocked]**, see the loginwindow encryption note in U1). The nib archives
  no seed string for the rights field (only `TM and ©` for the copyright
  field, object 71), so the nib gives no evidence either way; the port
  keeps `License Agreement`.
- The copyright line joins the nib field's seed string **`TM and ©`**
  (AboutThisMac.nib object 72) with SystemVersion.plist's
  **`ProductCopyright = 1983-2014 Apple Inc.`** — a hyphen-minus, not an en
  dash; loginwindow references `__kCFSystemVersionProductCopyrightKey`.
  10.9.5 therefore always shows `TM and © 1983-2014 Apple Inc.` (the year is
  fixed in the OS, not computed).
- `ABOUT_BOX_SINGLE_PROCESSOR_L3CACHE_FORMAT` = `%@ L3 cache` /
  `ABOUT_BOX_MULTIPLE_PROCESSORS_L3CACHE_FORMAT` = `%@ L3 cache per processor`
  (the nib has an `l3CacheField`; the value includes its label).
- `ABOUT_BOX_SERIAL_NUMBER_FORMAT_STRING` = `Serial Number %@` (no serial
  outlet in the nib); `ABOUT_BOX_MEMORY_FIELD_FORMAT` = `%@%@`;
  `ABOUT_BOX_MEMORY_LABEL` = `Memory`; `ABOUT_BOX_PROCESSOR_LABEL` =
  `Processor`; `SOFTWARE_UPDATE_TOOL_TIP` = `Open %@ to check for updated
  software`.

Applied to `sea-lion.toml` `[about_classic]` this audit: `footer` is now
`["TM and © 1983-2014 Apple Inc.", "All Rights Reserved.  License Agreement"]`
(hyphen; two spaces) and `version_lines` is
`["Version {os_version}", "Build {kernel}"]` — the port's added
`{host_name}` line was dropped (the nib has no host-name field) and the
kernel line is relabelled `Build` to match the toggle's second state. The L3
cache row remains unimplemented (documented gap; needs a machine fact).

### [INFERRED] I1 — Hardcoded colors in `src/apps/about/qml/Mavericks.qml` outside theme keys

The memory badge gradient (`#409bcc`/`#1a6180`), badge border (`#e6ffffff`),
badge text (`#ffffff`), memory slot tiles (`#ffffff`/`#808080`/`#c8c8c8`,
`[5, 2]` dash), and the `LinkButton` bezel/text colors (`#d3d3d3`/`#808080`)
are literals with no `looks.*` lookup, so a theme (e.g. Sea Lion Dark) cannot
repaint them — a layer-separation concern under AGENTS.md §3. Whether each
value is pixel-correct against 10.9.5 is not re-verified here; the values are
treated as the current best evidence and left visually unchanged.

### [VERIFIED — solved 2026-12-27] U1 — What More Info… in the  panel opens

Solved across two audits: the  menu itself is HIToolbox's `StandardMenus.nib`
(see V6); its `abtm` item reaches loginwindow's classic panel (V5), and
`AboutThisMac.strings` (loginwindow English.lproj) gives
`MORE_INFO_TOOL_TIP` = "Open %@ for more information about your computer"
and `MORE_INFO_DISABLED_TOOL_TIP` = "This button is disabled because there is
no System Information application." — so **More Info… opens the System
Information application** (`%@` = its name).

**Which window (verified 2026-12-27, receiver side):** System Information
listens on the XPC service `com.apple.systemprofiler`; the message key
`messagestring` == **`showProfileWindow`** makes it activate and perform
`showSystemInfoWindow:` → the **tabbed SPInfoWindow** (SPInfoWindowController
initWithWindowNibName:@"SPInfoWindow"), which centers, is
excludedFromWindowsMenu, has minSize (w, 226.0) and shows the **Overview**
category (SPInfoSystemView) first. A *normal* launch (no message) instead
takes applicationShouldOpenUntitledFile: → NO + flag →
applicationDidBecomeActive: → `showSystemReport:` → the **report window**.
So: classic panel More Info… → **tabbed window**; normal launch → report
window. The sender side (loginwindow's `moreInfoClicked:`) stays unseen —
loginwindow is anti-tamper obfuscated — but the receiver behavior is
decompiled and unambiguous.

**Hard evidence added 2026-12-27 (this audit):**
- The service is real launchd machinery, not just an in-app listener:
  System Information.app's Info.plist declares **`LSLaunchDLabel =
  com.apple.systemprofiler`** and ships
  `Contents/Resources/com.apple.systemprofiler.plist` — a launchd job
  `{Label: com.apple.systemprofiler, MachServices: {com.apple.systemprofiler:
  true}, Program: /Applications/Utilities/System Information.app/...,
  ThrottleInterval: 1}` — so any process can look up the mach service and
  launchd starts the app on demand.
- `SPApp startXPCListener` @0x100001753 creates the listener with
  `xpc_connection_create_listener("com.apple.systemprofiler", …)` +
  `xpc_connection_set_legacy`; `handleXPCMessage:` @0x100001870 reads
  `xpc_dictionary_get_string(msg, "messagestring")`, accepts **only**
  `showProfileWindow` (anything else is syslog'd "unsupported message"),
  sets the static `DAT_10002c1d0 = 1` — the flag that suppresses the
  launch-time `showSystemReport:` in `applicationDidBecomeActive:`
  @0x100001971 — then `activateIgnoringOtherApps:YES` and
  `performSelectorOnMainThread:@selector(showSystemInfoWindow:)`.
  `showSystemInfoWindow:` @0x100001a13 → `SPInfoWindowController
  initWithWindowNibName:@"SPInfoWindow"` → `-[NSWindow makeKeyAndOrderFront:]`.
- The two windows are distinct nibs with distinct titles (nib-dumped):
  **SPInfoWindow.nib** object 62 = title **"About This Mac"**, 586×502,
  styleMask 4103 (unified title+toolbar), toolbar identifier
  `AboutThisMacToolbar`; **SPWindow.nib** object 348 = title **"System
  Information"**, 751×498, styleMask 15, FrameAutosaveName `SystemProfile`
  (the report window, SPWindowController with the data-type outline).
- `showSystemReport:` @0x10000e521 goes through `NSDocumentController`
  (`newDocument:` when no document exists, then `showWindows`); Info.plist's
  CFBundleDocumentTypes name the document class **SPDocument** (types .spx
  "System Report", .spreporter "System Reporter").
- The classic panel's wiring is archived in the **unencrypted**
  AboutThisMac.nib (Essentials copy): NSButton#38 'More Info...'
  {{87, 49}, {133, 28}} LucidaGrande 11 has outlet connector #156
  (`moreInfoButton`) and **control connector #180: source NSButton#38 →
  destination AboutThisMacController, label `moreInfoClicked:`**.
- A byte-wide search for `showProfileWindow` across BaseSystem.dmg and the
  **full 6.4 GB Essentials.pkg payload** finds the string **only inside
  System Information.app itself** — the sender's copy lives in loginwindow's
  encrypted binary, so the send itself remains unverifiable statically; the
  launchd job + single accepted message + the suppression flag exist
  precisely for the launch-then-message flow More Info… uses.

**Button titles (verified from the nibs 2026-12-27):** the classic panel's
button is archived as **`More Info...` with three ASCII periods**
(AboutThisMac.nib NSButton#38, {{87, 49}, {133, 28}}, LucidaGrande 11,
action `moreInfoClicked:`); the tabbed window's Overview button is
**`System Report…` with the ellipsis character** (SPInfoSystemView.nib
NSButton#13, {{303, 24}, {114, 28}} → top-left y=238 in the 290-high view,
outlet `_reportButton`, action **`newReportPressed:`** → the report window),
beside `Software Update…` ({{419, 24}, {125, 28}}, action
`osUpdatePressed:`).

**Port wiring (fixed 2026-12-27):** `[about_classic].more_command =
["darwinism-about", "--tab", "overview"]` (classic More Info… → tabbed
window) with word `more = "More Info..."`; `[about].report_command =
["darwinism-system-information"]` with word `system_report =
"System Report…"` for the tabbed Overview button (Mavericks.qml). The old
single `more_command` shared by both buttons was wrong.

Previously noted, still true: `AboutThisMacController`'s
implementation binary is not in the local extractions (the class string
appears only in the localized nibs; no local package — Essentials.pkg's full
payload, BaseSystem.dmg, BaseSystemBinaries.pkg and AdditionalEssentials.pkg
were all searched).

**[UNKNOWN — HARD BLOCKED, evidence recorded 2026-12-27]** Why the
controller logic (the `moreInfoClicked:` sender side, the L3-row show
condition, the License-Agreement-vs-Warranty pick) cannot be verified from
the local installer artifacts: the only loginwindow binary
(`Essentials.pkg` → `System/Library/CoreServices/loginwindow.app/Contents/MacOS/loginwindow`,
838,896 bytes) is **fully encrypted at rest**. Every section content —
`__text` (LC_MAIN entryoff `0x55c0` points into encrypted bytes that
disassemble as garbage), `__cstring`, `__objc_classname`, `__objc_methname`,
`__objc_const`, `__objc_selrefs` — is high-entropy ciphertext; the region
between the load commands (end `0x1ca8`) and `__text` (`0x55c0`) is zeros
plus ciphertext with no plaintext loader stub. A byte-wide search of every
binary in BaseSystem.dmg, Essentials.pkg (full payload), BaseSystemBinaries
and AdditionalEssentials finds `AboutThisMacController` / `moreInfoClicked:`
**only inside the localized AboutThisMac.nib files** — no unobfuscated copy
exists locally. The decryption key is not present in any payload artifact
(the installer decrypts the binary at install time), so IDA Pro/Ghidra see
the same ciphertext and static deobfuscation is not possible from these
artifacts. Needed to lift the block: a decrypted/running 10.9.5 loginwindow
binary (e.g. dumped from a live system's memory) or the installer's
decryption key. No behavior was guessed from the encrypted binary.

**[VERIFIED — new this audit] AboutThisMac.strings details implemented**:
the full key list was decoded (binary plist). Beyond the formats already
recorded: `MORE_INFO_TOOL_TIP` = `Open %@ for more information about your
computer` and `MORE_INFO_DISABLED_TOOL_TIP` = `This button is disabled
because there is no System Information application.` (the classic panel's
More Info… button is **disabled when System Information.app is absent**);
`SOFTWARE_UPDATE_TOOL_TIP` = `Open %@ to check for updated software` and
`SOFTWARE_UPDATE_DISABLED_TOOL_TIP` = `This button is disabled because there
is no Software Update application.` (same pattern for Software Update…);
`ABOUT_BOX_BUILT-IN_MEMORY` = `Built-in`; `ABOUT_BOX_SINGLE_PROCESSOR_FIELD_FORMAT`
/ `ABOUT_BOX_MULTIPLE_PROCESSORS_FIELD_FORMAT` = `%@`. The nib also
archives the classic panel's Software Update button as **`Software Update...`
with three ASCII periods** (NSButtonCell object 105) — fixed in
`[about_classic.words].update` (was the ellipsis character) with a test
assertion. The tooltips themselves are not yet rendered (Shell.PushButton
has no tooltip support) — recorded here as verified facts and a known port
gap.

**[VERIFIED — new this audit] AboutThisMac.nib connector inventory**
(loginwindow English.lproj, keyed archive decoded): the File's Owner is
`AboutThisMacController` (NSCustomObject, class name string object 3).
Outlets: `_buildField`, `aboutMacPanel`, `allRightsReservedField`,
`copyrightField`, `initialFirstResponder`, `l3CacheField`,
**`launchingProfilerProgress`**, **`launchingProfilerTextField`**,
**`launchingSoftwareUpdateProgress`**, **`launchingSoftwareUpdateTextField`**,
`memoryField`, `memoryLabel`, `moreInfoButton`, `osBrandImage`,
`processorField`, `processorLabel`, `softwareUpdateButton`,
`startupDiskField`, `startupDiskLabel`, `topHalfGroupView`. Actions:
**`moreInfoClicked:`**, **`softwareUpdateClicked:`**, **`toggleBuildField:`**.
The `launchingProfiler*` pair is the panel's own 'Opening %@…' feedback
(progress bar + text field) shown while the profiler launches — confirming
More Info… starts System Information from the panel itself. The controller
binary search was extended this audit: loginwindow's linked frameworks
`login.framework`, `LoginUIKit.framework`, `AppleSystemInfo.framework`,
`IASUtilities.framework` and `SystemAdministration.framework` were all
checked — none contains the class (loginwindow's own binary has no
AboutThisMac strings at all), so the class remains **[UNKNOWN]** and no
behavior was guessed from it.

### [VERIFIED] U2 — Toolbar selection artwork (SOLVED this audit)

The nine-part selection image is resource **pxm# 5470 (`0x155e`), name
`ToolbarSelectionWell`**, in
`System/Library/Frameworks/Carbon.framework/Versions/A/Frameworks/HIToolbox.framework/Versions/A/Resources/Extras2.rsrc`
(inside BaseSystem.dmg; SHA-256
`19b1c4e4ca09407af081f607e0d97e0ea65ebf9ef44ecd4aa66d6cd025ca6557`, now
pinned in `looks/sea-lion/needed-files.txt`). HIToolbox's theme table
(tdat id 1, entry 435) maps the toolbar selection well to this pxm#; the
AppKit binary references the name twice.

Format (verified against HIToolbox `SetupPlotDataCG`/`_HIThemeCreateCGImage`
disassembly and by exact length arithmetic, 1914 bytes):
- 0x18-byte header, little-endian u16s: flags@2 = 4, part bounds
  top/left/bottom/right @4/6/8/0xa = 0,0,7,7 (the part is 7×7), part count
  @0x16 = 9;
- 9 mask planes × 14 bytes — one big-endian u16 per row, MSB-first, bit set =
  pixel drawn (all rows 0xFE00 here, i.e. all 7 pixels drawn);
- 9 sub-images × 196 bytes — 7×7 pixels, **premultiplied RGBA with alpha
  last** (kCGImageAlphaPremultipliedLast, confirmed via
  `IsThemeDataOpaque` → bitmapInfo).
- 24 + 9×14 + 9×196 = 1914 = the exact resource length. Parts tile a 3×3
  grid row-major (0 = top-left … 8 = bottom-right) → a 21×21 image.

Artwork: uniform ~10% black interior (α ≈ 0x19), 1px dark top inner shadow
(α ramp to 0x74), 1px white bottom inner highlight (RGB = A premultiplied,
to 0x7e), dark side edges (α ≈ 0x3a), rounded corners (α → 0). Only a 1x
source exists.

**Fixed, then superseded by U2b's resolution**: `make_theme.py` gained
`decode_pxm_list()` + `copy_toolbar_selection_picture()` (writes
`images/about-tab-selected.png`) and the `[about]` theme key
`tab_selected = { image = "images/about-tab-selected.png", slice = [7, 7, 7, 7] }`.
`Mavericks.qml`'s `TabButton` now paints the procedural `ToolbarWellItem`
from the `tab_well_*` keys (U2b below) and keeps this picture only as the
fallback for themes without those keys. Unit-tested in
`tests/test_about_theme.py`. See **U2b** below for the verified AppKit
decision chain that determines when this picture is actually used.

### [VERIFIED] U2b — Toolbar selection-well decision chain (AppKit 10.9.5 disassembly)

Resolved this audit by disassembling AppKit (BaseSystem.dmg copy,
vmaddr == fileoff) with llvm-objdump plus a Mach-O symtab/bind/msgref
resolver. All addresses are AppKit `__TEXT` vmaddrs.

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

**Consequence for the port — [VERIFIED, superseded]** (see the resolved
item below): the earlier assumption that the active-window well is "the same
design" as pxm# 5470 was wrong in detail — the CoreUI well is a **procedural
gradient drawing**, not a nine-part bitmap, and it is vertically symmetric
(no top-shadow/bottom-highlight asymmetry).

**[VERIFIED — RESOLVED 2026-12-27] the CoreUI ToolbarItemWell is fully
procedural; there are NO ArtFile.bin/SArtFile.bin renditions to extract.**
Resolved by decompiling CoreUI 10.9.5 (Ghidra headless + llvm-objdump +
lazy-bind table) end to end:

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
4. **State selection** (re-verified this audit): `_NSDrawToolbarSelectionWell`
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

### [VERIFIED] U5 — Tab-button label metrics, pressed-label shadow, legend swatches (AppKit/System Information 10.9.5 disassembly, 2026-12-27)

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
Grande on 10.9). The port's `about_button` = 11pt matches; the plain
theme's former size 12 was corrected to 11.

**Item width.** `-[NSToolbarItem _interlabelPadding]` @`0x75e872` returns
**0.0** (`xorps xmm0`). `_widthRequiredForLabelLayout` @`0x75fa76`
(Ghidra: `decomp/ak1_75fa76.c`) = interlabelPadding + Σ over label views
of `[labelView cell] cellSize`.width (display-scale rounded), then the
max over `[item _allPossibleLabelsToFit]` (each candidate label is set on
the last label view's cell and measured). So the item's content width is
the widest possible label's cell size; the remaining per-item padding
comes from `NSToolbarView`'s metrics (`__NSToolbarMetricsGetDefault`
@`0x1380e6` → `defaultAquaMetrics` @`0xa45330` for this
baseline-showing Aqua toolbar; the field-level split is not fully
decoded — the port's `+12` total padding remains [INFERRED]).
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
previously painted a full-tab `tab_pressed` overlay; that had no
counterpart and was replaced by a 1pt-down shadow copy of the label
(`tab_label_shadow_color`, hard-edged approximation of the blurred
original — the blur itself is not reproducible with plain QML Text).

**Legend swatches.** `-[SPInfoCapacityBarLabel drawRect:]` @`0x10000b9fd`:
saveGraphicsState; stroke color = `colorWithDeviceWhite:0.0 alpha:0.5`
(black @ 50%); fill = the shared color-table color for `[self
colorIndex]` (`FUN_10000b975`); `NSInsetRect(bounds, 0.5, 0.5)`;
`+[NSBezierPath setDefaultLineWidth:0.5]`; `fillRect:` then `strokeRect:`
on the inset rect; restoreGraphicsState. So each 10×10 swatch is the
category color with a **0.5pt black-50% hairline border** — the port's
former opaque `separator_color` 1pt border was replaced by
`storage_swatch_border_color` = `#80000000` (QML borders are
integer-width and inside the rect; the 0.5pt hairline is approximated by
a 1pt half-black edge).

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
`Mavericks.qml` matches this element-for-element (verified this audit;
no changes needed). _values[5]/[6] (black) and table index 8 (#e9e9e9)
are never set by `scanDone:` and unused by the loop.

### U3 — Storage dynamic disk/partition cells (binary side solved; data side is a port limitation)

The binary side is **[VERIFIED]** (earlier audits, recorded above):
`SPInfoDiskCell` drawRect: @`0x10000add8` (#f2f2f2 cell fill),
`SPInfoPartitionCell setPartition:` @`0x1000086a0` (capacity==0 → empty;
locked → the size alone; else `DISK_FREE_CAPACITY` with both sizes at
flags 0), `scanDone:` @`0x1000091c2` (legend sizes flags 0; bar fractions
music/video/image/apps/backups with the Time-Machine-disk special case and
Other clamped ≥ 0), `SPInfoCapacityBarView` drawRect: @`0x10000aeb7` (full
recipe with constants), and `SPInfoDisk displayName` @`0x100009696`
(flags 0x440000, fusion→flash→RAID key order) are all decompiled and
implemented. What remains open is not REA: Linux `storageStats()` has no
partition model or Spotlight per-category usage, so complete Storage
content is a port data limitation, and `SPInfoDisksView`'s nib frame
layout for multi-disk lists was not separately dumped.

### U4 — Carried items, reclassified (this audit)

These are no longer open REA questions; each is either verified OS X
behavior with a documented port limitation, or a platform issue outside
AppKit parity scope:

- **Storage window decoration** — [VERIFIED] OS X behavior: the real
  Storage view's resize indicator is AppKit's own; the port renders the
  compositor's fullscreen arrow instead. Documented port limitation
  (Wayland server-side decoration boundary), not an unknown.
- **Show Spelling and Grammar** — [VERIFIED] enabled in Mavericks'
  System Information edit menu; the port greys it because no spelling
  panel exists on the Linux stack. Documented port limitation (missing
  NSSpellChecker equivalent), not an unknown.
- **GUI Save formats** — [VERIFIED] `.spx` (XML, UTF-8), RTF, and UTF-16
  plain text; `SPDocument::dataOfType:error:` @`0x3f009958` already
  analyzed in a previous audit.
- **`load glyph failed err=6 … glyph=65535` warning** — [VERIFIED] a
  Qt/FreeType platform-font issue on the live Wayland session, not an OS X
  behavior question; tracked as a port platform bug.
- **Classic About panel menu publishing on Wayland** — [VERIFIED] port
  limitation of the Wayland global-menu protocol (the panel does not
  publish its complete menu); OS X behavior itself is documented in
  `docs/about-this-mac-mavericks.md`.
- **Rendering equivalence (Qt/QML vs AppKit rasterization, dithering,
  animation curves)** — [VERIFIED] as far as each individual metric was
  extracted (fonts, colors, geometry, timing constants throughout this
  spec); absolute pixel-identity of the rasterizer is a port-quality goal,
  not a resolvable REA item.

The only genuinely open REA targets that remain are the ones marked
[UNKNOWN] inline above (U1's loginwindow sender side — hard-blocked on the
encrypted loginwindow binary, evidence recorded inline); U2b's CoreUI
ToolbarItemWell target is **resolved** (procedural drawing, see U2b); U3's
remaining gap is a Linux data limitation, not an REA target.

## STAGE 2 actions taken (this audit)

1. Restored accidentally truncated `meson.build` and `README.md` (V2).
2. Removed the Apple-derived `resources/*.png` and `menu_assets.qrc` from Git;
   theme-installer now extracts CoreUI image 0943 (`menu-allround`, 1x and 2x)
   into the theme's `images/` and exposes it as
   `[system_information] menu_background`; `menu_style.cpp` loads it from the
   theme directory and falls back to a logged procedural fill when absent (V1).
3. Pinned an explicit light palette in `tests/test_system_information_window.cpp`
   so the light-facet pixel assertions are independent of the ambient desktop
   theme (V3).
4. Updated `docs/themes/programs.md` for the current key set and added the
   `[system_information]` table documentation (V4); recorded the loginwindow
   findings in `docs/about-this-mac-mavericks.md` (V5).
5. Re-ran `meson compile -C build` and the full `meson test -C build` suite;
   results recorded in `docs/about-this-mac-mavericks.md`.

## Continuation audit (installer re-verification, same task)

Re-verified the installer-dependent details against the local 10.9.5 installer
(`/home/inkatail/Pobrane/Install OS X Mavericks.app`; BaseSystem.dmg fully
extracted at `/tmp/bs-full/`, Essentials.pkg payload at
`/home/inkatail/.cache/about-rea/essentials-full/`):

1. **U2 solved, then superseded by U2b (resolved)** — located pxm# 5470
   `ToolbarSelectionWell` in HIToolbox's `Extras2.rsrc`, decoded its format,
   and wired it through the theme-installer (`decode_pxm_list`/
   `copy_toolbar_selection_picture`, `[about] tab_selected` image key).
   `Extras2.rsrc` pinned in `needed-files.txt` with its SHA-256. Disassembly
   of AppKit's `_drawSelectionIndicatorInRect:clipRect:` proved the About
   This Mac window (styleMask `0x1007`, plain `NSWindow`) takes the CoreUI
   `ToolbarItemWell` path with `state=normal`/`inactive`, and pxm# 5470 is
   only the HUD/custom-drawing fallback. The follow-up blocked
   pixel-extraction target was then **resolved**: the CoreUI well is fully
   procedural (5 vertical 3-stop gradient strips, normal/inactive color
   sets) — see U2b for the complete verified algorithm; no ArtFile/SArtFile
   rendition exists.
2. **V6** — decoded the full  menu template from `StandardMenus.nib` and
   reordered `sea-lion.toml`'s `logo_menu` to match (Software Update… added,
   App Store…/System Preferences… regrouped, Lock Screen removed as absent
   from 10.9).
3. **V7** — decoded `AboutThisMac.strings` and `SystemVersion.plist`; fixed
   `[about_classic]`'s footer (hyphen in `1983-2014`, two spaces in
   `All Rights Reserved.  License Agreement`) and `version_lines`
   (`Version {os_version}` / `Build {kernel}`, host-name line dropped).
4. Extended `tests/test_about_theme.py` (synthetic pxm# decoder test,
   missing-file refusal, needed-files checksum, logo_menu/classic config
   assertions, TabButton QML fragments) and re-ran the suite.

## Text and text-interaction audit (System Report window)

A focused audit of `src/apps/system-information/` text rendering, formatting
and interaction against the 10.9.5 installer, with live input tests on the
running Wayland session.

### [VERIFIED] SPWindow.nib report text view, decoded this audit

`System Information.app/Contents/Resources/English.lproj/SPWindow.nib`
(binary plist, BaseSystem.dmg) archives the report `NSTextView` (object 208,
frame 587×192) with:

- **Cursor**: the enclosing clip view archives an `NSCursor` whose image is
  `file:///Applications/Xcode.app/.../DVTIbeamCursor.tiff`, hotspot `{4, 5}` —
  the report text shows the **I-beam cursor**.
- **Selection attributes**: `NSBackgroundColor` = the named system color
  `selectedTextBackgroundColor`, `NSColor` = `selectedTextColor` (catalog
  "System") — not custom RGB.
- **Link attributes**: `NSColor` = calibrated RGB **0 0 1** (pure blue),
  `NSUnderline` = 1 (single).
- **Drag types** (11): NSString, RTF, RTFD, HTML, PDF, TIFF, PICT, EPS,
  NSColor, NSFilenames, CorePasteboardFlavorType 0x6D6F6F76 ("moov").
- `NSTextContainer` (object 221): its **only** archived keys are `NSWidth =
  587`, `NSTCFlags = 1` (width tracks the view — long values wrap; the port's
  `WidgetWidth` wrap matches), `NSTextView`, `NSLayoutManager`. No `NSPadding`
  key; the text view (object 208) archives no `NSInset` key either.
- `NSLayoutManager NSLMFlags = 38`; `NSDefaultParagraphStyle = null` (natural
  line height, no custom paragraph style); `NSPreferredTextFinderStyle = 1`;
  `NSTVFlags = 6` (raw archived value; the selectable/non-editable/rich/
  usesFontPanel reading was established in the earlier audit).

### [VERIFIED] Report pane margins, resolved by AppKit disassembly (10.9.5)

The exact inset/padding of the report text was resolved by disassembling
10.9.5 AppKit (BaseSystem.dmg) with llvm-objdump plus a Mach-O ObjC metadata
resolver (`/tmp/objc_resolve.py`) and selref/CFString decoders:

- **textContainerInset = {0, 0}**. `-[NSTextView(NSPrivate)
  _commonInitIvarBlock]` (0x1512fc) stores `$0x0` to both doubles of the
  `textContainerInset` ivar (0x151366–0x151375). `-[NSTextView initWithCoder:]`
  (0x1e6d0a) calls `_commonInitIvarBlock` first (selector resolved at
  0x1e6d3c), then decodes `NSInset` only `containsValueForKey:` (0x1e6e2e →
  conditional `decodeSizeForKey:` at 0x1e6e51). The nib has no `NSInset` key,
  so the inset stays {0, 0}.
- **lineFragmentPadding = 5.0**. `-[NSTextContainer _commonInit]` (0xea218)
  stores the double 5.0 (`movabsq $0x4014000000000000`, 0xea243) to the
  `_lineFragmentPadding` ivar. `-[NSTextContainer initWithCoder:]` (0x1e8b52)
  calls `_commonInit` first (0x1e8b92), then decodes `NSPadding` only when
  present (0x1e8c4d conditional, key CFString "NSPadding" at 0xd5a9f8). The
  nib has no `NSPadding` key, so the padding stays 5.0. The padding applies
  to **both** sides of every line fragment.
- **Origin**: `-[NSTextView textContainerOrigin]` (0x1e93b0) starts from the
  inset and delegates to `__NSCalculateContainerOrigin` (0x1eb7e7), which
  takes the top-left branch (origin = inset + bounds.origin) whenever the
  used rect plus insets fills the view or the container matches the view —
  the width-tracking container here. Short content is **not** vertically
  centered in this configuration; the first line starts at the pane's top
  edge. (The 0.5 centering constant at 0xa3f070 only enters when the
  container itself is larger than the view, the non-tracking dimension.)
- **Port fix**: `window.cpp` now sets `document()->setDocumentMargin(0)` and
  keeps the 5 points (scaled by body/13 like the window's other nib metrics)
  as left/right **viewport margins** on `MacReportText`
  (`set_line_fragment_padding`), which narrows the wrap width exactly as
  lineFragmentPadding does. The previous `documentMargin(10)` wrongly pushed
  the text 10 px down from the top and 10 px in from the left. Offscreen
  probes confirmed Qt lays out and wraps against the reduced viewport and
  that `cursorRect` stays viewport-relative.
- **Tab stops**: every report row paragraph carries its own measured
  NSTextTab (SPSupport, verified earlier), mirrored by the port's per-block
  `setTabPositions`; the document-wide `setTabStopDistance(120)` is a
  fallback no report row reaches. AppKit's default `defaultTabInterval` was
  not resolved to a number this audit (the nil-source
  `_initWithParagraphStyle:` path stores no explicit value); it does not
  affect report content.

### [VERIFIED] Text interaction, tested live on the Wayland session

Real pointer input was injected with a purpose-built `zwlr_virtual_pointer_v1`
client (protocol XML authored, bindings via `wayland-scanner`) against a probe
`QTextEdit` (read-only, `TextSelectableByMouse|Keyboard`) mapped on the live
Wayfire session; the probe logged every selection change:

- click 1 → caret placement; click 2 (120 ms later) → **word selection**
  ("world"); click 3 → **paragraph selection** ("hello world foo bar",
  anchor 0, position 20 — the whole first paragraph). Continued clicking
  alternates word/paragraph (4th = word, 5th = paragraph).
- Qt 6.12 implements this natively (a Press following a DblClick within the
  double-click interval escalates to paragraph selection), so **double-click
  word and triple-click paragraph selection already match NSTextView** — no
  code change was needed. Offscreen event-injection probes confirmed the
  mechanism (raw Press/DblClick sequences).
- The viewport cursor of a read-only selectable `QTextEdit` is
  `Qt::IBeamCursor` (shape 4) — matches the nib's archived I-beam.
- **[INFERRED]** Tab in a read-only `QTextEdit` is not consumed (not editable)
  and moves keyboard focus, as a read-only `NSTextView` passes Tab up the
  responder chain into the key-view loop. Not separately live-tested.
- **[VERIFIED limitation]** Copy puts `text/plain`, `text/html`,
  `text/markdown` and ODF on the clipboard (Qt); the original writes NSString,
  RTF, RTFD, HTML, PDF, TIFF, PICT, EPS, NSColor, NSFilenames, "moov" (nib drag
  types above). Mac pasteboard formats cannot be reproduced on Linux; the
  plain-text content is what carries over. Not changed.

### [VERIFIED] Wording audit against all reporter strings

All 332 `word()` keys in `report.cpp`/`window.cpp` were compared against 1484
keys parsed from every reporter bundle's English `Localizable.strings`
(29 bundles in BaseSystem.dmg + SPSupport + the Essentials-only reporters
SPUSBReporter, SPPrintersSoftwareReporter, SPEthernetReporter, SPWWANReporter,
SPPrintersReporter extracted from the Essentials.pkg payload — SPUSBReporter
and SPStorageReporter do not exist in BaseSystem). Every key collision was
resolved in context (the same key means different things in different
reporters; e.g. `path` = "Location" in SPFrameworksReporter but "Path" in
SPPrintersSoftwareReporter, which is the row the port uses). Results:

- 34 direct key/value matches; all apparent mismatches were cross-reporter
  key collisions whose values match in context (Fibre Channel/SAS "Speed" =
  `spfibrechannel_portspeed`/`spsas_portspeed` = "Speed"; USB device speed =
  `device_speed` = "Speed" with values "Up to 1.5/12/480 Mb/sec",
  "Up to 5 Gb/sec" — the port's dynamic format reproduces these exactly;
  Printer Software columns `info path` = "Path", `info version` = "Version";
  memory columns `dimm_size`/`dimm_type`/`dimm_status` = "Size"/"Type"/"Status";
  Hardware Overview rows match SPPlatformReporter: "Model Name", "Model
  Identifier", "Processor Name", "Processor Speed", "Number of Processors",
  "Total Number of Cores", "Memory", "Serial Number (system)", "Hardware UUID";
  Logs rows match SPLogsReporter: "Size", "Last Modified", "Location",
  "Source").
- **One real mismatch, fixed**: the Hardware RAID set row used the word key
  `size` ("Size", plain.toml's memory-module word) where SPHardwareRAIDReporter
  names the set's total `groupTotalCapacity` = **"Capacity"**. The row now
  uses the `capacity` key (plain.toml already carries `capacity = "Capacity"`,
  which sea-lion.toml inherits via `based_on = "plain"`).
- **USB bus names, fixed**: the port invented "USB Full-Speed Bus", "USB
  Low-Speed Bus" and "USB SuperSpeed Bus", which match no original string.
  SPUSBReporter names the root hub simulations "USB Bus" (OHCI/UHCI), "USB
  Hi-Speed Bus" (EHCI), "SuperSpeed USB Bus" (XHCI), "USB 3.0 SuperSpeed Bus",
  "USB 3.0 Hi-Speed Bus", "Remote USB Bus". The port now uses "USB Bus"
  (≤12 Mb/sec), "USB Hi-Speed Bus" (480), "SuperSpeed USB Bus" (5000);
  ≥10 Gb/sec keeps "USB SuperSpeed+ Bus" as a documented port extension
  (10.9 predates it). **[INFERRED]** the speed→controller mapping is the
  port's own; the original maps by IORegistry simulation name.
- **[VERIFIED — solved this audit] L2/L3 cache row selection.** Disassembling
  SPPlatformReporter's `cpuDictionary` (10.9.5 binary, BaseSystem.dmg)
  resolved the variant selection completely. With X = logical processors
  sharing the cache (qword at `hw.cacheconfig` buffer +16 for L2, +24 for
  L3), V = cache size (dword at `hw.cachesize` buffer +16/+24), B =
  `hw.logicalcpu`/`hw.packages` (logical per package), C = `hw.packages`,
  D = `machdep.cpu.core_count` (falls back to `cores_per_package`):
  - L2 (gated on the `HW_L2CACHESIZE` mib sysctl and X != 0):
    X == B·C → `l2_cache` = "L2 Cache"; X == B → `l2_cache_share` =
    "L2 Cache (per Processor)"; X == 1 or B/X == D → `l2_cache_core` =
    "L2 Cache (per Core)"; otherwise C ≥ 2 → `l2_cache_share` with the size
    scaled V·B/X, C < 2 → `l2_cache` with V·B·C/X (the single-package
    fallback falls through into the plain-key store — verified in the
    disassembly at 0x21ed–0x2202).
  - L3 (gated on `HW_L3CACHESIZE`, Y != 0): Y == B·C → `l3_cache` =
    "L3 Cache"; Y == B → `l3_cache_processor` = "L3 Cache (per Processor)";
    otherwise C ≥ 2 → `l3_cache_processor` with W·B/Y, C < 2 → `l3_cache`
    with W·B·C/Y (same fall-through, 0x22e1–0x22f0). No per-Core L3 variant
    exists. The .strings keys `l2_cache_size`/`l3_cache_size` ("per CPU")
    have no CFString reference in the 10.9.5 binary — unused there.
  - **[INFERRED]** the exact sysctl struct layouts (which field is the
    sharing count vs the size) are deduced from the comparisons; the
    selection logic itself is verified instruction-by-instruction.
  - Port: `report.cpp` `add_cache_row()` implements this with Linux
    equivalents (sysfs `size` + `shared_cpu_list` of cpu0's cache indexes,
    /proc/cpuinfo topology); `plain.toml` gained `l2_cache`,
    `l2_cache_core`, `l2_cache_share`, `l3_cache_processor` with the
    reporter's exact English strings. Functional test in
    `tests/test_system_information_window.cpp` recomputes the expected
    label independently from the same machine facts; live `--text` output
    on the audit machine shows "L2 Cache (per Core): 4 MB" /
    "L3 Cache: 16 MB" as the algorithm predicts.

### [VERIFIED] Font hinting fixed

The application font (set in `main.cpp` from the session's face) carried no
hinting preference, while every other Aqua program in the repo (finder,
messages, ical, aqua, and this app's own menu style) sets
`QFont::PreferNoHinting` per AGENTS.md §2 ("light/no aggressive Linux
hinting"). The setup moved into `Session::applyApplicationFont()` (session.cpp,
linked into the test binary) and now sets `PreferNoHinting`; `main.cpp` calls
it. Font sizes (11 pt rows / 13 pt report-root titles) were verified in the
earlier audit. **[INFERRED]** line spacing: both sides use the font's default
leading (nib archives `NSDefaultParagraphStyle = null`; Qt uses
`QFontMetrics::lineSpacing()`), but FreeType vs CoreText metric
interpretation is not proven pixel-identical — needs a reference capture.
Kerning: both shapers apply the font's kerning by default **[INFERRED]**.

### [RESOLVED 2026-12-27] Text selection color

The nib archives the selection as the named system colors
`selectedTextBackgroundColor`/`selectedTextColor`. Resolved this session —
see "Aqua system-color resolution chain" below: System.clr was fully decoded
with pytypedstream (it holds legacy NeXT grays, NOT the Aqua values), the
AppKit resolution chain (NSDynamicSystemColor → mapping table →
NSUserDefaults key AppleHighlightColor/AppleHighlightedTextColor →
__NSColorFromDefault "r g b [a]" parse) is verified, and CoreUI's factory
fallback for the highlight is verified as (0.70979, 0.83529, 1.0, 1.0) ≈
#b5d5ff, and the factory value is now fully verified statically via
HIToolbox's `gHiliteRGB` static initial value (identical #b5d5ff) — see
"Aqua system-color resolution chain" below. The port keeps its ambient
selection highlight (a user's chosen color wins; #b5d5ff is the verified
factory default).

### Fixes and verification (this audit)

1. `Session::applyApplicationFont()` (new, session.cpp/hpp) sets the app font
   with `QFont::PreferNoHinting`; `main.cpp` calls it. Tested in
   `tests/test_system_information_window.cpp` (family, pixel size, hinting
   preference from a synthetic settings file).
2. RAID set row label `size`→`capacity` (report.cpp), matching
   `groupTotalCapacity` = "Capacity".
3. USB bus names aligned to SPUSBReporter's verified root hub names
   (report.cpp `bus_name` + `data/config/plain.toml` `usb_bus*` keys).
4. `tests/test_system_information.py` gained `test_mavericks_wording_regressions`
   (source-level guards for the RAID label, USB bus names and the hinting
   preference); `tests/meson.build` passes the source/config dirs to it.
5. `meson compile -C build` clean; `meson test -C build --print-errorlogs`
   **15/15 OK** (both new tests verified running: the C++ binary contains and
   executes the font test; pytest runs the wording test).

## Storage tab audit — nibs + capacity-bar color table [VERIFIED 2026-12-27]

Decoded `SPInfoHardDiskView.nib`, `SPInfoDiskCell.nib`, `SPInfoPartitionCell.nib`
and disassembled the capacity-bar color helper. Binary SHA-256 822caed2….

### View level [VERIFIED]
- `SPInfoHardDiskView` 586×494. Scroll view `_scrollView` {{-1,60},{587,435}}
  (top-left x=-1, y=-1, 587×435 — it overhangs the view by 1pt left/top) with a
  **visible classic 15pt vertical scroller** {{571,1},{15,433}} (design-time
  NSvFlags 256, not hidden — unlike the Displays scroll view); doc view
  `SPInfoDisksView _baseView` {569,435}; clip view {{1,1},{585,433}}.
- "Disk Utility…" `_diskUtilButton` {{450,12},{122,32}} → top-left (450,450),
  122×32, action `diskUtilPressed:`, font .LucidaGrandeUI 13.

### Disk cell [VERIFIED] (design 568×149)
- `_titleField` {{7,-13},{121,52}} — multiline capacity/type text, font
  .LucidaGrandeUI **11.0 regular** (the DISK_SIZE* formats: "%@\nDisk",
  "%@\n%@ Disk", "%@\nSolid State Drive", "%@\nSolid State %@ Drive",
  "%@\nRAID Storage", "%@\nFlash Storage", "%@\nFusion Drive", plus EXT_*).
- `_iconView` {{28,39},{80,80}} → top-left y=30, 80×80 drive icon, editable
  (drag-out pasteboard types archived).
- `_partitionsBox` NSBox {{124,3},{447,114}} → top-left y=32, 447×114
  (NSBoxType 0, NSBorderType 0, content view {447,114}).
- `_separatorLine` SPInfoSeparator {{0,132},{568,6}} → top-left y=11, 6pt.

### Storage drive icon — where the 80×80 picture comes from [VERIFIED 2026-12-27]

Decompiled this audit (Ghidra SysInfo project + objc_resolve.py); the port
previously used CoreTypes' `SidebarInternalDisk.icns`, which is wrong:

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
- **Fixed**: `make_theme.py` `ABOUT_DISK_PICTURE = "Internal.icns"` sourced
  from the new `IOSTORAGEFAMILY_RESOURCES` constant (the other About
  pictures still come from CoreTypes); `copy_about_pictures` carries the
  source directory per picture; `needed-files.txt` gained the Essentials pin;
  `tests/test_about_theme.py` creates the kext directory in its synthetic
  root, asserts the disk pixel comes from it, and pins the checksum.

### Partition cell [VERIFIED] (design 426×112)
- `_titleField` "Partition Name", .LucidaGrandeUI **12.0**.
- `_capacityBar` = **SPInfoCapacityBarView** {{31,49},{348,20}} (348×20).
- `_waitSpinner` NSProgressIndicator {{13,51},{16,16}} (while the profiler scans).
- `_infoBox` NSBox {{21,7},{409,38}} → top-left y=67; inside, an NSView {409,38}
  holding the legend: six 10×10 `SPInfoCapacityBarLabel` swatches with
  .LucidaGrandeUI-**Bold 10.0** name texts 13pt high, and `_capacityField`
  (DISK_FREE_CAPACITY = "%1$@ free out of %2$@").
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
  5. "Backups" (outlet `_infoBackupsText`; nib placeholder text) — colorIndex 4 — **#d281c3**
  6. Other (swatch {{314,21}}) — colorIndex 7 — **#e7d741**
  - colorIndex 8 = **#e9e9e9** (light gray; free space — [INFERRED]).
  - Indices 5, 6 read as #000000 (unused/reserved).
- Bar drawing [VERIFIED selectors in `SPInfoCapacityBarView drawRect:`
  @0x10000aeb7]: rounded-rect `bezierPathWithRoundedRect:xRadius:yRadius:`
  segments, `NSGradient initWithStartingColor:endingColor:` +
  `drawInRect:angle:`, `fillRect:`, `addClip`, white/alpha overlays
  (constants seen: 0.8, 0.95, 1.0, 0.05, 0.2, 0.025, 0.33, 3.0, -1.0, -2.0).

### [VERIFIED 2026-12-27 session 4] — Storage runtime logic fully decoded

All previously-[UNKNOWN] targets below were disassembled and resolved this
session (llvm-objdump + ObjC metadata resolver; binary SHA-256 822caed2…).
Ivar offsets verified from `__objc_const` ivar lists (offset slots
dereferenced). Traces saved under `/tmp/traces/` (ephemeral).

#### SPInfoDisk / SPInfoDiskPartition ivars [VERIFIED]
- `SPInfoDisk` (instanceSize 56): `_model` +0x10, `_protocol` +0x18,
  `_capacity` +0x20 (Q), `_isInternal` +0x28 (c), `_isSolidState` +0x29,
  `_isOnboardFlash` +0x2a, `_isRAID` +0x2b, `_isHybrid` +0x2c,
  `_partitions` +0x30.
- `SPInfoDiskPartition` (instanceSize 139): `_mountPath` +0x10, `_name` +0x18,
  `_image` +0x20, `_capacity` +0x28, `_used` +0x30, `_free` +0x38,
  `_isBootPartition` +0x40, `_isMounted` +0x41, `photoSize` +0x48,
  `photoFootprint` +0x50, `videoSize` +0x58, `videoFootprint` +0x60,
  `musicSize` +0x68, `musicFootprint` +0x70, `appSize` +0x78,
  `appFootprint` +0x80, `_isTimeMachine` +0x88, `_encrypted` +0x89,
  `_locked` +0x8a.

#### SPInfoDisk displayName @0x100009696 — disk-cell title decision tree [VERIFIED]
- Capacity → `NSLocalizedFileSizeDescription(capacity, 0, 0)` (imported
  Foundation function, GOT 0x100020208, called via stub 0x100018490).
- Key selection (sequential overwrites, so priority RAID > Flash > Fusion):
  `_isRAID` → `DISK_SIZE_RAID`; else `_isOnboardFlash` → `DISK_SIZE_FLASH`;
  else `_isHybrid` → `DISK_SIZE_FUSION`; else `_isSolidState` →
  protocol-length ? `DISK_SIZE_TYPE_SSD` : `DISK_SIZE_SSD`; else
  protocol-length ? `DISK_SIZE_TYPE` : `DISK_SIZE`. The type name is
  **`_protocol`** (+0x18, offset slot 0x10002bc70 — verified by reading the
  slot; the length check sends `length` through msgref slot 0x100028340,
  whose paired selector slot 0x100028348 holds `length`), nil/empty-checked
  at 0x100009732; the SSD flag comes from offset slot 0x10002bc80
  (`_isSolidState` +0x29) via `cmovne` at 0x100009754.
- If `_isInternal == 0` (external), the key is prefixed via
  `stringWithFormat:@"EXT_%@"` → `EXT_DISK_SIZE*` variants
  (CFSTR `EXT_%@` @0x10002b2b8; branch at 0x100009758–0x100009789).
- Format looked up via `-[NSBundle localizedStringForKey:value:table:]`
  with table `SPInfo` (0x1000097a6–0x1000097c0), then `stringWithFormat:`
  with (sizeString, typeName).
- SPInfo.strings values [VERIFIED]: DISK_SIZE `"%@\nDisk"`,
  DISK_SIZE_TYPE `"%@\n%@ Disk"`, DISK_SIZE_SSD `"%@\nSolid State Drive"`,
  DISK_SIZE_TYPE_SSD `"%@\nSolid State %@ Drive"`, DISK_SIZE_RAID
  `"%@\nRAID Storage"`, DISK_SIZE_FLASH `"%@\nFlash Storage"`,
  DISK_SIZE_FUSION `"%@\nFusion Drive"`, EXT_DISK_SIZE `"External %@\nDisk"`,
  EXT_DISK_SIZE_TYPE `"External %@\n%@ Disk"`, EXT_DISK_SIZE_SSD
  `"External %@\nSolid State Drive"`, EXT_DISK_SIZE_TYPE_SSD
  `"External %@\nSolid State %@ Drive"`, DISK_FREE_CAPACITY
  `"%1$@ free out of %2$@"`, DISK_AUDIO `"Audio"`, DISK_PHOTOS `"Photos"`,
  DISK_MOVIES `"Movies"`, DISK_APPS `"Apps"`, DISK_OTHER `"Other"`,
  DISK_FREE `"Free"`, DISK_ENCRYPTED `"Encrypted Volume"`,
  DISK_CORE_STORAGE `"Internal Storage"`.

#### SPInfoDiskCell setDisk: @0x100007ffe [VERIFIED]
- Early-return if same disk. Enumerates `_partitionViews` (+0xc0),
  `removeFromSuperview` each, `removeAllObjects`.
- Retains new disk (`_disk` +0xb8). For each `[disk partitions]`:
  `+[SPInfoPartitionCell createViewForPartition:]`, add to array,
  `startProfiler:`.
- Second enumeration checks each partition's `image`; if none, sets
  `_iconView` (+0x98) image to `+[NSImage imageNamed:@"HardDisk"]`.
- `_titleField` (+0xa0) `setStringValue:` ← `[disk displayName]` (the
  DISK_SIZE* tree above). **No font change anywhere** — the title stays
  the nib's 11pt regular.

#### SPInfoDiskCell layoutSubviews @0x10000a7a9 / drawRect: @0x10000add8 [VERIFIED]
- layoutSubviews: calls `layoutSubviews` on each partition view, measures
  `[disk displayName]` with `sizeWithAttributes:` (font dictionary from
  `_titleField`'s font), then multiple `setFrame:` on title/icon/
  partitionsBox/separator; reparents partition views into the box
  (`addSubview:` when superview differs) and stacks them via per-view
  `setFrame:`. Exact float rules not fully decoded — [UNKNOWN] remaining
  only for the precise arithmetic constants.
- drawRect:: `saveGraphicsState`, fill a rect with
  `colorWithCalibratedWhite:alpha:` (constants not decoded), `fillRect:`,
  `restoreGraphicsState`, then `super drawRect:`.

#### SPInfoPartitionCell [VERIFIED]
- `layoutSubviews` @0x100008689 is **empty** (pure nib + autoresizing).
- `localizedString:` @0x10000895d = `+[NSBundle bundleForClass:]` →
  `localizedStringForKey:value:table:` with table `SPInfo`.
- `setPartition:` @0x1000086a0: early-return if same partition; retains;
  `_titleField` ← `[partition displayName]` (`SPInfoDiskPartition
  displayName` @0x1000088a8, which references `DISK_ENCRYPTED`
  @0x10002b078 — encrypted partitions get the "Encrypted Volume" wording);
  `_capacityField` (+0xa8) ← `stringWithFormat:` of localized
  `DISK_FREE_CAPACITY` with **both args passed through
  `NSLocalizedFileSizeDescription`** (two stub-0x100018490 calls at
  0x1000087a8/0x1000087b7); if `[partition isLocked]` → skip bar update;
  else `[_capacityBar resetValues]` and, when a profiler exists,
  `setPercentUsed:` = bytesUsed/bytesCapacity.
- `startProfiler:` @0x100008a57: returns if locked; creates
  `SPInfoDiskProfiler`, observes notification `DiskScanCompleted` with
  selector `scanDone:`, `setDiskScanLock:`, `[spinner startAnimation:]`,
  `setHidden:` (show), `[profiler startForPath:[partition mountPath]]`.
- `scanDone:` @0x1000091c2 (notification userInfo dictionary keys
  [VERIFIED]): `musicDiskSpace`/`musicSize` → bar index **0** + `_infoMusicText`;
  `imageDiskSpace`/`imageSize` → index **2** + `_infoPhotosText`;
  `videoDiskSpace`/`videoSize` → index **1** + `_infoMoviesText`;
  `appsDiskSpace`/`appsSize` → index **3** + `_infoAppsText`;
  `backupsDiskSpace`/`backupsSize` (+`isTMDisk`) → index **4** +
  `_infoBackupsText`. Each bar value = `diskSpace / bytesCapacity`
  (divsd by capacity @[rbp-0x40]); each legend size text =
  `NSLocalizedFileSizeDescription(size, 0, 0)`.
- **Backups special rule [VERIFIED]**: if `backupsDiskSpace == 0.0`
  (ucomisd vs const @0x100018b40) **and** `isTMDisk == 1`, the Backups
  value = `bytesUsed − (music+image+video+apps sizes)` clamped ≥ 0
  (sub/cmovb at 0x100009546–0x100009552); otherwise the dictionary values
  are used directly.
- **Other size text [VERIFIED]**: `_infoOthersText` ←
  `NSLocalizedFileSizeDescription(bytesUsed − (music+image+video+apps+
  backups sizes), 0, 0)` clamped ≥ 0 (0x1000095f1–0x100009625). No
  `setValue:forColorIndex:7` call exists — the Other **segment** is
  computed inside the bar's drawRect:.
- Ends with `[_waitSpinner stopAnimation:]`, `[_waitSpinner setHidden:YES]`,
  `[self setNeedsDisplay:]`.
- **Outlet destinations [VERIFIED from nib connectors]**: `_infoMusicText`
  → size field {{24,4},{50,12}}; `_infoMoviesText` → {{82,4}};
  `_infoPhotosText` → {{143,4}}; `_infoAppsText` → {{204,4}};
  `_infoBackupsText` → {{265,4}}; `_infoOthersText` → {{327,4}} — i.e. the
  **second legend row** (y=4, '20GB' design placeholders), NOT the name
  fields. `_capacityField` → {{185,77},{203,16}} (top row, right of
  title). `_titleField` → {{16,77},{171,16}}. The earlier note that
  `_infoBackupsText`'s placeholder was "Backups" was **wrong** — the name
  fields keep their nib-archived localized names (Audio/Movies/Photos/
  Apps/Backups/Other, .LucidaGrandeUI-Bold 10) and are never rewritten.

#### Partition cell nib hierarchy [VERIFIED — corrected this session]
`SPInfoPartitionCell` 426×112 → **outer NSBox #59 {{10,2},{407,107}},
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

#### SPInfoCapacityBarView [VERIFIED]
- Ivars: `_percentUsed` +0x98 (d), `_values` +0xa0 ([9d]).
- `setValue:forColorIndex:` @0x10000967e: bounds-check `index <= 7`
  (`cmp rdx,7; ja skip`), stores `values[index]`. **Index 8 (free) can
  never be set** — it is computed in drawRect:.
- `setPercentUsed:` @0x100008a45: plain double store to +0x98.
- `resetValues` @0x1000089d9: zeroes all 9 doubles + percentUsed.
- `isFlipped` returns YES (@0x1000085c5) — bar coordinates are top-left.
- `drawRect:` @0x10000aeb7 structure [VERIFIED selectors + constants]:
  1. `saveGraphicsState`; bounds → `bezierPathWithRoundedRect:xRadius:
     yRadius:` with radius **3.0** (@0x100018b48) → fill with
     `colorWithDeviceWhite:0.9 alpha:1.0` (@0x100018bd0/0x100018b98) —
     the track.
  2. Inset bounds (−1.0/−2.0, @0x100018ba0/0x100018ce0) → second rounded
     rect (radius 3.0) filled `colorWithDeviceWhite` alpha **0.25**
     (@0x100018ce8) → `addClip`.
  3. Segment loop over indices 0..7 (`cmp rbx,7`): color helper
     @0x10000b975 → `setFill` → `fillRect:` per segment; loop guard
     compares accumulated fraction against **1.0** (ucomisd @0x10000b203).
  4. Other segment (index 7) drawn after the loop via the same helper.
  5. Gloss: `NSGradient initWithStartingColor:endingColor:` from
     `colorWithDeviceWhite:0.8 alpha:1.0` to `0.95/1.0`
     (@0x100018bc0/0x100018cf0) → `drawInRect:angle:` with angle
     **−90.0** (@0x100018cf8); then `fillRect:` white alpha **0.05**
     (@0x100018d00).
  6. Highlight/shade lines: `fillRect:`s with white alphas **0.2**
     (@0x100018c00), **0.025** (@0x100018d10), rect insets ±1/±2/−4/−5
     (@0x100018ba0/0x100018ce0/0x100018d08/0x100018b50).
  7. Cap gradients: three more `NSGradient drawInRect:angle:` with angles
     **−90.0** and **180.0** (@0x100018c10), white alphas **0.33**
     (@0x100018d18), 0.2, 1.0; `clearColor` used once.
  8. Final border `fillRect:`s (insets −1/−2), `restoreGraphicsState`.
  - Color helper @0x10000b975: `colorWithDeviceRed:green:blue:alpha:`
    from the 3-bytes-per-index RGB table @0x100018d30, divisor **255.0**
    (@0x100018d20), alpha **1.0**, cached per index at 0x10002c260.
  - Exact per-segment rect arithmetic and which overlay covers which
    sub-rect remain [UNKNOWN] at pixel level — the structure, order,
    colors, radii, angles and alphas above are verified.

#### SPInfoDisksView layoutSubviews @0x100013d5c / loadData @0x1000144f1 [VERIFIED structure]
- layoutSubviews: copies `subviews`, `removeFromSuperviewWithoutNeedingDisplay`
  on each; enumerates `_diskViews` (+0x98) calling `layoutSubviews` and
  reading `frame` (vertical stacking), then `_opticalViews` (+0xa0)
  likewise; `setFrame:` on self (height = stacked total); re-adds views.
  Exact stacking constants not decoded — [UNKNOWN] remaining only for
  the precise arithmetic.

#### SPInfoCapacityBarLabel drawRect: @0x10000b9fd [VERIFIED]
- Swatch only, no text: `saveGraphicsState`; stroke color
  `colorWithDeviceWhite:alpha:` (border); fill = color helper @0x10000b975
  with `self.colorIndex`; `setDefaultLineWidth:`; `fillRect:` bounds;
  `strokeRect:` bounds; `restoreGraphicsState`. So each legend swatch is
  a 10×10 flat category-colored square with a thin gray border.

### Port deltas — fixed this session (was: "not yet fixed")

The Storage tab was rebuilt to the verified model in
`src/apps/about/qml/Mavericks.qml` + `Machine::storageStats()`:

- Disk cell: height = 30 + boxH (verified layoutSubviews rule; was fixed
  156); title 11pt **regular** with the DISK_SIZE*/EXT_* decision tree
  (was bold, always "… GB\nDisk"); icon 80×80 at (28,30); separator y=11;
  borderless partitions box at (124,27) — runtime top-left y=27 follows
  from cell height = 30 + boxH and the box's bottom-left y=3 (was a
  bordered radius-4 rectangle).
- Partition cell (new, design 426×112, stacked by 112 from the box top):
  outer NSGrooveBorder box (10,3) 407×107; title 12pt regular at (28,15);
  capacity field at (197,15) with DISK_FREE_CAPACITY "%1 free out of %2",
  both sizes through the file-size formatter, empty when locked; 16×16
  spinner at (25,41) (never shown — no Spotlight scan on Linux);
  capacity bar 348×20 at (43,39); six-column legend at (33,63) with the
  nib's verified column x positions, Bold-10 names, 9pt sizes.
- Capacity bar: rounded track (radius 3, white 0.95→0.8 vertical
  gradient) + flat category segments in draw order (indices 0,1,2,3,4,7)
  in the verified colors; Other = used remainder (never set via
  setValue:forColorIndex:); free rest shows the track. Replaces the
  two-color #e5a84b/#8bc49a rectangle.
- Legend: six verified columns (Audio/Movies/Photos/Apps/Backups/Other)
  with swatch + name + size; sizes via the NSLocalizedFileSizeDescription-
  style formatter; Other = used − Σ categories (scanDone:'s formula).
- Data source decision [documented]: per-category bytes come from
  Spotlight metadata scanning (SPInfoDiskProfiler) with no Linux
  equivalent, so `storageStats()` reports zeros; the verified algorithm
  then puts all used space in "Other" — exactly what the original
  computes when the profiler finds no categorized files. SSD detection
  from sysfs `queue/rotational`; protocol (the *_TYPE title variant
  input) has no stable Linux equivalent and stays empty, selecting the
  plain DISK_SIZE / DISK_SIZE_SSD wording.
- Live-verified on the Wayland session (screenshots
  /tmp/about_storage2.png, /tmp/about_storage3.png): title "133.6 GB /
  Solid State Drive", capacity "19.6 GB free out of 133.6 GB", yellow
  Other segment + track, six-column legend with Zero KB sizes.

Remaining [UNKNOWN] at pixel level (not guessed): the capacity bar's
per-overlay rect placement (gloss/highlight/cap gradient sub-rects —
structure, colors, angles, alphas verified; exact rects not decoded);
SPInfoDiskCell drawRect:'s white constant; the partition-stacking
coordinate space (arithmetic verified: x = box.frame.x, y stacked from
box top; the AppKit box-content-view mapping that makes this visual is
inferred); SPInfoPartitionCell's _standardHeight/_collapsedHeight ivars
(empty layoutSubviews suggests they are set elsewhere, unread);
NSLocalizedFileSizeDescription's exact unit style (decimal assumed,
consistent with the port's existing capacities) and its "Zero KB" text
for zero.

## Displays tab audit — SPInfoDisplayView/Cell nibs + runtime layout [VERIFIED 2026-12-27]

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
  MinX|MaxX|MinY → centered (equal 77/77 margins), top-anchored. Port ✓.
- `SPInfoSeparator` {{3,124},{394,7}} → top-left y=209, mask WidthSizable|MinY →
  width = cellWidth−6, x=3, top-anchored. Port ✓.
- Text container {{51,8},{306,104}} → top-left y=228, mask MinX|MaxX|MinY.
  AppKit distributes width delta **proportionally to current flexible-part
  sizes** (`_autoSizeView:::::` pattern-5 block @0xe1281; equal 0.5 split only
  when the total is 0): containerX = (cellWidth−306) × 51/(400−306) =
  (cellWidth−306)×51/94. **Port ✗**: texts sit at fixed x=27.
- Texts inside the container (mask MaxX|MinY → left/top anchored): container-rel
  {{27,79},{272,19}} name, {{27,57},{272,14}} size, {{27,37},{272,14}} gfx,
  {{27,9},{100,20}} manual button → absolute top-left y = 234 / 261 / 281 / 303,
  x = containerX+27. **Port ✗**: y=242/269/289/311 (container-relative y was
  converted against the full cell height, 8pt too low) and x=27.

### Fonts [VERIFIED — setDevice: changes no fonts]
- `_nameField`: **.LucidaGrandeUI-Bold 16.0** — port has 13 bold ✗.
- `_sizeField`/`_gfxField`: .LucidaGrandeUI 11.0 — port 11 ✓.
- `_manualButton` (SPInfoLinkButton, image Arrow_Right, action `openManual:`):
  .LucidaGrandeUI 11.0.
- `_noDisplaysText`: 13.0, #555555 (port's secondaryColor defaults #666666 ✗).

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
  **Port ✗**: shows whenever a manual command exists.
- All DISP_* English values recovered from `SPInfo.strings` (see
  docs/about-this-mac-mavericks.md).

### Port fixes applied (this audit)
- Name font 13→16 bold; text/button positions moved to containerX+27 with
  y=234/261/281/303 and containerX=(cellWidth−306)×51/94; manual button
  restricted to Apple displays; displayName() rewritten to the verified
  DISP_* decision tree (word keys added). The "No displays detected" color
  stays theme-driven (real: disabledControlTextColor #555555; the port's
  secondaryColor default is #666666 — a theme-key decision left open).
- [INFERRED]/data-limited: isBuiltIn/isRetina and the inch prefix need EDID
  data Qt does not expose (port defaults to external-display behavior);
  contentSize under always-show scrollers; the sizeString model-specific tail.

## Dock icon audit — the classic panel gets NO Dock icon on 10.9.5 [VERIFIED]

Prompted by a report that the port's classic About panel shows a generic
fallback Dock tile, this audit traced the whole chain and checked the real
10.9.5 behavior. **The evidence contradicts the premise that the panel should
have an icon: on real OS X 10.9.5 the classic About This Mac panel gets no
Dock icon at all.**

- [VERIFIED] `AboutThisMac.nib` (loginwindow.app, English.lproj; re-decoded
  this audit) window object: `NSWindowClass = 'NSPanel'`,
  `NSWindowStyleMask = 147` = Titled (1) | Closable (2) | **Utility (16)** |
  **NonactivatingPanel (128)** — no Miniaturizable, no Resizable. Title
  "About This Mac", design frame `{{412, 449}, {307, 377}}`. Owner class:
  `AboutThisMacController`, archived inside **loginwindow.app**.
- [VERIFIED] HIToolbox `SendCoreAppleEventToSystemProcess` (@0x19f5ab,
  disassembled earlier this audit series) answers the Apple menu's 'abtm'
  event by addressing a PSN (the `'psn '` keyword is loaded at @0x19f606) —
  the system process, i.e. **loginwindow**, a faceless background process
  that owns no Dock tile. The same mechanism presents the Log Out / Restart /
  Shut Down confirmation panels, none of which ever show a Dock icon.
- [VERIFIED] Port chain: `darwinism-about --classic` runs as its own process
  with app_id `darwinism-about-classic` (`src/apps/about/main.cpp:107`
  `setDesktopFileName`); `write_program_entries()`
  (`src/session/configure-desktop`) writes no `darwinism-about-classic.desktop`;
  `Dock.qml` gives every toplevel without a desktop entry a tile by app_id
  with the generic `application-x-executable` fallback. That generic tile —
  not a missing themed icon — was the mismatch.

**Fix (this audit):** the panel now behaves as a panel of a faceless process,
config-driven so it can be flipped per desktop:
- New `[window] panel_app_ids` config key (documented in
  `docs/configuration.md`); `data/config/plain.toml` sets
  `panel_app_ids = ["darwinism-about-classic"]`. `sea-lion.toml` is
  `based_on = "plain"` and tables merge key by key
  (`user_choices.laid_over`), so Sea Lion inherits it.
- New shared helper `src/shell/PanelWindows.js` (`isPanel(config, appId)`).
- `src/shell/Dock.qml` skips panel windows when building tiles;
  `src/shell/ProgramSwitcher.qml` leaves them out of `programsNow()`;
  `src/shell/ForceQuitDialog.qml` filters them out of `listedApps` (and its
  `onAppsChanged` count now follows the filtered list). On OS X the panel
  appears in neither the application switcher nor the Force Quit window.
- [INFERRED] The nib's Utility|NonactivatingPanel bits also imply the panel
  does not take menu-bar focus and floats like a utility panel; the port's
  classic window is still a plain `Qt.Window` (Wayland focus policy is the
  compositor's), so only the Dock/switcher/Force-Quit consequences are
  implemented. Not claimed pixel- or focus-identical.

If a live 10.9.5 machine ever shows a Dock icon for this panel, flip the
behavior by removing `darwinism-about-classic` from `panel_app_ids` — but no
such evidence exists in the installer artifacts.

## Evidence locations

- Reference extraction: `/home/inkatail/.cache/about-rea/original-7z/OS X Base System/`
  and `/home/inkatail/.cache/about-rea/essentials-audit/`
- Continuation audit: full BaseSystem.dmg at `/tmp/bs-full/OS X Base System/`
  (incl. `Extras2.rsrc`, `StandardMenus.nib`, `SystemVersion.plist`,
  HIToolbox binary), Essentials.pkg payload + loginwindow.app at
  `/home/inkatail/.cache/about-rea/essentials-full/`, BaseSystemBinaries.pkg
  payload at `/tmp/bsb/` (all outside Git; session-local)
- Fresh ArtFile decode produced this audit: `/tmp/artfile-check/artfile-1x|2x/`
  (session-local; the durable facts are the hashes above)
- loginwindow `AboutThisMac.nib` decode: this document, section V5
- pxm# 5470 decode + rendered parts: `/tmp/pxm5470/` (session-local; the
  durable facts are in U2 above)
- Text audit: SPWindow.nib decode (this document, "Text and text-interaction
  audit"); reporter strings from BaseSystem.dmg plus Essentials-only reporters
  extracted to `/tmp/reporters/*.strings`; `System.clr` extracted to
  `/tmp/System.clr` (typedstream, parse incomplete); live-input probe tools in
  `/tmp/vpointer/` (virtual-pointer clicker) and `/tmp/qt-probe/` (selection
  logger) — all session-local, outside Git

## Size formatting + System.clr + disk title tree [VERIFIED 2026-12-27 session]

Binary: System Information.app `System Information` (SHA-256 822caed2…,
vmaddr == fileoff for __TEXT). Foundation: BaseSystem.dmg
`Foundation.framework/Versions/C/Foundation`. Tools: llvm-objdump,
ObjC metadata resolver, Ghidra headless decompiler, `pytypedstream`
(PyPI, dgelessus) for the typedstream.

### System.clr fully decoded [VERIFIED] — resolves the "Text selection color" UNKNOWN

`System/Library/Colors/System.clr/System.clr` (Essentials.pkg, 1923 bytes)
is a NeXT typedstream (magic `04 0b "typedstream"`, version 1000). Parsed
with pytypedstream: the list "System" contains 33 entries, each an
`NSColor` of kind **NAMED** (group "System", name = key) wrapping a real
color. Decoded values (calibrated white/alpha unless noted):

- alternateSelectedControlColor = **RGBA 0,0,1,1 (pure blue)**
- alternateSelectedControlTextColor = white 1.0
- controlBackgroundColor = 0.6667; controlColor = 0.6667; knobColor = 0.6667
- controlDarkShadowColor = 0.0; controlTextColor = 0.0; headerTextColor = 0.0;
  keyboardFocusIndicatorColor = 0.0; selectedControlTextColor = 0.0;
  selectedTextColor = 0.0; shadowColor = 0.0; textColor = 0.0;
  windowFrameColor = 0.0
- controlShadowColor = 0.3333; disabledControlTextColor = 0.3333;
  selectedMenuItemColor = 0.3333
- gridColor = 0.5; scrollBarColor = 0.5; windowBackgroundColor = 0.5
- controlHighlightColor / controlLightHighlightColor / headerColor /
  highlightColor / selectedControlColor / selectedKnobColor /
  selectedMenuItemTextColor / textBackgroundColor / windowFrameTextColor = 1.0
- selectedTextBackgroundColor = **0.6667 gray**

**Consequence [VERIFIED]**: System.clr holds legacy NeXTSTEP-era gray
defaults, NOT the Aqua runtime colors (windowBackgroundColor = 0.5 gray and
selectedTextBackgroundColor = 2/3 gray cannot be what Aqua Mavericks
draws). AppKit therefore does not take the Aqua system colors from this
file; the Aqua values are hardcoded in AppKit (see the NSColor class-method
decompilation below). The report-text selection color must come from
AppKit's `+[NSColor selectedTextBackgroundColor]`, not from System.clr.

### NSLocalizedFileSizeDescription algorithm [VERIFIED]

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

### Which call site passes which flags [VERIFIED — llvm-objdump stub 0x100018490 → lazy ptr 0x100020208]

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

### SPInfoDisk ivars + displayName key tree [VERIFIED — __objc_const ivar list]

`SPInfoDisk` (instanceSize 56): +0x18 `_protocol` (NSString),
+0x20 `_capacity` (Q), +0x28 `_isInternal` (c), +0x29 `_isSolidState` (c),
+0x2a `_isOnboardFlash` (c), +0x2b `_isRAID` (c), +0x2c `_isHybrid` (c).

`displayName` @0x100009696 key selection order (first match wins):
1. `_isHybrid` → key **DISK_SIZE_FUSION**
2. `_isOnboardFlash` → **DISK_SIZE_FLASH**
3. `_isRAID` → **DISK_SIZE_RAID**
4. else: protocol = `_protocol`; if `[protocol length] != 0` candidates
   DISK_SIZE_TYPE_SSD / DISK_SIZE_TYPE, else DISK_SIZE_SSD / DISK_SIZE;
   `_isSolidState` picks the SSD candidate (`cmovne` @0x100009754).
5. if `_isInternal` == 0 → key = `stringWithFormat("EXT_%@", key)`.
6. format = `[[self bundle] localizedStringForKey:key value:key table:@"SPInfo"]`;
   result = `[NSString stringWithFormat:format, sizeString, protocol]`.

**The port's order (raid → flash → fusion) is WRONG; correct is
fusion(hybrid) → onboard flash → RAID.**

### English SPInfo.strings DISK_* values [VERIFIED — English.lproj/SPInfo.strings, UTF-16LE]

- DISK_SIZE = `"%@\nDisk"`; DISK_SIZE_TYPE = `"%@\n%@ Disk"`;
  DISK_SIZE_SSD = `"%@\nSolid State Drive"`;
  DISK_SIZE_TYPE_SSD = `"%@\nSolid State %@ Drive"`;
  DISK_SIZE_RAID = `"%@\nRAID Storage"`; DISK_SIZE_FLASH = `"%@\nFlash Storage"`;
  DISK_SIZE_FUSION = `"%@\nFusion Drive"`
- EXT_DISK_SIZE = `"External %@\nDisk"`; EXT_DISK_SIZE_TYPE = `"External %@\n%@ Disk"`;
  EXT_DISK_SIZE_SSD = `"External %@\nSolid State Drive"`;
  EXT_DISK_SIZE_TYPE_SSD = `"External %@\nSolid State %@ Drive"`
- DISK_FREE_CAPACITY = `"%1$@ free out of %2$@"`; DISK_FREE = `"Free"`

### Aqua system-color resolution chain [VERIFIED 2026-12-27 session — AppKit/CoreUI]

AppKit (BaseSystem.dmg shared-cache dylib) + CoreUI (PrivateFrameworks).
Decompiled with Ghidra headless + llvm-objdump; CFString constants read from
the binaries.

- `+[NSColor selectedTextBackgroundColor]` (@0xc4062), `selectedTextColor`
  (@0xc417a), `textColor` (@0xc4292), `textBackgroundColor` (@0x640ea) etc.
  each return a cached **NSDynamicSystemColor** created with
  `initWithSelector:` — they are catalog colors, not concrete RGB.
- `+[NSDynamicSystemColor initialize]` (@0x3320) builds
  `_systemColorNameToDefaultNameMappingTable` =
  `{selectedTextBackgroundColor: AppleHighlightColor,
    selectedControlColor: AppleHighlightColor,
    selectedTextColor: AppleHighlightedTextColor,
    selectedControlTextColor: AppleHighlightedTextColor,
    controlAlternatingRowColor: AppleAlternatingRowColor}`
  (NSDictionary initWithObjectsAndKeys:, verified decomp) and observes
  `AppleColorPreferencesChangedNotification` (NSDistributedNotificationCenter,
  selector `recacheAllColors`).
- `-[NSDynamicSystemColor recacheColor]` (@0x6434a): defaultName =
  mappingTable[colorName]; value = `[[NSUserDefaults standardUserDefaults]
  objectForKey:defaultName]`; if the value is not equal to the color name,
  the concrete color = `__NSColorFromDefault(value)`; fallback =
  `[NSDynamicSystemColor performSelector:NSSelectorFromString(colorName)]`.
- `__NSColorFromDefault` (@0x432dc0): an NSString value is either a selector
  name (`[NSColor performSelector:NSSelectorFromString(value)]` when NSColor
  responds) or a **space-separated "r g b [a]" double list** parsed with
  NSScanner → `[NSColor colorWithDeviceRed:green:blue:alpha:]` (alpha
  defaults to 1.0); an NSData value is unarchived and must be an NSColor.
- `-[NSDynamicSystemColor appearanceBasedColor:]` (@0x2452d3) asks the
  appearance's CoreUI renderer (`_CUICopyCustomColor(renderer, colorName)`);
  the CoreUI .car files (ArtFile.bin/ArtFile200.bin/SArtFile.bin) contain **no**
  `selectedTextBackgroundColor`-style color names (verified by byte search),
  so this path does not supply the system text colors.
- CoreUI `__CUIGetSystemHighlightColor` (@0x39fce) reads the same
  `AppleHighlightColor` preference (split on ' ' into components) and, when
  the preference is absent, falls back to hardcoded factory components
  **(0.7097899913787842, 0.8352900147438049, 1.0, 1.0)** — constants at
  CoreUI @0xcb8b0/@0xcb8c0 loaded at @0x3a005-0x3a017, i.e. device RGB
  ≈ **#b5d5ff** (181, 213, 255), alpha 1.0.

**[RESOLVED 2026-12-27 — factory highlight color verified statically]**
The factory value question is settled without a live system. HIToolbox
(Carbon.framework .../HIToolbox, 10.9.5) keeps the highlight color in the
static `gHiliteRGB` @`0x2d1240` (three u16 components). Its initializer
registers a `hlit` toolbox listener and copies `gHiliteRGB` out
(`GetHiliteColor`, tail @`0xb0283`-`0xb0294`); when the
`AppleHighlightColor` preference is absent,
`CacheHighlightColorFromPreferences` @`0xb029d` returns without touching
`gHiliteRGB`, so the **static initial value is the factory color**:
R=46516, G=54741, B=65535 (u16) = **0.709789, 0.835294, 1.0 ≈ #b5d5ff**
(181, 213, 255) — byte-identical to CoreUI's `__CUIGetSystemHighlightColor`
factory constants (0.7097899913787842, 0.8352900147438049, 1.0, 1.0).
When the preference IS present, both readers split the string on ' '
(CFString @HIToolbox `0x2d33c0`), parse three components and multiply by
65535.0 (double @HIToolbox `0x28f5e0`) into u16 — the same "r g b" format
AppKit's `__NSColorFromDefault` parses. Both HIToolbox xrefs to the
`AppleHighlightColor` CFString (@`0x2d33a0`) are readers
(`CacheHighlightColorFromPreferences` @`0xb029d` and
`CUnicodeTextension::GetHighlightColor` @`0x1e3436`); no binary in the
installer writes a different factory value — the preference is only
written when the user picks a highlight color in System Preferences'
Appearance pane. **Verified factory default for selectedTextBackgroundColor
on a fresh 10.9.5 system: #b5d5ff.** The port keeps its ambient selection
highlight (a user's chosen color must win), and #b5d5ff is now the verified
factory reference rather than a best guess.

## U6 — Storage profiler categories, Disk Utility button, tab order, and the right-edge strip [VERIFIED 2026-12-27 session]

Binary: System Information.app `System Information` (SHA-256 822caed2…).
AppKit: BaseSystem.dmg `AppKit.framework/AppKit`. Tools: llvm-objdump,
ObjC metadata resolver (class + metaclass method lists), pytypedstream.

### SPInfoDiskProfiler executeQuery: — where the category sizes come from [VERIFIED]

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

### Disk Utility button [VERIFIED — 10.9.5 never disables it]

- `SPInfoHardDiskView diskUtilPressed:` @0x10000d566 =
  `[[NSWorkspace sharedWorkspace] launchApplication:@"/Applications/Utilities/Disk Utility.app"]`.
- The **only** `setEnabled:` call in the entire binary (selref slot
  0x100027100, used once @0x10000eb95) disables the window's **miniaturize
  button** when `[NSApp isRunningFromInstaller]` (in windowDidLoad).
- Nib: `SPInfoHardDiskView.nib` NSButton#30 "Disk Utility…"
  `NSFrame={{450,12},{122,32}}` (bottom of the unflipped page),
  `NSEnabled=True`, font .LucidaGrandeUI 13.0, action `diskUtilPressed:`,
  outlet `_diskUtilButton`.
- **Port**: the button is now always enabled (was:
  `enabled: root.hasCommand("storage_command")`); `storage_command` stays
  configurable and a click without one is a clean no-op
  (`Main.qml runCommand` already ignores empty commands).

### Toolbar tab order [VERIFIED — port already matches]

`SPInfoWindow.nib` `NSToolbarIBDefaultItems` (resolved via plistlib on the
keyed archive) = overview, displays, disks, memory,
NSToolbarFlexibleSpaceItem, support, applecare → display order
**Overview, Displays, Storage, Memory | flexible space | Support,
Service**. The port's `mavericksTabNames` with the left Row of 4 and
right-anchored Row of 2 matches 1:1. (An earlier note claiming a different
order was object numbering, not display order.)

### The Storage page's right-edge strip [VERIFIED geometry + color chain]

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
   legacy NeXTSTEP data, **not** the Aqua runtime value — the same conclusion
   a prior session reached for windowBackgroundColor.

- **[UNKNOWN]**: the exact paint semantics of a nil-image NSPatternColor
  (would need `-[NSPatternColor set]` disassembly). **[INFERRED]** it paints
  nothing, so the strip region shows whatever is behind the scroll view
  (the window background).
- **Port fix**: the Storage ListView was at x=−1 with the delegate at
  list-local x=0 → cells at page **−1..567**. A delegate-side `x` is
  overridden by ListView's own positioning (verified by re-rendering), so
  the list itself now sits at the clip view's origin — `x: 0, width: 585` —
  and the cells span page **0..568** = the doc-view origin plus the cell's
  verified design width (confirmed by pixel-reading the offscreen render:
  #f2f2f2 pixels 0..567, page background from 568). No fake gray strip is
  painted: the verified runtime color is a nil-image pattern, not a flat
  gray. **Known remaining gap**: the always-visible classic 15pt scroller
  at page x 570..585 (mouse/"always" scroll-bar mode) is not implemented;
  on trackpad Macs (overlay scrollers, the 10.9 default) it is hidden when
  idle, which is the appearance the port reproduces.

### The Linux category scanner [INFERRED mapping of the verified flow]

`src/apps/about/storage_scanner.cpp` + `Machine::startStorageScan()` +
`Main.qml`'s merge implement the verified flow on Linux:

- Trigger: when the Storage tab appears (`activeTab === 2`, including
  `--tab storage` at launch) — mirroring `setDisk:` → `startProfiler:`.
- `Machine::startStorageScan()` runs `scan_storage_tree("/")` on a
  QtConcurrent worker (10.9.5: dispatch global queue) and emits
  `storageScanFinished(categories)` on the main thread (10.9.5:
  DiskScanCompleted → `scanDone:`); `aboutToQuit` sets a cancel flag so a
  quit during the walk stops it instead of delaying the exit.
- Walk rules: strictly the same `st_dev` as the root (skips /proc, /sys,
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
- Performance: ~12 s for this host's root filesystem, one time per window,
  fully async — comparable to Spotlight's own multi-second scan.
- Tests: `tests/test_about_storage.cpp` (mocked tmp trees only — never the
  real root): extension classification, app-bundle and backup-directory
  whole-subtree counting, AppImage, symlink skipping, nested walks,
  missing root, cancel, and the full Machine async signal path with
  QSignalSpy.

---

## U7 — Visual polish pass: Overview artwork, toolbar/tabs, push buttons, window chrome (2025 session)

### U7.1 Overview tab geometry — [VERIFIED] from SPInfoSystemView.nib (keyed-archive dump, /tmp/nibdump.py)
View 586x290, BL origin; TL y = 290 - BL_y - h.
- `_macIconView` NSImageView: frame {{30,21},{248,248}} BL -> TL (30,21) 248x248. Port matches (Mavericks.qml Shell.Fill x=30 y=21 w=248 h=248).
- NSImageCell: NSScale=3 (NSImageScaleProportionallyUpOrDown), NSAlign=0 (center), NSStyle=0 (regular, no frame).
- Heading {{305,236},{263,29}} -> TL (305,25); model {{305,217},{263,17}} -> TL (305,56); rows at TL y 97/123/149/175/201, all {{306,y},{263,14}}. Port matches.
- Buttons: 'System Report…' {{303,24},{114,28}} and 'Software Update…' {{419,24},{125,28}} BL -> **TL y=238, height 28**, 2pt gap, cell font .LucidaGrandeUI 11.0 regular. Port: x/y/w match; buttons use `looks: root.looks` so height = theme `button_height` (PushButton.qml:25 `looks.button_height ?? 24`) — **must equal 28 for the About looks**.

### U7.2 Overview artwork image — [VERIFIED] runtime name, [UNKNOWN] file mapping
- loadData @0x100002d58: `[_macIconView setImage:[NSImage imageNamed:@"NSComputer"]]` then `setImageScaling:3` (@0x100002fd3). Fixed generic name "NSComputer", aspect-fit up/down, centered.
- [UNKNOWN] which file NSComputer resolves to on stock 10.9.5: no NSComputer file in installer; AppKit `_builtInIcons` table @0xd8fb10 (327 entries) lacks it; `+[NSImage _findSystemImageNamed:]` @0xf659 -> `__NXFindSharedKitImage` -> `_checkBuiltInIcons`; `_searchForSystemImageNamed:` @0x2ac7f6 uses `__NSKitBundle`. AccessibilityImageDescriptions.strings maps NSComputer -> 'computer' (generic).
- [INFERRED] NSComputer = host Mac model artwork (landscape). Evidence: SystemMigration.framework/Resources model PNGs (air/imac/macbookpro/mini/pro.png, 430x320 landscape); aspect-fit of a landscape image into the square 248x248 frame yields artwork contained between heading (page y 25..54) and buttons (y 238..266) — exactly the real-Mac appearance. Alpha-bbox measurements (1024-canvas icns): cinema-display y 11.7%..97.4% (would extend past buttons — matches the user's complaint about OUR port, which uses com.apple.cinema-display.icns per make_theme.py ABOUT_PICTURE); macbookpro-15-retina 26.2%..82.2% (contained); public.generic-pc 6.7%..99.5% (would render larger — do NOT swap blindly).
- **Port rendering bug [VERIFIED]:** Overview picture uses Shell.Fill with no `fit` -> BorderImage slice [0,0,0,0] = STRETCH, not the verified aspect-fit. Fix: add `fit: "contain"` (Image.PreserveAspectFit, centered) support to src/shell/Fill.qml (it already has fit="cover" -> PreserveAspectCrop) and set it on the Overview picture fill in Mavericks.qml (~line 458).

### U7.3 Live-window screenshot evidence (our port, /tmp/about_storage.png, storage tab)
Window x 667..1253 (586 wide), top edge y~237. Structure: 1px top border (156,156,156) at y=237; titlebar y 238..~258 (gradient 237->208, seamless into toolbar — NO seam between titlebar and toolbar at center; gradient flows 237->182 continuously to y=279); toolbar bottom border (106,106,106)=#6a6a6a at y=280; page #f7f7f7 from y=281.
- **Title "About This Mac" renders BOLD BLACK** (black pixels at y~245 center) — theme: make_theme.py window_title bold=true, TITLE_COLOR #000000. User ground truth (real 10.9.5): regular weight, dark gray, light emboss. DELTA confirmed.
- **Tab labels render BOLD BLACK** (Overview/Displays/Storage/Memory/Support/Service) — user ground truth: regular dark gray + subtle white bottom emboss. DELTA confirmed.
- **Fullscreen button (diagonal-arrows glyph) present at top-right** (x 1232..1245, y 242..252) on the resizable Storage tab. deco-layout.cpp:132 shows BUTTON_FULLSCREEN when `!fixed_size`; Main.qml makes only non-storage tabs fixed (min=max). Real 10.9.5: SPInfoWindow.nib styleMask 0x1007 (Titled|Closable|Miniaturizable|UnifiedTitleAndToolbar, NO Resizable; Storage gets NSResizableWindowMask at runtime) and the window is not fullscreen-capable -> no top-right button ever. DELTA confirmed on Storage tab.
- Selected-tab well (Storage, x 787..837) renders darker than surroundings (195 vs 207) — well drawing itself matches prior U2b/U5 CoreUI work; not re-verified this session.

### U7.4 Fix status at end of session (context exhaustion — REA complete, fixes NOT yet applied)
Pending implementation, all with verified targets above:
1. Shell.Fill `fit: "contain"` + Overview picture use (U7.2).
2. About looks `button_height` = 28 for Overview buttons (U7.1); Displays/Storage keep their nib-verified heights.
3. Tab label style: regular weight, dark gray, white bottom emboss — theme keys (tab_label_* in wellitem/TabButton) + make_theme.py sea-lion values; plain stays neutral. Exact 10.9.5 RGB not decoded from CoreUI this session — [INFERRED] from user ground-truth observation, needs CoreUI ArtFile decode or live Mac sampling to reach [VERIFIED].
4. Title style for joined/unified windows: regular, dark gray, light emboss — extend decoration render_text (deco-theme.cpp ~470) with theme-driven emboss + joined-variant keys (pattern exists: background_joined/separator_joined at deco-theme.cpp:404-427); make_theme.py TITLE_COLOR/window_title bold. Exact 10.9.5 values [INFERRED] from user observation.
5. Fullscreen button suppression for non-fullscreen-capable apps (darwinism-about): config-driven per-app rule mirroring joined_tool_bar_apps (make_wayfire_config.py:163, data/config/plain.toml) plumbed to deco-layout.cpp:132; keep Storage tab resizable per verified 10.9.5 behavior.
### U7.4 — Fixes implemented (all four U7 items)

1. **Overview picture aspect-fit [VERIFIED semantics, implemented]:** `src/shell/Fill.qml` now supports `fit = "contain"` (Image.PreserveAspectFit, centred — NSImageScaleProportionallyUpOrDown + NSImageAlignCenter); the BorderImage stretch path is skipped for it. `Mavericks.qml` Overview picture uses `fill: ({ image: ..., fit: "contain" })`. Documented in docs/themes/README.md ("Fills").
2. **Overview buttons 28 rows [VERIFIED nib, implemented]:** make_theme.py `[about]` `button_height = 28`, `button_text_baseline_row = 17` (follows the 27-row button-small.png art stretched by one). Existing themes migrate at login via updates.toml revision 18 (corrections 27→28, 16→17; Sea Lion Dark writes its own heights — SMALL_BUTTON_HEIGHT 22 — so its themes never match `was`). Verified end-to-end with updates.refresh_theme on a synthetic revision-17 theme.
3. **Tab labels + joined title [INFERRED RGB from 10.9.5 appearance, implemented theme-driven]:** new theme keys `[about] tab_label_color` / `tab_label_emboss_color` (Mavericks.qml TabButton draws a 1pt-down emboss copy behind the label; falls back to textColor()/no emboss when unset) and `[window.titlebar] title_color_joined` / `title_bold_joined` / `title_emboss_color_joined` (theme-file.cpp parses them as optionals; deco-theme.cpp render_text applies them only when tool_bar_joined: weight override, colour override, emboss copy one logical pixel below the glyphs drawn behind the text). Sea Lion values `#4d4d4d` / `#ffffffcc` / bold=false in make_theme.py + updates.toml revision 19 (themes = ["sea-lion"]); make_dark_theme.py sets dark counterparts (ProKit windowFrameTextColor, bold kept, `#00000059` emboss) and removes the light tab-label keys. Plain theme untouched (C++ test asserts the optionals stay unset). **Wellitem top-seam double-check [VERIFIED]:** wellitem.cpp renderWell paints five full-height strips whose top row (t=0) is the strip's END colour, and Sea Lion sets every `tab_well_*_end` to `#00000000` — the well has no dark top edge by construction; the live screenshot showed the titlebar→toolbar gradient continuous (237→182, no discontinuity), so no seam fix was needed.
4. **Fullscreen-button suppression [implemented, config-driven]:** new config key `window.no_fullscreen_button_apps` (plain.toml documents it empty; sea-lion.toml lists `["darwinism-about"]`), validated in make_wayfire_config.py and written as `no_fullscreen_views` under `[themed-decoration]` (metadata XML option added); decoration.cpp matches it with a view_matcher_t and passes it through simple_decorator_t → decoration_theme_t.fullscreen_button_suppressed → deco-layout.cpp skips the fullscreen button in BOTH the layout (:132) and the opposite-strip hit area (:205). Storage stays resizable per the verified 10.9.5 styleMask behaviour.

Tests added: test_about_theme.py (generator keys, updates.toml revisions 18/19, dark-key removal), test_session_config.py (no_fullscreen_views matcher written, "none" default), test-theme-file.cpp (joined title keys parse; plain theme leaves them unset). All 18 meson tests pass; qmllint clean on the edited QML.

**Still [UNKNOWN]:** which file `NSComputer` resolves to on stock 10.9.5 (U7.2) — the artwork swap stays pending evidence; and the exact 10.9.5 RGB for tab labels / joined title (currently [INFERRED] `#4d4d4d` / `#ffffffcc`) — needs live-Mac sampling or CoreUI ArtFile decode to reach [VERIFIED].

## U8 — Memory, Support and Service tabs, and the Storage Apps category [VERIFIED 2026-12-27 session]

Binary: System Information.app `System Information` (SHA-256 822caed2…),
decompiled with Ghidra (procedure_pseudo_code resolves the ObjC method
names); nibs dumped with /tmp/nibdump.py (keyed archives).

### Tab → view mapping [VERIFIED — port correct]

`-[SPInfoWindowController viewForCategory:]` @0x100002506 compares the
category string to each view class's `+category`, then createFromNib.
`+category` IMPs: SPInfoSystemView→'overview' @0x100001d12,
SPInfoMemoryView→'memory' @0x1000054c5, SPInfoDisplayView→'displays'
@0x1000054d2, SPInfoHardDiskView→'disks' @0x100006b01,
**SPInfoDiagnosticView→'support' @0x10000d1f1 (Support tab)**,
**SPInfoAppleCareView→'applecare' @0x10000d1e4 (Service tab)**. The port's
mapping (Support→DiagnosticView, Service→AppleCareView) is correct.
SPInfoWindow.nib toolbar order: Overview, Displays, Storage, Memory |
flex | Support, Service — port matches.

### Memory tab (SPInfoMemoryView.nib 586×413 + runtime) [VERIFIED]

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
(#e6ffffff), lineWidth 1.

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

**Port deltas — fixed this session:** (1) empty-slot text #c8c8c8 →
**#aaaaaa** (lightGrayColor); (2) badge top #409bcc → **#299bcc** (the
prior value had the red channel wrong); (3) badge "32 GB" text
`font.bold: true` removed — the nib archives it REGULAR. **Documented,
not fixed:** (4) memHelpButton visibility is model-based in the real code
(hidden on soldered/no-slot machines); the port uses hasCommand — a Linux
data limitation.

### Support tab (SPInfoDiagnosticView.nib 586×310) [VERIFIED — port matches 1:1]

"OS X Resources" header (60,67) 92×14, .LucidaGrandeUI-Bold 11
(NSfFlags 3357); _osIcon 'MacOSX' (211,26) 128×96; SPInfoSeparator (47,142)
492×4; "Macintosh Resources" (60,221) bold 11; computer icon 'NSComputer'
(211,180) 128×96. Five SPInfoLinkButtons (Arrow_Right image, 11pt) at
x=367, h=20: Help Center y=46 (osHelpPressed:), OS X Support y=82
(osSupportPressed:), User Manual y=182 (manualPressed:), Specifications
y=218 (specsPressed:), Hardware Support y=253 (supportPressed: →
SPInfoData openSupportURL). Port matches all geometry, titles, fonts.

### Service tab (SPInfoAppleCareView.nib 586×372) [VERIFIED]

Main text (161,27) 398×112, 11pt black, nib content (verbatim, now the
port's default): "Every Mac comes with a one-year limited warranty and up
to 90 days of complimentary telephone technical support.\n\nIf you have
purchased an AppleCare Protection Plan, your coverage is extended to three
years from your computer's original purchase date.\n\nEven if your
coverage has expired, you may still be able to pay for any repairs you
need through an Apple-authorized technician." — the port's previous
default ("Service and support coverage information is not available…")
was port-invented. _repairIconView (50,35) 64×64, icon from
GetIconRef(kOnSystemDisk,'macs','utll') in awakeFromNib (mapped to
ToolbarUtilitiesFolderIcon.icns). _checkWarrantyButton "Check my service
and support coverage status" (193,153) 281×20 ✓; _serviceOptionsButton
"Show my service and repair options" (193,184) 223×20 ✓.

_appleCareBox NSBox (17,224) 552×144, **NSBoxType 0, NSBorderType 0 = NO
BORDER** (the port drew a 1px border — removed this session). Children
box-content-relative: SPInfoSeparator abs (45,227) 496×1 ✓; 'AppleCareBox'
image abs (18,237) 128×128 ✓; text abs (161,254) 398×42, nib content
(verbatim, now the port's default): "At any time within your initial
one-year warranty period, you can extend your service coverage up to three
years from your computer's original purchase date with the AppleCare
Protection Plan." (the port's previous "No extended service plan is
offered…" was port-invented); _appleCareInfoButton "Tell me more about the
AppleCare Protection Plan" abs (193,318) 300×20 ✓ (box-content-relative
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

### Storage "Apps" category scope [INFERRED recommendation, implemented]

Verified macOS flow (U6): Apps = Spotlight kMDStoreAccumulatedSizes index
7 — mds accumulated sizes for application-UTI items volume-wide; the
server-side UTI predicates are [UNKNOWN]. Backups =
CSDiskSpaceGetRecoveryEstimate (mtmd XPC).

The port's scanner (src/apps/about/storage_scanner.cpp) walks the root
(default "/", same st_dev only). Apps previously counted only *.app
directories and *.AppImage files. **Added this session [INFERRED]:** the
child directories of a Flatpak `.../flatpak/app` directory (each a
self-contained installed application, the direct .app analogue; the
sibling `runtime` directory is not one) and the top-level directories of
`/opt` (self-contained optional-software prefixes) count whole as Apps.
**Not added:** parsing .desktop Exec lines — not reliably attributable by
a file walk; package-managed apps need the dpkg/rpm database, a different
data source (documented limitation, stays in "Other").

## U9 — Unified title+toolbar ramp continuity [VERIFIED live 2026-12-27 session]

The tabbed window's title bar (compositor, 22 rows) and its Mavericks.qml
toolbar (20 rows) are two separately rendered gradients. Real 10.9.5 draws
the unified area from ONE smooth artwork — Extras2.rsrc 'pxm#' 5900 (8×80)
+ 5910 (8×62) via `-[NSThemeFrame _drawUnifiedToolbarBackgroundInRect:withState:]`
@0x742781 (AppKit), theme parts 150/151 → `_gThemeResourceTable` keys
0x4b02000/0x4b82000; both artworks are opaque smooth gradients with no
separator row (docs/re/RE_SPEC_Mavericks_Chrome.md §7).

The port's approximation had a slope kink at the boundary: background_joined
#e8e8e8→#d1d1d1 over 22 rows (~1.05/row) met the toolbar #d1d1d1→#b4b4b4
over 20 rows (~1.53/row). Live pixel measurement (headless Wayfire, build-tree
plugin + app, sea-lion theme) showed no dark row and no value jump — only the
slope change, which reads as a faint horizontal line above the tabs (Mach
band), the reported glitch.

**Fix (updates.toml revision 23):** `[about] toolbar` =
`{ gradient = ["#d2d2d2", "#bdbdbd"] }` (~1.05/row, continuing the title
bar's slope), `toolbar_inactive` = `{ gradient = ["#eeeeee", "#e5e5e5"] }`
(~0.45/row, continuing background_joined_inactive). The toolbar top is one
step ABOVE the title bar's last #d1d1d1 on purpose: both renderers sample
gradients at pixel centres, and measured live the pair renders the boundary
as an exact 1-value step like every other row — with a #d1d1d1 top the two
roundings straddle (209.52→210, 208.48→208) and render a doubled step.

**Live-verified result:** the full 42-row column renders 231, 230, 229, …,
191 with EVERY step exactly −1 across the title bar→toolbar boundary (was:
uniform −1 in the title bar, alternating −1/−2 in the toolbar, doubled step
at the boundary). Non-joined 22pt windows are untouched (their `background`
keeps the baked #8c8c8c separator row). The App Store's 56-row toolbar top
moved #d0d0d0→#d1d1d1 to match its own documented contract (starts at the
joined title bar's last colour); its boundary already renders a clean step
because its gradient is 56 rows tall.

## The classic panel among windows [VERIFIED]

`AboutThisMacController` in loginwindow: init @0x1000235bd, `showAboutWindow` @0x100023b64.

- styleMask 147 has no Miniaturizable bit: it cannot be minimized.
- It is a non-activating panel of a program without a Dock icon, so opening or clicking it leaves the front program as it is. The menu bar goes on showing that program: Finder if the desktop was in front, but any other just as well.
- It is always on top of ordinary windows: `setLevel:CGWindowLevelForKey(kCGModalPanelWindowLevelKey)` in init, and it stays when its program is not active (`setHidesOnDeactivate:0`). The Dock, the menu bar and menus are above it.
- Asked for again while it is open, it closes and comes up anew where it was (`showAboutWindow`); otherwise it is centred.
- The window with tabs is System Information's, an ordinary program with a menu bar of its own.
