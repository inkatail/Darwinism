# TextEdit: 10.9.5 against the port

Port: `src/apps/darwin-apps/textedit/`. Labels as in `AGENTS.md` §4.

## Status and gaps

Level 1 (see [PARITY.md](PARITY.md)). Only Preferences and the window of a new document were examined; the menus, panels and behavior were not gone through.

- View menu `[VERIFIED]`: Actual Size ⌘0, Zoom In ⇧⌘. and Zoom Out ⇧⌘, (nib) double and halve the size, but go to the actual one from between 0.4 and 0.6 or 1.8 and 2.2 (`-[ScalingScrollView zoomIn:]` @0x10000e834, `zoomOut:` 0x10000e8ac). AppKit grows the text smoothly (`animator`); the port changes at once. Its limits of 0.1 and 16 are its own.
- Greyed in Preferences, since the port cannot do them: spelling, grammar and automatic correction, data detectors, smart copy/paste, smart links, text replacement, the HTML saving options.
- Not checked: every other line of "What to check: the whole app" in [mavericks-porting.md](../mavericks-porting.md).

## Preferences [VERIFIED, `Preferences.nib` and recording `02-03-06`]

- Two tabs, New Document and Open and Save, and Restore All Defaults below. All frames are the nib's (`Prefs` in the port, over `FramedPane`).
- Window Size counts characters and lines of the plain text font. A new window is as wide as that many of the font's "x" and five points free at each side.
- Smart quotes and smart dashes are two switches.
- Encodings for opening and saving: Automatic, then the list. Saving with Automatic keeps the encoding the file was opened with, UTF-8 for a new one.
