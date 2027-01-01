# Overlays

## Program switcher

While you hold the switching key, a plate shows every program that has windows (`src/shell/ProgramSwitcher.qml`). Without the table there's no switcher.

```toml
[fonts]
program_switcher = { family = "DejaVu Sans", size = 12 }   # the marked program's name

[program_switcher]
background = { color = "#f4f4f4f0", radius = 10 }   # any fill: the plate, in the screen's middle
icon_size = 64                      # smaller when that many icons would not fit on the screen
icon_gap = 12
padding = [18, 18, 40, 18]          # around the row of icons: top, right, bottom, left
mark = { color = "#3a6ea540", radius = 8 }          # any fill: the box around the marked program's icon
mark_reach = 6                      # how far it reaches beyond the icon
# The marked program's name, under its icon: its colour, how far under the
# icon it begins, and optionally a plate of its own (a fill, a height, the
# space beside the name).
name = { color = "#202020", gap = 10, padding = 6 }
appear_after_ms = 150               # the plate only shows once the key has been held this long
window_picture_height = 120         # Down on a program: its windows' pictures this high, smaller if they would not fit
```

## Notifications

When a program sends a notification, it shows up in a banner for a few seconds, in the screen's top corner on the end side. The banner's fonts are `[fonts].banner_title` and `[fonts].banner_text`. `[animation.banner]` sets how it comes and goes.

```toml
[notifications.banner]
width = 340
top_gap = 10                   # below the panel (or the screen's top, if the panel is elsewhere)
edge_gap = 10                  # from the screen's side
gap = 8                        # between two banners
# One background for each number of text lines under the title (none, one,
# two), each any fill, and the banner's height for each.
backgrounds = [{ color = "#f4f4f4", radius = 6 }, { color = "#f4f4f4", radius = 6 }, { color = "#f4f4f4", radius = 6 }]
heights = [44, 60, 76]
background_margins = [0, 0, 0, 0]   # optional: room inside a background picture around the panel, for its shadow (top, right, bottom, left)
icon_size = 32
icon_inset = [10, 6]           # the icon's distance from the left and the top
text_left = 52
text_right = 12
title_baseline_row = 20        # the rows of the panel on which the title's and the text's first line's letters stand
text_baseline_row = 38
text_line_height = 16
title_color = "#202020"
text_color = "#404040"

[animation.banner]
kind = "fade"                  # "fade", "slide" (sideways, from and to the screen's side), "drop" (down from above and back up), "swing" (arriving only: turning into place about a bar `radius` in front of it, from `angle` degrees and `lower` pixels, seen from `eye_distance`) or "none"
duration_ms = 150
curve = "ease-out"             # optional
```

Optional, for banners that behave as on OS X 10.9:

```toml
[notifications.banner]
one_at_a_time = true           # a new banner takes the place of the one shown; another of the same program waits its turn
turn_ms = 1000                 # the least time each of them is shown
hover_wait_ms = 2000           # a banner stays under the pointer, and this long after it left
small_icon_size = 16           # the program's icon beside a picture that came with the notification

[notifications.banner.alert]   # a notification that waits for an answer, with its buttons at the end
height = 66
button_width = 56              # at least; a longer label makes them wider,
button_padding = 8             # with this much at each end
button_height = 22
button_top = 8
button_right = 8
button_gap = 6
button_text_baseline_row = 15
text_color = "#383838"         # optional: of the buttons
menu_delay_ms = 250            # optional: a button with more actions opens their menu after being held this long,
menu_gap = 2                   #   this far below it
menu_arrow = "images/arrow.png"   # optional: on a button that is only a menu, under the pointer;
arrow_right = 7                #   its place, and the room it takes from the label
arrow_top = 9
arrow_room = 19
button = { color = "#ffffff", radius = 4 }          # any fill
button_pressed = { color = "#d0d0d0", radius = 4 }
```

Arriving and leaving can also be different. Describe each one like the table above:

```toml
[animation.banner]
arrive = { kind = "drop", duration_ms = 400, curve = "ease-out" }
leave = { kind = "slide", fade = true, duration_ms = 570, curve = "ease-in" }
replaced = { kind = "fade", duration_ms = 250, curve = "ease-in-out" }   # optional: how one leaves that is closed or makes way for the next
```

How long a banner stays is behaviour, so it's in the desktop config (`[notifications] banner_seconds`).

## The list of past notifications

Once a banner has gone, its notification lands in a list. That's a panel at the screen's far side, sorted program by program. Its fonts are `[fonts].notification_list` (titles, in bold, and texts), `notification_list_heading` (the heading and the programs' names) and `notification_list_time`; with `layout = "sections"` the line of an empty list can have its own, `notification_list_empty`. `[animation.notification_list]` sets how it comes in (`kind`, `duration_ms`, `curve`):

- `"slide"`: the list slides in over the desktop.
- `"push"`: the list lies still at the screen's edge, and the desktop (its picture, icons and windows) slides aside to uncover it, while the panel and dock stay where they are. The compositor keeps the list under the desktop, so that the slide alone uncovers it. The list's `edge_shadow` moves along with the desktop's edge. A click on the desktop while it's aside brings it back, and reaches no window. This needs the compositor's `desktop-aside` plugin, which the session loads.
- `"none"`: it's there at once.

```toml
[notifications.list]
width = 320
background = { color = "#f4f4f4" }       # any fill
edge_shadow = ["#00000018"]              # optional: colours of the columns at the edge towards the desktop, from the edge inwards
text_color = "#202020"
heading_color = "#20202070"
heading_height = 30
section_height = 26                      # the strip with a program's name
section_background = { color = "#e4e4e4" }
icon_left = 10
text_left = 34
title_top = 6                            # the title, below an entry's top
line_height = 16
time_right = 12
entry_bottom_padding = 8
divider_color = "#00000018"              # optional: a line between entries
empty_text_top = 200                     # where the single line of an empty list sits
empty_text_centered = false              # with layout = "sections": in the middle of the list instead
close_image = "images/close.png"         # optional pictures: the close button,
close_pressed_image = "images/close-pressed.png"
close_right = 6                          #   its distance from the entry's end,
unread_image = "images/unread.png"       # and the mark before an unread entry
unread_left = 12
unread_top = 9
```

`layout = "sections"` draws the list as OS X 10.9 does: each program's name stays at the top while its entries scroll, and entries mark themselves under the pointer and by key. It also reads:

```toml
[notifications.list]
layout = "sections"
top = 0                                  # where the list starts, from the panel's edge
section_floating_color = "#e4e4e4"       # a name's strip while entries scroll under it
text_shadow_color = "#00000040"
divider_image = "images/divider.png"     # instead of divider_color
picture_size = 64                        # the most a picture that came along takes
settings_image = "images/settings.png"   # a button in the corner; runs [notifications] settings_command of the desktop config
least_room_below = 40                    # kept free under the list

[notifications.list.quiet]               # optional: a Do Not Disturb switch above the list, reached by scrolling up
height = 60
switch_width = 64
switch_height = 21
switch_right = 10
words_width = 102                        # the picture that slides: ON at its left, OFF at its right
words_image = "images/switch-words.png"
shape_image = "images/switch-shape.png"  # what of it shows
shade_image = "images/switch-shade.png"  # drawn over it
knob_image = "images/switch-knob.png"
knob_pressed_image = "images/switch-knob-pressed.png"
slide_ms = 250                           # optional

[notifications.list.today]               # optional: the switch on the Today page; without it a tick box
quiet_image = "images/moon.png"          # before the row's name
switch_on_image = "images/switch-on.png"
switch_off_image = "images/switch-off.png"
knob_image = "images/switch-knob.png"
knob_pressed_image = "images/switch-knob-pressed.png"
switch_width = 57
switch_height = 21
```

## Volume display

When you change the volume with a key, this shows the level on screen for a moment. A theme without `[volume_display]` doesn't have one. `[animation.volume_display]` sets how long it stays and how long it takes to fade (`stay_ms`, `fade_out_ms`).

```toml
[volume_display]
width = 200
height = 120
bottom = 120                   # from its lower edge to the screen's
background = { color = "#202020e0", radius = 10 }   # any fill
icon_size = 48                 # the icon theme's loudspeaker, at this size,
icon_top = 20                  # this far below the top,
icon_color = "#ffffff"         # in this colour

[volume_display.pictures]      # optional, instead of the icon: pictures as large as the whole display
volume = "images/volume.png"
muted = "images/volume-muted.png"

[volume_display.segments]      # the louder the output, the more of the `count` segments are filled
count = 16
width = 8
height = 6
pitch = 10                     # from one segment's left edge to the next's
left = 21                      # the first one's, from the display's left edge
top = 90
color = "#ffffff"
empty_color = "#ffffff40"
track_color = "#00000080"      # optional: recessed track behind all segments
track_padding = 1              # optional: pixels the track extends around the segments
track_radius = 2               # optional: corner radius of the track
```

## Lock screen

While the session is locked, you see the desktop's background under a veil, and a box with the user's picture, their name and the password field. The name uses `[fonts].lock_name` and the field's text uses `[fonts].interface`.

A wrong password can set off `[animation.lock_wrong]`. Its `kind` is "shake" or "none". A shake takes `swing_ms`, the time of one half-swing, and then either:

- `swings`: how far the box goes on each swing (below zero is to the left). After the last one it comes to rest.
- or `distance` and `times`, for that many even swings to both sides.

```toml
[animation.lock_wrong]
kind = "shake"
swing_ms = 67
edge_ms = 33                      # optional: the first swing from rest and the last back to it
swings = [14, -14, 14, -9, 8, -7]  # or:
distance = 12
times = 3
```

```toml
[lock]
text_color = "#202020"
text_shadow_color = "#00000080"        # optional: drop shadow behind the user name
backdrop_veil = { color = "#00000090" }   # any fill, laid over the background
backdrop_blur = 0.0                        # optional: 0..1 soft blur of the desktop background
name_baseline = 124            # how far below the box's top the name's baseline sits
banner_opacity = 1.0           # optional: of the notifications while the password is asked for

[lock.box]
width = 280
height = 200
center_y = 0.45                # where the box's middle is, as a share of the screen's height
middle_above = 81              # optional, instead: this many points above the screen's middle
fill = { color = "#f4f4f4", radius = 8 }
shadow = { color = "#00000080", offset = [0, 6], blur = 12 }   # optional

[lock.picture]
size = 64
top = 28                       # below the box's top
round = true
overlay = "images/rim.png"     # optional: a picture over it

[lock.field]
top = 148
width = 200
height = 26
fill = { color = "#ffffff", radius = 4, border = { width = 1, color = "#909090" } }
focus_rings = ["#3478f6"]      # optional: lines around the field, from its edge outwards
text_inset = 8
text_size = 12                 # optional
placeholder_color = "#909090"

[lock.clock]                   # optional: the time at the top right
right = 24
baseline = 18
size = 14                      # optional
color = "#ffffff8c"
shadow_color = "#00000066"     # optional

[lock.cancel]                  # optional: a button at the bottom that turns the screen off; its label is the config's `[lock] cancel`
picture = "images/cancel.png"
pressed_picture = "images/cancel-pressed.png"
bottom = 37                    # its foot, from the bottom of the screen
height = 60
title_baseline = 56            # from its top
text_size = 13
text_color = "#ffffff8c"
pressed_text_color = "#f0f0f0"
shadow_color = "#00000066"
```

## Application grid

A grid of all installed applications that covers the screen. The names use `[fonts].app_grid_label` and the search field's text uses `[fonts].interface`, in `text_size` if set. `[animation.app_grid]` sets how the grid comes and goes: `kind` "fade", "zoom" (it fades too, while the icons settle into place from a little larger, and grow again as they go) or "none", `duration_ms`, and optionally `close_duration_ms` if closing should take a different time than opening. `away_scale` is the size it comes from and goes to, `curve` and `close_curve` how. `[app_grid] pressed_shade` is how much darker an icon gets while it is held down (0 to 1); without it, it pales.

The pages sit side by side in a strip that follows a swipe on a touchpad or a drag. `[animation.app_grid_page]` sets how the strip settles on a page after a swipe, or after you turn the page with a key, the wheel or a dot (`kind` "slide" or "none", `duration_ms`, `curve`).

```toml
[app_grid]
title = "App Grid"             # optional: display name for the grid (e.g. "Launchpad")
background_blur = 16           # behind the grid is the desktop's background, blurred by about this many pixels (0: not at all)
background_veil = "#00000060"  # optional: a colour laid over that
columns = 6
rows = 4
column_pitch = 180             # from one icon's middle to the next
row_pitch = 140
columns_shift = 0              # optional: moves all columns sideways from an even spread about the screen's middle
first_row_top = 110            # the first row's icons' tops
icon_size = 64
label_baseline = 84            # how far below an icon's top its name's baseline sits
label_color = "#ffffff"
label_shadow_color = "#000000a0"   # optional: a dark edge under the names
icon_shadow = { color = "#00000075", blur = 10, offset = 4 }   # optional: under icons and folders
# or a picture: `share` times as wide as the icon, `drop_share` of the icon lower
# icon_shadow = { image = "images/icon-shadow.png", share = 2.6, drop_share = 0.19 }

# Optional: the page fills the screen and the icons' size follows from it. It
# takes the place of column_pitch, row_pitch, first_row_top, icon_size and
# label_baseline. How it is worked out: docs/re/RE_SPEC_Launchpad.md.
[app_grid.filling]
top_space = 30                 # for the search field
top_share = 0.15               # of the height to spare, above the first row ...
least_top_margin = 35          # ... but at least this
bottom_share = 0.25            # and below the last
row_allowance = 40             # what a row needs besides a column's width, to tell how much is to spare
name_height = 26
name_baseline = 14             # below the icon
name_foot_share = 0.125        # of the cell, below the name ...
most_name_foot = 20            # ... but at most this
icon_room = 24                 # kept free beside the icon
icon_step = 8                  # the icon's size is a multiple of it
icon_sizes = [20, 128]         # smallest and largest

[app_grid.nothing_found]       # optional: the words when a search finds nothing
color = "#ffffff"
shadow = { color = "#000000", blur = 5, drop = 2 }

[app_grid.selection]           # optional: the box around the icon chosen with the arrow keys or the search
background = { color = "#00000075", radius = 9, border = { width = 2, color = "#ffffff" } }   # any fill
side_reach = [15, 7]           # beyond the icon at the sides; the second beside a name wider than the icon
above = 15                     # the icon
below = 31                     # the icon, so around the name too

[app_grid.dragged]             # optional, as is each value: a program held under the pointer, its place left empty; without this the dock draws its icon
scale = 1.1
opacity = 0.9
shadow_opacity = 0.7

[app_grid.drop_highlight]      # optional: under an icon that another is held over, in place of the folder's plate
image = "images/drop-highlight.png"
overhang = 0.74                # how far it reaches beyond the icon, in parts of the icon
scale = 1.1
blink_after_ms = 650           # then it blinks this often, down to this opacity and back, in this time each way
blinks = 2
blink_opacity = 0.4
blink_ms = 110
opens_after_ms = 1000          # held for so long, the folder opens and the program can be put at a place in it; 0: it does not

[app_grid.search]              # the field at the top; typing narrows the icons
top = 40
width = 320
height = 32
background = { color = "#00000050", radius = 6 }   # any fill
icon = "images/search.png"     # optional
icon_inset = [8, 5]            # the icon's distance from the left and the top
text_left = 12
text_size = 16                 # optional
text_color = "#ffffff"
clear_button = { image = "images/search-clear.png", right = 6, opacity = 0.6 }   # optional: empties the field

[app_grid.folder_icon]         # optional: any fill, behind the small icons of a folder; round unless it has a radius
color = "#ffffff40"

[app_grid.folder_drawer]       # optional, as is each value: an open folder as a drawer between the rows
color = "#15181dcc"            # with pictures: a veil under them
edge_color = "#ffffff40"
duration_ms = 260
curve = "ease-in-out"
title_size = 20
others_opacity = 0.45          # of the other icons while it is open
others_grey = 0                # how far their colour goes (1: all of it),
others_darker = 0              # and how much darker they get
covers_rows = false            # true: it lies over the rows below instead of parting them, and the folder's name is hidden,
overlap = 20                   #   beginning this far above the foot of the folder's place
title_height = 30
title_bold = true
# Pictures in place of the colours: the band (stretched), its upper and lower edge, the part of the upper edge that
# points at the folder, and how many points of the edges lie outside the band.
pictures = { band = "…", upper_edge = "…", arrow = "…", lower_edge = "…", notch = 22, foot = 22 }

[app_grid.folder_popup]        # optional, as is each value: an open folder as a pane in front of the icons
background = { color = "#ffffff38", radius = 26 }   # any fill
duration_ms = 220

[app_grid.page_dots]           # one dot per page
size = 8
pitch = 18
center_above_bottom = 100
color = "#ffffff"              # the current page's dot
other_color = "#ffffff50"
```

The dock tile that opens the grid asks for the icon the config names for it. A theme can give its own picture for an icon name on tiles like that:

```toml
[dock.icons]
"view-app-grid" = "images/app-grid.svg"
```

## Window overview

This shows all windows side by side so you can pick one. It's the compositor's stock overview. This table holds what that overview lets a theme set, and all of it is optional. `[animation.window_overview] duration_ms` sets how long its motion takes.

```toml
[window_overview]
drawn_by = "shell"             # who draws it: "shell" (the fields under "The shell's overview" below) or
                               # "compositor" (the default; the compositor's own, with the fields here)
drag_shrinks_on_the_way = false # the shell's: a window dragged to the strip shrinks as it nears it, not at once
spacing = 30                   # between windows
outer_margin = 30              # between the windows and the screen's edges
other_windows_opacity = 0.85   # windows that are not the active one
titles = "all"                 # which windows get their title written over them: "all", "pointer" (the one under it) or "none"
title_font_size = 12
title_position = "bottom"      # "top", "center" or "bottom"
title_color = "#ffffff"
title_background = "#000000b0"
```

### The shell's overview

With `drawn_by = "shell"`, the desktop steps back onto a stage on a backdrop, and the windows are laid out in view. Each program's windows are grouped together, with its icon and name under them. The labels use `[fonts].window_overview_label`, the desktops' names `window_overview_desktop` and the names of one program's windows `window_overview_name`, if the theme has them. `[animation.window_overview]` sets how long opening takes (`duration_ms`, `curve`).

```toml
[window_overview]
drawn_by = "shell"
backdrop = { color = "#2c333a" }      # any fill
stage_scale = 0.8                     # the desktop's picture, shrunk to this share of the screen (1.0 keeps it in place)
stage_top_share = 0.1                 # optional: where the stage's top is, as a share of the screen's height; without it the stage is centred
stage_inset_share = 0.055             # optional: instead of the two above, the stage fills what the strip and the dock leave free, less this share at each side,
stage_strip_room = 28                 # ... this much below the height of the strip's pictures,
stage_dock_overlap = 8                # ... and as far into the dock;
windows_stage_insets = [22, 85]       # ... and the windows lie this far inside the stage's top and bottom, instead of the shares below
stage_shadow = { color = "#00000080", blur = 14 }   # optional (drawn when stage_scale < 1)
stage_blur = 14                       # optional: cached Gaussian blur radius over the stage wallpaper
stage_veil = "#0000002e"              # optional: colour veil over the stage wallpaper
stage_veil_edge = "#000000bd"         # optional: the veil runs from stage_veil in the middle to this at the sides
windows_top_share = 0.12              # the area the windows lie in: its top and bottom as shares of the
windows_bottom_share = 0.84           # screen's height, and its distance from the screen's sides
windows_side_margin = 40
most_window_scale = 0.8               # windows are never shown larger than this share of their size
group_gap = 40                        # between two programs' groups
group_icon_size = 32
group_icon_rise = 0                   # the icon's middle above the group's bottom edge
# Optional: a soft shadow for the icon to stand on. It's a picture from the
# theme, drawn `size` wide and high, with its middle `drop` below the icon's.
group_icon_shadow = { image = "images/icon-shadow.png", size = 96, drop = 4 }
group_name_gap = 4
label_color = "#ffffff"
label_shadow_color = "#000000b0"      # optional
selection = { color = "#00000000", radius = 4, border = { width = 3, color = "#3a6ea5" } }   # any fill: the mark of the window under the pointer
selection_reach = 4                   # how far the mark reaches beyond the window
selection_opacity = 0.8               # optional
window_shadows = true                 # optional: the windows' pictures have a shadow
close_button = true                   # optional: show a close button on the hovered window (default true)
hover_label = { background = { color = "#dcdce0d6", radius = 5, border = { color = "#00000026", width = 1 } }, text_color = "#1d1d1f", padding = 10, height = 24 }   # optional: window title box on hover when group icons are off

[window_overview.wide_screen]         # optional: what differs on screens at least `from` points wide
from = 1281
group_icon_size = 64
group_icon_rise = 7
group_name_size = 18

# Optional: how the windows and recent documents of one program look (Show All
# Windows and Show Recents in its dock menu). The desktop keeps its size then.
[window_overview.programs_only]
veil = "#00000084"                    # over the desktop's picture
inset_share = 0.055                   # of the screen, kept free around the windows
dock_overlap = 8                      # how far the windows' area reaches under the dock
cell_padding = 8
least_named_width = 110               # narrower cells show no name
name_plate = { color = "#21212173", radius = 11 }   # any fill, behind a window's name
name_height = 23
name_padding = 8
name_gap = 12                         # between the window and its name
name_shadow_color = "#000000"
documents_share = 0.15                # the row of minimised windows and documents: its height as a share of the screen's ...
documents_height = [128, 200]         # ... within these
documents_foot = 25                   # below the row
document_foot = 20                    # between a picture and its name
document_selection = { color = "#ffffff30", radius = 6 }   # optional, any fill: under the pointer
document_selection_reach = 6
line_colors = ["#00000033", "#ffffff33"]   # the line above the row
stacked_count = 3                     # of more than fit, the ones standing turned at each end; the last is invisible
stacked_step = 20                     # between two of those
stacked_angle = 0.79                  # how far they are turned, in radians
stacked_eye_distance = 420            # perspective: a smaller number exaggerates it
scroll_ms = 250

[window_overview.strip]               # optional: small pictures of the desktops along the top
collapse_on_idle = true               # optional: collapse to text bar until hovered (Yosemite+)
collapsed_height = 34                 # optional: height when collapsed
top = 22
picture_scale = 0.1
mark_width = 2                        # the line around the current desktop's picture
mark_color = "#c8c8c8"
name_gap = 14
slide = 30                            # how far the strip slides in from above
picture_gap = 80                      # between two desktops' pictures; the row stands in the screen's middle
background = { color = "#1c1c1e66" }  # optional: fill behind the strip along the top edge
separator = "#ffffff1f"               # optional: one-pixel rule along the strip backdrop's bottom
bottom_padding = 38                   # optional: space below the thumbnails included in the strip backdrop
# Optional: the button that removes a desktop. Once the pointer has rested
# on a picture, the button sits with its middle on the picture's top left corner.
close_button = { image = "images/close.png", pressed = "images/close-pressed.png", size = 30 }
close_delay_ms = 800
# Optional: the tile that adds a desktop. It's a paler desktop picture that
# comes out of the far top corner when the pointer gets near. Set how much of
# it comes into view, how pale it is, how fast it comes, and a picture on it.
add_tile = { image = "images/add.png", image_size = [24, 23], shown_share = 0.5, opacity = 0.6, slide_ms = 150 }
picture_shadow = { color = "#0000008c", blur = 32, drop = 10 }   # optional
name_shadow = { color = "#000000", blur = 3, drop = 2 }          # optional
program_icon_size = 48                # optional: a full-screen program's icon on its picture; its middle
program_icon_rise = 16                # is this far above the picture's foot
dashboard_as_seen = true              # optional: the Dashboard's picture is how it last looked
spaces_zoom = true                    # optional: a desktop chosen in the strip grows out of its picture, and a
                                      # full-screen window or the Dashboard shrinks into it on opening
```

Without the strip, there's no way to add or remove a desktop in the overview. The number of desktops then comes from the config (`[desktops] count`).

## Screenshot flash

When you take a screenshot, the desktop can answer with a short flash (the config's `[screenshot] flash`). The theme sets how it looks:

```toml
[screenshot_flash]
color = "#ffffff"
opacity = 0.6          # how pale the screen goes at once

[animation.screenshot_flash]
duration_ms = 250      # how long it takes to clear
curve = "ease-out"
```

## Search

Search is a box that hangs from the panel near its far end. At the top is a strip with a label and a field. Below that are the results, with each kind's name in its own column on the left. The box itself is drawn like a menu's (`[menu]`: rim, shadow, corner radius), but square at the top.

Fonts: `[fonts].search` (the field's text and the results' names), `search_heading` (the kinds' names) and `search_label` (the label). Without them, it uses `menu`. The words, and what gets searched, come from the desktop config (`[search]`).

```toml
[search]
width = 420
placement = "panel"                      # optional: "panel" hangs the box from the panel; "centered" puts it in the upper middle of the screen, rounded all round
top_share = 0.25                         # optional, centered: the box's top, as a share of the screen's height
headings = "beside"                      # optional: "above" makes each kind's name a row over its results instead of a column
heading_row_height = 22                  # optional, headings above: the height of that row
field_font_size = 20                     # optional: the field's text size, if not [fonts].search's
field_icon_size = 22                     # optional: a magnifier (the icon edit-find) at the field's start
field_icon_inset = 10                    # optional: from the field's start to the magnifier
right_inset = 8                          # from the box to the screen's edge (panel placement)
header_height = 40                       # the strip with label and field
header_background = { color = "#e4e4e4" }   # any fill
header_line_color = "#c0c0c0"            # optional: the strip's last row
header_text_color = "#202020"            # the label
header_text_shadow_color = "#00000040"   # optional: the label once more, one row lower
label_gap = 10                           # from the label's end to the column's end
heading_width = 110                      # the column for the label and the kinds' names
heading_gap = 10                         # from a kind's name to the column's end
heading_color = "#707070"
heading_column_color = "#ffffff"         # optional: the column's own colour under the strip
divider_color = "#dedede"                # optional: a line where the column ends
field_inset = 0                          # from the column's end to the field
field_right = 10                         # from the field to the box's edge
field_top = 7                            # optional; without it the field stands in the strip's middle
field_height = 26
field = { color = "#ffffff", radius = 4, border = { width = 1, color = "#b0b0b0" } }   # any fill
field_text_inset = 8
field_text_baseline_row = 18             # optional; without it the text stands in the field's middle
field_text_color = "#202020"
row_height = 24
row_gap = 0                              # between rows of one kind
kind_gap = 8                             # before a new kind
results_padding = 6                      # above the first row and under the last
results_padding_below = 4                # optional: under the last, if different
text_row_height = 16                     # optional: a line without an icon (Show All, Preferences),
text_row_gap_above = 8                   #   and the room around it
text_row_gap_below = 6
name_right = 20                          # optional: from a name's end to the box's edge
most_height_share = 0.9                  # optional: the most of the screen's height the box takes,
most_screen_height = 1050                #   counting no more of the screen than this
busy_sign = { size = 16, inset = 10, spokes = 12, color = "#404040", turn_ms = 1000 }   # optional: turns at the strip's start while searching
highlight = { color = "#3a6ea5" }        # optional: the marked row; without it, the menus' highlight
highlight_text_color = "#ffffff"         # optional, likewise
icon_size = 16
icon_inset = 4                           # from the column's end to the icon
name_inset = 28                          # from the column's end to the name

[search.clear_button]                    # optional: the round button that empties the field
size = 14
right_inset = 4                          # from the button to the field's end
color = "#b0b0b0"
cross_color = "#ffffff"
cross_length = 7
cross_thickness = 1.5

[search.preview]                         # optional: a look at the marked file beside the box, once it was marked for a moment
size = 320                               # the most a picture takes, either way
padding = 8
corner_radius = 5
pointer_height = 12                      # half the height of the point towards the box
delay_ms = 500
background = "#ffffff"
border_color = "#00000040"               # optional
text_color = "#202020"
shadow_color = "#00000080"

[search.box]                             # optional, any key of [menu]: what differs from a menu's box, key by key
background = "#f6f6f6f7"
```

How the box goes is optional too:

```toml
[animation.search]
close_duration_ms = 160   # how long the box takes to fade away
blink_ms = 50             # how long a chosen row goes unmarked, and is marked again, before it opens
```

The panel item that opens the search asks for the icon `edit-find`. While the search is open, the item is drawn like an item with its menu open.

## Dashboard

The Dashboard is a space of its own left of the desktops. Without a `[dashboard]` table it shows the desktop's picture, blurred.

```toml
[dashboard]
background = ["#5b5b5b", "#323232"]          # a glow: its middle and its edge
picker_background = ["#51525b", "#2d2d32"]   # optional: the same behind the widgets to choose from
background_from = [0.5, 0.4]                 # the glow's middle, in parts of the screen
background_to = [1.2, -0.5]                  # its far corner
grid = "images/dashboard/dbgrid.png"         # optional: repeated over it
exit_arrow = "images/dashboard/exitarrow.png"
covers_screen = true                         # neither the panel nor the dock are on it
flip_ms = 700                                # how long a widget takes to turn over
picker_blur = 2                              # optional: blurs the background behind the widgets to choose from
remove_ms = 500                              # optional: a removed widget is sucked into its close box in this time; without it, it goes at once

[dashboard.ripple]                           # optional: water around a widget that was just added; without it none
duration_ms = 3000
travel = 450                                 # how far the first ring would come in that time
reach = 175                                  # how far from the widget rings are seen
strength = 14                                # the most they bend what is under them
bob = [0.2, 6, 25]                           # optional: how the widget itself swings: how much, how soon it dies down, how fast
```

The widgets' own pictures are looked for in `images/dashboard/`: a folder for each widget (`calculator`, `calendar`, `clock`, `contacts`, `dictionary`, `espn`, `flights`, `movies`, `ski`, `stickies`, `stocks`, `tiles`, `translation`, `units`, `weather`, `webclip`), `shared/` for the buttons on their backs and `icons/` for the page to choose from. Without them the widgets are plain shapes. `[fonts].dashboard` is the widgets' typeface. A few use one more if it is installed: Baskerville (Dictionary), Arial Rounded MT Bold (Ski Report), UC LCD (Unit Converter) and Matrix Ticker (ESPN).
