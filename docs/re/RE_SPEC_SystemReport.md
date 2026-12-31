# RE_SPEC_SystemReport — System Information's report window, OS X 10.9.5

The window that "System Report…" and a normal launch of System Information open. The About This Mac windows are in [RE_SPEC_SystemInformation_About.md](RE_SPEC_SystemInformation_About.md), text views' context menu in [mavericks-porting.md](../mavericks-porting.md). Labels as in `AGENTS.md` §4.

**Port:** `src/apps/system-information/` (`window.cpp`, `report.cpp`, `report_text.cpp`, `menu_style.cpp`). **Tests:** `system-information`, `system-information-window`.

## Status and gaps

Level 2 (see [PARITY.md](PARITY.md)). Built and tested: the three representations of the report, the choice between text and outline, multiple selection, sorting, recursive trees of FireWire and Thunderbolt, menus, Find, the context menu, the splitters.

| Gap | What the original does | What 1:1 needs |
|---|---|---|
| File › Open…, Open Recent, Clear Menu are grey | `openDocument:`; `.spx` is an editable System Report, `.spreporter` is viewed | A document controller, a reader of `.spx`, windows with a file behind them, recent documents. Clear Menu grey while the list is empty is right; the state of the empty submenu is `[UNKNOWN]` |
| Save writes only UTF-8 text | XML property list, RTF or UTF-16 text, saved in the background with progress | See "Saving". The byte order mark of the original's text is `[UNKNOWN]` |
| Send to Apple… is grey | `showUploadSheet:`, a sheet of 461×195 | The sheet can be built. **Do not enable the upload**: a report holds serial numbers, so it needs the user's explicit decision |
| Network Utility is grey | `openNetworkUtility:` opens `com.apple.NetworkUtility` | A program of that kind; there is none here |
| System Information Help is grey | `showHelp:`, book `com.apple.SystemInformation.help` | The help book and a viewer |
| Show Spelling and Grammar is grey | On, since the text can be selected | A spelling panel |
| The check mark at About This Mac | `SPApp validateMenuItem:` marks it while that window is key | The About windows are another process here |
| The report is made at once and shown immediately | A chosen part appears after 0.1 s and is gathered in the background | Progress and delay |
| Original row metadata | `_isByteSize`, `_suppressLocalization`, links, warning colors | Reporters here store finished texts |
| Thunderbolt volumes, switches and receptacles | Properties of their own | Not ported completely |
| Not compared with the original | Paging and paper, line spacing, dates in every language, column order from right to left, dark and pressed splitters | Reference pictures, or a decision |

## Artifacts

| Artifact | SHA-256 |
|---|---|
| `System Information.app/Contents/MacOS/System Information` | `822caed296833886fee9c6a9ab6973a996dda5c0e4300d89019722e9186b561b` |
| `SPSupport.framework/Versions/A/SPSupport` | `b637bae3b3dba03c7e39679d4ea7e29634d2a173fcd4a18f04a9466c6fe6d1ea` |
| AppKit | `4d2ea9611cd3a0d54924901e0a4333cd839647781bed2d924ce34c4d026a4f37` |
| `SPFireWireReporter` | `c3a2d7bf2fea5d87c12bbe69c7201dad88c5f2f9e771dafb1c54f4cdd4faacfc` |
| `SPThunderboltReporter` | `2f42c6d3bc52bb18b9d89c45de69045b8035fe7a18c042d416b7667992da492a` |

Nibs: `SPApp.nib` (menus), `SPWindow.nib` (the window). The reports themselves are plug-ins, `/System/Library/SystemProfiler/*.spreporter`; some are only in Essentials.pkg. All are unpacked in `../re-workspace/system/`.

## Menus [VERIFIED — `SPApp.nib`, disassembly]

- The Window menu is AppKit's `_NSWindowsMenu`: its document entry is made anew when it opens, not fixed in the nib.
- `SPWindowController validateMenuItem:` switches Show More/Less Information, wants a real serial number and no speech going on for Speak Serial Number (Command-4), and turns Refresh off for a document from a file.
- Speaking the serial number puts separators between the characters.
- `showSystemReport:` 0x10000e521 looks through `NSDocumentController.documents` in order and shows the first one that is not from a file; only without one it calls `newDocument:`. It never refreshes. The port has one live report, so showing and raising its window is the same.
- Right to be grey: Services without a provider; Cut, Copy, Paste, Delete and Use Selection for Find without a selection or in a text that can't be edited; Hide Others without the compositor's window list.

## The text view [VERIFIED — `SPWindow.nib`, AppKit]

- `NSTextView` that can be selected but not edited, with rich text and the font panel; frame 587×192, I-beam cursor.
- Selection in the system colors `selectedTextBackgroundColor` and `selectedTextColor`; links blue (0 0 1), underlined once.
- `textContainerInset` {0, 0} and `lineFragmentPadding` 5.0 on both sides: the nib archives neither, so the defaults of `_commonInitIvarBlock` 0x1512fc and `-[NSTextContainer _commonInit]` 0xea218 count. A text shorter than the view starts at the top. The port has a document margin of 0 and viewport margins of 5.
- Long lines wrap at the view's width. No paragraph style is archived, so line spacing is the font's.
- A click places the cursor, a second selects the word, a third the paragraph; Qt 6.12 does the same (tried with real pointer input).
- Copying gives text, RTF, RTFD, HTML, PDF and more in the original; here text, HTML, Markdown and ODF.

What a port of a read-only text view has to keep:

- Selecting with mouse and keyboard works. `QTextEdit::setReadOnly(true)` alone does not set `Qt::TextSelectableByKeyboard`; set both flags and test them.
- A right click makes the report first responder, keeps a selection it hits and clears one it misses.
- Edit commands follow the first responder: in the Find field they act on the field. Use Selection for Find is off there.
- Find is a floating panel, not a modal one. `performFindPanelAction:` first makes the report first responder. What happens at the end of the text is `[UNKNOWN]`.
- In a menu that was opened with the keyboard the selection stays.

## Choosing text or outline [VERIFIED]

`SPWindowController _displayResultsForDataType:` 0x10000f9b9 shows text, without the outline, when

- there are no columns, or
- there is at most one item and it is no dictionary or has no `_items` of its own.

Otherwise the outline is shown. In text **every** item is appended, not only the first. After that the selection is {0, 0}. Without items the text is one of

```text
no_info_found    = "No information found."
reporter_error   = "There was an error while gathering this information."
reporter_timeout = "The plug-in did not respond quickly enough while gathering this information."
```

in the regular small system font, without a line feed at the end (`error_format` is `%@`).

- The outline (`outlineViewSelectionDidChange:` 0x100010f39) appends the text of **every** selected row in order and selects {0, 0}. It allows several rows, the side bar only one.
- The side bar waits 0.1 s and, if the choice is still the same, prepares the part and gathers it in the background.
- `[UNKNOWN]` where the text is scrolled to afterwards. The port only resets the selection.

**One graphics card shows only text, even with monitors.** `SPDisplaysReporter displaysReport` 0x13e0 starts at the root of the IORegistry; its `_items` are the cards. A card's monitors are in `spdisplays_ndrvs`, not in `_items` (`dictionaryRepresentation` 0x4b29), so a single card has no `_items` and takes the text path. A number of monitors must never set `has_items`.

## Sorting [VERIFIED]

- Every display sorts by the first column, ascending (from right to left: the last). A click turns the direction, clears the other indicators, sorts, reloads and calls `outlineViewSelectionDidChange:`.
- Only the top `_items` are sorted; children keep the reporter's order.
- Comparison: localized strings with `CFString` flags `0x71` (case-insensitive, nonliteral, localized, numeric); an array counts by its first object; there is no second column to break a tie.
- The port uses `QCollator`, which is not the same in every language.

## The three representations [VERIFIED — SPSupport]

The screen uses `attributedStringForItem:dataType:` without a header, print uses `richTextRepresentationForDataTypes:`, and `plainTextRepresentationForDataTypes:` is one of the formats to save. The port's `--text` prints the plain one.

### Screen and print

`_attributedStringForItem:dataType:indentation:isUnit:` 0x3f006923:

```text
title_format = "%@:\n"
key_format   = "  %@:"
value_format = "\t%@\n"
```

- Each object, also a nested one, has one tab of its own at **widest key + indentation + 8**; the keys of array children count too. First-line indent is the indentation, head indent the tab.
- Children in an array property: **+20 pt**, `isUnit` true. The final `_items`: **+40 pt**, `isUnit` false.
- Rows in small system font, 11 pt; titles of named items bold 11; titles of the report's roots and the header bold 13. (`systemFontSizeForControlSize:` 0x63beb gives 13.0 and 11.0.)
- Pass the 13 pt font to the port's `report_text.cpp`; it makes the small one itself. Passing the widget's 11 pt font gave rows of 9 pt.

### Plain text

`_stringForItem:dataType:indentation:isUnit:` 0x3f007cdf uses spaces, never tabs:

| Case | Format |
|---|---|
| Title of a root | `%@%@%@\n\n` |
| Title of a named item | `%@%@%@\n`, and one more line feed when `isUnit` is 0 |
| Heading without a value | `%@  %@%@\n` |
| Key and value | `%@  %@%@ %@\n` |
| Extra empty line | `\n` |

Arguments: indentation, title or key, colon, value. The space before the value is there for an empty value too. Both kinds of children add **4 spaces**. Keys that begin with `_` and properties marked `_deprecated` are left out. NUL becomes a space.

### Order and header

- `dataTypes` is one flat list sorted by localized name, without the side bar's Hardware, Network and Software. Rich and plain text leave out a report without `_items`; the "No information found." note belongs to the window only.
- `reportHeader` 0x3f0085ad: `%@\n%@\n\n\n` with `local_host_name` of `SPSoftwareDataType` and the report's `_timeStamp` in short date and time. In rich text bold 13, aligned right. Showing or printing does not renew the time.

### Saving

`SPDocument dataOfType:error:` 0x3f009958, called in the background with progress:

| Type | Content |
|---|---|
| `System Report` (`.spx`) | `xmlPropertyListRepresentation`, UTF-8; **with** empty reports |
| `NSRTFPboardType` | the rich text as RTF |
| `NSStringPboardType` | the plain text in UTF-16 |

## Trees: `_items` is not the only one [VERIFIED]

A dictionary's `_items` and a property that holds an array of dictionaries differ in indentation and `isUnit`, and only `_items` appear in the outline.

- **FireWire**: buses are the top objects. A child with the key `_isUnitDirectory` goes into the property `units` ("Sub-units", order 80), else into `_items` (`SPFireWireUnit dictionaryRepresentation` 0x3f32). On Linux `fwN` is a node and `fwN.M` a unit ([kernel ABI](https://github.com/torvalds/linux/blob/master/Documentation/ABI/stable/sysfs-bus-firewire)); the tree comes from the sysfs path, never from the name.
- **Thunderbolt**: buses are the top objects, devices nest by `_items`. A bus without UID is "Thunderbolt Bus"; the port uses that name rather than a number it cannot know.
- **Same names**: rows are identified by reporter and sysfs path, so two docks of one name are not mixed up.
- Neither was tried with real devices.

## Wording [VERIFIED — all 29 reporters' `Localizable.strings`]

The 332 words of the port were compared with 1484 keys. The same key can differ between reporters (`path` is "Location" in Frameworks and "Path" in Printer Software), so look at the reporter in question.

- A RAID set's total is "Capacity" (`groupTotalCapacity`).
- USB buses: "USB Bus" (OHCI, UHCI), "USB Hi-Speed Bus" (EHCI), "SuperSpeed USB Bus" (XHCI). The port chooses by speed `[INFERRED]`; "USB SuperSpeed+ Bus" from 10 Gb/sec is its own.

**Cache rows** (SPPlatformReporter `cpuDictionary`). X = logical processors that share the cache, V = its size, B = logical processors per package, C = packages, D = cores per package:

| Condition | Row |
|---|---|
| L2: X = B·C | "L2 Cache" |
| L2: X = B | "L2 Cache (per Processor)" |
| L2: X = 1 or B/X = D | "L2 Cache (per Core)" |
| L2, else | C ≥ 2: per Processor with V·B/X; else "L2 Cache" with V·B·C/X |
| L3: X = B·C | "L3 Cache" |
| L3: X = B | "L3 Cache (per Processor)" |
| L3, else | as for L2; there is no "per Core" |

The port reads sysfs and `/proc/cpuinfo` for these (`add_cache_row()`).

## Path bar and splitters

- The path bar is 20 pt high. `NSPathCell` shrinks the middle parts, the largest first; the last keeps its width. It neither hides parts nor shows arrows.
- The splitters are two kinds, styles 2 and 3 of `NSSplitView`: see [mavericks-porting.md](../mavericks-porting.md), "Shared controls".
- Row stripes are numbered after `expandAll()`; numbered while branches are closed, children get the wrong stripe.
- Rebuilding the path bar from its own button's click must use `deleteLater()`.
