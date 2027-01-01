"""Builds the Sea Lion theme from the installer's own files.

    python make_theme.py WORK OUTPUT/sea-lion

WORK holds the unpacked installer under root/, and the decoded artwork and
the colour table, which must exist already:

    WORK/artwork/artfile-1x, artfile-2x   (artfile.py)
    WORK/artwork/sartfile                 (sartfile.py)
"""

import argparse
import json
import plistlib
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

import keyboard_pictures
import rsrcfile
from macho import MachO
from make_app_assets import CORETYPES_RESOURCES, extract_icns_image

# --- Window buttons -------------------------------------------------------------
# Picture numbers in ArtFile.bin. The file's state names for the theme's states:
# normal "active", hover "rollover", pressed "pressed", inactive "inactive",
# disabled "disabled" (a button that does nothing, as the zoom button of
# System Preferences, which cannot change its size).
BUTTON_PICTURES = {
    "close":    {"normal": 2454, "hover": 2504, "pressed": 2501, "inactive": 2496, "disabled": 2493},
    "minimize": {"normal": 2467, "hover": 2586, "pressed": 2583, "inactive": 2573, "disabled": 2567},
    # The file calls this button "zoom"; the theme format calls it "maximize".
    "maximize": {"normal": 2470, "hover": 2594, "pressed": 2591, "inactive": 2576, "disabled": 2570},
}

# Utility-window (NSUtilityWindowMask) button pictures, ArtFile "utilwin"
# variant2: 17x17 at 1x with an 11x11 solid circle at offset (3,3), matching
# the 10.9.5 reference screenshot's visible 11pt circles exactly. (Variant1
# is 14x14 with only an 8x8 solid circle — too small; the reference PNG
# shows 11pt circles.) Verified against AppKit 10.9.5 NSThemeFrame and the
# ArtFile.bin image table (docs/re/RE_SPEC_Mavericks_Chrome.md §6), and by
# pixel measurement of re-workspace/mavericks-screenshots/
# 10-9-Mavericks-About-This-Mac.png (2880x1800 Retina): visible circle
# 11x11 logical px at x=6.0/24.0/42.0 from the window's left edge, pitch 18.
#
# The ArtFile "active-...-utilwin" entries are the main-NOT-key variants:
# they draw GREY buttons. The key-window (coloured) variants are the
# "...-key-utilwin" entries — red close 2500, yellow minimize 2580, green
# zoom 2582 (variant2) — verified by pixel inspection of the extracted
# ArtFile artwork.
UTILITY_BUTTON_PICTURES = {
    "close":    {"normal": 2500, "hover": 2506, "pressed": 2503, "inactive": 2498, "disabled": 2495},
    "minimize": {"normal": 2580, "hover": 2588, "pressed": 2585, "inactive": 2575, "disabled": 2569},
    "maximize": {"normal": 2582, "hover": 2596, "pressed": 2593, "inactive": 2578, "disabled": 2572},
}

# --- Title bar ------------------------------------------------------------------
# [VERIFIED] AppKit 10.9.5 `+[NSThemeFrame _windowTitlebarTitleMinHeight:]`
# @0x3e923: regular windows return DAT_00a3f860 = 22.0; the bar height formula
# in `+[NSTitledFrame _titlebarHeight:]` @0x74a64b takes max(button cell 18,
# title cell) + 2.0 and then the max with this minimum, so the regular bar is
# exactly 22.0. See docs/re/RE_SPEC_Mavericks_Chrome.md.
TITLEBAR_HEIGHT = 22
# Utility windows (NSPanel with NSUtilityWindowMask, e.g. the classic About
# This Mac panel) draw a compact title bar. [VERIFIED] same method @0x3e923:
# styleMask & 0x10 (NSUtilityWindowMask) returns DAT_00a3f818 = 16.0.
UTILITY_TITLEBAR_HEIGHT = 16
# Button geometry, as AppKit lays the titlebar widgets out ([VERIFIED] against
# AppKit 10.9.5, docs/re/RE_SPEC_Mavericks_Chrome.md §6): the widget CELLS are
# 14x16 pt on regular windows (`+[NSThemeFrame sizeOfTitlebarButtons:]`
# @0x5256e), the first begins 7 pt from the window's left edge
# (`_minXTitlebarWidgetInset`) and they are 6 pt apart
# (`_windowTitlebarButtonSpacingWidth`): x = 7, 27, 47. The 16x16 pictures are
# centred in their cells, at x = 6, 26, 46.
FIRST_BUTTON_INSET = 7       # from the window's left edge to the first button CELL
BUTTON_CELL_WIDTH = 14
BUTTON_CELL_GAP = 6
# The full screen button's 14x14 shape ends 4 pt from the right edge
# (`_fullScreenButtonOrigin` @0x5fc9f); its picture has 1 pt of room around it.
FULLSCREEN_BUTTON_INSET = 3
# Utility-window button metrics [VERIFIED]: cells 13x14 pt (DAT_00a3f130 /
# DAT_00a3f1b8), first inset 5.0, spacing 5.0 — cell origins x = 5, 23, 41
# (pitch 18). The variant2 17x17 pictures are centred in the 13pt cells,
# which puts them at x = cell_x - 2 = 3, 21, 39; the solid 11x11 circle
# inside each picture (at offset 3,3) then lands at x = 6, 24, 42 — exactly
# the reference PNG's measured circle positions. The theme format and the
# compositor lay pictures out on whole pixels, so the emission uses
# edge_inset_utility 3, size_utility [17, 17], spacing_utility 1 → picture
# origins x = 3, 21, 39 (pitch 18) — [VERIFIED] against the reference
# screenshot.

# The title bar's fill, as CoreUI draws it for every standard and utility
# window (AppKit's _NSDrawThemeBackground, docs/re/RE_SPEC_Mavericks_Chrome.md
# §7): color numbers 234 to 239 of its table, from the bar's top to its
# bottom, under a grain; then a line over the lowest row and a lighter one
# above it (numbers 240 to 243).
TITLEBAR_ACTIVE = ((0, 0xeb), (0.5, 0xd2), (0.75, 0xc3), (1, 0xb4))
TITLEBAR_INACTIVE = ((0, 0xfa), (1, 0xe1))
# How much black the lowest row gets, and white the one above it.
TITLEBAR_LINES_ACTIVE = (0.4, 0.1)
TITLEBAR_LINES_INACTIVE = (0.25, 0.2)
# The grain: 128 by 128 points, tiled.
TITLEBAR_NOISE_ENTRY = 112
TITLEBAR_NOISE_OPACITY = 0.3
# The light first pixel row, one device pixel at any density (shared art 86).
TITLEBAR_HIGHLIGHT = "#ffffff66"

CORNER_RADIUS = 4
# Utility windows (NSUtilityWindowMask) draw a perfect rectangle on 10.9.5:
# ALL FOUR corners are square (0px radius). [VERIFIED] by raw-pixel
# measurement of the reference screenshot
# (re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png,
# 2880x1800 Retina): the left frame edge sits at the same x on every row
# from the first titlebar row to the last content row, and the right edge
# likewise — no inward curve at any corner, unlike the regular window's 4px.
# The drop shadow hugging the frame follows the same square shape.
# See docs/re/RE_SPEC_Mavericks_Chrome.md §2.
UTILITY_CORNER_RADIUS = 0

# The bar's lighter first row on the menu bar (the panel keeps its own
# highlight line; the title bar's first row is baked into the bands above).
TOP_LINE = "#ffffff4d"

# The window title. AppKit gives its cell black, but draws the text of a cell
# in a title bar through CoreUI ("TB Segment Effects" at text size): grey from
# the top of the letters to their bottom, over a white copy one point lower.
# Behind another window the same with less of both
# (docs/re/RE_SPEC_Mavericks_Chrome.md §3).
TITLE_COLORS = ("#2e2e2e", "#4d4d4d")
TITLE_COLORS_INACTIVE = ("#2e2e2e94", "#4d4d4d94")
TITLE_EMBOSS_COLOR = "#ffffff8c"
TITLE_EMBOSS_COLOR_INACTIVE = "#ffffff4d"

# The labels of About This Mac's tabs run between the title's two greys;
# this is their middle.
TAB_LABEL_COLOR = "#3e3e3e"
TAB_LABEL_EMBOSS_COLOR = "#ffffff8c"

# The window-title face in LucidaGrande.ttc. [VERIFIED] AppKit 10.9.5
# meta-font chain (docs/re/RE_SPEC_Mavericks_Chrome.md §4): the title font is
# `+[NSFont titleBarFontOfSize:]` @0x64c58 → meta font 3 of
# `___NSSpecialFontTable` @0xd1ef40 (unnamed, default size 13.0); unnamed meta
# fonts fall back to entry 4's name ".LucidaGrandeUI", which
# `+[NSFont initialize]` keeps for apps linked on/after 10.7 (all system
# apps). On this machine fontconfig resolves the family ".Lucida Grande UI"
# to that exact face (LucidaGrande.ttc, the "System Font" face).
TITLE_FONT_FAMILY = ".Lucida Grande UI"
# The general interface face for the other UI text keys (menus, dialogs,
# dock labels, …). [VERIFIED] every general-UI meta font selector routes
# to the hidden .LucidaGrandeUI face, not the public "Lucida Grande" one
# (docs/re/RE_SPEC_Mavericks_Chrome.md §4): menuFontOfSize:,
# controlContentFontOfSize:, messageFontOfSize:, systemFontOfSize:,
# labelFontOfSize:, toolTipsFontOfSize: and the unnamed entries of
# ___NSSpecialFontTable all resolve to ".LucidaGrandeUI" (LucidaGrande.ttc
# face 2, which the theme copies whole, so fontconfig resolves the family
# ".Lucida Grande UI" — regular and bold — from it).
UI_FONT_FAMILY = ".Lucida Grande UI"
# The classic About This Mac panel's text fields archive plain "Lucida Grande"
# (10/11/12 pt, plus LucidaGrande-Bold 11) explicitly in AboutThisMac.nib —
# [VERIFIED] in docs/re/RE_SPEC_SystemInformation_About.md — so this window
# keeps the public face rather than the hidden system face. (The two faces
# differ by ~1 % in advance widths; the "System Font" face is the slightly
# NARROWER one, measured with PIL at 13px.)
ABOUT_FONT_FAMILY = "Lucida Grande"

# The App Store, as OS X 10.9.5's draws it (measured from its window): a grey
# toolbar that carries on the title bar (sea-lion.toml joins the two), a
# white page, the blue count of updates, grey GET pills that turn into the
# green Install App, and grey Information labels. The toolbar starts at the
# colour the joined title bar ends with (background_joined, #d1d1d1 and
# #eeeeee) and ends at 10.9's.
#
# APP_STORE_TABLE needs no picture from the installer, so updates.toml carries
# it, with APP_STORE_STAND_INS, to themes imported before the App Store
# existed. An import gets APP_STORE_PICTURES instead: AppKit's own toolbar
# controls (CONTROL_PICTURES) and glyphs (make_toolbar_glyphs), and the
# store's own tab icons in a toolbar as tall as AppKit makes one for icons
# with their names under them (make_tab_glyphs, make_tab_wells).
APP_STORE_TABLE = """[app_store]
width = 1000
height = 650
background = "#ffffff"
text_color = "#000000"
heading_color = "#53565e"
secondary_text_color = "#787878"
failure_text_color = "#c03030"
separator_color = "#d7d7d7"
side_margin = 20
toolbar = { gradient = ["#dbdbdb", "#cfcfcf", "#bfbfbf", "#b0b0b0"], positions = [0, 0.3, 0.65, 1] }
toolbar_inactive = { gradient = ["#f2f2f2", "#dfdfdf"] }
toolbar_border_color = "#6b6b6b"
toolbar_border_color_inactive = "#a7a7a7"
toolbar_margin = 8
back_forward_size = [53, 23]
arrow_color = "#2d2d2d"
search_field_size = [148, 23]
search_text_color = "#000000"
tab_text_color = "#424242"
badge = { color = "#00000000" }
badge_text_color = "#034ac9"
heading_height = 30
tile_width = 245
tile_height = 108
tile_icon_size = 64
page_icon_size = 128
information_width = 190
screenshot_height = 340
row_height = 64
row_icon_size = 40
button_height = 22
small_button_height = 15
button_padding = 10
button = { gradient = ["#b5b7bb", "#8d8e90"], radius = 3 }
button_pressed = { gradient = ["#8d8e90", "#75767a"], radius = 3 }
button_text_color = "#ffffff"
button_update = { color = "#858784", radius = 3, border = { color = "#646666", width = 1 } }
button_update_pressed = { gradient = ["#696a70", "#a3a5af"], radius = 3, border = { color = "#4e4f54", width = 1 } }
button_confirm = { gradient = ["#6dd640", "#3eab08"], radius = 3 }
button_confirm_pressed = { gradient = ["#4fb823", "#2f8a05"], radius = 3 }
button_confirm_text_color = "#ffffff"
progress_track = { gradient = ["#cfd0d3", "#e9eaec"], radius = 3 }
progress_bar = { gradient = ["#6fa3ec", "#2e65b6"], radius = 3 }
"""
# The tabs as an NSToolbar draws items with an icon and a name (measured in
# the reference VM, TAB_GLYPH_FILES): the bar 55 points under the title bar
# and its line, each tab as tall, the icon 11 under its top, the name's
# baseline 51 under it, 6 points beside the wider of the two, and the
# selected tab's well behind it. A window that isn't the active one draws
# names and icons lighter. ◀ ▶ and the search field keep their distance
# from the line under the bar.
APP_STORE_PICTURES = """toolbar_height = 56
toolbar_controls_top = 25
tab_height = 55
tab_padding = 6
tab_spacing = 1
tab_icon_top = 11
tab_label_baseline = 51
tab_text_color_inactive = "#7f7f7f"
tab_selected_text_color = "#424242"
tab_selected = { image = "images/app_store/tab-selected.png", slice = [0, 2, 0, 2] }
tab_selected_inactive = { image = "images/app_store/tab-selected-inactive.png", slice = [0, 2, 0, 2] }
featured_glyph = "images/app_store/featured.png"
featured_glyph_disabled = "images/app_store/featured-disabled.png"
installed_glyph = "images/app_store/installed.png"
installed_glyph_disabled = "images/app_store/installed-disabled.png"
updates_glyph = "images/app_store/updates.png"
updates_glyph_disabled = "images/app_store/updates-disabled.png"
back_forward = { image = "images/controls/toolbar-segments.png", slice = [0, 5, 0, 5] }
back_forward_pressed = { image = "images/controls/toolbar-segments-pressed.png", slice = [0, 5, 0, 5] }
back_forward_inactive = { image = "images/controls/toolbar-segments-inactive.png", slice = [0, 5, 0, 5] }
back_forward_separator = { image = "images/controls/toolbar-segments-separator.png" }
back_forward_separator_width = 1
back_forward_separator_inset = [1, 2]
back_glyph = "images/app_store/back.png"
back_glyph_disabled = "images/app_store/back-disabled.png"
forward_glyph = "images/app_store/forward.png"
forward_glyph_disabled = "images/app_store/forward-disabled.png"
search_field = { image = "images/controls/toolbar-search-field.png", slice = [0, 11, 0, 11] }
search_icon = "images/app_store/search.png"
"""
# What a theme from before the App Store gets in place of APP_STORE_PICTURES,
# until it's imported again: the same shapes, drawn without pictures.
APP_STORE_STAND_INS = """toolbar_height = 33
toolbar_controls_top = 2
tab_height = 22
tab_padding = 10
tab_selected_text_color = "#000000"
tab_selected = { gradient = ["#00000020", "#00000010"], radius = 4 }
back_forward = { gradient = ["#fdfdfd", "#dadada"], radius = 4, border = { color = "#8c8c8c", width = 1 } }
back_forward_pressed = { gradient = ["#c8c8c8", "#b4b4b4"], radius = 4, border = { color = "#7c7c7c", width = 1 } }
back_forward_inactive = { gradient = ["#fbfbfb", "#efefef"], radius = 4, border = { color = "#b8b8b8", width = 1 } }
back_forward_separator = { color = "#9a9a9a" }
back_forward_separator_width = 1
back_forward_separator_inset = [1, 1]
search_field = { color = "#ffffff", radius = 11, border = { color = "#9a9a9a", width = 1 } }
"""

# How menus go away: as on OS X Mavericks, a chosen item blinks (50 ms dark,
# 50 ms lit) and the menu then fades out over 160 ms; a dismissed menu fades
# without the blink (docs/mavericks-porting.md, "Menu animation"). updates.toml carries it
# to themes imported before.
MENU_CLOSE_TABLE = """[animation.menu_close]
kind = "fade"
duration_ms = 160
blink_ms = 50
blink_back_ms = 50
"""

# Bandstand, the music player, as iTunes 11 draws itself in OS X 10.9.5. Its
# pictures are iTunes' own (MUSIC_PICTURES, cut by make_music_pictures): the
# transport buttons, volume slider, LCD with its progress bar and Up Next
# button, and the blue selection bar. The rest is measured from iTunes 11's
# window in the reference VM, with Bandstand's title bar joined to its top
# bar (sea-lion.toml's joined_tool_bar_apps): the top bar runs on from where
# background_joined ends to iTunes' toolbar bottom, iTunes' toolbar does not
# change in a window behind, so that takes [controls.tool_bar]'s. The LCD
# picture spans the toolbar's height with room for its shadow. Bandstand
# draws everything this table leaves out from [controls]. Only an import
# makes the pictures, so updates.toml has no copy of it.
# The Dashboard: Dock's own numbers (docs/re/RE_SPEC_Dashboard.md).
DASHBOARD_TABLE = """[dashboard]
background = ["#5b5b5b", "#323232"]
picker_background = ["#5b5b5b", "#323232"]
picker_blur = 2
remove_ms = 500
background_from = [0.5, 0.4]
background_to = [1.2, -0.5]
grid = "images/dashboard/dbgrid.png"
exit_arrow = "images/dashboard/exitarrow.png"
covers_screen = true
flip_ms = 700

[dashboard.ripple]
duration_ms = 3000
travel = 450
reach = 175
strength = 14
bob = [0.2, 6, 25]
"""

MUSIC_TABLE = """[music.top_bar]
height = 61
fill = { gradient = ["#d1d1d1", "#c5c5c5"] }
fill_inactive = { gradient = ["#eeeeee", "#e0e0e0"] }
line_color = "#7b7b7b"
line_color_inactive = "#a6a6a6"
inset = 20
transport_spacing = 11
volume_gap = 20
volume_width = 100
volume_slider = { track = "images/music/volume-track.png", track_slice = [0, 7, 0, 7], fill = "images/music/volume-fill.png", thumb = "images/music/volume-knob.png", thumb_pressed = "images/music/volume-knob-pressed.png" }

[music.top_bar.pictures]
previous = { normal = "images/music/previous.png", pressed = "images/music/previous-pressed.png", disabled = "images/music/previous-disabled.png" }
next = { normal = "images/music/next.png", pressed = "images/music/next-pressed.png", disabled = "images/music/next-disabled.png" }
play = { normal = "images/music/play.png", pressed = "images/music/play-pressed.png", disabled = "images/music/play-disabled.png" }
pause = { normal = "images/music/pause.png", pressed = "images/music/pause-pressed.png", disabled = "images/music/pause-disabled.png" }

[music.search_field]
width = 167
height = 23
fill = { image = "images/controls/toolbar-search-field.png", slice = [0, 11, 0, 11] }

[music.display]
width = 440
height = 60
fill = { image = "images/music/lcd.png", slice = [8, 8, 8, 8] }
cover_inset = 12
cover_top = 8
cover_size = 44
text_top = 7
title_color = "#262626"
artist_color = "#424242"
idle_color = "#6e6e6e"
time_color = "#424242"
scrubber_height = 21
scrubber_bottom = 6
line_height = 21
line_fill = { image = "images/music/scrubber-track.png", slice = [0, 5, 0, 5] }
line_played_fill = { image = "images/music/scrubber-played.png", slice = [0, 0, 0, 5] }
knob = "images/music/scrubber-knob.png"
queue_glyph = { normal = "images/music/up-next.png", pressed = "images/music/up-next-pressed.png", open = "images/music/up-next-pressed.png" }
queue_button_width = 18
queue_button_height = 23
queue_button_inset = 23
queue_button_fill = { color = "#00000000" }
queue_button_open_fill = { color = "#00000000" }

[music.sidebar]
fill = { gradient = ["#eaedf2", "#d3d9e0"] }
edge_color = "#cccccc"
row_height = 24
row_inset = 0
text_inset = 20
heading_text_inset = 8
heading_color = "#707e8c"
heading_capitals = true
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
quiet_text_color = "#000000"
playing_fill = { image = "images/music/selection.png", slice = [2, 0, 2, 0] }
playing_fill_inactive = { image = "images/music/selection-inactive.png", slice = [2, 0, 2, 0] }
playing_text_color = "#ffffff"

[music.tabs]
height = 30
tab_height = 17
padding = 10
spacing = 9
centered = true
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
"""
TITLE_FONT_SIZE = 13
# Utility-window (NSUtilityWindowMask) title size. [VERIFIED] AppKit 10.9.5
# `+[NSFrameView _defaultTitleFontForWindowWithStyleMask:]` @0x64c29 selects
# `paletteFontOfSize:` for styleMask & 0x2010, which resolves through meta
# font 7 of ___NSSpecialFontTable (unnamed, default size 11.0) to the same
# .LucidaGrandeUI face at 11pt. See docs/re/RE_SPEC_Mavericks_Chrome.md §4.
UTILITY_TITLE_FONT_SIZE = 11


def fail(message):
    sys.exit(f"make_theme: {message}")


def load_json(path):
    if not path.is_file():
        fail(f"{path} is missing. Run the decoding tools first (see this file's header).")
    with open(path) as file:
        return json.load(file)


# The full screen button: SArtFile 329 ([VERIFIED] NSTitlebarEnterFullScreen by
# its pixels in the references), which CoreUI engraves into the bar with its
# "Fullscreen Control Effects" (0x1195d0, docs/re/RE_SPEC_Mavericks_Chrome.md
# §6). For each state how dark the shape is, the shadow falling into it from
# above, and the glow along its edge.
FULLSCREEN_BUTTON_ENTRY = 329
# "widget.progressSpinner": twelve spokes, each step turns it by one.
SPINNER_ENTRY = 176
# NSSecurity, the lock with two people of the authentication window.
AUTHENTICATION_ENTRY = 297
FULLSCREEN_BUTTON_EFFECTS = {
    "normal": (0.25, 0.30, 0.20), "hover": (0.40, 0.35, 0.25), "pressed": (0.55, 0.40, 0.30),
    "inactive": (0.15, 0.15, 0.20), "disabled": (0.15, 0.15, 0.20),
}
FULLSCREEN_BUTTON_LIGHT = 0.5
# How much of the shadow reaches the first, second... row under an edge, and of
# the glow the outermost pixel. Measured at 2x in four references [VERIFIED].
FULLSCREEN_BUTTON_SHADOW_ROWS = {1: (1.0,), 2: (0.80, 0.76, 0.25)}
FULLSCREEN_BUTTON_GLOW = 0.83
FULLSCREEN_BUTTON_LIGHT_SHARE = {1: 1.0, 2: 0.74}


def engrave_fullscreen_button(shape, size, density, effects, face=0, edge=255):
    """The template `shape` engraved into a picture of `size` pixels: `face` is
    the grey it darkens (or lightens) the bar with, `edge` that of the line
    under it."""
    fill, shadow, glow = effects
    width, height = size
    alpha = Image.new("L", size)
    # AppKit centres it in the bar without its line, half a point lower.
    alpha.paste(shape.convert("RGBA").getchannel("A"),
                ((width - shape.width) // 2, (height - shape.height) // 2 + density - 1))

    def moved(x, y):
        """What is outside the shape, moved."""
        return ImageChops.offset(outside, x, y)

    outside = ImageChops.invert(alpha)
    shades = [*FULLSCREEN_BUTTON_SHADOW_ROWS[density], 0]
    shaded = Image.new("L", size)
    for row, share in enumerate(shades[:-1]):
        step = share - shades[row + 1]
        reach = outside
        for distance in range(1, row + 2):
            reach = ImageChops.lighter(reach, moved(0, distance))
        shaded = ImageChops.add(shaded, reach.point(lambda value, step=step: round(value * step)))
    near = outside
    for x, y in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        near = ImageChops.lighter(near, moved(x, y))
    under = ImageChops.offset(alpha, 0, 1)

    engraved = Image.new("RGBA", size)
    light = FULLSCREEN_BUTTON_LIGHT * FULLSCREEN_BUTTON_LIGHT_SHARE[density]
    for y in range(height):
        for x in range(width):
            covered = alpha.getpixel((x, y)) / 255
            left = ((1 - fill) * (1 - shadow * shaded.getpixel((x, y)) / 255)
                    * (1 - glow * FULLSCREEN_BUTTON_GLOW * near.getpixel((x, y)) / 255))
            dark = covered * (1 - left)
            lit = (1 - covered) * light * under.getpixel((x, y)) / 255
            if dark + lit > 0:
                grey = round((face * dark + edge * lit) / (dark + lit))
                engraved.putpixel((x, y), (grey, grey, grey, round(255 * (dark + lit))))
    return engraved


# The menu bar's button that leaves full screen: SArtFile 330, which CoreUI
# colours. The blue from the shape's first to its last row in each state, and
# how white the line under it is, measured in a recording of 10.9.5 [VERIFIED].
LEAVE_FULL_SCREEN_ENTRY = 330
LEAVE_FULL_SCREEN_BLUES = {
    "": ((0x24, 0x57, 0xE4), (0x18, 0x84, 0xFC)),
    "-hover": ((0x18, 0x7A, 0xF6), (0x26, 0xA8, 0xFF)),
    "-pressed": ((0x52, 0xAE, 0xFA), (0x46, 0xB6, 0xFF)),
}
# How much darker the first point is, and how white the point around it.
LEAVE_FULL_SCREEN_SHADE = 0.3
LEAVE_FULL_SCREEN_LINE = 0.6


def colour_leave_full_screen(shape, density, blues):
    """The template `shape` in blue, with a point of light around it."""
    alpha = Image.new("L", (shape.width + 2 * density, shape.height + 2 * density))
    alpha.paste(shape.convert("RGBA").getchannel("A"), (density, density))
    light = alpha.filter(ImageFilter.MaxFilter(2 * density + 1)).point(
        lambda value: round(value * LEAVE_FULL_SCREEN_LINE))
    picture = Image.new("RGBA", alpha.size, (255, 255, 255, 0))
    picture.putalpha(light)
    first, last = blues
    colour = Image.new("RGBA", alpha.size)
    draw = ImageDraw.Draw(colour)
    for row in range(shape.height):
        along = row / (shape.height - 1)
        shade = 1 - LEAVE_FULL_SCREEN_SHADE if row < density else 1
        blue = tuple(round((start + (end - start) * along) * shade) for start, end in zip(first, last))
        draw.line([(0, row + density), (alpha.width, row + density)], fill=(*blue, 255))
    colour.putalpha(alpha)
    return Image.alpha_composite(picture, colour)


def write_leave_full_screen_pictures(artwork_dir, images_dir):
    """images/panel/leave-full-screen*.png, at both densities."""
    folder = images_dir / "panel"
    folder.mkdir(parents=True, exist_ok=True)
    for density, suffix in ((1, "1x"), (2, "2x")):
        source = artwork_dir / "sartfile" / f"{LEAVE_FULL_SCREEN_ENTRY:03d}-{suffix}.png"
        if not source.is_file():
            fail(f"{source} is missing. Decode SArtFile.bin first.")
        with Image.open(source) as shape:
            for state, blues in LEAVE_FULL_SCREEN_BLUES.items():
                name = f"leave-full-screen{state}{'@2x' if density == 2 else ''}.png"
                colour_leave_full_screen(shape, density, blues).save(folder / name)


def write_spinner_pictures(artwork_dir, images_dir):
    """images/spinner.png, the wheel of a small round progress indicator: 32
    pixels, drawn at 16. CoreUI turns one drawing by 30 degrees a step."""
    for density, suffix in (("1x", ""), ("2x", "@2x")):
        source = artwork_dir / "sartfile" / f"{SPINNER_ENTRY:03d}-{density}.png"
        if not source.is_file():
            fail(f"{source} is missing. Decode SArtFile.bin first.")
        shutil.copyfile(source, images_dir / f"spinner{suffix}.png")


def write_authentication_picture(artwork_dir, images_dir):
    """images/dialog/authentication.png, the lock of the window that asks for a
    password, 64 points large. Its entry in the file may be larger."""
    folder = images_dir / "dialog"
    folder.mkdir(parents=True, exist_ok=True)
    for density, suffix in ((1, ""), (2, "@2x")):
        source = artwork_dir / "sartfile" / f"{AUTHENTICATION_ENTRY:03d}-{density}x.png"
        if not source.is_file():
            fail(f"{source} is missing. Decode SArtFile.bin first.")
        with Image.open(source) as picture:
            size = (64 * density, 64 * density)
            (picture if picture.size == size else picture.resize(size, Image.LANCZOS)).save(
                folder / f"authentication{suffix}.png")


def write_fullscreen_button_pictures(artwork_dir, images_dir, picture_size, face=0, edge=255):
    """Writes images/fullscreen-STATE.png, as large as the other buttons."""
    for suffix, theme_suffix, density in (("1x", "", 1), ("2x", "@2x", 2)):
        source = artwork_dir / "sartfile" / f"{FULLSCREEN_BUTTON_ENTRY:03d}-{suffix}.png"
        if not source.is_file():
            fail(f"{source} is missing. Decode SArtFile.bin first.")
        size = tuple(length * density for length in picture_size)
        with Image.open(source) as shape:
            for state, effects in FULLSCREEN_BUTTON_EFFECTS.items():
                engrave_fullscreen_button(shape, size, density, effects, face, edge).save(
                    images_dir / f"fullscreen-{state}{theme_suffix}.png")


def copy_button_pictures(artwork_dir, images_dir):
    """Copies the original button pictures into the theme, unchanged.

    Returns the picture size at scale 1 as (width, height).
    """
    index_1x = {image["index"]: image for image in load_json(artwork_dir / "artfile-1x/index.json")["images"]}
    index_2x = {image["index"]: image for image in load_json(artwork_dir / "artfile-2x/index.json")["images"]}

    sizes = set()
    for button, states in BUTTON_PICTURES.items():
        for state, number in states.items():
            for index, source_dir, suffix in (
                (index_1x, "artfile-1x", ""),
                (index_2x, "artfile-2x", "@2x"),
            ):
                source = artwork_dir / source_dir / index[number]["file"]
                shutil.copyfile(source, images_dir / f"{button}-{state}{suffix}.png")
            sizes.add((index_1x[number]["width"], index_1x[number]["height"]))

    # Utility-window (NSUtilityWindowMask) button pictures: ArtFile "utilwin"
    # variant2, 17x17 at 1x (11x11 solid circle). Verified against AppKit
    # 10.9.5 NSThemeFrame, ArtFile.bin, and the reference screenshot
    # (docs/re/RE_SPEC_Mavericks_Chrome.md §6).
    utility_sizes = set()
    for button, states in UTILITY_BUTTON_PICTURES.items():
        for state, number in states.items():
            for index, source_dir, suffix in (
                (index_1x, "artfile-1x", ""),
                (index_2x, "artfile-2x", "@2x"),
            ):
                source = artwork_dir / source_dir / index[number]["file"]
                shutil.copyfile(source, images_dir / f"{button}-utility-{state}{suffix}.png")
            utility_sizes.add((index_1x[number]["width"], index_1x[number]["height"]))

    if len(sizes) != 1:
        fail(f"the button pictures are not all the same size: {sorted(sizes)}")
    size = sizes.pop()
    write_fullscreen_button_pictures(artwork_dir, images_dir, size)
    write_leave_full_screen_pictures(artwork_dir, images_dir)
    write_spinner_pictures(artwork_dir, images_dir)
    write_authentication_picture(artwork_dir, images_dir)
    copy_shared_art(artwork_dir, images_dir, TITLEBAR_NOISE_ENTRY, "titlebar-noise")
    return size


# --- Panel (the menu bar) ------------------------------------------------------
# Shared art entries: the translucent background strip and the logo in black.
PANEL_BACKGROUND_ENTRY = 48
PANEL_LOGO_ENTRY = 11
# The window server draws the logo itself, as part of the bar's glass, from a
# mask it carries (docs/re/RE_SPEC_MenuBar_Glass.md). Its
# bytes are red, green, blue and alpha, the bottom row first.
WINDOW_SERVER = "System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics"
LOGO_MASKS = {"": ("_CGXMenuBarAppleMask22", 24, 22), "@2x": ("_CGXMenuBarAppleMask44", 48, 44)}
# The strip is 21 rows and covers all but one row of the bar.
PANEL_HEIGHT = 22
# The bar's last row, under the strip of 21: no line of its own, only the
# start of the shadow with the desktop showing through
# (docs/re/RE_SPEC_Dock_MenuBar.md).
PANEL_EDGE = "#00000090"
PANEL_FONT_SIZE = 14
# Shared art: the strip behind an open menu's title, and the logo in white.
PANEL_TITLE_HIGHLIGHT_ENTRY = 49
PANEL_LOGO_HIGHLIGHTED_ENTRY = 12


# --- Menus ---------------------------------------------------------------------
# Shared art: the strip behind the selected item.
MENU_HIGHLIGHT_ENTRY = 107
# The menu font is nominally 13, but item text on screen has the height of 14.
MENU_FONT_SIZE = 14
MENU_PADDING = 4
MENU_ITEM_HEIGHT = 19
MENU_TEXT_BASELINE_ROW = 14        # the baseline is on this row of the item
MENU_TEXT_INSET = 21
MENU_SEPARATOR_HEIGHT = 12
MENU_SEPARATOR_LINE_ROW = 7
MENU_CORNER_RADIUS = 5
MENU_SHORTCUT_END_INSET = 11


# --- Dock ----------------------------------------------------------------------
# The shelf is a slab drawn by the shell, not a picture.
DOCK_SHELF_SLANT = 0.6                 # the ends move out by this per row
DOCK_SHELF_FACE_HEIGHT = 3
DOCK_SHELF_LINE_HEIGHT = 1
DOCK_SHELF_BACK_CORNER_RADIUS = 3
# The front corner's size is 4 + 8 * (height - 32) / 96: 4 at a shelf 32
# high, 12 at one 128 high.
DOCK_SHELF_FRONT_CORNER_HEIGHTS = [32, 128]
DOCK_SHELF_FRONT_CORNER_SIZES = [4, 12]
DOCK_SHELF_CLEAR_ABOVE = 1
DOCK_SHELF_CLEAR_BESIDE = 1
# (grey, opacity) pairs, from the front of the shelf to the back.
DOCK_SHELF_SURFACE = [(1.0, 213 / 255), (0.81, 199 / 255), (0.61, 182 / 255)]
DOCK_SHELF_FACE = [(0.55, 0.80), (0.79, 0.86)]
DOCK_SHELF_LINE = (1.0, 0.65)
DOCK_SHELF_OUTLINE = (0.0, 0.12)
DOCK_SHELF_OUTLINE_WIDTH = 1
# The greys above are "generic grey" values (gamma 1.8); on a display of
# gamma 2.2 they show as grey ^ (1.8 / 2.2).
GENERIC_GREY_GAMMA = 1.8
DISPLAY_GAMMA = 2.2
# Below, T is the tile size. The icon size is 52 on displays up to 800 high.
DOCK_ICON_SIZE = 64
DOCK_COMPACT_ICON_SIZE = 52
DOCK_COMPACT_UP_TO_HEIGHT = 800
DOCK_TILE_MARGIN = 1                    # a tile is the icon plus 2
DOCK_HEADROOM = 6                       # space kept free above the tiles
DOCK_BASE = [0.2, 3]                    # space under the tiles: 0.2 T + 3
DOCK_END_PADDING = [0.475, 0]           # shelf beyond the row: 0.475 T
DOCK_ROW_SHIFT = 2                      # the row starts 2 right of centred
DOCK_END_TRIM = 4                       # and the shelf's right end is 4 short
DOCK_SHELF_HEIGHT_ABOVE_BASE = [0.5, 3] # shelf: base + T / 2 + 3
DOCK_FIT_SPARE_TILES = 2                # shrink if T (n + 2) > width + 12
DOCK_FIT_OVERHANG = 12
DOCK_SEPARATOR_WIDTH = 0.5              # in tiles
DOCK_LARGEST_ICON_SIZE = 128            # the `largesize` setting's default
DOCK_MAGNIFICATION_REACH = 3            # in tiles, each side of the pointer
# Ramp of the magnification: floor(1 + 42 ln(1 + 0.5 change)) milliseconds.
DOCK_MAGNIFICATION_RAMP_MS = [1, 42]
DOCK_PRESSED_DARKEN = 0.4               # how much darker a pressed tile is

DOCK_RESOURCES = "System/Library/CoreServices/Dock.app/Contents/Resources"
DOCK_PICTURES = {
    "indicator_medium": "dock-indicator",
    "indicator_small": "dock-indicator-small",
    "separator": "dock-separator",
    # A dock at the screen's left or right.
    "indicator_side_medium": "dock-indicator-side",
    "indicator_side_small": "dock-indicator-side-small",
    "separatorstraight-horizontal": "dock-separator-side",
    "trashempty": "dock-trash-empty",
    "trashfull": "dock-trash-full",
    # A folder's grid box in pieces ("bt" is the bottom edge with the
    # pointer), the entry that opens the folder, and the open folder's tile.
    "stackbackground-tl": "dock-folder-box-tl",
    "stackbackground-tm": "dock-folder-box-tm",
    "stackbackground-tr": "dock-folder-box-tr",
    "stackbackground-l": "dock-folder-box-l",
    "stackbackground-c": "dock-folder-box-c",
    "stackbackground-r": "dock-folder-box-r",
    "stackbackground-bl": "dock-folder-box-bl",
    "stackbackground-bm": "dock-folder-box-bm",
    "stackbackground-br": "dock-folder-box-br",
    "stackbackground-bt": "dock-folder-box-bt",
    "stackbackground-lt": "dock-folder-box-lt",
    "stackbackground-rt": "dock-folder-box-rt",
    "openinfinder": "dock-folder-open",
    # The puff of smoke where a tile is dropped: five frames, stacked.
    "poof": "dock-poof",
    "pileArrow": "dock-folder-tile-open",
    # Back to the folder before, in a folder opened inside a grid.
    "back-button": "dock-folder-back",
    "back-button-pressed": "dock-folder-back-pressed",
}
# The thin scroll bar a folder's grid shows while it scrolls, as three
# pieces (only at single density), stacked into one picture that stretches
# along its middle row.
DOCK_SCROLL_THUMB_PIECES = ["ecsbl_thin_thumb_top", "ecsbl_thin_thumb_center", "ecsbl_thin_thumb_bottom"]
DOCK_INDICATOR_SMALL_BELOW_TILE_SIZE = 28
DOCK_INDICATOR_CENTER_HEIGHT = 6
DOCK_SEPARATOR_BOTTOM = 8
DOCK_SEPARATOR_TOP_GAP = 5
# A dock at the side (DOCKSideGlassFloorLayer and the layout @0x100053c07 of
# 10.9.5's Dock): no margin around the icons, 8 on both sides of the row, a
# flat shelf the whole dock thick, lights 3 from the screen's edge.
DOCK_SIDE_BASE = [0, 8]
DOCK_SIDE_HEADROOM = 8
DOCK_SIDE_END_PADDING = [0.4, 0, 8]     # a tile / 2.5, at most 8
DOCK_SIDE_CORNER_RADIUS = [5 / 96, 3 - 33 * 5 / 96]  # of the shelf's width
DOCK_SIDE_SURFACE = (0.86, 0.7)
DOCK_SIDE_INNER_LINE = (1.0, 0.125)
DOCK_SIDE_HIGHLIGHT = (1.0, 0.4)
DOCK_SIDE_OUTLINE = (0.0, 0.15)
DOCK_SIDE_INDICATOR_CENTER = 3
DOCK_SIDE_SEPARATOR_INSET = 5
DOCK_SIDE_LABEL_GAP = 14                # the headroom, 1, and 5 more
DOCK_DRAGGED_OPACITY = 0.5
DOCK_REMOVE_POINTER_HOT_SPOT = [10, 10] # its own 5, and 5 for its shadow
DOCK_REFLECTION_OPACITY = 0.315
# The reflection starts this far above the icon picture's lower edge.
DOCK_REFLECTION_OVERLAP = 5
DOCK_REFLECTION_CLIP_BOTTOM = 3
# As a share of the icon's size, at the reflection's foot (the only part that shows).
DOCK_FLOOR_SHADOW_BLUR = 6 / 128
DOCK_REFLECTION_BLUR = 0.09
DOCK_REFLECTION_CONTRAST = 1.45
DOCK_REFLECTION_BRIGHTNESS = 0.2
DOCK_FLOOR_SHADOW = (0.0, 0.25)
DOCK_ICON_SHADOW = (0.0, 0.28)
DOCK_ICON_SHADOW_BLUR = 7
DOCK_ICON_SHADOW_RAISE = 1
# Launch bounce: a parabola, 350 ms up and 350 ms down, 6 + 0.2 (S - 8) high.
DOCK_BOUNCE_HALF_PERIOD_MS = 350
DOCK_BOUNCE_HEIGHT = [0.2, 4.4]
DOCK_BOUNCE_LONGEST_MS = 120000
DOCK_TILE_SLIDE_MS = 270
DOCK_TILE_APPEAR_MS = 350

# --- Controls inside windows (buttons, checkboxes...) ------------------------
# Theme picture name -> the tags of the original control picture.
CONTROL_PICTURES = {
    "button": "pushbutton-clear-regular",
    # Pressed, a push button is blue whether it is the default one or not.
    "button-pressed": "pushbutton-blue-pressed-regular",
    "button-disabled": "pushbutton-clear-disabled-regular",
    "button-default": "pushbutton-blue-regular",
    "button-default-pressed": "pushbutton-blue-pressed-regular",
    # What the default button fades into and back, once a second.
    "button-default-pulse": "pushbutton-blue-pulsed-regular",
    # The App Store's toolbar: the ◀ ▶ capsule, its pressed half, the line
    # between the halves, and the round search field made for toolbars.
    # "active" is the one a window in front draws; the plain tag is darker.
    "toolbar-segments": "tbsegments-active-regular",
    "toolbar-segments-pressed": "tbsegments-pressed-regular",
    "toolbar-segments-inactive": "tbsegments-inactive-regular",
    "toolbar-segments-separator": "tbsegments-active-regular-separator",
    "toolbar-search-field": "textfieldround-active-fortoolbars-regular",
    # The round field elsewhere, such as Spotlight's: its edge is see-through
    # black, so it takes its colour from what is behind it.
    "search-field": "textfieldround-active-regular",
    # The small size, which the About window's buttons have.
    "button-small": "pushbutton-clear-small",
    "button-small-pressed": "pushbutton-blue-pressed-small",
    "button-small-disabled": "pushbutton-clear-disabled-small",
    "checkbox-off": "checkbox-active-clear-off-regular",
    "checkbox-off-pressed": "checkbox-clear-off-pressed-regular",
    "checkbox-off-disabled": "checkbox-clear-disabled-off-regular",
    "checkbox-on": "checkbox-active-blue-onchecked-regular",
    "checkbox-on-pressed": "checkbox-blue-onchecked-pressed-regular",
    "checkbox-on-disabled": "checkbox-clear-disabled-onchecked-regular",
    "checkbox-mixed": "checkbox-active-blue-mixed-regular",
    "radio-off": "radiobutton-active-clear-off-regular",
    "radio-off-pressed": "radiobutton-clear-off-pressed-regular",
    "radio-off-disabled": "radiobutton-clear-disabled-off-regular",
    "radio-on": "radiobutton-active-blue-on-regular",
    "radio-on-pressed": "radiobutton-blue-on-pressed-regular",
    "radio-on-disabled": "radiobutton-clear-disabled-on-regular",
    "text-field": "textfield-active-regular",
    "text-field-disabled": "textfield-disabled-regular",
    "progress-track": "progressindicator-horizontal-regular-track",
    "progress-fill": "progressindicator-activefill-blue-determinate-horizontal-regular",
    "slider-track": "sliders-active-horizontal-regular-track",
    "slider-thumb": "sliders-active-clear-none-regular-thumb",
    "slider-thumb-pressed": "sliders-clear-none-pressed-regular-thumb",
    "slider-thumb-disabled": "sliders-clear-disabled-none-regular-thumb",
    "tab": "tab-clear-horizontal-regular",
    "tab-pressed": "tab-clear-horizontal-pressed-regular",
    "tab-selected": "tab-clear-horizontal-on-regular",
    "tab-selected-pressed": "tab-clear-horizontal-on-pressed-regular",
    "tab-disabled": "tab-clear-disabled-horizontal-regular",
    "tab-pane": "tabpane-alpha",
    "popup": "popup-clear-regular-rightsidebutton",
    "popup-pressed": "popup-clear-pressed-regular-rightsidebutton",
    "popup-disabled": "popup-clear-disabled-regular-rightsidebutton",
    # A tool bar's textured rounded buttons ("tbsegments": a lone button is
    # one segment of a segmented control).
    "tool-button": "tbsegments-active-regular",
    "tool-button-pressed": "tbsegments-pressed-regular",
    "tool-button-disabled": "tbsegments-disabled-regular",
    # The round button with a question mark, as in System Preferences' panes.
    "help-button": "roundbutton-help-regular",
    "help-button-pressed": "roundbutton-help-pressed-regular",
    "help-button-inactive": "roundbutton-help-inactive-regular",
    # Beside a time to set, and the box around a pane's details.
    "stepper": "littlearrows-clear-regular-vertical",
    "stepper-pressed-up": "littlearrows-clear-pressedtop-regular-vertical",
    "stepper-pressed-down": "littlearrows-clear-pressedbottom-regular-vertical",
    "group-box": "groupbox-primary",
}
# The push button's picture (48 by 32) has empty rows, 4 above the body and
# 6 below. The shell's dialogs draw it whole, at its own height.
CONTROL_BUTTON_SLICE = [12, 20, 8, 20]   # top, right, bottom, left
# Toolkits take a picture's edge for the control's edge and centre the label
# between its strips, so for them the empty rows are cut off and the strips
# are the rounded corners alone. Otherwise the button stands too high.
CONTROL_BUTTON_BOX_SLICE = [5, 20, 5, 20]
CONTROL_BUTTON_BOX_PICTURES = ["button", "button-pressed", "button-disabled", "button-default",
                               "button-default-pressed"]
# The small push button: drawn at its own height (27 rows, so the slice's
# zero top/bottom keep it 1:1), it stretches sideways only, between end caps
# of 17 — [VERIFIED] the ArtFile index lists pushbutton-clear-small as three
# columns of widths [17, 10, 17].
ABOUT_BUTTON_SLICE = [0, 17, 0, 17]
CONTROL_INDICATOR_SIZE = [18, 18]        # checkbox and radio pictures
# The slices below (top, right, bottom, left) keep borders, rounded corners
# and shadow room at their size; the pop-up's right slice keeps its arrows.
CONTROL_TEXT_FIELD_SLICE = [3, 2, 1, 2]
CONTROL_PROGRESS_TRACK_SLICE = [1, 1, 2, 1]
CONTROL_SLIDER_TRACK_SLICE = [2, 3, 2, 3]
CONTROL_TAB_SLICE = [5, 6, 6, 6]
CONTROL_TAB_PANE_SLICE = [4, 4, 4, 4]
CONTROL_POPUP_SLICE = [5, 16, 7, 6]
# With a 15-row label, strips of 4 give the original's 23 rows.
CONTROL_TOOL_BUTTON_SLICE = [4, 6, 4, 6]
CONTROL_POPUP_TEXT_INSET = 12
CONTROL_WINDOW_COLOR = "#ededed"


# --- Status pictures -----------------------------------------------------------
# PDF drawings in pure black whose opacity makes the shape.
MENU_EXTRAS = "System/Library/CoreServices/Menu Extras"
WIFI_PICTURES = "System/Library/PrivateFrameworks/CoreWLANKit.framework/Versions/A/Resources"

# freedesktop.org icon name (without "-symbolic") -> the original picture.
STATUS_PICTURES = {
    "audio-volume-muted": f"{MENU_EXTRAS}/Volume.menu/Contents/Resources/Volume1.pdf",
    "audio-volume-low": f"{MENU_EXTRAS}/Volume.menu/Contents/Resources/Volume2.pdf",
    "audio-volume-medium": f"{MENU_EXTRAS}/Volume.menu/Contents/Resources/Volume3.pdf",
    "audio-volume-high": f"{MENU_EXTRAS}/Volume.menu/Contents/Resources/Volume4.pdf",
    "network-wireless-signal-none": f"{WIFI_PICTURES}/AirPort0.pdf",
    "network-wireless-signal-weak": f"{WIFI_PICTURES}/AirPort1.pdf",
    "network-wireless-signal-ok": f"{WIFI_PICTURES}/AirPort2.pdf",
    "network-wireless-signal-good": f"{WIFI_PICTURES}/AirPort3.pdf",
    "network-wireless-signal-excellent": f"{WIFI_PICTURES}/AirPort4.pdf",
    "network-wireless-offline": f"{WIFI_PICTURES}/AirPortOff.pdf",
    "edit-find": "System/Library/CoreServices/Search.bundle/Contents/Resources/MDSearchMenuIcon.pdf",
    "bluetooth-active": f"{MENU_EXTRAS}/Bluetooth.menu/Contents/Resources/Bluetooth_Idle.pdf",
    "bluetooth-connected": f"{MENU_EXTRAS}/Bluetooth.menu/Contents/Resources/Bluetooth_Connected.pdf",
    "bluetooth-disabled": f"{MENU_EXTRAS}/Bluetooth.menu/Contents/Resources/Bluetooth_Off.pdf",
    "battery-good-charging": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryCharging.pdf",
    "battery-full-charged": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryCharged.pdf",
    "battery-missing": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryNone.pdf",
    "media-eject": f"{MENU_EXTRAS}/Eject.menu/Contents/Resources/Eject.pdf",
    "system-users": f"{MENU_EXTRAS}/User.menu/Contents/Resources/UserSwitcher.pdf",
    # The analog clock's face; its hands are drawn on it.
    "clock-face": f"{MENU_EXTRAS}/Clock.menu/Contents/Resources/Clock.pdf",
}

# An empty outline, and a bar of two ends one point wide and a repeating middle.
BATTERY_PIECES = {
    "outline": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryEmpty.pdf",
    "bar_left": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryLevelCapB-L.pdf",
    "bar_middle": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryLevelCapB-M.pdf",
    "bar_right": f"{MENU_EXTRAS}/Battery.menu/Contents/Resources/BatteryLevelCapB-R.pdf",
}
# Where the bar lies in the outline, in points: one point inside its clear
# space, worked out from the pieces' sizes.
BATTERY_BAR_LEFT = 4
BATTERY_BAR_TOP = 3
BATTERY_BAR_WIDTH = 12


# --- Dialogs -------------------------------------------------------------------
# The shut down, restart and log out dialogs' pictures. Each file holds the
# picture at 256 and at 128 pixels; the dialogs show it at 64.
DIALOG_PICTURES_DIR = "System/Library/CoreServices/loginwindow.app/Contents/Resources"
DIALOG_PICTURES = {
    "system-shutdown": "ShutDown.tiff",
    "system-reboot": "Restart.tiff",
    "system-log-out": "LogOut.tiff",
    "system-suspend": "Sleep.tiff",
}
DIALOG_ICON_SIZE = 64

# The Mavericks About window's machine picture, and the separate OS wordmark
# used by the classic panel. Support instead uses System Information's silver
# Apple PNG. The reference Overview uses the silver Cinema Display, not one of
# the iMac icons; Displays keeps its own black LED display.
ABOUT_PICTURE = "com.apple.cinema-display.icns"
ABOUT_PICTURE_SIZE = (248, 248)
ABOUT_BACKGROUND = "#f7f7f7"
ABOUT_OS_PICTURE = "MacOSX.tiff"
ABOUT_OS_PICTURE_SIZE = (214, 124)
ABOUT_DISPLAY_PICTURE = "com.apple.led-cinema-display-27.icns"
ABOUT_GENERIC_DISPLAY_PICTURE = "public.generic-lcd.icns"
# The Displays pane's picture of the display itself (RE_SPEC_DisplaysPane.md
# §10): IOKit's IODisplayCreateInfoDictionary merges the installer's
# System/Library/Displays/Overrides/Icons.plist into each display's info
# dictionary, and MonitorPanel loads the "display-icon" path it names —
# the product entry, then the vendor entry, then the plist's global entry.
DISPLAY_PANE_ICONS_PLIST = "System/Library/Displays/Overrides/Icons.plist"
DISPLAY_PICTURE_SIZE = 226  # Display.nib's _displayImage frame, {226, 226}
# The buttons a Retina screen's sizes are chosen with: Resolution1 is the one
# with the most space, at the right. -[ResolutionButtonCell awakeFromNib].
DISPLAY_PANE_RESOURCES = "System/Library/MonitorPanels/Display.monitorPanel/Contents/Resources"
DISPLAY_RESOLUTIONS = 5
DISPLAY_RESOLUTION_MARKS = {
    "resolution_selected": "Selected", "resolution_hover": "Hover",
    "resolution_line_right": "FadeLineRight",
}
# The Storage tab's drive icon. Verified from System Information.app
# (RE_SPEC, "Storage drive icon"): SPInfoDiskCell setDisk: @0x100007ffe sets
# the cell's 80x80 _iconView to the first partition's image, else
# [NSImage imageNamed:@"HardDisk"]; SPInfoDiskPartition image @0x100008c30
# returns [[NSWorkspace sharedWorkspace] iconForFile: mountPath] (nil for an
# encrypted, locked partition), else GetIconRef(kOnSystemDisk, 'macs',
# 'hdsk'). A volume's Workspace icon resolves through the device's
# IOMediaIcon registry property — a {CFBundleIdentifier, IOBundleResourceFile}
# dictionary — which IOStorageFamily.kext composes from the device's
# Protocol Characteristics (its binary carries "IOMediaIcon",
# "Protocol Characteristics", "CFBundleIdentifier", "IOBundleResourceFile"
# and "Internal.icns"/"External.icns"/"Removable.icns"). An internal disk
# therefore shows this kext's Internal.icns — not CoreTypes' sidebar icon.
IOSTORAGEFAMILY_RESOURCES = "System/Library/Extensions/IOStorageFamily.kext/Contents/Resources"
ABOUT_DISK_PICTURE = "Internal.icns"
ABOUT_SERVICE_PICTURE = "ToolbarUtilitiesFolderIcon.icns"
ABOUT_RESOURCES_PICTURE = "MacOSX.png"
ABOUT_LINK_ARROWS = {
    "Arrow_Right.pdf": "about-arrow-right",
    "Arrow_Right_Selected.pdf": "about-arrow-right-selected",
    "Arrow_Left.pdf": "about-arrow-left",
    "Arrow_Left_Selected.pdf": "about-arrow-left-selected",
}
SYSTEM_INFORMATION_RESOURCES = "Applications/Utilities/System Information.app/Contents/Resources"

# The toolbar's selected-tab well. Verified against AppKit 10.9.5
# disassembly (docs/re/RE_SPEC_SystemInformation_About.md U2b): the About
# This Mac window takes AppKit's Leopard path, which draws the selection
# with CoreUI's ToolbarItemWell widget (state "normal"/"inactive"). CoreUI
# draws that well procedurally — CUIArtFileRenderer::DrawToolbarItemWell
# @0x3df32, five full-height strips (1pt edge columns, 1pt inner columns,
# a middle fill that stretches), each a vertical gradient with stops at 0,
# 0.5 and 1 that is clear at the top and bottom and darkest halfway down;
# the inactive window's ramps carry half the alpha. These are the colours
# it uses (colour blobs @0xcbff0/0xcc0b0/0xcc170, #rrggbbaa), painted by
# Mavericks.qml's ToolbarWellItem; no ArtFile.bin rendition exists.
ABOUT_TAB_WELL = {
    "tab_well_edge_end": "#00000000",
    "tab_well_edge_mid": "#303030b0",
    "tab_well_edge_mid_inactive": "#30303058",
    "tab_well_inner_end": "#00000000",
    "tab_well_inner_mid": "#30303060",
    "tab_well_inner_mid_inactive": "#30303030",
    "tab_well_middle_end": "#50505000",
    "tab_well_middle_mid": "#60606060",
    "tab_well_middle_mid_inactive": "#60606030",
}

# HIToolbox's fallback-path art for the same well, kept for QML that
# predates the tab_well_* keys: this theme picture pxm# 5470,
# "ToolbarSelectionWell", kept in HIToolbox's Extras2.rsrc (nine 7-pixel
# parts in a 3x3 grid, 21x21 in all, each part a 1-bit mask plane followed
# by its premultiplied RGBA pixels). Only a 1x source exists; Qt scales it
# on dense displays. Windows that do not take the Leopard path (HUD or
# custom drawing) are the ones AppKit draws with it.
TOOLBAR_SELECTION_RSRC = ("System/Library/Frameworks/Carbon.framework/Versions/A/"
                          "Frameworks/HIToolbox.framework/Versions/A/Resources/Extras2.rsrc")
TOOLBAR_SELECTION_PXM = 5470
TOOLBAR_SELECTION_PART = 7
TOOLBAR_SELECTION_PARTS = 9


# --- Notifications -------------------------------------------------------------
# A banner's background for one, two and three lines of text, each file at
# both densities.
NOTIFICATION_PICTURES_DIR = "System/Library/CoreServices/NotificationCenter.app/Contents/Resources"
BANNER_BACKGROUNDS = ["banner1line.tiff", "banner2lines.tiff", "banner3lines.tiff"]
# The panel inside each picture, and the shadow round it.
BANNER_BACKGROUND_WIDTH = 65
BANNER_MARGINS = [11, 15, 19, 15]        # top, right, bottom, left
BANNER_HEIGHTS = [36, 48, 64]
BANNER_SLICE = [0, 22, 0, 22]


# --- Application grid ------------------------------------------------------------
APP_GRID_PICTURES = {
    "search-background": "ectl_search_background.png",
    "search-icon": "ectl_search_loupe.png",
    "search-clear": "ectl_search_close.png",
    "icon-shadow": "ecsb_shadow.png",
    "drop-highlight": "ecsb_highlight.png",
}
# The search field stretches sideways between round ends 13 wide.
APP_GRID_SEARCH_SLICE = [0, 13, 0, 13]

WINDOW_OVERVIEW_PICTURES = {
    "selection": "expose-window-selection-big.png",
    "icon-shadow": "wviconshadow.png",
    "desktop-close": "closebox.png",
    "desktop-close-pressed": "closebox_pressed.png",
    "desktop-add": "expose-plus.png",
    "name-plate": "expose-window-label.png",
    "document-selection": "expose-window-selection-small.png",
}
WINDOW_OVERVIEW_NAME_PLATE_SLICE = [11, 11, 11, 11]
WINDOW_OVERVIEW_SELECTION_SLICE = [13, 13, 13, 13]


# --- Desktop picture -----------------------------------------------------------
# System/Library/CoreServices/DefaultDesktop.jpg links to this file.
DESKTOP_PICTURES = "Library/Desktop Pictures"
DEFAULT_DESKTOP_PICTURE = "Wave.jpg"
THEME_DESKTOP_PICTURES = "wallpapers"


# --- Typeface ------------------------------------------------------------------
# The theme carries the fonts its [fonts] table names; a user's font folder
# links to them. Helvetica is the notification list's face.
SYSTEM_FONT_FILE = "System/Library/Fonts/LucidaGrande.ttc"
THEME_FONTS = "fonts"
HELVETICA_FILE = "System/Library/Fonts/Helvetica.dfont"
# The Dashboard's widgets are set in Helvetica Neue, Stickies in Marker Felt.
WIDGET_FONT_FILES = (
    "System/Library/Fonts/HelveticaNeue.dfont",
    "System/Library/Fonts/MarkerFelt.ttc",
    # Dictionary, Movies, and the displays of Unit Converter and ESPN.
    "Library/Fonts/Baskerville.ttc",
    "Library/Fonts/Arial Rounded Bold.ttf",
    "Library/Widgets/Unit Converter.wdgt/UC-LCD.ttf",
    "Library/Widgets/ESPN.wdgt/ESPNTicker.dfont",
)
# What the profiles of Terminal are set in.
TERMINAL_FONT_FILES = (
    "System/Library/Fonts/Menlo.ttc",
    "System/Library/Fonts/Monaco.dfont",
    "System/Library/Fonts/Courier.dfont",
    "Library/Fonts/Andale Mono.ttf",
)


def copy_typeface(root_dir, fonts_dir):
    """Copies the system's font files into the theme, unchanged, and cuts the
    hidden UI face out of the collection under its own family name.

    LucidaGrande.ttc carries four faces: the public "Lucida Grande" Regular
    and Bold (faces 0/1) and the hidden system-UI face (faces 2/3, PostScript
    names .LucidaGrandeUI/.LucidaGrandeUI-Bold) whose name table gives the
    family as "System Font". Fontconfig reads the alternate family entry
    ".Lucida Grande UI" and matches it, but Qt reads only the first family
    value, so a QML font.family of ".Lucida Grande UI" never matches exactly
    and Qt falls back to whatever else claims "System Font" — on a machine
    with another theme's San Francisco fonts installed, that is SF, which is
    what made bold panel and dock text look bloated and wrong. Cutting the
    two hidden faces out as standalone fonts whose family really is
    ".Lucida Grande UI" makes the match exact and independent of every other
    installed font. The whole collection is still copied, unchanged, for the
    public "Lucida Grande" family the classic About panel archives."""
    fonts_dir.mkdir(parents=True, exist_ok=True)
    for name in (SYSTEM_FONT_FILE, HELVETICA_FILE, *WIDGET_FONT_FILES):
        font_file = root_dir / name
        if not font_file.is_file():
            fail(f"{font_file} is missing")

        shutil.copyfile(font_file, fonts_dir / font_file.name)

    extract_ui_typeface(root_dir / SYSTEM_FONT_FILE, fonts_dir)


UI_FACE_FILES = {"Regular": "LucidaGrandeUI.ttf", "Bold": "LucidaGrandeUI-Bold.ttf"}


def extract_ui_typeface(collection_file, fonts_dir):
    """Writes the hidden .LucidaGrandeUI faces as standalone fonts whose
    family name is really ".Lucida Grande UI" (see copy_typeface)."""
    try:
        from fontTools.ttLib import TTCollection
    except ImportError:
        fail("python-fonttools is required to cut the UI face out of "
             f"{collection_file.name}")

    collection = TTCollection(str(collection_file), lazy=True)
    found = set()
    for font in collection.fonts:
        name_table = font["name"]
        postscript = name_table.getDebugName(6) or ""
        if not postscript.startswith(".LucidaGrandeUI"):
            continue
        bold = "Bold" in postscript
        style = "Bold" if bold else "Regular"
        family = ".Lucida Grande UI"
        full = family + (" Bold" if bold else "")
        for name_id in (1, 2, 3, 4, 6, 16, 17):
            name_table.removeNames(nameID=name_id)
        for name_id, value in ((1, family), (2, style), (3, f"{full};darwinism"),
                               (4, full), (6, postscript), (16, family), (17, style)):
            name_table.setName(value, name_id, 3, 1, 0x409)  # Windows, Unicode
            name_table.setName(value, name_id, 1, 0, 0)      # Macintosh, Roman
        # Apple's faces carry usWeightClass 500/600; Qt maps those to
        # Medium/DemiBold, so a bold request would not match exactly and could
        # be synthetically emboldened on top of the real Bold face. The style
        # bits (fsSelection, macStyle) are already correct; normalise the
        # weight class to the standard 400/700 so the match is exact.
        font["OS/2"].usWeightClass = 700 if bold else 400
        font.save(str(fonts_dir / UI_FACE_FILES[style]))
        found.add(style)
    if found != set(UI_FACE_FILES):
        fail(f"{collection_file} does not carry both .LucidaGrandeUI faces "
             f"(found: {sorted(found) or 'none'})")


def copy_desktop_pictures(source_dir, pictures_dir):
    """Copies the system's desktop pictures into the theme, unchanged."""
    if not (source_dir / DEFAULT_DESKTOP_PICTURE).is_file():
        fail(f"{source_dir / DEFAULT_DESKTOP_PICTURE} is missing")

    pictures_dir.mkdir(parents=True, exist_ok=True)
    for picture in sorted(source_dir.glob("*.jpg")):
        shutil.copyfile(picture, pictures_dir / picture.name)


def copy_shared_art(artwork_dir, images_dir, entry, name):
    """Copies one shared art entry, at both sizes, into the theme as NAME."""
    for suffix, theme_suffix in (("1x", ""), ("2x", "@2x")):
        source = artwork_dir / "sartfile" / f"{entry:03d}-{suffix}.png"
        if not source.is_file():
            fail(f"{source} is missing. Decode SArtFile.bin first.")
        shutil.copyfile(source, images_dir / f"{name}{theme_suffix}.png")


def make_logo_mask(root, images_dir):
    """Writes the logo's mask, at both sizes: its colour channels, and beside them its alpha.

    Two opaque halves, since a picture's colours are lost where it is clear.
    """
    server = MachO(root / WINDOW_SERVER)
    addresses = {symbol.name: symbol.address for symbol in server.symbols}
    for suffix, (symbol, width, height) in LOGO_MASKS.items():
        if symbol not in addresses:
            fail(f"{root / WINDOW_SERVER} holds no {symbol}")
        data = server.bytes_at(addresses[symbol], width * height * 4)
        mask = Image.frombytes("RGBA", (width, height), data).transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        halves = Image.new("RGB", (2 * width, height))
        halves.paste(Image.merge("RGB", mask.split()[:3]), (0, 0))
        halves.paste(mask.getchannel("A").convert("RGB"), (width, 0))
        halves.save(images_dir / f"panel-logo-mask{suffix}.png")


def titlebar_fill(stops, lines, rows):
    """The fill of a title bar of `rows` rows, with the two lines that end it.

    `stops` are (place, grey) from the top (0) to the bottom (1). The lines
    are part of the fill, so the bar stays `rows` high with them; two stops
    at one place make a hard edge.
    """
    def grey_at(place):
        for (start, first), (end, last) in zip(stops, stops[1:]):
            if place <= end:
                return first + (last - first) * (place - start) / (end - start)
        return stops[-1][1]

    black, white = lines
    lighter, darker = (rows - 2) / rows, (rows - 1) / rows
    filled = [stop for stop in stops if stop[0] < lighter] + [(lighter, grey_at(lighter))]
    filled += [(place, grey + (255 - grey) * white)
               for place, grey in ((lighter, grey_at(lighter)), (darker, grey_at(darker)))]
    filled += [(place, grey_at(place) * (1 - black)) for place in (darker, 1)]
    colors = ", ".join('"#' + f"{round(grey):02x}" * 3 + '"' for _, grey in filled)
    places = ", ".join(f"{place:.9g}" for place, _ in filled)
    return (f'{{ gradient = [{colors}], positions = [{places}], '
            f'overlay = {{ image = "images/titlebar-noise.png", '
            f'opacity = {TITLEBAR_NOISE_OPACITY}, blend = "overlay" }} }}')


def copy_dock_pictures(resources_dir, images_dir):
    """Copies the Dock's own pictures, at both densities, unchanged."""
    for original_name, theme_name in DOCK_PICTURES.items():
        for suffix in ("", "@2x"):
            source = resources_dir / f"{original_name}{suffix}.png"
            if not source.is_file():
                fail(f"{source} is missing")
            shutil.copyfile(source, images_dir / f"{theme_name}{suffix}.png")


def copy_fan_shadow(resources_dir, images_dir):
    """The shadow behind a fan's entries, which exists at one density only."""
    source = resources_dir / "stackitemshadow.png"
    if not source.is_file():
        fail(f"{source} is missing")
    shutil.copyfile(source, images_dir / "dock-folder-item-shadow.png")


def join_scroll_thumb(resources_dir, images_dir):
    """Stacks the scroll bar's pieces into dock-folder-scroll-thumb.png."""
    pieces = []
    for name in DOCK_SCROLL_THUMB_PIECES:
        source = resources_dir / f"{name}.png"
        if not source.is_file():
            fail(f"{source} is missing")
        pieces.append(Image.open(source).convert("RGBA"))
    joined = Image.new("RGBA", (max(piece.width for piece in pieces), sum(piece.height for piece in pieces)))
    top = 0
    for piece in pieces:
        joined.paste(piece, (0, top))
        top += piece.height
    joined.save(images_dir / "dock-folder-scroll-thumb.png")


# The report context menu's background: CoreUI's menu-allround facet, decoded
# from ArtFile.bin by artfile.py. System Information loads it from the theme
# directory; no Apple file is kept in the repository.
MENU_BACKGROUND_TAGS = "menu-allround"


def copy_menu_pictures(artwork_dir, images_dir):
    """Copies the menu background facet into the theme, at both densities.

    The decoded pictures are named "NUMBER-tags.png" and found by their tags,
    as the control pictures are.
    """
    for folder, suffix in (("artfile-1x", ""), ("artfile-2x", "@2x")):
        matches = list((artwork_dir / folder).glob(f"*-{MENU_BACKGROUND_TAGS}.png"))
        # "menu-allround" must not also match a longer tag ending in it.
        matches = [path for path in matches if path.name.split("-", 1)[1] == f"{MENU_BACKGROUND_TAGS}.png"]
        if len(matches) != 1:
            fail(f"expected one picture tagged {MENU_BACKGROUND_TAGS} in {artwork_dir / folder}, "
                 f"found {len(matches)}")
        shutil.copyfile(matches[0], images_dir / f"menu-allround{suffix}.png")


def copy_control_pictures(artwork_dir, images_dir):
    """Copies the control pictures named in CONTROL_PICTURES, at both densities.

    The decoded pictures are named "NUMBER-tags.png" and found by their tags.
    """
    controls_dir = images_dir / "controls"
    controls_dir.mkdir(parents=True, exist_ok=True)
    for theme_name, tags in CONTROL_PICTURES.items():
        for folder, suffix in (("artfile-1x", ""), ("artfile-2x", "@2x")):
            matches = list((artwork_dir / folder).glob(f"*-{tags}.png"))
            # "pushbutton-clear-regular" must not also match "...-inset-...-regular".
            matches = [path for path in matches if path.name.split("-", 1)[1] == f"{tags}.png"]
            if len(matches) != 1:
                fail(f"expected one picture tagged {tags} in {artwork_dir / folder}, found {len(matches)}")
            shutil.copyfile(matches[0], controls_dir / f"{theme_name}{suffix}.png")


# --- The App Store's toolbar glyphs ----------------------------------------------
# Shared art entries: AppKit's ◀ and ▶ (the "go left" and "go right" templates)
# and the search field's magnifier. They are black shapes; AppKit paints them
# as it draws them. Measured in the reference VM's App Store toolbar: a
# usable arrow runs from TOOLBAR_GLYPH_TOP at its top to TOOLBAR_GLYPH_BOTTOM
# at its bottom, with a light copy one point lower as an embossed edge; one
# with nowhere to go is lighter; the magnifier is one grey.
TOOLBAR_GLYPH_ENTRIES = {"back": 127, "forward": 128, "search": 295}
TOOLBAR_GLYPH_TOP = (0x2d, 0x2d, 0x2d)
TOOLBAR_GLYPH_BOTTOM = (0x80, 0x80, 0x80)
TOOLBAR_GLYPH_DISABLED_TOP = (0x70, 0x70, 0x70)
TOOLBAR_GLYPH_DISABLED_BOTTOM = (0xa8, 0xa8, 0xa8)
TOOLBAR_GLYPH_EMBOSS = (255, 255, 255, 110)
SEARCH_ICON_COLOR = (0x74, 0x74, 0x74)


def paint_glyph(shape, top, bottom, emboss=None, density=1):
    """The template `shape` filled from colour `top` to `bottom`, with an
    `emboss` colour showing one point under it, if given."""
    shape = shape.convert("RGBA")
    width, height = shape.size
    extra = density if emboss else 0
    painted = Image.new("RGBA", (width, height + extra), (0, 0, 0, 0))
    if emboss:
        light = Image.new("RGBA", shape.size, emboss[:3] + (0,))
        light.putalpha(shape.getchannel("A").point(lambda alpha: alpha * emboss[3] // 255))
        painted.alpha_composite(light, (0, density))
    gradient = Image.new("RGBA", shape.size)
    for y in range(height):
        share = y / max(1, height - 1)
        colour = tuple(round(a + (b - a) * share) for a, b in zip(top, bottom))
        gradient.paste(colour + (255,), (0, y, width, y + 1))
    gradient.putalpha(shape.getchannel("A"))
    painted.alpha_composite(gradient, (0, 0))
    return painted


def make_toolbar_glyphs(artwork_dir, images_dir):
    """Writes images/app_store/: back, forward and their -disabled forms, and search."""
    target = images_dir / "app_store"
    target.mkdir(parents=True, exist_ok=True)
    for suffix, theme_suffix, density in (("1x", "", 1), ("2x", "@2x", 2)):
        shapes = {}
        for name, entry in TOOLBAR_GLYPH_ENTRIES.items():
            source = artwork_dir / "sartfile" / f"{entry:03d}-{suffix}.png"
            if not source.is_file():
                fail(f"{source} is missing. Decode SArtFile.bin first.")
            shapes[name] = Image.open(source)
        for name in ("back", "forward"):
            paint_glyph(shapes[name], TOOLBAR_GLYPH_TOP, TOOLBAR_GLYPH_BOTTOM, TOOLBAR_GLYPH_EMBOSS,
                        density).save(target / f"{name}{theme_suffix}.png")
            paint_glyph(shapes[name], TOOLBAR_GLYPH_DISABLED_TOP, TOOLBAR_GLYPH_DISABLED_BOTTOM,
                        TOOLBAR_GLYPH_EMBOSS, density).save(target / f"{name}-disabled{theme_suffix}.png")
        paint_glyph(shapes["search"], SEARCH_ICON_COLOR, SEARCH_ICON_COLOR).save(target / f"search{theme_suffix}.png")


# System Preferences' ◀ and ▶ are smaller ones than the App Store's: SArtFile
# 134 and 165, found by laying every template of that size over the pixels of
# 10-9-Mavericks-System-Preferences-Dock.png. AppKit engraves them: a gradient,
# with the shadow of the shape's own edge falling into it and a light edge
# under it. An arrow with nowhere to go is the same at half strength. The
# numbers are fitted to that screenshot and to ...-0.png.
SETTINGS_ARROW_ENTRIES = {"back": 134, "forward": 165}
SETTINGS_ARROW_TOP = 117
SETTINGS_ARROW_BOTTOM = 136
SETTINGS_ARROW_SHADOW = 0.83
SETTINGS_ARROW_SHADOW_BLUR = 0.575
SETTINGS_ARROW_LIGHT = 0.27
SETTINGS_ARROW_DISABLED_OPACITY = 0.555


def engrave_glyph(shape, density, top=SETTINGS_ARROW_TOP, bottom=SETTINGS_ARROW_BOTTOM,
                  shadow=SETTINGS_ARROW_SHADOW, blur=SETTINGS_ARROW_SHADOW_BLUR, light=SETTINGS_ARROW_LIGHT,
                  opacity=1.0):
    """The template `shape` as AppKit engraves it into a bar, with a point of
    room around it. `blur` is in points, `top` and `bottom` are greys."""
    room = density
    size = (shape.width + 2 * room, shape.height + 2 * room)
    alpha = Image.new("L", size)
    alpha.paste(shape.convert("RGBA").getchannel("A"), (room, room))

    # Outside the shape, a point lower: what falls into it as shadow.
    outside = Image.new("L", size, 255)
    outside.paste(alpha.point(lambda value: 255 - value), (0, density))
    outside = outside.filter(ImageFilter.GaussianBlur(blur * density))

    grey = Image.new("L", size)
    for y in range(size[1]):
        share = min(1, max(0, (y - room) / max(1, shape.height - 1)))
        grey.paste(round(top + (bottom - top) * share), (0, y, size[0], y + 1))
    grey = ImageChops.multiply(grey, outside.point(lambda value: round(255 - value * shadow)))

    engraved = Image.new("RGBA", size, (255, 255, 255, 0))
    lit = Image.new("L", size)
    lit.paste(alpha.point(lambda value: round(value * light)), (0, density))
    engraved.putalpha(lit)
    face = Image.merge("RGBA", (grey, grey, grey, alpha))
    engraved.alpha_composite(face)
    engraved.putalpha(engraved.getchannel("A").point(lambda value: round(value * opacity)))
    return engraved


def make_settings_arrows(artwork_dir, images_dir):
    """Writes images/settings/: back and forward, and their -disabled forms."""
    target = images_dir / "settings"
    target.mkdir(parents=True, exist_ok=True)
    for suffix, theme_suffix, density in (("1x", "", 1), ("2x", "@2x", 2)):
        for name, entry in SETTINGS_ARROW_ENTRIES.items():
            source = artwork_dir / "sartfile" / f"{entry:03d}-{suffix}.png"
            if not source.is_file():
                fail(f"{source} is missing. Decode SArtFile.bin first.")
            with Image.open(source) as shape:
                engrave_glyph(shape, density).save(target / f"{name}{theme_suffix}.png")
                engrave_glyph(shape, density, opacity=SETTINGS_ARROW_DISABLED_OPACITY).save(
                    target / f"{name}-disabled{theme_suffix}.png")


# --- The App Store's tabs ----------------------------------------------------------
# The store's own toolbar icons, black shapes in StoreUI. Its toolbar now
# comes from Apple's servers without them, so they were measured in an
# NSToolbar made in the reference VM to hold them, in the icon-and-name mode
# the store used. AppKit paints them as it paints ◀ and ▶ (paint_glyph,
# TOOLBAR_GLYPH_*), at their own size. 10.9's store has no Installed tab;
# it gets the price tag of Purchased, the tab that lists one's apps.
STORE_UI_RESOURCES = "System/Library/PrivateFrameworks/StoreUI.framework/Versions/A/Resources"
TAB_GLYPH_FILES = {"featured": "toolbarFeatured.pdf", "installed": "toolbarPurchased.pdf", "updates": "toolbarUpdates.pdf"}

# The well behind the selected tab, black over the bar: none at the bar's
# top and bottom, rising evenly to its darkest halfway. Its sides have a
# darker line with a softer one inside it. The darkest opacities of the
# line, the inner line and the middle, measured in the same NSToolbar, with
# the window active and with another one in front.
TAB_WELL_HEIGHT = 55
TAB_WELL_OPACITIES = {"": (0.462, 0.255, 0.155), "-inactive": (0.246, 0.137, 0.094)}


def tab_glyph_shapes(root, density):
    """StoreUI's toolbar icons as black shapes, by tab, at `density`."""
    shapes = {}
    with tempfile.TemporaryDirectory() as folder:
        for tab, file_name in TAB_GLYPH_FILES.items():
            drawn = Path(folder) / f"{tab}.png"
            convert_status_picture(root / STORE_UI_RESOURCES / file_name, drawn, density)
            shapes[tab] = Image.open(drawn).convert("RGBA")
    return shapes


def make_tab_glyphs(root, images_dir):
    """Writes images/app_store/TAB.png for each tab, and TAB-disabled.png for a
    window that isn't the active one, as ◀ ▶ have."""
    target = images_dir / "app_store"
    for theme_suffix, density in (("", 1), ("@2x", 2)):
        for tab, shape in tab_glyph_shapes(root, density).items():
            paint_glyph(shape, TOOLBAR_GLYPH_TOP, TOOLBAR_GLYPH_BOTTOM, TOOLBAR_GLYPH_EMBOSS,
                        density).save(target / f"{tab}{theme_suffix}.png")
            paint_glyph(shape, TOOLBAR_GLYPH_DISABLED_TOP, TOOLBAR_GLYPH_DISABLED_BOTTOM, TOOLBAR_GLYPH_EMBOSS,
                        density).save(target / f"{tab}-disabled{theme_suffix}.png")


def make_tab_wells(images_dir):
    """Writes images/app_store/tab-selected.png and its -inactive form: five
    points wide, a side's two lines on each side of the middle, which
    stretches."""
    target = images_dir / "app_store"
    for state, (line, inner_line, middle) in TAB_WELL_OPACITIES.items():
        for theme_suffix, density in (("", 1), ("@2x", 2)):
            columns = [line, inner_line, middle, inner_line, line]
            height = TAB_WELL_HEIGHT * density
            well = Image.new("RGBA", (len(columns) * density, height))
            for y in range(height):
                share = 1 - abs(2 * (y + 0.5) / height - 1)
                for column, opacity in enumerate(columns):
                    shade = Image.new("RGBA", (density, 1), (0, 0, 0, round(255 * opacity * share)))
                    well.paste(shade, (column * density, y))
            well.save(target / f"tab-selected{state}{theme_suffix}.png")


def trim_toolbar_separator(images_dir):
    """Keeps only the dark line of the ◀ ▶ separator. AppKit draws the picture
    between two segments, with their border rows and light edges; ours goes
    over one capsule that has its own, so those would show twice."""
    for suffix, density in (("", 1), ("@2x", 2)):
        file = images_dir / "controls" / f"toolbar-segments-separator{suffix}.png"
        picture = Image.open(file)
        middle = picture.width // 2 - density // 2
        picture.crop((middle, density, middle + density, picture.height - 2 * density)).save(file)


# AppKit draws a pop-up button of two pictures: "popup" (above), square at its
# left, and a label end with the round corners there — [VERIFIED] on the pixels
# of 10-9-Mavericks-System-Preferences-General.png.
POPUP_LABEL_ENDS = {
    "popup-button": ("popup", "popup-labelend-regular-rightsidebutton"),
    "popup-button-pressed": ("popup-pressed", "popup-labelend-pressed-regular-rightsidebutton"),
    "popup-button-disabled": ("popup-disabled", "popup-disabled-labelend-regular-rightsidebutton"),
}
POPUP_LABEL_END_WIDTH = 6


def join_popup_buttons(artwork_dir, images_dir):
    """Writes the whole pop-up buttons, after copy_control_pictures."""
    controls_dir = images_dir / "controls"
    for theme_name, (rest_name, tags) in POPUP_LABEL_ENDS.items():
        for folder, suffix, density in (("artfile-1x", "", 1), ("artfile-2x", "@2x", 2)):
            matches = [path for path in (artwork_dir / folder).glob(f"*-{tags}.png")
                       if path.name.split("-", 1)[1] == f"{tags}.png"]
            if len(matches) != 1:
                fail(f"expected one picture tagged {tags} in {artwork_dir / folder}, found {len(matches)}")
            end = Image.open(matches[0]).convert("RGBA")
            whole = Image.open(controls_dir / f"{rest_name}{suffix}.png").convert("RGBA")
            if end.height != whole.height:
                fail(f"{matches[0]} is not as high as {rest_name}{suffix}.png")
            # Both begin with empty columns, not equally many.
            into, start = whole.getbbox()[0], end.getbbox()[0]
            width = POPUP_LABEL_END_WIDTH * density
            whole.paste(end.crop((start, 0, start + width, end.height)), (into, 0))
            whole.save(controls_dir / f"{theme_name}{suffix}.png")


def cut_button_boxes(images_dir, plain_dir=None):
    """Writes CONTROL_BUTTON_BOX_PICTURES: the push buttons without their empty
    rows. An appearance that has only some of them gives in `plain_dir` where
    the theme's plain button is."""
    controls_dir = images_dir / "controls"
    for suffix in ("", "@2x"):
        plain = Image.open((plain_dir or images_dir) / "controls" / f"button{suffix}.png").convert("RGBA")
        first_row, last_row = plain.getchannel("A").getbbox()[1::2]
        for name in CONTROL_BUTTON_BOX_PICTURES:
            if plain_dir is not None and not (controls_dir / f"{name}{suffix}.png").is_file():
                continue
            picture = Image.open(controls_dir / f"{name}{suffix}.png").convert("RGBA")
            picture.crop((0, first_row, picture.width, last_row)).save(controls_dir / f"{name}-box{suffix}.png")


# --- The Graphite appearance -------------------------------------------------------
# General's Appearance menu (AppleAquaColorVariant 6 instead of 1). Laid over
# the theme by src/session/themes.py when it is chosen. Every blue or
# red-yellow-green picture of ArtFile.bin has a twin with the tag "graphite"
# in place of "blue" or "colorsryg"; the menus' highlights have their own
# shared art entries. docs/re/RE_SPEC_GeneralPane.md, section 7.
GRAPHITE = "appearances/graphite"
GRAPHITE_TAG = "graphite"
COLORED_TAGS = {"blue", "colorsryg"}
GRAPHITE_SHARED_ART = {"panel-title-highlight": 50, "menu-highlight": 108}

# Colours: [VERIFIED] CoreUI's DrawGradient pairs 0x41 to 0x43 (menus; the
# blue ones are 0x3e to 0x40). A selected row follows the highlight colour instead.
# [VERIFIED] Spotlight's bar is shared art 111 (the blue one 110), its rows are
# the menus'; rings are CoreUI's focus colour 62, Generic RGB #5e6b79 (the blue
# one 61, #4b89d0).
# [INFERRED] The lock field's ring has the blue one's strengths.
GRAPHITE_THEME_TEXT = """# The Graphite appearance: what differs from the theme around this folder.
[window.snap_preview]
color = "#73849940"
border_color = "#738499cc"

[theme_installer]
step_marker_current = { color = "#738499", radius = 5 }
drop_well_ready = { color = "#eff1f3", radius = 10, border = { color = "#738499", width = 2 } }
progress_fill = { color = "#738499", radius = 4 }
stage_running_color = "#738499"

[settings.toolbar]
focus_color = "#707e8b"

[settings.notifications]
selected_row = ["#7b8b9e", "#93a4b5", "#526a83"]

[search]
header_background = { gradient = ["#7e868d", "#7e868d", "#7a828a", "#767e87", "#717a84", "#6d7681", "#69737e", "#68727d"], positions = [0.008, 0.024, 0.234, 0.395, 0.556, 0.718, 0.879, 0.96] }
header_line_color = "#3f4e5c"
highlight = { gradient = ["#727b83", "#7e868e", "#68717c", "#54616c"], positions = [0.025, 0.075, 0.925, 0.975] }

[lock.field]
fill = { gradient = ["#f1f1f1", "#ffffff"], positions = [0.07, 0.44], radius = 2, border = { width = 2, color = "#707e8b78" } }
focus_rings = ["#707e8bd9", "#707e8b8c", "#707e8b3d"]

[menu.search]
bar = { gradient = ["#7e868e", "#7c848c", "#737b85", "#6b747e", "#68717c"], positions = [0.03, 0.2, 0.55, 0.78, 0.95] }
bar_line_color = "#54616c"

[controls]
accent_color = "#738499"
"""


def graphite_picture(folder, name):
    """The Graphite twin of the decoded picture called `name` ("NUMBER-tags.png")
    in `folder`; None for one that is neither blue nor red, yellow or green."""
    tags = Path(name).stem.split("-")[1:]
    if not COLORED_TAGS & set(tags):
        return None
    wanted = sorted(GRAPHITE_TAG if tag in COLORED_TAGS else tag for tag in tags)
    matches = [path for path in folder.glob(f"*-{tags[0]}-*{GRAPHITE_TAG}*.png")
               if sorted(path.stem.split("-")[1:]) == wanted]
    if len(matches) != 1:
        fail(f"expected one Graphite twin of {name} in {folder}, found {len(matches)}")
    return matches[0]


def make_graphite_appearance(root, artwork_dir, output_dir):
    """Writes the pictures and the theme.toml of the Graphite appearance, once
    the theme's own pictures are there."""
    import make_app_assets

    graphite_dir = output_dir / GRAPHITE
    images_dir = graphite_dir / "images"
    controls_dir = images_dir / "controls"
    controls_dir.mkdir(parents=True, exist_ok=True)
    for folder, suffix in (("artfile-1x", ""), ("artfile-2x", "@2x")):
        source_dir = artwork_dir / folder
        files = {image["index"]: image["file"] for image in load_json(source_dir / "index.json")["images"]}
        for pictures, middle in ((BUTTON_PICTURES, ""), (UTILITY_BUTTON_PICTURES, "-utility")):
            for button, states in pictures.items():
                for state, number in states.items():
                    shutil.copyfile(graphite_picture(source_dir, files[number]),
                                    images_dir / f"{button}{middle}-{state}{suffix}.png")
        for name, tags in CONTROL_PICTURES.items():
            twin = graphite_picture(source_dir, f"0-{tags}.png")
            if twin is not None:
                shutil.copyfile(twin, controls_dir / f"{name}{suffix}.png")
    for name, entry in GRAPHITE_SHARED_ART.items():
        copy_shared_art(artwork_dir, images_dir, entry, name)
    write_menu_search_pictures(root, images_dir, tint="graphite")
    cut_button_boxes(images_dir, plain_dir=output_dir / "images")
    make_app_assets.copy_caption_buttons(images_dir, graphite_dir / "app-assets", False)
    (graphite_dir / "theme.toml").write_text(GRAPHITE_THEME_TEXT)


# --- Bandstand's pictures, from iTunes ----------------------------------------------
# iTunes 11 keeps its pictures numbered in resource files (rsrcfile.py):
# iTunes.rsrc at normal size, Images.rsrc and Images2.rsrc at double size,
# each ITUNES_DOUBLE_OFFSET above its twin. Many are strips of states side by
# side or stacked; each picture here is one cell, as (number, box), the box
# at normal size as (left, top, right, bottom).
ITUNES_RESOURCES = "Applications/iTunes.app/Contents/Resources"
ITUNES_NORMAL_FILES = ["iTunes"]
ITUNES_DOUBLE_FILES = ["Images", "Images2"]
ITUNES_DOUBLE_OFFSET = 15000


def cell(width, height, column, row=0):
    """The box of one cell in a grid of `width` by `height` cells."""
    return (column * width, row * height, (column + 1) * width, (row + 1) * height)


# The transport strips have five 30-point cells: without anywhere to go,
# usable, pressed, then the first two again. The play strip has a row each
# for play, pause and stop.
TRANSPORT_CELL = 30
TRANSPORT_STATES = {"-disabled": 0, "": 1, "-pressed": 2}
TRANSPORT_STRIPS = {"previous": (317, 0), "next": (319, 0), "play": (321, 0), "pause": (321, 1)}

MUSIC_PICTURES = {
    "lcd": (150, (0, 0, 464, 60)),
    # The volume slider: its track, and the part up to the knob.
    "volume-track": (353, cell(61, 14, 0)),
    "volume-fill": (353, cell(61, 14, 1)),
    "volume-knob": (355, cell(13, 14, 0)),
    "volume-knob-pressed": (355, cell(13, 14, 1)),
    # The LCD's progress bar: the groove, then the played part, which has no
    # right end so that it runs into the groove. Both without the 6 points of
    # empty shadow at their sides, so that the groove's ends are where the
    # knob's ends are.
    "scrubber-track": (160, (6, 0, 28, 21)),
    "scrubber-played": (160, (6, 21, 27, 42)),
    # Its knob, without the mark beside it.
    "scrubber-knob": (8131, (6, 0, 12, 14)),
    # The Up Next button in the LCD: faint, usable, pressed.
    "up-next": (894, cell(18, 23, 1)),
    "up-next-pressed": (894, cell(18, 23, 2)),
    # The selected row: blue, and grey-blue in a window behind.
    "selection": (301, cell(32, 24, 0)),
    "selection-inactive": (301, cell(32, 24, 1)),
}
MUSIC_PICTURES.update({
    name + state: (number, cell(TRANSPORT_CELL, TRANSPORT_CELL, column, row))
    for name, (number, row) in TRANSPORT_STRIPS.items()
    for state, column in TRANSPORT_STATES.items()
})


def itunes_picture(artwork_dir, number, density):
    """iTunes' picture `number` (its normal-size number) at density 1 or 2."""
    if density == 1:
        folders, wanted = ITUNES_NORMAL_FILES, number
    else:
        folders, wanted = ITUNES_DOUBLE_FILES, number + ITUNES_DOUBLE_OFFSET
    for folder in folders:
        source = artwork_dir / "itunes" / folder / f"{wanted}.png"
        if source.is_file():
            return Image.open(source).convert("RGBA")
    fail(f"iTunes has no picture {wanted} in {', '.join(folders)}. Decode its .rsrc files first.")


def make_music_pictures(artwork_dir, images_dir):
    """Writes images/music/: MUSIC_PICTURES cut from iTunes' pictures, at both densities."""
    target = images_dir / "music"
    target.mkdir(parents=True, exist_ok=True)
    for density, suffix in ((1, ""), (2, "@2x")):
        for name, (number, box) in MUSIC_PICTURES.items():
            picture = itunes_picture(artwork_dir, number, density)
            box = tuple(side * density for side in box)
            if box[2] > picture.width or box[3] > picture.height:
                fail(f"iTunes' picture {number} at density {density} is {picture.size}, too small for {box}")
            picture.crop(box).save(target / f"{name}{suffix}.png")


# Pictures that Mavernix's own apps from the App Store (the mavernix-apps
# repository: TextEdit, Activity Monitor, Font Book and the others) draw their
# windows with. They are Mavericks' own, cut into images/apps/APP/ with the
# names the app asks for (NAME.png, and NAME@2x.png where Apple drew one). An
# app that finds one missing draws a stand-in, so a theme without them still
# works. The "ml-" names are the apps' Mountain Lion design: Mavericks still
# carries these few of its pictures.
#
# A source is a number, an entry of the shared art file, or a file of the
# installed system: a .png (with its @2x beside it), a .tiff (its pages are the
# densities), a .pdf (drawn at both), or (file, size) for a picture larger than
# it is shown, scaled to size and twice that. Each file is in needed-files.txt.
APPS_DIR = "Applications"
ACTIVITY_MONITOR_RESOURCES = f"{APPS_DIR}/Utilities/Activity Monitor.app/Contents/Resources"
CALENDAR_RESOURCES = f"{APPS_DIR}/Calendar.app/Contents/Resources"
CALCULATOR_RESOURCES = f"{APPS_DIR}/Calculator.app/Contents/Resources"
CALCULATOR_KEYS_RESOURCES = f"{APPS_DIR}/Calculator.app/Contents/PlugIns/BasicAndSci.calcview/Contents/Resources"
FONT_BOOK_RESOURCES = f"{APPS_DIR}/Font Book.app/Contents/Resources"
MAIL_RESOURCES = f"{APPS_DIR}/Mail.app/Contents/Resources"
NOTES_RESOURCES = f"{APPS_DIR}/Notes.app/Contents/Resources"
PREVIEW_RESOURCES = f"{APPS_DIR}/Preview.app/Contents/Resources"

# Mail's sidebar (its mailboxes' templates, and the marks of its message list).
MAIL_PICTURES = {
    "box-inbox": "InMailboxTemplate", "box-drafts": "DraftsMailboxTemplate", "box-sent": "SentMailboxTemplate",
    "box-trash": "TrashMailboxTemplate", "box-junk": "JunkMailboxTemplate", "box-archive": "ArchiveMailboxTemplate",
    "box-outbox": "ToBeDeliveredMailboxTemplate", "box-flags": "FlagsMailboxTemplate", "folder": "NormalMailboxTemplate",
    "unread": "unread", "flag": "flagged-0", "flag-mavericks": "flagged-0", "attachment": "attachment",
    "junk-mark": "junkMailFlag",
}
# Mail's toolbar, as PDF templates the app tints.
MAIL_TOOLBAR = {
    "tb-getmail": "TB_Get_MailTemplate", "tb-delete": "TB_Delete_Fullscreen", "tb-junk": "TB_JunkTemplate",
    "tb-notjunk": "TB_NotJunkTemplate", "tb-reply": "TB_ReplyTemplate", "tb-replyall": "TB_Reply_AllTemplate",
    "tb-forward": "TB_ForwardTemplate", "tb-archive": "TB_ArchiveTemplate", "tb-attach": "TB_AttachTemplate",
    "tb-fonts": "TB_FontsTemplate", "tb-send": "TB_Send_Fullscreen", "tb-sidebar": "TB_SidebarTemplate",
    "tb-stationery": "TB_StationeryTemplate",
}

APP_PICTURES = {
    # The alignment buttons of the format bar, and its list button.
    "textedit": {"align-0": 118, "align-1": 119, "align-2": 121, "align-3": 120, "list": 142},
    # The toolbar's Quit, Inspect and Action buttons, and Mountain Lion's Inspect and Sample.
    "activity-monitor": {
        "mav-info": 170, "mav-gear": 169,
        "mav-stop": f"{ACTIVITY_MONITOR_RESOURCES}/toolbar_stop.pdf",
        "ml-inspect": (f"{CORETYPES_RESOURCES}/ToolbarInfo.icns", 32),
        "ml-sample": (f"{ACTIVITY_MONITOR_RESOURCES}/Sampler.tiff", 32),
    },
    # The sidebar's collections, the view buttons and the font check's marks.
    "font-book": {
        "ml-info": 153, "mav-info": 170,
        "ml-allfonts": f"{FONT_BOOK_RESOURCES}/all fonts.png",
        "ml-library": f"{FONT_BOOK_RESOURCES}/font_lib.png",
        "ml-collection": f"{FONT_BOOK_RESOURCES}/font collections.png",
        "ml-collection-off": f"{FONT_BOOK_RESOURCES}/disabled font collections.png",
        "ml-enabled": f"{FONT_BOOK_RESOURCES}/EnabledFont.png",
        "ml-pass": f"{FONT_BOOK_RESOURCES}/FBValidationPassIcon.png",
        "ml-warning": f"{FONT_BOOK_RESOURCES}/FBValidationWarningIcon.png",
        "ml-error": f"{FONT_BOOK_RESOURCES}/FBValidationErrorIcon.png",
        "ml-list": f"{FONT_BOOK_RESOURCES}/list.pdf",
        "ml-grid": f"{FONT_BOOK_RESOURCES}/grid.pdf",
        "ml-custom": f"{FONT_BOOK_RESOURCES}/user.pdf",
    },
    # The toolbar.
    "preview": {
        "mav-share": 298,
        "mav-sidebar": f"{PREVIEW_RESOURCES}/TB_contentAndThumbs.pdf",
        "mav-zoomout": f"{PREVIEW_RESOURCES}/TB_zoomOut.pdf",
        "mav-zoomin": f"{PREVIEW_RESOURCES}/TB_zoomIn.pdf",
        "mav-highlight": f"{PREVIEW_RESOURCES}/TB_annotMarkupHighlightTemplate.pdf",
        "mav-rotate": f"{PREVIEW_RESOURCES}/TB_rotate.pdf",
        "mav-edit": f"{PREVIEW_RESOURCES}/TB_edit.pdf",
    },
    # The paper a note is written on, and the button that adds one.
    "notes": {
        "mav-paper": f"{NOTES_RESOURCES}/paper.tiff",
        "mav-add": f"{NOTES_RESOURCES}/whitebutton-add.tiff",
    },
    "mail": {
        **{name: f"{MAIL_RESOURCES}/{source}.tiff" for name, source in MAIL_PICTURES.items()},
        **{name: f"{MAIL_RESOURCES}/{source}.pdf" for name, source in MAIL_TOOLBAR.items()},
    },
    # Mountain Lion's leather, which Mavericks' Calendar still carries.
    "ical": {"ml-leather": f"{CALENDAR_RESOURCES}/LeatherTileStitchless.tiff"},
}


def save_densities(pages, target, name, size=None):
    """Saves `pages` (pictures of one thing at its densities) as NAME.png and,
    if there is one twice its size, NAME@2x.png. With `size`, the largest is
    scaled down to size and to twice that instead."""
    pages = sorted(pages, key=lambda page: page.width)
    if size:
        largest = pages[-1].convert("RGBA")
        for pixels, suffix in ((size, ""), (2 * size, "@2x")):
            picture = largest.copy()
            picture.thumbnail((pixels, pixels), Image.LANCZOS)
            picture.save(target / f"{name}{suffix}.png")
        return
    smallest, largest = pages[0], pages[-1]
    smallest.convert("RGBA").save(target / f"{name}.png")
    if largest.width == 2 * smallest.width:
        largest.convert("RGBA").save(target / f"{name}@2x.png")


def tiff_pages(path):
    """Every page of a .tiff, as separate pictures."""
    with Image.open(path) as picture:
        pages = []
        for page in range(getattr(picture, "n_frames", 1)):
            picture.seek(page)
            pages.append(picture.copy())
        return pages


def make_app_picture(root, artwork_dir, target, name, source):
    """Writes one of APP_PICTURES' pictures into `target`."""
    size = None
    if isinstance(source, tuple):
        source, size = source
    if isinstance(source, int):
        one = artwork_dir / "sartfile" / f"{source:03d}-1x.png"
        if not one.is_file():
            fail(f"{one} is missing. Decode SArtFile.bin first.")
        shutil.copyfile(one, target / f"{name}.png")
        # Not every picture has a double-size one; the app takes the one there is.
        two = artwork_dir / "sartfile" / f"{source:03d}-2x.png"
        if two.is_file():
            shutil.copyfile(two, target / f"{name}@2x.png")
        return
    path = root / source
    if not path.is_file():
        fail(f"{path} is missing")
    if path.suffix == ".pdf":
        for density, suffix in ((1, ""), (2, "@2x")):
            convert_status_picture(path, target / f"{name}{suffix}.png", density)
    elif path.suffix == ".tiff":
        save_densities(tiff_pages(path), target, name, size)
    elif path.suffix == ".png":
        two = path.with_name(f"{path.stem}@2x.png")
        pages = [Image.open(path)] + ([Image.open(two)] if two.is_file() else [])
        save_densities(pages, target, name, size)
    else:
        # An .icns: Pillow opens its largest picture.
        with Image.open(path) as picture:
            save_densities([picture.convert("RGBA")], target, name, size or picture.width // 2)


def make_app_pictures(root, artwork_dir, images_dir):
    """Writes images/apps/APP/: APP_PICTURES, at the densities Apple drew."""
    for app, pictures in APP_PICTURES.items():
        target = images_dir / "apps" / app
        target.mkdir(parents=True, exist_ok=True)
        for name, source in pictures.items():
            make_app_picture(root, artwork_dir, target, name, source)


# Calculator's LCD background is nine @2x TIFF fragments (their TIFF
# descriptions carry the "@2x" names) that LCDBackgroundView draws with
# NSDrawNinePartImage: the corners at their fixed size, the edge and center
# pieces tiled. Each fragment is written at its drawn 2x size as NAME@2x.png
# and at exactly half that (one point per two pixels) as NAME.png, which the
# generic save_densities() cannot express for single-page @2x TIFFs.
CALCULATOR_LCD_PICTURES = {
    "lcd-topleft": (CALCULATOR_RESOURCES, "lcd-topleft.tiff"),
    "lcd-topmid": (CALCULATOR_RESOURCES, "lcd-topmid.tiff"),
    "lcd-topright": (CALCULATOR_RESOURCES, "lcd-topright.tiff"),
    "lcd-leftmid": (CALCULATOR_RESOURCES, "lcd-leftmid.tiff"),
    "lcd-mid": (CALCULATOR_RESOURCES, "lcd-mid.tiff"),
    "lcd-rightmid": (CALCULATOR_RESOURCES, "lcd-rightmid.tiff"),
    "lcd-bottomleft": (CALCULATOR_RESOURCES, "lcd-bottomleft.tiff"),
    "lcd-bottommid": (CALCULATOR_RESOURCES, "lcd-bottommid.tiff"),
    "lcd-bottomright": (CALCULATOR_RESOURCES, "lcd-bottomright.tiff"),
    # The cap of the decimal key where the decimal separator is a comma.
    "comma": (CALCULATOR_KEYS_RESOURCES, "comma.tiff"),
    # The currency-rates attribution logo of the conversion sheet.
    "Yahoologo": (CALCULATOR_RESOURCES, "Yahoologo.tiff"),
}


# Its keys are AppKit's textured square buttons, and its window has the metal
# look of textured windows (docs/re/RE_SPEC_Calculator.md, "Metal window and
# key art"): CoreUI's nine-part "metalbutton" art by tags, and the grain that
# lies over the metal by its number in the shared art file. The small size is
# for the programmer mode's segments and its "Hide Binary" button.
CALCULATOR_KEY_PICTURES = {
    "key-active": "metalbutton-active-regular",
    "key-active-on": "metalbutton-active-on-regular",
    "key-pressed": "metalbutton-pressed-regular",
    "key-pressed-on": "metalbutton-on-pressed-regular",
    "key-inactive": "metalbutton-inactive-regular",
    "key-inactive-on": "metalbutton-inactive-on-regular",
    "key-disabled": "metalbutton-disabled-regular",
    "key-small-active": "metalbutton-active-small",
    "key-small-active-on": "metalbutton-active-on-small",
    "key-small-pressed": "metalbutton-pressed-small",
    "key-small-pressed-on": "metalbutton-on-pressed-small",
    "key-small-inactive": "metalbutton-inactive-small",
    "key-small-inactive-on": "metalbutton-inactive-on-small",
    "key-small-separator": "metalbutton-separator-small",
    "key-small-separator-on": "metalbutton-on-separator-small",
    "group-box": "groupbox-primary",
}
CALCULATOR_GRAIN = 112
# The root signs of its keys.
CALCULATOR_KEY_FONT = (CALCULATOR_KEYS_RESOURCES, "CalculatorKeys.ttf")


def make_calculator_pictures(root, artwork_dir, images_dir):
    """Writes images/apps/calculator/: the LCD fragments, the key art and the
    metal grain at 1x and @2x, and the key font."""
    target = images_dir / "apps" / "calculator"
    target.mkdir(parents=True, exist_ok=True)
    for name, (directory, file) in CALCULATOR_LCD_PICTURES.items():
        path = root / directory / file
        if not path.is_file():
            fail(f"{path} is missing")
        with Image.open(path) as picture:
            two_x = picture.convert("RGBA")
        two_x.save(target / f"{name}@2x.png")
        one_x = two_x.resize(
            (max(1, two_x.width // 2), max(1, two_x.height // 2)), Image.LANCZOS)
        one_x.save(target / f"{name}.png")

    for name, tags in CALCULATOR_KEY_PICTURES.items():
        for folder, suffix in (("artfile-1x", ""), ("artfile-2x", "@2x")):
            # Decoded pictures are "NUMBER-tags.png"; the tags must match whole.
            found = [path for path in (artwork_dir / folder).glob(f"*-{tags}.png")
                     if path.name.split("-", 1)[1] == f"{tags}.png"]
            if len(found) != 1:
                fail(f"{artwork_dir / folder} has {len(found)} pictures named {tags}, expected one")
            shutil.copyfile(found[0], target / f"{name}{suffix}.png")
    make_app_picture(root, artwork_dir, target, "metal-grain", CALCULATOR_GRAIN)

    font = root.joinpath(*CALCULATOR_KEY_FONT)
    if not font.is_file():
        fail(f"{font} is missing")
    shutil.copyfile(font, target / font.name)


def convert_status_picture(pdf_file, target, density):
    """Draws one of the original status pictures, stored as PDF, as a PNG.

    One PDF point is one pixel at density 1, so 72 dpi times the density.
    """
    if not pdf_file.is_file():
        fail(f"{pdf_file} is missing")
    result = subprocess.run(
        ["pdftocairo", "-png", "-transp", "-singlefile", "-r", str(72 * density),
         str(pdf_file), str(target.with_suffix(""))],
        capture_output=True, text=True,
    )
    if result.returncode != 0:
        fail(f"pdftocairo could not convert {pdf_file}: {result.stderr.strip()}")


KEYBOARD_LAYOUTS = ("System/Library/Keyboard Layouts/AppleKeyboardLayouts.bundle/Contents/Resources/"
                    "AppleKeyboardLayouts-L.dat")

# The on-screen volume display's loudspeaker, white, as PDF.
VOLUME_DISPLAY_DIR = "System/Library/LoginPlugins/BezelServices.loginPlugin/Contents/Resources/BezelUI/HiDPI"
VOLUME_DISPLAY_PICTURES = {"volume": "Volume.pdf", "muted": "Mute.pdf"}


def make_volume_display_pictures(root, images_dir):
    """Writes the volume display's two pictures, at both densities."""
    for name, source in VOLUME_DISPLAY_PICTURES.items():
        for density, suffix in ((1, ""), (2, "@2x")):
            convert_status_picture(root / VOLUME_DISPLAY_DIR / source,
                                   images_dir / f"volume-display-{name}{suffix}.png", density)


def make_status_pictures(root, images_dir, pictures=STATUS_PICTURES):
    """Writes the panel's status pictures; returns {icon name: theme path}."""
    status_dir = images_dir / "status"
    status_dir.mkdir(parents=True, exist_ok=True)
    icons = {}
    for icon_name, source in pictures.items():
        file_name = Path(source).stem.lower().replace("_", "-") + ".png"
        for density, suffix in ((1, ""), (2, "@2x")):
            target = status_dir / file_name.replace(".png", f"{suffix}.png")
            if not target.is_file():
                convert_status_picture(root / source, target, density)
        icons[icon_name] = f"images/status/{file_name}"

    # The battery at each level is put together from pieces.
    pieces = {}
    for piece, source in BATTERY_PIECES.items():
        for density, suffix in ((1, ""), (2, "@2x")):
            target = status_dir / f"battery-piece-{piece}{suffix}.png"
            convert_status_picture(root / source, target, density)
            pieces[(piece, density)] = Image.open(target).convert("RGBA")
            target.unlink()
    left, top, width = BATTERY_BAR_LEFT, BATTERY_BAR_TOP, BATTERY_BAR_WIDTH
    for level in range(0, 101, 10):
        bar_width = round(width * level / 100)
        for density, suffix in ((1, ""), (2, "@2x")):
            picture = pieces[("outline", density)].copy()
            cap_width = pieces[("bar_left", density)].width
            bar_pixels = bar_width * density
            for column in range(0, bar_pixels, cap_width):
                if column == 0:
                    piece = "bar_left"
                elif column + cap_width >= bar_pixels:
                    piece = "bar_right"
                else:
                    piece = "bar_middle"
                picture.alpha_composite(pieces[(piece, density)], (left * density + column, top * density))
            picture.save(status_dir / f"battery-level-{level}{suffix}.png")
        icons[f"battery-level-{level}"] = f"images/status/battery-level-{level}.png"
    return icons


def make_dialog_pictures(root, images_dir, sources=DIALOG_PICTURES):
    """Writes the dialogs' pictures; returns {icon name: theme path}.

    The 128-pixel picture serves dense screens; ordinary ones get it halved.
    """
    dialog_dir = images_dir / "dialog"
    dialog_dir.mkdir(parents=True, exist_ok=True)
    icons = {}
    for icon_name, file_name in sources.items():
        source = root / DIALOG_PICTURES_DIR / file_name
        if not source.is_file():
            fail(f"{source} is missing")
        pictures = Image.open(source)
        dense = None
        for frame in range(getattr(pictures, "n_frames", 1)):
            pictures.seek(frame)
            if pictures.size == (2 * DIALOG_ICON_SIZE, 2 * DIALOG_ICON_SIZE):
                dense = pictures.convert("RGBA")
        if dense is None:
            fail(f"{source} holds no picture of {2 * DIALOG_ICON_SIZE} pixels")
        dense.save(dialog_dir / f"{icon_name}@2x.png")
        dense.resize((DIALOG_ICON_SIZE, DIALOG_ICON_SIZE), Image.LANCZOS).save(dialog_dir / f"{icon_name}.png")
        icons[icon_name] = f"images/dialog/{icon_name}.png"
    return icons


def copy_dock_window_icon(root, images_dir):
    """Writes the small window the Dock's menus show before a window's title.

    HIToolbox (_CreateWindowMenuForDock @0x239991) gives each of those items
    the "system-icon" of a window, CoreTypes' GenericWindowIcon.
    """
    source = root / CORETYPES_RESOURCES / "GenericWindowIcon.icns"
    for side, suffix in ((16, ""), (32, "@2x")):
        picture = extract_icns_image(source, side)
        if picture is None:
            fail(f"{source} holds no readable picture")
        if picture.size != (side, side):
            picture = picture.resize((side, side), Image.LANCZOS)
        picture.save(images_dir / f"dock-menu-window{suffix}.png")


# The search in a program's Help menu. The arrow beside a found entry is a tip,
# a middle one point wide and an end; the theme gets it whole.
MENU_SEARCH_DIR = "System/Library/PrivateFrameworks/Shortcut.framework/Versions/A/Resources"
MENU_SEARCH_POINTER_SIZE = (100, 32)


def write_menu_search_pictures(root, images_dir, tint="aqua"):
    source = root / MENU_SEARCH_DIR
    for density, suffix in ((1, ""), (2, "@2x")):
        parts = {}
        for part, name in (("tip", "rightPointer_tip"), ("middle", "pointer_middle"), ("end", "rightPointer_end")):
            file = source / f"{name}-{tint}{suffix}.png"
            if not file.is_file():
                fail(f"{file} is missing")
            parts[part] = Image.open(file).convert("RGBA")
        width, height = (density * side for side in MENU_SEARCH_POINTER_SIZE)
        pointer = Image.new("RGBA", (width, height))
        tip, end = parts["tip"], parts["end"]
        middle = parts["middle"].resize((width - tip.width - end.width, height), Image.NEAREST)
        pointer.paste(tip, (0, 0))
        pointer.paste(middle, (tip.width, 0))
        pointer.paste(end, (width - end.width, 0))
        pointer.save(images_dir / f"menu-search-pointer{suffix}.png")
        if tint == "aqua":
            shutil.copyfile(source / f"menu_icon{suffix}.png", images_dir / f"menu-search-entry{suffix}.png")


def copy_about_pictures(root, images_dir):
    """Writes the Mavericks About window's pictures at both densities.

    The machine, display and repair pictures come from CoreTypes' own icons;
    the Storage tab's drive icon comes from IOStorageFamily.kext, whose
    Internal.icns is what the device's IOMediaIcon property names (see
    ABOUT_DISK_PICTURE). The classic OS wordmark stays separate from
    Support's silver Apple: the dark theme repaints the wordmark's name, not
    the machine.
    """
    for source_dir, source_name, output_name, size in (
        (CORETYPES_RESOURCES, ABOUT_PICTURE, "about", ABOUT_PICTURE_SIZE[0]),
        (CORETYPES_RESOURCES, ABOUT_DISPLAY_PICTURE, "about-display", 256),
        (CORETYPES_RESOURCES, ABOUT_GENERIC_DISPLAY_PICTURE, "about-generic-display", 256),
        (IOSTORAGEFAMILY_RESOURCES, ABOUT_DISK_PICTURE, "about-disk", 80),
        (CORETYPES_RESOURCES, ABOUT_SERVICE_PICTURE, "about-service", 64),
    ):
        source = root / source_dir / source_name
        for density, suffix in ((1, ""), (2, "@2x")):
            side = size * density
            # Ask for each density separately: the installer's large icons
            # often hold a 1024-pixel form that a single 256-pixel read misses.
            picture = extract_icns_image(source, side)
            if picture is None:
                fail(f"{source} holds no readable picture")
            resized = picture.resize((side, side), Image.LANCZOS) if picture.size != (side, side) else picture
            resized.save(images_dir / f"{output_name}{suffix}.png")

    source = root / DIALOG_PICTURES_DIR / ABOUT_OS_PICTURE
    if not source.is_file():
        fail(f"{source} is missing")
    width, height = ABOUT_OS_PICTURE_SIZE
    wanted = {(width, height): "about-os.png", (2 * width, 2 * height): "about-os@2x.png"}
    with Image.open(source) as pictures:
        for frame in range(getattr(pictures, "n_frames", 1)):
            pictures.seek(frame)
            if pictures.size in wanted:
                pictures.convert("RGBA").save(images_dir / wanted.pop(pictures.size))
    if wanted:
        fail(f"{source} does not hold the picture at {sorted(wanted)}")

    # Support and the AppleCare box use System Information's own pictures.
    for file_name, output_name in ((ABOUT_RESOURCES_PICTURE, "about-resources"),
                                   ("AppleCareBox.png", "about-applecare")):
        source = root / SYSTEM_INFORMATION_RESOURCES / file_name
        if not source.is_file():
            fail(f"{source} is missing")
        with Image.open(source) as opened:
            picture = opened.convert("RGBA")
        picture.save(images_dir / f"{output_name}.png")
        picture.resize((2 * picture.width, 2 * picture.height), Image.LANCZOS).save(
            images_dir / f"{output_name}@2x.png")

    # SPInfoLinkButton's four states are 14-point PDFs, not push-button art.
    for file_name, output_name in ABOUT_LINK_ARROWS.items():
        source = root / SYSTEM_INFORMATION_RESOURCES / file_name
        for density, suffix in ((1, ""), (2, "@2x")):
            convert_status_picture(source, images_dir / f"{output_name}{suffix}.png", density)


def make_display_pane_pictures(root, images_dir):
    """Writes the Displays pane's display pictures and their lookup table.

    Returns the [settings.display] keys as TOML lines. The pictures are the
    ones the installer's Displays/Overrides/Icons.plist names, each extracted
    once at both densities; the table mirrors the plist's vendors/products
    structure so the pane walks the same fallback chain IOKit walks:
    product entry, then vendor entry, then the plist's global entry
    (RE_SPEC_DisplaysPane.md §10). The plist's board-ids entries name the
    built-in panels' pictures per Mac board id, which no Linux machine
    exposes, so they are not emitted.
    """
    source = root / DISPLAY_PANE_ICONS_PLIST
    if not source.is_file():
        fail(f"{source} is missing")
    with open(source, "rb") as stream:
        icons = plistlib.load(stream)
    vendors = icons.get("vendors") or {}

    named = {}  # picture path in the installed system -> file in the theme

    def picture_file(installed_path):
        if installed_path not in named:
            base = Path(installed_path).name
            stem = base[: -len(".icns")] if base.endswith(".icns") else base
            output = f"display-picture-{stem}"
            for density, suffix in ((1, ""), (2, "@2x")):
                side = DISPLAY_PICTURE_SIZE * density
                picture = extract_icns_image(root / installed_path.lstrip("/"), side)
                if picture is None:
                    fail(f"{installed_path} holds no readable picture")
                if picture.size != (side, side):
                    picture = picture.resize((side, side), Image.LANCZOS)
                picture.save(images_dir / f"{output}{suffix}.png")
            named[installed_path] = f"images/{output}.png"
        return named[installed_path]

    lines = []
    global_picture = vendors.get("display-icon")
    if isinstance(global_picture, str):
        lines.append(f'picture = "{picture_file(global_picture)}"')
    lines.append(f"picture_size = {DISPLAY_PICTURE_SIZE}")
    vendor_lines = []
    product_lines = []
    for vendor_id, entry in vendors.items():
        if not isinstance(entry, dict):
            continue
        own = entry.get("display-icon")
        if isinstance(own, str):
            vendor_lines.append(f'"{str(vendor_id).lower()}" = "{picture_file(own)}"')
        products = entry.get("products") or {}
        for product_id, product_entry in products.items():
            picture = product_entry.get("display-icon") if isinstance(product_entry, dict) else product_entry
            if isinstance(picture, str):
                key = f"{str(vendor_id).lower()}:{str(product_id).lower()}"
                product_lines.append(f'"{key}" = "{picture_file(picture)}"')
    if vendor_lines:
        lines.append("picture_vendors = { " + ", ".join(vendor_lines) + " }")
    if product_lines:
        lines.append("picture_products = { " + ", ".join(product_lines) + " }")
    return lines + make_resolution_pictures(root, images_dir)


def make_resolution_pictures(root, images_dir):
    """Writes the pictures of the Displays pane's resolution buttons. Returns
    their [settings.display] keys as TOML lines."""

    def picture_file(source):
        name = f"display-{source.lower()}"
        path = root / DISPLAY_PANE_RESOURCES / f"{source}.tiff"
        if not path.is_file():
            fail(f"{path} is missing")
        save_densities(tiff_pages(path), images_dir, name)
        return f"images/{name}.png"

    buttons = ", ".join(f'"{picture_file(f"Resolution{number + 1}")}"' for number in range(DISPLAY_RESOLUTIONS))
    return [f"resolution_pictures = [{buttons}]"] + [
        f'{key} = "{picture_file(source)}"' for key, source in DISPLAY_RESOLUTION_MARKS.items()]


def decode_pxm_list(blob):
    """Assembles a HIToolbox pxm# picture list into one RGBA image.

    The header holds the part size (7 here) and the part count; each part is
    a 1-bit mask plane, one big-endian word per row, most significant bit
    first, then the part's pixels as premultiplied RGBA, alpha last. The
    parts tile the picture row-major in a square grid. A part whose mask
    bit is clear leaves its pixel transparent.
    """
    header = 0x18
    if len(blob) < header:
        fail("the pxm# resource is shorter than its header")
    # Five little-endian u16s at offset 2: flags, then the part's bounds
    # (top, left, bottom, right), here 0, 0, 7, 7; the part count follows
    # at 0x16. The bounds read as the part's height and width.
    _flags, _top, _left, bottom, right = struct.unpack_from("<HHHHH", blob, 2)
    (count,) = struct.unpack_from("<H", blob, 0x16)
    if (bottom, right) != (TOOLBAR_SELECTION_PART, TOOLBAR_SELECTION_PART) \
            or count != TOOLBAR_SELECTION_PARTS:
        fail(f"the pxm# resource holds {count} parts of {bottom}x{right} pixels, "
             f"not {TOOLBAR_SELECTION_PARTS} of {TOOLBAR_SELECTION_PART}")
    side = TOOLBAR_SELECTION_PART
    mask_size = ((side + 15) >> 4) * side * 2
    pixel_size = side * side * 4
    if header + count * (mask_size + pixel_size) != len(blob):
        fail("the pxm# resource's length does not match its header")

    grid = int(count ** 0.5)
    if grid * grid != count:
        fail(f"the pxm# resource's {count} parts do not tile a square")
    picture = Image.new("RGBA", (grid * side, grid * side), (0, 0, 0, 0))
    masks_at = header
    pixels_at = header + count * mask_size
    for index in range(count):
        part_image = Image.new("RGBA", (side, side), (0, 0, 0, 0))
        pixels = part_image.load()
        for y in range(side):
            (mask,) = struct.unpack_from(">H", blob, masks_at + index * mask_size + y * 2)
            for x in range(side):
                if not (mask >> (15 - x)) & 1:
                    continue
                at = pixels_at + index * pixel_size + (y * side + x) * 4
                red, green, blue, alpha = blob[at:at + 4]
                if alpha:
                    # The pixels are premultiplied; PNG wants them straight.
                    red = min(255, round(red * 255 / alpha))
                    green = min(255, round(green * 255 / alpha))
                    blue = min(255, round(blue * 255 / alpha))
                pixels[x, y] = (red, green, blue, alpha)
        picture.paste(part_image, ((index % grid) * side, (index // grid) * side))
    return picture


def copy_toolbar_selection_picture(root, images_dir):
    """Writes the toolbar's selected-tab well from HIToolbox's Extras2.rsrc."""
    source = root / TOOLBAR_SELECTION_RSRC
    if not source.is_file():
        fail(f"{source} is missing")
    pictures = dict(rsrcfile.resources(source.read_bytes(), b"pxm#"))
    if TOOLBAR_SELECTION_PXM not in pictures:
        fail(f"{source} holds no pxm# resource {TOOLBAR_SELECTION_PXM}")
    decode_pxm_list(pictures[TOOLBAR_SELECTION_PXM]).save(images_dir / "about-tab-selected.png")


def tiff_frame(source, width):
    """The picture of the given width out of a TIFF file that holds several."""
    if not source.is_file():
        fail(f"{source} is missing")
    pictures = Image.open(source)
    for frame in range(getattr(pictures, "n_frames", 1)):
        pictures.seek(frame)
        if pictures.width == width:
            return pictures.convert("RGBA")
    fail(f"{source} holds no picture {width} wide")


# The notification list's pictures: the original file and the width of its
# density-1 picture (each file also holds one twice as large).
NOTIFICATION_LIST_PICTURES = {
    "list-section": ("headerTile.tiff", 10),
    "list-close": ("close.tiff", 17),
    "list-close-pressed": ("closePressed.tiff", 17),
    "list-unread": ("unread_list.tiff", 12),
    "list-status": ("menuitemNormal.tiff", 27),
    "list-status-quiet": ("menuitemMute.tiff", 27),
    "list-status-lit": ("menuitemPressed.tiff", 27),
    "list-settings": ("NCprefs.tiff", 24),
    "list-divider": ("divider_lines.tiff", 1),
    "alert-menu-arrow": ("popdownArrow.tiff", 6),
    # The Do Not Disturb switch: what slides (ON left, OFF right), the shape it
    # shows through, the inner shadow over it and the knob.
    "list-switch-words": ("switch_onOff.tiff", 108),
    "list-switch-shape": ("switch_mask.tiff", 23),
    "list-switch-shade": ("switch_overlay.tiff", 23),
    "list-switch-knob": ("switch_knob.tiff", 26),
    "list-switch-knob-pressed": ("switch_knobPressed.tiff", 26),
}


def copy_notification_list_pictures(root, images_dir):
    """Copies the notification list's pictures, at both densities."""
    target_dir = images_dir / "notifications"
    target_dir.mkdir(parents=True, exist_ok=True)
    for name, (file_name, width) in NOTIFICATION_LIST_PICTURES.items():
        source = root / NOTIFICATION_PICTURES_DIR / file_name
        tiff_frame(source, width).save(target_dir / f"{name}.png")
        tiff_frame(source, 2 * width).save(target_dir / f"{name}@2x.png")


def copy_notification_pictures(root, images_dir):
    """Copies the banners' backgrounds, at both densities; returns their theme paths."""
    target_dir = images_dir / "notifications"
    target_dir.mkdir(parents=True, exist_ok=True)
    paths = []
    for file_name in BANNER_BACKGROUNDS:
        source = root / NOTIFICATION_PICTURES_DIR / file_name
        stem = Path(file_name).stem
        tiff_frame(source, BANNER_BACKGROUND_WIDTH).save(target_dir / f"{stem}.png")
        tiff_frame(source, 2 * BANNER_BACKGROUND_WIDTH).save(target_dir / f"{stem}@2x.png")
        paths.append(f"images/notifications/{stem}.png")
    return paths


def copy_app_grid_pictures(resources_dir, images_dir):
    """Copies the application grid's pictures, at both densities."""
    target_dir = images_dir / "app_grid"
    target_dir.mkdir(parents=True, exist_ok=True)
    for theme_name, file_name in APP_GRID_PICTURES.items():
        for suffix in ("", "@2x"):
            source = resources_dir / file_name.replace(".png", f"{suffix}.png")
            if not source.is_file():
                fail(f"{source} is missing")
            shutil.copyfile(source, target_dir / f"{theme_name}{suffix}.png")

    for suffix in ("", "@2x"):
        group_src = resources_dir / f"ecsb_group{suffix}.png"
        if group_src.is_file():
            shutil.copyfile(group_src, target_dir / f"folder-icon{suffix}.png")

        ecsb_drawer = {
            "ecsb_background_tile": "folder-tile",
            "ecsb_border_top": "folder-border-top",
            "ecsb_border_bottom": "folder-border-bottom",
            "ecsb_arrow_top": "folder-arrow-top",
        }
        for src_stem, dst_stem in ecsb_drawer.items():
            src = resources_dir / f"{src_stem}{suffix}.png"
            if src.is_file():
                shutil.copyfile(src, target_dir / f"{dst_stem}{suffix}.png")


# The frames a Web Clip can have lie in its plugin.
WEB_CLIP_FRAMES = "WebClip.plugin/Contents/Resources"


def extract_dashboard_assets(root, images_dir):
    """Copies the Dashboard's artwork: the widgets' own (Library/Widgets) and
    the Dock's grid, close box and exit arrow."""
    dash_dir = images_dir / "dashboard"
    dock_res = root / DOCK_RESOURCES
    for stem in ("closebox", "closebox_pressed", "dbgrid", "exitarrow"):
        for suffix in ("", "@2x"):
            src = dock_res / f"{stem}{suffix}.png"
            if src.is_file():
                dash_dir.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(src, dash_dir / src.name)

    widgets_root = root / "Library" / "Widgets"
    if not widgets_root.is_dir():
        return

    widget_dirs = {
        "Calculator.wdgt": ("calculator", ("Images",)),
        "Calendar.wdgt": ("calendar", ("Images",)),
        "Stickies.wdgt": ("stickies", ("Images",)),
        "World Clock.wdgt": ("clock", ("Images",)),
        "Weather.wdgt": ("weather", ("Images", "Images/Icons", "Images/Icons/moonphases", "Images/Minis")),
        "Contacts.wdgt": ("contacts", ("Images",)),
        "Dictionary.wdgt": ("dictionary", ("Images",)),
        "ESPN.wdgt": ("espn", ("Images", "Images/backgrounds", "Images/buttons", "Images/dividers")),
        "Flight Tracker.wdgt": ("flights", ("img", "img/_scroll", ".")),
        "Movies.wdgt": ("movies", ("img", "img/_scroll", "img/_video_cntl")),
        "Ski Report.wdgt": ("ski", ("Images",)),
        "Stocks.wdgt": ("stocks", ("img",)),
        "Tile Game.wdgt": ("tiles", ("Images",)),
        "Translation.wdgt": ("translation", ("Images",)),
        "Unit Converter.wdgt": ("units", ("Images",)),
        "Web Clip.wdgt": ("webclip", ("Images", WEB_CLIP_FRAMES)),
    }
    for wdgt_name, (dest_name, subdirs) in widget_dirs.items():
        wdgt_path = widgets_root / wdgt_name
        if not wdgt_path.is_dir():
            continue
        for rel_sub in subdirs:
            src_sub = wdgt_path / rel_sub
            if not src_sub.is_dir():
                continue
            # The moon lies in Icons on the original too.
            inner = "frames" if rel_sub == WEB_CLIP_FRAMES else "/".join(Path(rel_sub).parts[1:])
            out_sub = dash_dir / dest_name / inner
            for png in src_sub.glob("*.png"):
                if rel_sub == "Images/Icons" and png.name.startswith("wind"):
                    continue
                out_sub.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(png, out_sub / png.name)
        icon = wdgt_path / "Icon.icns"
        if icon.is_file():
            from make_app_assets import extract_icns_image
            picture = extract_icns_image(icon, 256)
            if picture is not None:
                (dash_dir / "icons").mkdir(parents=True, exist_ok=True)
                picture.save(dash_dir / "icons" / f"{dest_name}.png")

    world = widgets_root / "Flight Tracker.wdgt/img/mercatormap_color.svg"
    if world.is_file():
        (dash_dir / "flights").mkdir(parents=True, exist_ok=True)
        shutil.copyfile(world, dash_dir / "flights" / world.name)

    # What all widgets share: the "i" that turns one over, and its Done button.
    for part in ("ibutton", "button"):
        for picture in (root / "System/Library/WidgetResources" / part).glob("*.png"):
            (dash_dir / "shared").mkdir(parents=True, exist_ok=True)
            shutil.copyfile(picture, dash_dir / "shared" / picture.name)

    # World Clock's daytime face is the picture the Dashboard shows while the
    # widget loads; its hands are drawings.
    clock = widgets_root / "World Clock.wdgt"
    clock_dir = dash_dir / "clock"
    if clock_dir.is_dir():
        for suffix in ("", "@2x"):
            face = clock / f"Default{suffix}.png"
            if face.is_file():
                shutil.copyfile(face, clock_dir / f"ambase{suffix}.png")
        for hand in ("hour", "mins", "secs", "pmhour", "pmmins"):
            drawing = clock / "Images" / f"{hand}.pdf"
            if drawing.is_file():
                for density, suffix in ((1, ""), (2, "@2x"), (4, "@4x")):
                    convert_status_picture(drawing, clock_dir / f"{hand}{suffix}.png", density)


SETTINGS_RESOURCES = "Applications/System Preferences.app/Contents/Resources"
# The lights System Preferences' search throws on the panes it finds: black
# squares, see-through where the light falls. spotlightdim is for each pane
# found, spotlight for the one chosen.
SETTINGS_PICTURES = {
    "spotlight-found": "spotlightdim",
    "spotlight-chosen": "spotlight",
}


def copy_settings_pictures(resources_dir, images_dir):
    """Copies the Settings overview's spotlight, at both densities."""
    target_dir = images_dir / "settings"
    target_dir.mkdir(parents=True, exist_ok=True)
    for theme_name, file_name in SETTINGS_PICTURES.items():
        for suffix in ("", "@2x"):
            source = resources_dir / f"{file_name}{suffix}.png"
            if not source.is_file():
                fail(f"{source} is missing")
            shutil.copyfile(source, target_dir / f"{theme_name}{suffix}.png")


GENERAL_PANE_RESOURCES = "System/Library/PreferencePanes/Appearance.prefPane/Contents/Resources"
# The General pane's own pictures: the swatches in its Appearance menu and the
# line between its sections (LookPref.nib, docs/re/RE_SPEC_GeneralPane.md).
GENERAL_PANE_PICTURES = {
    "appearance-blue": "aqua_blue.tiff",
    "appearance-graphite": "graphite.tiff",
    "divider": "Divider.tiff",
}


def make_general_pane_pictures(resources_dir, images_dir):
    """Writes the General pane's pictures to images/settings/, at both densities."""
    target_dir = images_dir / "settings"
    target_dir.mkdir(parents=True, exist_ok=True)
    for theme_name, file_name in GENERAL_PANE_PICTURES.items():
        source = resources_dir / file_name
        if not source.is_file():
            fail(f"{source} is missing")
        save_densities(tiff_pages(source), target_dir, theme_name)


NOTIFICATIONS_PANE_RESOURCES = "System/Library/PreferencePanes/Notifications.prefPane/Contents/Resources"
# The Notifications pane's own pictures (docs/re/RE_SPEC_NotificationsPane.md):
# the moon in its list, the sample beside Do Not Disturb's settings, and the
# three alert styles.
NOTIFICATIONS_PANE_PICTURES = {
    "notifications-quiet": "ncpref-dnd.tiff",
    "notifications-quiet-sample": "ncpref-dnd-sample.tiff",
    "notifications-style-none": "ncpref-alerts-none.tiff",
    "notifications-style-banner": "ncpref-alerts-banner.tiff",
    "notifications-style-alert": "ncpref-alerts-alert.tiff",
}
# The lozenge behind the chosen style's name comes in three, side by side.
NOTIFICATIONS_PANE_LOZENGE = [f"ncpref-selected-style-{part}.tiff" for part in ("left", "middle", "right")]


def make_notifications_pane_pictures(resources_dir, images_dir):
    """Writes the Notifications pane's pictures to images/settings/, at both densities."""
    target_dir = images_dir / "settings"
    target_dir.mkdir(parents=True, exist_ok=True)
    for file_name in [*NOTIFICATIONS_PANE_PICTURES.values(), *NOTIFICATIONS_PANE_LOZENGE]:
        if not (resources_dir / file_name).is_file():
            fail(f"{resources_dir / file_name} is missing")
    for theme_name, file_name in NOTIFICATIONS_PANE_PICTURES.items():
        save_densities(tiff_pages(resources_dir / file_name), target_dir, theme_name)
    parts = [sorted(tiff_pages(resources_dir / file_name), key=lambda page: page.width)
             for file_name in NOTIFICATIONS_PANE_LOZENGE]
    wholes = []
    for pieces in zip(*parts):
        whole = Image.new("RGBA", (sum(piece.width for piece in pieces), pieces[0].height))
        left = 0
        for piece in pieces:
            whole.paste(piece.convert("RGBA"), (left, 0))
            left += piece.width
        wholes.append(whole)
    save_densities(wholes, target_dir, "notifications-style-mark")


def copy_window_overview_pictures(resources_dir, images_dir):
    """Copies the window overview's pictures, at both densities."""
    target_dir = images_dir / "window_overview"
    target_dir.mkdir(parents=True, exist_ok=True)
    for theme_name, file_name in WINDOW_OVERVIEW_PICTURES.items():
        for suffix in ("", "@2x"):
            source = resources_dir / file_name.replace(".png", f"{suffix}.png")
            if not source.is_file():
                fail(f"{source} is missing")
            shutil.copyfile(source, target_dir / f"{theme_name}{suffix}.png")


def make_input_pictures(root, images_dir):
    """Writes the keyboard layouts' pictures for the input menu; returns {XKB layout: theme path}."""
    source = root / KEYBOARD_LAYOUTS
    if not source.is_file():
        fail(f"{source} is missing")
    try:
        written = keyboard_pictures.write_pictures(source.read_bytes(), images_dir / "input")
    except (ValueError, KeyError, struct.error) as error:
        fail(f"{source} could not be read: {error}")
    return {layout: f"images/input/{name}" for layout, name in written.items()}


def status_icon_lines(icons):
    """The [panel.status.icons] table's lines."""
    return "\n".join(f'"{name}" = "{path}"' for name, path in sorted(icons.items()))


def displayed_grey(grey, opacity):
    """A generic grey (0 to 1, see GENERIC_GREY_GAMMA) as the colour a screen shows."""
    level = round(255 * grey ** (GENERIC_GREY_GAMMA / DISPLAY_GAMMA))
    return f"#{level:02x}{level:02x}{level:02x}{round(255 * opacity):02x}"


def displayed_greys(pairs):
    """Several of them, written as a TOML list."""
    return "[" + ", ".join(f'"{displayed_grey(grey, opacity)}"' for grey, opacity in pairs) + "]"


def button_tables(picture_width):
    """The state lines for each of the window titlebar buttons."""
    lines = []
    for button, states in BUTTON_PICTURES.items():
        lines.append(f"[window.buttons.{button}]")
        for state in states:
            lines.append(f'{state:8} = {{ image = "images/{button}-{state}.png" }}')
        lines.append("")
    lines.append("[window.buttons.fullscreen]")
    for state in ("normal", "hover", "pressed", "inactive", "disabled"):
        lines.append(f'{state:8} = {{ image = "images/fullscreen-{state}.png" }}')
    lines.append("")
    return "\n".join(lines)


def utility_button_tables():
    """The state lines for each utility-window (NSUtilityWindowMask) button.

    Uses the ArtFile 'utilwin' variant2 artwork (17x17 at 1x, 11x11 solid
    circle at offset 3,3), verified against AppKit 10.9.5 NSThemeFrame,
    ArtFile.bin, and the 10.9.5 reference screenshot
    (docs/re/RE_SPEC_Mavericks_Chrome.md §6).
    """
    lines = []
    for button, states in UTILITY_BUTTON_PICTURES.items():
        lines.append(f"[window.buttons.{button}_utility]")
        for state in states:
            lines.append(f'{state:8} = {{ image = "images/{button}-utility-{state}.png" }}')
        lines.append("")
    return "\n".join(lines)


def about_classic_table():
    """The original About This Mac panel, kept beside the Mavericks window.

    Metrics verified against the 10.9.5 reference screenshot
    (re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png,
    2880x1800 Retina, window at physical x=1132..1746, y=250..1008) and
    AboutThisMac.nib (loginwindow English.lproj). All values are logical
    pixels relative to the content area (the 16pt utility title bar sits
    above); the nib archives bottom-left origins, converted here.
    """
    return f"""[about_classic]
# Apple menu's About This Mac: the OS X logo and the original vertical rows.
# System Information's Window menu opens the Mavericks window in [about].
layout = "plain"
width = 307
background = "{CONTROL_WINDOW_COLOR}"
text_color = "#000000"
version_color = "#808080"
footer_color = "#808080"
picture = "images/about-os.png"
picture_size = [{ABOUT_OS_PICTURE_SIZE[0]}, {ABOUT_OS_PICTURE_SIZE[1]}]
# Reference: Apple logo top at window y=45 (content y=29); the MacOSX.tiff
# image (214x124) carries both the logo and the OS X wordmark.
picture_top = 29
# Reference: "Version 10.9.5" glyphs at window y=167.5..175.5 (content 151.5).
version_top = 151
# Reference: Software Update button's visible bevel at window y=188..205
# (content 172..190), 122 wide, centred (x=92.5..214.5). AboutThisMac.nib
# archives both buttons as 133x28 frames at x=87 ({{87,27}},{{133,28}} and
# {{87,49}},{{133,28}}, bottom-left origins); the ArtFile small-button artwork
# (44x27) draws its bevel inset 5 columns from each side and 3 rows from the
# top, so a 133-wide frame shows a 122-wide bevel at frame x+5 — the
# reference's exact span. The item is the frame; its top sits 3 rows above
# the bevel's top border, hence 169, not the bevel's 172.
update_button_top = 169
# Reference: Processor row glyphs at window y=227.5 (content 211.5);
# Memory at 255.5, Startup Disk at 283.5 — pitch 28.
rows_top = 211
row_pitch = 28
row_height = 14
row_gap = 9
side_margin = 20
# Reference: More Info bevel at window y=306..323 (content 290..308), so its
# item top is 287 — rows_bottom (281 with the reference's three rows) + 6.
more_button_gap = 6
# Reference: footer glyphs at window y=342..364.5 (content 326..348.5); the
# footer column starts at 326 = the More Info item top (287) + its height
# (27) + 12, which keeps the window the reference's 379 tall.
footer_gap = 12
footer_pitch = 13
bottom_gap = 11
# NSSmallControlSize push button, drawn at the nib's frame size so the
# artwork renders 1:1 and keeps its crisp 1px border and smooth Aqua gloss:
# AboutThisMac.nib's frames are 133x28; the ArtFile artwork
# (pushbutton-clear-small, 44x27) has the visible bevel in rows 3..20 and
# columns 5..38 with transparent padding around it, so the item height is
# the artwork's own 27 rows (the nib frame's 28th row is transparent slack)
# and the width the frame's 133, which shows the reference's 122-wide bevel.
# The label baseline sits on the item's row 15.5, where the reference's
# glyphs put it (caps on rows 7..15.5, centred in the bevel's rows 3..20).
button_height = 27
button_width = 133
button_padding = 13
button_text_baseline_row = 15.5
button = {{ image = "images/controls/button-small.png", slice = {ABOUT_BUTTON_SLICE} }}
button_pressed = {{ image = "images/controls/button-small-pressed.png", slice = {ABOUT_BUTTON_SLICE} }}
button_disabled = {{ image = "images/controls/button-small-disabled.png", slice = {ABOUT_BUTTON_SLICE} }}
button_disabled_text_color = "#00000060"

"""


def build_theme_text(picture_size, status_icons, dialog_icons, banner_backgrounds, display_picture_lines,
                     input_pictures):
    picture_width, picture_height = picture_size

    # The pictures are centred on the button cells, so each begins half the
    # difference before its cell: x = 6, 26, 46.
    overhang = (picture_width - BUTTON_CELL_WIDTH) // 2
    edge_inset = FIRST_BUTTON_INSET - overhang
    spacing = BUTTON_CELL_GAP - 2 * overhang

    banner_background_list = ", ".join(
        '{ image = "' + path + '", slice = ' + str(BANNER_SLICE) + ' }' for path in banner_backgrounds)

    active_gradient = titlebar_fill(TITLEBAR_ACTIVE, TITLEBAR_LINES_ACTIVE, TITLEBAR_HEIGHT)
    inactive_gradient = titlebar_fill(TITLEBAR_INACTIVE, TITLEBAR_LINES_INACTIVE, TITLEBAR_HEIGHT)
    utility_active_gradient = titlebar_fill(
        TITLEBAR_ACTIVE, TITLEBAR_LINES_ACTIVE, UTILITY_TITLEBAR_HEIGHT)
    utility_inactive_gradient = titlebar_fill(
        TITLEBAR_INACTIVE, TITLEBAR_LINES_INACTIVE, UTILITY_TITLEBAR_HEIGHT)

    about_tab_well_lines = "\n".join(f'{key} = "{value}"' for key, value in ABOUT_TAB_WELL.items())
    display_picture_text = "\n".join(display_picture_lines)

    return f"""# The Sea Lion theme, made by the Theme Installer.
# docs/themes/ describes every key.
[theme]
name = "Sea Lion"
description = "The look of OS X 10.9 Mavericks."
format = 0
# Font folders of other looks, whose fonts go by the same family names.
fonts_left_out = ["mojave"]

[fonts]
interface    = {{ family = "{UI_FONT_FAMILY}", size = {TITLE_FONT_SIZE} }}
window_title = {{ family = "{TITLE_FONT_FAMILY}", size = {TITLE_FONT_SIZE} }}
# Utility windows (NSUtilityWindowMask) draw their title in the palette font:
# the same .LucidaGrandeUI face at 11pt ([VERIFIED] AppKit meta font 7, see
# docs/re/RE_SPEC_Mavericks_Chrome.md §4).
window_title_utility = {{ family = "{TITLE_FONT_FAMILY}", size = {UTILITY_TITLE_FONT_SIZE} }}
panel        = {{ family = "{UI_FONT_FAMILY}", size = {PANEL_FONT_SIZE} }}
dock_label   = {{ family = "{UI_FONT_FAMILY}", size = 14, bold = true }}
notification_list = {{ family = "Helvetica", size = 13 }}
notification_list_heading = {{ family = "Helvetica", size = 14, bold = true }}
notification_list_empty = {{ family = "Helvetica", size = 15, bold = true }}
notification_list_time = {{ family = "Helvetica", size = 11, bold = true }}
lock_name    = {{ family = "{UI_FONT_FAMILY}", size = 13 }}
dock_folder  = {{ family = "{UI_FONT_FAMILY}", size = 12, bold = true }}
window_overview_label = {{ family = "{UI_FONT_FAMILY}", size = 13, bold = true }}
window_overview_desktop = {{ family = "{UI_FONT_FAMILY}", size = 16, bold = true }}
window_overview_name = {{ family = "{UI_FONT_FAMILY}", size = 12, bold = true }}
menu         = {{ family = "{UI_FONT_FAMILY}", size = {MENU_FONT_SIZE} }}
search         = {{ family = "{UI_FONT_FAMILY}", size = 12 }}
search_heading = {{ family = "{UI_FONT_FAMILY}", size = 11 }}
search_label   = {{ family = "{UI_FONT_FAMILY}", size = 12, bold = true }}
dashboard      = {{ family = "Helvetica Neue", size = 12 }}
dashboard_note = {{ family = "Marker Felt", size = 18 }}
dialog_title = {{ family = "{UI_FONT_FAMILY}", size = 13, bold = true }}
dialog_text  = {{ family = "{UI_FONT_FAMILY}", size = 11 }}
theme_installer_heading = {{ family = "{UI_FONT_FAMILY}", size = 15, bold = true }}
theme_installer_text    = {{ family = "{UI_FONT_FAMILY}", size = 13 }}
about_heading = {{ family = "{ABOUT_FONT_FAMILY}", size = 24, bold = true }}
# The classic panel's version and copyright lines archive plain Lucida Grande
# 12/10 in AboutThisMac.nib ([VERIFIED] RE_SPEC_SystemInformation_About.md),
# so they use the panel face, not the hidden system face.
about_version = {{ family = "{ABOUT_FONT_FAMILY}", size = 12 }}
about_label   = {{ family = "{ABOUT_FONT_FAMILY}", size = 11, bold = true }}
about_value   = {{ family = "{ABOUT_FONT_FAMILY}", size = 11 }}
about_button  = {{ family = "{ABOUT_FONT_FAMILY}", size = 11 }}
about_footer  = {{ family = "{ABOUT_FONT_FAMILY}", size = 10 }}
app_store_tab     = {{ family = "{UI_FONT_FAMILY}", size = 11 }}
app_store_heading = {{ family = "{UI_FONT_FAMILY}", size = 14 }}
app_store_title   = {{ family = "{UI_FONT_FAMILY}", size = 22 }}
app_store_name    = {{ family = "{UI_FONT_FAMILY}", size = 12 }}
app_store_text    = {{ family = "{UI_FONT_FAMILY}", size = 12 }}
app_store_small   = {{ family = "{UI_FONT_FAMILY}", size = 10 }}
app_store_button  = {{ family = "{UI_FONT_FAMILY}", size = 9, bold = true }}
program_switcher = {{ family = "{UI_FONT_FAMILY}", size = 12, bold = true }}
desktop_icon = {{ family = "{UI_FONT_FAMILY}", size = 12, bold = true }}
banner_title = {{ family = "{UI_FONT_FAMILY}", size = 13, bold = true }}
banner_text  = {{ family = "{UI_FONT_FAMILY}", size = 11 }}
app_grid_label = {{ family = "{UI_FONT_FAMILY}", size = 12, bold = true }}
app_grid_nothing_found = {{ family = "Helvetica Neue", size = 40, bold = true }}

[window.titlebar]
height = {TITLEBAR_HEIGHT}

# The bars' last two rows are a lighter and a dark line, part of the fill, so
# the separator keys stay empty.
background          = {active_gradient}
background_inactive = {inactive_gradient}

# Utility windows (NSUtilityWindowMask) draw the compact 16-row bar.
background_utility          = {utility_active_gradient}
background_utility_inactive = {utility_inactive_gradient}

separator          = []
separator_inactive = []

highlight          = ["{TITLEBAR_HIGHLIGHT}"]
highlight_inactive = ["{TITLEBAR_HIGHLIGHT}"]
highlight_hairline = true

background_joined = {{ gradient = ["#eaeaea", "#d1d1d1"], positions = [0, 1] }}
separator_joined = []
background_joined_inactive = {{ gradient = ["#fafafa", "#eeeeee"], positions = [0, 1] }}
separator_joined_inactive = []

# The title's grey runs from the top of its letters to their bottom.
title_color                 = "{TITLE_COLORS[0]}"
title_color_bottom          = "{TITLE_COLORS[1]}"
title_color_inactive        = "{TITLE_COLORS_INACTIVE[0]}"
title_color_inactive_bottom = "{TITLE_COLORS_INACTIVE[1]}"
title_emboss_color          = "{TITLE_EMBOSS_COLOR}"
title_emboss_color_inactive = "{TITLE_EMBOSS_COLOR_INACTIVE}"

# The same over a joined tool bar.
title_color_joined = "{TITLE_COLORS[0]}"
title_bold_joined = false
title_emboss_color_joined = "{TITLE_EMBOSS_COLOR}"

title_align = "center"
title_padding = 8

# Utility windows (NSPanel with NSUtilityWindowMask, e.g. the classic About
# This Mac panel) draw a compact title bar with smaller 14x14 traffic-light
# buttons. Verified against AppKit 10.9.5 NSThemeFrame and ArtFile.bin
# (docs/re/RE_SPEC_Mavericks_Chrome.md).
height_utility = {UTILITY_TITLEBAR_HEIGHT}

# 10.9.5 draws one slope over the title bar and the tool bar, so the title
# bar's part depends on how tall the two are: About This Mac's have 43 rows.
[window.titlebar.background_joined_for]
darwinism-about = {{ gradient = ["#eaeaea", "#cecece"] }}
darwinism-app-store = {{ gradient = ["#eaeaea", "#dbdbdb"] }}

[window.titlebar.background_joined_inactive_for]
darwinism-about = {{ gradient = ["#fafafa", "#ececec"] }}
darwinism-app-store = {{ gradient = ["#fafafa", "#f2f2f2"] }}

[window.buttons]
size = [{picture_width}, {picture_height}]

spacing = {spacing}
edge_inset = {edge_inset}
fullscreen_edge_inset = {FULLSCREEN_BUTTON_INSET}

hover_together = true

# Utility-window buttons: variant2 17x17 artwork (11x11 solid circle at
# offset 3,3) matching the reference PNG's 11pt visible circles. Picture
# origins x = 3, 21, 39 (pitch 18); the solid circles land at x = 6, 24, 42
# from the window's left edge — [VERIFIED] against the 10.9.5 reference
# screenshot (docs/re/RE_SPEC_Mavericks_Chrome.md §6).
size_utility = [17, 17]
spacing_utility = 1
edge_inset_utility = 3

{button_tables(picture_width)}
{utility_button_tables()}
[window.frame]
border_width = 0
border_color          = "#000000"
border_color_inactive = "#000000"

resize_grip = 4
resize_grip_in_title_bar = 3
resize_corner = 15

corner_radius = {CORNER_RADIUS}
# Utility windows (NSUtilityWindowMask, e.g. the classic About This Mac
# panel) draw a perfect rectangle on 10.9.5 — [VERIFIED] by raw-pixel
# measurement of the reference screenshot
# (re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png):
# all four corners are square (0px), top and bottom alike, unlike the
# regular window's 4px. See docs/re/RE_SPEC_Mavericks_Chrome.md §2.
corner_radius_utility = {UTILITY_CORNER_RADIUS}
bottom_corner_radius = {CORNER_RADIUS}
bottom_corner_radius_utility = {UTILITY_CORNER_RADIUS}

rim          = ["#00000026", "#00000042", "#00000054"]
rim_inactive = ["#0000001c", "#0000002b", "#00000029"]

[window.snap_preview]
color = "#5199db40"
border_color = "#5199dbcc"
border_width = 2

[window.shadow]
color = "#000000a3"
blur_radius = 56
offset = [0, 26]
color_inactive = "#00000068"
blur_radius_inactive = 12
offset_inactive = [0, 5]

# No colours richer than they are through a blur, whatever is asked for.
[blur]
most_saturation = 1.0

[panel]
height = {PANEL_HEIGHT}

# CoreUI's picture lets the desktop through. The solid bar, as it stands over a
# full screen window, was measured in a recording.
background = {{ gradient = ["#f8f8f8", "#dfdfdf", "#c1c1c1"], positions = [0, 0.48, 1] }}
background_translucent = {{ image = "images/panel-background.png" }}

separator = ["{PANEL_EDGE}"]

highlight = ["{TOP_LINE}"]
highlight_translucent = ["#ffffff20"]

logo = "images/panel-logo.png"

text_color = "#000000"
edge_padding = 17
logo_spacing = 15
item_spacing = 18

app_name_bold = true

# The menu bar title's light emboss one pixel under the glyphs, drawn behind
# the text — the same engraved style 10.9.5 gives window titles (verified
# there; HIMenuBarView.DrawTextTitle draws the title through the same helper
# twice with a 1.0pt y offset, docs/re/RE_SPEC_Mavericks_Chrome.md §16).
# The title sits half a point below the bar's centre: a 2x capture with the
# real Lucida Grande UI measures its ink pixel-identical to 10.9.5's this
# way (docs/re/RE_SPEC_Dock_MenuBar.md, "Menu position and title metrics").
title_emboss_color = "#ffffff40"
title_offset = 0.5

shadow = {{ color = "#000000d9", blur = 16 }}

title_highlight = {{ image = "images/panel-title-highlight.png" }}
title_flash_ms = 100
# Nothing but the menu bar comes down over a full screen window.
full_screen_titles = false
title_highlight_text_color = "#ffffff"
logo_highlighted = "images/panel-logo-highlighted.png"
logo_highlight_overhang = 7

# The analog clock (AppleClockExtra's CLKAnalogView): the hands' lengths and
# widths, and their middle, half a point left of and above the face's.
[panel.leave_full_screen]
width = 39
picture_left = 0
picture_top = 2
picture = "images/panel/leave-full-screen.png"
hover_picture = "images/panel/leave-full-screen-hover.png"
pressed_picture = "images/panel/leave-full-screen-pressed.png"

[panel.clock_face]
image = "images/status/clock.png"
size = 22
hour_hand = [4, 1]
minute_hand = [5.5, 0.75]
center_shift = [-0.5, -0.5]

# The bar over the desktop's picture, as the window server draws it
# (CGXNewMenuBarFilter; docs/re/RE_SPEC_MenuBar_Glass.md).
[panel.glass]
white = [0.6, 0.25]
ramp = [0.35, 0.15]
ramp_power = 0.75
top_line = 0.5
bottom_line = 0.59
inactive = {{ bottom_line = 0.795, grey = 0.3 }}

[panel.glass.logo]
mask = "images/panel-logo-mask.png"
width = 22
around = [3, 19]
ink = [0.3, 0.075]
ramp = [0.75, 0.5]
shine = [0.6, 0.85]
bezel = 0.6
inactive = {{ ink = [0.4, 0.2], shine = [0, 0], bezel = 0.3 }}

[panel.status]
spacing = 14
text_gap = 4
icon_color = "#000000e9"
icon_emboss = [0.3, 0.24]
user_color = "#000000d0"

[panel.status.lit_icons]
"preferences-system-notifications" = "images/notifications/list-status-lit.png"
"preferences-system-notifications-quiet" = "images/notifications/list-status-lit.png"

[panel.status.lit_overhangs]
"preferences-system-notifications" = [2, 1]
"preferences-system-notifications-quiet" = [2, 1]
"media-eject" = [8, 11]

[panel.status.gaps]
"preferences-system-notifications" = 9
"preferences-system-notifications-quiet" = 9

[panel.status.icons]
{status_icon_lines(status_icons)}

[panel.status.input_pictures]
{status_icon_lines(input_pictures)}

[dialog]
width = 417
title_bar = true
background = "{CONTROL_WINDOW_COLOR}"
text_color = "#000000"
icon_size = 64
icon_inset = [12, 12]
text_left = 93
text_width = 307
title_top = 20
title_line_height = 17
text_gap = 6
text_line_height = 14
button_gap_above = 8
button_inset = [14, 12]
button_padding = 19
button_min_width = 91
button_height = 32
button = {{ image = "images/controls/button.png", slice = {CONTROL_BUTTON_SLICE} }}
button_pressed = {{ image = "images/controls/button-pressed.png", slice = {CONTROL_BUTTON_SLICE} }}
button_default = {{ image = "images/controls/button-default.png", slice = {CONTROL_BUTTON_SLICE} }}
button_default_pressed = {{ image = "images/controls/button-default-pressed.png", slice = {CONTROL_BUTTON_SLICE} }}
button_default_pulse = {{ image = "images/controls/button-default-pulse.png", slice = {CONTROL_BUTTON_SLICE} }}
button_disabled = {{ image = "images/controls/button-disabled.png", slice = {CONTROL_BUTTON_SLICE} }}
button_disabled_text_color = "#00000060"
button_pulse_ms = 1000
button_text_baseline_row = 19
top_share = 0.22

# As their nibs in loginwindow.app lay them out.
[dialog.layouts."system-log-out"]
title_top = 16
text_gap = 8
text_left = 102
text_width = 298
button_widths = [91, 100]
button_spacing = 1

[dialog.layouts."system-reboot"]
title_top = 21
text_gap = 8
button_widths = [105, 106]

[dialog.layouts."system-shutdown"]
title_top = 19
text_gap = 8
button_widths = [105, 106]

# The Force Quit window, as ProcessPanel.nib lays it out.
[dialog.force_quit]
size = [346, 268]
prompt = [22, 12, 302, 35]
list = [20, 53, 306, 154]
note = [22, 227, 198, 28]
note_size = 10
note_line_height = 13
button = [221, 223, 111, 32]
row_height = 22
list_border_color = "#bebebe"
list_border_top_color = "#8e8e8e"
hung_color = "#9b0000"
hung_note_color = "#999999"
sheet = [422, 124]
sheet_icon = [24, 15, 64, 64]
sheet_title = [103, 15, 296, 37]
sheet_text = [103, 60, 296, 14]
sheet_cancel = [187, 80, 102, 32]
sheet_button = [289, 80, 115, 32]
sheet_ms = 195
sheet_spread_ms = 78

# A sheet: see docs/re/APPKIT_FACTS.md, "Sheets".
[dialog.sheet]
background = "#ececece6"
background_blur = 4
bulge = 75
eye_distance = 500
top_shadow = ["#00000044", "#0000003d", "#00000036", "#0000002d", "#00000020", "#00000017", "#0000000f", "#00000009", "#00000005", "#00000001"]
shadow = {{ color = "#00000099", offset = [0, 4], blur = 4 }}

[dialog.authentication]
layout = "window"
picture = "images/dialog/authentication.png"
size = [443, 217]
icon = [20, 14, 64, 64]
badge_place = [52, 46, 32, 32]
text = [99, 14, 315, 64]
name = [174, 97, 240, 22]
password = [174, 127, 240, 22]
buttons = [13, 12]
button_padding = 20
button_min_width = 80
field_text_size = 12
shake_ms = 400
shake_by = 14
shake_swings = 3
selection_color = "#b4d5fe"
field = {{ fill = {{ image = "images/controls/text-field.png", slice = [3, 2, 1, 2] }}, focus_rings = ["#599bd799", "#4f93cfd0", "#599bd78c", "#599bd730"] }}

[dialog.icons]
{status_icon_lines(dialog_icons)}

[about]
# OS X 10.9's About This Mac. The page heights and the overview's places
# come from System Information.app's SPInfo*.nib files; Main.qml keeps the
# other layouts for the other looks.
layout = "mavericks"
width = 586
background = "{ABOUT_BACKGROUND}"
text_color = "#000000"
version_color = "#808080"
footer_color = "#5f5f5f"
separator_color = "#c8c8c8"
picture = "images/about.png"
picture_size = [{ABOUT_PICTURE_SIZE[0]}, {ABOUT_PICTURE_SIZE[1]}]
display_picture = "images/about-display.png"
generic_display_picture = "images/about-generic-display.png"
disk_picture = "images/about-disk.png"
resources_picture = "images/about-resources.png"
service_picture = "images/about-service.png"
applecare_picture = "images/about-applecare.png"
link_arrow_right = "images/about-arrow-right.png"
link_arrow_right_selected = "images/about-arrow-right-selected.png"
link_arrow_left = "images/about-arrow-left.png"
link_arrow_left_selected = "images/about-arrow-left-selected.png"
# 10.9.5's bar has 43 rows: the compositor's 22-row title bar and these. The
# toolbar's gradient runs on from where background_joined_for ends to the bar's
# lowest grey (docs/re/RE_SPEC_Mavericks_Chrome.md section 7).
toolbar_height = 21
# Beside the tabs, at both ends of the bar.
toolbar_left_margin = 4
toolbar = {{ gradient = ["#cecece", "#bfbfbf", "#b0b0b0"], positions = [0, 0.49, 1] }}
toolbar_inactive = {{ gradient = ["#ececec", "#dfdfdf"] }}
toolbar_border_light_color = "#ffffff1a"
toolbar_border_light_color_inactive = "#ffffff33"
# The labels stand on this row of the toolbar, this far into their tabs.
tab_label_baseline = 12
tab_label_left = 5
# The selected tab's well ends above the bar's lowest rows: a label of 14 and
# 2 at either side.
tab_well_height = 18
toolbar_border_color = "#6a6a6a"
toolbar_border_color_inactive = "#a6a6a6"
tab_selected_top = "#c4c4c4"
tab_selected_bottom = "#bababa"
tab_selected_inactive_top = "#e2e2e2"
tab_selected_inactive_bottom = "#dcdcdc"
tab_selected_border = "#a6a6a6"
# The selected tab's well as CoreUI 10.9.5 actually draws it (see
# ABOUT_TAB_WELL above): five gradient strips, the inactive window's at
# half the alpha. Mavericks.qml's ToolbarWellItem paints these; the keys
# above and the picture below remain for themes made before them.
{about_tab_well_lines}
# HIToolbox's ToolbarSelectionWell picture (pxm# 5470), a 21-pixel
# nine-part image: AppKit's art for windows that do not take the Leopard
# path (HUD or custom drawing), kept for QML that predates the tab_well_*
# keys; this window always takes the Leopard path (RE_SPEC U2b).
tab_selected = {{ image = "images/about-tab-selected.png", slice = [7, 7, 7, 7] }}
# The pressed tab's label shadow (AppKit's CGStyle text shadow, RE_SPEC
# U5): the original draws no pressed background, only the label text
# with a black shadow (alpha 1-0.3, 1pt down, blur 1.0); the port
# approximates the blurred shadow with a hard 1pt-down label copy. The letters
# turn white, as in every highlighted cell.
tab_label_pressed_color = "#ffffff"
tab_label_shadow_color = "#00000066"
# The tab labels themselves, drawn as the window's title. Themes without
# these keys (plain) keep the table's text color and draw no emboss.
tab_label_color = "{TAB_LABEL_COLOR}"
tab_label_emboss_color = "{TAB_LABEL_EMBOSS_COLOR}"
# A disk's partitions and the memory slots stand in AppKit's group box. The
# border of Storage's list runs under and beside it.
group_box = {{ image = "images/controls/group-box.png", slice = [12, 12, 12, 12] }}
storage_line_color = "#bebebe"
# Memory page: the blue capacity badge and the slot tiles (SPInfoMemoryView).
# [VERIFIED] SPInfoMemoryBadgeView drawRect: @0x10000cccc — HSB(0.55, 0.8, 0.8)
# at the top = #299bcc, HSB(0.55, 0.8, 0.5) at the bottom = #1a6180, angle 90.
memory_badge_top = "#299bcc"
memory_badge_bottom = "#1a6180"
memory_badge_border = "#ffffffe6"
memory_badge_text = "#ffffff"
memory_slot_fill = "#919191"
memory_slot_text = "#ffffff"
memory_slot_empty_fill = "#ffffff"
memory_slot_empty_border = "#919191"
# [VERIFIED] SPInfoMemoryModuleView drawRect: @0x10000cf39 — an empty slot's
# label is lightGrayColor (#aaaaaa), not a lighter grey.
memory_slot_empty_text = "#aaaaaa"
# SPInfoLinkButton's hover bezel (Memory, Support, Service pages).
link_hover_background = "#d3d3d3"
link_pressed_background = "#808080"
link_pressed_text = "#ffffff"
link_disabled_text = "#808080"
# Overview's buttons are the small size, 28 rows as SPInfoSystemView.nib
# gives their frames (RE_SPEC U7.1); the label row follows the 27-row art
# stretched by one. Displays and Storage use the regular button; Support,
# Service and Memory use SPInfoLinkButton in QML.
button_height = 28
button_width = 133
button_padding = 17
button_text_baseline_row = 17
button = {{ image = "images/controls/button-small.png", slice = {ABOUT_BUTTON_SLICE} }}
button_pressed = {{ image = "images/controls/button-small-pressed.png", slice = {ABOUT_BUTTON_SLICE} }}
button_disabled = {{ image = "images/controls/button-small-disabled.png", slice = {ABOUT_BUTTON_SLICE} }}
button_disabled_text_color = "#00000060"
large_button_height = 32
large_button_text_baseline_row = 19
large_button = {{ image = "images/controls/button.png", slice = {CONTROL_BUTTON_SLICE} }}
large_button_pressed = {{ image = "images/controls/button-pressed.png", slice = {CONTROL_BUTTON_SLICE} }}
large_button_disabled = {{ image = "images/controls/button-disabled.png", slice = {CONTROL_BUTTON_SLICE} }}
mini_button_height = 20
mini_button_text_baseline_row = 14
mini_button = {{ image = "images/controls/button-box.png", slice = {CONTROL_BUTTON_BOX_SLICE} }}
mini_button_pressed = {{ image = "images/controls/button-pressed-box.png", slice = {CONTROL_BUTTON_BOX_SLICE} }}
mini_button_disabled = {{ image = "images/controls/button-disabled-box.png", slice = {CONTROL_BUTTON_BOX_SLICE} }}

{about_classic_table()}
[system_information]
# The report window's right-click menu background: CoreUI's menu-allround
# facet, extracted from ArtFile.bin at both densities. System Information
# loads it from the theme directory and paints a procedural fallback when a
# theme carries no picture.
menu_background = "images/menu-allround.png"

{APP_STORE_TABLE}{APP_STORE_PICTURES}
{DASHBOARD_TABLE}
{MUSIC_TABLE}
[theme_installer]
width = 640
height = 500
# The window at login that offers a new import: as wide as System
# Preferences' content.
news_width = 668
news_icon_size = 64
news_item_gap = 4
background = {{ color = "#ececec" }}
sidebar_width = 180
sidebar = {{ color = "#e3e6eb" }}
sidebar_line_color = "#c4c4c4"
steps_top = 36
step_pitch = 30
step_inset = 22
step_marker_size = 10
step_marker_gap = 10
step_text_color = "#7a7a7a"
step_current_text_color = "#000000"
step_marker_waiting = {{ color = "#00000000", radius = 5, border = {{ color = "#a0a0a0", width = 1 }} }}
step_marker_current = {{ color = "#3875d7", radius = 5 }}
step_marker_done = {{ color = "#8e8e8e", radius = 5 }}
content_margin = 22
heading_height = 40
text_color = "#000000"
secondary_text_color = "#6e6e6e"
pane = {{ color = "#ffffff", radius = 3, border = {{ color = "#bdbdbd", width = 1 }} }}
pane_padding = 18
paragraph_gap = 12
summary_mark_size = 44
note = {{ color = "#fff8dc", radius = 3, border = {{ color = "#e3d39a", width = 1 }} }}
drop_well = {{ color = "#f6f6f6", radius = 10, border = {{ color = "#b2b2b2", width = 2 }} }}
drop_well_ready = {{ color = "#edf2fb", radius = 10, border = {{ color = "#3875d7", width = 2 }} }}
drop_well_height = 220
drop_well_icon_size = 64
drop_well_picture = "share/icons/SeaLion/128x128/devices/media-optical.png"
progress_height = 8
progress_track = {{ color = "#dedede", radius = 4 }}
progress_fill = {{ color = "#3875d7", radius = 4 }}
stage_pitch = 24
stage_waiting_color = "#9a9a9a"
stage_running_color = "#3875d7"
stage_done_color = "#3a8a3a"
stage_failed_color = "#c03030"
button_bar_height = 56
disabled_button_opacity = 0.45

[settings.overview]
columns = 8
icon_size = 40
cell_pitch = 82
first_cell_middle = 47
line_pitch = 92
# -createShowAllViewWithGroups: sets kIconRowTotalHeight to 112: a line of 92
# and 20 under it. The two lines between groups lie on their edge.
group_bottom = 20
group_gap = 0
icon_top = 22
label_baseline = 79.5
label_baseline_two_lines = 78.5
label_line_pitch = 14
label_font_size = 12
label_color = "#313131"
# Read off 10-9-Mavericks-System-Preferences-0.png, exact to the pixel.
stripe = "#ededed"
stripe_alternate = "#e5e5e5"
line_colors = ["#d4d4d4", "#cdcdcd"]
light_line_colors = ["#efefef", "#f4f4f4"]
spotlight_found = "images/settings/spotlight-found.png"
spotlight_chosen = "images/settings/spotlight-chosen.png"
spotlight_middle = 56
spotlight_shade = 0.25
spotlight_fade_ms = 200
# A result chosen puts its light out and on again, twice, before it opens.
spotlight_blinks = 2
spotlight_blink_ms = 100
# -createShowAllViewInAlphabeticalOrder: sets kIconRowTotalHeight to 100, not
# the groups' 112, of which 20 lie under the next line.
alphabetical_line_pitch = 80
alphabetical_bottom = 40

# The list of what a search finds, a borderless window under the field
# (-[NSPrefSearchManager _controlTextDidChange:], RE_SPEC 6.6).
[settings.search_results]
row_height = 20
text_inset = 6
text_top = 1
extra_width = 30
screen_margin = 100
font_size = 12
background = "#ffffff"
opacity = 0.9
text_color = "#000000"
selection = "#3875d7"
selected_text_color = "#ffffff"

# The window's toolbar, drawn from AppKit's own toolbar pictures: the capsule
# Back and Forward share with a line between its halves, Show All as one
# segment of that capsule with its words in it, and the toolbar's rounded
# search field. The numbers are read off 10-9-Mavericks-System-Preferences-0.png,
# in points: 53 for the pair, 8 between it and Show All, 80 for Show All, 165
# for the field, 8 from the window's edge to the controls at its ends, 2 from
# the bar's top to them, and 33 for the bar under the title bar. The pictures
# are 23 tall, 22 of control and a line of light under it (light_below). The
# ring's strengths are those of its blue over what lies under it there.
[settings.toolbar]
height = 33
margin = 8
gap = 8
controls_top = 2
text_size = 13
back_forward_size = [53, 23]
back_forward = {{ image = "images/controls/toolbar-segments.png", slice = [0, 5, 0, 5] }}
back_forward_pressed = {{ image = "images/controls/toolbar-segments-pressed.png", slice = [0, 5, 0, 5] }}
back_forward_inactive = {{ image = "images/controls/toolbar-segments-inactive.png", slice = [0, 5, 0, 5] }}
separator = {{ image = "images/controls/toolbar-segments-separator.png" }}
separator_width = 1
separator_inset = [1, 2]
show_all_size = [80, 23]
back_glyph = "images/settings/back.png"
back_glyph_disabled = "images/settings/back-disabled.png"
forward_glyph = "images/settings/forward.png"
forward_glyph_disabled = "images/settings/forward-disabled.png"
arrow_color = "#2d2d2d"
show_all_text_color = "#333333"
search_field_size = [165, 23]
search_field = {{ image = "images/controls/toolbar-search-field.png", slice = [0, 11, 0, 11] }}
search_icon = "images/app_store/search.png"
search_text_color = "#000000"
light_below = 1
focus_ring = [0.16, 0.30, 0.44, 0.55, 0.65, 0.60, 0.45, 0.31, 0.18]
focus_ring_outside = 1.5
focus_color = "#599bd7"

# The Displays pane's picture of the display (RE_SPEC_DisplaysPane.md §10).
# IOKit merges the installer's Displays/Overrides/Icons.plist into each
# display's info dictionary; the pane walks the same chain for the picture
# it loads: picture_products, then picture_vendors, then picture. The
# resolution pictures are its buttons for a Retina screen's sizes, the most
# space first.
[settings.display]
# The Arrangement tab's screens, from Generic RGB (DrawRectProc in Arrange).
arrangement_background = "#ffffff80"
arrangement_border = "#bfbfbfb3"
arrangement_screen = "#639dd6"
arrangement_line = "#000000"
arrangement_held = "#ff2600"
arrangement_menu_bar = "#ffffff"
arrangement_menu_bar_held = "#91c6fb"
{display_picture_text}

# The Notifications pane (docs/re/RE_SPEC_NotificationsPane.md): its nibs'
# colours, and the line above a group measured on a picture of the pane.
[settings.notifications]
quiet_icon = "images/settings/notifications-quiet.png"
quiet_sample = "images/settings/notifications-quiet-sample.png"
quiet_sample_text_color = "#6e85b0"
style_none = "images/settings/notifications-style-none.png"
style_banner = "images/settings/notifications-style-banner.png"
style_alert = "images/settings/notifications-style-alert.png"
style_mark = {{ image = "images/settings/notifications-style-mark.png", slice = [0, 10, 0, 10] }}
style_mark_text_color = "#ffffff"
style_mark_text_shadow = "#555555"
group_text_color = "#758192"
group_line_color = "#cccccc"
summary_text_color = "#a3a3a3"
selected_row = ["#5ca4df", "#71b9ea", "#6ab1e5", "#3586d2", "#327ac2"]
selected_row_inactive = ["#bbc5d7", "#bdc7dd", "#9ba9c5"]
selected_row_text_shadow = "#00000059"
list_frame = ["#8e8e8e", "#bebebe"]
detail_box = {{ image = "images/controls/group-box.png", slice = [12, 12, 12, 12] }}
time_field_edge = ["#0000002c", "#0000001e", "#00000005", "#ffffff60"]
stepper = "images/controls/stepper.png"
stepper_pressed_up = "images/controls/stepper-pressed-up.png"
stepper_pressed_down = "images/controls/stepper-pressed-down.png"

# The General pane. The highlight colours are highlightColors.plist's, turned
# from its Generic RGB into the sRGB a screen shows; each has a line of black at
# 0.4 around it (-[LookPref addNamedColor:toPopUp:]).
[settings.general]
appearance_blue = "images/settings/appearance-blue.png"
appearance_graphite = "images/settings/appearance-graphite.png"
divider = "images/settings/divider.png"
help_button = "images/controls/help-button.png"
help_button_pressed = "images/controls/help-button-pressed.png"
help_button_inactive = "images/controls/help-button-inactive.png"
swatch_frame = "#00000066"
pop_up = {{ image = "images/controls/popup-button.png", slice = [5, 16, 7, 8] }}
pop_up_pressed = {{ image = "images/controls/popup-button-pressed.png", slice = [5, 16, 7, 8] }}
pop_up_disabled = {{ image = "images/controls/popup-button-disabled.png", slice = [5, 16, 7, 8] }}

[settings.general.highlight_colors]
graphite = "#d1d9e2"
silver = "#d1d1d1"
blue = "#c1deff"
gold = "#fcee85"
red = "#ffbf9d"
orange = "#ffda93"
green = "#ccf7a2"
purple = "#eec8ff"
other = "#929292"

# -[NSPrefCrossFadeWindow animationResizeTime:]: 80 ms times the natural
# logarithm of a quarter of the points plus one, never under 250 ms, which
# System Preferences then multiplies by 0.777 (RE_SPEC_SystemPreferences 7.2).
[animation.settings_page]
kind = "resize"
growth_ms = 80
growth_per_point = 0.25
shortest_ms = 250
factor = 0.777
curve = "sine"

[program_switcher]
background = {{ color = "#00000059", radius = 22 }}
icon_size = 128
icon_gap = 4
padding = [28, 24, 30, 24]
mark = {{ color = "#00000078", radius = 11, border = {{ color = "#ffffff", width = 3 }} }}
mark_reach = 4
name = {{ color = "#ffffff", height = 18, padding = 12, gap = 8, background = {{ color = "#00000078", radius = 9 }} }}
appear_after_ms = 190

[search]
width = 430
right_inset = 46
header_height = 31
header_background = {{ gradient = ["#6485f5", "#6485f5", "#597ef4", "#4e76f4", "#416df3", "#3564f3", "#2b5ef2", "#285bf2"], positions = [0.008, 0.024, 0.234, 0.395, 0.556, 0.718, 0.879, 0.96] }}
header_line_color = "#184ce8"
header_text_color = "#ffffff"
header_text_shadow_color = "#00000040"
label_gap = 6
heading_width = 120
heading_gap = 8
heading_color = "#8c8c8c"
heading_column_color = "#ffffff"
divider_color = "#dedede"
field_inset = 9
field_right = 6
field_top = 4
field_height = 22
field_text_baseline_row = 16
field = {{ image = "images/controls/search-field.png", slice = [0, 11, 0, 11] }}
field_text_inset = 12
field_text_color = "#000000"
row_height = 20
highlight = {{ gradient = ["#587fee", "#6389f8", "#2160f6", "#0d52eb"], positions = [0.025, 0.075, 0.925, 0.975] }}
highlight_text_color = "#ffffff"
row_gap = 1
kind_gap = 9
results_padding = 8
results_padding_below = 4
text_row_height = 16
text_row_gap_above = 8
text_row_gap_below = 6
name_right = 20
most_height_share = 0.9
most_screen_height = 1050
busy_sign = {{ size = 16, inset = 10, spokes = 12, color = "#404040", turn_ms = 1000 }}
icon_size = 16
icon_inset = 9
name_inset = 33

[search.clear_button]
size = 14
right_inset = 4
color = "#b9b9b9"
cross_color = "#ffffff"
cross_length = 8
cross_thickness = 2

[search.box]
background = "#fafafaf8"

[search.preview]
size = 320
padding = 8
corner_radius = 5
pointer_height = 12
delay_ms = 500
background = "#fafafa"
border_color = "#00000040"
text_color = "#202020"
shadow_color = "#00000080"

[screenshot_flash]
color = "#ffffff"
opacity = 0.6

[animation.screenshot_flash]
duration_ms = 250
curve = "ease-out"

[notifications.list]
width = 300
background = {{ gradient = ["#39393f", "#3e3e45", "#36363c"] }}
edge_shadow = ["#ffffff1a", "#0000005c", "#00000051", "#00000046", "#0000003b", "#00000030", "#00000026", "#0000001b", "#00000010", "#00000005"]
text_color = "#ffffff"
layout = "sections"
top = -1
section_height = 24
section_floating_color = "#383940"
section_background = {{ image = "images/notifications/list-section.png", slice = [0, 0, 0, 0] }}
icon_left = 10
text_left = 32
text_shadow_color = "#000000b0"
close_image = "images/notifications/list-close.png"
close_pressed_image = "images/notifications/list-close-pressed.png"
close_right = 7
unread_image = "images/notifications/list-unread.png"
time_right = 12
divider_image = "images/notifications/list-divider.png"
picture_size = 64
empty_text_centered = true
settings_image = "images/notifications/list-settings.png"
least_room_below = 40

[notifications.list.quiet]
height = 60
switch_width = 64
switch_height = 21
switch_right = 10
words_width = 102
words_image = "images/notifications/list-switch-words.png"
shape_image = "images/notifications/list-switch-shape.png"
shade_image = "images/notifications/list-switch-shade.png"
knob_image = "images/notifications/list-switch-knob.png"
knob_pressed_image = "images/notifications/list-switch-knob-pressed.png"

# Spotlight's marked line goes for 50 ms and comes back for 50 before it
# opens; the box is there at once and fades as it goes.
[animation.search]
blink_ms = 50
close_duration_ms = 160

# As on 10.9, the desktop slides aside and uncovers the list.
[animation.notification_list]
kind = "push"
duration_ms = 250
curve = "ease-in-out-sine"

[notifications.banner]
width = 320
top_gap = 11
edge_gap = 15
backgrounds = [{banner_background_list}]
heights = {BANNER_HEIGHTS}
background_margins = {BANNER_MARGINS}
icon_size = 32
icon_inset = [8, 6]
text_left = 48
text_right = 12
title_baseline_row = 20
text_baseline_row = 36
text_line_height = 14
title_color = "#4d4d4d"
text_color = "#4d4d4d"
gap = 10
one_at_a_time = true
turn_ms = 1000
hover_wait_ms = 2000
small_icon_size = 16

[notifications.banner.alert]
height = 66
button_width = 56
button_height = 23
button_top = 7
button_right = 7
button_gap = 5
button_padding = 8
button_text_baseline_row = 15
text_color = "#383838"
button = {{ image = "images/controls/tool-button.png", slice = [0, 4, 0, 4] }}
button_pressed = {{ image = "images/controls/tool-button-pressed.png", slice = [0, 4, 0, 4] }}
menu_arrow = "images/notifications/alert-menu-arrow.png"
menu_delay_ms = 250
menu_gap = 2
arrow_right = 7
arrow_top = 9
arrow_room = 19

[app_grid]
background_blur = 14
background_veil = "#00000010"
pressed_shade = 0.52
columns = 7
rows = 5
column_pitch = 184
row_pitch = 158
first_row_top = 77
columns_shift = -3
icon_size = 96
label_baseline = 114
label_color = "#ffffff"
label_shadow_color = "#000000a0"
icon_shadow = {{ image = "images/app_grid/icon-shadow.png", share = 2.609375, drop_share = 0.1875 }}

[app_grid.dragged]
scale = 1.1
opacity = 0.9
shadow_opacity = 0.7

[app_grid.drop_highlight]
image = "images/app_grid/drop-highlight.png"
overhang = 0.744186
scale = 1.1
blink_after_ms = 650
blink_ms = 110
blinks = 2
blink_opacity = 0.4
opens_after_ms = 1000

[app_grid.filling]
top_space = 30
top_share = 0.15
least_top_margin = 35
bottom_share = 0.25
row_allowance = 40
name_height = 26
name_baseline = 14
name_foot_share = 0.125
most_name_foot = 20
icon_room = 24
icon_step = 8
icon_sizes = [20, 128]

[app_grid.nothing_found]
color = "#ffffff"
shadow = {{ color = "#000000", blur = 5, drop = 2 }}

[app_grid.selection]
background = {{ color = "#00000075", radius = 9, border = {{ width = 2, color = "#ffffff" }} }}
side_reach = [15, 7]
above = 15
below = 31

[app_grid.search]
top = 25
width = 250
height = 27
background = {{ image = "images/app_grid/search-background.png", slice = {APP_GRID_SEARCH_SLICE} }}
icon = "images/app_grid/search-icon.png"
icon_inset = [7, 5]
text_left = 28
text_size = 16
text_color = "#ffffff99"
clear_button = {{ image = "images/app_grid/search-clear.png", right = 6, opacity = 0.6 }}

[app_grid.page_dots]
size = 8
pitch = 15
center_above_bottom = 111
color = "#ffffff"
other_color = "#ffffff30"

[app_grid.folder_icon]
image = "images/app_grid/folder-icon.png"

[app_grid.folder_drawer]
color = "#00000040"
others_opacity = 0.2
duration_ms = 250
curve = "ease"
title_size = 18
covers_rows = true
overlap = 20
title_height = 30
title_bold = true
others_grey = 1.0
others_darker = 0.2
pictures = {{ upper_edge = "images/app_grid/folder-border-top.png", arrow = "images/app_grid/folder-arrow-top.png", lower_edge = "images/app_grid/folder-border-bottom.png", notch = 22, foot = 22 }}

[window_overview]
drawn_by = "shell"
drag_shrinks_on_the_way = true
backdrop = {{ gradient = ["#51525b", "#2d2d32"], radial = {{ from = [0.5, 0.4], to = [1.2, -0.5] }} }}
stage_inset_share = 0.055
stage_strip_room = 28
stage_dock_overlap = 8
stage_shadow = {{ color = "#00000080", blur = 14 }}
windows_stage_insets = [22, 85]
windows_side_margin = 28
most_window_scale = 0.85
group_gap = 50
group_icon_size = 48
group_icon_rise = 5
group_icon_shadow = {{ image = "images/window_overview/icon-shadow.png", size = 167, drop = 8 }}
group_name_gap = 0
label_color = "#ffffff"
label_shadow_color = "#000000b0"
selection = {{ image = "images/window_overview/selection.png", slice = {WINDOW_OVERVIEW_SELECTION_SLICE} }}
selection_reach = 10
selection_opacity = 0.8
close_button = false
window_shadows = true

# Screens wider than 1280.
[window_overview.wide_screen]
from = 1281
group_icon_size = 64
group_icon_rise = 7
group_name_size = 18

# One program's windows and recent documents, from its Dock menu
# (docs/re/RE_SPEC_Dock_MenuBar.md).
[window_overview.programs_only]
veil = "#00000084"
inset_share = 0.055
dock_overlap = 8
cell_padding = 8
least_named_width = 110
name_plate = {{ image = "images/window_overview/name-plate.png", slice = {WINDOW_OVERVIEW_NAME_PLATE_SLICE} }}
name_height = 23
name_padding = 8
name_gap = 12
name_shadow_color = "#000000"
documents_share = 0.15
documents_height = [128, 200]
documents_foot = 25
document_foot = 20
document_selection = {{ image = "images/window_overview/document-selection.png", slice = {WINDOW_OVERVIEW_SELECTION_SLICE} }}
document_selection_reach = 6
line_colors = ["#00000033", "#ffffff33"]
stacked_count = 3
stacked_step = 20
stacked_angle = 0.79
stacked_eye_distance = 420
scroll_ms = 250

[window_overview.strip]
top = 21
picture_scale = 0.1
mark_width = 2
mark_color = "#c8c8c8"
name_gap = 14
slide = 30
picture_gap = 80
close_button = {{ image = "images/window_overview/desktop-close.png", pressed = "images/window_overview/desktop-close-pressed.png", size = 30 }}
close_delay_ms = 800
add_tile = {{ image = "images/window_overview/desktop-add.png", image_size = [24, 23], shown_share = 0.5, opacity = 0.6, slide_ms = 150 }}
picture_shadow = {{ color = "#0000008c", blur = 32, drop = 10 }}
name_shadow = {{ color = "#000000", blur = 3, drop = 2 }}
dashboard_as_seen = true
spaces_zoom = true
program_icon_size = 48
program_icon_rise = 16

[menu]
background = "#fffffff2"
corner_radius = {MENU_CORNER_RADIUS}
padding = {MENU_PADDING}
item_height = {MENU_ITEM_HEIGHT}
text_baseline_row = {MENU_TEXT_BASELINE_ROW}
text_inset = {MENU_TEXT_INSET}
text_color = "#000000"
disabled_text_color = "#00000066"
icon_size = 16
icon_gap = 4
icon_item_height = 21
submenu_delay_ms = 133
upright_slider_row = [30, 104]
upright_slider = [4, 2, 21, 100]
separator_height = {MENU_SEPARATOR_HEIGHT}
separator_line_row = {MENU_SEPARATOR_LINE_ROW}
separator_color = "#0000001a"
highlight = {{ image = "images/menu-highlight.png" }}
highlight_text_color = "#ffffff"
shortcut_end_inset = {MENU_SHORTCUT_END_INSET}
shortcut_gap = 20
shadow = {{ color = "#0000004d", offset = [0, 10], blur = 14 }}
rim = "#00000024"
submenu_arrow = "\u25b6"
# The submenu arrow: 10.9.5 draws an 8x10 pt image with its left edge at
# ceil(item right - 21) and centred in the item's row, so an 8 pt wide arrow
# ends 13 pt before the menu's edge (docs/re/RE_SPEC_Dock_MenuBar.md).
submenu_arrow_shape = {{ width = 8, height = 10, color = "#404040", end_inset = 13 }}
check_mark = "\u2713"
check_mark_shape = {{ width = 10, height = 11, left_inset = 6, stroke = 2, color = "#404040", start = [0.5, 5.0], bend = [4.5, 9.5], end = [9.2, 0.3], middle_above_baseline = 4 }}

[menu.key_symbols]
Control = "\u2303"
Shift = "\u21e7"
Alt = "\u2325"
Super = "\u2318"
Left = "\u2190"
Up = "\u2191"
Right = "\u2192"
Down = "\u2193"
Backspace = "\u232b"
Escape = "\u238b"

# The search in the Help menu (docs/re/RE_SPEC_Dock_MenuBar.md, "The Help
# menu's search"). Shortcut.framework draws it.
[menu.search]
width = 350
items = {{ text_size = 12, item_height = 17, text_baseline_row = 13, text_inset = 58, shortcut_end_inset = 14 }}
bar_height = 31
bar = {{ gradient = ["#6389f8", "#5d85f7", "#3d6ff7", "#2c66f6", "#2160f6"], positions = [0.03, 0.2, 0.55, 0.78, 0.95] }}
bar_line_color = "#0d52eb"
label_left = 58
label_baseline = 19
label_size = 12
label_color = "#ffffff"
label_shadow_color = "#00000060"
field = [109, 4, 235, 22]
field_edge = {{ gradient = ["#00000059", "#0000003b"], radius = 11 }}
field_fill = {{ gradient = ["#e3e3e3", "#f5f5f5", "#ffffff"], positions = [0.02, 0.07, 0.12], radius = 10 }}
field_text_insets = [9, 9]
field_text_size = 12
text_color = "#000000"
selection_color = "#a8d1ff"
most_results = 10
forget_ms = 480000
kind_share = 0.3
kind_size = 11
kind_color = "#4d4d4d"
name_size = 12
row_height = 20
first_row_height = 24
foot = 4
names_tint = "#00000005"
line_color = "#d6d6d6"
entry_icon = "images/menu-search-entry.png"

[menu.search.pointer]
image = "images/menu-search-pointer.png"
width = 100
height = 32
overlap = 54
pop_scale = 1.1
pop_ms = 200
circle_radius = 2
circle_ms = 833
shadow = {{ color = "#00000080", blur = 18, drop = 5 }}

{MENU_CLOSE_TABLE}
[dock]
icon_size = {DOCK_ICON_SIZE}
compact_icon_size = {DOCK_COMPACT_ICON_SIZE}
compact_up_to_height = {DOCK_COMPACT_UP_TO_HEIGHT}
tile_margin = {DOCK_TILE_MARGIN}
headroom = {DOCK_HEADROOM}
base = {DOCK_BASE}
end_padding = {DOCK_END_PADDING}
row_shift = {DOCK_ROW_SHIFT}
end_trim = {DOCK_END_TRIM}
fit_spare_tiles = {DOCK_FIT_SPARE_TILES}
fit_overhang = {DOCK_FIT_OVERHANG}
largest_icon_size = {DOCK_LARGEST_ICON_SIZE}
smallest_icon_size = 16
magnification_reach = {DOCK_MAGNIFICATION_REACH}
magnification_ramp_ms = {DOCK_MAGNIFICATION_RAMP_MS}
pressed_darken = {DOCK_PRESSED_DARKEN}
dragged_opacity = {DOCK_DRAGGED_OPACITY}
tile_slide_ms = {DOCK_TILE_SLIDE_MS}
tile_appear_ms = {DOCK_TILE_APPEAR_MS}
tile_appear_scale = 0.1

[dock.menu]
background = "#252525e0"
text_color = "#ffffff"
disabled_text_color = "#ffffff59"
separator_color = "#ffffff33"
rim = ["#151515e6", "#c8c8c859", "#c8c8c859", "#0000005c"]
pointer = {{ width = 25, height = 13 }}
tile_gap = 4
window_icon = "images/dock-menu-window.png"
# Light grey on the dark box, where the menus' own are dark.
submenu_arrow_shape = {{ width = 8, height = 10, color = "#b2b2b2", end_inset = 13 }}
check_mark_shape = {{ width = 10, height = 11, left_inset = 6, stroke = 2, color = "#b2b2b2", start = [0.5, 5.0], bend = [4.5, 9.5], end = [9.2, 0.3], middle_above_baseline = 4 }}
# A folder's list: 16 icons before the names, rows of 21, and when it is
# taller than the room above the dock it ends 5 below the menu bar and
# scrolls by an arrow strip one row high.
icon_size = 16
icon_gap = 4
icon_item_height = 21
scroll_arrow_height = 19
scroll_speed = 100
top_margin = 5

[volume_display]
width = 211
height = 206
bottom = 140
background = {{ color = "#00000028", radius = 18 }}

[volume_display.pictures]
volume = "images/volume-display-volume.png"
muted = "images/volume-display-muted.png"

[volume_display.segments]
count = 16
width = 7
height = 9
pitch = 9
left = 34
top = 169
color = "#ffffff"
empty_color = "#00000040"

[animation.volume_display]
stay_ms = 1100
fade_out_ms = 700

[lock]
text_color = "#000000"
backdrop_veil = {{ gradient = ["#00000099", "#000000c2"] }}
name_baseline = 146
banner_opacity = 0.5

[lock.box]
width = 238
height = 238
middle_above = 81
fill = {{ gradient = ["#f2f4f3", "#e2e3e3"], radius = 4, border = {{ width = 1, color = "#ffffff99" }} }}
shadow = {{ color = "#00000080", offset = [0, 6], blur = 12 }}

[lock.picture]
size = 84
top = 38
round = true
overlay = "images/login/avatarOverlay.png"

[lock.field]
top = 177
width = 162
height = 27
fill = {{ gradient = ["#f1f1f1", "#ffffff"], positions = [0.07, 0.44], radius = 2, border = {{ width = 2, color = "#599bd778" }} }}
focus_rings = ["#599bd7d9", "#599bd78c", "#599bd73d"]
text_inset = 4
text_size = 12
placeholder_color = "#808080"

[lock.clock]
right = 21
baseline = 20
size = 14
color = "#ffffff8c"
shadow_color = "#00000066"

[lock.cancel]
picture = "images/login/cancel.png"
pressed_picture = "images/login/cancelPressed.png"
bottom = 37
height = 60
title_baseline = 56
text_size = 13
text_color = "#ffffff8c"
pressed_text_color = "#f0f0f0"
shadow_color = "#00000066"

[animation.lock_wrong]
kind = "shake"
swings = [14, -14, 14, -9, 8, -7]
swing_ms = 67
edge_ms = 33

[sounds]
pack = "SeaLion"

[dock.minimized]
shows = "picture"
badge_share = 0.39

[dock.remove_effect]
image = "images/dock-poof.png"
frames = 5
size = 64
frame_ms = 50

[dock.folder]
open_image = "images/dock-folder-tile-open.png"

[dock.folder.grid]
side_padding = 16
cell_width = 128
cell_height = 128
first_row_top = 40
bottom_padding = 10
# The picture is the cell less 28, flush with the cell's top; the name sits
# in the 28 below it.
icon_size = 100
label_baseline = 111
label_width = 116
label_color = "#ffffff"
label_shadow_color = "#000000a0"
title_baseline = 19
title_color = "#ffffff6b"
screen_margin = 32
# A grid is sized for 80% of the free width and height, counting each cell
# 28 wider and higher than it is; the cells shrink to fit (measured on 10.9
# with folders of 1 to 99 files at 1024x768, 1280x800 and 1920x1080).
stage_share = 0.8
fit_spacing = 28
# The entry the arrow keys chose: the whole cell, light at the top and
# fading downwards (measured over the box: grey 212 at the top to 104 at the
# bottom where the box shows 66), corners of 5.
selection = {{ gradient = ["#ffffffc4", "#ffffff33"], radius = 5 }}
# A grid that scrolls fades out over 10 at its top and bottom, and moves by
# whole rows, a row in about 230 ms at an even pace (measured from frames).
scroll_fade = 10
scroll_snap_ms = 230
scroll_snap_curve = "linear"
# The thin scroll bar while it scrolls: the classic one's lane, 6 in from the
# box's ends (measured with scroll bars always shown); the thin one's place
# in it and its fading are not measured.
scroll_bar_width = 7
scroll_bar_image = "images/dock-folder-scroll-thumb.png"
scroll_bar_slice = 3
scroll_bar_inset = 6
scroll_bar_fade_ms = 300
# A name cut short shows whole while the pointer is on it: dark on a light
# capsule 18 high, grey 219 at its top to 165 at its bottom (measured).
label_expanded = {{ fill = {{ gradient = ["#dbdbdb", "#a5a5a5"], radius = 9 }}, text_color = "#000000", height = 18, padding = 9 }}
# Back to the folder before, at the box's top left, beside the title.
back_button = {{ image = "images/dock-folder-back.png", pressed_image = "images/dock-folder-back-pressed.png", left = 7, top = 5 }}
open_image = "images/dock-folder-open.png"

[dock.folder.fan]
icon_size = 64
pitch = 64
turn_per_entry = 1.5
radius = 3000
stage_share = 0.8
most_entries = 16
label_gap = 5
label_lift = 0
label_width = 500
label = {{ background = "#00000080", text_color = "#ffffff", height = 20, padding = 8 }}
shadow = {{ image = "images/dock-folder-item-shadow.png", scale = 1.5, opacity = 0.4, offset_y = 15 }}
open_image = "images/dock-folder-open.png"
open_image_size = 56

[dock.folder.grid.box]
pieces = "images/dock-folder-box"
piece_size = 40
margins = [27, 22, 27, 31]
pointer_width = 45
pointer_height = 13

[dock.shelf]
shape = "slab"
height_above_base = {DOCK_SHELF_HEIGHT_ABOVE_BASE}
slant = {DOCK_SHELF_SLANT}
face_height = {DOCK_SHELF_FACE_HEIGHT}
line_height = {DOCK_SHELF_LINE_HEIGHT}
back_corner_radius = {DOCK_SHELF_BACK_CORNER_RADIUS}
front_corner_heights = {DOCK_SHELF_FRONT_CORNER_HEIGHTS}
front_corner_sizes = {DOCK_SHELF_FRONT_CORNER_SIZES}
clear_above = {DOCK_SHELF_CLEAR_ABOVE}
clear_beside = {DOCK_SHELF_CLEAR_BESIDE}
surface = {displayed_greys(DOCK_SHELF_SURFACE)}
face = {displayed_greys(DOCK_SHELF_FACE)}
line = "{displayed_grey(*DOCK_SHELF_LINE)}"
outline = "{displayed_grey(*DOCK_SHELF_OUTLINE)}"
outline_width = {DOCK_SHELF_OUTLINE_WIDTH}

[dock.indicator]
fill = {{ image = "images/dock-indicator.png" }}
width = 54
height = 12
small_fill = {{ image = "images/dock-indicator-small.png" }}
small_width = 28
small_below_tile_size = {DOCK_INDICATOR_SMALL_BELOW_TILE_SIZE}
center_height = {DOCK_INDICATOR_CENTER_HEIGHT}

[dock.separator]
image = "images/dock-separator.png"
width = {DOCK_SEPARATOR_WIDTH}
bottom = {DOCK_SEPARATOR_BOTTOM}
top_gap = {DOCK_SEPARATOR_TOP_GAP}

[dock.reflection]
opacity = {DOCK_REFLECTION_OPACITY}
overlap = {DOCK_REFLECTION_OVERLAP}
clip_bottom = {DOCK_REFLECTION_CLIP_BOTTOM}
blur = {DOCK_REFLECTION_BLUR:.4f}
contrast = {DOCK_REFLECTION_CONTRAST}
brightness = {DOCK_REFLECTION_BRIGHTNESS}

[dock.floor_shadow]
color = "{displayed_grey(*DOCK_FLOOR_SHADOW)}"
height = 0.5
blur = {DOCK_FLOOR_SHADOW_BLUR:.4f}

[dock.icon_shadow]
color = "{displayed_grey(*DOCK_ICON_SHADOW)}"
blur = {DOCK_ICON_SHADOW_BLUR}
raise = {DOCK_ICON_SHADOW_RAISE}

[dock.remove_pointer]
image = "images/dock-remove-pointer.png"
hot_spot = {DOCK_REMOVE_POINTER_HOT_SPOT}

[dock.side]
tile_margin = 0
headroom = {DOCK_SIDE_HEADROOM}
base = {DOCK_SIDE_BASE}
end_padding = {DOCK_SIDE_END_PADDING}
row_shift = 0
end_trim = 0
reflection = false
floor_shadow = false
icon_shadow = false
label = {{ gap = {DOCK_SIDE_LABEL_GAP}, pointer_height = 0 }}
separator = {{ image = "images/dock-separator-side.png", bottom = {DOCK_SIDE_SEPARATOR_INSET}, top_gap = {DOCK_SIDE_SEPARATOR_INSET} }}

[dock.side.shelf]
shape = "side"
height_above_base = [1, {DOCK_SIDE_HEADROOM}]
corner_radius = [{DOCK_SIDE_CORNER_RADIUS[0]:.4f}, {DOCK_SIDE_CORNER_RADIUS[1]:.4f}]
surface = "{displayed_grey(*DOCK_SIDE_SURFACE)}"
inner_line = "{displayed_grey(*DOCK_SIDE_INNER_LINE)}"
highlight = "{displayed_grey(*DOCK_SIDE_HIGHLIGHT)}"
highlight_width = 1.25
outline = "{displayed_grey(*DOCK_SIDE_OUTLINE)}"

[dock.side.indicator]
fill = {{ image = "images/dock-indicator-side.png" }}
width = 16
height = 6
small_fill = {{ image = "images/dock-indicator-side-small.png" }}
small_width = 12
center_height = {DOCK_SIDE_INDICATOR_CENTER}

[dock.trash]
empty_image = "images/dock-trash-empty.png"
full_image = "images/dock-trash-full.png"

[dock.label]
background = "#1e1e1e99"
text_color = "#ffffff"
height = 20
text_baseline = 14
padding = 10
pointer_width = 11
pointer_height = 6
gap = 5
fade_out_ms = 300
fade_out_curve = "ease-in-out-sine"
text_shadow = {{ color = "#000000", offset_y = 1, blur = 2 }}
max_text_width = 600

[dock.launch_bounce]
half_period_ms = {DOCK_BOUNCE_HALF_PERIOD_MS}
height = {DOCK_BOUNCE_HEIGHT}
longest_ms = {DOCK_BOUNCE_LONGEST_MS}

[dock.attention_bounce]
cycle_ms = 2000
hops = [[500, 1.0], [326, 0.5], [212, 0.25]]
height = [1.0, 1]
first_ms = 60000
again_every_ms = 60000
again_ms = 3000

[icons]
theme = "SeaLion"

# Made by make_cursors.py into the icon theme's folder.
[cursors]
theme = "SeaLion"
size = 24

[controls]
kvantum_base = "KvMojaveLight"
window_color = "{CONTROL_WINDOW_COLOR}"
text_color = "#000000"
base_color = "#ffffff"
# alternateSelectedControlColor for the highlight colour Blue.
highlight_color = "#3875d7"
highlight_text_color = "#ffffff"
# What the controls are tinted with: the appearance's, not the highlight's.
accent_color = "#5199db"
# selectedTextBackgroundColor and selectedTextColor; secondarySelectedControlColor
# (white 0.8314) while the window isn't the key one.
text_highlight_color = "#b5d5ff"
text_highlight_text_color = "#000000"
text_highlight_inactive_color = "#d4d4d4"

# General's highlight colours: AppleHighlightColor as highlightColors.plist has
# it, and the colour AppKit marks a selected row with for each
# (+[NSDynamicSystemColor alternateSelectedControlColor], its two tables).
[controls.highlight_choices]
graphite = {{ text = "#c7d0db", selection = "#738499" }}
silver = {{ text = "#c6c6c6", selection = "#7f7f7f" }}
blue = {{ text = "#b5d5ff", selection = "#3875d7" }}
gold = {{ text = "#fbed73", selection = "#ffc11f" }}
red = {{ text = "#ffb18c", selection = "#f34648" }}
orange = {{ text = "#ffd281", selection = "#ff8a22" }}
green = {{ text = "#c3f991", selection = "#66c547" }}
purple = {{ text = "#e9b8ff", selection = "#8c4eb8" }}

[controls.tool_bar]
fill = ["#d1d1d1", "#b0b0b0"]
bottom_line = "#696969"
fill_inactive = ["#eeeeee", "#e0e0e0"]
bottom_line_inactive = "#a6a6a6"

# -[NSTableRowView drawSelectionInRect:]: one flat colour, primarySelectionColor
# or, in a window that isn't the key one, secondarySelectedControlColor. Only a
# source list has the appearance's gradient, and the toolkits cannot tell one.
[controls.selected_item]
fill = ["#3875d7"]
text_color = "#ffffff"
fill_inactive = ["#d4d4d4"]
text_color_inactive = "#000000"

[controls.button]
slice = {CONTROL_BUTTON_BOX_SLICE}
normal = "images/controls/button-box.png"
pressed = "images/controls/button-pressed-box.png"
disabled = "images/controls/button-disabled-box.png"
default = "images/controls/button-default-box.png"
default_pressed = "images/controls/button-default-pressed-box.png"

[controls.checkbox]
size = {CONTROL_INDICATOR_SIZE}
off = {{ normal = "images/controls/checkbox-off.png", pressed = "images/controls/checkbox-off-pressed.png", disabled = "images/controls/checkbox-off-disabled.png" }}
on = {{ normal = "images/controls/checkbox-on.png", pressed = "images/controls/checkbox-on-pressed.png", disabled = "images/controls/checkbox-on-disabled.png" }}
mixed = {{ normal = "images/controls/checkbox-mixed.png" }}

[controls.radio]
size = {CONTROL_INDICATOR_SIZE}
off = {{ normal = "images/controls/radio-off.png", pressed = "images/controls/radio-off-pressed.png", disabled = "images/controls/radio-off-disabled.png" }}
on = {{ normal = "images/controls/radio-on.png", pressed = "images/controls/radio-on-pressed.png", disabled = "images/controls/radio-on-disabled.png" }}

[controls.text_field]
slice = {CONTROL_TEXT_FIELD_SLICE}
normal = "images/controls/text-field.png"
disabled = "images/controls/text-field-disabled.png"

[controls.progress_bar]
track = "images/controls/progress-track.png"
track_slice = {CONTROL_PROGRESS_TRACK_SLICE}
fill = "images/controls/progress-fill.png"
shows_percentage = false

[controls.tabs]
slice = {CONTROL_TAB_SLICE}
normal = "images/controls/tab.png"
pressed = "images/controls/tab-pressed.png"
selected = "images/controls/tab-selected.png"
selected_pressed = "images/controls/tab-selected-pressed.png"
disabled = "images/controls/tab-disabled.png"
selected_text_color = "#ffffff"
joined = true
centered = true
on_pane_edge = true
pane = "images/controls/tab-pane.png"
pane_slice = {CONTROL_TAB_PANE_SLICE}

[controls.popup_button]
slice = {CONTROL_POPUP_SLICE}
normal = "images/controls/popup.png"
pressed = "images/controls/popup-pressed.png"
disabled = "images/controls/popup-disabled.png"
includes_arrows = true
text_inset = {CONTROL_POPUP_TEXT_INSET}

[controls.tool_button]
slice = {CONTROL_TOOL_BUTTON_SLICE}
normal = "images/controls/tool-button.png"
pressed = "images/controls/tool-button-pressed.png"
disabled = "images/controls/tool-button-disabled.png"

[controls.slider]
track = "images/controls/slider-track.png"
track_slice = {CONTROL_SLIDER_TRACK_SLICE}
thumb = "images/controls/slider-thumb.png"
thumb_pressed = "images/controls/slider-thumb-pressed.png"
thumb_disabled = "images/controls/slider-thumb-disabled.png"

[animation.minimize]
kind = "genie"
duration_ms = 500
scale_duration_ms = 250

[animation.window_open]
kind = "pop"
duration_ms = 200
curve = "ease-out"
programs = ["darwinism-textedit", "darwinism-preview", "darwinism-quicktime"]
fading_programs = ["darwinism-about-classic"]
from_icon_ms = [150, 270]

[animation.window_close]
kind = "return"
duration_ms = 150
curve = "linear"

[animation.window_resize]
kind = "blend"
duration_ms = 320
curve = "ease-in-out"

[desktops]
gap = 64
gap_color = "#000000"
full_screen_backdrop = {{ gradient = ["#51525b", "#2d2d32"], radial = {{ from = [0.5, 0.4], to = [1.2, -0.5] }} }}

[animation.desktop_switch]
duration_ms = 517
curve = [0.3, 0.525, 0.25, 1.0]

[animation.dock_hide]
duration_ms = 240
step_ms = 60
curve = "ease-in-out"
show_delay_ms = 150
hide_delay_ms = 0

[animation.panel_hide]
duration_ms = 250
curve = "ease-in-out-sine"
show_delay_ms = 150
hide_delay_near_ms = 500
hide_delay_ms = 150
hide_delay_reach = 100

[animation.session_start]
duration_ms = 800
scale = 0.8
curve = [0.42, 0.0, 0.58, 1.0]
dock_ms = 370

[animation.fullscreen]
duration_ms = 1000
curve = [0.25, 0.1, 0.25, 1.0]
slide_curve = [0.3642, 0.0, 0.6358, 1.0]

[animation.window_overview]
duration_ms = 240
curve = "ease-in-out"

[animation.app_grid]
kind = "zoom"
duration_ms = 250
close_duration_ms = 250
away_scale = 1.05
curve = "ease-in"
close_curve = "ease-out"

[animation.dock_folder]
kind = "grow"
duration_ms = 380
close_duration_ms = 260
curve = "ease-out-cubic"

[animation.dock_folder_fan]
kind = "rise"
duration_ms = 250
close_duration_ms = 250
curve = "ease-in-out"
close_curve = "ease-in-out"

[animation.app_grid_page]
kind = "slide"
duration_ms = 490
curve = "ease-out"

[animation.banner]
arrive = {{ kind = "swing", duration_ms = 700, curve = "ease-in-out", angle = 93, radius = 64, eye_distance = 1317, lower = 15 }}
leave = {{ kind = "slide", fade = true, duration_ms = 600, curve = "ease-in-out" }}
replaced = {{ kind = "fade", duration_ms = 250, curve = "ease-in-out" }}

[desktop]
background = {{ image = "{THEME_DESKTOP_PICTURES}/{DEFAULT_DESKTOP_PICTURE}", fit = "cover" }}
pictures = "{THEME_DESKTOP_PICTURES}"

[desktop.icons]
icon_size = 64
row_pitch = 112
column_pitch = 112
top = 8
edge_to_icon_middle = 62
bottom_room = 110
picked = {{ color = "#0000004f", radius = 3, border = {{ color = "#ffffff3b", width = 2 }} }}
picked_reach = 4
grid_spacing = 54
arrange_ms = 250
name = {{ color = "#ffffff", info_color = "#b6d7ff", shadow_color = "#000000a0", height = 18, padding = 7, gap = 5, most_width = 110, lines = 2, one_line_up_to_spacing = 25, picked_background = {{ color = "#3875d7", radius = 9 }} }}
preview_frame = {{ color = "#ffffff", width = 3, share = 0.86, shadow_color = "#00000080", shadow_blur = 4, shadow_drop = 1 }}
band = {{ color = "#ffffff26", border_color = "#ffffff91", border_width = 1 }}
"""


def copy_user_pictures(root: Path, output: Path) -> None:
    """Copies Apple's User Pictures categories if present in the installer."""
    src = root / "Library/User Pictures"
    if not src.is_dir():
        return
    dest = output / "user-pictures"
    for pic in sorted(src.rglob("*")):
        if not pic.is_file() or pic.suffix.lower() not in (".png", ".jpg", ".jpeg", ".tif", ".tiff"):
            continue
        rel = pic.relative_to(src)
        out_path = (dest / rel).with_suffix(".png" if pic.suffix.lower() in (".tif", ".tiff") else pic.suffix.lower())
        out_path.parent.mkdir(parents=True, exist_ok=True)
        if pic.suffix.lower() in (".tif", ".tiff"):
            Image.open(pic).convert("RGBA").save(out_path, "PNG")
        else:
            shutil.copyfile(pic, out_path)


# The login window's pictures, by the names LoginUICore gives them. Its set
# for a dark backdrop ("_s1", "_s4") is only drawn by the lock screen, except
# the password field's arrow.
LOGIN_PICTURES_DIR = ("System/Library/PrivateFrameworks/LoginUIKit.framework/Versions/A/Frameworks/"
                      "LoginUICore.framework/Versions/A/Resources")
# "_s1" is the login window's own set; without it the files are the grey
# startup screen's.
LOGIN_PICTURES = [
    "apple_s1", "avatarOverlay", "cancel", "cancelPressed", "avatarSelection-1line", "avatarSelection-2lines",
    "exit", "exitPressed", "go_s4", "goPressed_s4",
    "magicPocketShadowLeft", "magicPocketShadowRight", "OtherUser",
    "shiftLeft", "shiftLeftPressed", "shiftRight", "shiftRightPressed",
    *(f"{name}{state}_s1" for name in ("sleep", "restart", "shutDown") for state in ("", "Pressed")),
    *(f"{field}-{part}" for field in ("textfield", "textfieldSelection")
      for part in ("LeftCap", "Tile", "RightCap")),
]


def make_login_pictures(root: Path, images_dir: Path) -> None:
    """Copies the login window's pictures, for the login screen's theme."""
    source_dir = root / LOGIN_PICTURES_DIR
    target_dir = images_dir / "login"
    for name in LOGIN_PICTURES:
        for suffix in ("", "@2x"):
            picture = source_dir / f"{name}{suffix}.png"
            if picture.is_file():
                target_dir.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(picture, target_dir / picture.name)


TERMINAL_PROFILES_DIR = "Applications/Utilities/Terminal.app/Contents/Resources/Initial Settings"


def _archive_class(objects, obj):
    try:
        klass = obj["$class"]
        if isinstance(klass, plistlib.UID):
            klass = objects[klass.data]
        name = klass.get("$classname") if isinstance(klass, dict) else klass
        if isinstance(name, plistlib.UID):
            name = objects[name.data]
        return name
    except Exception:
        return "?"


def _archive_floats(objects, obj, key):
    raw = obj.get(key)
    if raw is None:
        return None
    if isinstance(raw, plistlib.UID):
        raw = objects[raw.data]
    if isinstance(raw, bytes):
        raw = raw.decode("ascii")
    return [float(part) for part in raw.strip("\x00").split()]


def _archive_color(data):
    """An archived NSColor as (r, g, b, a) floats in 0…1, or None.

    [VERIFIED] against Terminal 2.4's .terminal files: NSRGB carries three
    floats (four with alpha), NSWhite one or two (white, alpha)."""
    objects = plistlib.loads(data)["$objects"]
    for obj in objects:
        if not isinstance(obj, dict):
            continue
        if _archive_class(objects, obj) not in ("NSColor", "NSCalibratedRGBColor", "NSDeviceRGBColor",
                                                "NSCalibratedWhiteColor", "NSDeviceWhiteColor"):
            continue
        rgb = _archive_floats(objects, obj, "NSRGB")
        if rgb is not None:
            return tuple((rgb + [1.0])[:4] if len(rgb) == 3 else rgb[:4])
        white = _archive_floats(objects, obj, "NSWhite")
        if white is not None:
            alpha = white[1] if len(white) > 1 else 1.0
            return (white[0], white[0], white[0], alpha)
    return None


def _archive_font(data):
    """An archived NSFont as (family, point size), or None."""
    objects = plistlib.loads(data)["$objects"]
    for obj in objects:
        if not isinstance(obj, dict) or _archive_class(objects, obj) != "NSFont":
            continue
        def text(key):
            raw = obj.get(key)
            return objects[raw.data] if isinstance(raw, plistlib.UID) else raw
        name = text("NSName") or ""
        size = text("NSSize")
        family = name.split("-")[0]  # Menlo-Regular -> Menlo
        family = {"AndaleMono": "Andale Mono"}.get(family, family)
        return family, float(size) if size is not None else None
    return None


def terminal_profiles_theme_text(root):
    """[terminal] and [terminal.profiles.*] decoded from Terminal.app's
    Initial Settings .terminal files, so the port reads the original's exact
    profile values from the theme instead of hardcoding them (AGENTS.md §3).
    Empty when the files are absent (a work root without Terminal.app)."""
    profiles_dir = root / TERMINAL_PROFILES_DIR
    if not profiles_dir.is_dir():
        return ""
    lines = ["", "[terminal]"]
    settings_file = profiles_dir / "settings.plist"
    if settings_file.is_file():
        default = plistlib.loads(settings_file.read_bytes()).get("Default Settings")
        if default:
            lines.append(f'default_profile = "{default}"')
    colour_keys = (("BackgroundColor", "background"), ("TextColor", "text"),
                   ("TextBoldColor", "bold_text"), ("SelectionColor", "selection"),
                   ("CursorColor", "cursor"))
    for profile_file in sorted(profiles_dir.glob("*.terminal")):
        profile = plistlib.loads(profile_file.read_bytes())
        name = profile.get("name") or profile_file.stem
        lines += ["", f'[terminal.profiles."{name}"]']
        if "Font" in profile:
            font = _archive_font(profile["Font"])
            if font and font[1] is not None:
                lines.append(f'font = {{ family = "{font[0]}", size = {font[1]:g} }}')
        if "FontAntialias" in profile:
            lines.append(f"antialias = {'true' if profile['FontAntialias'] else 'false'}")
        for source, key in colour_keys:
            if source not in profile:
                continue
            colour = _archive_color(profile[source])
            if colour is None:
                continue
            r, g, b, a = colour
            lines.append(f'{key} = "#{round(r * 255):02x}{round(g * 255):02x}{round(b * 255):02x}"')
            if a < 1.0:
                lines.append(f"{key}_alpha = {a:g}")
        if "CursorBlink" in profile:
            lines.append(f"blink_cursor = {'true' if profile['CursorBlink'] else 'false'}")
        if "CursorType" in profile:
            lines.append(f"cursor_shape = {int(profile['CursorType'])}")
        if "rowCount" in profile:
            lines.append(f"rows = {int(profile['rowCount'])}")
        if "columnCount" in profile:
            lines.append(f"columns = {int(profile['columnCount'])}")
        if "shellExitAction" in profile:
            lines.append(f"on_exit = {int(profile['shellExitAction'])}")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("work", type=Path, help="the work folder: root/ and artwork/")
    parser.add_argument("output", type=Path, help="theme directory to create")
    arguments = parser.parse_args()

    root = arguments.work / "root"
    artwork_dir = arguments.work / "artwork"

    images_dir = arguments.output / "images"
    images_dir.mkdir(parents=True, exist_ok=True)

    picture_size = copy_button_pictures(artwork_dir, images_dir)
    copy_shared_art(artwork_dir, images_dir, PANEL_BACKGROUND_ENTRY, "panel-background")
    copy_shared_art(artwork_dir, images_dir, PANEL_LOGO_ENTRY, "panel-logo")
    make_logo_mask(root, images_dir)
    copy_shared_art(artwork_dir, images_dir, PANEL_TITLE_HIGHLIGHT_ENTRY, "panel-title-highlight")
    copy_shared_art(artwork_dir, images_dir, PANEL_LOGO_HIGHLIGHTED_ENTRY, "panel-logo-highlighted")
    copy_shared_art(artwork_dir, images_dir, MENU_HIGHLIGHT_ENTRY, "menu-highlight")
    write_menu_search_pictures(root, images_dir)

    copy_dock_pictures(root / DOCK_RESOURCES, images_dir)
    join_scroll_thumb(root / DOCK_RESOURCES, images_dir)
    copy_fan_shadow(root / DOCK_RESOURCES, images_dir)
    copy_control_pictures(artwork_dir, images_dir)
    join_popup_buttons(artwork_dir, images_dir)
    copy_menu_pictures(artwork_dir, images_dir)
    cut_button_boxes(images_dir)
    trim_toolbar_separator(images_dir)
    make_toolbar_glyphs(artwork_dir, images_dir)
    make_tab_glyphs(root, images_dir)
    make_tab_wells(images_dir)
    make_music_pictures(artwork_dir, images_dir)
    make_app_pictures(root, artwork_dir, images_dir)
    make_calculator_pictures(root, artwork_dir, images_dir)
    copy_app_grid_pictures(root / DOCK_RESOURCES, images_dir)
    copy_window_overview_pictures(root / DOCK_RESOURCES, images_dir)
    copy_settings_pictures(root / SETTINGS_RESOURCES, images_dir)
    make_general_pane_pictures(root / GENERAL_PANE_RESOURCES, images_dir)
    make_notifications_pane_pictures(root / NOTIFICATIONS_PANE_RESOURCES, images_dir)
    make_settings_arrows(artwork_dir, images_dir)
    extract_dashboard_assets(root, images_dir)

    copy_desktop_pictures(root / DESKTOP_PICTURES,
        arguments.output / THEME_DESKTOP_PICTURES)
    copy_typeface(root, arguments.output / THEME_FONTS)
    for name in TERMINAL_FONT_FILES:
        if (root / name).is_file():
            shutil.copyfile(root / name, arguments.output / THEME_FONTS / Path(name).name)
    status_icons = make_status_pictures(root, images_dir)
    input_pictures = make_input_pictures(root, images_dir)
    make_volume_display_pictures(root, images_dir)
    dialog_icons = make_dialog_pictures(root, images_dir)
    copy_about_pictures(root, images_dir)
    copy_dock_window_icon(root, images_dir)
    display_picture_lines = make_display_pane_pictures(root, images_dir)
    copy_toolbar_selection_picture(root, images_dir)
    banner_backgrounds = copy_notification_pictures(root, images_dir)
    copy_notification_list_pictures(root, images_dir)
    make_login_pictures(root, images_dir)
    copy_user_pictures(root, arguments.output)
    import make_app_assets
    app_asset_count = make_app_assets.populate_app_assets(
        root, images_dir, arguments.output,
        design_prefix="sl",
        is_dark=False,
        artwork_dir=artwork_dir,
        convert_pdf_fn=convert_status_picture,
    )
    print(f"wrote {app_asset_count} app-assets into {arguments.output / 'app-assets'}")
    make_graphite_appearance(root, artwork_dir, arguments.output)
    status_icons["preferences-system-notifications"] = "images/notifications/list-status.png"
    status_icons["preferences-system-notifications-quiet"] = "images/notifications/list-status-quiet.png"
    theme_text = build_theme_text(picture_size, status_icons, dialog_icons, banner_backgrounds, display_picture_lines,
                                  input_pictures)
    if "[apps.names]" not in theme_text:
        theme_text = theme_text.rstrip() + """

[apps.names]
darwinism-finder = "Finder"
darwinism-itunes = "iTunes"
darwinism-ical = "iCal"
darwinism-quicktime = "QuickTime Player"
darwinism-textedit = "TextEdit"
darwinism-activity-monitor = "Activity Monitor"
darwinism-font-book = "Font Book"
darwinism-messages = "Messages"
darwinism-preview = "Preview"
# The tabbed panel is a window of System Information.app in Mavericks.
darwinism-about = "System Information"
darwinism-about-classic = "About This Mac"
startup_disk = "Macintosh HD"
"""
    theme_text = theme_text.rstrip() + terminal_profiles_theme_text(root)
    (arguments.output / "theme.toml").write_text(theme_text)

    picture_count = len(list(images_dir.glob("**/*.png")))
    print(f"wrote {arguments.output}/theme.toml and {picture_count} pictures")


if __name__ == "__main__":
    main()
