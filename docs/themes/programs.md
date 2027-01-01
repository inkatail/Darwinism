# Settings, the Theme Installer, About This Computer and the App Store

## Application display names

Themes imported from a user-provided installer can override display names shown in the dock and apps; the plain theme uses neutral names.

```toml
[apps.names]
# desktop-id = "Display Name"
darwinism-finder = "Files"
darwinism-itunes = "Music"
darwinism-ical = "Calendar"
darwinism-quicktime = "Media Player"
darwinism-textedit = "Text Editor"
darwinism-activity-monitor = "System Monitor"
darwinism-font-book = "Fonts"
darwinism-messages = "Chat"
darwinism-preview = "Viewer"
darwinism-about = "About This Computer"
darwinism-about-classic = "About This Computer"
startup_disk = "Startup Disk"
```

## Terminal settings profiles

The Terminal program (`src/apps/darwin-apps/terminal/`) reads its settings profiles from the theme when it has them, and falls back to its built-in approximations without them. The Theme Installer writes these tables from Terminal.app's `Initial Settings` `.terminal` files, decoding the archived colors and fonts, so an imported theme carries the original's exact values (docs/re/RE_SPEC_Terminal.md).

```toml
[terminal]
# The profile new windows use when the user has not chosen one.
default_profile = "Basic"

[terminal.profiles] # any names: one table per profile, named after it; the keys inside are written by the Theme Installer and not checked
# background = "#ffffff"     # colors as #rrggbb, with an optional
# background_alpha = 0.85    #   separate alpha when the original is translucent
# text = "#000000"
# bold_text = "#000000"
# selection = "#b5d5ff"
# cursor = "#929292"
# font = { family = "Menlo", size = 11 }
# antialias = true
# blink_cursor = false
# cursor_shape = 0           # 0 block, 1 underline, 2 vertical bar
# rows = 24
# columns = 80
# on_exit = 1                # 0 close always, 1 close if clean, 2 don't close
```

## Settings window

The settings window (`src/apps/settings/`) is built from the toolkit's controls, so your theme's `[controls]` table dresses it. Its first page is its own, though. It shows the panes as icons with their names, in groups stacked as stripes one under the other. The config says which panes go in which group.

```toml
[settings.overview]
columns = 6                 # icons in a line; the window is as wide as they need
icon_size = 48              # the square an icon is drawn in
cell_pitch = 110            # from one icon's middle to the next
first_cell_middle = 65      # from the window's left to the first icon's middle (and the same at the right)
line_pitch = 104            # from one line of icons to the next within a group
group_bottom = 12           # room under a group's last line
group_gap = 2               # between two groups, for the two lines; at 0 they lie on the edge
alphabetical_line_pitch = 104 # line_pitch and group_bottom with the panes by name; theirs if left out
alphabetical_bottom = 12
icon_top = 14               # from a line's top to the icon's square
label_baseline = 82         # from a line's top to the baseline of the name's first line
label_baseline_two_lines = 82  # the same for a name of two lines; both may have half points
label_line_pitch = 15       # to its second line
label_font_size = 12        # in the interface's face ([fonts] interface)
label_color = "#202020"
stripe = "#f6f6f6"          # the background of the first, third, … group
stripe_alternate = "#eeeeee"  # the second, fourth, …
# Under each group there's a line and a lighter line. The first colour of
# each list is used under a group on `stripe`, the second under one on
# `stripe_alternate`.
line_colors = ["#dcdcdc", "#dcdcdc"]
light_line_colors = ["#fafafa", "#fafafa"]
# The search's spotlight. Without the two pictures the panes a search doesn't
# find are paled instead.
spotlight_found = "images/settings/spotlight-found.png"    # on each pane found
spotlight_chosen = "images/settings/spotlight-chosen.png"  # on the one the search is sure of
spotlight_middle = 56       # from a line's top to the light's middle
spotlight_shade = 0.25      # how dark it gets around the lights, 0 to 1
spotlight_fade_ms = 200
spotlight_blinks = 2        # how often the chosen light goes out before the pane opens
spotlight_blink_ms = 100    # how long it stays out, and on
```

A search lays black over the whole page at `spotlight_shade`, and each light cuts into it: the pictures are black, and as see-through as the light is bright. They're drawn at their own size, with an `@2x` picture beside each for dense screens. The search is sure of a pane when it finds no other, or when its whole name has been typed.

If your theme leaves the table out, it gets these numbers. All the text in the window uses `[fonts] interface`.

### The toolbar's controls

The toolbar above the pages holds Back and Forward, Show All and the search field. A theme can draw them as OS X draws a window's toolbar, with its own pictures, instead of the toolkit's buttons. Sea Lion does: Back and Forward in the one capsule with a line between its halves, Show All as a segment of that same capsule with its words in it, and the toolbar's rounded search field with its magnifier at its left end.

The table takes the same names as the App Store's toolbar (`[app_store]`), so a look describes its toolbars once. A theme without it gets the toolkit's ordinary buttons.

```toml
[settings.toolbar]
height = 32                  # the bar under the title bar; leave it out for the toolkit's own height
margin = 6                   # from the window's edge to the controls at the bar's ends
gap = 8                      # between the pair and Show All
light_below = 0              # points at the foot of the controls' pictures that are only light under them
controls_top = 2             # from the bar's top to the controls, as OS X puts them
text_size = 13               # the words in Show All, and the field's own text, in pixels

back_forward_size = [52, 22]  # the pair's size
back_forward = { image = "images/controls/toolbar-segments.png", slice = [0, 5, 0, 5] }
back_forward_pressed = { image = "images/controls/toolbar-segments-pressed.png", slice = [0, 5, 0, 5] }
back_forward_inactive = { image = "images/controls/toolbar-segments-inactive.png", slice = [0, 5, 0, 5] }
separator = { image = "images/controls/toolbar-segments-separator.png" }  # the line between the halves
separator_width = 1
separator_inset = [1, 2]      # from the capsule's top and bottom to the line's ends
back_glyph = "images/app_store/back.png"          # the arrows; `arrow_color` draws them instead
back_glyph_disabled = "images/app_store/back-disabled.png"
forward_glyph = "images/app_store/forward.png"
forward_glyph_disabled = "images/app_store/forward-disabled.png"
arrow_color = "#2d2d2d"

show_all_size = [52, 22]      # Show All, in the same capsule unless given its own fills
show_all = { image = "images/controls/toolbar-segments.png", slice = [0, 5, 0, 5] }
show_all_pressed = { image = "images/controls/toolbar-segments-pressed.png", slice = [0, 5, 0, 5] }
show_all_inactive = { image = "images/controls/toolbar-segments-inactive.png", slice = [0, 5, 0, 5] }
show_all_text_color = "#000000"

search_field_size = [148, 23]
search_field = { image = "images/controls/toolbar-search-field.png", slice = [0, 11, 0, 11] }
search_icon = "images/app_store/search.png"      # the magnifier; without it one is drawn
search_text_color = "#000000"
# The ring round the field while it has the keyboard: its strength for each
# half point from the outside in, and how far outside the field it starts.
focus_ring = [0.16, 0.30, 0.44, 0.55, 0.65, 0.60, 0.45, 0.31, 0.18]
focus_ring_outside = 1.5
focus_color = "#4080c0"        # the ring's colour, there and in the General pane; the palette's highlight if left out
```

What a search finds is listed under the field in a small window of its own. Up and Down in the field move through it, and Return or a click opens the pane. Without this table the list takes the toolkit's colours:

```toml
[settings.search_results]
row_height = 20
text_inset = 6
text_top = 1
extra_width = 30        # what the list is wider than its longest name; it's never narrower than the field
screen_margin = 100     # what it leaves of the screen's height at most
font_size = 12
opacity = 0.9
background = "#ffffff"
text_color = "#000000"
selection = "#3875d7"
selected_text_color = "#ffffff"
```

Its shadow is the menus' (`[menu] shadow`).

The General pane has a few pictures and colours of its own. Without a picture it draws a plain one, and a highlight colour that is left out has no swatch in the menu:

```toml
[settings.general]
appearance_blue = "images/settings/appearance-blue.png"          # 24 by 12, in the Appearance menu
appearance_graphite = "images/settings/appearance-graphite.png"
divider = "images/settings/divider.png"                          # between the sections, drawn 594 by 2
pop_up = { image = "images/controls/popup-button.png", slice = [5, 16, 7, 8] }  # arrows and all; [controls.popup_button] if left out
pop_up_pressed = { image = "images/controls/popup-button-pressed.png", slice = [5, 16, 7, 8] }
pop_up_disabled = { image = "images/controls/popup-button-disabled.png", slice = [5, 16, 7, 8] }
help_button = "images/controls/help-button.png"                  # 21 by 22, the question mark
help_button_pressed = "images/controls/help-button-pressed.png"
help_button_inactive = "images/controls/help-button-inactive.png"
swatch_frame = "#00000066"      # the line around a highlight colour

[settings.general.highlight_colors]
graphite = "#d0d4da"
silver = "#d0d0d0"
blue = "#b8d4f0"
gold = "#f0e090"
red = "#f0b8a0"
orange = "#f4d498"
green = "#c8eca0"
purple = "#e4c8f0"
other = "#909090"
```

The Displays pane's picture of the display itself. The Theme Installer writes
these from the installer's `Displays/Overrides/Icons.plist`, mirroring the
fallback chain IOKit walks for the display's `display-icon` property
(docs/re/RE_SPEC_DisplaysPane.md §10): the pane reads the screen's EDID
manufacturer and product ids and takes `picture_products`"vendor:product",
else `picture_vendors`"vendor", else `picture`. Without the table (a theme
imported before it existed) the picture's reserve stays empty; on the
built-in Retina panels the original hides the picture and so does the pane:

```toml
[settings.display]
picture = "images/display-picture-public.generic-lcd.png"   # the global fallback, drawn picture_size square
picture_size = 226                                          # Display.nib's _displayImage frame
picture_vendors = { "610" = "images/display-picture-com.apple.cinema-display.png" }
picture_products = { "610:9226" = "images/display-picture-com.apple.led-cinema-display-27.png" }

# The sizes of a high-density screen, from the most space to the largest text;
# without the pictures the pane lists the sizes. Each is drawn 50 x 50.
resolution_pictures = ["images/size-1.png", "images/size-2.png", "images/size-3.png", "images/size-4.png", "images/size-5.png"]
resolution_selected = "images/size-selected.png"            # drawn behind the chosen one
resolution_hover = "images/size-hover.png"                  # drawn behind the one pointed at
resolution_line_right = "images/size-line.png"              # the line between "Larger Text" and "More Space"

# The map of the screens in the Arrangement tab; each is optional.
arrangement_background = "#ffffff80"
arrangement_border = "#bfbfbf"
arrangement_screen = "#6090c0"
arrangement_line = "#000000"                                # around each screen
arrangement_held = "#e03020"                                # two lines inside the screen being dragged
arrangement_menu_bar = "#ffffff"
arrangement_menu_bar_held = "#a0c8f0"
```

The Notifications pane:

```toml
[settings.notifications]
quiet_icon = "images/settings/notifications-quiet.png"                 # 32 by 32, Do Not Disturb in the list; the icon theme's if left out
quiet_sample = "images/settings/notifications-quiet-sample.png"        # 103 by 61, beside its settings
quiet_sample_text_color = "#6080b0"                                    # "Do Not Disturb" on it
style_none = "images/settings/notifications-style-none.png"            # 92 by 61, the three alert styles
style_banner = "images/settings/notifications-style-banner.png"
style_alert = "images/settings/notifications-style-alert.png"
style_mark = { image = "images/settings/notifications-style-mark.png", slice = [0, 10, 0, 10] }  # 20 high, behind the chosen one's name
style_mark_text_color = "#ffffff"
style_mark_text_shadow = "#505050"
group_text_color = "#708090"        # the list's headings, and the line above each
group_line_color = "#d0d0d0"
summary_text_color = "#a0a0a0"      # "Badges, Sounds, Banners" under a program
# The chosen row, top to bottom: a line, a lighter row, the two ends of a gradient and a last row; or a line and
# the gradient. The toolkit's own if left out.
selected_row = ["#5090d0", "#70b0e8", "#68a8e0", "#3080d0", "#3070c0"]
selected_row_inactive = ["#b8c4d8", "#c0c8d8", "#98a8c8"]
selected_row_text_shadow = "#00000050"
list_frame = ["#909090", "#c0c0c0"]     # the list's upper edge, and its other three
detail_box = { image = "images/controls/group-box.png", slice = [12, 12, 12, 12] }  # its frame has 3 empty points at the sides, 2 above, 4 below
time_field_edge = ["#0000002c", "#0000001e", "#00000005", "#ffffff60"]  # over the field: its first and second line, sides and last line
stepper = "images/controls/stepper.png"  # 19 by 27, the arrows beside a time
stepper_pressed_up = "images/controls/stepper-pressed-up.png"
stepper_pressed_down = "images/controls/stepper-pressed-down.png"
```

Without the pictures, plain ones are drawn; without the colours, the palette's are used.

A half of the pair that has nowhere to go is greyed and can't be pressed, and its arrow is the theme's `_disabled` picture. While the window isn't the active one the capsule is `back_forward_inactive` and both arrows are greyed. Show All stays black on the overview too, as OS X draws it: pressing it there does nothing. The word in the search field while it is empty follows the magnifier. The window opens with the field holding the keyboard and its rim lit, as System Preferences does; `focus_color` is that rim's colour, else the palette's highlight.

How the window goes from one page to the next is up to `[animation.settings_page]`:

```toml
[animation.settings_page]
kind = "resize"     # "resize" or "none"
duration_ms = 200   # for a change of 150 points in height
curve = "quad"      # "quad" or "sine", both slow at the two ends
```

Or OS X's own timing for this window, `factor * max(shortest_ms, growth_ms * ln(points * growth_per_point + 1))`, instead of `duration_ms`:

```toml
[animation.settings_page]
kind = "resize"
growth_ms = 80
growth_per_point = 0.25
shortest_ms = 250
factor = 0.777
curve = "sine"
```

With "resize", the window grows or shrinks to the new page's height while the page it leaves fades out over it. With `duration_ms`, the time grows in proportion to the change in height, and between pages of the same height there is only the fade, over half of `duration_ms`. With `growth_ms`, it grows with the logarithm of the change, as in System Preferences, and the fade always takes as long as the resize would. Sea Lion uses the second: 194 ms for a small change, 227 ms for 150 points. Without the table, the window takes the new page's height at once.

## Theme Installer

The Theme Installer's window (`src/apps/theme-installer/`) has a column of steps on the left and the current step's page on the right. Go Back and Continue sit along the bottom and are drawn from `[dialog]`. Its fonts are `[fonts].theme_installer_heading` (each page's heading) and `theme_installer_text` (everything else).

After an update that gives a look something only a new import can bring, the Theme Installer opens once at login in a small window of its own. It lists what's new, one line each, with Later and Import Again, in the same background, fonts and buttons.

```toml
[theme_installer]
width = 640                     # the window's size
height = 500
news_width = 520                # the small window that offers a new import of a look: its width (its height follows its text),
news_icon_size = 64             # the installer's picture in it (drop_well_picture),
news_item_gap = 4               # and the gap between the features it lists
background = { color = "#efefef" }
sidebar_width = 180             # the column of steps
sidebar = { color = "#e4e4e4" }
sidebar_line_color = "#d0d0d0"  # the line between the column and the page
steps_top = 36                  # where the first step sits, and how far apart the steps are
step_pitch = 30
step_inset = 22
step_marker_size = 10           # the dot before each step, and the gap after it
step_marker_gap = 10
step_text_color = "#7a7a7a"
step_current_text_color = "#202020"
step_marker_waiting = { color = "#00000000", radius = 5, border = { color = "#a8a8a8", width = 1 } }
step_marker_current = { color = "#3a6ea5", radius = 5 }
step_marker_done = { color = "#9a9a9a", radius = 5 }
content_margin = 22             # around the page
heading_height = 40
text_color = "#202020"
secondary_text_color = "#707070"
pane = { color = "#ffffff", radius = 4, border = { color = "#cccccc", width = 1 } }   # the box a page's text sits in
pane_padding = 18
paragraph_gap = 12
note = { color = "#fff6d6", radius = 4 }   # what's still missing before an import can start
drop_well = { color = "#f7f7f7", radius = 10, border = { color = "#b4b4b4", width = 2 } }
drop_well_ready = { color = "#eef3fa", radius = 10, border = { color = "#3a6ea5", width = 2 } }   # while something is held over it, or chosen
drop_well_height = 220
drop_well_icon_size = 64
drop_well_picture = "images/installer-disc.svg"   # the installer's picture in the well, a file in the theme
progress_height = 8
progress_track = { color = "#e2e2e2", radius = 4 }
progress_fill = { color = "#3a6ea5", radius = 4 }
stage_pitch = 24                # the rows of the import's stages
stage_waiting_color = "#a0a0a0"
stage_running_color = "#3a6ea5"
stage_done_color = "#3a8a3a"
stage_failed_color = "#c03030"
summary_mark_size = 44          # the large mark on the last page
button_bar_height = 56
disabled_button_opacity = 0.45  # how faint a button is when it can't be pressed
```

## About This Computer

This is the window that tells you what the computer is (`src/apps/about/`). The classic layout shows a picture or a heading, one line about the system, a button, rows of a label and a fact, a second button, and some closing lines. `layout = "tabs"` is the later Yosemite-Catalina design. `layout = "mavericks"` is OS X 10.9's About This Mac: the reference's silver Cinema Display, six text-only toolbar pages, and a separate height for each page, measured from System Information.app's nibs. The config's `[about]` decides the rows, the words, and whether a button with nothing to do is kept (`docs/configuration.md`).

```toml
[fonts]
about_heading = { family = "DejaVu Sans", size = 24, bold = true }   # the heading, when there's no picture
about_version = { family = "DejaVu Sans", size = 12 }                # the line under it
about_label   = { family = "DejaVu Sans", size = 12, bold = true }   # a row's label
about_value   = { family = "DejaVu Sans", size = 12 }                # a row's fact
about_button  = { family = "DejaVu Sans", size = 11 }
about_footer  = { family = "DejaVu Sans", size = 11 }                # the closing lines

[about]
layout = "tabs"                  # "tabs" (Yosemite-Catalina), "mavericks" (10.9), or classic
width = 380
height = 354                     # optional; used when layout = "tabs"
background = "#f4f4f4"
toolbar_bg = "#ececec"           # optional; tabbed toolbar background
separator_color = "#c8c8c8"      # optional; tabbed toolbar/card separator
tab_bg = "#e0e0e0"               # optional; segmented control background
tab_active_bg = "#ffffff"        # optional; active segment background
tab_border = "#bdbdbd"           # optional; segmented control border
tab_text_color = "#505050"       # optional; inactive segment text
tab_active_text_color = "#202020" # optional; active segment text
circle_border = "#ffffff"        # optional; ring around the overview badge
card_bg = "#eaeaea"              # optional; Storage / Support / Service card fill
accent_color = "#2478d8"         # optional; storage bar / display accent
text_color = "#202020"
version_color = "#707070"        # optional; text_color if left out
footer_color = "#707070"         # optional; text_color if left out
# Optional: a picture at the top, centred. Without one, the config's heading
# goes there instead, with its box starting at heading_top.
picture = "images/about.png"
picture_size = [214, 124]
picture_top = 29
heading_top = 28
# Where the boxes start, counting from the window's top: the line about the
# system, the first button, the first row.
version_top = 66
update_button_top = 98
rows_top = 150
# Each row starts row_pitch after the one before and is row_height tall.
# The labels end in one column and the facts start row_gap after it. Both
# columns together sit in the middle of the window. A fact that would come
# closer than side_margin to the window's side is cut short.
row_pitch = 24
row_height = 16
row_gap = 8
side_margin = 24
# The gaps from the last row's end to the second button, from that button
# (or the last row, if there's no button) to the closing lines, between
# closing lines, and from the last line's end to the window's.
more_button_gap = 18
footer_gap = 18
footer_pitch = 16
bottom_gap = 18
# The buttons work like in [dialog]: fills, a height, the least width and
# the room beside the words. Optionally, the row the words sit on.
button_height = 28
button_width = 120
button_padding = 16
button = { color = "#ffffff", radius = 4, border = { color = "#b0b0b0", width = 1 } }
button_pressed = { color = "#e0e0e0", radius = 4, border = { color = "#b0b0b0", width = 1 } }
button_disabled = { color = "#f4f4f4", radius = 4, border = { color = "#d0d0d0", width = 1 } }
button_disabled_text_color = "#a0a0a0"
button_text_baseline_row = 16
```

The second About panel borrows every key of the classic layout:

```toml
[about_classic] # any key of [about]
layout = "plain"
```

If the first button is left out (the config has nothing for it to start and doesn't keep idle buttons), the rows start at `update_button_top`.

```toml
[about]                          # these are for layout = "mavericks", all optional
display_picture = "images/about-display.png"   # Displays: the display itself
generic_display_picture = "images/about-generic-display.png"   # one it has no picture of
disk_picture = "images/about-disk.png"   # Storage
resources_picture = "images/about-resources.png"   # Support
service_picture = "images/about-service.png"   # Service
applecare_picture = "images/about-applecare.png"   # Service, the cover
link_arrow_right = "images/about-arrow-right.png"   # the arrow in a link button
link_arrow_right_selected = "images/about-arrow-right-selected.png"   # while it's pressed
link_arrow_left = "images/about-arrow-left.png"
link_arrow_left_selected = "images/about-arrow-left-selected.png"
toolbar_height = 20   # the row of page names
toolbar_left_margin = 8
toolbar = { gradient = ["#d2d2d2", "#bdbdbd"] }   # continues the title bar's fill
toolbar_inactive = { gradient = ["#eeeeee", "#e5e5e5"] }   # while the window isn't the active one
toolbar_border_color = "#6a6a6a"
toolbar_border_color_inactive = "#a6a6a6"
tab_selected_top = "#c4c4c4"   # the same without a picture
tab_selected_bottom = "#bababa"
tab_selected_inactive_top = "#e2e2e2"
tab_selected_inactive_bottom = "#dcdcdc"
tab_selected_border = "#a6a6a6"
tab_well_edge_end = "#00000000"   # the drawn well: its outermost columns at both ends...
tab_well_edge_mid = "#303030b0"   # ...and halfway down
tab_well_edge_mid_inactive = "#30303058"
tab_well_inner_end = "#00000000"   # the columns beside them
tab_well_inner_mid = "#30303060"
tab_well_inner_mid_inactive = "#30303030"
tab_well_middle_end = "#50505000"   # and the rest
tab_well_middle_mid = "#60606060"
tab_well_middle_mid_inactive = "#60606030"
tab_selected = { image = "images/about-tab-selected.png", slice = [7, 7, 7, 7] }   # the well of the page shown, for themes without tab_well_*
tab_label_shadow_color = "#00000066"
tab_label_color = "#000000"
tab_label_emboss_color = "#ffffff66"   # one pixel under the letters
tab_label_pressed_color = "#ffffff"   # optional: the letters of the tab held down
tab_label_left = 5        # optional: where a tab's letters begin (left out: in the middle)
tab_well_height = 18      # optional: how tall the drawn well is (left out: the whole toolbar)
memory_badge_top = "#299bcc"   # the capacity's badge
memory_badge_bottom = "#1a6180"
memory_badge_border = "#ffffffe6"
memory_badge_text = "#ffffff"
memory_slot_fill = "#919191"   # a memory slot in use
memory_slot_text = "#ffffff"
memory_slot_empty_fill = "#ffffff"   # a free one
memory_slot_empty_border = "#919191"
memory_slot_empty_text = "#aaaaaa"
link_hover_background = "#d3d3d3"   # a link button under the pointer
link_pressed_background = "#808080"
link_pressed_text = "#ffffff"
link_disabled_text = "#808080"
large_button_height = 32   # Displays' and Storage's buttons
large_button_text_baseline_row = 19
large_button = { image = "images/controls/button.png", slice = [12, 20, 8, 20] }
large_button_pressed = { image = "images/controls/button-pressed.png", slice = [12, 20, 8, 20] }
large_button_disabled = { image = "images/controls/button-disabled.png", slice = [12, 20, 8, 20] }
mini_button_height = 20   # the smallest ones
mini_button_text_baseline_row = 14
mini_button = { image = "images/controls/button-box.png", slice = [5, 20, 5, 20] }
mini_button_pressed = { image = "images/controls/button-pressed-box.png", slice = [5, 20, 5, 20] }
mini_button_disabled = { image = "images/controls/button-disabled-box.png", slice = [5, 20, 5, 20] }
```

For `layout = "mavericks"`, `width` is 586 and the page heights are 290, 387, 310 and 372 pixels; Storage is as high as its disks need, 494 at most; Memory's height is computed from the slot count as `167 + 58 × rows` (1 row for 1–2 slots, 2 for 4, 3 for 6, 4 for 8 or 12), as `SPInfoMemoryView` does. `toolbar_height` is 21; `toolbar`, `toolbar_inactive` and their border colours continue the compositor's title bar, so the desktop config should list `darwinism-about` in `joined_tool_bar_apps`. The toolbar's gradient runs on from the last colour of the title bar's fill (`background_joined_for` in window-frame.md) to the lowest grey of 10.9.5's bar (docs/re/RE_SPEC_Mavericks_Chrome.md §7). `toolbar_border_light_color` and `toolbar_border_light_color_inactive` are optional and draw a light row above the border. `toolbar_left_margin` is the room before the first tab, and `tab_label_baseline` the toolbar's row the tabs' letters stand on (centred if left out). The chosen toolbar page's well is drawn by `ToolbarWellItem` (src/apps/about/wellitem.hpp) from the `tab_well_*` colour keys — Sea Lion's values are CoreUI 10.9.5's own: the `ToolbarItemWell` widget is **procedural** (verified by decompiling `CUIArtFileRenderer::DrawToolbarItemWell` @0x3df32, RE_SPEC U2b — no `ArtFile.bin` rendition exists): five full-height strips, 1pt edge columns, 1pt inner columns and a middle fill that stretches, each a vertical gradient with stops at 0, 0.5 and 1 that is clear at the top and bottom and darkest halfway down; `tab_well_edge_mid` `#303030b0` / `tab_well_edge_mid_inactive` `#30303058`, `tab_well_inner_mid` `#30303060` / `tab_well_inner_mid_inactive` `#30303030`, `tab_well_middle_mid` `#60606060` / `tab_well_middle_mid_inactive` `#60606030` over `tab_well_middle_end` `#50505000`, with `tab_well_edge_end`/`tab_well_inner_end` `#00000000` — the inactive window's ramps carry exactly half the alpha, and the right-hand strips sit one point further in when the display scale is above 1. Themes without the `tab_well_*` keys (plain, or imported before revision 17) fall back to the `tab_selected` fill — Sea Lion sets it to `{ image = "images/about-tab-selected.png", slice = [7, 7, 7, 7] }`, the nine-part selection well (HIToolbox resource pxm# 5470 `ToolbarSelectionWell`, extracted from `Extras2.rsrc` by the theme installer; `slice` is top, right, bottom, left as in every fill), AppKit's art for windows that do **not** take the Leopard path (HUD or custom drawing) — then to the colour keys `tab_selected_top`, `tab_selected_bottom`, `tab_selected_inactive_top`, `tab_selected_inactive_bottom`, `tab_selected_border`, with `tab_label_shadow_color` for the pressed label's text shadow (AppKit draws no pressed background — `_highlightColorForCell:` returns nil — only a CGStyle shadow on the label text, RE_SPEC U5). Verified against AppKit 10.9.5 disassembly (RE_SPEC U2b): this window (styleMask 0x1007, plain NSWindow) always takes AppKit's Leopard path, which draws the well with CoreUI's `ToolbarItemWell` widget at state `normal`/`inactive`. `background` is `#f7f7f7`, as in the reference Overview. `picture` is the 248×248 silver Cinema Display from `com.apple.cinema-display.icns`, with `display_picture` (Apple displays), `generic_display_picture` (other displays), `disk_picture` (the internal-disk artwork from `IOStorageFamily.kext/Contents/Resources/Internal.icns` — `SPInfoDiskPartition image`'s `IOMediaIcon` source, RE_SPEC "Storage drive icon"), `resources_picture` (Support's silver Apple, from System Information's `MacOSX.png`), `service_picture` (Service's utilities folder) and `applecare_picture` for the other pages, plus `link_arrow_right`, `link_arrow_left` and their `_selected` variants for the link buttons' arrows. Overview uses `button*`; Displays and Storage use `large_button*` and `large_button_height`; Memory, Support and Service use the QML `LinkButton`, which draws SPInfoLinkButton's own hover bezel and arrow; its colors are the looks keys `link_hover_background` (`#d3d3d3`), `link_pressed_background` (`#808080`), `link_pressed_text` (`#ffffff`) and `link_disabled_text` (`#808080`). Memory's blue capacity badge uses `memory_badge_top` (`#299bcc`), `memory_badge_bottom` (`#1a6180`), `memory_badge_border` (`#ffffffe6`) and `memory_badge_text` (`#ffffff`), and its slot tiles use `memory_slot_fill` (`#919191`), `memory_slot_text` (`#ffffff`), `memory_slot_empty_fill` (`#ffffff`), `memory_slot_empty_border` (`#919191`) and `memory_slot_empty_text` (`#aaaaaa`). The Storage page follows System Information's `SPInfoDiskCell`/`SPInfoPartitionCell`/`SPInfoCapacityBarView`: the disk title uses the `disk_size*` word formats (fusion > onboard flash > RAID > solid state > plain — SPInfoDisk displayName's verified order, binary @0x100009696 — with the size through the adaptive ~3-significant-digit file-size formatter, flags 0x440000; `ext_*` for external disks, the protocol choosing the `*_type*` variant), the capacity field the `free_out_of` word, and the capacity bar is the six-category segmented bar whose segment colours are the looks keys `storage_audio_color` (`#6e9ed4`), `storage_movies_color` (`#a25fa5`), `storage_photos_color` (`#f58f62`), `storage_apps_color` (`#89d263`), `storage_backups_color` (`#d281c3`) and `storage_other_color` (`#e7d741`), over the verified SPInfoCapacityBarView drawRect: recipe (binary @0x10000aeb7): a white-0.9 rounded track (`storage_track_color`, #e6e6e6), a black-0.25 inset underlay that clips the segments, the free portion's opaque white-0.8→0.95 gloss (`storage_bar_free_top_color`/`storage_bar_free_bottom_color`) with a black-0.05 boundary line, white-0.2 and black-0.025 inner lines, a 5pt black-0.33 top inner shadow, 2pt black-0.2 right and 3pt black-0.33 left edge shades, and 1pt black-0.33 top/bottom plus black-0.2 left/right border lines; the disk cell itself fills white 0.95 (`storage_disk_cell_background`, #f4f4f4 once converted from the calibrated space, SPInfoDiskCell drawRect: @0x10000add8); the partition cell's group box is the fill `group_box`, or without it drawn with `storage_box_fill` (`#00000009`) and `storage_box_line_color` (`#0000001e`), the lines under and at the right of the list `storage_line_color` (`#bebebe`), and the legend swatches, names (`audio`, `movies`, `photos`, `apps`, `backups`, `other` words) and sizes follow the same colours, each 10×10 swatch carrying a black-50% hairline border (`storage_swatch_border_color`, `#00000080`; SPInfoCapacityBarLabel drawRect: @0x10000b9fd strokes the 0.5pt-inset bounds at line width 0.5 with black at alpha 0.5 — QML's integer inside border approximates the hairline). The old `storage_used_color`/`storage_free_color` two-colour bar is replaced. Per-category usage bytes come from an asynchronous Linux walk of each shown volume (`Machine::startStorageScan`, RE_SPEC U6) that starts when the Storage tab appears — the verified `startProfiler:` → `DiskScanCompleted` flow — classifying by extension, `*.app` bundles/AppImages and backup/snapshot directories ([INFERRED] mapping of the Spotlight UTI categories); the spinner (`storage_spinner_picture`) shows while it runs, and Other is the verified used − sum remainder. The Disk Utility… button stays enabled as in 10.9.5 (verified: the binary never disables it) and starts the optional `storage_command` when the config sets one. Overview's `button*` buttons are 28 rows as `SPInfoSystemView.nib` gives their frames (RE_SPEC U7.1), `button_text_baseline_row` following the 27-row art stretched by one. The tab labels take `tab_label_color` (Sea Lion `#3e3e3e`) with a light emboss `tab_label_emboss_color` (`#ffffff8c`) one pixel under the glyphs, as 10.9.5 draws them (RE_SPEC U7.3; the values follow the window title's verified chain — docs/re/RE_SPEC_Mavericks_Chrome.md §§3,5; that the tab labels match the title exactly is [INFERRED] from the 10.9.5 appearance) — themes without these keys keep the table's text colour and draw no emboss. The Overview `picture` is drawn with `fit = "contain"` — aspect kept, scaled up or down, centred — as the nib's image cell scales it (`NSImageScaleProportionallyUpOrDown`, `NSImageAlignCenter`; RE_SPEC U7.2), not stretched.

Overview's rows share the nib's 263-pixel field at `x = 306`: the label is left-aligned and its value follows 8 pixels after that label's own width, not in a fixed right-aligned column. About's heading, labels, values and buttons use `Lucida Grande`, whose glyph metrics match the reference (the classic panel's nib archives that family explicitly; the hidden `.LucidaGrandeUI` "System Font" face is about 1 % narrower, not wider). Sea Lion's `window_title` is 13-pixel regular `.Lucida Grande UI` — the hidden system face AppKit's meta-font chain selects for titles (verified, docs/re/RE_SPEC_Mavericks_Chrome.md §4) — and 11-pixel on utility windows via `window_title_utility`.

Sea Lion also has an `[about_classic]` table with the same keys as the classic `[about]` layout. `darwinism-about --classic` uses it together with the config's `[about_classic]`; this is the original OS X logo panel, which loginwindow's `AboutThisMac.nib` shows from the Apple menu (verified against the 10.9.5 artifact: OS X logo image, version field, Processor/Memory/Startup Disk rows, More Info… and Software Update… buttons), independent of the Mavericks window in `[about]`. Its app id is `darwinism-about-classic`, which stays out of `joined_tool_bar_apps` because the classic panel has no toolbar. Both ids have `apps.names` entries, so the panel, Dock and program switcher call them About This Mac without desktop entries that would add them to the app grid or search.

## System Information

System Information (`src/apps/system-information/`) keeps its report context menu's Aqua rendering app-local. The theme's `[system_information]` table names the menu background picture:

```toml
[system_information]
menu_background = "images/menu-allround.png"
```

`menu_background` is CoreUI's menu-allround facet (image 0943), extracted from `ArtFile.bin`/`ArtFile200.bin` by the Theme Installer at both densities; the app resolves it against the theme's directory. No Apple file is kept in the repository. When the key is absent or the picture does not load, the app logs a warning and paints a procedural fallback in the recovered interior colour (#F7F7F7 at alpha 251) with the artifact's rounded corners, so the menu works before any theme is installed. The menu's metrics, selection gradient and separator are recovered constants in `menu_style.cpp`, not theme keys.

## Music

The look of iTunes 11's window, as the theme installer takes it from OS X. The present music program (`src/apps/darwin-apps/itunes/`) doesn't read `[music]` and draws the same parts itself, so changing it has no effect yet.

```toml
[music.top_bar]   # the bar with the buttons, the display and the search
height = 61
fill = { gradient = ["#d1d1d1", "#c5c5c5"] }
fill_inactive = { gradient = ["#eeeeee", "#e0e0e0"] }
line_color = "#7b7b7b"
line_color_inactive = "#a6a6a6"
inset = 20   # from the window's edges
transport_spacing = 11   # between the buttons
volume_gap = 20   # from them to the slider
volume_width = 100

[music.top_bar.volume_slider]
track = "images/music/volume-track.png"
track_slice = [0, 7, 0, 7]
fill = "images/music/volume-fill.png"
thumb = "images/music/volume-knob.png"
thumb_pressed = "images/music/volume-knob-pressed.png"

[music.top_bar.pictures]   # previous, next, play, pause
previous = { normal = "images/music/previous.png", pressed = "images/music/previous-pressed.png", disabled = "images/music/previous-disabled.png" }
next = { normal = "images/music/next.png", pressed = "images/music/next-pressed.png", disabled = "images/music/next-disabled.png" }
play = { normal = "images/music/play.png", pressed = "images/music/play-pressed.png", disabled = "images/music/play-disabled.png" }
pause = { normal = "images/music/pause.png", pressed = "images/music/pause-pressed.png", disabled = "images/music/pause-disabled.png" }

[music.search_field]
width = 167
height = 23
fill = { image = "images/controls/toolbar-search-field.png", slice = [0, 11, 0, 11] }

[music.display]   # the panel in its middle: what plays
width = 440
height = 60
fill = { image = "images/music/lcd.png", slice = [8, 8, 8, 8] }
cover_inset = 12
cover_top = 8
cover_size = 44
text_top = 7   # the title's row
title_color = "#262626"
artist_color = "#424242"
idle_color = "#6e6e6e"   # with nothing playing
time_color = "#424242"
scrubber_height = 21   # the row with the scrubber
scrubber_bottom = 6
line_height = 21
line_fill = { image = "images/music/scrubber-track.png", slice = [0, 5, 0, 5] }   # the scrubber's track
line_played_fill = { image = "images/music/scrubber-played.png", slice = [0, 0, 0, 5] }   # what has played of it
knob = "images/music/scrubber-knob.png"
queue_glyph = { normal = "images/music/up-next.png", pressed = "images/music/up-next-pressed.png", open = "images/music/up-next-pressed.png" }   # the button of what plays next
queue_button_width = 18
queue_button_height = 23
queue_button_inset = 23
queue_button_fill = { color = "#00000000" }
queue_button_open_fill = { color = "#00000000" }

[music.sidebar]   # the sources
fill = { gradient = ["#eaedf2", "#d3d9e0"] }
edge_color = "#cccccc"
row_height = 24
row_inset = 0   # the selection's distance from the sides
text_inset = 20
heading_text_inset = 8
heading_color = "#707e8c"
heading_capitals = true   # headings in capitals
text_color = "#000000"
selected_fill = { image = "images/music/selection.png", slice = [2, 0, 2, 0] }
selected_fill_inactive = { image = "images/music/selection-inactive.png", slice = [2, 0, 2, 0] }
selected_text_color = "#ffffff"

[music.song_list]
header_height = 22
header_fill = { gradient = ["#c4c4c4", "#dedede", "#efefef"], positions = [0, 0.05, 1] }
header_fill_inactive = { gradient = ["#c0c0c0", "#e3e3e3", "#eeeeee"], positions = [0, 0.05, 1] }
header_line_color = "#d9d9d9"
header_separator_color = "#d0d0d0"
header_text_color = "#626262"
row_height = 22
row_color = "#f1f4f7"
row_alternate_color = "#fafafa"
text_color = "#000000"
quiet_text_color = "#000000"   # the columns after the name
playing_fill = { image = "images/music/selection.png", slice = [2, 0, 2, 0] }
playing_fill_inactive = { image = "images/music/selection-inactive.png", slice = [2, 0, 2, 0] }
playing_text_color = "#ffffff"

[music.tabs]   # Songs, Albums, Artists...
height = 30
tab_height = 17
padding = 10
spacing = 9
centered = true   # else they start at the left
bar_fill = { gradient = ["#e3e2e1", "#faf9f8", "#f2f2f2"], positions = [0, 0.1, 1] }
line_color = "#979797"
text_color = "#4a4a4a"
selected_fill = { gradient = ["#d2d0cf", "#e4e3e2"], radius = 8, border = { color = "#b5b4b4", width = 1 } }
selected_text_color = "#4a4a4a"

[music.status_bar]
height = 24
fill = { gradient = ["#e1e1e1", "#c7c7c7"] }
fill_inactive = { gradient = ["#f8f8f8", "#e2e2e2"] }
line_color = "#7b7b7b"
text_color = "#000000"
```

## App Store

The App Store (`src/apps/app-store/`) has a toolbar along the top: ◀ ▶ on the left, its tabs in the middle (Featured, Installed and Updates), and a search field on the right. Under it is the page that's showing. Featured is a grid of tiles: an app's icon, name and category, and a small button. An app's own page has its icon and a larger button on the left, its name, description and what's new in the middle, an Information column on the right, and its screenshots below. Installed and Updates list apps one row each.

The button goes from GET to INSTALL (`button_confirm`) when pressed once. While the app downloads, the button turns into a bar. Then it reads OPEN, or UPDATE when a newer version is out.

```toml
[fonts]
app_store_tab     = { family = "DejaVu Sans", size = 12 }               # the toolbar's tabs and Back
app_store_heading = { family = "DejaVu Sans", size = 15 }               # a heading over part of a page
app_store_title   = { family = "DejaVu Sans", size = 22 }               # the app's name on its page
app_store_name    = { family = "DejaVu Sans", size = 13 }               # an app's name in a tile or row
app_store_text    = { family = "DejaVu Sans", size = 12 }               # descriptions, messages
app_store_small   = { family = "DejaVu Sans", size = 11 }               # categories, versions, Information
app_store_button  = { family = "DejaVu Sans", size = 10, bold = true }  # GET, OPEN and the like

[app_store]
layout = "toolbar"                   # optional: "toolbar" (default) or "sidebar" (Mojave)
width = 960                          # the window's size when it opens
height = 660
background = "#ffffff"
sidebar_bg = "#ececefb8"             # optional: sidebar fill for layout = "sidebar"
sidebar_border = "#dcdcdc"           # optional: sidebar divider line
sidebar_selection = "#00000016"      # optional: active sidebar row highlight
card_bg = "#f6f6f8"                  # optional: tile/card fill for layout = "sidebar"
card_border = "#dcdcdc"              # optional: tile/card border
accent_color = "#0a60ff"             # optional: accent colour for active controls
text_color = "#202020"
heading_color = "#202020"            # the headings over parts of a page
secondary_text_color = "#808080"     # categories, versions, the Information labels
failure_text_color = "#c03030"       # what went wrong with an install
separator_color = "#dcdcdc"          # the lines under headings and rows
side_margin = 24                     # room at the pages' edges and between their columns
# The toolbar: its height, fill and the line under it, while the window is
# the active one and while it isn't. If the desktop config joins the window's
# title bar to it (joined_tool_bar_apps, docs/configuration.md), start these
# fills where the title bar's `background_joined` fills end, so the two look
# like one piece. The tab that's showing gets the `tab_selected` fill behind
# it. The Updates tab shows how many updates there are in a `badge`.
toolbar_height = 48
toolbar = { color = "#ececec" }
toolbar_inactive = { color = "#f4f4f4" }
toolbar_border_color = "#c0c0c0"
toolbar_border_color_inactive = "#d4d4d4"
toolbar_margin = 12                  # from the window's sides to ◀ ▶ and to the search field
toolbar_controls_top = 12            # optional: from the bar's top to ◀ ▶ and the search field; centred if left out
# ◀ ▶: one capsule, cut in two halves; the pressed half takes
# back_forward_pressed, and both take back_forward_inactive while the window
# isn't the active one. A line (back_forward_separator, this wide) parts them.
# The arrows are pictures, and greyed ones for a half with nowhere to go;
# without pictures they're triangles in arrow_color.
back_forward_size = [56, 24]
back_forward = { color = "#ffffff", radius = 4, border = { color = "#b0b0b0", width = 1 } }
back_forward_pressed = { color = "#e0e0e0", radius = 4, border = { color = "#b0b0b0", width = 1 } }
back_forward_inactive = { color = "#f8f8f8", radius = 4, border = { color = "#d0d0d0", width = 1 } }
back_forward_separator = { color = "#b0b0b0" }
back_forward_separator_width = 1
back_forward_separator_inset = [1, 1]   # rows the line leaves free at the capsule's top and bottom
back_glyph = "images/app_store/back.png"                       # optional
back_glyph_disabled = "images/app_store/back-disabled.png"     # optional
forward_glyph = "images/app_store/forward.png"                 # optional
forward_glyph_disabled = "images/app_store/forward-disabled.png"  # optional
arrow_color = "#404040"
# The search field, with a magnifier picture at its left (optional).
search_field_size = [160, 24]
search_field = { color = "#ffffff", radius = 12, border = { color = "#b0b0b0", width = 1 } }
search_icon = "images/app_store/search.png"
search_text_color = "#202020"
# The tabs, side by side in the middle of the bar. A tab is its name, or,
# with pictures, an icon with the name under it, like the items of an OS X
# toolbar; then make the tabs about as tall as the bar.
tab_height = 26
tab_padding = 12                     # room beside a tab's words, or its icon if that is wider
tab_spacing = 4                      # optional: between two tabs
tab_text_color = "#505050"
tab_text_color_inactive = "#909090"  # optional: every tab's name while the window isn't the active one
tab_selected_text_color = "#000000"
tab_selected = { color = "#d4d4d4", radius = 4 }
tab_selected_inactive = { color = "#e4e4e4", radius = 4 }   # optional: tab_selected while the window isn't the active one
# Optional: the tabs' icons, and greyed ones for while the window isn't the
# active one. With them, the icon's top is tab_icon_top under the tab's top,
# and the name's baseline tab_label_baseline under it (just under the icon
# if left out).
featured_glyph = "images/app_store/featured.png"
featured_glyph_disabled = "images/app_store/featured-disabled.png"
installed_glyph = "images/app_store/installed.png"
installed_glyph_disabled = "images/app_store/installed-disabled.png"
updates_glyph = "images/app_store/updates.png"
updates_glyph_disabled = "images/app_store/updates-disabled.png"
tab_icon_top = 6
tab_label_baseline = 44
badge = { color = "#3a6ea5", radius = 8 }
badge_text_color = "#ffffff"
heading_height = 36                  # a heading, with its line at the bottom
# Featured's tiles, side by side as many as fit.
tile_width = 290
tile_height = 96
tile_icon_size = 64
# An app's page.
page_icon_size = 128
information_width = 200
screenshot_height = 340              # the most a screenshot is shown at
# The rows of Installed and Updates.
row_height = 76
row_icon_size = 48
# The buttons: the page's, and the smaller one of tiles and rows. INSTALL
# uses the `button_confirm` fills; the bar while it downloads is
# `progress_bar` on `progress_track`.
button_height = 24
small_button_height = 20
button_padding = 12                  # room beside the words
button = { color = "#ffffff", radius = 4, border = { color = "#b0b0b0", width = 1 } }
button_pressed = { color = "#e0e0e0", radius = 4, border = { color = "#b0b0b0", width = 1 } }
button_text_color = "#202020"
# Optional: UPDATE and UPDATE ALL, if they differ from the others (both keys).
button_update = { color = "#858784", radius = 3 }
button_update_pressed = { color = "#6a6c69", radius = 3 }
button_confirm = { color = "#3a8a3a", radius = 4 }
button_confirm_pressed = { color = "#2e6e2e", radius = 4 }
button_confirm_text_color = "#ffffff"
progress_track = { color = "#e4e4e4", radius = 4 }
progress_bar = { color = "#3a6ea5", radius = 4 }
star_filled = "images/app_store/star-filled.png"
star_hollow = "images/app_store/star-hollow.png"
download_glyph = "images/app_store/download.png"
checkmark_glyph = "images/app_store/checkmark.png"
category_badge = "images/app_store/category-badge.png"
```

Every key is optional. One your theme leaves out gets the value above, and a font it leaves out is `[fonts] interface`. The pictures are the exception: without them, the arrows are drawn as triangles and the search field has no magnifier.
