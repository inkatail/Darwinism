# Reverse engineering: start here

What is known about OS X 10.9.5, and the tools to find out more. The rules (labels, what may enter git) are in `AGENTS.md` §4.

| Question | Where |
|---|---|
| How finished is a part, and what is next? | [PARITY.md](PARITY.md) |
| What is known about one program or part? | `RE_SPEC_<PART>.md` |
| Sizes, fonts, colors and timings that every program shares | [APPKIT_FACTS.md](APPKIT_FACTS.md) |
| Which package of the installer holds a file? | [INSTALLER_PACKAGES.md](INSTALLER_PACKAGES.md), or `dev/re-tool find` |
| Is there a screenshot of it? | [REFERENCES.md](REFERENCES.md) |
| What is still open? | `dev/re-tool unknowns [TEXT]`, read from the specs |
| Starting a new spec | copy [SPEC_TEMPLATE.md](SPEC_TEMPLATE.md) |
| Which program has this class or method? | `dev/re-tool objc NAME` |
| Where does this text on the screen come from? | `dev/re-tool text "WORDS"` |
| What does a port of a program have to cover? | `dev/re-tool inventory APP` |
| Which texts of its windows does our port lack? | `dev/re-tool missing APP` (also `.prefPane`) |
| Is there a picture of it in the system's files? | `dev/re-tool art WORD` |
| Method, checklists, and how Cocoa behaves | [mavericks-porting.md](../mavericks-porting.md) |
| Translations | [RE_SPEC_Localization.md](RE_SPEC_Localization.md) |

## Before analyzing a binary

```sh
dev/re-tool find NotificationCenter
```

lists the databases that exist, extracted binaries with their SHA-256, code that is already decompiled (grep it first), the files of 10.9.5 itself, screenshots, and the specs that mention it. **Use an existing database**; making one of AppKit or HIToolbox again costs many minutes and brings nothing.

The RE workspace (`../re-workspace`) has:

| Folder | What |
|---|---|
| `system/` | **All of 10.9.5 unpacked**, in its installed places: `system/Applications/TextEdit.app`. No need to extract anything from the installer. Do not change files in it; copy them out |
| `recovery/` | What only the installer's own system has: `System/Installation/CDIS/OS X Installer.app`, OS X Utilities, Language Chooser, Lock |
| `ida/` | For each analyzed program its x86_64 code, database `NAME.i64` and, unless it is too big, all of its code as `NAME.c.txt`. NAME is the bundle's: `TextEdit.app`, `Sound.prefPane`, `AppKit.framework` |
| `mavericks-screenshots/` | Reference pictures |
| `sessions/` | Results of `dev/test-session` |
| others | Earlier investigations; their databases and code are listed by `find` |

If a program has no database:

```sh
dev/re-tool analyze TextEdit.app
```

It takes from a minute for a small program to many minutes for a big framework, and one that exists is left alone.

**Much of a program may be in other bundles.** `analyze` names the plug-ins and frameworks inside it, and `analyze --parts "Disk Utility.app"` does them too, as `Disk Utility.app Erase.dumodule.i64`. Some parts are not inside at all: System Information's reports are in `System/Library/SystemProfiler/*.spreporter`.

Seven programs are stored encrypted (Finder, Dock, SystemUIServer, loginwindow, `backupd`, `mds`, `fontd`), so the login window's process is easier: `SecurityAgentPlugins/loginwindow.bundle` is not. The window server's code is in `CoreGraphics.framework`; `WindowServer` only starts it. `analyze` decrypts them locally with the IDA settings in `../re-workspace/ida-user/`; never copy that folder, its key or a decrypted program into git. Programs with only 32-bit code, such as DVD Player, are analyzed as i386. After adding a binary or database by hand, run `dev/re-tool index`.

### Example: checking TextEdit

```sh
dev/re-tool find TextEdit.app            # databases, specs, screenshots
dev/re-tool inventory TextEdit.app       # all windows, menus, settings, document types, parts
dev/re-tool menus TextEdit.app
dev/re-tool nib TextEdit.app/Edit
dev/re-tool nib 'Dock.prefPane/*'        # every nib of it
dev/re-tool missing Dock.prefPane        # its texts that our port has not
dev/re-tool decompile TextEdit.app validateMenuItem
grep -n 'NSUserDefaults' "../re-workspace/ida/TextEdit.app.c.txt"
```

Programs are named by their bundle's full name (`TextEdit.app`, `Sound.prefPane`, `AppKit.framework`); a wrong name gives suggestions. Lists stop after 20 rows, `--all` shows every one. `dev/re-tool COMMAND --help` explains one command. Nothing found ends with code 1 and a hint what to try.

If `find` shows no database that `ida/` should have, `analyze` may still be running (`pgrep -af idat`); wait for it, since a second run of the same program does the work twice.

Much of what a program does is AppKit's. When its own code only calls a method, go on in `ida/AppKit.framework.i64` with `decompile`.

## Reading

```sh
# Functions by part of their name, or by address (inside the function is enough)
dev/re-tool decompile AppKit.framework roundedCornerRadius 0x3e923
# Assembly with the values of loaded constants; who uses a function, selector or string
dev/re-tool asm AppKit.framework "NSScrollerImp drawKnob]"
dev/re-tool callers TextEdit.app isRichTextType
# A program's nibs; windows, views, frames, fonts, table columns of one
dev/re-tool nib Notes.app
dev/re-tool nib Notes.app/MainMenu
# A class with the addresses of its methods, or everything whose name has the text
dev/re-tool objc NSScrollerImp
# The nib or .strings file and key of a text; from the key, grep the code
dev/re-tool text "Erase Free Space"
# Pictures by words and size, also those inside ArtFile.bin and .car files; a sheet to look at
dev/re-tool art popup regular
dev/re-tool art --sheet ../re-workspace/art/popup.png popup regular
# A .plist or .strings file; many are binary, so grep finds nothing in them
dev/re-tool plist TextEdit.app
```

- `decompile` works on a copy, so it is safe while another agent has the database open. It takes seconds.
- Names may be missing in a database that IDA had not finished; use the address. `ak-rea/AppKit.i64` is one; prefer `ida/AppKit.framework.i64`.
- Decompiled constants can be wrong. Confirm numbers with `asm` before labeling them `[VERIFIED]`.
- `objc`, `text` and `art` read indexes of all of 10.9.5 (42,000 classes, 128,000 English texts), so they answer at once. `?(Name)` is a category on a class of another program.
- `nib` reads keyed archives. 45 English nibs, such as Archive Utility's, are in an older format whose values have no names: it prints each object's values in their order. In `Progress` `NSWindowTemplate`, `91 482 366 5` is the window's frame. Mask values: `0x100000` Command, `0x20000` Shift, `0x80000` Option, `0x40000` Control.

For what `re-tool` does not do, three scripts in `../re-workspace/mavericks/`:

| Script | For |
|---|---|
| `selref.py BINARY ADDRESS` | which selector a call uses |
| `read_data.py BINARY ADDRESS:f64` | the value at an address (`f32`, `u32`, `i32`, `hex16`, ...), tables too |
| `pxm.py Extras2.rsrc ID` | theme pictures of HIToolbox |

Older scripts there (`disas.py`, `objc_class.py`, `nibmenu.py`, the `artfile-*` folders) are replaced by `asm`, `objc`, `menus` and `art`.

## Parts of the interface that are not one program

Look at who draws it before reading code; one part usually has several owners.

| Part | Where |
|---|---|
| Menu bar and menus | `HIToolbox.framework` (drawing, tracking, delays), `AppKit.framework` (`NSMenu`), `SystemUIServer.app` (the right side; it also holds the clock, the battery and the volume: `Clock.menu`, `Battery.menu` and `Volume.menu` have no code), `Menu Extras/*.menu` (one per icon), pictures in `Extras2.rsrc` and `SArtFile.bin` |
| Notification Center | `NotificationCenter.app`: nibs for banners, alerts and the list, the code for sliding and timing; the settings are `Notifications.prefPane` |
| Dock, Mission Control, Launchpad, Dashboard's start | `Dock.app`; the pictures are in its `Resources` |

What no file tells: blur, saturation and shadows that the window server applies while the system runs. The code gives the values it asks for, a screenshot shows the result, and the rest stays `[INFERRED]` or `[UNKNOWN]`. Animations have no reference at all, so take duration and curve from the code.

## Running and comparing

`dev/test-session` runs the build on a private screen, `dev/compare-images` measures one capture against a reference, and `dev/compare-all` does both for every case in `dev/comparisons.toml`. See [dev/README.md](../../dev/README.md).
