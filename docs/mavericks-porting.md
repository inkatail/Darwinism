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
