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

## Recordings

`2026-12-31 18-30-53.mp4` (kept by the user, outside git) shows the Displays pane of 10.9.5 in QEMU at **1x**: opening it, Best for display and Scaled, the Color tab, pressed buttons, and the window inactive. It has one plain screen of one size, so no Arrangement tab, no mode change and no sheet. Cut-out frames: `../re-workspace/displays-verify/vid/`.

`2026-12-31 23-54-26.mp4` (the same place, 10.9.5 in QEMU at **1x**, 1280x800) shows entering and leaving full screen, the menu bar over a full screen window, Launchpad with its search (no folder is opened), the Dashboard with its choice of widgets and a widget being removed, Mission Control from a desktop, the Dashboard and a full screen window, Notification Center, and an icon dragged out of the Dock. The virtual machine lost frames, most of all while Launchpad fades, so times are to be taken from the code. Cut-out frames: `../re-workspace/video-2027/scenes/`.

`2027-01-01 00-31-32.mp4` and `2027-01-01 00-32-37.mp4` (the same place, 1x, 1280x800) show logging in with the change to the desktop, and menus lit by shortcuts. Ten screenshots of the same day (kept by the user, 1x, 1280x800) show among others the lock screen, the login window, Log Out's question, an alert with its menu, an open folder in Launchpad, App Exposé, a Help menu being searched and Terminal.

`2027-01-01 13-40-11.mp4`, `14-27-26.mp4` and `14-43-39.mp4` (the same place, 1x). The first: Clean Up, Get Info with its lock, the sheet for choosing a user (wider than its window, so it bends and then spreads), Shut Down. The second: Launchpad with the folder Other, Terminal opening, its Shell menu, a search in Help with Help Topics. The third: the Finder tool bar's menu and Customize Toolbar with its Show menu, the View menu, View Options in Cover Flow, the menus of places, disks and tags in the side bar, All Tags in columns, a file's menu, Open With and Choose Application, and shutting down.

`2027-01-01 02-16-32.mp4`, `02-03-06.mp4` and `05-02-53.mp4` (the same place, 1x). The first: Get Info with its sections, the desktop's menu, New Folder, View Options, names of two lines. The second: System Information's report, TextEdit's and Terminal's Preferences, Force Quit with its question, About This Mac with Storage. The third: starting up, typing the password, the login window while it checks, the change to the desktop. In these films the VM's screen is scaled by 1.293; scale frames back to 1280x800 before comparing.

`2026-12-31 18-06-12.mp4` (the same place) shows About This Mac with all six tabs, pressed tabs included. There the VM's screen is at exactly 1x.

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
