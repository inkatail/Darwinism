# About This Mac on OS X 10.9 Mavericks

This note records the audit of the tabbed About This Mac window supplied by `System Information.app`, the separate classic About panel, and the current Darwinism port. It is an evidence log, not a claim that the port is completely `1:1`.

The general porting method and the ordinary System Information report audit are in [mavericks-porting.md](mavericks-porting.md).

## Artifacts and evidence

- Original application SHA-256: `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b`.
- Original AppKit SHA-256: `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`.
- Interface Builder export: `ev_ee139192559bb336114fbbb9a75cc1671d65899d4bd9bb5fcf7f300b07a70e96`.
- Decompiler manifest: `ev_1960ee4898e5077246648dc8ad19788eff208779218f87d276572350a42da850`.
- Local exports are under `/tmp/about-rea/`, especially `interface-builder-english.json`, `decompiled/`, `full-assembly-selectors.txt`, and the AppKit disassembly files.

The REA MCP session was unavailable because an older IDA target remained in `cleanup_incomplete` for `/tmp/rea-ida-Zfeo6l`. No unchanged MCP retry was used as evidence. Fresh REA CLI work and direct `llvm-objdump` inspection of the shipped x86-64 artifacts were used instead. Selector references were resolved through `__objc_selrefs`; this was important because the first decompilation of `SPInfoSeparator` omitted most rectangle calculations.

The `/tmp` paths below are session-local evidence names, not durable storage; the temporary cache was cleaned during the audit. The artifact hashes, evidence IDs, decoded constants, and test conclusions are preserved here.

## Recovered window metrics

`SPInfoWindow.nib` describes a 586-point-wide window with an `NSToolbar` (`AboutThisMacToolbar`), label-only selectable items, and style mask 4103 (`0x1007`). The QML content widths and heights currently use:

| Page | Content height | Evidence and current behavior |
|---|---:|---|
| Overview | 290 | `SPInfoSystemView.nib`; 248×248 machine picture at `(30,21)` |
| Displays | 387 | `SPInfoDisplayView.nib` and `SPInfoDisplayCell.nib`; horizontal display cells |
| Storage | 494 initially | `SPInfoHardDiskView.nib`; the original cell height is data-dependent |
| Memory | `167 + 58 × rows` | `SPInfoMemoryView.nib`; rows are 1 for 1/2 slots, 2 for 4, 3 for 6, and 4 for 8/12 |
| Support | 310 | `SPInfoDiagnosticView.nib` |
| Service | 372 | `SPInfoAppleCareView.nib` |

The Mavericks toolbar in the port is 20 points high. Darwinism's external title decoration is separate from these content metrics.

### Storage size and Zoom

Instruction-level inspection of `showCategory:animateResize:` at `0x100002352` compares the category with `@"disks"`. Only Storage receives `NSResizableWindowMask` (`0x8`) and `setShowsResizeIndicator:true`; other categories clear both.

`windowDidLoad` at `0x100001c3b`–`0x100001cb5` sets equal minimum and maximum **width** from the content view, so the original resizes vertically, not horizontally. The constant at `0x100018bf8` was read directly from the Mach-O as **226.0**, not 225.0 as an earlier note said. The nib's `NSMaxSize` is `{10000000000000,10000000000000}`; the port uses a finite technical maximum of 10000 points because the tested Wayfire path reported Qt's `16777215` maximum as zero.

The original Storage content is not fully reproduced: `SPInfoDisksView` uses the sum of cell heights plus 3, `SPInfoHardDiskView::loadData` uses `baseView + 71`, and `maxHeight` uses `baseView + 50`. Disk and partition cells have their own dynamic layout. Linux's current `storageStats()` does not provide the required partition model. The port therefore implements the confirmed window resizing and Zoom behavior without inventing partitions or claiming a complete Storage layout port.

On Wayland, `showMaximized()` ignored the fixed width and produced a 1920-pixel-wide window. Ordinary `QWindow::resize()` changed Qt's internal height but did not produce the required Wayfire configure. The implemented Darwinism path uses the existing `CompositorSocket`:

1. Find this process's own main view in `window-rules/list-views`.
2. Read its output's `workarea` in `window-rules/list-outputs`.
3. Use `window-rules/configure-view` to fit the workarea while preserving the 586-point width and centering horizontally.
4. Save and restore the complete previous geometry, including a user-customized height.

Offscreen and non-Wayland tests retain the local resize fallback. Changing tabs or manually resizing cancels the old zoom state. Each IPC request has a generation token and a two-second timeout, so a late answer cannot complete a newer request or leave Zoom permanently pending. Geometry comparison allows one point of compositor rounding. `activeTabChanged` resets both C++ and QML zoom state, and Main.qml recreates its width/height bindings on every tab change so a prior external resize cannot leave a stale frame.

## Separators recovered from `SPInfoSeparator`

`SPInfoSeparator::drawRect:` starts at `0x100006775`. The shipped implementation is not a solid `#c8c8c8` rectangle:

- starting color: calibrated white **0.6**, alpha **0**;
- ending color: calibrated white **0.6**, alpha **0.5**;
- the middle third is filled with the ending color;
- the outer thirds fade from transparent to that color;
- the long axis is divided using **3.0**;
- horizontal angles are **0°** and **180°**, vertical angles are **90°** and **270°**;
- a horizontal view paints a one-pixel line at the top of its bounds; a vertical view paints at the left.

`InfoSeparator.qml` implements that model with explicit horizontal/vertical gradient orientation. It is used in the four corresponding places: DisplayCell, DiskCell, DiagnosticView, and AppleCareView. Their nib frames are respectively 7, 6, 4, and 1 point high; the existing top-left positions were retained.

A first QML version defaulted to vertical gradients and produced uniform horizontal segments. Offscreen pixel captures caught that error. After adding explicit orientation, horizontal and vertical captures passed assertions for transparent outer edges, intermediate alpha values, solid `(153,153,153,128)` centers, and one-pixel thickness. Evidence: `/tmp/about-rea/separator-horizontal.png`, `separator-vertical.png`, and `separator-pixel-test.log`. This proves the implemented model, not byte-identical AppKit rasterization on every backend.

## Menus, names, and the small About panel

The tabbed window keeps the window title **About This Mac**. Its exported application menu is **System Information**, while the classic panel remains **About This Mac**. Setting Qt's application display name to the menu name made the shell append it to the window title (`About This Mac — System Information`), so that redundant Qt naming was removed; the exported menu retains its own explicit name.

The shared small About panel is fixed at **290×230** and is not maximizable. Its title is visually blank. Qt/Shell otherwise substitutes the executable name for an empty title, so the implementation uses one blank space rather than exposing `darwinism-about` in the decoration.

Menu routing now remembers the application's key window:

- opening the panel makes it the target of Close/Ctrl+W;
- Close on the panel does not close the tabbed window behind it;
- Minimize and Zoom are disabled while the panel is the target;
- Hide hides both windows;
- Show All restores both and asks once for the pre-Hide key window;
- Show System Report launches `darwinism-system-information`;
- shell menu focus changes do not silently redirect Close to the other window;
- actual focus in either application window takes precedence over the cached target, so a later user choice is never overwritten by a timer.

Wayfire can refuse `activateWindow()` for an already-existing panel during a synthetic D-Bus call without a user activation token. In that situation its reported compositor focus can remain on the main window. Show All therefore makes one activation request and does not fight the compositor with reassert timers. Close and Minimize follow actual application focus, falling back to the cached target only while a shell menu owns focus. In the final live regression test, Show All restored both windows, focus was explicitly moved to the main window, and Close then closed the main window and left the panel. The initial panel-open test separately confirmed that Close on a key panel leaves the main window open.

## Artwork and controls

The theme installer now includes the required shipped sources and checksums:

- Overview: `com.apple.cinema-display.icns` (silver Cinema Display), 248×248.
- Apple Displays: `com.apple.led-cinema-display-27.icns`.
- Generic Displays: `public.generic-lcd.icns`.
- Storage: `System/Library/Extensions/IOStorageFamily.kext/Contents/Resources/Internal.icns` (the internal-disk artwork `SPInfoDiskPartition image` falls back to via `IOMediaIcon`; Essentials.pkg copy, SHA-256 `8d8a750f…`, rendered at 80×80).
- Service: `ToolbarUtilitiesFolderIcon.icns` and `AppleCareBox.png`.
- Support: `MacOSX.png`.
- Classic panel: `MacOSX.tiff`, 214×124.
- Link arrows: `Arrow_Left.pdf`, `Arrow_Right.pdf`, and their `_Selected` variants, rendered at 14×14 with 2× variants.

`LinkButton` has normal, hover, pressed, released/click, and disabled states. Its offscreen QML harness passes 3/3 without warnings (`/tmp/about-rea/linkbutton-test.log`). Display naming distinguishes Apple and generic displays; unknown Linux VRAM, serial number, AppleCare coverage, and Apple-specific model data are not invented.

## Verification performed

- Focused C++ menu tests cover menu structure, application naming, QML shortcuts, panel Close, shell-focus loss, Hide/Show All, transient focus changes, and Storage-only Zoom.
- `tests/tst_about_separator.qml` covers horizontal and vertical geometry, colors, and gradient orientation.
- `tests/test_about_theme.py` covers installer sources/checksums, page geometry regressions, Memory height, Storage limits, and naming.
- Final live Wayland menu/focus regression: `/tmp/about-rea/final-menu-review-results.json`.
- Live panel capture with blank title and fixed size: `/tmp/about-rea/verified-panel.png` (session-local capture from the earlier pass).
- Final live Storage Zoom: initial 586×537 including decoration, Zoom to `x=667, y=22, 586×970` with 947-point content, then exact restoration. A second cycle starting from a manual 700-point frame also restored 700 exactly. Evidence: `/tmp/about-rea/final-storage-review-results.json`.
- After that manual resize, a real virtual-pointer click changed Overview to 333 points; returning to Storage restored 537, and a new Zoom cycle still worked. This exercised the tab-binding and generation reset rather than only the offscreen fallback.
- Active/inactive captures from the audit are `/tmp/about-rea/about-main-active-full.png` and `about-main-inactive-full.png`. They show greying of the title and traffic lights, but do not prove the exact toolbar theme pixels.

The full Meson suite passed **15/15** after these changes (`meson test -C build --print-errorlogs`). The separate LinkButton QML harness passed **3/3**, and the offscreen separator pixel assertions passed for both orientations.

## The Apple menu's panel: loginwindow's AboutThisMac.nib [VERIFIED 2026-12-27]

A later audit decoded `loginwindow.app/Contents/Resources/English.lproj/AboutThisMac.nib` from the Essentials.pkg extraction (`/home/inkatail/.cache/about-rea/essentials-audit/`). The  Apple menu's "About This Mac" in 10.9.5 is loginwindow's `AboutThisMacController` panel — the **classic** panel, not the tabbed window:

- window title "About This Mac"; design frame `{{412, 449}, {307, 377}}`; min size `{213, 129}`, content min `{213, 113}` (the controller resizes at runtime from live hardware data, so the design frame is not proof of the runtime size);
- `osBrandImage` = NSImage named **MacOSX** (the OS X logo);
- rows **Processor**, **Memory**, **Startup Disk**, plus an `l3CacheField` the port does not have;
- buttons **More Info...** (`moreInfoClicked:`) and **Software Update...** (`softwareUpdateClicked:`);
- the version field cycles build info on click (`toggleBuildField:`);
- `launchingProfilerTextField`/`launchingProfilerProgress` with the text **'Opening %@…'** while More Info… starts the profiler — the port launches `darwinism-system-information` without this feedback;
- copyright fields 'TM and ©' + All Rights Reserved; fonts Lucida Grande 10/11/12 and LucidaGrande-Bold 11.

The Sea Lion `logo_menu` entry `["darwinism-about", "--classic"]` therefore targets the correct panel kind. `AboutThisMac.strings` (decoded in the continuation audit) confirms More Info… opens the **System Information application** (`MORE_INFO_TOOL_TIP` = "Open %@ for more information about your computer"; disabled tip names the missing System Information application), and the nib's `launchingProfilerTextField`/`launchingProfilerProgress` outlets confirm the panel shows its own 'Opening %@…' progress feedback while the profiler starts. **[UNKNOWN]** which window it shows (tabbed About window vs report window): `AboutThisMacController`'s implementation binary is not in the local extractions (loginwindow and its linked login/LoginUIKit/AppleSystemInfo/IASUtilities/SystemAdministration frameworks all searched this audit — the class appears only in the nibs) — needed: the binary defining the class (full 10.9.5 install), decompile `moreInfoClicked:`.

## Audit 2026-12-27: verification and repair pass

STAGE 1 (audit) and STAGE 2 (fix) results, tagged per AGENTS.md §4; full findings in `docs/re/RE_SPEC_SystemInformation_About.md`:

- **[VERIFIED, fixed]** Apple-copyrighted artwork was tracked in Git: `src/apps/system-information/resources/menu-allround.png` and `menu-selection.png` (commit `cb416a1`) were byte-identical to CoreUI `ArtFile.bin` images 0943/0948, re-proven this audit by running the repo's `artfile.py` on the reference `ArtFile.bin`. Fixed: both files and `menu_assets.qrc` removed from Git; `make_theme.py` now extracts image 0943 (`menu-allround`, 1x and 2x) into the theme's `images/` and emits `[system_information] menu_background`; `menu_style.cpp` loads it from the theme directory (`Session::themeDirectory()`) and paints a logged procedural fallback (#F7F7F7 alpha 251, rounded corners) when absent. The extraction was re-run against the real decoded ArtFile and reproduces the removed file byte-for-byte (SHA-256 `6e19dbbc…`).
- **[VERIFIED, fixed]** The root `meson.build` and `README.md` had been accidentally truncated to empty in the working tree (build broken); both restored from HEAD.
- **[VERIFIED, fixed]** `meson test -C build` failed 1/15 at `tests/test_system_information_window.cpp:1032` (divider pixel check) — pre-existing at HEAD (reproduced on a clean HEAD worktree), caused by the test inheriting the live session's dark Qt palette (`QPalette::Base` #2e2e2e), which sends `MacSplitterHandle::paintEvent` down its dark fallback branch. Fixed by pinning an explicit light palette at test start; the pixel assertions now hold regardless of the ambient desktop theme.
- **[VERIFIED, fixed]** `docs/themes/programs.md` lagged the implementation (stale `os_picture`, `mini_button*`, fixed Memory height 413, image `tab_selected*` keys); updated, and the new `[system_information]` table documented.
- **[INFERRED, recorded]** Hardcoded colors in `Mavericks.qml` outside theme keys (memory badge gradient, slot tiles, LinkButton bezel) remain; values unchanged, listed in the RE spec as a layer-separation concern.
- Verification after the fixes: `meson compile -C build` passed; full `meson test -C build --print-errorlogs` passed **15/15**; the new `test_copy_menu_pictures` tests pass; `ruff` was not installed in the audit environment (not run).

## Continuation audit: installer re-verification and remaining fixes

Re-verified against the local 10.9.5 installer (full BaseSystem.dmg and
Essentials.pkg extractions); full evidence in
`docs/re/RE_SPEC_SystemInformation_About.md` sections U1/U2/V6/V7:

- **[VERIFIED, fixed] Toolbar selection artwork (U2).** The nine-part image is
  HIToolbox resource **pxm# 5470 `ToolbarSelectionWell`** in
  `HIToolbox.framework/.../Resources/Extras2.rsrc` (BaseSystem.dmg, SHA-256
  `19b1c4e4…`, pinned in `needed-files.txt`): 9 parts of 7×7 in a 3×3 grid
  (21×21), each a 1-bit mask plane plus premultiplied RGBA (alpha last).
  `make_theme.py` decodes it (`decode_pxm_list`,
  `copy_toolbar_selection_picture` → `images/about-tab-selected.png`) and emits
  `[about] tab_selected = { image = "images/about-tab-selected.png", slice = [7, 7, 7, 7] }`.
  **Superseded by U2b's resolution** (below): the well is procedural, so
  TabButton now paints `ToolbarWellItem` from the `tab_well_*` keys and keeps
  this picture only as the fallback for themes without those keys.
- **[VERIFIED, fixed]  menu order (V6).** `StandardMenus.nib` (menuID -21629)
  gives the exact 22-item template; `sea-lion.toml`'s `logo_menu` now matches
  it: Software Update… added after About This Mac, App Store… moved into the
  top group (runtime title verified via HIToolbox `Menus.strings`:
  `App Store...` → `App Store…`), System Preferences… moved after the first
  separator, the extra separator after About This Mac removed, and
  **Lock Screen removed** (absent from the 10.9 template; that item arrived in
  10.13 — the separate `lock = "<ctrl> <super> KEY_L"` keybinding is
  unaffected). Gaps left documented: the Location submenu (config entries
  cannot express submenus), and the Option-alternate items — including the
  dynamic `spro` ("System Information…") item, resolved this audit as the
  Command+Option alternate of About This Mac (see RE_SPEC; default menu
  state matches the port).
- **[VERIFIED, fixed] Classic panel strings (V7).** `AboutThisMac.strings` +
  `SystemVersion.plist`: footer is now `TM and © 1983-2014 Apple Inc.` (the
  OS's fixed `ProductCopyright`, hyphen-minus — not the port's en dash and
  computed year) and `All Rights Reserved.  License Agreement` (two spaces,
  per `ABOUT_BOX_ALL_RIGHTS_RESERVED_FIELD_FORMAT`); `version_lines` is
  `Version {os_version}` / `Build {kernel}` (the nib's `toggleBuildField:`
  pair; the port's added host-name line dropped — the nib has no such field).
  Which of `License Agreement` / `License and Warranty` the controller picks
  remains **[UNKNOWN]** (controller binary absent).
- Tests extended (`tests/test_about_theme.py`: synthetic pxm# decoder test,
  missing-file refusal, `Extras2.rsrc` checksum, logo_menu and classic config
  assertions, TabButton QML fragments); all pass. Build and full suite re-run
  (results below).

## Dock icon audit: the classic panel has no Dock icon on 10.9.5 [VERIFIED]

A report that the classic panel showed a generic fallback Dock tile was
investigated against the installer. The evidence shows the opposite of the
premise: **on real OS X 10.9.5 the classic About This Mac panel gets no Dock
icon** — it is loginwindow's utility panel (`AboutThisMac.nib`: `NSPanel`,
style mask 147 = Titled|Closable|Utility|NonactivatingPanel), and loginwindow
is a faceless process that owns no Dock tile (the  menu's system items reach
it through HIToolbox `SendCoreAppleEventToSystemProcess`, PSN-addressed).
Like the Log Out confirmation panel, it also appears in neither the application
switcher nor the Force Quit window.

The port now matches: `[window] panel_app_ids = ["darwinism-about-classic"]`
in `data/config/plain.toml` (inherited by Sea Lion through `based_on`) makes
`src/shell/PanelWindows.js` filter the panel's windows out of the Dock tiles
(`Dock.qml`), the program switcher (`ProgramSwitcher.qml`) and the Force Quit
list (`ForceQuitDialog.qml`). Remove the app ID from the key if a desktop wants
the old tile behavior. See `docs/re/RE_SPEC_SystemInformation_About.md`
("Dock icon audit") for the full evidence chain.

## Remaining mismatches and unknowns

| Area | Status |
|---|---|
| Toolbar selection artwork | **Resolved [VERIFIED]** (RE_SPEC U2b): this window (SPInfoWindow.nib styleMask `0x1007`, plain `NSWindow`) takes AppKit's Leopard path — the selected tab's well is CoreUI's `ToolbarItemWell` widget at state `normal` (active window) / `inactive` (`window._hasActiveAppearanceIgnoringKeyFocus == NO`). The blocked pixel-extraction target turned out to be a non-entity: decompiling CoreUI 10.9.5 proved the widget is drawn **procedurally** (`CUIArtFileRenderer::DrawToolbarItemWell` @0x3df32 → five `ShadeRectMulti` vertical gradients; colour blobs @0xcbff0/0xcc0b0/0xcc170; inactive = half alpha; right strips inset 1pt more when scale > 1) — there are no `ArtFile.bin`/`SArtFile.bin` renditions. Fixed: new `ToolbarWellItem` (src/apps/about/wellitem.hpp) paints it from the new `[about] tab_well_*` keys (make_theme.py `ABOUT_TAB_WELL`, updates.toml revision 17 for older themes); pxm# 5470 remains only as the fallback art for themes without the keys. Pixel-exact unit test: `tests/test_about_well.cpp` (meson test `about-well`); QML load test: `tests/tst_about_well_load.qml` (`about-well-load`). |
| Storage cells | **Implemented 2026-12-27** to the verified SPInfoDiskCell/SPInfoPartitionCell/SPInfoCapacityBarView model (disk title decision tree, groove-box partition cells, DISK_FREE_CAPACITY wording, six-category segmented bar in the verified colors, six-column legend, verified box-height rule). **Category bytes now scan** (2026-12-27 session, RE_SPEC U6): `Machine::startStorageScan()` walks the startup volume on a worker thread when the Storage tab appears (the verified `startProfiler:` → `DiskScanCompleted` → `scanDone:` flow), classifying by extension/app-bundle/backup-directory ([INFERRED] mapping of the Spotlight UTI categories, whose mds-side predicates remain [UNKNOWN]), with Other = used − sum per the verified formula; the spinner shows while scanning. Pixel-level bar overlays remain [UNKNOWN] (see RE_SPEC). |
| Storage decoration | Making Storage resizable enables Darwinism's separate top-right fullscreen arrow. The original uses Zoom/resize-indicator behavior instead. The original bottom-right resize indicator is not reproduced by the current decoration. This needs a separate compositor/theme decision. |
| Ordinary System Information About panel | Its generic panel still does not publish the complete menu on Wayland; only the application name remains. The old panel had the same limitation, so the shared-panel refactor did not introduce it. |
| Glyph warning | Live Wayland prints `load glyph failed err=6 … glyph=65535`. It does not occur offscreen or in the Lucida Grande QML harness. No U+FFFF exists in the source/settings and each inspected face has 2826 glyphs. It appears to be Qt/FreeType/platform handling, not a demonstrated app regression; no blind font patch was made. |
| Apple-specific data | Apple display model names, VRAM, serial numbers, service coverage, and some hardware topology depend on data Linux does not expose. Generic fallbacks are intentional. |
|  menu gaps | The dynamic `spro` ("System Information…") item is **resolved** (RE_SPEC): it is the Command+Option dynamic-group alternate of About This Mac — hidden in the default menu (matching the port), shown while Command+Option is held, and opens `com.apple.SystemProfiler`. The swap itself joins the Option-alternate gap: the Location submenu and the Option-alternate items (`exit`/`rest`/`shut`/`rlgo`/`spro`) have no port equivalent (config entries cannot express submenus, alternates, or modifier-tracked swaps). |
| Classic panel rows | The L3-cache row (`%@ L3 cache` / `%@ L3 cache per processor`, verified formats) and the 'Opening %@…' launching feedback are unimplemented; which of `License Agreement`/`License and Warranty` the rights field shows is **[UNKNOWN]**. |
| Rendering equivalence | Qt/QML text rasterization, gradient dithering, inactive toolbar colors, and AppKit animations are not proven pixel-identical. |
| Zoom animation | The geometry and restoration are tested. The original animation timing and the decoration's green-button behavior are not claimed to match. |

## Reuse rules for later ports

1. Read constants directly from the artifact and record their addresses. The Storage minimum is 226.0; an earlier textual note was wrong.
2. Resolve Objective-C selectors before interpreting assembly. In `SPInfoSeparator`, `setFill` applies to the solid ending color, not to the `NSGradient` object.
3. Keep nib frame coordinates in AppKit's bottom-left system until converting the complete parent hierarchy. The AppleCare separator is inside the box content view; treating it as a root child gives the wrong position.
4. Do not infer that a grey menu item is accidental or accurate without validation evidence.
5. Test window behavior on the actual compositor. Offscreen tests did not expose Wayland's focus activation, client-resize, fixed-width maximize, or native-surface ID changes.
6. Do not claim overall `1:1` while the inactive toolbar variant, the
   Storage bar's pixel-level overlays, the classic always-visible Storage
   scroller (RE_SPEC U6), decoration, -menu gaps, or platform rendering
   remains unresolved.

## Visual polish pass addendum (see docs/re/RE_SPEC_SystemInformation_About.md section U7)
- Overview tab geometry verified 1:1 against SPInfoSystemView.nib: icon view TL (30,21) 248x248 aspect-fit centered (NSImageScaleProportionallyUpOrDown); heading TL (305,25); rows TL y 97/123/149/175/201; buttons TL y=238 h=28 at x=303 w=114 and x=419 w=125, 11pt Lucida Grande regular.
- Overview artwork runtime name is the fixed generic `NSComputer` (imageNamed:), NOT com.apple.cinema-display.icns as the port currently extracts; exact file mapping [UNKNOWN], host-model-artwork hypothesis [INFERRED] — do not swap artwork without live-Mac or further REA evidence.
- Confirmed deltas in our port (live screenshot): bold black window title and tab labels (10.9.5: regular dark gray + light emboss), fullscreen button on the resizable Storage tab (10.9.5: none — window is not fullscreen-capable), Overview picture stretched instead of aspect-fit.
- All four fixes implemented (RE_SPEC U7.4): Overview picture now aspect-fits (`fit = "contain"` in Shell.Fill); Overview buttons are 28 rows (nib-verified) with login migration for existing themes (updates.toml revisions 18-19); tab labels and the joined title bar's title are theme-driven regular dark grey with a light emboss (new `tab_label_*` and `title_*_joined` keys; Sea Lion Dark keeps its own greys; plain unchanged); and `window.no_fullscreen_button_apps` (Sea Lion lists `darwinism-about`) suppresses the fullscreen button while Storage stays resizable. The tab well was double-checked: its top row is the transparent end colour, so no dark top-edge seam exists.
