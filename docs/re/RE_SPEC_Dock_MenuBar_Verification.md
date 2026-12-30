# Dock, Menu Bar and Apple logo — REA verification

## Verdict

**No — the current port is not fully 1:1 with OS X 10.9.5 Mavericks.**

This was a read-only verification of `Dock`, the menu bar and the Apple logo. It did not implement fixes. There are direct functional contradictions (the Apple menu's Dock-position submenu and the missing Location menu), direct shader-algorithm differences, and differences between the installed Sea Lion theme and the current installer sources. Some values do match, but matching metrics are not sufficient to claim full functional, behavioral and pixel parity.

Labels used below follow the repository REA policy:

- **[VERIFIED]** — directly observed in the identified binary, nib/XIB, source file, hash, or reference pixel probe.
- **[INFERRED]** — deduced from those observations; the uncertainty is stated.
- **[UNKNOWN]** — not recovered or not tested; no behavior is guessed.

## Evidence integrity and scope

The authoritative installer was treated as read-only:

`/home/inkatail/Pobrane/Install OS X Mavericks.app/Contents/SharedSupport/InstallESD.dmg`

The extracted binaries, IDA databases, generated images and crops remained outside git under `/mnt/ziom2/re-workspace`. No Apple binary, artwork, font, sound, nib, DMG or PKG was copied into the repository.

The reference hash chain was checked rather than assuming that an old REA copy was the installer payload:

- Streamed `Essentials.pkg`: SHA-256 `a0609f3d43e7cbe293af242b02dc21d5f7182642b8e21d1ef867f06b519308e7`, identical to the external copy.
- External `Payload~`: size `6379036160`, SHA-256 `be64cf9cd29c0496309b52193815e5e55f114a4dcfdd933560b3beb05956654e`.
- `Dock` extracted from that payload: SHA-256 `067591df7b38ead3b0ae84f079350465024418007c1d6c6be3627ec673989c5d`.
- `SystemUIServer`: SHA-256 `7d3b1a16a8ea32ff20a0baea51757d03e0463bf613e32e259defba7d2375dd9d`.
- `HIToolbox`: SHA-256 `b42ea4d43a80b588ab86edfa2aadb2afb431043ab59dea49eb2458b84ebb19af`; the extracted and REA copies match.
- The direct `BaseSystem.dmg` stream has 77 additional alternate-stream bytes. Its first `493349624` bytes have SHA-256 `4e33ed34db869189bec60dc2334573e5d5e420037fc18e7f0f4b1251a396ad6d`, exactly matching the external `BaseSystem.dmg`; the full direct stream hash is `c4a7dedd1897bdac369e43dbc4c6d3ec87d1eadd20cda4890645c31494a477c6`. The difference is the 77-byte stream, not a target-binary mismatch.
- `CoreGraphics` extracted from the verified BaseSystem: SHA-256 `2f672d67cce1c8c0fd3e80f774c526c5f35d51dcdbfde2a9ebb8558e53a5b5bf`, matching the REA copy.

Local IDA Pro 9.3 headless probes were run against copies of the databases with the already accepted external IDA profile. Relevant raw probe output is outside git in:

- `/mnt/ziom2/re-workspace/verify-rea/hitoolbox/probe.txt` and `probe2.txt`
- `/mnt/ziom2/re-workspace/verify-rea/coregraphics/probe.txt`
- `/mnt/ziom2/re-workspace/verify-rea/dock/probe.txt` and `dragprobe.txt`
- `/mnt/ziom2/re-workspace/menubar-rea/f6.txt`

Addresses below are unslid. `StandardMenus.nib` was decoded to external `StandardMenus-objects.xib` (size `19984`, SHA-256 `0c26372fba1168978611f84ddab843ba2217032cdc6f4c2bafd6147206213657`) and `Menus.strings` (size `1296`, SHA-256 `7294441d467223543c2d95340f8c4c0b1bddeb67bb403373c22670c09cab84cb`).

## Direct reference findings

### Menu bar and Apple menu

- **[VERIFIED]** `HIMenuBarView::MeasureMenuTitle` at `0x2389a` calls `HIThemeGetTextDimensions`, applies `ceilf` to the text width, and adds `GetMenuTitleExtra` when requested. `_GetThemeAppleMenuTitleWidth` at `0x23c49` returns `17`; `_GetThemeMenuTitleExtra` at `0x23ca0` returns `18` normally and `10` when squished.
- **[VERIFIED]** `MeasureAppMenus` at `0x236fc` starts with the values at `0x296778`; the data begins with floats `10.0` and `42.0`. Titles advance by their measured width including the extra.
- **[VERIFIED]** `DrawTextTitle` at `0x2662c` draws a white alpha-`0.25` copy at `y + 1` before the main title; one branch disables font smoothing.
- **[VERIFIED]** `StandardMenus-objects.xib`, menu ID `-21629`, contains the Dock submenu with Hiding, Magnification, Position on Left, Position on Bottom, Position on Right and Dock Preferences. The three position rows have no disabled flags. It also contains Location (`loca`) with a submenu containing a separator and Network Preferences… (`nprf`). Recent Items contains Applications, Documents, a Servers section header (`serv`) and Clear Menu (`clri`). Whether Servers is visible in every runtime state was not established.
- **[VERIFIED]** `MenuBarInstance::SetShowHideTimer` at `0x8a8d2` uses a default show delay of `0.15 s`; for integer distance `d <= 100`, the hide delay is `pow((100 - d) / 100, 4) * 0.35 + 0.15`, and beyond `100` it is immediate. `_NSHooke1Transform` at `0x97d25` implements `(1 + sin((2t - 1) * pi / 2)) * 0.5`.
- **[VERIFIED]** The reference behavior recorded for fullscreen auto-hide suppresses hiding while a mouse button is down, a menu is open, or Spaces are moving.

### Apple logo and glass

Direct IDA inspection of CoreGraphics `gl_composite_layer` at `0x2f7ef2` found:

- **[VERIFIED]** The active logo shader uses `rampP = (0.75, 0.5)`, `shineP = (0.6, 0.85)` and `bezelAmt = 0.6`; it samples `tex1` at `(1024, 12)`, uses `yp = 1 - y / appleLogoHeight`, applies the black-point mix and gain, adds `msk.r * shine`, multiplies by `msk.g` and `msk.a`, and computes the rim using `(1 - b.a)`.
- **[VERIFIED]** The inactive shader uses black-point `(0.40000001, 0.2)`, explicitly clamps `b.rgb` to `[0.06, 1.0]`, has no shine, and multiplies the bezel term by `0.5`.
- **[VERIFIED]** The logo texture/quad is `24 * scale` by `22 * scale`; `appleLogoHeight = 22 * scale`.
- **[VERIFIED]** The bar shader has `rampP = (0.35, 0.15, 0, 0.75)`, `top_line = 0.5`, and samples `tex1` at `(0, 0)`.
- **[VERIFIED]** `_CGXMenuBarAppleMask22` at `0x8fe670` is 2112 raw bytes, SHA-256 `2a840d8a823675380ab1e73d60ed386d895cf92a5fe2563ced46e13dadddd24b`; `_CGXMenuBarAppleMask44` at `0x8feeb0` is 8448 raw bytes, SHA-256 `6979f3cd4e763da90c9f327aa882a88cb74ed26886682618a740584a77ec9308`.

### Dock

- **[VERIFIED]** `-[DOCKLabelLayer init]` (external decompilation `dock-rea/dec/100024660.c`) calls `CTFontCreateUIFontForLanguage((CTFontUIFontType)0x3EAu, 14.0, nullptr)` for the primary label and `0x3EAu, 11.0` for the secondary label. The exact face-name mapping was not independently resolved; the enum alone is not treated as proof of a particular face.
- **[VERIFIED]** `sub_100061525` creates an `11 x 6` pointer, scaled by display scale. `sub_100061B8A` adds `20` to label width, consistent with 10 points on each side.
- **[VERIFIED]** `-[Tile update]` at `0x10005621e` has a first `500.0` hop, subsequent durations multiplied by approximately `0.65`, and halving heights, consistent with `500/326/212 ms` and `1/0.5/0.25`.
- **[VERIFIED]** `-[DOCKSeparatorTile createMenu:options:]` at `0x1000c0e7e` checks command IDs `1017`, `1018` and `1019` according to global `0x1002F3D88` (`1` left, `2` right, otherwise bottom). The original therefore supports all three Dock positions.
- **[VERIFIED]** `sub_100017318` sets the `autohide-delay` default dword `1041865114`, which decodes as float `0.15000000596046448` (approximately `0.15 s`).
- **[VERIFIED]** `sub_1000A11E8` creates a drag timer with `dispatch_time(0, 500000000)` and stores it in `qword_1002F3BA8`; `sub_1000A3DE1` permits the removal cursor only when that timer is absent and checks threshold `unk_1002F3BA0`. The original 0.5-second drag delay is verified. The exact distance/thickness derivation was not completed.

### Reference screenshots

Full-resolution reference images under `/mnt/ziom2/re-workspace/mavericks-screenshots` are `2880x1800`; derived crops are under `/mnt/ziom2/re-workspace/verify-crops`. Originals were not modified.

- **[VERIFIED]** Pixel probes found menu-bar rows `0..42`, with row `43` beginning the desktop. At mean-channel threshold `<100`, Apple-logo components included the main body at `x40..69, y10..37` and leaf at `x55..61, y2..9`; Finder glyph components began around `x110/111`.
- These are pixel observations, not a complete font-metric or live-render proof.

## Confirmed port discrepancies

### 1. Apple menu Dock-position submenu — functional mismatch

**[VERIFIED]** `src/shell/PanelItems.qml:283-301` hardcodes:

- Position on Left: `enabled: false`
- Position on Bottom: `checkable: true, checked: true`
- Position on Right: `enabled: false`

The comment at line 295 says `The dock knows only the bottom.` The handler at `src/shell/PanelItems.qml:373-410` handles IDs `1000`, `1001` and `1003`, but not `1002`; the bottom row has no position-changing action.

This contradicts both the XIB and the Dock binary evidence above. It is independent of theme. `src/shell/Dock.qml:71-77` itself has `bottom`, `left` and `right` logic, so the limitation is not a lack of all side-position code in the QML Dock.

### 2. Location is missing from the Sea Lion Apple menu

**[VERIFIED]** The reference XIB contains Location and Network Preferences. The actual Sea Lion `logo_menu` at `src/apps/theme-installer/backend/looks/sea-lion/sea-lion.toml:49-66` has no Location entry, despite the comment at lines 40-47 saying that the menu follows Dock and Location.

### 3. Recent Items Servers row

**[VERIFIED]** The reference XIB contains a Servers section header (`serv`), while `src/shell/PanelItems.qml:306-340` builds only Applications, Documents and Clear Menu. **[INFERRED]** This can change the visible menu in states where the original shows Servers; runtime visibility was not tested, so it is not claimed as a universally visible pixel mismatch.

### 4. Apple logo shader is not a literal 1:1 port

**[VERIFIED]** `src/shell/shaders/panel-logo.frag:14-21` uses `cover` for rim/alpha and has no inactive `clamp(b.rgb, 0.06, 1.0)`. The original inactive CoreGraphics shader has that clamp and uses `b.a` in its rim expression. `src/shell/shaders/panel-glass.vert:13-22` computes `desk` using a `64 x 4` average (`across = 64`, `down = 4`) over `looked`, whereas the original shader samples fixed `tex1` coordinates.

Thus the algorithms differ. **[INFERRED]** Visible pixel differences are likely, but no live rendered pixel comparison was performed, so their magnitude and exact visual effect remain unmeasured.

### 5. Logo layout versus drawing dimensions need runtime confirmation

**[VERIFIED]** `src/shell/PanelGlass.qml:79-88` reserves outer width `glass.looks.logo.width ?? picture.implicitWidth / 2` but draws the inner Glass at `picture.implicitWidth / 2` by `picture.implicitHeight`. The generated external mask is `48 x 22` (two 24x22 halves), so the inner draw is 24x22 while the theme's outer width is 22. The original CoreGraphics quad is 24x22.

**[INFERRED]** This may be an intentional layout-versus-drawing distinction; it is not called a proven visual bug without a render.

### 6. Installed Sea Lion state is older than current sources

**[VERIFIED]** The installed file `/home/inkatail/.local/share/darwinism/themes/sea-lion/theme.toml` is revision `54`, size `60431`, SHA-256 `080aa5774d9f1359783979f0537cd390063f7f57efb87ba30eeeca104b5fbea7`. It has no `panel.glass`, no logo mask files, no `[dock.side]`, and no `remove_pointer`; its shelf is `shape = "slab"`.

`src/shell/Panel.qml:113-118` requires `looks.glass !== undefined` for `isGlass`, so that installed theme falls back to the static background/logo rather than the dynamic glass path. `src/shell/Dock.qml:71-74` forces a slab theme without `side.shelf` to bottom, so the installed revision-54 theme cannot use left/right Dock placement.

An external generated test theme at `/mnt/ziom2/re-workspace/test-session/home/.local/share/darwinism/themes/sea-lion/theme.toml` has `updated_to = 61`, `revision = 54`, size `62106`, SHA-256 `42e06ff3350b7c551cec7c482b2d844df8acf70ec7cfaaaaa97307fccfc8860f`; it adds `panel.glass`, mask files, `title_offset = 0.5`, `title_emboss_color = "#ffffff40"`, `[dock.side]` with `shape = "side"`, and `remove_pointer` with `hot_spot = [10, 10]`. This is an external generated artifact, not proof of the live installed state.

### 7. Menu-bar extras and auto-hide guards

- **[VERIFIED]** Sea Lion `panel.right` at `sea-lion.toml:37` is `["tray", "bluetooth", "network", "volume", "battery", "input", "clock", "user", "search", "notifications"]`. It adds `tray` and omits Time Machine, displays and AirPlay from the reference inventory recorded in the existing RE spec. The original user's `menuExtras` ordering can vary, so this is a configuration/feature-coverage difference, not a claim that one fixed order is mandatory in every installation.
- **[VERIFIED]** `src/shell/status/input.qml:24` displays `(layouts.codes[layouts.current] || current.substring(0, 2)).toUpperCase()`, i.e. a code/two letters rather than an image flag. The original flag behavior was recorded in the prior RE spec; a new TextInput binary probe did not independently resolve it in this pass, so the original-side claim is not elevated to a new [VERIFIED] finding here.
- **[VERIFIED]** `src/shell/Panel.qml:166-167` has hover/menu guards but no mouse-button-down or Spaces-moving guard. The reference assembly/spec says hiding is suppressed while a mouse button is down, a menu is open, or Spaces are moving. Static absence is verified; runtime impact is **[INFERRED]**.
- The existing RE spec also records original Command-drag, Escape restoration and drag-off poof for menu-bar icons. `src/shell/PanelTitle.qml` has Meta+drag and a `1.5 * height` drag-off threshold, but no poof or Escape-cancel path was found in the inspected code. These additional items were not all independently re-traced in this pass.

## Values that match or are consistent — not gaps

The following should not be reported as mismatches merely because neutral `plain` fallbacks differ:

- **[VERIFIED]** Effective Sea Lion configuration uses `based_on = "plain"` and resolves to `remove_drag_distance = 1`, `remove_drag_ms = 500`, `spring_ms = 668`, `position = "bottom"`, `new_folder_view = "auto"`, `menu_extras = false`, `minimize_into_app_icon = false`, `autohide = false`, and `magnification = false`. In particular, Sea Lion does not receive the QML fallback `removeAfterMs = 0` or `spring_ms = 0` claimed by the earlier child audit.
- **[VERIFIED]** Current Sea Lion/source template menu values include padding `4`, item height `19`, text inset `21`, separator height `12`, submenu delay `133 ms`, volume slider row `[30, 104]`, slider `[4, 2, 21, 100]`, and menu-close `160/50/50 ms`.
- **[VERIFIED]** Current source/template fullscreen values are show `150 ms`, hide base `150 ms`, near `500 ms`, reach `100`, duration `250 ms`, curve `ease-in-out-sine`; `ThemeValues.js:47-48` maps that to `Easing.InOutSine`, consistent with the reference Hooke curve. QML fallback defaults differ, but Sea Lion overrides them.
- **[VERIFIED]** Current source/template Dock label values are background `#1e1e1e99`, text `#ffffff`, height `20`, padding `10`, pointer `11 x 6`, gap `5`, fade `300 ms`, curve `ease-in-out-sine`, black shadow offset `1`/blur `2`, and maximum text width `600`.
- **[VERIFIED]** Current source/template attention values are cycle `2000 ms`, hops `[[500, 1.0], [326, 0.5], [212, 0.25]]`, height `[1.0, 1]`, first `60000 ms`, again every `60000 ms`, again `3000 ms`.
- **[VERIFIED]** Current source/template Dock hide values are duration `240 ms`, step `60 ms`, curve `ease-in-out`, show delay `150 ms`, hide delay `0`.
- **[VERIFIED]** Sea Lion explicitly sets volume `menu = "slider"`, `wheel = false`, `medium_from = 0.33`, `high_from = 0.66`; network `order = "name"` and `disconnect_with_option = true`; Bluetooth `show_nearby = false` and `device_menus = true`; user `bold = true`; and clock words. These override neutral defaults and must be evaluated as Sea Lion configuration.

Generated external logo assets have dimensions `panel-logo.png` 22x22 with alpha bbox `(3, 1, 19, 20)`, `panel-logo@2x.png` 44x44 with bbox `(6, 2, 37, 40)`, `panel-logo-mask.png` 48x22 (SHA-256 `940720d76edf2c299ce934c0f88c9ce412d6cf1e8baca6a9986de634125e6d09`), and `panel-logo-mask@2x.png` 96x44 (SHA-256 `e54e3578b3b8f1c128d89b18671469f97f49a304786e412047a69a4ea9268980`). They remain outside git.

## Additional known limitations carried by the existing RE spec

The pre-existing untracked `docs/re/RE_SPEC_Dock_MenuBar.md` records the following; they were not all independently re-proven in this verification pass and should not be presented as new binary findings:

- X11 hang detection only with `_NET_WM_PING`.
- Spring-open program windows not accepting files.
- Wayland Hide minimizing windows instead of hidden programs.
- Missing Browse Files, Wireless Diagnostics, Time Machine, displays and AirPlay extras.
- No menu-bar poof.
- Missing volume Shift/Option alert-volume behavior.
- Missing Quit-and-Keep-Windows alternate.

## Still unresolved / limits of this verdict

- **[UNKNOWN]** Exact CTFont versus Qt `TextMetrics.advanceWidth` pixel metrics and the exact Dock label face name remain unproven.
- **[UNKNOWN]** No live macOS-or-Linux rendered pixel comparison was performed. Shader visual impact and the 22-versus-24 logo layout question remain runtime-unverified; static algorithm differences are nevertheless verified.
- **[UNKNOWN]** Graphite was not audited.
- **[UNKNOWN]** Menu-mark wrapping remains unresolved; the port always wraps.
- **[UNKNOWN]** The exact original drag distance/thickness derivation was not completed, although the 0.5-second delay is verified.
- **[UNKNOWN]** The runtime visibility of the Recent Items Servers section was not established.
- **[UNKNOWN]** The latest TextInput-specific probe did not produce a usable independent result; the two-letter port code is verified, but the original flag claim is not newly verified here.

## Conclusion

A claim of full 1:1 parity is false on the present evidence. At minimum, the Dock-position submenu and Location menu are direct functional mismatches, and the Apple logo/glass implementation is algorithmically different from the recovered CoreGraphics shaders. Before making a parity claim, those functional gaps must be resolved, the installed theme must be refreshed to the intended current revision, and a live rendered comparison must cover Aqua and Graphite, active/inactive logo states, 1x/2x scaling, fullscreen auto-hide and side Dock placement.

## Verification commands in this pass

- The pre-existing `/mnt/ziom2/Darwinism/build` could not be used: both `meson compile -C build` and `meson test -C build --list` failed while regenerating because its cache named `/home/inkatail/Darwinism`, which has no `meson.build`. No cache was reset or cleaned.
- A fresh external setup, `meson setup /mnt/ziom2/re-workspace/verify-build-dock-menubar /mnt/ziom2/Darwinism`, succeeded with 62 build targets. `meson compile -C /mnt/ziom2/re-workspace/verify-build-dock-menubar` then completed all `484/484` steps with exit code 0, including the panel glass/logo shader generation.
- `meson test -C /mnt/ziom2/re-workspace/verify-build-dock-menubar --no-rebuild --print-errorlogs panel-services panel-modes theme-file session-config about-theme dock-menus quit-item keyboard` completed with **7/8 passing**. Passing: `panel-modes`, `keyboard`, `panel-services`, `theme-file`, `quit-item`, `dock-menus`, and `session-config`. `about-theme` failed with exit status 1: 61 tests ran, with one failure and two errors. The errors are `UpdatesProblem: [panel] is not written under a header of its own` in `test_rev29_reaches_a_theme_imported_before_it` and `test_selected_rows_are_made_flat_in_an_imported_theme`; the failure is `test_updates_rev24_brings_the_ui_faces_and_title_emboss`, which expects `title_emboss_color = "#ffffff66"` while the current source contains `#ffffff40`. This is a current test/source consistency result, not independent proof of a reference mismatch; the direct HIToolbox observation above records white alpha `0.25`.
- Direct offscreen QML runs also passed: `tst_dock_menus.qml` 21/21 and `tst_quit_item.qml` 6/6. The Dock QML run emitted existing `MenuBox.qml` warnings but no test failures.
- `git diff --check` returned 0. The new report has no trailing whitespace. The initial REA pass added only this report; the follow-up source fix and its retest are recorded below. Full logs are external under `/mnt/ziom2/re-workspace/verify-*.log` and in the external Meson build's `meson-logs/testlog.txt`.

## Follow-up fix and retest

The user subsequently authorized a narrow fix for the `about-theme` blocker, without installing a package.

- **[VERIFIED]** Both migration errors came from revision 61's `panel.title_offset`: earlier updates had created `[panel.status.gaps]` and `[panel.clock_face]`, leaving an implicit parent `panel` without its own header. `ThemeFile.set()` rejected that parent even though all descendants were headed tables. `src/apps/theme-installer/backend/updates.py` now recursively recognizes headed descendant tables through implicit intermediate parents. Scratch probes confirmed nested implicit parents and direct headed children are accepted, while inline tables and dotted scalar keys remain refused; the existing inline-table test also passes.
- **[VERIFIED]** The remaining failure was a stale rev24 assertion. The test still checks rev24's historical `#ffffff66`, now also checks rev61's correction to `#ffffff40`, and checks that a fresh import contains the corrected `#ffffff40`. `tests/test_about_theme.py` was updated accordingly; no historical update value was rewritten.
- `ruff check src/apps/theme-installer/backend/updates.py tests/test_about_theme.py` passed. Direct runs passed `about-theme` **61/61** and `session-config` **104/104**.
- Two full-suite runs with an artificially forced `LC_ALL=C.UTF-8` had one unrelated `system-information-window` failure at its localized natural-order assertion. The same failure reproduced in isolation under C locale, while the host's `pl_PL.UTF-8` locale passed. With `LC_ALL=pl_PL.UTF-8`, the complete Meson suite passed **29/29, Fail: 0**, including `about-theme` and `system-information-window`.
- `packaging/arch/build-local` was run without `--install`, with `OUT_DIR=/mnt/ziom2/re-workspace/verify-packages` and the host locale. It completed with exit code 0 and its `check()` reported **Ok: 29, Fail: 0**. The package was written only to `/mnt/ziom2/re-workspace/verify-packages/darwinism-local-1.1.0.r676.gcfd4c06.dirty20261229192724-1-x86_64.pkg.tar.zst`; no installation or publication was performed.
- Final `git diff --check` returned 0. The Dock/Menu Bar/logo parity verdict above is unchanged: this follow-up fixed the theme migration test blocker, not those separate parity gaps.

## Addendum — logo/glass shader recovery (follow-up)

The verbatim GLSL sources of all three menu-bar fragment shaders (bar glass,
logo active, logo inactive) were recovered from CoreGraphics `__TEXT`
(0x835d70, 0x836180, 0x836480) together with the logo quad geometry, texture
format and uniform provenance. See `docs/re/RE_SPEC_MenuBar_Glass.md`.

Status of the discrepancies above against that evidence:

- Discrepancy 4 (shader not a literal port): confirmed and fixed — the port
  shaders now implement the recovered algorithms, including the inactive
  clamp/no-shine/bezel-half branch. Remaining known deltas are documented in
  the new spec (grid-average vs pyramid sampling, `qt_Opacity` vs
  `gradientAlpha`, server-set struct values of unknown provenance).
- Discrepancy 5 (22 vs 24 layout): resolved as no visual bug — the original
  quad is 24x22 at bar_x+17 and the port draws the mask at exactly that
  size and position (ink bbox x 3..18 of the mask lands on the reference
  probe's x 20..35 pt); the theme's `width = 22` is only the layout reserve,
  which follows HIToolbox title metrics verified separately. The 2 pt of
  overflow columns are fully transparent in the mask.
- The bar `color` constants were re-verified as floats: active (0.59, 0.0),
  inactive (0.795, 0.3) — the port's `bottom_line`/`grey` theme values match.
