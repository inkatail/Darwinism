# Porting and repairing OS X 10.9 applications

These notes collect the methods and the concrete Mavericks findings from the System Information repair. Use them for other ports, but treat the app-specific conclusions as evidence about those artifacts, not as rules that every application follows.

## 1. Start with shipped evidence

1. Identify the exact OS X build and application bundle. Two applications with the same name can behave differently across 10.9 updates.
2. Read the application's `Info.plist`, `Localizable.strings`, nibs and executable before changing the port. Python's `plistlib` reads both XML and binary plists.
3. Use REA for Objective-C method implementations and Interface Builder archives. Export the evidence bundle before switching targets; an open REA target is not a persistent archive.
4. Record three different things separately:
   - **observed**: present in a shipped artifact or reproduced in a test;
   - **inferred**: decompiler/assembly interpretation that still needs a runtime check;
   - **unknown**: artifact absent, platform unsupported, or behavior not exercised.
5. Do not call a port `1:1` when a panel, service or behavior is merely greyed out. A grey item can be accurate validation, or it can hide an unimplemented feature; the evidence must say which.

Useful commands for a Mach-O AppKit binary:

```sh
llvm-objdump --syms AppKit | grep 'NSTextView.*validate'
llvm-objdump -d --no-show-raw-insn \
  --start-address=0x384496 --stop-address=0x3852af AppKit
```

Objective-C selector references can be resolved through `__objc_selrefs`; annotating them makes validation assembly much easier to audit. Decompiler output is helpful, but instruction-level evidence is decisive when a decompilation times out or is ambiguous.

## 2. System Information: menu evidence

The original artifacts are `SystemProfiler.app`'s `SPApp.nib`, `SPWindow.nib` and executable, plus AppKit's `NSTextViewContextMenu.nib` and `NSTextView` implementation.

### Menu bar

- `SPApp.nib` supplies the menu titles and order. The Window menu is AppKit's dynamic `_NSWindowsMenu`, so its document item must be rebuilt when the menu opens; it is not a fixed extra item in the nib.
- `SPWindowController::validateMenuItem:` changes Show Less/Show More Information, requires a real serial number and no active speech for Speak Serial Number, and disables Refresh for file-backed documents.
- `SPApp::validateMenuItem:` check-marks About This Mac while its window is key.
- `showSystemReport:` reuses an unbacked document and creates a new one when every existing document is file-backed.

REA evidence retained during the audit:

| Evidence ID | Finding |
|---|---|
| `ev_352919e65de089cbd24352f7d5dc8fe4703c20d6a7c84c69718cc72f7f987a48` | `SPWindowController::validateMenuItem:` |
| `ev_e3d26d403e97cbea4c874c3362c8e5626d4bc187ce30636ca13e8ccb6e80d645` | `SPApp::validateMenuItem:` |
| `ev_827f368a5869c60df16030a5bd4fef27df3a3303b569262327d5bf7224c4b243` | `SPApp::showSystemReport:` |
| `ev_116b4296b7456bd921f5c06138d20d306797d60940da558f701d7cc7f7767bd8` | serial-number speech inserts separators between characters |
| `ev_db763cdf677c320477eeb996c9c7cddf6df8604c3ea9db32496f8d90e4e92e78` | find actions first make the report text view the responder |
| `ev_eaec5f7ed177362687276ddedf754fa78d8b9dec9fbacac7043f6a03cfd476dc` | Jump to Selection centers the report selection |

### Why some items are placeholders

The current port's `item()` helper receives an empty `std::function<void()>` for an unimplemented action and calls `setEnabled(false)`. This is honest about the missing implementation, but it is **not** evidence that Mavericks greys the item. The English `SPApp.nib` decode (REA parent `ev_df61a6bd53f047aef20417211512668a4acf025bc0b221ef7aa68f630105c188`) shows a real selector for every item below.

| Item | Shipped Mavericks behavior | Current port | What 1:1 requires |
|---|---|---|---|
| Open… | `openDocument:`; `Info.plist` declares `.spx` as an editable System Report and `.spreporter` as a viewer | Disabled placeholder | Document controller, open panel, `.spx` reader and file-backed window state |
| Open Recent / Clear Menu | `clearRecentDocuments:` and `_openRecentDocument:`; AppKit validates Clear Menu from the recent-record count | Clear Menu disabled; the submenu itself is enabled while empty | Recent-document storage and menu population. Clear Menu grey when empty matches AppKit; the empty submenu's own enabled state remains unverified, so do not change it by guesswork |
| Send to Apple… | `showUploadSheet:`; `SPWindowController::validateMenuItem:` returns true for this otherwise-unhandled selector | Disabled placeholder | The 461×195 upload sheet, report serialization, compression and upload flow, plus explicit privacy/network authorization |
| Network Utility | `openNetworkUtility:` launches bundle id `com.apple.NetworkUtility` and logs if launch fails (`ev_ef3c6ba23406f55e524a475dcdfeb7d8a6b81c85b703e93850ec77d6411f913b`) | Disabled placeholder | A Darwinism Network Utility or a compatible external launcher; there is currently no such app in the tree |
| System Information Help | `showHelp:`; `Info.plist` declares `CFBundleHelpBookName = com.apple.SystemInformation.help` and folder `SystemInformation.help` | Disabled placeholder | The actual help bundle and a Help Viewer/local help window |

Send to Apple is not merely a missing button callback. REA evidence `ev_98d862e1014ff6b1007236c29fc1c59ec366194ba7162575658afb051ea5ac32` shows `startUpload:` reading the `uploadURL` and `compressUploads` defaults and dispatching work. Blocks `ev_19b82bd87d194e80fb9587ca3f9066f61560255a6807bd3aa38e350980267185` and `ev_f846d9e80eb81bcb0907a109f66c18769a29a221fb731ef489dca0e2d9d21e32` reach `uploadToURL:usingCompression:`. String evidence `ev_7354e7730e47de7b7345c8cdf60d7dc33ad1f91af878ed985dc09e7c95be3a59` contains `https://depot.info.apple.com/profile/`. A report can contain hardware identifiers, so implementing or testing that upload needs separate, explicit authorization; it must not be enabled silently.

Not every grey item is a placeholder:

- No Services Apply is correct when no process provides a service.
- Cut/Copy/Paste/Delete and Use Selection for Find are initially grey because of the responder and selection, not because their callbacks are absent.
- Speak Serial Number is grey without a real serial or a working speech engine; this matches the validation inputs, although Mavericks normally has a system synthesizer.
- Hide Others is grey when the foreign-toplevel protocol is unavailable.
- Show Spelling and Grammar is different: AppKit enables it for this selectable rich-text view, so its grey state remains a real port mismatch.

Deliberate limitations must remain visible in the port and its report:

- Open/Open Recent and real `.spx` document I/O are not implemented; Save currently writes plain text.
- Print uses Qt's dialog and a plain-text `QTextDocument`; Mavericks prints the rich-text representation, so its dynamic tab layout is not yet reproduced on paper.
- Send to Apple needs an upload flow and separate network authorization.
- Network Utility has no Darwinism equivalent.
- Help needs a real local help bundle.
- The separate About process cannot yet provide AppKit's key-window check-mark behavior.
- Quit wording and shortcut glyphs are shell-wide policy, not something System Information should fix on its own.

## 3. The read-only report's text behavior

`SPWindow.nib` describes a selectable, non-editable, rich-text `NSTextView` that uses the font panel. “Read-only” must not accidentally become “not selectable.”

The port now explicitly checks all of these:

- mouse and keyboard selection are both enabled;
- typing does not alter the report;
- Copy requires a nonempty selection and copies that selection;
- Cut, Paste and Delete remain disabled while the report is the responder;
- a context click makes the report the responder;
- right-clicking inside an existing selection preserves it; clicking outside moves the cursor and clears the old selection;
- Find is a non-modal floating panel, not a modal question dialog;
- Use Selection for Find requires a nonempty report selection and is disabled while the Find field is key;
- Find Next/Previous and Jump to Selection remain available;
- Edit actions follow the first responder. In particular, Cut/Copy/Paste/Delete/Select All operate on the Find field while that field is key, rather than on the report behind it.

Qt trap: `QTextEdit::setReadOnly(true)` alone did not include `Qt::TextSelectableByKeyboard` in the tested configuration. Set `Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard` explicitly and test both flags.

`SPWindow.nib` also allows multiple selection in Contents but not in the sidebar. Contents therefore uses extended selection; Select All on the single-selection sidebar intentionally leaves its current row unchanged.

### SPDocument's report layout

The original `SPSupport.framework` binary (SHA-256 `b637bae3b3dba03c7e39679d4ea7e29634d2a173fcd4a18f04a9466c6fe6d1ea`) provides decisive evidence for the report's alignment. REA evidence `ev_ae75e1a122fede205096f842b73778f9b8f42b9967e092b9ca91482d26de5cbd`, procedure `0x3f006923` (`SPDocument::_attributedStringForItem:dataType:indentation:isUnit:`), shows:

```text
title_format = "%@:\n"
key_format   = "  %@:"
value_format = "\t%@\n"
```

For each recursive item, SPDocument measures the widest key, creates one `NSTextTab` at **widest key + indentation + 8**, sets `firstLineHeadIndent` to the indentation and `headIndent` to that tab location, and inserts a tab before every value. It does not replace the tab with a literal space when a key is long. Nested recursive calls add 20 points of indentation; the decompiled final child-collection path uses +40 points.

The port therefore uses per-block Qt tab positions, a left margin at the value column for wrapped lines, and a negative first-line indent that places the key at its recursive indentation. Tests check actual rendered X coordinates, including `64-bit Kernel and Extensions` and `Secure Virtual Memory`, plus a synthetic nested item so the 20-point indentation and child alignment do not depend on the host GPU.

Remaining approximation: `ReportRow` stores indentation steps but not SPDocument's complete recursive object identity. The port measures keys per indentation level within the displayed item and maps each step to 20 points; it does not yet reproduce separate measurements for every recursive object or the special +40 path. Do not describe those unrepresented cases as verified 1:1.

Do not conflate that rich-text layout with plain-text export. `plainTextRepresentationForDataTypes:` calls `stringForDataTypes:`, whose `_stringForItem:dataType:indentation:isUnit:` procedure (`0x3f007cdf`) builds indentation from literal spaces and recurses with `indentation + 4`; it does not create `NSTextTab`s. REA batch evidence `ev_bb6ffaddccdaf97a5a238738f832018a5fe9536f8322405e5ec1f0c44f170cb1` retains these procedures. By contrast, `printOperationWithSettings:error:` (`0x3f009b1b`) appends `richTextRepresentationForDataTypes:` to an `NSTextView`; see batch evidence `ev_c5927f38a5b62465d2c9b6e5469fba3615c350d7b7c49fe07dbbc961dc952b1f`. The current port still prints `report.as_text()` through `QTextDocument::setPlainText`, so its print layout remains a known mismatch even though the on-screen rich-text rows now use dynamic tabs. The exact plain-text export formats and indentation also need a separate row-by-row audit before claiming that `--text`/Save is 1:1.

## 4. AppKit's dynamic context menu

### Archived structure

`NSTextViewContextMenu.nib` has this root order:

```text
Cut, Copy, Paste, separator, Quick Look Attachments, Font,
Spelling and Grammar, Substitutions, Transformations, Speech,
Writing Direction, Layout Orientation
```

There is no archived Select All item. AppKit filters the menu dynamically for the view and event.

For System Information's English, selectable, non-editable, rich-text report, the port uses:

```text
Cut, Copy, Paste, separator, Font, Spelling and Grammar,
Substitutions, Speech
```

Quick Look is absent without qualifying attachments. Transformations, Writing Direction and Layout Orientation are filtered out for this report. The lists do not take this text view's right-click menu.

The Font submenu order is:

```text
Show Fonts, Bold, Italic, Underline, Outline, Styles…, Show Colors
```

Spelling and Grammar is:

```text
Show Spelling and Grammar, Check Document Now, separator,
Check Spelling While Typing, Check Grammar With Spelling,
Correct Spelling Automatically
```

The filtered Substitutions structure is:

```text
Show Substitutions, separator, Smart Copy/Paste, Smart Quotes,
Smart Dashes, Smart Links, Data Detectors, Text Replacement
```

Speech contains Start Speaking and Stop Speaking.

### Validation facts from AppKit 10.9

The audited AppKit binary had SHA-256 `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`. Relevant local symbols were:

| Symbol | Address |
|---|---:|
| `-[NSTextView menuForEvent:]` | `0x70ba04` |
| `-[NSTextView validateMenuItem:]` | `0x384496` |
| `-[NSTextView validateUserInterfaceItem:]` | `0x3852af` |
| `-[NSTextView startSpeaking:]` | `0x70f25c` |
| `-[NSTextView stopSpeaking:]` | `0x70f447` |

For this report:

| Item | Mavericks state |
|---|---|
| Cut / Paste / editing commands | disabled because the view is not editable |
| Copy | enabled only with a nonempty selection |
| Show Fonts / Styles… / Show Colors | enabled for the selectable rich-text view |
| Bold / Italic / Underline / Outline | disabled because trait changes require editing |
| Show Spelling and Grammar | enabled because the view is selectable |
| Check Document Now and spelling/substitution toggles | disabled because they require editing |
| Start Speaking | enabled for nonempty text; speaks the selection or the whole report |
| Stop Speaking | enabled while speech is active |

Current port limitations:

- Show Fonts, Styles… and Show Colors work through Darwinism's Qt dialogs; these are functional equivalents, not pixel-identical Aqua panels.
- Show Spelling and Grammar remains grey because no equivalent spelling panel has been implemented. This is a known mismatch with the enabled Mavericks item, not accurate validation.
- Speech is available only when a real Qt TextToSpeech engine initializes. An installed plugin is insufficient: its runtime library or daemon may be missing. Check `state()`, try real engines such as `flite` and `speechd`, and never substitute Qt's `mock` engine and claim that speech works.

## 5. Findings in other Darwinism apps

There is no shared context-menu factory across Finder, iTunes/Music, TextEdit and System Information. Each port must be checked independently.

### Finder

The original Finder `Localizable.strings`, parsed with `plistlib`, confirms entries including Open, Open With, Move to Trash, Duplicate, Make Alias, Get Info, Share, Quick Look, Clean Up Selection, Show View Options and Tags. The current Darwinism Finder adds non-Mavericks entries such as Run/Run in Terminal, Extract, Convert, Hide, New Terminal, New Document and Show Hidden Files. These are known differences; no Finder changes were made during the System Information audit.

### TextEdit

Original `DocumentWindowController::textView:menu:forEvent:atIndex:` customizes AppKit's menu only for multi-page documents. It removes Layout Orientation and empty submenus. Current Darwinism TextEdit falls back to Qt's default `QTextEdit` menu, so it is not accurate to this evidence.

REA evidence:

- `ev_e5a693aef99934433f4eed3709806eb7567fca593a8315ebdcf5f229e781905d` — the delegate method;
- `ev_fe3a5702132f7d16fc237e104375ce316c2760ef85a078902ef2dfbfc90947d3` — the removal block.

### iTunes/Music

The original iTunes.app was absent from both inspected BaseSystem and Essentials payloads. Its exact 10.9 context menu therefore remains unverified. The current Darwinism implementation hand-builds `QMenu` and uses “Show in Folder”; do not report a suspected “Show in Finder” mismatch as proven without the original artifact.

## 6. Window and path-control details worth reusing

- `SPWindow.nib`'s path bar is 20 points high in the reference metrics.
- The English nib has two different splitters: outer object 186 has `NSDividerStyle = 2`, inner object 185 has `NSDividerStyle = 3` (REA parent `ev_df61a6bd53f047aef20417211512668a4acf025bc0b221ef7aa68f630105c188`). In AppKit 10.9 (SHA-256 `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`), `-[NSSplitView dividerThickness]` at `0x112c17` returns 1.0 for style 2 and 10.0 for style 3. Style 1 returns 9.0.
- `-[NSSplitView _currentDividerDimpleVariant]` at `0x11ed7e` selects `_kCUIVariantDividerSplitterRodMail` for style 3; `-[NSSplitView _drawDividerDimpleInRect:indicatorOnly:]` at `0x121e20` uses `_kCUIWidgetDividerSplitter`. The corresponding CoreUI `ArtFile.bin` (SHA-256 `6be5c006ed828eeabdcaea80d94e3c0d581413dd05e5c49242b4a98e4bc00dbd`) contains the 12×10 horizontal mail-variant tile (image 1987) and 4×4 mail-variant dimple (image 1984). The tile has B1 hairlines and rows `FA F8 F5 F2 F0 ED EA E8`; style 2 uses the single-line CC artifact.
- The port now has `MacSplitterHandle`: style 2 is constrained to an actual 1-pixel widget (QStyle otherwise imposes a 5-pixel minimum), and style 3 paints the CoreUI rows as a nine-patch with the small alpha dimple. Tests inspect the rendered pixels, including the gradient, B1 edges, CC thin line and centered dimple. Do not stretch the whole 12×10 bitmap: that incorrectly scales its one-pixel side edges into wide bands.
- Verified scope is the normal light facet at the tested scale. Active/inactive, pressed/hover, color-managed and HiDPI variants still need reference captures; the dark palette deliberately falls back to QStyle.
- `NSPathCell` shrinks middle components, largest first, rather than hiding them or adding scroll arrows. The current/last component keeps its full width. Account for the computer chrome, separators and layout gaps before calculating overflow, and recompute on resize.
- Contents stripe parity must be assigned after `expandAll()`. Numbering while branches are collapsed leaves child rows with stale parity when signals are blocked.
- Wayland's foreign-toplevel protocol has no separate application-hidden state. Hide Others currently borrows minimized state. Track only windows hidden by this process; Show All must not restore every window the user minimized manually. A private two-client check confirmed that Hide Others → Show All restores the hidden client while a manually minimized client stays minimized.
- Known remaining race: the current ownership list is updated optimistically and cleared before the compositor confirms restoration. An unminimized notification that arrives before hide confirmation can also drop ownership. The two-client check does not exercise those orderings, so repeated Hide Others/Show All requests during compositor state transitions remain unverified.

## 7. Verification workflow

```sh
meson compile -C build
meson test -C build system-information-window --print-errorlogs
meson test -C build --print-errorlogs
```

For interactive checks, use a private headless Wayfire and a separate runtime directory. Never capture or modify the user's real session:

```sh
export XDG_RUNTIME_DIR=/tmp/APP-AUDIT/rt
export WAYLAND_DISPLAY=wayland-1
export QT_QPA_PLATFORM=wayland
```

Exercise every enabled menu action in a fresh process, and check disabled actions separately. Test the actual context-menu event, keyboard selection, first-responder routing and modal-panel cancellation. `QWidget::grab()` is useful for inspecting the exact menu rendering; a programmatically opened popup can be dismissed by a compositor and should not automatically be diagnosed as an application bug.

Keep tests hardware-independent. Do not require a GeForce device, a particular GPU, a serial number or a working audio daemon unless the test explicitly supplies a mock for that dependency.

## 8. Remaining route to 1:1

| Area | Feasibility and next evidence-based step |
|---|---|
| Divider | Normal light style 2/3 facets are now implemented and pixel-tested. Capture the remaining appearance states before calling every state 1:1 |
| Rich print | Feasible in the port. Build one shared rich `QTextDocument` representation for screen and print instead of calling `setPlainText(report.as_text())`; compare the resulting tabs and recursion with `richTextRepresentationForDataTypes:` |
| Recursive report layout | Feasible but structural. Preserve recursive object/group identity in `ReportRow` or `ReportItem`, measure each group separately and encode the observed +20/+40 paths instead of inferring everything from one indentation integer |
| Plain-text Save / `--text` | Feasible. Resolve the remaining CFString formats in `_stringForItem:` and compare representative rows byte-for-byte; do not reuse the rich-text tab rules here |
| Open / Open Recent / `.spx` | Feasible as a larger document-controller project. Start with the declared document types and `SPDocument` read/write procedures, then add file-backed validation and recent-document menu population |
| Help | Feasible as a separate component. Locate and inspect the real `SystemInformation.help` bundle before implementing its viewer; the app bundle's `Info.plist` alone does not supply the help content |
| Network Utility | Requires a separate application port or an explicitly supported external equivalent. The original selector only launches `com.apple.NetworkUtility` |
| Send to Apple | UI and serialization are portable; the real upload is an external privacy/network operation. Keep it disabled until the endpoint, data and user authorization are explicit |
| Aqua panels and speech | Font/Color panels can be approximated with shared Darwinism Aqua widgets. Spelling and real speech need actual backend implementations; grey placeholders and Qt's mock speech engine are not 1:1 |

## Definition of done for another port

- [ ] Original bundle version and artifacts identified.
- [ ] Menu titles, order, shortcuts and dynamic items checked against nibs/strings.
- [ ] Enabled states checked against validation methods, not guessed from editability alone.
- [ ] Text selection, keyboard behavior and first-responder routing tested.
- [ ] Every enabled action exercised; every disabled item has an evidence-based reason.
- [ ] Context menus checked per application; no assumption of a shared implementation.
- [ ] Visual metrics checked at narrow and wide sizes and after refreshes.
- [ ] Full build and tests pass in a private harness.
- [ ] Every remaining platform limitation is listed explicitly; no unsupported `1:1` claim.
