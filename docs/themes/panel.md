# Panel

The panel is the bar along one edge of the screen. The desktop config decides which edge and what it shows. Your theme decides how it looks.

```toml
[fonts]
panel = { family = "DejaVu Sans", size = 13 }

[panel]
height = 28                           # including the separator lines
background = { color = "#e8e8e8" }    # any fill
background_translucent = { color = "#ffffffc0" }   # optional: drawn instead while the menu bar is translucent
# Optional one-pixel lines along the panel's inner edge, the one facing the
# desktop. The first colour is the outermost line. The background fill
# covers the rest of the height.
separator = ["#b0b0b0"]
title_flash_ms = 100                  # optional: how long a menu's title is lit when one of its shortcuts is pressed
# Optional one-pixel lines along the panel's outer edge, the one at the
# screen's edge, drawn over the fill. The first colour is the outermost.
highlight = ["#ffffff80"]
highlight_translucent = ["#ffffff20"]   # optional: while the bar is translucent
text_color = "#202020"
app_name_bold = false                 # whether the active application's name is bold
title_emboss_color = "#ffffff66"      # optional: a light emboss one pixel under the
                                       # title glyphs, drawn behind the text (10.9.5's
                                       # engraved menu bar title; docs/re/RE_SPEC_Mavericks_Chrome.md §16)
item_spacing = 12                     # gap between neighbouring items
edge_padding = 10                     # gap between the screen edge and the first item
logo = "images/logo.png"              # optional picture for the "logo" item
logo_spacing = 8                      # optional: gap after the logo, if it should differ from item_spacing

[panel.clock_face]                    # optional: the clock while it's shown as an analog one
image = "images/clock.png"            # only its shape counts, like a status icon's; a plain ring without it
ring_size = 15                        # the ring's size
size = 22                             # the room it takes
hour_hand = [4, 1]                    # each hand's length and width
minute_hand = [5.5, 0.75]
center_shift = [0, 0]                 # where the hands meet, right of and below the face's middle
```

If the fill's opacity is below 1 (a translucent picture, say), the desktop shows through the panel.

## Status items

These are the small icons at the end of the panel: sound, network, battery and other programs' icons (see [panel items](../panel-items.md)). Everything here is optional.

```toml
[panel.status]
spacing = 12        # gap between neighbouring status items and after the clock; item_spacing without it
                    # (an open item's highlight reaches half of it past the item on each side)
text_gap = 4        # gap between an item's text and its icon
icon_size = 16      # the size icons from the icon theme are shown at

[panel.status.gaps]             # any names; optional: a different gap than `spacing` before the item showing this icon
"preferences-system-notifications" = 9

[panel.status.lit_overhangs]    # any names; optional: how far the highlight reaches left and right of the item showing this icon; without it, half of `spacing`
"preferences-system-notifications" = [2, 1]

[panel.status.icons]            # any names: your theme's own picture for an icon name
"audio-volume-high" = "images/status/volume-high.png"
"network-wireless-signal-good" = "images/status/wifi-3.png"

[panel.status.input_pictures]   # optional: pictures of the keyboard layouts, by XKB's names; shown in their own colours
"pl" = "images/input/pl.png"    # a variant without a picture has its layout's
"us(dvorak)" = "images/input/us-dvorak.png"
```

Without a picture the input menu shows the layout's letters.

A status item asks for its icon by the name Linux desktops use for it (freedesktop.org's icon naming, without the "-symbolic" ending). If this table has a picture for that name, it's shown at its own size. If not, you get the one-colour icon of that name from the icon theme (`[icons]`).

Either way, only the picture's shape counts. It's painted in `text_color`, and in `title_highlight_text_color` while the item's menu is open. So make the pictures here one-colour drawings on a clear background. That way, a status item this table doesn't know about still fits your theme.

The names the built-in items ask for: `audio-volume-muted`, `-low`, `-medium`, `-high`; `network-wired`, `network-offline`, `network-wireless-offline`, `network-wireless-signal-none`, `-weak`, `-ok`, `-good`, `-excellent`; `bluetooth-active`, `bluetooth-connected` (a device is connected; `bluetooth-active` without a picture for it), `bluetooth-disabled`; `system-users` (the user menu shown as an icon); `preferences-system-notifications-quiet` (Do Not Disturb is on; drawn in its own colours); `battery-level-0` to `battery-level-100` in tens, `battery-good-charging`, `battery-full-charged`, `battery-missing`.

## Leaving full screen

```toml
[panel]
full_screen_titles = true      # a full screen window's title bar comes down with the panel; false: only the panel does

[panel.leave_full_screen]       # optional: a button at the far end of the panel over a full-screen window
width = 39                      # the room it takes; the status items move over by as much
picture_left = 0
picture_top = 2
picture = "images/panel/leave.png"
hover_picture = "images/panel/leave-hover.png"
pressed_picture = "images/panel/leave-pressed.png"
```

## Blur

Background blur is configured by the desktop's `[blur]` table (see
`docs/configuration.md`). A theme can provide the same optional defaults:

```toml
[blur]
panel = false
dock = false
overlays = false   # also blur menus, Spotlight, volume display, notifications, folders and program switcher
panel_opacity = 1.0
dock_opacity = 1.0
method = "kawase"
iterations = 2
degrade = 3
offset = 1.7
saturation = 1.0
most_saturation = 3 # what the user's own setting can't go over
alpha_threshold = 0.5
```

User and desktop preferences take precedence. Opacity applies only to the
panel background and Dock shelf; foreground text and icons keep their opacity.

The Desktop pane exposes `panel.translucent_menu_bar` (default false). Turning
it off restores the original theme material at its original opacity and excludes
the menu bar from compositor blur. Existing transparency in the theme artwork
is retained. The Dock and the stored blur strength are unaffected.

The optional Dock & Menu Bar checkbox **Blur menu bar** (`blur.menu_bar`, off at
first) blurs the menu bar where `blur.panel` allows it, independently of
opacity. Changing blur alone does not change the menu bar's background opacity.

## Typeface note

The panel's text renders with Qt's native rasteriser and no hinting
(PanelTitle.qml), matching 10.9.5's unhinted rendering of Lucida Grande.
The family the [fonts] table names must be one Qt can match exactly: Sea
Lion's installer cuts the hidden .LucidaGrandeUI faces out of
LucidaGrande.ttc as standalone fonts whose family really is
".Lucida Grande UI" (docs/re/RE_SPEC_Mavericks_Chrome.md §16) — without
them Qt falls back to whatever other font claims a similar family.
