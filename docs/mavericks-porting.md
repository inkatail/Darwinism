# Porting and repairing OS X 10.9 applications

These notes collect the methods and the concrete Mavericks findings from the System Information repair. Use them for other ports, but treat the app-specific conclusions as evidence about those artifacts, not as rules that every application follows.

The separate tabbed About This Mac / classic About panel audit, including exact window metrics, Storage Zoom, separators, menu routing, artwork, live Wayland tests, and unresolved rendering differences, is in [about-this-mac-mavericks.md](about-this-mac-mavericks.md).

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

- Open/Open Recent and real `.spx` document I/O are not implemented. Current GUI Save offers only UTF-8 `Text (*.txt)`; the original `dataOfType:error:` supports native XML, RTF and UTF-16 plain text, detailed in the re-audit below.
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

The original `SPSupport.framework` binary (SHA-256 `b637bae3b3dba03c7e39679d4ea7e29634d2a173fcd4a18f04a9466c6fe6d1ea`) provides decisive evidence for several different representations. Do not conflate them: the screen uses `attributedStringForItem:dataType:` without a header, print uses `richTextRepresentationForDataTypes:`, and `plainTextRepresentationForDataTypes:` is one of three original Save formats. The port's additional `--text` option uses the plain representation, but `--text` is not a byte-for-byte equivalent of the original GUI Save panel.

#### Rich screen and print

REA evidence `ev_ae75e1a122fede205096f842b73778f9b8f42b9967e092b9ca91482d26de5cbd`, procedure `0x3f006923`, establishes:

```text
title_format = "%@:\n"
key_format   = "  %@:"
value_format = "\t%@\n"
```

For **each recursive object**, SPDocument measures every ordered key, including a key whose value is an array of child dictionaries. It creates one `NSTextTab` at **widest key + indentation + 8**, sets `firstLineHeadIndent` to the indentation and `headIndent` to that tab location, and inserts a real tab before every value. A long key never falls back to a literal space. Array-of-dictionaries children recurse with **+20 points and `isUnit=true`**; the separate final `_items` collection recurses with **+40 points and `isUnit=false`**.

Named item titles use bold small system font; report-root titles use bold regular system font. Local shipped-AppKit disassembly (SHA-256 `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`) confirms the sizes: `+[NSFont systemFontSizeForControlSize:]` at `0x63beb` reads 13.0 at `0xd1efb0` and 11.0 at `0xd1f0b0`; `systemFontSize`/`smallSystemFontSize` at `0xb3452`/`0x90a86` pass control size 0/1. Fresh REA AppKit queries timed out during cold analysis, so these font facts are local artifact observations, not fresh REA Evidence.

The port now has one shared builder in `report_text.cpp` for screen and print. Its `base_font` argument is the **regular 13 pt face**, because SPSupport applies `smallSystemFontSize` itself for rows and named titles. The report widget's already-small 11 pt font must not be passed as that base. `ReportItem::group_row` preserves the two recursion identities instead of inferring them from a flattened indentation integer. `Graphics/Displays` stores each monitor as its own child object, while `fillContents` deliberately excludes group children from the outline. Tests inspect actual rendered X coordinates for two children with different key widths, verify independent value columns, include headings in the widest-key measurement, and check the distinct +20/+40 paths and 11/13 pt title fonts.

#### Plain text representation and `--text`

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

`dataTypes` is a flat collection sorted by localized name with `compare:` (`ev_11f0d110bf4f879a6d982f3954b614e0d3b32c7e5a9070e784790a148d8940fd` and comparator `ev_2337b49c583a81cf81128b3f82943bf13b33e3dcb2fb1d6b1900dc5b9dad7f0f`). `reportsForDataTypes:` returns one report per data type (`ev_6733e3eff69bc68996805761e85ab5445bf39847afbbbfcea97a8100694a7701`); it does not build the sidebar's Hardware/Network/Software tree. `stringForDataTypes:` skips a report whose `_items` count is zero. For these plain/rich representations, the port therefore sorts flat export roots independently of GUI order and does not export a part's `note` as an invented item. Native XML saving is a separate case, covered below.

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

#### Re-audit: selection, empty views and actual Save formats

This pass re-checked behavior rather than only layout. It used the System Information executable (SHA-256 `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b`) and SPSupport. No application code was changed during this review.

##### Text view versus outline view

`SPWindowController::_displayResultsForDataType:` (`0x10000f9b9`, assembly `ev_d213fed92f77431693bf6f1e6e1d382652675a31d6620d74efdfbc900c9c1635`) chooses the text path when any of these is true:

- `_columnCount == 0`;
- the report has at most one item and `lastObject` does not respond to `objectForKey:`;
- the report has at most one item and `lastObject[_items] == nil`.

Otherwise it uses the outline/table path. The selector and key are explicitly `objectForKey:` (`ev_f754f72fa44844671ee02636def404285153ac6296889c75c5286ad22dc976db`, `ev_81bd2d304d125742bd92acd06762c96db32bccf425e4c882e44e68b0aea30e01`) and `_items` (`ev_52716dae50d0148e1d43b1bfe596592947527867e90a9810ef8a3c74a4d65a7c`). It is therefore not correct to choose the view solely from whether the item count is zero or one.

The text path calls `textStorage`, `removeFromSuperview`, `adjustSubviews`, `setString:`, `beginEditing`, `appendAttributedString:` and `endEditing`, then resets the selection with `setSelectedRange:{0,0}`. For multiple items in this path it appends every item, not only the first. At count zero it localizes `no_info_found`, `reporter_error` or `reporter_timeout`, uses regular small system font and formats the message with `error_format`.

The English SPSupport resources (SHA-256 `ce71b1a5c9bf6b103c92516c88e59bfc5fa1efe1a278ee6d1b68c9086117e68`, locally decoded UTF-16) give:

```text
error_format = "%@";
no_info_found = "No information found.";
reporter_error = "There was an error while gathering this information.";
reporter_timeout = "The plug-in did not respond quickly enough while gathering this information.";
```

Thus the empty message has no extra newline from `error_format`. It is appended to the same selectable/searchable text view as ordinary results.

##### Contents multi-selection and navigation

`SPWindowController::outlineViewSelectionDidChange:` (`0x100010f39`, REA `ev_648abf3c1e7998f696700875c286f3f300a5e88e46abebab32e1d27b761e9bc5`) does the following for the Contents outline:

1. Clears the text storage and calls `beginEditing`.
2. Iterates **every index in `selectedRowIndexes`**, in index order.
3. Calls `attributedStringForItem:dataType:` for every selected row and appends each result.
4. Calls `endEditing`, resets with `setSelectedRange:{0,0}` and updates the path control.

The original therefore aggregates all selected items. Merely enabling extended selection in Qt is not equivalent behavior.

Sidebar selection is different: it clears `selectedDataType`, then dispatches a block after 100,000,000 ns (0.1 s). The block checks that the selection is unchanged before calling `_prepareToDisplayDataType:` (`ev_a29bbdd633334a1ce452b853ef868960b943ca8a0b90b3055e5afbd78b2e4bdf`). Preparation clears text/columns, reloads the outline, updates the path and dispatches report gathering asynchronously (`ev_f9bf5abf275cc20c6795db2926ba5ce5dce732e73db3317a6a92df3ed1a8083d`). The port gathers its report up front and switches immediately, so its timing and progress behavior are not the same.

`performFindPanelAction:` makes the current text view first responder and forwards the action to that same view (`ev_db763cdf677c320477eeb996c9c7cddf6df8604c3ea9db32496f8d90e4e92e78`). This confirms the port's current-detail Find scope. Wrap-on-no-match behavior was not established in this pass.

##### What `dataOfType:error:` actually saves

`SPDocument::dataOfType:error:` (`0x3f009958`, pseudocode `ev_fa56cb3ec08de18b0530043aae40fea9a2ac8324abb964064e5cfdf7efa0e0ca`, assembly `ev_45ed1fbd310f82a5b0ae0126224041be85110a9dd9d98cd91c2de1864c35e209`) maps types as follows:

| Requested type | Original representation and encoding | Current port at `6e2ad9d` |
|---|---|---|
| `System Report` (CFString value confirmed by `ev_c5e424bae3c90b3e04bd1a94211be3158faf96383770e89677dcca6a914ea423`) | `xmlPropertyListRepresentation`, encoding `4` = UTF-8 | Not implemented |
| `NSRTFPboardType` | `richTextRepresentation` rendered to RTF by `NSTextView` | Not implemented |
| `NSStringPboardType` | `plainTextRepresentation`, encoding `10` = UTF-16 | Only `Text (*.txt)`, written as UTF-8 |

`saveToURL:ofType:forSaveOperation:completionHandler:` performs the work asynchronously with progress (`ev_38e89c69f1497fd7a5bc8bf9fa9d1c045b42d870ee09399c9a3ff35940261a87`). The current synchronous UTF-8 text write is therefore not the original GUI Save behavior, including for plain text.

The empty-report skip is format-specific. Both `attributedStringForDataTypes:` and `stringForDataTypes:` test `_items.count != 0` before appending (`ev_9a8978dcfb883aabb8a0940db30ff87a5ce6d5ac5b8abd4f976e98cbf57c5aa6` and `ev_241e9de0bc9e5d91a531aa8953cba612da7323f9ed0be822d5b923bc486dc1ff`). In contrast, `_xmlPropertyListRepresentationForArray:` serializes the supplied report array directly as XML property list format `100`, without that count filter (`ev_664413eae338cd9c2dd36ed7ab6968f1284838a2ef2e8c352e34cff401d4366e`). Do not generalize the plain/rich skip to native `.spx` saving.

##### Comparison with the port and remaining unknowns

- **Observed mismatch:** Contents uses extended selection, but `currentItemChanged` calls `showItem` only for the current row. The original aggregates every selected row.
- **Observed mismatch:** `showSection` displays only the first overview item. The original text path appends every item; this becomes visible whenever an overview contains more than one.
- **Observed mismatch:** `showPart` unconditionally calls `contents->setVisible(true)`. Empty parts and a single item without `_items` take the original text path, while the port leaves an empty or single-row Contents table visible.
- **Observed wording mismatch:** the generic fallback is `No information is available about this machine here.` in the port, versus `No information found.` in SPSupport. Reporter-specific notes such as `No FireWire ports were found.` already have separate port strings and are not covered by this fallback criticism.
- **Matching facts:** `error_format` adds no newline; the note uses the same selectable/searchable view; the port widget's small font is also 11 pt. The note path lacks an explicit attributed-format construction and has no direct test.
- **Selection reset:** the original explicitly uses `{0,0}`. `showDetails` uses `moveCursor(Start)` for one item, but `showItem(-1)` has no explicit reset. `document->clear()` side effects and actual scroll position need a Qt/runtime test. Original evidence proves selection reset, not a particular scroll animation or final scrollbar offset.
- **Find:** current-detail scope matches the forwarded text-view action. Wrap/on-no-match behavior, multi-selection Copy validation and font/color persistence across navigation remain unverified here.
- **Save:** `report.hpp` calls `as_text` “Save/--text output”, and `window.cpp` refers to “Save's literal-space text”. Those comments describe the port's current TXT shortcut, not the original `dataOfType:error:` mapping, and should be corrected with the next code change. The port's `--text` remains useful as an additional plain-text inspection option, not proof of GUI Save compatibility.

The focused existing tests `system-information` and `system-information-window` still pass, but they do not cover these new multi-selection, empty-view, navigation-reset or Save-format cases. Passing them is not evidence that the mismatches above are fixed.

##### Implemented follow-up after `6e2ad9d`

The next code change addressed the established text/view mismatches without treating the historical audit above as a description of the new working tree:

- `ReportItem::has_items` now records whether the item dictionary itself has a final `_items` key. It is independent of `children` and of array-valued properties. Fresh SPDisplays REA evidence `ev_4a111dc06077f743a02966fd66300592f2cdd72f7a62ba57f6ddcc63ff7bf867` shows `SPDisplaysDevice::dictionaryRepresentation` building `spdisplays_ndrvs` separately and setting final `_items` only when its own registry-child array is nonempty. Therefore a monitor count must never set `has_items`. USB sets the flag when it appends final `_items` children; the present-empty metadata of every Linux reporter has not been recovered and remains unknown rather than guessed.
- A pure `shouldUseTextView` helper implements the recovered condition: zero columns, no items, or one dictionary whose own `_items` is absent takes the text path; multiple dictionaries or a present `_items` array takes the outline path when columns exist. Synthetic tests cover zero columns, empty, single-absent, single-present-empty and multiple-item cases, including multiple columns.
- Section overviews and text-path parts append **all** their top-level items to one cleared document. Contents now listens to `itemSelectionChanged`, walks selected visible rows in visual order and appends every selected object. Collapsed children are excluded. Clearing the selection clears the detail text rather than inventing an empty-report note.
- Empty text-path reports use regular, non-italic, non-underlined small text and no added newline. The generic fallback is now `No information found.`; reporter-specific notes remain separate. Navigation and multi-selection explicitly set a collapsed cursor at position zero. This proves selection reset only: no scrollbar reset was added because the original evidence does not establish the final scroll offset.
- Independent diff review found that rebuilding the path bar could delete a button during its own `clicked()` emission. `showPath` now hides old widgets and uses `deleteLater()`, with a real `QTest::mouseClick` regression test rather than only programmatic `click()`.
- A font-size question exposed a real double-scaling bug. Fresh REA pseudocode for `_attributedStringForItem:dataType:indentation:isUnit:` (`0x3f006923`, evidence `ev_ae75e1a122fede205096f842b73778f9b8f42b9967e092b9ca91482d26de5cbd`) explicitly constructs key/value/warning attributes with `smallSystemFontSize`, named titles with bold small system font, and report-root titles with `systemFontSize`. Screen and print call sites had passed the widget's already-small 11 pt font into a builder expecting the regular 13 pt base, producing approximately 9 pt rows (`11 × 11/13`). They now use `regular_report_font()`; rows/named titles are 11 pt, report-root/header text is 13 pt, and empty notes remain 11 pt. Tests assert all three roles and reject the old double scaling. Evidence export: `/tmp/si-rea-font-evidence.json`.
- The misleading Save comments now distinguish the port's TXT/`--text` shortcut from original GUI Save. The port still writes UTF-8 TXT; original plain Save is UTF-16. The exact original BOM bytes were not established in this pass, so the encoding was not changed by guesswork. Native XML/RTF Save remains unimplemented.

Verification after these edits: `meson compile -C build` passed; focused `system-information` and `system-information-window` passed; the direct offscreen interaction test completed 47 section/part selections; and the full `meson test -C build --print-errorlogs` run passed **13/13**. Tests compare every real section/part page with the report model on both text and outline paths, and cover aggregate order, collapsed-child filtering, empty-note formatting, cursor reset, the view condition, real mouse path navigation, mouse context clicks inside/outside a selection, keyboard context-menu selection preservation and the distinct 11/13 pt font roles without double scaling. They do not prove every reporter's `_items` metadata, AppKit scroll animation, locale-specific layout or Save compatibility.

##### SPDisplays: why one card can be text-only in Mavericks

A focused REA pass traced the complete report structure rather than inferring it from the number of monitors:

1. `SPDisplaysReporter::displaysReport` (`0x13e0`, evidence `ev_dedb268aa0f610060af305b36b09a7d26de961dd36f16790824151e2efc45eec`) creates an `SPDisplaysDevice` for **IORegistry's root entry** and returns its `dictionaryRepresentation`.
2. `initWithRootRegistryEntry:` (`0x3148`, evidence `ev_5bc3d1d829614e0ffc7057347df1dcdd26094551caf5f0f0272153d56f4c966d`) initializes every device's `children` to an empty array and stores its own `io_registry_entry_path_key`. The root-entry special case populates `children` with PCI/AGP devices. A non-root card merges immediate-child properties but does **not** append child `SPDisplaysDevice` objects.
3. `dictionaryRepresentation` (`0x4b29`, pseudocode `ev_4a111dc06077f743a02966fd66300592f2cdd72f7a62ba57f6ddcc63ff7bf867`, assembly `ev_f5ec825cfd0b2515f85b113995c4baa0a2a5c9cbfa8f31217bfe658fed8213c2`) starts a separate final array. It appends qualifying child-card dictionaries and sets the receiver's `_items` only when that array is nonempty. The card path independently builds `spdisplays_ndrvs` for displays. Local instruction annotation resolved the final key accesses at `0x6f9c` (`io_registry_entry_path_key`), `0x708e` (`spdisplays_ig-platform-id`) and `0x712c` (`_items`).
4. `updateDictionary:` (`0x145f`, evidence `ev_3193d8796b45e9adcfd48e3d180b4d8c6905d504872723f05f865abcdfd936f9`) reads `_items` from both the root display dictionary and the reporter, then calls `addObjectsFromArray:`. Local assembly at `0x149d`/`0x14d3` confirms both keys are literally `_items`. Thus the report's top-level items are the root's card dictionaries, not its monitors.
5. For a non-root card, `children` is empty. Its final-array display lookup uses its own registry path; `compileDisplayNodes` (`0x16e9`, evidence `ev_12fce50f9fb6a160fea0fcc5ee6ce45011b0c2f96be96726ec8b29da5b7bbc70`) maps display/IONDRVDevice paths, and the display builder (`0x3890`, evidence `ev_21e36eb8a56445c2dac483cfd7c2646ccaaeca842f15546d192bf39a86e0ce4a`) returns without adding properties when no display matches. With no matching display dictionary and no child objects, the card gets no final `_items` key. Its monitors can still be present under `spdisplays_ndrvs`.
6. `SPProperties.plist` marks `_name`, `sppci_device_type`, `sppci_bus` and `sppci_slot_name` as columns, so Graphics/Displays has table columns. Nevertheless `SPWindowController::_displayResultsForDataType:` (`0x10000f9b9`, fresh pseudocode `ev_5617c62dde0b01b0e49bfdf48532592b83fb4d12b12c6432e9cd3062ac17e997`; earlier instruction evidence `ev_d213fed92f77431693bf6f1e6e1d382652675a31d6620d74efdfbc900c9c1635`) chooses text when the column count is zero **or** when there are fewer than two top-level items and the last item lacks its own `_items`. The text branch removes the outline scroll view and appends the top-level items.

**Conclusion:** multiple top-level cards take the outline/table path. One ordinary card without card-level final `_items` takes the text path **even when it has monitors and even when table columns exist**. A single card that independently has final `_items` takes the outline path. Therefore the port's text-only Graphics/Displays view for one GTX 1050 Ti is consistent with the normal static Mavericks code path; hiding Contents is not itself a bug. The exact dictionary produced on a particular Mac still depends on its live IORegistry/display nodes, which were not executed here, so this is a static code-path conclusion rather than a runtime capture from that Mac.

Combined evidence export: `/tmp/si-rea-spdisplays-window-evidence.json` (13 records). SPDisplays-only export: `/tmp/si-rea-spdisplays-structure-evidence.json` (11 records).

### FireWire and Thunderbolt: recursive `_items` is not the only tree path

This pass corrected the reporter tree instead of flattening every Linux device into one list. The important distinction is between a dictionary's **final `_items` collection** and an **array-of-dictionaries property**. They have different rich/plain indentation, different `isUnit` behavior, and only final `_items` children appear in the Contents outline or set `has_items`.

#### FireWire evidence

REA evidence for SPFireWireReporter (binary SHA-256 `c3a2d7bf2fea5d87c12bbe69c7201dad88c5f2f9e771dafb1c54f4cdd4faacfc`):

- `ev_0aad82ae4917fc1f5091fa919b68cac43a5e168090ae4a6300b3e45e4b856eca` — the reporter adds top-level `SPFireWireBus` dictionaries.
- `ev_35ce27e6e30d9c85766efe8d8f8fb1070583bbec705fb76e3a23111afb242a53` — `SPFireWireBus::dictionaryRepresentation` puts its children in final `_items` only when the array is nonempty.
- `ev_f289180ebdb2420f7c2701755ee4e0ccbca7a20efe7d8710fc7f55e7885fad96` and `ev_6b59e48bd28d742c3a862f4d32637a0bb55fb4f61bbcd39d41cfb275057fa26e` — `SPFireWireDevice` and `SPFireWireUnit` split their children between final `_items` and a separate `units` property. A units-only dictionary has no final `_items` key.
- Local instruction annotation of `SPFireWireUnit::dictionaryRepresentation` at `0x3f32`–`0x3f50` resolved the previously ambiguous decompiler call: the key is literally **`_isUnitDirectory`**. A present key selects `units`; an absent key selects final `_items`. The stores at `0x3fa5` and `0x3fd8` independently resolve to `_items` and `units`.
- The extracted English resources say **`units = "Sub-units"`** and SPProperties gives `units` order 80. Resource SHA-256 values are `942bf7155762464ddd9684a5bd5ab6eac052a0d4e613f48dc579e25102c37e51` (`Localizable.strings`) and `efa012d498e72649806ca27f45794d144c6b6076b38e090991570e1bb13423ce` (`SPProperties.plist`).

Linux's stable [`sysfs-bus-firewire` ABI](https://github.com/torvalds/linux/blob/master/Documentation/ABI/stable/sysfs-bus-firewire) independently names `fwN` as a node and `fwN.M` as a unit. The port therefore uses canonical sysfs ancestry for topology and the ABI name only for the unit/property classification. It does **not** use `fwX.Y → fwX` as a topology fallback: a flat canonical topology must remain flat. `apply_firewire_unit_properties` adds the `Sub-units` heading, assigns the corresponding `group_row`, and recomputes `has_items` from final children only. Linux may not expose a distinct object for Apple's bus level; the port does not invent one.

#### Thunderbolt evidence

REA evidence for SPThunderboltReporter (binary SHA-256 `2f42c6d3bc52bb18b9d89c45de69045b8035fe7a18c042d416b7667992da492a`):

- `ev_111dc23ddcc4f41c2d6233c2ccf19a8238481075e82b3e25d3a9c11be0f97b26` — top-level report objects are `SPThunderboltBus` instances.
- `ev_42dea3e6b1e882f9aec89e08b53e51fb8c34dac6effd5b50f479ef5cd5baee81` — the bus dictionary and its naming behavior. Missing UID uses localized `thunderbolt_bus` (`Thunderbolt Bus`); other cases can use a numbered bus name. Linux `domainN` is not proof of Apple's UID/number, so the port uses the conservative generic name rather than inventing `Thunderbolt Bus (domainN)` or a number.
- `ev_4eea881ec745adfac17c352c435fa4262572fe8b427e18d473cc88349d404d41` and `ev_913db93d6da8e8d9c2c2986669717745bb39f309fcede6bab54962921a0fc84b` — recursive device children use final `_items`. Volumes, switches and receptacles are separate properties, not reasons to flatten the device tree.

The port retains roots matching anchored `domain[0-9]+` (so a device such as `domain0.0` cannot accidentally become a bus root) and uses canonical ancestry for other devices. It does not infer Thunderbolt topology from device names. Volumes/switches/receptacles and every original property row are not yet fully ported.

#### Shared tree identity and verification

`rooted_report_items` now records stable reporter/sysfs identifiers separately from display names. Path links, expansion keys and refresh selection use those identifiers, so two identical docks named `Dock` no longer select or link to one another accidentally. Older manual items without identifiers retain the display-name fallback.

Hardware-independent tests cover final versus property children, units-only `has_items=false`, mixed units/final children, leaf and present-empty flags, trails and identifier trails, missing parents, cycles, self-loops, duplicate order entries, canonical symlink ancestry, the `0-1` versus `0-10` path boundary, flat FireWire siblings, anchored Thunderbolt domain names, detail-level `group_row` remapping/removal, and a real path-button click between two same-named docks. No physical FireWire/Thunderbolt topology was executed. The Linux `route`/`route_string` attribute coverage and present-empty metadata of other reporters remain unverified rather than guessed.

Evidence exports: `/tmp/si-rea-firewire-structure-evidence.json` and `/tmp/si-rea-thunderbolt-structure-evidence.json`.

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
| Show Substitutions | disabled because `orderFrontSubstitutionsPanel:` requires editing |
| Check Document Now and spelling/substitution toggles | disabled because they require editing |
| Start Speaking | enabled for nonempty text; speaks the selection or the whole report |
| Stop Speaking | enabled while speech is active |

A later instruction-level local audit resolved the previously open Substitutions question. In AppKit SHA-256 `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`, `validateUserInterfaceItem:` at `0x3852af` compares `orderFrontSubstitutionsPanel:` at `0x3853a9` and branches to `0x385403`, which calls `isEditable`; `showGuessPanel:` at `0x38551a` instead branches to `0x385535`, which calls `isSelectable`. Thus grey Show Substitutions is accurate for this non-editable report, while Show Spelling and Grammar follows the selectable branch. Fresh REA decompilation of cold AppKit timed out, so these are explicitly local disassembly observations, not newly minted REA evidence IDs. Objective-C selector references were resolved directly from `__objc_selrefs` and `__objc_methname`.

Current port limitations:

- Show Fonts, Styles… and Show Colors work through Darwinism's Qt dialogs; these are functional equivalents, not pixel-identical Aqua panels.
- Show Spelling and Grammar remains grey because no equivalent spelling panel has been implemented. This is a known mismatch with the enabled Mavericks item, not accurate validation. Show Substitutions is different: its grey state now has direct `isEditable` validation evidence and should remain grey.
- Keyboard-invoked Qt context menus preserve the current selection instead of hit-testing a synthetic mouse position; this is tested in the port. AppKit's inspected `menuForEvent:` uses `locationInWindow` and `_getGlyphIndex:characterIndex:forWindowPoint:...` (`0x70bb16`/`0x70bc44`), so a direct original keyboard-equivalent path was not established and is not claimed.
- Speech is available only when a real Qt TextToSpeech engine initializes. An installed plugin is insufficient: its runtime library or daemon may be missing. Check `state()`, try real engines such as `flite` and `speechd`, and never substitute Qt's `mock` engine and claim that speech works.

### Recovered Aqua rendering: translucency, dimensions, separator and hover

The shared Darwinism Aqua menu style is not a sufficient 10.9 reference: it uses white alpha 242, a different approximation of the selection colors and 19 px items. This pass recovered the actual light CoreUI facets and kept the new style **local to System Information's report context menu and its submenus**. It does not alter the menu bar, shell QML, Finder or other apps.

Artifacts:

- CoreUI `ArtFile.bin`, SHA-256 `6be5c006ed828eeabdcaea80d94e3c0d581413dd05e5c49242b4a98e4bc00dbd`.
- HIToolbox x86-64, SHA-256 `b42ea4d43a80b588ab86edfa2aadb2afb431043ab59dea49eb2458b84ebb19af` (universal binary `2907744af88b7acc4d3b1ffe96a5c2be8c8da26708eb3b51f5b4878dc93342d1`).
- CoreUI x86-64, SHA-256 `b928618c86c56e8c083fdc81d9f97e99d3741ba58e53737a2bf18fe7d6a08881`.
- AppKit SHA-256 `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37`.

#### Observed asset facts

| Asset | Recovered facts |
|---|---|
| `0943-menu-allround.png` | 20×20; 3×3 slicing with columns **4/12/4** and rows **5/11/4**. Interior **#F7F7F7, alpha 251/255**. Antialiased rounded edges and **no dark border**. Thus the menu is slightly translucent, not opaque and not an arbitrary mostly-transparent window. |
| `0948-menu-selection.png` | **11×22**, opaque. One-pixel **#0048E7** border; vertical gradient from row 1 **#3F77F3** through row 20 **#2560F5**. These are facts about the PNG only: the later IDA call-chain recovery proves that this is **not** the rendition used for an ordinary `HIStandardMenuView` selected item. Do not infer the normal hover path from the asset name. |
| `0949-menu-straighttop.png` | Pixel-identical to 0943 but different slicing metadata (rows 8/8/4). The complete popup-versus-hierarchical variant mapping was not proved, so the port uses 0943 for both rather than claiming a proven variant distinction. |

The copied resources retain the original bytes: `menu-allround.png` SHA-256 `6e19dbbc23f2c50e0ec54df355b5be425a3dce5e840aef7e7be47bab36d03438`, `menu-selection.png` SHA-256 `ac05f105c87d1ed36ff94eb5f556d5af2f8789081b463632ceaed3aea6f76bf4`. The selection PNG is retained only as a reference artifact; ordinary selection no longer renders it.

#### Metrics and drawing evidence

- **Observed locally in HIToolbox:** `__HIThemeDrawMenuBackgroundWithRenderer` at `0x6ddc8` expands the supplied rectangle by **4 points above and below** before calling CoreUI (`y - 4`, `height + 8` at `0x6e123`–`0x6e155`). The port uses a 4 px vertical menu margin.
- **Observed locally in AppKit:** `NSMenuItemCell::calcSize` at `0x1ac2bc` assigns separator height **12.0** at `0x1ac3d2`. Ordinary height starts at 14, takes the maximum of title/image/state heights, then adds **5.0** at `0x1ac6a6`, followed by any border inset.
- **Inferred, not an end-to-end runtime measurement:** the normal **22 px** item height follows from the recovered 14 px menu font's approximately 17 px line plus the 5 px padding. The 22 px size of PNG 0948 is not independent proof because that rendition is not the ordinary selection path. The height is not justified by misreading the immediate 11.0 in HIToolbox's hierarchical path as a selection width.
- **Observed locally:** `_HIThemeGetMenuExtra` at `0x75818` removes two pixels at the bottom of the default content rectangle, changes that to one above/three below for an icon, and reserves 39 pixels on the appropriate side for a hierarchical item. `HIThemeDrawMenuItemInternalWithRenderer` draws the selected widget with the original item rectangle, not that reduced content rectangle. The port therefore draws selection over the full 22 px row and text in the reduced content rectangle.
- **Observed locally:** the light/non-dark CoreUI separator branch draws one black-alpha-0.1 line. `CUICalcAlignedBounds` centers a one-pixel line vertically; HIToolbox insets the separator rectangle horizontally by one pixel. The other, dark branch has separate white/black lines and is not used for this light facet.
- **Observed locally:** HIToolbox state 1 selects `kCUIWidgetMenuItem` with pressed state. The earlier inference that this leads to the `menu/selection` PNG 0948 was wrong; the completed HIToolbox → CoreUI call chain and the actual normal gradient are documented in the REA/IDA follow-up below.

#### Implementation and checks

`MavericksReportMenuStyle` is a Fusion-backed `QProxyStyle` installed only by `configureMavericksReportContextMenu`. It uses 14 px menu text, 22 px ordinary items, 12 px separators, 4 px vertical margins and the actual background PNG as a nine-patch. Ordinary selection uses the recovered CoreUI axial gradient and two horizontal hairlines, with no vertical border. The light palette is explicit even when Darwinism's shell is dark, matching Mavericks' light contextual-menu facet rather than inheriting a Linux dark theme.

Tests compare the background byte-for-byte with its source PNG; check every selection row against an independent CoreGraphics interpolation calculation, both hairline colors and the absence of the old `#0048E7` pixels; verify that widening leaves left/center/right pixels identical; verify separator alpha, inset and center line; check item/separator metrics and consistent mnemonic measuring/drawing; grab an actual offscreen `QMenu` and verify transparent corners plus alpha-251 interior; and verify root/submenu styling, the integrated menu height, and that the menu bar and unrelated menus keep their old style. Existing context-menu action and selection tests still pass.

#### Follow-up: dynamic width and the submenu image canvas

A fresh REA CLI 7.2.0 / Ghidra 12.2 pass followed the actual sizing and drawing path instead of treating Finder's stylesheet as the Mavericks reference:

- `_CalcMenuSizeOnDevice` (`ev_dcd950a5d35a6c571a146b721750955374811778aa8738e14e37186d00c99c0d`) sends the calculate-size event; `HandleCalculateMenuSize` (`ev_163273da1e7831f740d21bf88e01601a9ad4212a518d99191226cc41836621dd`) forwards it to the menu view's optimal-size implementation.
- `HIStandardMenuView::GetItemWidth` (`ev_84879d82287fa996d51aefbc9e3a08e71215a2f6ef2506b7e786a8504a82b60f`) computes a dynamic sum of item, text, image and command-key metrics. It does not justify one fixed menu width.
- `_HIThemeGetMenuExtra` (`ev_d7396e8cf37ccefcbaa1ef59a7c56a1b624d67416df998dee0e63d3fdff0f181`) writes top/left/bottom/right insets: two points at the bottom normally, one above and three below with an icon, and **39 points** on the appropriate side for a hierarchical item.
- `__HIThemeDrawMenuItemInternalWithRenderer` (`ev_5f05bd09d4c34f917df75de2ac489f5c9b23d4eb3ae23905af504a8561a13ee8`) selects `image.MenuSubmenu` or `image.MenuSubmenuLeft` with active/pressed/disabled state. Its default image canvas is **11×11**, positioned **10 points** from the trailing edge and vertically centered with `ceil((itemHeight - imageHeight) / 2)`.

The port now uses the same left margin, right margin and shortcut reservation in `sizeFromContents` and `drawControl`. This fixes the reproduced five-pixel clipping of “Spelling and Grammar”; the integrated menu grows from 205 to 210 px with the reference Lucida Grande 14 px font. The submenu polygon stays inside the recovered 11×11 canvas and uses the recovered position. The CoreUI background, separator, 22 px rows and 12 px separator are unchanged; the selection rendering is corrected separately in the REA/IDA follow-up below. Finder was used only as a secondary Qt layout reference, not as the visual authority.

New regression checks cover the long submenu title, shortcut width, every arrow pixel staying inside the recovered canvas, and the integrated report menu's width. Evidence exports are `/tmp/rea-sysinfo-menu-extra-evidence.json`, `/tmp/rea-sysinfo-calcmenu-device-evidence.json`, `/tmp/rea-sysinfo-handle-calcsize-evidence.json`, `/tmp/rea-sysinfo-getitemwidth-evidence.json` and `/tmp/rea-sysinfo-drawmenuitem-evidence.json`.

#### Follow-up: ordinary selection gradient and removal of the false outline (REA + IDA)

A REA 7.2.0 headless **IDA** pass followed the normal `HIStandardMenuView` path instead of choosing a rendition from the PNG name. This disproved the earlier 0948 linkage and identified the actual cause of the dark outline:

- `HIStandardMenuView::DrawItem` at `0x75cb0` sets the orientation argument to **0** at `0x76331` before calling `DrawThemeItem` at `0x76334`; `DrawThemeItem` forwards it at `0x76445`. `__HIThemeFlipIfRequired` at `0x2644a` consequently translates by `2*y + height` and scales Y by `-1` around the item. Local disassembly is saved in `/tmp/mavericks-rea/hi-standard-menu-view-draw-item.txt` and `/tmp/mavericks-rea/hi-standard-menu-view-draw-theme-item.txt`.
- IDA's `CUIArtFileRenderer::DrawMenuItem` at `0x14922` (`ev_9d5d18d6985b342e40f8852f4c07fa7394e2456e6a1e72d3e3d8a9dc8bd6e79d`) sends state **212 / pressed** to `DrawGradient(..., 10051)` at `0x149be`–`0x149d8`, not to `Draw1PieceWithImage`. Descriptor decoding (`ev_b4d306a6b5ddd9f85f25d8ec2aad2bd0d55b012f93fa2d17b4eaa50141004d95`) and the local constant-table recovery in `/tmp/mavericks-rea/map-cui-constants.py` confirm `pressed = 212`, `kCUIWidgetMenu = 365` and `kCUIWidgetMenuItem = 367`.
- `CUIGetTheme` (`ev_80e51c9e431443c7872dcc52b7831ff3450f2ffbca1ecaa2a1525e24ef65e391`) selects the default Aqua path unless `AppleAquaColorVariant == 6`. IDA's `DrawGradient` (`ev_2dcfef14ffa228d5ab418ad6a430d2f62b78f76ac99e5fd702e013d308ba6a18`) then chooses pair **62** and flags **9**: only the two horizontal edges are filled; flags 2 and 4 for vertical edges are absent. `HairlineThickness` (`ev_66773967eceaae7ba9da0c52f147c161c3ba2d49225205503a828b91bb5bc292`) is `floor(scale)`, hence 1 px at the reference scale.
- The color-table reader (`ev_77dc6616ce7b5b3d82f366f0b3acef1fda5b2b5e7ba440201cbed4eacb05da73`), axial-function construction (`ev_2e8f695c219795afa88f7165714f3a422dde44d6dd9c929931494b4e12ff2fd2`), rect shading (`ev_7e3e4b4c8cc7af58abb70ac497ca7db797206291ce8a337cd67aa06dd93dcdad`) and linear evaluator (`ev_40f72c7ad11f8c1a1ac6899f2d9937a809183208467bff7c16206ed82923b77a`) recover the exact colors and interpolation. After the HIToolbox flip, the visual result is:

| Facet | Recovered default-Aqua result |
|---|---|
| Top hairline | **#587FEE** (color 328), full row width |
| Interior | axial **#6389F8 → #2160F6** from visual top to bottom (colors 331 → 330), sampled at pixel centers over the 20 px interior |
| Bottom hairline | **#0D52EB** (color 325), full row width |
| Left / right edges | **No separate border or fill** |

The port previously treated 0948 as a nine-patch and deliberately preserved its `#0048E7` border on all four sides. That was the reported dark outline. The implementation now draws the recovered gradient and hairlines directly. Tests check the independent interpolation formula, both hairlines, complete absence of `#0048E7`, and identical left/center/right pixels after widening. The offscreen before/after capture is `/tmp/darwinism-menu-compare/system-gradient-before-after.png`: the old capture contains 460 old-border pixels in the selected row; the new one contains zero, with unchanged menu dimensions.

The complete IDA evidence bundle is `/tmp/rea-sysinfo-menu-gradient-coreui-evidence.json` (24 records). Additional local pseudocode is under `/tmp/mavericks-rea/coreui-*-ida.txt`. This conclusion covers the ordinary default-Aqua selected item at 1x; it does not claim the graphite, search/help, active/inactive or HiDPI variants.

Remaining limits are explicit: Qt's complete width is font-dependent and is not claimed to be pixel-identical to every AppKit menu; disabled grey and the submenu polygon's shape remain port approximations even though the arrow canvas and position are now recovered; the system font family is not bundled; compositor backdrop blur, color management, HiDPI, graphite selection and every active/inactive variant are unverified. `Qt::WA_TranslucentBackground` reproduces alpha compositing, not a proven macOS WindowServer blur. No global “1:1 menu” claim is made from these tests.

Local analysis files are under `/tmp/mavericks-rea/hitoolbox/`. The older `/tmp/si-rea-hitoolbox-menu-evidence.json` and `/tmp/si-rea-investigation-final.json` paths were reused and overwritten by later reporter investigations; they are not reliable menu evidence. Use the new exports listed above for this follow-up.

## 5. Findings in other Darwinism apps

There is no shared context-menu factory across Finder, iTunes/Music, TextEdit and System Information. Each port must be checked independently.

### Finder

The original Finder `Localizable.strings`, parsed with `plistlib`, confirms entries including Open, Open With, Move to Trash, Duplicate, Make Alias, Get Info, Share, Quick Look, Clean Up Selection, Show View Options and Tags. The extracted `English.lproj/MenuBar.nib` now also provides the archived global-menu structure and key equivalents. The current Darwinism Finder adds non-Mavericks entries such as Run/Run in Terminal, Extract, Convert, Hide, New Terminal, New Document and Show Hidden Files; these are known differences and are being triaged in `docs/re/RE_SPEC_Finder.md`, not treated as evidence of Mavericks behavior. The first menu/action-integrity slice is implemented and tested there (§8); it does not constitute full Finder parity.

### TextEdit

Original `DocumentWindowController::textView:menu:forEvent:atIndex:` customizes AppKit's menu only for multi-page documents. It removes Layout Orientation and empty submenus. Current Darwinism TextEdit falls back to Qt's default `QTextEdit` menu, so it is not accurate to this evidence.

REA evidence:

- `ev_e5a693aef99934433f4eed3709806eb7567fca593a8315ebdcf5f229e781905d` — the delegate method;
- `ev_fe3a5702132f7d16fc237e104375ce316c2760ef85a078902ef2dfbfc90947d3` — the removal block.

### iTunes/Music

The original iTunes.app was absent from both inspected BaseSystem and Essentials payloads. Its exact 10.9 context menu therefore remains unverified. The current Darwinism implementation hand-builds `QMenu` and uses “Show in Folder”; do not report a suspected “Show in Finder” mismatch as proven without the original artifact.

### Comparative audit: System Information versus Finder

A separate read-only source audit confirmed that the two apps deliberately need different menus. System Information's `MacReportText::contextMenuEvent` opens the AppKit-style dynamic report menu; Finder's `FinderWindow::showContextMenu`/`populateMenu` builds a file/document menu. Using System Information's text menu in Finder, or Finder's file menu in the report, would be wrong.

For System Information, the root order and Font/Spelling/Substitutions/Speech submenu structures match section 4. Copy and Speech are revalidated when the menu opens, the lists have no report context menu, and the reviewed paths contained no empty-`std::function` crash. The known enabled-in-Mavericks but grey-here `Show Spelling and Grammar` remains a real mismatch. Follow-up AppKit disassembly proved that grey `Show Substitutions` is correct for this non-editable view, so it was not changed by analogy. Keyboard invocation now preserves the report selection and has an offscreen regression test. Qt font/color dialogs and real-engine speech gating remain functional/platform limitations.

Finder contains the document entries already listed above and the known non-Mavericks additions. The earlier statement that Cut/Copy/Paste Into Folder, New Folder with Selection, Open in New Tab, Rename, Show Original, Services and trash-specific items had no Finder 10.9 artifact is **corrected**: the extracted `English.lproj/Localizable.strings` and `MenuBar.nib` are now available. Their presence and the archived global-menu structure are recorded in `docs/re/RE_SPEC_Finder.md`; exact dynamic context-menu order, enablement and alternate-item behavior remain **unknown** where the resources do not establish them. Therefore System Information is more accurate **relative to its own available reference**, but Finder cannot be fully scored from the current evidence. Keyboard-invoked report context menus now have a selection-preservation regression test; the Find field's default `QLineEdit` menu remains untested/unverified.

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

Latest verification after the recursive-reporter, app-local menu and selection-gradient changes: `meson compile -C build` passed and the full `meson test -C build --print-errorlogs` run passed **13/13**; `git diff --check` also passed. In addition to the earlier report/window checks, `system-information-window` now covers the CoreUI background source-pixel comparison, exact default-Aqua selection interpolation and hairlines, absence of the false `#0048E7` outline, width-invariant edge pixels, separator, real offscreen menu grab, app-local scope, synthetic sysfs/report trees and same-name path identity. These are private offscreen tests; they do not capture or alter the user's session.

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
| Rich print | Shared rich builder is implemented for screen and print, with header, per-object tabs and the verified regular-13/small-11 font base. Capture AppKit pagination/paper output before calling the final renderer 1:1 |
| Recursive report layout | `group_row` now preserves array-child versus final `_items` identity; independent measurements and +20/+40 paths are tested. Complete remaining reporter metadata and AppKit line-breaking comparison |
| FireWire / Thunderbolt trees | Canonical recursive ancestry, stable identities and FireWire's separate `Sub-units` property are implemented and synthetically tested. Complete Thunderbolt's separate properties and validate real hardware/attribute coverage before claiming every reporter is complete |
| Report context menu rendering | Actual CoreUI background PNG, recovered default-Aqua `DrawGradient(10051)` selection with horizontal-only hairlines, translucency, separator, app-local scope, consistent text/shortcut sizing and the recovered 11×11 submenu canvas are implemented and pixel-tested. The 22 px item height remains a strong inference; complete AppKit width parity, the arrow polygon shape, disabled grey, graphite/other appearance variants, blur and HiDPI still need reference evidence |
| Plain-text representation / `--text` | Recovered formats, literal indentation, flat name sorting, plain/rich empty-report filtering and header are implemented and tested. Verify locale-specific date punctuation and every reporter's value metadata; do not treat `--text` as GUI Save equivalence |
| Contents multi-selection | Implemented: every selected visible row is appended in visual order and selection resets to `{0,0}`; synthetic and offscreen interaction tests pass. Final scroll offset/animation remains unverified |
| Contents sorting | Fresh REA recovered localized case-insensitive numeric comparison, top-level-only `_items` sorting, ascending reset on each LTR display and detail-selection reset after a click. These are implemented and synthetically tested. QCollator is not byte-identical to CFString in every locale; raw NSArray/non-NSString comparator branches and RTL column order remain unverified |
| Text versus outline and empty views | Implemented with explicit `has_items`, the recovered condition, all-item append and formatted empty notes. Empty/single-absent/single-present-empty/multiple tests pass; complete per-reporter present-empty metadata remains unknown |
| GUI Save formats | Original maps `System Report` to XML UTF-8, `NSRTFPboardType` to RTF and `NSStringPboardType` to plain UTF-16. Port still writes UTF-8 TXT; native `.spx`, RTF, exact BOM/encoding and async progress remain separate work |
| Open / Open Recent / `.spx` | Feasible as a larger document-controller project. Start with the declared document types and `SPDocument` read/write procedures, then add file-backed validation and recent-document menu population |
| Help | Feasible as a separate component. Locate and inspect the real `SystemInformation.help` bundle before implementing its viewer; the app bundle's `Info.plist` alone does not supply the help content |
| Network Utility | Requires a separate application port or an explicitly supported external equivalent. The original selector only launches `com.apple.NetworkUtility` |
| Send to Apple | UI and serialization are portable; the real upload is an external privacy/network operation. Keep it disabled until the endpoint, data and user authorization are explicit |
| Aqua panels and speech | Font/Color panels can be approximated with shared Darwinism Aqua widgets. Spelling and real speech need actual backend implementations; grey placeholders and Qt's mock speech engine are not 1:1 |

## 9. Final pre-tester audit (2026-12-26)

**Verdict:** the audited build is suitable only for external testing as an explicitly incomplete port, not as a certified overall `1:1` replacement. The known feature and platform gaps in sections 2–8 still apply.

### Fresh REA evidence

The MCP connection retained an incomplete IDA cleanup from an earlier investigation, so this pass used a separate REA CLI 7.2.0 / Ghidra 12.2 process rather than repeating the failed cleanup or changing the user's registration. Conclusions below are static shipped-artifact evidence, not a macOS runtime capture.

- System Information executable SHA-256 `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b`.
- English `SPApp.nib` SHA-256 `e5db6a78ac634a11e2dbeac8291ef828f946487178b60be14993e7886d07de5c`.
- Complete eight-record bundle: `/tmp/si-final-audit/rea-final-evidence.json`; `rea evidence-import` validated and imported all eight records.

| Evidence | Established fact |
|---|---|
| `ev_23c96fd22f8fa39d8b01e222932535b4481fbca8d14cc5a7c0dd764beb66aff3` | `SPWindowController::validateMenuItem:` detail-level title/enablement, serial-number speech validation and file-backed Refresh validation |
| `ev_85703232866ddc4b38fbb140405049be94f7b584e0ad2eab419ea77ec965f1a5` | `SPApp::validateMenuItem:` checks the About window's key state |
| `ev_0dc0769cd31551ae30b4e3a98d5dd61bd85c2cb7551f816046daaf197ccfec40` | `sortTableColumn:` toggles direction, clears other indicators, sorts the top-level `_items` array, reloads and calls `outlineViewSelectionDidChange:` |
| `ev_9e30832463f3080a72e67de0c3e7905cb7b5a89a2b6d46cfd10c7cea06c65111` | Ascending comparator localizes strings and uses CF flags `0x71` (case-insensitive, nonliteral, localized, numeric); arrays use their first object; there is no column-zero tie-break |
| `ev_d719234f43668cf018857524d59a9d14559355050434d80f8141ad3e4ac83b65` | Descending swaps the ascending comparator's arguments |
| `ev_fac4e0cd13ee61dc41bd21454489f46b57a6b38f71f5c535ebd036438f78633d` | Every result display calls `sortTableColumn:` on the first LTR column (last in the original RTL layout) |
| `ev_7f7888cc24dc04f394461f152ea4ff513b961bc362b74bd20d0f8bff7cd23685` | Display preparation clears reused columns' old indicator images |
| `ev_61d1ee096561030d6e84926b1a1aae8b73dcc2a789e4123b426b301c5d069b8e` | The nib explicitly gives Speak Serial Number Command+4; the port's Ctrl+4 shortcut is accurate, not invented |

### Sorting and interaction fixes from this pass

- `MacTreeItem` now uses localized, case-insensitive, numeric `QCollator` comparison and no invented name-column tie-break. A collator is created for each sort operation rather than capturing the locale forever in a static object.
- A dedicated top-level sort prevents `QTreeWidget::sortItems()` from recursively alphabetizing USB/FireWire/Thunderbolt children. Child arrays retain reporter order, while expanded/hidden state, current column and the exact selected/unselected state of the current row are restored after detaching and reinserting rows.
- Every LTR `showPart` restores column zero ascending. Header clicks toggle only the visible list and then rebuild the selected detail objects with cursor `{0,0}`, matching the original callback sequence.
- The natural-order, navigation-reset and detail-selection regressions failed before their fixes and pass afterward. Synthetic child-order, expansion/hidden-state, current-row selection, equal-collation-peer, clear/refill and repeated Window-menu checks also pass. The expansion regression failed before its fix; the reset test no longer depends on real hardware.
- A suspected Qt clear/refill cache bug was **not reproduced**; its regression remains. Find Next Ctrl+G with the separate panel focused also passed on the unchanged implementation, so no shortcut rewrite was made.

QCollator remains an approximation of CFString collation in every locale. The port's already-localized string rows do not preserve every original raw NSArray/non-NSString comparator branch. RTL column ordering is separate unverified work.

### Final verification and release boundary

- `meson compile -C build` passed; full `meson test -C build --print-errorlogs` passed **13/13** after the final sorting changes; `git diff --check` passed.
- A fresh application process launched successfully in a private headless Wayfire with an empty application log. Window capture: `/tmp/si-final-audit/system-information-runtime.png`.
- A keyboard-driven compositor capture of the context menu was inconclusive: virtual input reached Wayfire but no popup or focus change appeared. This is not counted as either a pass or an application failure. Offscreen `QMenu` pixel/action tests and the earlier REA/IDA gradient evidence remain the valid menu checks.
- No system package was rebuilt or installed during the audit, and no commit was created.

External testers must receive the known-issues list: native `.spx`/XML/RTF Save and Open/Open Recent, Help, Network Utility, Send to Apple (also requiring separate privacy/network authorization), Spelling, complete reporter metadata/hardware coverage, AppKit print/pagination/locale parity, graphite/HiDPI/blur/RTL and remaining menu variants, plus the documented Hide Others/Show All compositor races. Passing tests do not close those gaps.

## 10. Tester archive verification (2026-12-26)

The tested delivery is `/home/inkatail/System-Information-testers.tar.gz` (SHA-256 `b99027c10c171643361cc10ce81ddfe55a12557be71c718691a079f74b3b4ed7`), with an unpacked staging folder at `/home/inkatail/System-Information-testers`. It contains the stripped x86-64 binary, desktop entry, original Mavericks application icon converted to 512×512 PNG, payload checksums, installer, README and known-issues list.

`install.sh` defaults to a user-local `~/.local` installation without root. `--prefix ABSOLUTE_PATH` isolates every file under that prefix; `--uninstall` removes only the installed binary, desktop entry and icon. It refuses to overwrite package-managed files under `/usr`, checks payload hashes, architecture and unresolved libraries, and writes an absolute desktop `Exec=` path so an older system binary is not launched accidentally.

Verification used the files extracted from the final archive, not only the staging folder: external and payload SHA-256 checks passed; clean-prefix installation passed; `desktop-file-validate` passed; the installed stripped binary passed `--text`; `gio launch` opened the GUI successfully in a private headless Wayfire with an empty launch log; and uninstall removed the three installed files. A prefix containing spaces, artificial default `HOME`, custom `XDG_DATA_HOME`, and their uninstall paths also passed. No test processes remain and no system package was installed or replaced.

Compatibility is deliberately bounded: this is Linux x86-64 with `Qt_6.12` symbols (built with Qt 6.12.1), not macOS, ARM, or a universal all-distro binary. The archive's README lists the Arch dependencies and the installer reports missing libraries on other systems.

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
