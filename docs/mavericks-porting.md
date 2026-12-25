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

### What Show System Report actually does

Fresh REA analysis of `SPApp::showSystemReport:` at `0x10000e521` (evidence `ev_827f368a5869c60df16030a5bd4fef27df3a3303b569262327d5bf7224c4b243`, application SHA-256 `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b`) shows this exact sequence:

1. Enumerate `NSDocumentController.documents` in controller order.
2. On the first document whose `isLoadedFromFile` is false, call `showWindows` on that document and stop.
3. If every document is file-backed, or there are no documents, call `newDocument:`, take object 0 from the controller's document array and call `showWindows` on it.

It does **not** refresh the hardware report and does not unconditionally create another window. The current port has only one live, unbacked report and no `.spx` document input, so its `showNormal(); raise(); activateWindow()` is equivalent for that supported state, including re/showing the existing window after Close. It is not yet the original multi-document/file-backed behavior.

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
- Print uses Qt's dialog and paper rendering, but now builds the same rich `QTextDocument` representation as the screen, including `reportHeader`, 11/13 pt fonts and per-object tabs. It is not AppKit's print renderer, so pagination and final paper metrics still need reference captures.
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

The original `SPSupport.framework` binary (SHA-256 `b637bae3b3dba03c7e39679d4ea7e29634d2a173fcd4a18f04a9466c6fe6d1ea`) provides decisive evidence for three different representations. Do not conflate them: the screen uses `attributedStringForItem:dataType:` without a header, Save/`--text` uses `plainTextRepresentationForDataTypes:`, and print uses `richTextRepresentationForDataTypes:`.

#### Rich screen and print

REA evidence `ev_ae75e1a122fede205096f842b73778f9b8f42b9967e092b9ca91482d26de5cbd`, procedure `0x3f006923`, establishes:

```text
title_format = "%@:\n"
key_format   = "  %@:"
value_format = "\t%@\n"
```

For **each recursive object**, SPDocument measures every ordered key, including a key whose value is an array of child dictionaries. It creates one `NSTextTab` at **widest key + indentation + 8**, sets `firstLineHeadIndent` to the indentation and `headIndent` to that tab location, and inserts a real tab before every value. A long key never falls back to a literal space. Array-of-dictionaries children recurse with **+20 points and `isUnit=true`**; the separate final `_items` collection recurses with **+40 points and `isUnit=false`**.

Named item titles use bold small system font; report-root titles use bold regular system font. Local shipped-AppKit disassembly (SHA-256 `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`) confirms the sizes: `+[NSFont systemFontSizeForControlSize:]` at `0x63beb` reads 13.0 at `0xd1efb0` and 11.0 at `0xd1f0b0`; `systemFontSize`/`smallSystemFontSize` at `0xb3452`/`0x90a86` pass control size 0/1. Fresh REA AppKit queries timed out during cold analysis, so these font facts are local artifact observations, not fresh REA Evidence.

The port now has one shared builder in `report_text.cpp` for screen and print. `ReportItem::group_row` preserves the two recursion identities instead of inferring them from a flattened indentation integer. `Graphics/Displays` stores each monitor as its own child object, while `fillContents` deliberately excludes group children from the outline. Tests inspect actual rendered X coordinates for two children with different key widths, verify independent value columns, include headings in the widest-key measurement, and check the distinct +20/+40 paths and 11/13 pt title fonts.

#### Plain Save and `--text`

`_stringForItem:dataType:indentation:isUnit:` at `0x3f007cdf` uses literal spaces, not text tabs. Instruction-level REA assembly (`ev_cae7cfc5fd7e27b195385f8b540130f23b9b321c63c9e0862e5294269f92d9e7`) and CFString reads establish these exact formats:

| Case | Format |
|---|---|
| Report-root title | `%@%@%@\n\n` |
| Named-item title | `%@%@%@\n`, plus one more LF when `isUnit == 0` |
| Heading without a value | `%@  %@%@\n` |
| Key and value | `%@  %@%@ %@\n` |
| Additional empty line | `\n` |

The arguments are indentation, localized key/title, colon and value as applicable. The space before a value is literal even for an empty value. Both recursive paths add **4 literal spaces**; array children pass `isUnit=true`, while final `_items` children pass `isUnit=false`. Private identifiers beginning with `_` and properties marked `_deprecated` are skipped. The procedure finally replaces the NUL produced by `stringWithFormat:"%c", 0` with a space. Resolved keys include `_name` (`ev_97ea5298fe4df65fc7a4715d09c394546a2a853a07fc3ca80c7fa4d5fb728aa8`), `_dataType` (`ev_9075aa1687e706f425e8fc86c2b467cc4a7bc242e6b86b8ebdc87caf6a804622`), `_items` (`ev_1a19beef61fab3b2cdb301b63bc8fe3aa73cbc726af1b8dfb769cbf30290c05e`), `_isByteSize` (`ev_16f48c5328d3c93973893ce8b899bea9bc25e1167f8b9640da8cced1ac1d2b42`) and `_suppressLocalization` (`ev_e9be0e2087861696e53de2ad0c6e00f6110e899891be44b637ccece323b263af`).

`ReportText::plainItem` implements these formats directly. Hardware-independent tests compare a complete synthetic nested report byte-for-byte, including blank lines, 4/6/8/10-space indentation, the literal space before an empty value and NUL replacement.

#### Export order and `reportHeader`

`dataTypes` is a flat collection sorted by localized name with `compare:` (`ev_11f0d110bf4f879a6d982f3954b614e0d3b32c7e5a9070e784790a148d8940fd` and comparator `ev_2337b49c583a81cf81128b3f82943bf13b33e3dcb2fb1d6b1900dc5b9dad7f0f`). `reportsForDataTypes:` returns one report per data type (`ev_6733e3eff69bc68996805761e85ab5445bf39847afbbbfcea97a8100694a7701`); it does not build the sidebar's Hardware/Network/Software tree. `stringForDataTypes:` skips a report whose `_items` count is zero. The port therefore sorts flat export roots independently of GUI order and does not export a part's `note` as an invented item.

That empty-report distinction is verified, not inferred from the old port test. `SPReporter::updateDictionary:` only initializes metadata, `_items`, properties and `_timeStamp` (`ev_b4c8a63cdc25c001bae591f1ac443d125a14f8c564780255ce08651d5a1d87da`). When the count is zero, `SPWindowController::_displayResultsForDataType:` localizes `no_info_found` or `reporter_error` for the window's text view (`ev_5617c62dde0b01b0e49bfdf48532592b83fb4d12b12c6432e9cd3062ac17e997`; CFString xref `ev_bd25d520ddba92b97df270945358fcdc1c03a4049fb8abccf9a65fadce9b119f`). Thus `note` belongs to GUI presentation, while plain/rich export omits the empty report.

`reportHeader` (`0x3f0085ad`, assembly `ev_9e40f19d9a8a3f5ef8fbe73f4d04ba19e766cf50a7a793d8ed7f39ac5d3cc96a`) does the following:

1. Reads `SPSoftwareDataType`, takes the last object of its `_items`, and reads `local_host_name` (empty fallback).
2. Reads the report's `_timeStamp` and calls `localizedStringFromDate:dateStyle:timeStyle:` with both styles equal to 1 (`ShortStyle`).
3. Uses format **`%@\n%@\n\n\n`** (`ev_8f91e3760674712f580fedae57bd302bb1f76841d96c1d0022645e16f4a9e35f`): host, LF, localized date/time, three LFs.
4. For rich representation, applies bold regular system font and right alignment (`2`). Plain representation concatenates header and body with **`%@%@`** (`ev_40e8047d2fae6679010e656b728b0624611b0f5755206ab860fdf67627438d17`), with no extra separator.

`Report` stores the host name and timestamp when the report is built; showing or printing does not silently refresh them. The real `--text` command was run in a private offscreen settings harness and produced the expected header, sorted roots and recursive indentation.

#### Remaining text limitations

- `QLocale::ShortFormat` is the platform equivalent of short date/time styling, but its punctuation and ordering are not guaranteed to match `NSDateFormatter` byte-for-byte in every locale.
- Current reporters store already localized/formatted row values. They do not yet preserve every original property metadata path, including all `_isByteSize`/`_suppressLocalization` decisions, hyperlinks, warning colors and cursor attributes.
- Qt's rich-text layout and print renderer are not AppKit. Dynamic tabs and indentation are tested, but line breaking, pagination and final paper metrics still need reference captures.
- These changes do not prove that every reporter's hardware inventory or value localization is complete. No Linux hardware value was altered to imitate a Mac.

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

### Comparative audit: System Information versus Finder

A separate read-only source audit confirmed that the two apps deliberately need different menus. System Information's `MacReportText::contextMenuEvent` opens the AppKit-style dynamic report menu; Finder's `FinderWindow::showContextMenu`/`populateMenu` builds a file/document menu. Using System Information's text menu in Finder, or Finder's file menu in the report, would be wrong.

For System Information, the root order and Font/Spelling/Substitutions/Speech submenu structures match section 4. Copy and Speech are revalidated when the menu opens, the lists have no report context menu, and the reviewed paths contained no empty-`std::function` crash. The known enabled-in-Mavericks but grey-here `Show Spelling and Grammar` remains a real mismatch. `Show Substitutions` being grey is only an inferred possible mismatch; the available evidence does not settle it, so it was not changed by analogy. Qt font/color dialogs and real-engine speech gating remain functional/platform limitations.

Finder contains the document entries already listed above and the known non-Mavericks additions. The latest audit also found Cut/Copy/Paste Into Folder, New Folder with Selection, Open in New Tab, Rename, Show Original, Services and trash-specific items whose 10.9 state is **unknown**: no Finder 10.9 artifact was present under the inspected `/tmp` roots. Therefore System Information is more accurate **relative to its own available reference**, but Finder cannot be fully scored from the current evidence. Keyboard-invoked report context menus and the Find field's default `QLineEdit` menu also remain untested/unverified.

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
| Rich print | Shared rich builder is implemented for screen and print, with header and per-object tabs. Capture AppKit pagination/paper output before calling the final renderer 1:1 |
| Recursive report layout | `group_row` now preserves array-child versus final `_items` identity; independent measurements and +20/+40 paths are tested. Complete remaining reporter metadata and AppKit line-breaking comparison |
| Plain-text Save / `--text` | Recovered formats, literal indentation, flat name sorting, empty-report filtering and header are implemented and tested. Verify locale-specific date punctuation and every reporter's value metadata |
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
