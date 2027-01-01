# Configuration

Most things can be changed in the Settings window. This page is for everything else, and for when you want to know where your settings actually live.

## Desktops

A *desktop* is a config file. It names a theme and says how the desktop behaves.

Darwinism comes with one, `plain`: light and flat, with the keys you'd expect on Linux. It lives in `data/config/` and is installed into `/usr/share/darwinism/config/`. The Theme Installer adds the desktops for each look it builds to `~/.local/share/darwinism/config/`. For Sea Lion, those are `sea-lion` and `sea-lion-dark` (see [using the desktop](usage.md#the-sea-lion-look)).

If you haven't picked one, the desktop the Theme Installer added last starts. Before it has added any, that's `plain`.

To pick one, use the Theme pane in Settings. The change happens right away and is saved in `~/.config/darwinism/desktop`. In a terminal inside the session, `darwinism-switch NAME` does the same thing.

Switching rewrites everything that depends on the desktop and restarts the panel and dock, and the compositor redraws every window frame. Programs that are already open keep their old look until you start them again. That's because a toolkit only reads its theme when a program starts.

### One desktop by day, another at night

Settings, Theme, **At night, use** switches to another desktop at night, for example from Sea Lion to Sea Lion Dark, and back in the morning. The times are yours (19:00 until 07:00 to begin with). The theme in use when you tick the box becomes the day's. The choice is kept in your choices file as a table:

```toml
[theme_schedule]
enabled = true
day = "sea-lion"
night = "sea-lion-dark"
night_from = "19:00"     # the night may run past midnight
day_from = "07:00"
warn_minutes = 5         # 0: no warning
```

A few minutes before a change, a banner says so ("Sea Lion Dark at 19:00"). A click on it changes right away. Otherwise the switch happens at the time, unless a window is full screen, such as a game or a video. Then it waits until there's none. A login starts the desktop for the time of day, so there's nothing to switch then.

The schedule acts only when the clock passes one of the two times. A theme you pick yourself in between stays until the next change. The shell (`src/shell/ThemeSchedule.qml`) and the login (`src/session/theme_schedule.py`) share the rule.

### A desktop of your own

Copy one of the config files into `~/.local/share/darwinism/config/` under a new name. You can also start one directly with `start-desktop /path/to/my.toml`. `plain.toml` explains each key whose meaning isn't obvious.

You don't have to copy everything. A config that says `based_on = "NAME"` is that desktop with your own keys laid on top. So a tiny file can change just one thing about a desktop you like.

With a `[setup]` table it shows up in the Setups window, with a choices file of its own; without one it is another appearance of that desktop and shares its choices. See [features and setups](features.md).

### Appearance and highlight color

```toml
[appearance]
color = "graphite"      # one of the theme's other colourings; empty for its own
highlight = "purple"    # selected text and rows: a name the theme offers, or "#rrggbb"; empty for the theme's own
highlight_other = "#7f7f7f"   # the colour last mixed with "Other…"
sidebar_icon_size = 2   # Finder sidebar icons: 1 Small (16 px), 2 Medium (18 px), 3 Large (32 px)
```

Settings has these in **General**. Appearance and Highlight color apply at once: the shell restarts, and the desktop's own programs that are open follow. Other open programs keep their look until you open them again. A theme without that colouring, or without that colour, keeps its own look. Finder watches `sidebar_icon_size` in the user's choices directly, so changing **Sidebar icon size** re-lays out its open sidebars without restarting the shell.

For Mavericks looks, Small/Medium/Large use 16/18/32 px icons in 20/24/34 px rows, with 11/13/13 px labels. Theme revision 41 supplies the native size-specific artwork, including its gradient, emboss and Eject button; older imports keep their legacy fallback until they are imported again.

`darwinism-reconfigure --look` applies them after you've edited the file by hand.

## What you change while using it

Some things you change as you go: which programs are in the dock, its size, magnification, and anything you set in the Settings window. These aren't written into the config. They go into a file of your own, `~/.config/darwinism/NAME.json`, which is laid over the config every time the desktop starts.

Want a desktop's defaults back? Settings has **Restore Defaults…** at the bottom of each pane, for that pane's choices; it asks first. For every choice at once, delete the file. (OS X's overview has no Reset All button under it, so neither do we.) The Dock's own menu (right-click a separator) has **Reset to Original Size** once you've resized it.

A desktop based on another one shares its file. So whatever you set under one stays when you switch to the other.

## Keys and gestures

In the config, keys are under `[shortcuts]` and `[commands]`, touchpad gestures under `[gestures]`, and the touchpad itself under `[input]`. The Keyboard pane in Settings changes keys without you having to edit any files.

Some games need the function keys that are also the desktop's shortcuts, like Sea Lion's F3, F4 and F11. Pressed alone, these keys go to the game instead when its window is full screen, or when its app ID (an X11 program's WM_CLASS) matches `[game_keys] games`. By default that list is Steam's games (`"steam_app_*"`) and Minecraft. `[game_keys] all_x11 = true` (Settings, Keyboard) sends them to every X11 program, which suits games run under Wine. `[game_keys] full_screen = "x11"`, as Sea Lion has it, gives them only to full-screen windows of X11 programs, so that Mission Control and Launchpad open over any other full-screen window.

Closing and quitting work like this:
- `close_window` closes the front window.
- `quit_app` closes every window of the front program. It has no key unless you give it one.
- With `[window] quit_closes_app = true` (Settings, Windows), the `close_window` key and Quit in the menu bar close all of the program's windows, as on OS X.

In the program switcher, Down on the marked program shows its windows, most recently used first, and letting go of the key goes to the marked one. `[window] switcher_windows = false` (Settings, Windows) turns that off.

`[window] panel_app_ids` lists app IDs whose windows behave as panels of a faceless process, as on OS X: they get no Dock tile and stay out of the program switcher and the Force Quit list. The plain desktop sets `["darwinism-about-classic"]` because the classic About This Mac panel belongs to loginwindow on a Mac, which has no Dock icon; the Sea Lion desktop inherits the key. They leave the menu bar alone too: while one is active, it goes on showing the menus of the program that was in front. Remove an app ID from the list to give its windows an ordinary Dock tile again.

Windows of `utility_panel_apps` get a small title bar, stay above ordinary windows and cannot be minimized.

`[window] no_fullscreen_button_apps` lists app IDs whose windows cannot go full screen: the decoration draws no fullscreen button for them, though they stay resizable. The Sea Lion desktop lists `["darwinism-about", "darwinism-settings", "darwinism-system-information"]` because OS X 10.9.5's About This Mac has no fullscreen button even on its resizable Storage page (RE_SPEC U7.3), and its System Preferences and System Information have none either; the key is written to the compositor as the `no_fullscreen_views` window matcher, next to `joined_views`.

Two keys belong to the compositor, so they work even when nothing else does: Super+Enter opens a terminal, and Ctrl+Alt+Backspace ends the session right away. [Using the desktop](usage.md) lists the keys for each desktop.

`[settings] order` lays out the first page of Settings by group (`"categories"`) or by name (`"alphabetical"`), and `hidden_panes` lists the panes left out of it, such as `["trackpad"]`; they can still be opened from the View menu. View, Organize and View, Customize change both.

`[settings.search_terms]` lists what the search in Settings finds inside a pane, besides the pane's own name: `sound = [{ title = "Sound output", index = "speakers" }, { word = "sound_enabled", index = "effects" }]`. The list of results shows `title`, or the `[settings.words]` entry `word` that labels it in the pane; `index` holds more words that find it. A search finds words from their start, and choosing a result opens its pane.

The keyboard layout is your system's (see `localectl status`) until you pick one in Settings, Keyboard, Input Sources.

## Screens

A high-density screen is drawn at twice its pixels, any other at its normal size. The panel's own density decides, whatever resolution mode is chosen, so changing the mode never flips the scale under a running program. To change that, set `[display] scale`, or use Settings, Displays while the desktop runs.

Settings, Displays also picks each screen's resolution and refresh rate. It saves them as `[display.screens.NAME] mode = "1920x1080@60000"`, with the refresh rate in millihertz. When you try a new mode, it switches back after 15 seconds unless you choose to keep it. Modes you have kept once are remembered in `[display.screens.NAME] safe_modes` (a list of mode strings); picking one of them again applies it without asking. A preferred mode never asks either.

The same pane saves the rotation as `[display.screens.NAME] transform` (`"90"`, `"180"` or `"270"`; the standard orientation removes the key), the color profile as `[display.screens.NAME] profile`, and, with several screens, each display's arrangement position as `[display.screens.NAME] position = "x,y"`. `[display] mirror_displays` is the Arrangement tab's Mirror Displays checkbox and `[display] mirror_menu` the "Show mirroring options in the menu bar when available" checkbox; with the first, every screen shows the picture of the one with the menu bar; the second is kept, but there is no menu extra yet. `[display.screens.NAME] profile_filter = "1"` is the Color tab's "Show profiles for this display only" (per screen, as the original keys it per display; the older global `[display] profile_filter` is still read as a fallback), and `[display] auto_brightness` its "Automatically adjust brightness", which needs an ambient light sensor to do anything. The compositor applies the color profile, with Wayfire's `vk-color-management` plugin, which is loaded once a screen has a profile.

A screen built into the computer (eDP, LVDS, DSI) often reports only its own size. For those, Settings also offers the usual smaller sizes of the same shape, at the screen's own refresh rates. The graphics card stretches them to fill the screen, so they look a bit less sharp, but programs and games have fewer pixels to draw. Wayfire sets such a size from timings the session writes next to it (`custom_mode`, the way `cvt -r` makes them).

With more than one screen, the panel and dock go on the screen named in `[display] main_screen`, or on the first one if that isn't set.

On a screen drawn at more than 100%, X11 programs look blurry by default: they draw at 100% and the compositor stretches the result. With `[display] sharp_x11 = true` (Settings, Displays), they're drawn at the screen's own pixels instead, and told the main screen's scale through `Xft.dpi` so they can size themselves. Qt, Chromium, Electron and GTK's text follow it, but only in programs started after the change. Some programs, games among them, ignore it and look small.

To turn a screen off, pick it in Settings, Displays and untick Use this screen. That's saved as `[display.screens.NAME] enabled = false`. Screens that are off are listed under the picture, each with a button to turn it back on. One screen always stays on.

X11 programs (Steam, games under Proton or Wine, most SDL games) treat that same screen as their main one: they open on it and offer its resolutions. Without this, Xwayland names no main screen and games pick whichever one comes first. To turn it off, set `[display] x11_primary = false`.

X11 games get the screen they ask for:

- A full-screen game (Wine and Proton games go full screen themselves) opens on the screen it asked for, normally the main one. Otherwise the compositor would put it on whichever screen had the focus, perhaps not the one whose resolution it chose.
- Some native games open a window without a frame that covers the whole screen, instead of asking to be full screen. Darwinism makes such a window full screen, as KWin and GNOME do; otherwise the compositor would fit it between the menu bar and the Dock, and the game would be cut short.

To turn both off, untick "Games fill the screen they ask for" in Settings, Windows, or set `[window] borderless_full_screen = false`.

A program that draws its own title bar, like Steam, asks the compositor to move its window when you drag that title bar. Steam sometimes asks at other moments too, for example when it shows itself again from its tray menu. The window would then stick to the pointer until the next click, perhaps pulled to the screen where you last clicked. So such a request is only followed while a mouse button or finger is down. To follow every request, set `[window] x11_moves_need_button = false`.

A screen that supports variable refresh rate (VRR, also sold as FreeSync or G-Sync Compatible) gets a choice in Settings, Displays. It's saved as `[display.screens.NAME] vrr`:

- `"off"`, the default
- `"games"`: on only while a full-screen window shows on that screen. That's how games run, and the desktop doesn't flicker on screens that do so when their refresh rate drops.
- `"always"`

## Middle-click paste

By default, selecting text and pressing the middle mouse button pastes it, as on other Linux desktops. To turn that off everywhere, untick it in Settings, Mouse, or set `[input] middle_click_paste = false`. It takes effect the next time you log in. X11 programs still paste among themselves.

## Shake to find the pointer

As on El Capitan, shaking the pointer quickly back and forth can make it big for a moment, so it's easy to find. It's off at first: tick it in Settings, Mouse, or set `[input] shake_to_find = true`. It works with a mouse and a trackpad, but not while a button is held, or over a full-screen window or a game that has taken the pointer.

How hard you have to shake is up to you: Settings, Mouse, **Shake needed**, from Little to Lots, or `[input] shake_sensitivity` from 1 to 5. The default is 3: five quick turns, each after about 90 pixels. At 1 it reacts to four short turns of 40 pixels, which ordinary quick pointing can set off.

## Wayfire's own settings

The session writes Wayfire's settings file anew at every login and on every change, so editing it by hand doesn't last. Put your own Wayfire settings in `~/.config/darwinism/wayfire.ini` instead. It's added after everything the session writes, and Wayfire takes the last value it reads, so yours win. For example:

```ini
[output:DP-1]
vrr = true
```

To load another of Wayfire's plugins, name it under `[core]` there. It's added to the desktop's own plugins rather than replacing them. For example, to move a window to the next screen:

```ini
[core]
plugins = oswitch

[oswitch]
next_output_with_win = <shift> <super> KEY_RIGHT
```

A mistake there can break the session, and these settings aren't supported the way the desktop's own are. If something goes wrong, move the file away first.

## Locking

These lock the screen:

- Ctrl+Super+L on Sea Lion, Super+L on the others
- going to sleep
- `loginctl lock-session`
- ten minutes without input. Change the time under `[idle]` in the config, or in Settings, Energy Saver.

`[idle] sleep_after_seconds` puts the computer to sleep after a while without input. It's 0, meaning never, unless you set it.

`[power] lid_closed` decides what closing the lid does:

- `"sleep"` follows your system's own rule (logind's `HandleLidSwitch`).
- `"lock"` locks the screen. Like logind, it leaves a docked laptop alone, meaning one connected to a dock or a second screen, as logind counts it.
- `"nothing"` does nothing.

With `[power] lid_turns_off_screen = true` (Settings, Energy Saver), closing the lid while another screen is connected turns the built-in screen off, the way a Mac works with its lid shut. Opening the lid turns it back on. Whether the computer sleeps when the lid closes still depends on `lid_closed`, and on logind, which by default leaves a laptop with a second screen awake.

`"lock"` and `"nothing"` need UPower. Settings, Energy only offers the choice on a computer that UPower reports a lid for.

Before you rely on locking, try it once with the desktop running in a window inside another desktop (see [building](building.md#try-it-in-a-window)). The keys that end the session don't work while the screen is locked.

## Asking for a password

`[authentication]` has the words of the window that asks for an administrator's password. `text` names the program that asks as `%1`; for a request polkit makes on its own, its message stands there instead. `requests` gives other words and another button to some of them: `command` is how a command given to `pkexec` begins, `action` how the polkit action's name does, and the first that fits is used.

## Scroll bars

`[interface] scroll_bars` is `"automatic"`, `"when_scrolling"` or `"always"` (Settings, General). Automatic, also without the entry, keeps them in view while a mouse is connected and otherwise lays them over the contents while you scroll. Programs read it when they start.

## Programs started at login

The programs in the config's `[session] autostart` start together with the desktop. So do the entries in `~/.config/autostart` and in your system's autostart folders (`/etc/xdg/autostart`), started through `dex`, unless you set `[session] users_autostart = false`.

`[session] reopen_programs = true` also starts the programs again that had a window when the session was ended from the menu. A dialog can offer it as a tick box: `option = { label = "…", choice = "session.reopen_programs" }` in the entry's `confirm` table.

Settings, Startup lists them all. Unticking one writes a copy into `~/.config/autostart` that says `Hidden=true`. Add… copies an installed program's entry there.

## The panel's items

The icons at the right end of the panel show what your computer's own services report. If a service isn't running, its icon simply takes up no room.

| Item | Service | Arch package |
|---|---|---|
| sound | PipeWire | `pipewire`, `wireplumber` |
| network | NetworkManager | `networkmanager` |
| Bluetooth | BlueZ | `bluez` |
| battery | UPower | `upower` |

Which items show up, and in what order, is set by `right` under `[panel]`. [Panel items](panel-items.md) explains how to add your own.

An entry of `logo_menu` can have a `with_option = { label = "…", command = […] }`: what it turns into while Alt is held. An entry with `special = "dock"` or `"recent_items"` gets that submenu.

`named = "…"` gives a `logo_menu` entry a name for shortcuts and actions: `log_out` and `log_out_without_asking` run the one named `"log_out"`, with its question or without.

`menu_search = { titles = ["Help"], label = "Search", entries = "Menu Items", nothing_found = "No Results Found", key = ["Super", "?"] }` puts a field for searching the program's menus into its menus with those titles, if the theme has `[menu.search]`. An entry of such a menu whose shortcut is `key` does not show it: that is for the key that opens the menu, the action `help_menu` in `[shortcuts]`.

The clock's menu has the date, and with `clock_words` under `[panel]` also the choice between an analog and a digital clock and a settings entry:

```toml
[panel]
clock_menu_date_format = "long"          # your language's own full date, or a pattern such as "d MMMM yyyy"
clock_words = { analog_label = "View as Analog", digital_label = "View as Digital", time_format = "h:mm:ss AP", settings_label = "Open Date & Time Preferences…", settings_command = ["darwinism-settings", "datetime"] }
clock_analog = false                     # Settings, Date & Time changes these two
clock_flash = false                      # the time's separators flash
```

These change how the sound, network, Bluetooth and battery menus work. Without them they stay as they are.

| Table | Key | What it does |
|---|---|---|
| `[status.volume]` | `menu = "slider"` | only an upright slider; the devices come with Alt held |
| | `medium_from`, `high_from` | the loudness (0 to 1) from which the icon changes |
| `[status.network]` | `order = "name"` | the network in use first, then by name instead of by signal |
| | `disconnect_with_option` | Disconnect shows only with Alt held |
| | `settings_with_join` | no line between Join Other Network and the settings |
| | `no_network_label` | a line shown while there is no network in use |
| `[status.bluetooth]` | `show_nearby = false` | don't look for new devices from the menu |
| | `device_menus` | connected devices first and bold, each with a submenu |
| | `device_settings` | `{ icon, label, command }`: settings offered for that kind of device |
| | `details` | `{ key, label }` lines about the network in use, shown with Alt held; the keys are `phy`, `bssid`, `channel` (with `%2` for the band), `security`, `rssi`, `rate` and `mcs` |
| | `create_label` | an entry that makes a network between computers |
| `[status.bluetooth]` | `send_file_command` | an entry that sends a file, shown if that program is installed |
| `[status.user]` | `display` | `"name"`, `"account"` or `"icon"` |
| | `show_alone` | show the item although only one person uses the computer |
| `[status.input]` | `show_name` | the layout's whole name beside its flag, or instead of two letters |
| `[status.eject]` | `none_label`, `open_label`, `close_label`, `eject_label` | wording; `%1` is the drive or the disc in it |
| `[status.battery]` | `energy_label` | a list of open programs that used more than `energy_seconds` (60) of processor time in the last ten minutes; choosing one runs `activity_command` |
| | `calculating_full_label`, `calculating_remaining_label`, `not_charging_label` | wording while the time isn't known, and while plugged in but not charging |
| | `condition_label`, `condition_normal`, `condition_worn` | the battery's condition; a normal one shows only with Alt held |

## Search

`[search]` says what the panel's search looks for and what the box says; the comments in `data/config/plain.toml` describe each key. With `kinds` you choose the kinds of file and their order, and Settings, Spotlight lets each user reorder or leave out kinds. `contents_command` is run with the text and the folders and prints files that hold the text; `darwinism-search-contents` asks Baloo if it is switched on, and otherwise reads small text files itself. `darwinism-finder search:TEXT` opens a Finder window that searches for the text; `show_all_command` can use it.

## Notifications

`[notifications]` has the wording of the list and the banners. With `time_today`, `time_yesterday`, `time_days` and `time_date`, older notifications show when they came instead of how many hours ago. `most_of_a_program` limits how many each program shows.

An alert shows its first action as a button; held down, the button opens a menu with the others. With the hint `x-darwinism-action-menu` set to true, the program makes it a button that only opens the menu.

Do Not Disturb, turned on by hand, ends at midnight. With `quiet_scheduled` it is also on from `quiet_from` to `quiet_to`, both in minutes after midnight; the switch wins until midnight or until the hours are changed. With `quiet_when_mirroring` it is also on while a screen shows another one's picture.

With `sort_manually` the list keeps the programs in `order` (desktop entry IDs without `.desktop`, in small letters), then the rest; without it the program with the newest notification comes first.

Settings, Notifications writes these and `programs`, a table by the same IDs. Each key is optional:

| Key | Default | |
|---|---|---|
| `in_list` | `true` | keep the program's notifications in the list |
| `most` | `most_of_a_program` | how many of them it shows; 0 is all |
| `style` | none | `"none"`, `"banner"` (goes away by itself) or `"alert"` (stays until answered). Without it, critical notifications and those that never run out are alerts |
| `badge` | `true` | the number on the program's icon in the dock |
| `sound` | `true` | the sound as one arrives |
| `lock_screen` | `true` | show them on the lock screen |
| `preview` | `"always"` | what the lock screen shows of them: `"always"`, `"unlocked"` or `"never"` (only how many there are) |

The shell notes who has sent notifications in `seen`; the settings list those programs and all whose desktop entry says `X-GNOME-UsesNotifications=true`.

## The dock

`[dock] groups` lists what the dock holds, group by group, with a separator between groups. A place is a program's desktop entry ID, such as `"foot"`, or a table:

```toml
[dock]
groups = [
    ["foot", { name = "App Grid", icon = "view-app-grid", shell = "app_grid" }],
    [
        { name = "Downloads", icon = "folder-download", folder = "~/Downloads", view = "fan", order = "added" },
        { name = "Programs", icon = "folder", programs = true, view = "grid" },
    ],
]
```

- `shell` runs one of the shell's actions (see [the desktop's menus](#the-desktops-menus)), `command` runs a command.
- `folder` shows what's in a folder, as a `"fan"`, a `"grid"` or a `"list"`, sorted by `"name"`, `"added"`, `"modified"`, `"created"` or `"kind"`.
- `programs = true` is a folder of every installed program, shown like any folder, as a `"fan"`, a `"grid"` or a `"list"`. Its `order` is the same as a folder's: by `"added"` the newest programs come first, and by `"kind"` they're grouped by their main category. Its `subfolders`, each `{ name, icon, categories }`, gather the programs of those categories into a folder inside it, such as Sea Lion's Utilities for the `System` category; in a grid it opens in place with a back button, in a list as a submenu. A grid with more programs than fit on the screen scrolls. Its last entry opens the app grid. Both desktops have one. If you removed it, drag a folder of launchers, such as `/usr/share/applications`, onto the dock to get it back.

Once you've changed the dock by hand, your own groups in `NAME.json` replace the config's, so a new place in the config only shows up after you delete that file.

Right-clicking a program in the dock also lists the program's own entries from its launcher, such as New Window or New Private Window. `[dock] actions_when_closed = false` shows them only while the program runs.

A running program can give its own menu instead, over the session bus: the `quicklist` of `com.canonical.Unity.LauncherEntry`. System Preferences lists its panes this way, with the open one ticked. For a closed program, `[dock.closed_menus]` names a command by desktop entry that prints the list as JSON, `[{"label": "Sound", "command": ["darwinism-settings", "sound"]}]`; System Preferences' panes are there too, so they can be opened straight from the dock.

The menu holds what Mavericks' does: Options (Keep in Dock, Open at Login, Show in Finder), Show All Windows, Hide and Quit. Holding Alt (Option) turns Hide into Hide Others and Quit into Force Quit; holding Super (Command) turns the trash's Empty Trash into Secure Empty Trash. `reveal_command`, `open_with_command` and `login_command` are what Show in Finder, files dropped onto a program and Open at Login run; without one, that is left out. Wayland has no hidden programs, so Hide minimizes a program's windows and a click on its icon brings them back together. `menu_extras = true` adds entries to the divider's menu that Mavericks didn't have.

Holding Super while clicking an icon shows it in the file manager. Holding Alt also hides the program that was in front, and both together hide all the others. On a minimized window, Super brings it to the desktop you're on, and Alt brings back all of its program's.

`[dock] position` is `"bottom"`, `"left"` or `"right"`; the divider's menu and Settings set it too. At a side, the dock is on the outermost screen.

Show Recents, in the menu of a program that isn't running, shows them in the window overview. A program's menu starts with the documents it last used, from the desktop's list of recent files (`recently-used.xbel`). With more than one desktop, Options ▸ Assign To keeps a program's windows on one of them, or on all; the choice is saved as `[dock] assigned`, app ID to desktop (from 0, the Dashboard counted; -1 for all). With several displays the menu offers the desktop each shows, saved as `{ output = "DP-1", desktop = 1 }`. A program that hangs says so and offers Force Quit; an X11 program can only be asked if it knows `_NET_WM_PING`, as those made with Qt, GTK or Electron do.

`[desktops] more_widgets` is the page "More Widgets…" opens from the Dashboard's page of widgets; without it there is no such button. Some widgets ask services on the net, and only once they are on the Dashboard: Weather and Ski Report open-meteo.com (Ski Report's search also photon.komoot.io), Stocks Yahoo, ESPN espn.com, Movies Apple, Translation mymemory.translated.net, Dictionary dictionaryapi.dev and Wiktionary, Flight Tracker adsbdb.com and adsb.lol, Unit Converter frankfurter.dev for currencies. Contacts reads vCards (`*.vcf`) from `~/.local/share/contacts` and `~/.contacts`.

A tile leaves the dock once it's pulled `remove_drag_distance` times the dock's thickness away from it (1), and no sooner than `remove_drag_ms` after the drag began (500). Files held over a tile for `spring_ms` (668; 0 for never) open it: a folder or the trash in the file manager, a program as all its windows.

Holding Control and Shift over the dock turns magnification the other way for as long. Holding Shift while minimizing a window, or while opening a folder's fan, shows it in slow motion.

`[window] minimize_effect` is `"genie"` or `"scale"`, instead of the theme's; the divider's menu sets it.

A click on a program's icon brings it to the front, as on OS X. With `[dock] click_minimizes = true` (Settings, Dock & Menu Bar), a click on the icon of the program already in front minimizes its front window instead.

A program's icon carries the number the program asks for, such as its unread messages (`[dock] badges`, on at first). Programs tell it with the `com.canonical.Unity.LauncherEntry` signal, as many mail and chat programs do; it goes away with the program.

## Applications' icons and names

Setups, Icons, gives an application another icon or another name, for example Bandstand the name "iTunes". The desktop then shows them instead of the application's own: in the dock, the menu bar, the app grid, the program switcher, the window overview and the search. The search still finds it by its own name too. What the application shows itself, like its window title or its About box, stays its own.

Both are kept by desktop entry ID, for each setup by itself:

```toml
[app_icons]
"bandstand" = "/home/you/Pictures/itunes.png"   # a picture, or an icon theme's name

[app_names]
"bandstand" = "iTunes"
```

An empty value, or Original, brings back the application's own.

A window that goes full screen gets a desktop of its own after the others, and is back where it was when it leaves full screen (Setups, Windows, Full Screen; `[desktops] full_screen_apart`). The menu bar and the dock come out over it when the pointer reaches their edge, except over the games of `[game_keys]`; `full_screen_edges = false` keeps them away altogether. The button at that menu bar's right end takes the window out of full screen. `[window] maximize_button = "full_screen"` (Setups, Windows, Zoom Button) has the maximize button lead there; with Alt held it does the other.

In the app grid, drag an app to its place, or onto another app to put both in a folder; the icons give way when the pointer rests. A click on an open folder's name changes it, and an app dragged out of the folder leaves it. The order and the folders are the same in every setup. Setups, App Grid picks how folders open (or none) and whether the apps stand by name instead (`[app_grid] own_order = false`).

To take an application out of the app grid, right-click it there and choose Hide from the App Grid, or untick In the app grid in Setups, Icons. That's also where you bring it back. The search and the dock's Programs folder still list it. It's saved as `[app_grid] hidden = ["htop", ...]`, by desktop entry ID.

## The icon theme

Every theme brings an icon theme (its `[icons]` table, see [other applications](themes/other-applications.md#icons)). Setups, Icons, picks other ones from those installed, for example Papirus or Breeze: one for programs, and one for the dock, the menu bar and the rest of the desktop's own parts (the app grid, the program switcher, the search). So Dolphin can show Papirus while the dock keeps Sea Lion's icons. The lists mark the one you picked in Plasma (`~/.config/kdeglobals`) or GNOME (dconf), if it's installed, so you can find yours again. Each is saved by the icon theme's folder name:

```toml
[icons]
programs = "Papirus"            # GTK, Qt and KDE programs alike
dock_and_menu_bar = "SeaLion"   # the desktop's own parts
```

Icons you gave single applications still win in the dock. Choosing it rewrites the desktop's settings the way switching desktops does: the dock and menu bar start again, and programs that are open keep their icons until you start them again. If a picked icon theme is uninstalled later, the desktop uses one that's there (Adwaita, Breeze, Papirus or hicolor).

KDE programs such as Dolphin read their icon theme from `kdeglobals`. If you ever used Plasma, yours in `~/.config/kdeglobals` names Plasma's icon theme. So the session's own `kdeglobals` locks the choice (`[Icons][$i]`), and KDE programs show the same icons as other programs. That lock only applies inside this session; Plasma keeps its own choice.

## The desktop's menus

When no window is active, the panel shows the desktop's own name and menus, just like a program would. That's where things like New Folder, Go to Home or Downloads, and Empty Wastebasket live. They're set up under `[desktop_menus]`:

```toml
[desktop_menus]
name = "Desktop"

[[desktop_menus.menus]]           # the first menu opens from the name itself, so it has no title
entries = [
    { label = "About This Computer", command = ["darwinism-about"] },
    { label = "Settings…", command = ["darwinism-settings", "desktop"] },
    { separator = true },
    { label = "Empty Wastebasket…", action = "empty_trash" },
]

[[desktop_menus.menus]]
title = "Go"
entries = [
    { label = "Home", command = ["gio", "open", "~"] },
    { label = "Applications", action = "app_grid" },
]
```

An entry either runs a `command` or one of the shell's `action`s. In a command, a leading `~` means your home folder, and adding a `confirm` table makes it ask first, like the logo menu does. The actions are `app_grid`, `window_overview`, `search`, `notification_list`, `do_not_disturb` (the list with its Do Not Disturb switch in view), `dashboard`, `lock`, `force_quit`, `empty_trash`, `log_out`, `log_out_without_asking` and `help_menu` (opens or shuts the menu of the program in front that has the search field).

Without a `[desktop_menus]` table, the panel stays empty while no window is active.

You can rename the desktop in Settings, Desktop ("Name in the menu bar"), for example to "Finder". The first menu stays under the name.

## Force Quit

The window that ends programs which hang opens with the action `force_quit` (a menu entry or a key). `[force_quit] restarted` names programs the desktop cannot do without, app ID to command; they stand last in its list, and their button says `restart`, since they are started again. The words are in `[force_quit.words]`; `%1` is a program's name, or how many are chosen in `confirm_several`. The window's measures are the theme's `[dialog.force_quit]`.

## Files on the desktop

Folders of your own go by their usual English names in a config: `~/Desktop`, `~/Documents`, `~/Downloads`, `~/Movies` (or `~/Videos`), `~/Music`, `~/Pictures`, `~/Public` and `~/Templates`, and `$HOME/Desktop` and so on inside a shell command. When the desktop starts they're replaced by the folders in `~/.config/user-dirs.dirs`, so `~/Desktop` is `~/Pulpit` on a Polish system. To mean a folder that is really called that, write its whole path.

`[desktop_files]` says which folder's files stand on the desktop, what its menus run, and how the icons are ordered. An order is offered if it has a word (`sort_by_name`, `sort_by_tags` …). With `sort_by_none` icons stay where they are put, and with `sort_by_grid` they do so in the slots. `info_command`, `quick_look_command` and `options_command` add their entries when they are given. `icon_size`, `grid_spacing`, `text_size`, `names_beside`, `item_info` and `icon_preview` change the icons; the window behind `options_command` writes them. The comments in `data/config/plain.toml` list every key.

## About This Computer

`darwinism-about` opens a window that tells you about your computer: its processor, memory, graphics, model, serial number and system. Plain uses the classic vertical layout; Sea Lion uses OS X 10.9's About This Mac, with the silver Cinema Display and Overview, Displays, Storage, Memory, Support and Service pages. Sea Lion also keeps the original OS X logo panel: its logo menu runs `darwinism-about --classic`, while System Information's Window menu opens the default Mavericks window with Command-I.

What the default window shows, and every word in it, is set under `[about]`. How it looks is up to the theme's `[about]` (see `docs/themes/programs.md`). `--classic` reads the independent `[about_classic]` config and theme tables when they exist, so changing one About does not change the other.

```toml
[about]
name = "About This Computer"           # the window's title, and its name in the dock
heading = "{os_name}"                  # in large type, when the theme has no picture
model_line = ""                       # the smaller model line in the Mavericks layout
# Shown below it, one at a time. Clicking shows the next one. A line that needs
# a fact the computer doesn't tell us is left out.
version_lines = ["Version {os_version}", "Kernel {kernel}", "{host_name}"]
rows = ["processor", "memory", "startup_disk"]
more_rows = ["graphics", "computer"]   # shown by the second button while it has no program
keep_idle_buttons = false              # true keeps a button with nothing to start, greyed out
# update_command = ["…"]               # what the first button starts
# more_command = ["…"]                 # the classic layout's "More Info..." button
# report_command = ["…"]               # the Mavericks Overview page's "System Report…" button
# displays_command = ["…"]             # Displays Preferences… in the Mavericks layout
# storage_command, memory_command, manual_command, help_command,
# os_support_command, specifications_command, hardware_support_command,
# service_command, service_status_command and service_plan_command name the
# other pages' optional actions. Without a command their buttons stay greyed,
# except the Storage page's Disk Utility… button: 10.9.5 never disables it
# (verified), so it stays enabled and a click without a command does nothing.
footer = ["Darwinism"]

[about.words]
processor = "Processor"
memory = "Memory"
startup_disk = "Startup Disk"
graphics = "Graphics"
computer = "Computer"
update = "Update…"
more = "More…"
system_report = "System Report…"

# To set a fact yourself instead of asking the computer:
# [about.values]
# computer = "My own build"
```

These are the facts you can put in braces: `{os_name}`, `{os_version}`, `{kernel}`, `{host_name}`, `{computer}`, `{processor}`, `{memory}`, `{graphics}`, `{startup_disk}`, `{serial_number}`, `{software}`, `{copyright_year}`. They're read from files any user can read (`/proc`, `/sys`, udev's notes, `/etc/os-release`, and the `hwdata` list of graphics cards); `{copyright_year}` alone comes from the current date. Run `darwinism-about --facts` to see what it finds. `darwinism-about --tab memory` opens the Mavericks layout directly on Memory; the other names are `overview`, `displays`, `storage`, `support` and `service`.

## App Store

`darwinism-app-store` installs apps made for Darwinism, such as Bandstand. It finds them on GitHub: every repository of an organisation that carries a certain topic is an app, and its latest release brings what the store shows and installs. Apps are installed for you alone, in `~/.local/share/darwinism/apps/`, so no password is needed. How to publish an app is in [app-store.md](app-store.md). To make its window's title bar run on into its toolbar, list `darwinism-app-store` in `joined_tool_bar_apps`, as Sea Lion does.

Where it looks, and every word it shows, is set under `[app_store]`. How it looks is up to the theme's `[app_store]` (see `docs/themes/programs.md`).

```toml
[app_store]
name = "App Store"                     # the window's title, and its name in the app grid and the dock
organisation = "Darwinism"              # the GitHub organisation whose apps it offers
topic = "darwinism-app"                 # the topic that makes a repository an app
extensions_repository = "darwinism-extensions"   # the repository whose releases offer extensions; empty for none
apps_repository = "darwinism-apps"      # the repository whose releases offer more apps, many in one; empty for none

[app_store.words]
featured = "Featured"                  # the tabs
installed = "Installed"
updates = "Updates"
search = "Search"                      # in the empty search field
results = "Results for “{text}”"
no_results = "No apps match “{text}”."
featured_heading = "Apps for Darwinism"
get = "GET"                            # the button: GET, then INSTALL to confirm, then OPEN
install = "INSTALL"
open = "OPEN"
update = "UPDATE"
update_all = "UPDATE ALL"
remove = "Remove"
waiting = "WAITING"                    # while another app installs first
installing = "INSTALLING"
removing = "REMOVING"
whats_new = "What's New in Version {version}"
information = "Information"            # the column on an app's page, and its rows
category = "Category"
released = "Updated"
version = "Version"
size = "Size"
developer = "Developer"
license = "License"
website = "Website"
loading = "Loading…"
try_again = "Try Again"
nothing_offered = "There are no apps in the App Store yet."
nothing_installed = "Apps you get from the App Store show up here."
no_updates = "No Updates Available"
one_update = "1 Update Available"
updates_available = "{count} Updates Available"
```

## Living next to another desktop

Some settings are stored per user rather than per desktop. Without some care, another desktop's choices would show up here too: Plasma's dark colours, its icons and font in GTK programs, KDE's background modules and their notifications. So the session keeps its own copies, without touching the other desktop's:

- **GTK's settings store** (dconf): the session has its own database, `~/.config/dconf/darwinism`, next to the usual `user` one. The theme's light or dark mode, icon theme and font are written into it every time the desktop starts.
- **A settings folder for the session**, listed in `XDG_CONFIG_DIRS` after your own. It holds the desktop portal's choice of helpers, and a `kded6rc` that switches off Plasma's own modules in KDE's background service while you're here. Your own settings for a module still win. It also holds the menu file (`menus/applications.menu`) KDE programs need to list your programs under "Open With".
- **KDE's wallet**: when the login screen started the wallet, the session hands it your login, so it doesn't ask for your password.

Services that start on demand learn about all of this at login. When the session ends, a small service takes it all back out, so a Plasma session you start next doesn't inherit any of it.

## Background blur for the menu bar and Dock

The Desktop pane has a **Translucent menu bar** checkbox, and the Dock & Menu
Bar pane has **Blur menu bar** and **Blur behind the Dock**, all off at first:
the menu bar then shows the theme's picture of it as it is. Both blurs are
extras Mavericks didn't have (`blur.menu_bar`, `blur.dock_shelf`). The menu
bar's blur only shows while it is translucent; turning translucency off
restores the original material and keeps the blur choice for later. The
Dock's blur doesn't depend on the menu bar's translucency.
`blur.panel` and `blur.dock` only say that a surface can blur; on their own
they blur nothing, so older imports that set them stay unblurred.
It uses Wayfire's `blur` plugin with an explicit matcher for `desktop-panel`
and/or `darwinism-dock`; ordinary windows are excluded.

```toml
[blur]
panel = true # the menu bar can blur
dock = true # the Dock's shelf can blur
menu_bar = false # Blur menu bar, in the Dock & Menu Bar pane
dock_shelf = false # Blur behind the Dock, in the Dock & Menu Bar pane
panel_opacity = 0.65 # opacity of the menu bar's background, not its contents
# The 3D shelf already has translucent colours; keep its original finish.
dock_opacity = 1.0
method = "gaussian" # kawase, gaussian, box or bokeh
iterations = 2 # whole number, 0..10
degrade = 1 # whole number, 1..10
offset = 1.5 # 0..25
saturation = 1.0 # 0..3
alpha_threshold = 0.5 # 0.01..1
```

An opaque background needs reduced opacity for the blur to show through.
Only the shelf/background opacity changes; text, icons, highlights and the
shelf geometry remain sharp. The compositor uses surface alpha to blend the
blurred background, including the shaped shelf's edges. Blur requires Wayfire's
GLES renderer and its matching `blur` plugin. It adds GPU work; switching it off
for both surfaces unloads the plugin. Changing a blur preference briefly restarts
the desktop shell to remap the surfaces with the new matcher.
