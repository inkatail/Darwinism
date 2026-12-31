# Reference screenshots

113 captures of 10.9 in `../re-workspace/mavericks-screenshots/`, named `10-9-Mavericks-<What>.png`; the names say what they show (`ls | grep -i finder`). They are Apple's artwork: never copy one, or a comparison made with one, into git.

They supplement the binaries, not the reverse (`AGENTS.md` §4). Most come from 10.9.x machines whose exact build is not known.

## Reading them

- **Everything is 2x** (Retina): divide pixels by 2 for points. `[INFERRED]` from the window sizes; `Dictation` has odd dimensions and may be cropped or scaled.
- **Whole screens** are 2880x1800, a desktop of 1440x900 points. `dev/test-session` uses the same by default.
- **Windows alone** have a transparent margin with the shadow. The window starts at pixel **114, 70** in 81 of them. The exceptions are the two `Help` pictures (14, 6), `Reminders` (114, 74), and `Finder-Copy`, `Finder-Eject-Warning`, `Print` and `Dictation`, which are cut out of the screen and have no margin.
- To compare with a whole-screen capture, pass the window's place: `--ref 114,70,W,H`.

## What they do not show

Seen by looking through all of them. For these, use the binaries and resources, and say in the spec that no picture confirmed it:

- **Graphite** appearance, or a highlight color other than Blue.
- **1x** screens.
- **Pressed** buttons and most **hover** states.
- Animations: sheets, minimize, menus closing.
- The login window and lock screen (`Fast-User-Switching` is the nearest), open or save **sheets**, the Font and Color panels, context menus.
- Finder's plain list view and View Options; Calculator's other modes; preference panes' second tabs and dialogs; more than one tab of Disk Utility.

Inactive windows do appear, but only behind others, as in `Command-Tab`, `Mail`, `iBooks` and `Finder-Quick-Look`.

## Recording

`2026-12-31 18-30-53.mp4` (kept by the user, outside git) shows the Displays pane of 10.9.5 in QEMU at **1x**: opening it, Best for display and Scaled, the Color tab, pressed buttons, and the window inactive. It has one plain screen of one size, so no Arrangement tab, no mode change and no sheet. Cut-out frames: `../re-workspace/displays-verify/vid/`.

## Useful for more than their subject

| Picture | Also shows |
|---|---|
| `Apple-Menu`, `Finder-Menu`, `Finder-Go-Menu` | menu metrics, an open title, a selected item, submenu arrows |
| `Menu-Bar-Battery`, `Time-Machine-Menu-Bar` | menus of menu extras |
| `Print` | a pop-up button's open menu with a scroll arrow, disclosure in a sheet |
| `Finder-Go-To`, `Finder-Conect-To-Server` | focus ring, default button |
| `Finder-Copy` | progress bar |
| `Finder-Empty-Trash`, `Finder-Copy-Replace` | alert layout |
| `Text-Edit-Open-Local` | open panel with columns and source list |
| `System-Preferences-Sounds`, `-Spotlight` | tables with stripes, check boxes, sliders |
| `Contacts` | a pop-up menu inside a window |

If you find another good source, add it to the folder and describe it here.
