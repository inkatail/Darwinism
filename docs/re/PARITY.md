# Parity map: Darwinism against OS X 10.9.5

Where each part stands and what to do next. Read this first when asked for "what is left" or "make it 1:1"; details and evidence are in the linked specs. If this page and a spec disagree, the spec wins: correct this page.

Gaps here are the short form; each spec begins with its own "Status and gaps". `dev/compare-all` measures the parts that have a reference picture.

## Levels

| Level | Meaning |
|---|---|
| 0 Not audited | No spec. How close it is to 10.9.5 is unknown, however good it looks |
| 1 Audited | Original behavior recovered in a spec; gaps listed |
| 2 Implemented | Gaps closed in code, with tests, except those listed |
| 3 Compared | Also run in an isolated session and compared side by side with a 10.9 reference, in every state that applies: active/inactive, pressed, disabled, Aqua/Graphite, 1x/2x |
| 4 Done | Level 3, and every remaining difference is under "Accepted differences" |

Raise a level only with evidence recorded in the spec (test names, comparison date, what was compared). Lower it when a gap is found. Say "1:1" only for level 4.

## Parts with a spec

| Part | Level | Known gaps (see the spec for all) | Spec |
|---|---|---|---|
| Window frames, AppKit controls | 2 | Overlay scroll bars follow AppKit in the darwin-apps and Finder (tests, captures) and in Messages (built, not seen scrolling); the settings program still has its toolkit's; sheets come out and bend as in the code and a recording (2027-01-01; the settings program's do not yet); check pop-up button sizes against [shared facts](APPKIT_FACTS.md); Title bars, their buttons, the full screen button and the titles agree with 10.9 screenshots (2026-12-31), the joined bar's slope is close; Remaining unknowns in §13; Aqua widget colors live in code by design | [Chrome](RE_SPEC_Mavericks_Chrome.md) |
| Dock, menu bar | 2 | Graphite not audited; Help's search does not search Help Topics; in the Apple menu the Dock's position can't be chosen and Location is missing; some extras; a full screen bar can hide while a button is down | [Spec](RE_SPEC_Dock_MenuBar.md) |
| Menu bar glass, Apple logo | 2 | Its values are all proven from the code; whether a space can change them is unknown | [Glass](RE_SPEC_MenuBar_Glass.md) |
| Finder | 1 | Its §7 lists the order of work: menus first, then tool bar and tabs, views, panels and dialogs. All My Files, Get Info, the desktop's menus and View Options compared with captures and recordings (2027-01-01), also how windows grow out of icons, Save Search and Customize Toolbar. No reference for an ungrouped List view or Graphite | [Finder](RE_SPEC_Finder.md) |
| Finder side bar | 2 | Hover and pressed Eject; whether Trash has artwork of its own | [Sidebar](RE_SPEC_FinderSidebar.md) |
| Finder Preferences | 2 | No capture of Sidebar and Advanced to compare with | [Preferences](RE_SPEC_FinderPreferences.md) |
| System Preferences window | 2 | Opening a result at its place inside a pane; exact style mask and grid constants | [System Preferences](RE_SPEC_SystemPreferences.md) |
| General pane | 1 | Where a click in the scroll bar jumps, asking to keep changes, closing windows, recent items, font smoothing and Help change nothing | [Spec](RE_SPEC_GeneralPane.md) |
| Displays pane | 2 | Calibrate… has no program behind it, AirPlay only says Off. Not built: a window for each display, the composed Retina picture, low resolution modes and other groups for special hardware, red frames and Option-drag in Arrangement. Compared with a recording of 10.9.5 at 1x and a picture at 2x, both in Aqua; Graphite and dark looked at | [Spec](RE_SPEC_DisplaysPane.md) |
| About This Mac | 2 | All tabs compared with a recording (2027-01-01). Which picture Overview shows (the recording has the Mac's own model); optical drives in Storage; the classic panel's progress, tooltips and serial number; Zoom's animation; not compared in inactive and Graphite | [Spec](RE_SPEC_SystemInformation_About.md) |
| System Information (report) | 2 | Opening and saving `.spx`, RTF, Help, Spelling, Network Utility; paging on paper not compared | [Spec](RE_SPEC_SystemReport.md) |
| Calculator | 2 | Scientific mode compared with the reference on 2026-12-30 (window-aligned diff: only glyph antialiasing remains); no reference for the other modes, Graphite, 1x or pressed/disabled keys. Speech, currency update and the tape's position are not ported; origin of `conversions.json` undecided | [Calculator](RE_SPEC_Calculator.md) |
| Launchpad | 2 | The fade and a folder's opening follow the code but were not compared in motion | [Launchpad](RE_SPEC_Launchpad.md) |
| Dashboard | 2 | Mostly services that no longer exist | [Dashboard](RE_SPEC_Dashboard.md) |
| Notification Center | 2 | No reply field; mirroring never turns Do Not Disturb on; lock screen banners can't be pressed | [Notification Center](RE_SPEC_NotificationCenter.md) |
| Notifications settings | 2 | Help does nothing, mirroring has no effect, FaceTime is greyed; compared in Aqua at 2x only | [Notifications pane](RE_SPEC_NotificationsPane.md) |
| Spotlight | 2 | No Look Up; the preview is not Quick Look | [Spotlight](RE_SPEC_Spotlight.md) |
| Authentication window | 2 | Compared with a recording. Who asks is known only for `pkexec`; Graphite not compared | [Authentication](RE_SPEC_Authentication.md) |
| Login window | 2 | Typing and checking the password, and how the menu bar and the Dock come in, compared with a recording (2027-01-01). Name and password panel for "Other…" and Option-Return: check the port against the spec; no fade from the grey startup screen, which Linux does not have | [Login window](RE_SPEC_LoginWindow.md) |
| Force Quit | 2 | Compared with a recording (2027-01-01). Its sheet bends as it comes out; the shadow in motion is not compared | [Dock and menu bar](RE_SPEC_Dock_MenuBar.md) |
| TextEdit | 1 | Only Preferences and a new document's window compared. | [TextEdit](RE_SPEC_TextEdit.md) |
| Terminal | 1 | Menus, shortcuts, the ten profiles with their defaults and Preferences are done. Open: tabs in the title bar, compact Inspector, key mappings, window groups, `.terminal` files, the emulator's details | [Spec](RE_SPEC_Terminal.md) |

## Parts without a spec of their own (level 0)

Some have findings in other specs; `dev/re-tool find NAME` lists them, `dev/re-tool inventory NAME` what a port has to cover.

- **Desktop:** Command-Tab, minimize and open/close animations, lock screen, Stacks, volume and brightness displays, sounds, cursors.
- **Settings panes:** every pane except General, Displays and Notifications.
- **Programs:** Preview, QuickTime Player, iTunes, Calendar, Mail, Notes, Stickies, Activity Monitor, Font Book, Messages, App Store.
- **Seen in `dev/compare-all` on 2026-12-31**, with nothing audited: Activity Monitor, Calendar, Notes and iTunes have the design of an earlier system (tabs below the list, tan title bar, lined yellow paper, side bar), not that of 10.9; most settings panes have their own layout and order instead of the original's.
- **Shared panels:** Open/Save, Print, Font, Color, Quick Look as used by all programs.

## In 10.9 but with no program of its own in `src/apps/`

From the reference captures: Contacts, Reminders, Maps, Safari, Photo Booth, Time Machine, Dictionary, Automator, AppleScript Editor, Disk Utility, Console, Keychain Access, Network Utility, AirPort Utility, Boot Camp Assistant, Chess, FaceTime, Game Center, iBooks, Help Viewer. Ask the user before starting one; several make little sense on Linux.

**Disk Utility**, looked at 2026-12-30 but not started: `[VERIFIED]` (`.strings`) the tabs are plug-ins in `Contents/PlugIns/`: `DFA` First Aid, `Erase`, `Partition`, `RAID2` RAID, `ASR` Restore, and `Info` for Information; shared code is in `DUSupport.framework`. `[VERIFIED]` (linked libraries) it works through `DiskManagement`, `DiskArbitration` and `DiskImages`. `[INFERRED]` On Linux that is udisks2 with polkit; repairing permissions and HFS+ have no direct equivalent, so ask what those should do. Test erasing and partitioning only on a fake udisks2 or on disks made of files in a virtual machine. There is one reference picture.

## Choosing what to do next

When the user has not named a part:

1. Known gaps where something visible is wrong or does nothing, in parts used all the time (window frames, menu bar, Dock, Finder, shared controls). A fix in a shared part improves every program.
2. Comparisons that lift a level 2 part to 3, Graphite and 2x included.
3. Level 0 parts, most used first: audit and write the spec before changing code.
4. New programs, only when asked.

Finish one part before opening the next, and propose the choice to the user when it is a large one.

## Accepted differences

Only what Linux or the outside world makes impossible, or what the user decided. An unfinished feature does not belong here.

- Apple services that are closed or private (iCloud, FaceTime, Game Center, Back to My Mac, serial number and warranty lookups).
- Wayland has no hidden programs: Hide minimizes windows, and the Dock remembers it.
- SDDM's list of sessions on the login window.
- Command is Ctrl in all of Darwinism's programs (the physical key); the menus
  still show the Mac glyphs — ⌘M, not ⌃M — because the exporters name shortcuts
  by role, in AppKit's modifier order ([Menu shortcuts](../mavericks-porting.md#menu-shortcuts)).
- The menu's submenu arrow is a drawn triangle (user's decision).
- Terminal's menu shortcuts (user's decision 2026-12-30, docs/re/RE_SPEC_Terminal.md §3): Command is physically Ctrl, which the shell needs for ^C/^D/^Z/^R/^W/^S/^Q/^H/^M, so conflicting ⌘X shortcuts stay on Ctrl+Shift+X and their ⇧⌘X partners on Ctrl+Shift+Alt+X (menus show the shifted glyphs); safe combinations map directly (⌥⌘X → Ctrl+Alt+X, ⌃⌘X → Ctrl+Meta+X, ⌘+navigation keys → Ctrl+same).
- Terminal's Option key is Meta from the start, as Linux programs expect; 10.9's is not.
- Terminal's Secure Keyboard Entry has no Wayland equivalent (not ported).
- Terminal's "Default login shell" cannot run /usr/bin/login as on macOS (Linux login(1) needs root for a user session); the port starts $SHELL and synthesizes the "Last login:" line itself.
