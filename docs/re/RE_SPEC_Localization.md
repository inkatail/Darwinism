# Localization (Polish as the first language): research

## Status and gaps

Researched 2026-12-30, nothing implemented. Counts are of the working tree that day.
Scripts and extracted files: `/mnt/ziom2/re-workspace/l10n-rea/` (outside git): `pairs.py` builds the English-Polish pairs, `match.py` measures coverage.

## What 10.9.5 ships

- [VERIFIED] Polish is a full system language: `pl.lproj` is in Finder, Dock, System Preferences and its panes, Mail, Calendar, iTunes, Messages, Notification Center, loginwindow and the bundled widgets. AppKit and HIToolbox keep theirs in the base system image, not in Essentials.
- [VERIFIED] Two storage forms: `Localizable.strings`-style files (binary plist, same keys as `English.lproj`) and a complete translated copy of each nib. Most English nibs are in `English.lproj`; `Base.lproj` with `.strings` is rare.
- [VERIFIED] Same-named nibs mostly have the same object graph, so walking the two archives together from `$top` pairs their strings. It gives a few wrong pairs, so conflicts need a vote or an override.
- [VERIFIED] HIToolbox `StandardMenus.nib` (the Apple menu) is an old Carbon `objects.xib`. Its Polish copy lists objects in another order: pair by object id, not by position.
- [VERIFIED] In 441 comparable Polish nibs of Finder, the apps and the preference panes, 119 have different control sizes, and 48 of 377 windows are wider. Apple laid Polish out again; text swapped into English frames will clip in places.
- [VERIFIED] No `.stringsdict` for Polish. Finder picks a one-item or many-items key (`_V2`, `_V3`), and its noun has the same form for 2 and 5. Other nouns need Qt's three Polish plural forms.
- [VERIFIED] Folder names shown in Finder come from `SystemFolderLocalizations/pl.lproj`; the folders on disk keep their names.
- [VERIFIED] Lucida Grande, including the `.Lucida Grande UI` faces, has every Polish letter and quotation mark.

Artifacts (SHA-256): Finder `pl.lproj/Localizable.strings` `99c31ff6c6073dd698697042af5822a3ffe5eda47a2e6fa191c91134c1661c5c`, Finder `pl.lproj/MenuBar.nib` `b0b85de68771fbcd794ac580cacee66fc99412d11c619243ad78e96e376569bb`, `SystemFolderLocalizations.strings` `931e141254945f74ba8def855b359ad4f45c6518fc0da1bf51fce36dd51fffd6`.

## Where Darwinism stands

| Part | Current code | Needed |
|---|---|---|
| Finder, Messages, `darwin-apps` | about 3,150 lines with `tr()`, but no `QTranslator` anywhere | load a catalog; few text changes |
| Settings, System Information, About, App Store | about 985 `word("key", "English")` calls, read from `[*.words]` in the config | translate in the lookup; wrap remaining literals |
| Shell | menu text from TOML labels, about 140 literals in QML, one `qsTr()` | translate labels when read; wrap the literals |
| Dates | `QLocale` in most places, but `en_US` and month-first patterns are fixed in some (about 30 patterns) | take the pattern from the language |
| Text used as logic | few: `mail/src/Notes.cpp:1507`, `finder/src/FilePanel.cpp:1080`, `stickies/src/Stickies.cpp:594`, `messages/src/main.cpp:65` (safe while both sides use `tr()`), `PanelItems.qml:146` | compare ids |
| `.desktop` files | 26, none with `Name[pl]` | add names |
| Language & Region | `locale-pane.cpp` sets the system `LANG` | restart notice; perhaps a language for Darwinism alone |

## Coverage by Apple's own Polish text

Matched by normalized English text over the unique strings found (3,551; the search for literals is approximate):

- 1,911 (54%) have a Polish counterpart. This is an upper estimate: it includes some wrong pairs, and 649 strings have more than one candidate, for which the same app's bundle should win.
- Of texts up to three words 69% match (1,684 of 2,449); of longer ones 21% (227 of 1,102).
- About 1,600 strings (some 9,900 words) are Darwinism's own and need new translations.

## Constraints on the design

- Apple's Polish text is data decoded from Apple's files, so it must never be in git. `theme-installer` has to build that catalog on the user's machine.
- Only our own translations can be committed. Without the import, untranslated text stays English.
- [INFERRED] A `QTranslator` subclass that looks strings up by source text, with an optional per-app override, serves `tr()`, `qsTr()` and the `word()` lookups from one catalog.
