# Parity map: Darwinism against OS X 10.9.5

Where each part stands and what to do next. Read this first when asked for "what is left" or "make it 1:1"; details and evidence are in the linked specs. If this page and a spec disagree, the spec wins: correct this page.

First written 2026-12-29 by summarizing the specs. No part was re-tested for it.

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
| Window frames, AppKit controls | 2 | Remaining unknowns in §13; Aqua widget colors live in code by design | [Chrome](RE_SPEC_Mavericks_Chrome.md) |
| Dock, menu bar | 2 | Graphite not audited; some menu extras and alternates missing; submenu arrow is an approximation the user chose to keep. Check the verification report's findings against current code first, as some may be fixed | [Spec](RE_SPEC_Dock_MenuBar.md), [verification](RE_SPEC_Dock_MenuBar_Verification.md) |
| Menu bar glass, Apple logo | 2 | Values set by the window server are unknown | [Glass](RE_SPEC_MenuBar_Glass.md) |
| Finder | 1 | Its §7 lists the order of work: menus first, then tool bar and tabs, views, panels and dialogs. No reference for pure List view, context menus, View Options or Graphite | [Finder](RE_SPEC_Finder.md) |
| Finder side bar | 2 | Trash row artwork, Eject at Small/Large, choice of computer icons | [Sidebar](RE_SPEC_FinderSidebar.md) |
| Finder Preferences | 2 | No capture of Sidebar and Advanced; timings, defaults and pane animation unknown | [Preferences](RE_SPEC_FinderPreferences.md) |
| System Preferences window | 2 | Opening a result at its place inside a pane; exact style mask and grid constants | [System Preferences](RE_SPEC_SystemPreferences.md) |
| General pane | 1 | Several controls change nothing yet | [Spec](RE_SPEC_GeneralPane.md), [status](STATUS_GeneralPane.md) |
| About This Mac, System Information | 2 | Open/Save formats, Help, some panels, zoom animation, rendering equivalence | [Spec](RE_SPEC_SystemInformation_About.md), [About](../about-this-mac-mavericks.md), [porting §8](../mavericks-porting.md) |
| Calculator | 2 | Scientific mode compared with the reference on 2026-12-30 (window-aligned diff: only glyph antialiasing remains); no reference for the other modes, Graphite, 1x or pressed/disabled keys. Speech, currency update and the tape's position are not ported; origin of `conversions.json` undecided | [Calculator](RE_SPEC_Calculator.md) |
| Dashboard | 2 | Mostly services that no longer exist | [Dashboard](RE_SPEC_Dashboard.md) |
| Notification Center | 2 | No choice of alerts per program, no reply field, no manual order | [Notification Center](RE_SPEC_NotificationCenter.md) |
| Spotlight | 2 | No Look Up; the preview is not Quick Look | [Spotlight](RE_SPEC_Spotlight.md) |
| Login window | 2 | Which password panel style is used | [Login window](RE_SPEC_LoginWindow.md) |

## Parts without a spec of their own (level 0)

Some have findings scattered in other specs or in `mavericks-porting.md`; search before starting.

- **Desktop:** Mission Control, Launchpad, Command-Tab, Spaces and full screen, minimize and open/close animations, Force Quit, lock screen, Stacks, volume and brightness displays, sounds, cursors.
- **Settings panes:** every pane except General.
- **Programs:** TextEdit, Preview, QuickTime Player, iTunes, Calendar, Mail, Notes, Stickies, Terminal, Activity Monitor, Font Book, Messages, App Store.
- **Shared panels:** Open/Save, Print, Font, Color, Quick Look as used by all programs.

## In 10.9 but with no program of its own in `src/apps/`

From the reference captures: Contacts, Reminders, Maps, Safari, Photo Booth, Time Machine, Dictionary, Automator, AppleScript Editor, Disk Utility, Console, Keychain Access, Network Utility, AirPort Utility, Boot Camp Assistant, Chess, FaceTime, Game Center, iBooks, Help Viewer. Ask the user before starting one; several make little sense on Linux.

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
- Command is Ctrl in all of Darwinism's programs.
- The menu's submenu arrow is a drawn triangle (user's decision).
