# Menus and dialogs

## Menus

These are the menus that drop down from the panel's titles, plus their submenus. The text uses `[fonts].menu`.

```toml
[menu]
background = "#fffffff2"    # or any fill, such as { color = "#f4f4f4", overlay = { image = "images/stripes.png" } }
corner_radius = 5         # corners stay square where a menu hangs from the panel or its parent item
padding = 4               # above the first item and below the last

item_height = 19
text_baseline_row = 14    # the row of an item that the text's baseline sits on, counting from 1
text_inset = 21           # where an item's text starts
text_color = "#000000"
disabled_text_color = "#00000066"

separator_height = 12
separator_line_row = 7    # the row of a separator that its line sits on, counting from 1
separator_color = "#0000001a"

highlight = { image = "images/menu-highlight.png" }   # any fill; covers the selected item edge to edge
highlight_text_color = "#ffffff"

shortcut_end_inset = 11   # from the end of a shortcut (or submenu arrow) to the menu's edge
shortcut_gap = 20         # the least space between an item's text and its shortcut

# Optional: items with an icon (a folder's list in the dock, the places in
# Finder's Go menu) show it
# before their name; a menu taller than the room it has scrolls.
icon_size = 16            # the icon, at the text inset
icon_gap = 4              # between the icon and the name
icon_item_height = 21     # the height of an item with an icon (else item_height)
scroll_arrow_height = 19  # the strip with an arrow at the top or bottom where there is more (else item_height)
scroll_speed = 100        # how fast the menu scrolls while the pointer rests on a strip, in pixels a second
scroll_arrow_up = "▲"     # the arrows, and their size (else six tenths of the menu's text)
scroll_arrow_down = "▼"
scroll_arrow_size = 8

submenu_delay_ms = 133    # optional: how long the pointer rests on an item before its submenu opens (at once without it)
upright_slider_row = [30, 104]     # optional: width and height of an item that is an upright slider,
upright_slider = [4, 2, 21, 100]   # and the slider in it: left, top, width, height

# Optional: the shadow a menu casts, and a thin rim just outside its edge.
# The rim can also be a list of colours. That gives several lines, each one
# pixel further out than the one before.
shadow = { color = "#0000004d", offset = [0, 10], blur = 14 }
rim = "#00000024"
submenu_arrow = "▶"
check_mark = "✓"

# How the keys of a shortcut are written. A key that isn't listed is
# written by its name ("F1", "S").
[menu.key_symbols]             # any names
Control = "⌃"
Shift = "⇧"
Alt = "⌥"
Super = "⌘"
Right = "→"
```

A menu opens at once. How it goes away is up to `[animation.menu_close]`:

```toml
[animation.menu_close]
kind = "fade"             # "fade" or "none"
duration_ms = 130
curve = "linear"          # optional
blink_ms = 60             # optional: a chosen item's highlight goes out this long before the fade
blink_back_ms = 50        # optional: and is back this long, between the blink and the fade
```

A menu closed by a choice blinks first, if `blink_ms` is given. A menu closed any other way (a press elsewhere, Escape) just fades. While it fades, its title in the panel stays lit, and presses and keys already reach whatever is underneath. Without the table, a menu disappears at once.

The panel's table has a few more fields for how a title looks while its menu is open:

```toml
[panel]
title_highlight = { image = "images/panel-title-highlight.png" }   # any fill, over the panel's full height
title_highlight_text_color = "#ffffff"
logo_highlighted = "images/panel-logo-highlighted.png"   # optional: the logo while its menu is open
logo_highlight_overhang = 7   # optional: how far the highlight reaches past the logo on each side
```

What goes in the logo's menu is up to the config (`panel.logo_menu`).

The panel can also cast a shadow on whatever is next to it:

```toml
[panel]
shadow = { color = "#000000d9", blur = 16 }   # blur: how far it reaches, in pixels
```

The tick on a checked item and the arrow on an item with a submenu are plain characters (`check_mark`, `submenu_arrow`). If you'd rather, your theme can give shapes drawn from numbers instead:

```toml
[menu]
# A triangle pointing to the item's end. You set its size, its colour while
# the item isn't selected (the item's text colour if left out), and how far
# before the menu's edge its point ends. It is centred in the item's row,
# as 10.9.5 centres its arrow image there.
submenu_arrow_shape = { width = 8, height = 10, color = "#404040", end_inset = 13 }
# A tick made of two strokes, from `start` to `bend` to `end`, inside a box
# of `width` by `height` that starts `left_inset` from the menu's edge.
check_mark_shape = { width = 10, height = 11, left_inset = 6, stroke = 2, color = "#404040", start = [0.5, 5.0], bend = [4.5, 9.5], end = [9.2, 0.3], middle_above_baseline = 4 }
```

### Searching a program's menus

Optional: the field at the top of a program's Help menu, and what it finds. Without `[menu.search]` there is none.

```toml
[menu.search]
width = 350                    # of the menu, at least
items = { text_size = 12, item_height = 17, text_baseline_row = 13, text_inset = 58, shortcut_end_inset = 14 }   # the menu's own items, where they differ from [menu]
bar_height = 31
bar = { gradient = ["#6389f8", "#2160f6"] }   # any fill
bar_line_color = "#0d52eb"     # its last line
label_left = 58
label_baseline = 19
label_size = 12
label_color = "#ffffff"
label_shadow_color = "#00000060"
field = [109, 4, 235, 22]      # x, y, width, height
field_edge = { color = "#00000040", radius = 11 }
field_fill = { color = "#ffffff", radius = 10 }
field_text_insets = [9, 9]
field_text_size = 12
text_color = "#000000"
selection_color = "#a8d1ff"    # of text in the field
most_results = 10
forget_ms = 480000             # how long after closing what was typed is kept
kind_share = 0.3               # the left column, with the kind of what was found
kind_size = 11
kind_color = "#4d4d4d"
name_size = 12
row_height = 20
first_row_height = 24
foot = 4
names_tint = "#00000005"
line_color = "#d6d6d6"
entry_icon = "images/entry.png"

[menu.search.pointer]          # what points at the item of a marked result
image = "images/pointer.png"
width = 100
height = 32
overlap = 54                   # how far it reaches into the menu
pop_scale = 1.1                # it arrives from this size,
pop_ms = 200
circle_radius = 2              # then goes round in a small circle,
circle_ms = 833                # once in this time
shadow = { color = "#00000080", blur = 18, drop = 5 }
```

## Dialogs

This is about the shell's own dialogs: the one that asks before you shut down, restart or log out. (Dialogs in applications belong to their toolkits, see `[controls]`.) The dialog's frame, shadow and corner rounding come from `[window.*]`. Its two fonts are `[fonts].dialog_title` and `[fonts].dialog_text`, and its buttons use `[fonts].interface`.

```toml
[dialog]
width = 440
title_bar = false              # an empty title bar along the top, in the window frame's look
background = "#f4f4f4"         # or any fill
text_color = "#202020"
icon_size = 48
icon_inset = [20, 20]          # the picture's distance from the left and the top
text_left = 84                 # where the text column's box starts, and how wide it is;
text_width = 336               #   a text's ink starts 2 inside its box
title_top = 20                 # the question's distance from the top
title_line_height = 18
text_gap = 8                   # between the question and the lines under it
text_line_height = 16
button_gap_above = 16          # between the text (or the picture, if it ends lower) and the buttons
button_inset = [16, 16]        # the buttons' distance from the right and the bottom
button_spacing = 8             # optional: between two buttons
button_padding = 16            # at each end of a button's label
button_min_width = 88
button_height = 28
button = { color = "#ffffff", radius = 4, border = { color = "#b0b0b0", width = 1 } }   # any fill
button_pressed = { color = "#e0e0e0", radius = 4, border = { color = "#b0b0b0", width = 1 } }
button_default = { color = "#3a6ea5", radius = 4 }           # the button the Return key presses
button_default_pressed = { color = "#2f5c8c", radius = 4 }
button_default_text_color = "#ffffff"                        # optional
button_default_pulse = { color = "#5a8ec5", radius = 4 }    # optional: fades in and out over button_default, in the settings' sheets, too
button_pulse_ms = 1000                                      # optional: how long once in and out takes
button_text_baseline_row = 19  # optional: the row of the button's box the label sits on; centred without it
top_share = 0.35               # how much of the free height lies above the dialog; 0.5 centres it

[dialog.icons]                 # any names; optional: your theme's own picture for an icon name
"system-shutdown" = "images/dialog/shut-down.png"

[dialog.layouts."system-log-out"] # optional: what differs in the dialog with this icon; any of the values above
title_top = 16
button_widths = [91, 100]         # of the button that cancels and the one that agrees
option_gap_above = 7              # around a line with a tick box, if the dialog has one
option_gap_below = 14

[dialog.sheet]                    # optional: a question that hangs from a window's bar and keeps the window waiting
background = "#ededede6"          # a translucent one shows the window's content under it
bulge = 75                        # optional: it rolls out from under the bar towards the eye by so many points, instead of sliding
eye_distance = 500                # optional: how far away the eye is then, in points
background_blur = 4               # optional: how far that content is blurred, in points; without it none shows
corner_radius = 0                 # optional: of the two lower corners
rim = "#00000042"                 # optional: a line outside the edge, or a list like [window.frame] rim
top_shadow = ["#00000040", "#00000020"]  # optional: what the bar above casts on it, a colour for each row from the top
shadow = { color = "#00000099", offset = [0, 4], blur = 4 }   # optional; blur as in [window.shadow] blur_radius

[dialog.force_quit]            # optional, as is each value: the window that ends programs which hang.
# Places are x, y, width, height below the title bar, for the window's first
# size; the list grows with the window.
size = [346, 268]
prompt = [22, 12, 302, 35]
list = [20, 53, 306, 154]
note = [22, 227, 198, 28]      # the small line beside the button
note_size = 10
note_line_height = 13
button = [221, 223, 111, 32]
row_height = 22
list_border_color = "#bebebe"
list_border_top_color = "#8e8e8e"
hung_color = "#9b0000"         # a program that does not respond
hung_note_color = "#999999"    # the words behind its name
sheet = [422, 124]             # the question before a program is ended, and its parts
sheet_icon = [24, 15, 64, 64]
sheet_title = [103, 15, 296, 37]
sheet_text = [103, 60, 296, 14]
sheet_cancel = [187, 80, 102, 32]
sheet_button = [289, 80, 115, 32]
sheet_ms = 195                 # how long it takes to come down
sheet_spread_ms = 78           # optional: how much longer until it is as wide as it is, where it bends and is wider than the window

[dialog.authentication]        # optional, as is each value: the question for a password or a fingerprint
background = "#ededed"
border_color = "#8c8c8c"
rim_color = "#ffffff99"        # a line inside the border
corner_radius = 5
badge = true                   # the picture of a fingerprint above the text
text_color = "#1d1d1f"
detail_color = "#3a3a3c"
detail_bold = true
error_color = "#c92a2a"
field_color = "#ffffff"
field_border_color = "#00000040"
field_radius = 3
focus_color = "#007aff"
layout = "window"              # a window with a title bar, a name and a password, instead of the narrow card; then also:
picture = "images/dialog/authentication.png"
size = [443, 217]              # below the title bar; the places below are [x, y, width, height]
icon = [20, 14, 64, 64]
badge_place = [52, 46, 32, 32]   # the icon of the program that asks
text = [99, 14, 315, 64]
name = [174, 97, 240, 22]
password = [174, 127, 240, 22]
buttons = [13, 12]             # from the lower right corner
button_padding = 20
button_min_width = 80
field_text_size = 12
field = { fill = { color = "#ffffff" }, focus_rings = ["#007aff"] }
selection_color = "#b4d5fe"
shake_ms = 400                 # at a wrong password: how long, how far, how often
shake_by = 14
shake_swings = 3
button_text_color = "#1d1d1f"  # of the second button; and any fills, as above:
# button_default, button_default_pressed, button, button_pressed
```

A button's fill can be a picture with empty room around the visible button (for its shadow). In that case, sizes and insets count the whole picture, and two such buttons touch.

The dialog's words, its icon and whether it counts down are set in the desktop config, along with the menu entry that opens it. The icon is given by name: your theme's own picture from `[dialog.icons]` if there is one, otherwise the icon theme's.

The settings program's sheets take their buttons from this table too (the `button*` fills with the default button's glow, `button_height` and `button_text_baseline_row`). The rest of their look is `[dialog.sheet]`. A theme without that table gets sheets in the colour of `[controls]` `window_color`, with the lower corners and the rim of `[window.frame]` and the shadow of `[menu]`.
