# Window frame

```toml
[window.titlebar]
height = 22
# Optional: compact title bar height for utility panel windows
# (NSPanel with NSUtilityWindowMask, e.g. the classic About This Mac).
# Falls back to `height` when left out or 0.
height_utility = 16
background          = { gradient = ["#ebebeb", "#d2d2d2"] }
background_inactive = { color = "#f6f6f6" }
# Optional, each falling back to the plain key if left out: the fill for
# utility panel windows (NSPanel with NSUtilityWindowMask), whose compact
# bar (height_utility) 10.9.5 draws from its own artwork.
background_utility          = { gradient = ["#f7f7f7", "#cfcfcf"] }
background_utility_inactive = { color = "#f0f0f0" }
# Optional thin lines under the bar, one pixel each, between the bar and the
# window's content. They add to the frame's height: a bar of 22 with one
# line takes 23 rows. The first colour is the lowest line. The bar's fill
# carries on behind them, so a translucent line tints the fill.
separator           = ["#00000040"]
separator_inactive  = ["#00000020"]
# Optional thin lines along the top of the bar, drawn over its first rows.
highlight           = ["#ffffff60"]
highlight_inactive  = ["#ffffff40"]
# Optional: those lines are one device pixel high, also on a dense screen,
# instead of one logical pixel (false).
highlight_hairline  = true
# Optional, and each falls back to the plain key if left out. These are for
# windows with a tool bar right under the title bar, so the two look like one
# piece. A window counts as one while its own top row has the first colour of
# [controls.tool_bar], as in every Qt program with a tool bar on top; not if
# that is the windows' own colour too. Programs that draw another tool bar are
# listed in the desktop config's joined_tool_bar_apps.
# A theme that bakes a separator row into the plain `background` (as Sea
# Lion does, so the bar stays 22 rows high with it) MUST also give
# `background_joined` without that row and empty `separator_joined`,
# otherwise a joined window paints the regular bar's dark bottom row as a
# line above its tool bar. The tool bar's gradient should continue the slope
# of `background_joined`: see the [about] toolbar keys in docs/themes/programs.md.
background_joined          = { gradient = ["#e8e8e8", "#d1d1d1"] }
background_joined_inactive = { gradient = ["#f6f6f6", "#e8e8e8"] }
# Optional: the same for single programs, by app id. One slope over the title
# bar and a tool bar of known height ends the title bar at a colour of its own.
# background_joined_for          = { darwinism-about = { gradient = ["#eaeaea", "#cecece"] } }
# background_joined_inactive_for = { darwinism-about = { gradient = ["#fafafa", "#ececec"] } }
separator_joined           = ["#00000000"]     # no line between bar and tool bar
separator_joined_inactive  = ["#00000000"]
title_color          = "#000000"
title_color_inactive = "#909090"
# Optional: the color at the lower edge of the title's letters; it runs there
# from title_color (title_color_joined over a joined tool bar) at their top.
# OS X 10.9.5 shades titles so: docs/re/RE_SPEC_Mavericks_Chrome.md, section 3.
title_color_bottom          = "#404040"
title_color_inactive_bottom = "#a0a0a0"
# Optional: a light emboss one pixel under the glyphs, drawn behind the text.
title_emboss_color          = "#ffffff8c"
title_emboss_color_inactive = "#ffffff4d"
# Optional, each falling back to the plain title style if left out: how a
# joined window draws its title. On 10.9.5 the joined and ordinary title
# styles are the same (shaded grey, light emboss); these
# keys remain for themes that distinguish the two.
title_color_joined        = "#000000"
title_bold_joined         = false
title_emboss_color_joined = "#ffffff66"
title_align = "center"                 # "left", "center" or "right"
title_padding = 8                      # space kept free at both ends of the title

[window.buttons]
# The order and side of the buttons are behaviour, so they live in the
# config. The theme only sets how big the buttons are, how far apart they
# sit and how far they are from the edge.
size = [16, 16]          # width and height of each button's box
spacing = 8
edge_inset = 8
fullscreen_edge_inset = 4   # optional (edge_inset if left out): the full screen button, from the other edge
hover_together = true    # optional: all buttons show their hover state while the pointer is over any one
# Optional utility-window (NSUtilityWindowMask) button metrics and artwork.
# Each falls back to the regular value when left out or 0/empty. The
# Sea Lion theme uses 17x17 ArtFile "utilwin" variant2 artwork (11x11 solid
# circle at offset 3,3), matching the 10.9.5 reference screenshot's visible
# 11pt circles. AppKit lays utility buttons out in 13x14pt cells at
# x = 5, 23, 41 (pitch 18); the variant2 pictures are centred in the cells
# at x = 3, 21, 39, putting the solid circles at x = 6, 24, 42 — the
# reference's measured positions (docs/re/RE_SPEC_Mavericks_Chrome.md §6).
size_utility = [17, 17]
spacing_utility = 1
edge_inset_utility = 3

[window.buttons.close_utility]       # optional: utility-window close button
normal   = { image = "images/close-utility-normal.png" }
hover    = { image = "images/close-utility-hover.png" }
pressed  = { image = "images/close-utility-pressed.png" }
inactive = { image = "images/close-utility-inactive.png" }
disabled = { image = "images/close-utility-disabled.png" }

[window.buttons.minimize_utility]    # optional: utility-window minimize button
normal   = { image = "images/minimize-utility-normal.png" }
hover    = { image = "images/minimize-utility-hover.png" }
pressed  = { image = "images/minimize-utility-pressed.png" }
inactive = { image = "images/minimize-utility-inactive.png" }
disabled = { image = "images/minimize-utility-disabled.png" }

[window.buttons.maximize_utility]    # optional: utility-window maximize button
normal   = { image = "images/maximize-utility-normal.png" }
hover    = { image = "images/maximize-utility-hover.png" }
pressed  = { image = "images/maximize-utility-pressed.png" }
inactive = { image = "images/maximize-utility-inactive.png" }
disabled = { image = "images/maximize-utility-disabled.png" }

[window.buttons.fullscreen]           # optional: the button for full screen at the far end of the title bar, as on OS X 10.7-10.9
normal   = { image = "images/fullscreen-normal.png" }
hover    = { image = "images/fullscreen-hover.png" }
pressed  = { image = "images/fullscreen-pressed.png" }
inactive = { image = "images/fullscreen-inactive.png" }
disabled = { image = "images/fullscreen-disabled.png" }

[window.frame]
border_width = 1                    # line around the window; 0 for none
border_color          = "#a0a0a0"
border_color_inactive = "#c0c0c0"
corner_radius = 4                   # rounding of the top corners
# Optional (falls back to corner_radius): rounding of the top corners for
# utility windows (NSUtilityWindowMask, e.g. the classic About This Mac
# panel). OS X 10.9.5 draws these panels as a perfect rectangle — all four
# corners square (0px), verified by raw-pixel measurement of the reference
# screenshot (docs/re/RE_SPEC_Mavericks_Chrome.md §2). 0 is a real value
# (square), not "unset".
corner_radius_utility = 0
# Optional (0, square, if left out): rounding of the bottom corners. Below
# the title bar, a window is the program's own picture. The compositor cuts
# its corners round, and the shadow and rim follow the rounding. This is
# meant for frames without a border (`border_width = 0`), since a border
# stays square.
bottom_corner_radius = 4
# Optional (falls back to bottom_corner_radius): the bottom corners for
# utility windows. 10.9.5 utility panels are square here too (0px).
bottom_corner_radius_utility = 0
# Optional (4 if left out): how far outside the window's edge a press still
# grabs the edge to resize the window. The strip isn't drawn. It's what
# lets you resize a window with `border_width = 0` by its edges.
resize_grip = 4
# Optional (0 if left out): how many rows at the top of the title bar also
# grab the top edge instead of moving the window. (The other edges have the
# program's own content inside them, and that stays the program's.)
resize_grip_in_title_bar = 0
# Optional (0 if left out): how far from a corner, along either edge, a
# press grabs both edges.
resize_corner = 16
# Optional: a hairline just outside the window, one pixel wide. It's drawn
# over whatever is next to the window and takes no room. Three colours:
# above, beside and below the window.
rim          = ["#00000026", "#00000042", "#00000054"]
rim_inactive = ["#0000001c", "#0000002b", "#00000029"]
# Optional: a one-pixel hairline drawn just inside the window edge, on top of
# the title bar and window contents (used for Mojave Dark Mode's crisp inner
# highlight). Three colours: top, sides, bottom.
inner_rim          = ["#ffffff38", "#ffffff2e", "#ffffff29"]
inner_rim_inactive = ["#ffffff24", "#ffffff1c", "#ffffff18"]

[window.snap_preview]             # optional: the outline that shows where a window dragged to the
color = "#3a6ea540"               # side of the screen will go (if the config has windows snap there)
border_color = "#3a6ea5cc"
border_width = 2

[window.shadow]                   # optional; without it, windows cast no shadow
color = "#00000080"               # its opacity is how dark the shadow gets at its darkest
blur_radius = 20                  # softness, as in CSS: twice the blur's standard deviation
offset = [0, 10]                  # moved right and down by this much
# For inactive windows. Each one defaults to the value above.
color_inactive = "#00000040"
blur_radius_inactive = 12
offset_inactive = [0, 5]

[window.styles]                   # any names; optional: other frames some programs' windows have
metal = { titlebar = { background = { image = "images/metal.png" } } }
```

A style is written like `[window]` itself, with only what is different:

```
[window.styles.metal.titlebar]
height = 24
background = { color = "#c0c0c0", overlay = { image = "images/metal.png" } }

[window.styles.metal.frame]
corner_radius = 6
```

Each key replaces the ordinary one as a whole, so a button (`[window.styles.metal.buttons.close]`) is given with all its states. A new title bar background is also used under a joined tool bar, unless the style has a `background_joined` of its own. Which programs' windows take a style is behaviour, so it's in the config (`style_apps` under `[window]`, [configuration.md](../configuration.md)); a style your theme doesn't have looks like the ordinary frame.

## Utility panel windows

Windows listed in the desktop config's `utility_panel_apps` (written as
`utility_views` under `[themed-decoration]`) are drawn as utility panels
(NSPanel with NSUtilityWindowMask on OS X): the title bar uses
`height_utility` and the buttons use the `*_utility` metrics and artwork
when the theme provides them. The classic About This Mac panel
(`darwinism-about --classic`) is the primary example — on 10.9.5 it is an
NSPanel with styleMask 147 (Titled | Closable | Utility | NonactivatingPanel),
with only the close button enabled. Such windows stay above ordinary ones and
cannot be minimized.
