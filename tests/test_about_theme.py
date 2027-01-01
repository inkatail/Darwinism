"""The Mavericks About window's artwork, made only from installer files."""

import io
import itertools
import json
import os
import re
import struct
import sys
import tempfile
import tomllib
import unittest
from pathlib import Path
from unittest import mock

from PIL import Image

BACKEND = Path(os.environ["ABOUT_THEME_BACKEND_DIR"])
sys.path.insert(0, str(BACKEND))

import make_theme  # noqa: E402
import make_dark_theme  # noqa: E402
import make_app_assets  # noqa: E402


def write_icns(path, colour):
    """A small ICNS with one PNG element, large enough for every About size."""
    picture = Image.new("RGBA", (256, 256), colour)
    from io import BytesIO

    encoded = BytesIO()
    picture.save(encoded, format="PNG")
    payload = encoded.getvalue()
    chunk = b"ic13" + struct.pack(">I", len(payload) + 8) + payload
    path.write_bytes(b"icns" + struct.pack(">I", len(chunk) + 8) + chunk)


def write_tiff(path):
    """The loginwindow picture at its ordinary and double densities."""
    first = Image.new("RGBA", (214, 124), (10, 20, 30, 255))
    second = Image.new("RGBA", (428, 248), (10, 20, 30, 255))
    first.save(path, save_all=True, append_images=[second])


class AboutThemeTest(unittest.TestCase):
    def test_copy_about_pictures(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            output = Path(temporary) / "output"
            output.mkdir()
            core = root / make_theme.CORETYPES_RESOURCES
            core.mkdir(parents=True)
            for name, colour in (
                (make_theme.ABOUT_PICTURE, (1, 2, 3, 255)),
                (make_theme.ABOUT_DISPLAY_PICTURE, (4, 5, 6, 255)),
                (make_theme.ABOUT_GENERIC_DISPLAY_PICTURE, (4, 5, 7, 255)),
                (make_theme.ABOUT_SERVICE_PICTURE, (17, 18, 19, 255)),
            ):
                write_icns(core / name, colour)

            # The Storage tab's drive icon comes from IOStorageFamily.kext,
            # not CoreTypes (RE_SPEC, "Storage drive icon").
            storage = root / make_theme.IOSTORAGEFAMILY_RESOURCES
            storage.mkdir(parents=True)
            write_icns(storage / make_theme.ABOUT_DISK_PICTURE, (7, 8, 9, 255))

            loginwindow = root / make_theme.DIALOG_PICTURES_DIR
            loginwindow.mkdir(parents=True)
            write_tiff(loginwindow / make_theme.ABOUT_OS_PICTURE)

            information = root / make_theme.SYSTEM_INFORMATION_RESOURCES
            information.mkdir(parents=True)
            Image.new("RGBA", (103, 90), (11, 12, 13, 255)).save(information / "MacOSX.png")
            Image.new("RGBA", (128, 128), (14, 15, 16, 255)).save(information / "AppleCareBox.png")
            for name in make_theme.ABOUT_LINK_ARROWS:
                (information / name).write_bytes(b"test PDF; conversion is mocked")

            def convert_arrow(source, target, density):
                Image.new("RGBA", (14 * density, 14 * density), (20, 21, 22, 255)).save(target)

            with mock.patch.object(make_theme, "convert_status_picture", side_effect=convert_arrow) as converter:
                make_theme.copy_about_pictures(root, output)
            self.assertEqual(converter.call_count, 2 * len(make_theme.ABOUT_LINK_ARROWS))

            expected = {
                "about.png": (248, 248),
                "about@2x.png": (496, 496),
                "about-display.png": (256, 256),
                "about-display@2x.png": (512, 512),
                "about-generic-display.png": (256, 256),
                "about-generic-display@2x.png": (512, 512),
                "about-disk.png": (80, 80),
                "about-disk@2x.png": (160, 160),
                "about-os.png": (214, 124),
                "about-os@2x.png": (428, 248),
                "about-resources.png": (103, 90),
                "about-resources@2x.png": (206, 180),
                "about-service.png": (64, 64),
                "about-service@2x.png": (128, 128),
                "about-applecare.png": (128, 128),
                "about-applecare@2x.png": (256, 256),
                "about-arrow-right.png": (14, 14),
                "about-arrow-right@2x.png": (28, 28),
                "about-arrow-right-selected.png": (14, 14),
                "about-arrow-right-selected@2x.png": (28, 28),
                "about-arrow-left.png": (14, 14),
                "about-arrow-left@2x.png": (28, 28),
                "about-arrow-left-selected.png": (14, 14),
                "about-arrow-left-selected@2x.png": (28, 28),
            }
            for name, size in expected.items():
                with self.subTest(name=name), Image.open(output / name) as picture:
                    self.assertEqual(picture.size, size)
            with Image.open(output / "about.png") as picture:
                self.assertEqual(picture.getpixel((0, 0)), (1, 2, 3, 255))
            with Image.open(output / "about-disk.png") as picture:
                # From IOStorageFamily.kext's Internal.icns, not CoreTypes.
                self.assertEqual(picture.getpixel((0, 0)), (7, 8, 9, 255))
            with Image.open(output / "about-service.png") as picture:
                self.assertEqual(picture.getpixel((0, 0)), (17, 18, 19, 255))
            with Image.open(output / "about-resources.png") as picture:
                self.assertEqual(picture.getpixel((0, 0)), (11, 12, 13, 255))

    def test_copy_menu_pictures(self):
        """The menu background comes from the decoded ArtFile, at both densities."""
        with tempfile.TemporaryDirectory() as temporary:
            artwork = Path(temporary) / "artwork"
            images = Path(temporary) / "images"
            images.mkdir()
            for folder, size, colour in (("artfile-1x", 20, (247, 247, 247, 251)),
                                         ("artfile-2x", 40, (247, 247, 247, 251))):
                target = artwork / folder
                target.mkdir(parents=True)
                Image.new("RGBA", (size, size), colour).save(target / f"0943-{make_theme.MENU_BACKGROUND_TAGS}.png")
            make_theme.copy_menu_pictures(artwork, images)
            for name, size in (("menu-allround.png", 20), ("menu-allround@2x.png", 40)):
                with self.subTest(name=name), Image.open(images / name) as picture:
                    self.assertEqual(picture.size, (size, size))
                    self.assertEqual(picture.getpixel((size // 2, size // 2)), (247, 247, 247, 251))

    def test_copy_menu_pictures_refuses_a_missing_facet(self):
        with tempfile.TemporaryDirectory() as temporary:
            artwork = Path(temporary) / "artwork"
            images = Path(temporary) / "images"
            images.mkdir()
            (artwork / "artfile-1x").mkdir(parents=True)
            (artwork / "artfile-2x").mkdir(parents=True)
            with self.assertRaises(SystemExit):
                make_theme.copy_menu_pictures(artwork, images)

    def test_toolbar_selection_pxm_list(self):
        """The pxm# decoder assembles the nine parts and unpremultiplies."""
        self.assertEqual(make_theme.TOOLBAR_SELECTION_PXM, 5470)
        self.assertTrue(make_theme.TOOLBAR_SELECTION_RSRC.endswith(
            "HIToolbox.framework/Versions/A/Resources/Extras2.rsrc"))
        source = (BACKEND / "make_theme.py").read_text()
        self.assertIn('tab_selected = {{ image = "images/about-tab-selected.png", slice = [7, 7, 7, 7] }}',
                      source)
        side, count = make_theme.TOOLBAR_SELECTION_PART, make_theme.TOOLBAR_SELECTION_PARTS
        mask_size = ((side + 15) >> 4) * side * 2
        pixel_size = side * side * 4

        header = bytearray(0x18)
        struct.pack_into("<HHHHH", header, 2, 4, 0, 0, side, side)
        struct.pack_into("<H", header, 0x16, count)
        masks = bytearray()
        pixels = bytearray()
        # Part 2 carries premultiplied pixels (17, 34, 51 at alpha 85) that
        # decode to (51, 102, 153); part 4's first pixel is masked out.
        colours = [(10, 20, 30, 255), (40, 50, 60, 255), (17, 34, 51, 85)]
        for index in range(count):
            for y in range(side):
                word = 0xFE00
                if index == 4 and y == 0:
                    word = 0x7F00  # the leftmost pixel of the row is clear
                masks += struct.pack(">H", word)
            colour = colours[index] if index < len(colours) else (70, 80, 90, 255)
            pixels += bytes(colour) * (side * side)
        blob = bytes(header + masks + pixels)
        self.assertEqual(len(blob), 0x18 + count * (mask_size + pixel_size))

        picture = make_theme.decode_pxm_list(blob)
        self.assertEqual(picture.size, (3 * side, 3 * side))
        self.assertEqual(picture.getpixel((0, 0)), (10, 20, 30, 255))
        self.assertEqual(picture.getpixel((side, 0)), (40, 50, 60, 255))
        self.assertEqual(picture.getpixel((2 * side, 0)), (51, 102, 153, 85))
        self.assertEqual(picture.getpixel((side, side)), (0, 0, 0, 0))
        self.assertEqual(picture.getpixel((3 * side - 1, 3 * side - 1)), (70, 80, 90, 255))

        with self.assertRaises(SystemExit):
            make_theme.decode_pxm_list(blob[:-1])

    def test_copy_toolbar_selection_picture_refuses_a_missing_file(self):
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaises(SystemExit):
                make_theme.copy_toolbar_selection_picture(Path(temporary), Path(temporary))

    def test_tab_well_colors_are_coreui_procedural_well(self):
        """The selected tab's well is CoreUI's ToolbarItemWell, which
        10.9.5 draws procedurally (RE_SPEC U2b, resolved): five full-height
        strips, each a vertical gradient clear at the ends and darkest
        halfway down; the inactive window's ramps carry half the alpha.
        No ArtFile.bin rendition exists."""
        well = make_theme.ABOUT_TAB_WELL
        # (48,48,48) at alpha 176/88, (48,48,48) at 96/48, (96,96,96) at
        # 96/48 over (80,80,80) at 0 — CoreUI colour blobs @0xcbff0,
        # @0xcc0b0, @0xcc170; #rrggbbaa.
        self.assertEqual(well["tab_well_edge_mid"], "#303030b0")
        self.assertEqual(well["tab_well_edge_mid_inactive"], "#30303058")
        self.assertEqual(well["tab_well_inner_mid"], "#30303060")
        self.assertEqual(well["tab_well_inner_mid_inactive"], "#30303030")
        self.assertEqual(well["tab_well_middle_mid"], "#60606060")
        self.assertEqual(well["tab_well_middle_mid_inactive"], "#60606030")
        self.assertEqual(well["tab_well_middle_end"], "#50505000")
        self.assertEqual(well["tab_well_edge_end"], "#00000000")
        self.assertEqual(well["tab_well_inner_end"], "#00000000")
        # The inactive ramps carry exactly half the alpha of the active ones.
        for active, inactive in (("tab_well_edge_mid", "tab_well_edge_mid_inactive"),
                                 ("tab_well_inner_mid", "tab_well_inner_mid_inactive"),
                                 ("tab_well_middle_mid", "tab_well_middle_mid_inactive")):
            self.assertEqual(int(well[inactive][7:9], 16) * 2, int(well[active][7:9], 16))
        source = (BACKEND / "make_theme.py").read_text()
        for key, value in well.items():
            self.assertIn(f'"{key}": "{value}"', source)
        self.assertIn("{about_tab_well_lines}", source)

    def test_reference_overview_uses_the_silver_cinema_display(self):
        self.assertEqual(make_theme.ABOUT_PICTURE, "com.apple.cinema-display.icns")
        self.assertEqual(make_theme.ABOUT_DISPLAY_PICTURE, "com.apple.led-cinema-display-27.icns")
        self.assertEqual(make_theme.ABOUT_GENERIC_DISPLAY_PICTURE, "public.generic-lcd.icns")
        self.assertEqual(make_theme.ABOUT_SERVICE_PICTURE, "ToolbarUtilitiesFolderIcon.icns")
        self.assertEqual(make_theme.ABOUT_RESOURCES_PICTURE, "MacOSX.png")
        self.assertEqual(make_theme.ABOUT_OS_PICTURE, "MacOSX.tiff")
        self.assertEqual(make_theme.ABOUT_FONT_FAMILY, "Lucida Grande")
        source = (BACKEND / "make_theme.py").read_text()
        # 10.9.5 draws the window title regular weight (not bold) — see
        # docs/re/RE_SPEC_Mavericks_Chrome.md.
        self.assertIn('window_title = {{ family = "{TITLE_FONT_FAMILY}", size = {TITLE_FONT_SIZE} }}', source)

    def test_overview_values_follow_their_own_labels(self):
        qml = (BACKEND.parents[3] / "src/apps/about/qml/Mavericks.qml").read_text()
        overview = qml.split("{ top: 97", 1)[1].split("Shell.PushButton", 1)[0]
        self.assertIn("x: 308", overview)
        self.assertIn("width: 259", overview)
        self.assertIn("spacing: 8", overview)
        self.assertIn("width: implicitWidth", overview)
        self.assertIn("horizontalAlignment: Text.AlignLeft", overview)
        self.assertIn("259 - labelText.implicitWidth - 8", overview)
        self.assertNotIn("Text.AlignRight", overview)

    def test_mavericks_runtime_layout_regressions(self):
        repository = BACKEND.parents[3]
        qml = (repository / "src/apps/about/qml/Mavericks.qml").read_text()
        main = (repository / "src/apps/about/qml/Main.qml").read_text()
        for fragment in (
            "orientation: ListView.Horizontal",
            "return width - 50",
            "Math.floor((width - 10) * 0.5)",
            "count === 2 ? 20 : 30",
            "x: (displayDelegate.width - 246) / 2",
            'word("display_name", "%@ Display")',
            'word("display_apple_name", "Apple %@")',
            'word("display_apple_display_name", "Apple %@ Display")',
            'word("display_graphics", "%1 %2 graphics")',
            'picture("generic_display_picture", "images/about-generic-display.png")',
            # SPInfoDisplayCell's texts sit in a container at design x=51
            # (306 wide in a 400 cell); AppKit splits width changes between
            # the flexible margins proportionally (51:43).
            "return (cellWidth - 306) * 51 / 94",
            "x: root.displayContainerX(displayDelegate.width) + 27",
            "y: 234",
            "y: 261",
            "y: 281",
            "y: 303",
            "font.pixelSize: 16",
            "visible: root.appleDisplay(modelData)",
            "return 167 + 58 * memoryRows(slotCount)",
            "function memoryModuleType()",
            'description.replace("a %1 memory module", "a memory module")',
            "height: 58 * memoryPage.rows + 30",
            "height: Math.max(0, 58 * memoryPage.rows - 16)",
            "context.setLineDash([5, 2])",
            'source: root.picture("resources_picture", "images/about-resources.png")',
            "component LinkButton: Item",
            "InfoSeparator {",
            "height: Math.max(0, parent.height - 61)",
            "y: Math.max(0, parent.height - 44)",
            # The selected tab paints CoreUI's procedural ToolbarItemWell
            # (RE_SPEC U2b, resolved) when the theme carries the tab_well_*
            # keys, else the older picture/gradient art.
            "import Darwinism.About 1.0",
            "ToolbarWellItem {",
            "root.looks.tab_well_edge_mid !== undefined",
            "root.looks.tab_well_edge_mid === undefined",
            "root.host.active && root.looks.tab_selected !== undefined",
            "(!root.host.active || root.looks.tab_selected === undefined)",
            # The pressed tab draws no background (AppKit
            # _highlightColorForCell: returns nil); only the label text
            # gains a shadow (RE_SPEC U5).
            'root.looks.tab_label_shadow_color ?? "#00000066"',
            "anchors.verticalCenterOffset: tab.labelShift + 1",
            "width: Math.ceil(measured.advanceWidth + 4) + 6",
            # Storage: SPInfoDiskCell/SPInfoPartitionCell/SPInfoCapacityBarView
            # runtime layout and wording (RE_SPEC, "Storage runtime logic
            # fully decoded").
            "height: 30 + root.storageBoxHeight(modelData)",
            "return (126 > stack && measured > 121 - 8) ? 126 : stack",
            "function diskTitle(disk)",
            "text: root.diskTitle(storageDelegate.modelData)",
            "function partitionTitle(partition)",
            'word("disc_untitled", "Untitled")',
            'root.word("free_out_of", "%1 free out of %2")',
            "y: index * 112",
            "function storageSegments(partition)",
            'color: root.looks.storage_audio_color ?? "#6e9ed4"',
            'color: root.looks.storage_movies_color ?? "#a25fa5"',
            'color: root.looks.storage_photos_color ?? "#f58f62"',
            'color: root.looks.storage_apps_color ?? "#89d263"',
            'color: root.looks.storage_backups_color ?? "#d281c3"',
            'color: root.looks.storage_other_color ?? "#e7d741"',
            "function storageLegendSizes(partition)",
            "text: partitionCell.legendSizes[index]",
            "function fileSize(bytes)",
            "function fileSizeAdaptive(bytes)",
            "function fileSizeDescription(bytes, adaptive)",
            "const fixedDigits = [0, 0, 1, 2, 2, 2, 2, 2, 2]",
            'word("zero_kb", "Zero KB")',
            # SPInfoCapacityBarView drawRect: @0x10000aeb7 — the verified
            # recipe: white-0.9 track, black-0.25 inset underlay + clip,
            # free-portion gloss, edge shades, border lines; and the
            # SPInfoDiskCell @0x10000add8 #f2f2f2 cell background.
            "Canvas {",
            'root.looks.storage_track_color ?? "#e6e6e6"',
            'ctx.fillStyle = "rgba(0,0,0,0.25)"',
            'root.looks.storage_bar_free_top_color ?? "#cccccc"',
            'root.looks.storage_bar_free_bottom_color ?? "#f2f2f2"',
            'ctx.fillStyle = "rgba(0,0,0,0.05)"',
            'g2.addColorStop(0.0, "rgba(0,0,0,0.33)")',
            'g3.addColorStop(1.0, "rgba(0,0,0,0.2)")',
            'g4.addColorStop(0.0, "rgba(0,0,0,0.33)")',
            'root.looks.storage_disk_cell_background ?? "#f4f4f4"',
            # SPInfoCapacityBarLabel drawRect: @0x10000b9fd: category-color
            # fill inset 0.5pt, stroked black at alpha 0.5, line width 0.5.
            'root.looks.storage_swatch_border_color ?? "#00000080"',
            # SPInfoDisk displayName @0x100009696: the size argument uses
            # flags 0x440000 (adaptive ~3 significant digits) and the key
            # tree checks _isHybrid (fusion) before _isOnboardFlash before
            # _isRAID.
            "const size = fileSizeAdaptive(disk.total_bytes)",
            "if (disk.fusion) {",
            "} else if (disk.flash) {",
            "} else if (disk.raid) {",
            # setPartition: @0x1000086a0: capacity == 0 → empty, locked →
            # the capacity size alone, else DISK_FREE_CAPACITY.
            "? root.fileSize(partitionCell.modelData.capacity_bytes)",
            # Memory badge, slot tiles and LinkButton colors are theme
            # looks keys with the Mavericks values as plain fallbacks.
            'root.looks.memory_badge_top ?? "#299bcc"',
            'root.looks.memory_badge_bottom ?? "#1a6180"',
            'root.looks.memory_badge_border ?? "#ffffffe6"',
            'root.looks.memory_badge_text ?? "#ffffff"',
            'root.looks.memory_slot_empty_fill ?? "#ffffff"',
            'root.looks.memory_slot_empty_border ?? "#919191"',
            'root.looks.memory_slot_empty_text ?? "#aaaaaa"',
            'root.looks.memory_slot_fill ?? "#919191"',
            'root.looks.memory_slot_text ?? "#ffffff"',
            'root.looks.link_hover_background ?? "#d3d3d3"',
            'root.looks.link_pressed_background ?? "#808080"',
            'root.looks.link_pressed_text ?? "#ffffff"',
            'root.looks.link_disabled_text ?? "#808080"',
            # The Service tab's texts are SPInfoAppleCareView.nib's own
            # strings, and its box draws no border (NSBorderType 0).
            'root.word("service_text",',
            '"Every Mac comes with a one-year limited warranty',
            'root.word("service_plan_text",',
            '"At any time within your initial one-year warranty period',
        ):
            with self.subTest(fragment=fragment):
                self.assertIn(fragment, qml)
        self.assertIn("readonly property real mavericksMemoryHeight: 167 + 58 * mavericksMemoryRows", main)
        # The displayName key tree order is verified: fusion, then onboard
        # flash, then RAID (SPInfoDisk ivars _isHybrid/@0x2c, _isOnboardFlash/@0x2a,
        # _isRAID/@0x2b checked in that order at 0x1000096c-0x100009701).
        title = qml[qml.index("function diskTitle(disk)"):]
        title = title[:title.index("function partitionTitle")]
        self.assertLess(title.index("if (disk.fusion)"), title.index("disk.flash"))
        self.assertLess(title.index("disk.flash"), title.index("disk.raid"))
        # They have no wording for an external disk.
        self.assertIn("disk.internal === false && !disk.fusion && !disk.flash && !disk.raid", title)
        self.assertIn("readonly property bool mavericksStorageResizable: mavericks && activeTab === 2", main)
        self.assertIn("minimumHeight: mavericksStorageResizable ? 226 : wantedHeight", main)
        # As high as the disks need: SPInfoHardDiskView loadData and maxHeight.
        self.assertIn("Math.min(494, mavericksStorageDocument + 71)", main)
        self.assertIn("Math.max(mavericksStorageHeight, mavericksStorageDocument + 50)", main)
        # SPInfoDisksView layoutSubviews: the first disk 5 up and without a line.
        self.assertIn("header: Item { height: -5 }", qml)
        self.assertIn("visible: storageDelegate.index > 0", qml)
        self.assertIn("property real mavericksStorageZoomHeight: 0", main)
        self.assertIn("? mavericksStorageZoomHeight", main)
        self.assertIn("height = Qt.binding(function() { return wantedHeight })", main)
        separator = (repository / "src/apps/about/qml/InfoSeparator.qml").read_text()
        self.assertIn("orientation: separator.vertical ? Gradient.Vertical : Gradient.Horizontal", separator)
        self.assertIn("Qt.rgba(0.667, 0.667, 0.667, 0.5)", separator)
        self.assertNotIn("images/app_store/tab-selected.png", qml)
        # The port-invented Service texts are replaced by the nib's own.
        self.assertNotIn("Service and support coverage information is not available", qml)
        self.assertNotIn("No extended service plan is offered", qml)
        self.assertNotIn("root.miniButtonLooks", qml)

    def test_both_about_windows_have_their_own_settings(self):
        classic = tomllib.loads(make_theme.about_classic_table())["about_classic"]
        self.assertEqual(classic["layout"], "plain")
        self.assertEqual(classic["width"], 307)
        self.assertEqual(classic["picture"], "images/about-os.png")
        self.assertEqual(classic["picture_size"], [214, 124])
        self.assertEqual(classic["footer_color"], "#808080")
        # Layout metrics verified against the 10.9.5 reference screenshot
        # (re-workspace/mavericks-screenshots/10-9-Mavericks-About-This-Mac.png)
        # and AboutThisMac.nib: the buttons are the nib's 133x28 frames
        # ({{87,27},{133,28}} and {{87,49},{133,28}}), drawn 1:1 so the
        # ArtFile artwork's bevel shows at the reference's exact place.
        self.assertEqual(classic["button_height"], 27)
        self.assertEqual(classic["button_width"], 133)
        self.assertEqual(classic["button_padding"], 13)
        self.assertEqual(classic["button_text_baseline_row"], 15.5)
        self.assertEqual(classic["version_top"], 151)
        self.assertEqual(classic["update_button_top"], 169)
        self.assertEqual(classic["rows_top"], 211)
        self.assertEqual(classic["row_pitch"], 28)
        self.assertEqual(classic["more_button_gap"], 6)
        self.assertEqual(classic["footer_gap"], 12)
        self.assertEqual(classic["bottom_gap"], 11)
        self.assertEqual(make_theme.ABOUT_BACKGROUND, "#f7f7f7")

        config = tomllib.loads((BACKEND / "looks/sea-lion/sea-lion.toml").read_text())
        words = tomllib.loads((BACKEND.parents[3] / "data/config/plain.toml").read_text())["strings"]
        words |= config["strings"]
        config = json.loads(re.sub(r"\{string:(\w+)\}", lambda place: words[place[1]], json.dumps(config)))
        apple_about = config["panel"]["logo_menu"][0]
        self.assertEqual(apple_about["label"], "About This Mac")
        self.assertEqual(apple_about["command"], ["darwinism-about", "--classic"])
        # The Apple menu follows HIToolbox's StandardMenus.nib: About This
        # Mac, Software Update…, App Store…, then System Preferences… and
        # Dock; 10.9 has no Lock Screen item.
        labels = [entry.get("label") for entry in config["panel"]["logo_menu"]]
        self.assertEqual(labels[:3], ["About This Mac", "Software Update…", "App Store…"])
        self.assertEqual(config["panel"]["logo_menu"][1]["command"], ["darwinism-settings", "update"])
        self.assertNotIn("Lock Screen", labels)
        self.assertEqual(config["about"]["name"], "About This Mac")
        self.assertEqual(config["about_classic"]["name"], "About This Mac")
        self.assertEqual(config["about_classic"]["version_lines"],
                         ["Version {os_version}", "Build {kernel}"])
        self.assertEqual(config["about_classic"]["footer"], [
            "TM and © 1983-2014 Apple Inc.",
            "All Rights Reserved.  License Agreement",
        ])
        # The tabbed window's Overview 'System Report…' button
        # (SPInfoSystemView.nib _reportButton, newReportPressed:) opens the
        # report window; the classic panel's 'More Info...'
        # (AboutThisMac.nib moreInfoButton, moreInfoClicked:) opens the
        # tabbed window — the verified showProfileWindow receiver behavior.
        self.assertEqual(config["about"]["report_command"], ["darwinism-system-information"])
        self.assertNotIn("more_command", config["about"])
        self.assertEqual(config["about_classic"]["more_command"], ["darwinism-about", "--tab", "overview"])
        self.assertEqual(config["about_classic"]["words"]["more"], "More Info...")
        # AboutThisMac.nib archives the classic panel's Software Update button
        # as 'Software Update...' with three ASCII periods (NSButtonCell
        # object 105), not the ellipsis character.
        self.assertEqual(config["about_classic"]["words"]["update"], "Software Update...")
        self.assertEqual(config["about"]["words"]["system_report"], "System Report…")
        self.assertNotIn("darwinism-about-classic", config["window"]["joined_tool_bar_apps"])

    def test_theme_names_cover_windows_without_desktop_entries(self):
        repository = BACKEND.parents[3]
        plain = tomllib.loads((repository / "data/themes/plain/theme.toml").read_text())
        self.assertEqual(plain["apps"]["names"]["darwinism-about"], "About This Computer")
        self.assertEqual(plain["apps"]["names"]["darwinism-about-classic"], "About This Computer")
        mavericks = (BACKEND / "make_theme.py").read_text()
        self.assertIn('darwinism-about = "System Information"', mavericks)
        self.assertIn('darwinism-about-classic = "About This Mac"', mavericks)
        mojave = (BACKEND / "make_mojave_theme.py").read_text()
        self.assertIn('darwinism-about = "About This Mac"', mojave)
        self.assertIn('darwinism-about-classic = "About This Mac"', mojave)
        application_name = (repository / "src/shell/ApplicationName.js").read_text()
        self.assertIn("const id = entry?.id ?? appId", application_name)

    def test_dark_button_transform(self):
        theme_text = """[dialog]
button = { slice = [12, 20, 8, 20] }
button_pressed = { slice = [12, 20, 8, 20] }
button_default = { slice = [12, 20, 8, 20] }
button_default_pressed = { slice = [12, 20, 8, 20] }
button_height = 32
button_text_baseline_row = 19
[about]
button = { slice = [0, 17, 0, 17] }
button_pressed = { slice = [0, 17, 0, 17] }
button_disabled = { slice = [0, 17, 0, 17] }
large_button = { slice = [12, 20, 8, 20] }
large_button_pressed = { slice = [12, 20, 8, 20] }
large_button_disabled = { slice = [12, 20, 8, 20] }
mini_button = { slice = [5, 20, 5, 20] }
mini_button_pressed = { slice = [5, 20, 5, 20] }
mini_button_disabled = { slice = [5, 20, 5, 20] }
button_height = 27
button_text_baseline_row = 16
large_button_height = 32
large_button_text_baseline_row = 19
mini_button_height = 20
mini_button_text_baseline_row = 14
[about_classic]
button = { slice = [0, 17, 0, 17] }
button_pressed = { slice = [0, 17, 0, 17] }
button_disabled = { slice = [0, 17, 0, 17] }
button_height = 27
button_text_baseline_row = 16
"""
        theme = make_dark_theme.ThemeText(theme_text)
        make_dark_theme.change_dialog_and_about(theme)
        tables = {name: lines for name, lines in theme.tables}
        about = "\n".join(tables["about"])
        self.assertIn("large_button_height = 25", about)
        self.assertIn("large_button_text_baseline_row = 17", about)
        self.assertIn("mini_button_height = 22", about)
        self.assertIn("mini_button_text_baseline_row = 15", about)
        self.assertIn("slice = [10, 14, 10, 14]", about)
        self.assertIn("slice = [5, 14, 5, 14]", about)
        classic = "\n".join(tables["about_classic"])
        self.assertIn("button_height = 22", classic)
        self.assertIn("button_text_baseline_row = 15", classic)
        self.assertIn("slice = [0, 14, 0, 14]", classic)

        # Themes made before the second About have no [about_classic].
        old_theme = make_dark_theme.ThemeText(theme_text.split("[about_classic]", 1)[0])
        make_dark_theme.change_dialog_and_about(old_theme)

    def test_installer_lists_every_new_source(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text()
        for path in (
            "CoreTypes.bundle/Contents/Resources/com.apple.cinema-display.icns",
            "CoreTypes.bundle/Contents/Resources/public.generic-lcd.icns",
            "CoreTypes.bundle/Contents/Resources/ToolbarUtilitiesFolderIcon.icns",
            "System Information.app/Contents/Resources/MacOSX.png",
            "System Information.app/Contents/Resources/AppleCareBox.png",
            "System Information.app/Contents/Resources/Arrow_Right.pdf",
            "System Information.app/Contents/Resources/Arrow_Right_Selected.pdf",
            "System Information.app/Contents/Resources/Arrow_Left.pdf",
            "System Information.app/Contents/Resources/Arrow_Left_Selected.pdf",
            # The Storage tab's drive icon: IOStorageFamily.kext's Internal.icns
            # (RE_SPEC, "Storage drive icon").
            "IOStorageFamily.kext/Contents/Resources/Internal.icns",
        ):
            with self.subTest(path=path):
                lines = [line for line in needed.splitlines() if line.endswith(path)]
                self.assertEqual(len(lines), 1)
                part, checksum, _ = lines[0].split("\t")
                self.assertIn(part, {"BaseSystem", "Essentials"})
                self.assertEqual(len(checksum), 64)
        cinema = next(line for line in needed.splitlines() if line.endswith("com.apple.cinema-display.icns"))
        self.assertEqual(cinema.split("\t")[:2], [
            "BaseSystem", "97d7858c1442ca7beead9f407e57de7af9e6e7b99d7189b69a590910f7c75d56",
        ])
        expected_checksums = {
            "ToolbarUtilitiesFolderIcon.icns": "50dfbf1018168725796dd0b1457cfbda6b8514a80c01f65570a9b6adc1395f5b",
            "Arrow_Right.pdf": "c7ea943e8d2fb9065d427af79dbf2368900b381606f7a67143424c993f479ab3",
            "Arrow_Right_Selected.pdf": "d9c7bbaa26f306dd1f64913d06dc5803c78b749f14731d867851cf868c989217",
            "Arrow_Left.pdf": "7386af83b7d61618290838c680cb159553446f7ef792497afc5a6944f9db9fd7",
            "Arrow_Left_Selected.pdf": "059f93126b34fe8743edbb07041ed3bd967455ed2bc346693a226b0d3be32df1",
        }
        for name, checksum in expected_checksums.items():
            with self.subTest(name=name):
                line = next(line for line in needed.splitlines() if line.endswith("/" + name))
                self.assertEqual(line.split("\t")[:2], ["BaseSystem", checksum])
        generic = next(line for line in needed.splitlines() if line.endswith("/public.generic-lcd.icns"))
        self.assertEqual(generic.split("\t")[:2], [
            "Essentials", "db1df0dcd87f3a72f06627def5c3cdd1ae476b4fc7cc1f5825a4f1e93c37e76e",
        ])
        extras = next(line for line in needed.splitlines()
                      if line.endswith("HIToolbox.framework/Versions/A/Resources/Extras2.rsrc"))
        self.assertEqual(extras.split("\t")[:2], [
            "BaseSystem", "19b1c4e4ca09407af081f607e0d97e0ea65ebf9ef44ecd4aa66d6cd025ca6557",
        ])
        disk = next(line for line in needed.splitlines()
                    if line.endswith("IOStorageFamily.kext/Contents/Resources/Internal.icns"))
        self.assertEqual(disk.split("\t")[:2], [
            "Essentials", "8d8a750fb65d932dbdf59cbc3a6bbffce1d6615a34653b76963029769d8b8028",
        ])


    def test_overview_buttons_labels_and_picture_match_mavericks(self):
        """RE_SPEC U7.1-U7.3: the Overview's buttons are 28 rows as
        SPInfoSystemView.nib gives their frames, the tab labels and the
        joined title bar's title are regular dark grey with a light emboss
        1pt under the glyphs, and the Overview picture fits its frame
        instead of stretching."""
        source = (BACKEND / "make_theme.py").read_text()
        about = source.split("# OS X 10.9's About This Mac", 1)[1].split("\n[", 1)[0]
        self.assertIn("button_height = 28", about)
        self.assertIn("button_text_baseline_row = 17", about)
        self.assertIn('tab_label_color = "{TAB_LABEL_COLOR}"', about)
        self.assertIn('tab_label_emboss_color = "{TAB_LABEL_EMBOSS_COLOR}"', about)
        self.assertIn('title_color_joined = "{TITLE_COLORS[0]}"', source)
        self.assertIn("title_bold_joined = false", source)
        self.assertIn('title_emboss_color_joined = "{TITLE_EMBOSS_COLOR}"', source)
        # The verified title face and the utility title size (AppKit
        # meta-font chain, docs/re/RE_SPEC_Mavericks_Chrome.md §4).
        self.assertIn('TITLE_FONT_FAMILY = ".Lucida Grande UI"', source)
        self.assertIn("UTILITY_TITLE_FONT_SIZE = 11", source)
        self.assertIn('window_title_utility = {{ family = "{TITLE_FONT_FAMILY}", size = {UTILITY_TITLE_FONT_SIZE} }}', source)
        repository = BACKEND.parents[3]
        qml = (repository / "src/apps/about/qml/Mavericks.qml").read_text()
        self.assertIn('fit: "contain"', qml)
        self.assertIn("tab_label_emboss_color", qml)
        self.assertIn("tab_label_color", qml)
        fill = (repository / "src/shell/Fill.qml").read_text()
        self.assertIn('fill.fit === "contain"', fill)
        self.assertIn("Image.PreserveAspectFit", fill)

    def test_updates_bring_the_button_and_label_fixes(self):
        """Themes imported before these fixes get them at login."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        by_revision = {update["revision"]: update for update in updates}
        corrections = by_revision[18]["corrections"]
        self.assertIn({"table": "about", "key": "button_height", "was": 27, "now": 28},
                      corrections)
        self.assertIn({"table": "about", "key": "button_text_baseline_row", "was": 16, "now": 17},
                      corrections)
        labels = by_revision[19]
        self.assertEqual(labels["themes"], ["sea-lion"])
        self.assertEqual(labels["settings"]["about"]["tab_label_color"], "#4d4d4d")
        self.assertEqual(labels["settings"]["about"]["tab_label_emboss_color"], "#ffffffcc")
        self.assertEqual(labels["settings"]["window.titlebar"]["title_color_joined"], "#4d4d4d")
        self.assertIs(labels["settings"]["window.titlebar"]["title_bold_joined"], False)
        self.assertEqual(labels["settings"]["window.titlebar"]["title_emboss_color_joined"],
                         "#ffffffcc")

    def test_updates_bring_the_charcoal_title_and_utility_panel(self):
        """Revision 20: darker charcoal title, emboss on all windows, utility panels."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        by_revision = {update["revision"]: update for update in updates}
        rev20 = by_revision[20]
        self.assertEqual(rev20["themes"], ["sea-lion"])
        # Utility button artwork requires a re-import (settings cannot add
        # image-referencing sub-tables).
        self.assertTrue(rev20.get("import_brings"))
        self.assertEqual(rev20["settings"]["about"]["tab_label_color"], "#404040")
        self.assertEqual(rev20["settings"]["about"]["toolbar_left_margin"], 8)
        self.assertEqual(rev20["settings"]["window.titlebar"]["title_color"], "#404040")
        self.assertEqual(rev20["settings"]["window.titlebar"]["title_emboss_color"], "#ffffffcc")
        self.assertEqual(rev20["settings"]["window.titlebar"]["height_utility"], 16)
        corrections = rev20["corrections"]
        self.assertIn({"table": "window.titlebar", "key": "title_color_joined",
                       "was": "#4d4d4d", "now": "#404040"}, corrections)
        self.assertIn({"table": "about", "key": "tab_label_color",
                       "was": "#4d4d4d", "now": "#404040"}, corrections)

    def test_updates_bring_the_verified_titlebar_values(self):
        """Revision 21: black title in both states, alpha-0.4 emboss, the
        .LucidaGrandeUI title face, 11pt utility titles, verified button
        geometry (docs/re/RE_SPEC_Mavericks_Chrome.md §§3-6)."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        by_revision = {update["revision"]: update for update in updates}
        rev21 = by_revision[21]
        self.assertEqual(rev21["themes"], ["sea-lion"])
        self.assertEqual(rev21["settings"]["fonts"]["window_title_utility"],
                         {"family": ".Lucida Grande UI", "size": 11})
        self.assertEqual(rev21["settings"]["window.titlebar"]["title_emboss_color"],
                         "#ffffff66")
        corrections = rev21["corrections"]
        self.assertIn({"table": "window.titlebar", "key": "title_color",
                       "was": "#404040", "now": "#000000"}, corrections)
        self.assertIn({"table": "window.titlebar", "key": "title_color_inactive",
                       "was": "#000000a1", "now": "#000000"}, corrections)
        self.assertIn({"table": "window.titlebar", "key": "title_emboss_color",
                       "was": "#ffffffcc", "now": "#ffffff66"}, corrections)
        self.assertIn({"table": "window.titlebar", "key": "title_emboss_color_inactive",
                       "was": "#ffffff40", "now": "#ffffff66"}, corrections)
        self.assertIn({"table": "about", "key": "tab_label_color",
                       "was": "#404040", "now": "#000000"}, corrections)
        self.assertIn({"table": "fonts", "key": "window_title",
                       "was": {"family": "Lucida Grande", "size": 13},
                       "now": {"family": ".Lucida Grande UI", "size": 13}}, corrections)
        self.assertIn({"table": "window.buttons", "key": "edge_inset",
                       "was": 6, "now": 7}, corrections)
        self.assertIn({"table": "window.buttons", "key": "spacing",
                       "was": 4, "now": 5}, corrections)
        self.assertIn({"table": "window.buttons", "key": "edge_inset_utility",
                       "was": 6, "now": 5}, corrections)

    def test_title_bars_are_coreuis(self):
        """The greys, lines, grain and title shading CoreUI draws title bars
        with (docs/re/RE_SPEC_Mavericks_Chrome.md §§3, 7), which revision 74
        brings to imported themes."""
        fills = {
            "background": make_theme.titlebar_fill(
                make_theme.TITLEBAR_ACTIVE, make_theme.TITLEBAR_LINES_ACTIVE, 22),
            "background_inactive": make_theme.titlebar_fill(
                make_theme.TITLEBAR_INACTIVE, make_theme.TITLEBAR_LINES_INACTIVE, 22),
            "background_utility": make_theme.titlebar_fill(
                make_theme.TITLEBAR_ACTIVE, make_theme.TITLEBAR_LINES_ACTIVE, 16),
            "background_utility_inactive": make_theme.titlebar_fill(
                make_theme.TITLEBAR_INACTIVE, make_theme.TITLEBAR_LINES_INACTIVE, 16),
        }
        fills = {key: tomllib.loads(f"fill = {text}")["fill"] for key, text in fills.items()}
        active = fills["background"]
        self.assertEqual(active["gradient"][:3], ["#ebebeb", "#d2d2d2", "#c3c3c3"])
        self.assertEqual(active["positions"][:3], [0, 0.5, 0.75])
        # The last two rows: a tenth of white, then 0.4 of black.
        self.assertEqual(active["gradient"][-1], "#6c6c6c")
        self.assertEqual(active["positions"][-1], 1)
        self.assertAlmostEqual(active["positions"][-2], 21 / 22)
        self.assertEqual(fills["background_inactive"]["gradient"][0], "#fafafa")
        for fill in fills.values():
            self.assertEqual(len(fill["gradient"]), len(fill["positions"]))
            self.assertEqual(fill["positions"], sorted(fill["positions"]))
            self.assertEqual(fill["overlay"]["image"], "images/titlebar-noise.png")

        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = {update["revision"]: update for update in tomllib.load(file)["update"]}
        brought = {(c["table"], c["key"]): c for c in updates[74]["corrections"]}
        for key, fill in fills.items():
            self.assertEqual(brought["window.titlebar", key]["now"], fill)
        before = {c["key"]: c["now"] for c in updates[22]["corrections"]
                  if c["table"] == "window.titlebar"}
        self.assertEqual(brought["window.titlebar", "background"]["was"], before["background"])
        for key, value in (("title_color", make_theme.TITLE_COLORS[0]),
                           ("title_color_inactive", make_theme.TITLE_COLORS_INACTIVE[0]),
                           ("title_emboss_color", make_theme.TITLE_EMBOSS_COLOR),
                           ("title_emboss_color_inactive", make_theme.TITLE_EMBOSS_COLOR_INACTIVE)):
            self.assertEqual(brought["window.titlebar", key]["now"], value)
        settings = updates[74]["settings"]["window.titlebar"]
        self.assertEqual(settings["title_color_bottom"], make_theme.TITLE_COLORS[1])
        self.assertEqual(settings["title_color_inactive_bottom"], make_theme.TITLE_COLORS_INACTIVE[1])

    def test_interface_face_is_the_hidden_one(self):
        """Revision 22 also moves the interface fonts."""
        # The general-UI face is the hidden .LucidaGrandeUI one (§4).
        self.assertEqual(make_theme.UI_FONT_FAMILY, ".Lucida Grande UI")

        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev22 = {update["revision"]: update for update in updates}[22]
        self.assertEqual(rev22["themes"], ["sea-lion"])
        settings = rev22["settings"]["window.titlebar"]
        self.assertEqual(settings["background_utility"]["gradient"][0], "#f7f7f7")
        self.assertEqual(settings["background_utility"]["gradient"][-1], "#8e8e8e")
        self.assertEqual(settings["background_utility_inactive"]["gradient"][-1], "#b3b3b3")
        corrections = rev22["corrections"]
        self.assertIn({"table": "window.titlebar", "key": "separator",
                       "was": ["#00000066"], "now": []}, corrections)
        self.assertIn({"table": "window.titlebar", "key": "highlight",
                       "was": ["#ffffff4d"], "now": []}, corrections)
        self.assertIn({"table": "about", "key": "memory_badge_top",
                       "was": "#409bcc", "now": "#299bcc"}, corrections)
        self.assertIn({"table": "about", "key": "memory_slot_empty_text",
                       "was": "#c8c8c8", "now": "#aaaaaa"}, corrections)
        self.assertIn({"table": "fonts", "key": "interface",
                       "was": {"family": "Lucida Grande", "size": 13},
                       "now": {"family": ".Lucida Grande UI", "size": 13}}, corrections)
        # The old stops came from CoreUI's colour table and carried the
        # noise overlay; both go.
        background = next(c for c in corrections
                          if (c["table"], c["key"]) == ("window.titlebar", "background"))
        self.assertEqual(background["was"]["gradient"],
                         ["#ebebeb", "#d2d2d2", "#c3c3c3", "#b4b4b4"])
        self.assertIn("overlay", background["was"])
        self.assertNotIn("overlay", background["now"])
        self.assertEqual(background["now"]["gradient"][0], "#f9f9f9")
        self.assertEqual(background["now"]["gradient"][-1], "#8c8c8c")

    def test_app_store_bar_is_one_slope(self):
        """Its title bar and toolbar, 22 + 56 rows, are one gradient
        (RE_SPEC_Mavericks_Chrome.md section 7)."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            newest = tomllib.load(file)["update"][-1]
        store = tomllib.loads(make_theme.APP_STORE_TABLE)["app_store"]

        def grey(places, greys, at):
            """Of a gradient, at a part of its height."""
            for (low, high), (first, last) in zip(itertools.pairwise(places), itertools.pairwise(greys)):
                if at <= high:
                    return first + (last - first) * (at - low) / (high - low)
            return greys[-1]

        for state, places, greys in (("", (0, 0.5, 0.75, 1), (234, 207, 191, 176)), ("_inactive", (0, 1), (250, 223))):
            title = newest["settings"][f"window.titlebar.background_joined{state}_for"]["darwinism-app-store"]
            title = [int(colour[1:3], 16) for colour in title["gradient"]]
            fill = store[f"toolbar{state}"]
            tool = [int(colour[1:3], 16) for colour in fill["gradient"]]
            self.assertEqual(title[0], greys[0])
            self.assertEqual(title[-1], tool[0])
            for row in range(56):
                ours = grey(fill.get("positions", (0, 1)), tool, row / 56)
                self.assertAlmostEqual(ours, grey(places, greys, (22 + row) / 78), delta=1.5)
            now = [fix["now"] for fix in newest["corrections"]
                   if fix["table"] == "app_store" and fix["key"] == f"toolbar{state}"]
            self.assertEqual(now, [fill])

    def test_joined_toolbar_continues_the_titlebar_slope(self):
        """The About toolbar runs on from where the joined title bar ends
        (RE_SPEC_Mavericks_Chrome.md section 7)."""
        source = (BACKEND / "make_theme.py").read_text()

        def greys(line):
            return [int(colour[1:3], 16) for colour in re.findall(r"#[0-9a-f]{6}", line)]

        def line_after(marker, heading=""):
            """The greys of the first line beginning with marker, under
            heading if given (the About table's lines use doubled braces, the
            App Store's single ones, so the marker picks the right table)."""
            lines = source[source.index(heading):].splitlines()
            return greys(next(line for line in lines if line.strip().startswith(marker)))

        for state, in_original in (("", (234, 207, 191, 176)), ("_inactive", (250, 236.5, 229.75, 223))):
            bar = line_after("darwinism-about = {{", f"[window.titlebar.background_joined{state}_for]")
            tool = line_after(f"toolbar{state} = {{{{")
            self.assertEqual(tool[0], bar[-1])
            # Both together are the original's slope (averaged greys at 0, .5,
            # .75 and 1) over the 43 rows of this window's bar.
            self.assertEqual(bar[0], in_original[0])
            self.assertEqual(tool[-1], in_original[-1])
            self.assertAlmostEqual(tool[0], in_original[1], delta=1)
            if len(tool) == 3:
                self.assertEqual(tool[1], in_original[2])

        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev23 = {update["revision"]: update for update in updates}[23]
        self.assertEqual(rev23["themes"], ["sea-lion"])
        corrections = rev23["corrections"]
        self.assertIn({"table": "about", "key": "toolbar",
                       "was": {"gradient": ["#d1d1d1", "#b4b4b4"]},
                       "now": {"gradient": ["#d2d2d2", "#bdbdbd"]}}, corrections)
        self.assertIn({"table": "about", "key": "toolbar_inactive",
                       "was": {"gradient": ["#eeeeee", "#e1e1e1"]},
                       "now": {"gradient": ["#eeeeee", "#e5e5e5"]}}, corrections)
        self.assertIn({"table": "app_store", "key": "toolbar",
                       "was": {"gradient": ["#d0d0d0", "#afafaf"]},
                       "now": {"gradient": ["#d1d1d1", "#afafaf"]}}, corrections)

    def test_ui_face_extraction_gives_qt_a_matchable_family(self):
        """The installer cuts the hidden .LucidaGrandeUI faces out of
        LucidaGrande.ttc as standalone fonts whose family really is
        ".Lucida Grande UI" (Qt reads only the first family value, so the
        collection's "System Font" name never matched exactly), with the
        weight class normalised so a bold request matches exactly."""
        from fontTools.fontBuilder import FontBuilder
        from fontTools.pens.ttGlyphPen import TTGlyphPen
        from fontTools.ttLib import TTCollection, TTFont

        def make_face(postscript, subfamily, weight):
            builder = FontBuilder(1000, isTTF=True)
            builder.setupGlyphOrder([".notdef"])
            builder.setupCharacterMap({})
            builder.setupGlyf({".notdef": TTGlyphPen(None).glyph()})
            builder.setupHorizontalMetrics({".notdef": (500, 0)})
            builder.setupHorizontalHeader()
            builder.setupNameTable({"familyName": "System Font",
                                    "styleName": subfamily,
                                    "uniqueFontIdentifier": postscript,
                                    "fullName": f"System Font {subfamily}",
                                    "psName": postscript})
            builder.setupOS2(usWeightClass=weight)
            builder.setupPost()
            return builder.font

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            collection = TTCollection()
            collection.fonts = [make_face(".LucidaGrandeUI", "Regular", 500),
                                make_face(".LucidaGrandeUI-Bold", "Bold", 600)]
            collection.save(str(root / "LucidaGrande.ttc"))

            make_theme.extract_ui_typeface(root / "LucidaGrande.ttc", root)

            regular = TTFont(str(root / "LucidaGrandeUI.ttf"))
            bold = TTFont(str(root / "LucidaGrandeUI-Bold.ttf"))
            self.assertEqual(regular["name"].getDebugName(1), ".Lucida Grande UI")
            self.assertEqual(regular["name"].getDebugName(2), "Regular")
            self.assertEqual(regular["OS/2"].usWeightClass, 400)
            self.assertEqual(bold["name"].getDebugName(1), ".Lucida Grande UI")
            self.assertEqual(bold["name"].getDebugName(2), "Bold")
            self.assertEqual(bold["name"].getDebugName(6), ".LucidaGrandeUI-Bold")
            self.assertEqual(bold["OS/2"].usWeightClass, 700)

    def test_updates_rev24_brings_the_ui_faces_and_title_emboss(self):
        """Revision 24: the standalone .Lucida Grande UI font files (a new
        import, they are binary) and the panel title's emboss colour (a new
        key, added where the theme lacks it)."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev24 = {update["revision"]: update for update in updates}[24]
        self.assertEqual(rev24["themes"], ["sea-lion"])
        self.assertTrue(any("Lucida Grande UI" in sentence
                            for sentence in rev24["import_brings"]))
        self.assertEqual(rev24["settings"]["panel"]["title_emboss_color"], "#ffffff66")
        rev61 = {update["revision"]: update for update in updates}[61]
        self.assertIn({"table": "panel", "key": "title_emboss_color",
                       "was": "#ffffff66", "now": "#ffffff40"}, rev61["corrections"])
        source = (BACKEND / "make_theme.py").read_text()
        # A fresh import includes the later revision 61 correction.
        self.assertIn('title_emboss_color = "#ffffff40"', source)

    def test_panel_title_offset_is_half_a_point(self):
        """The panel title sits 0.5pt below the bar's centre. A 2x capture
        with the real Lucida Grande UI installed measures the bold app-name
        title's ink pixel-identical to the 10.9.5 reference this way (cols
        110..198, rows 10..31 device px; docs/re/RE_SPEC_Dock_MenuBar.md,
        "Menu position and title metrics"). An earlier reading of one device
        row too low came from a capture whose sandbox lacked the theme fonts,
        so Qt fell back to another face with different vertical metrics."""
        source = (BACKEND / "make_theme.py").read_text()
        self.assertIn("title_offset = 0.5\n", source)

    def test_submenu_arrow_shape_matches_10_9_5_geometry(self):
        """The submenu arrow is an 8x10 pt image ending 13 pt before the
        menu's edge, its top 4 pt below the row top in a 19 pt row. A 2x
        capture measures the reference's arrow ink at rows 236..255 device
        px (row top 228) and 41 px left of the menu's interior right edge,
        and the port now matches both (docs/re/RE_SPEC_Dock_MenuBar.md,
        "The submenu arrow is a CoreUI image"). Revision 63 carries the
        geometry to themes imported while it was 7x9."""
        source = (BACKEND / "make_theme.py").read_text()
        self.assertIn('submenu_arrow_shape = {{ width = 8, height = 10, '
                      'color = "#404040", end_inset = 13 }}', source)
        self.assertIn('submenu_arrow_shape = {{ width = 8, height = 10, '
                      'color = "#b2b2b2", end_inset = 13 }}', source)
        self.assertNotIn("middle_above_baseline = 5 }}", source)

        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev63 = {update["revision"]: update for update in updates}[63]
        corrections = rev63["corrections"]
        self.assertIn({"table": "menu", "key": "submenu_arrow_shape",
                       "was": {"width": 7, "height": 9, "color": "#404040",
                               "end_inset": 13, "middle_above_baseline": 5},
                       "now": {"width": 8, "height": 10, "color": "#404040",
                               "end_inset": 13}}, corrections)
        self.assertIn({"table": "dock.menu", "key": "submenu_arrow_shape",
                       "was": {"width": 7, "height": 9, "color": "#ffffff",
                               "end_inset": 13, "middle_above_baseline": 5},
                       "now": {"width": 8, "height": 10, "color": "#ffffff",
                               "end_inset": 13}}, corrections)

        # A theme still holding the old value is corrected at refresh, in
        # both colourings; one already at the new value is left alone.
        import updates as look_updates
        known = look_updates.read_updates(BACKEND / "looks" / "sea-lion")
        old = ('submenu_arrow_shape = { width = 7, height = 9, color = "#404040",'
               ' end_inset = 13, middle_above_baseline = 5 }\n')
        new = ('submenu_arrow_shape = { width = 8, height = 10, color = "#404040",'
               ' end_inset = 13 }\n')
        with tempfile.TemporaryDirectory() as temporary:
            for name, line, expected in (("sea-lion", old, new), ("sea-lion", new, new)):
                theme_file = Path(temporary) / name / "theme.toml"
                theme_file.parent.mkdir(exist_ok=True)
                theme_file.write_text(f"[theme]\nrevision = 62\n[menu]\n{line}")
                look_updates.refresh_theme(theme_file, known)
                theme = tomllib.loads(theme_file.read_text())
                self.assertEqual(theme["menu"]["submenu_arrow_shape"],
                                 tomllib.loads(expected)["submenu_arrow_shape"])

    def test_updates_rev25_brings_classic_panel_fixes(self):
        """Revision 25: the classic About panel's utility button artwork
        (key-window coloured variants, a new import) and its layout metrics
        measured off the 10.9.5 reference screenshot (settings only)."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev25 = {update["revision"]: update for update in updates}[25]
        self.assertEqual(rev25["themes"], ["sea-lion"])
        self.assertTrue(any("utility" in sentence.lower() or "About This Mac" in sentence
                            for sentence in rev25["import_brings"]))
        settings = rev25["settings"]["about_classic"]
        self.assertEqual(settings["button_height"], 22)
        self.assertEqual(settings["button_width"], 122)
        self.assertEqual(settings["button_padding"], 13)
        self.assertEqual(settings["button_text_baseline_row"], 14)
        self.assertEqual(settings["version_top"], 151)
        self.assertEqual(settings["update_button_top"], 172)
        self.assertEqual(settings["rows_top"], 211)
        self.assertEqual(settings["row_pitch"], 28)
        corrections = rev25["corrections"]
        self.assertIn({"table": "about_classic", "key": "button_height",
                       "was": 27, "now": 22}, corrections)
        self.assertIn({"table": "about_classic", "key": "button_width",
                       "was": 133, "now": 122}, corrections)
        self.assertIn({"table": "about_classic", "key": "row_pitch",
                       "was": 29, "now": 28}, corrections)

    def test_updates_rev26_restores_the_nib_frame_buttons(self):
        """Revision 26: revision 25 shrank the classic panel's buttons to the
        reference's visible bevel (122x22), which squeezed the 44x27 ArtFile
        artwork and faded its borders; the nib's 133x28 frames drawn 1:1 show
        exactly that bevel, so the corrections put the frame size back."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev26 = {update["revision"]: update for update in updates}[26]
        self.assertEqual(rev26["themes"], ["sea-lion"])
        # No new artwork: nothing here needs a new import.
        self.assertNotIn("import_brings", rev26)
        corrections = rev26["corrections"]
        for key, was_values, now in (
            ("button_height", (22,), 27),
            ("button_width", (122,), 133),
            ("update_button_top", (172,), 169),
            ("more_button_gap", (9, 7), 6),
            ("footer_gap", (14, 10), 12),
            ("button_text_baseline_row", (14, 16), 15.5),
        ):
            for was in was_values:
                self.assertIn({"table": "about_classic", "key": key,
                               "was": was, "now": now}, corrections)
        # The corrected values are what a fresh import writes.
        classic = tomllib.loads(make_theme.about_classic_table())["about_classic"]
        self.assertEqual(classic["button_height"], 27)
        self.assertEqual(classic["button_width"], 133)
        self.assertEqual(classic["update_button_top"], 169)
        self.assertEqual(classic["more_button_gap"], 6)
        self.assertEqual(classic["footer_gap"], 12)
        self.assertEqual(classic["button_text_baseline_row"], 15.5)

    def test_updates_rev27_brings_variant2_utility_buttons_and_square_corners(self):
        """Revision 27: the utility traffic lights switch from ArtFile
        variant1 (14x14, 8pt solid circle — too small) to variant2 (17x17,
        11pt solid circle at offset 3,3), matching the reference PNG's
        measured 11pt circles at x=6/24/42, pitch 18. Utility panels also
        get nearly square top corners (corner_radius_utility = 1, corrected
        to 0 by revision 28 after raw-pixel measurement showed all four
        corners perfectly square).
        See docs/re/RE_SPEC_Mavericks_Chrome.md §6."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev27 = {update["revision"]: update for update in updates}[27]
        self.assertEqual(rev27["themes"], ["sea-lion"])
        # The variant2 artwork needs a new import.
        self.assertIn("import_brings", rev27)
        # Nearly square utility top corners: a setting, no import needed.
        self.assertEqual(rev27["settings"]["window.frame"]["corner_radius_utility"], 1)
        corrections = rev27["corrections"]
        self.assertIn({"table": "window.buttons", "key": "size_utility",
                       "was": [14, 14], "now": [17, 17]}, corrections)
        self.assertIn({"table": "window.buttons", "key": "spacing_utility",
                       "was": 4, "now": 1}, corrections)
        self.assertIn({"table": "window.buttons", "key": "edge_inset_utility",
                       "was": 5, "now": 3}, corrections)

    def test_updates_rev28_makes_utility_corners_fully_square(self):
        """Revision 28: raw-pixel measurement of the reference screenshot
        shows the utility panel is a perfect rectangle — all four corners
        0px, bottom included. Corrects revision 27's corner_radius_utility
        1 -> 0 and adds bottom_corner_radius_utility = 0.
        See docs/re/RE_SPEC_Mavericks_Chrome.md §2."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev28 = {update["revision"]: update for update in updates}[28]
        self.assertEqual(rev28["themes"], ["sea-lion"])
        self.assertEqual(rev28["settings"]["window.frame"]["bottom_corner_radius_utility"], 0)
        self.assertIn({"table": "window.frame", "key": "corner_radius_utility",
                       "was": 1, "now": 0}, rev28["corrections"])
        # A fresh import writes both keys as 0 directly.
        self.assertEqual(make_theme.UTILITY_CORNER_RADIUS, 0)
        source = (BACKEND / "make_theme.py").read_text()
        self.assertIn("corner_radius_utility = {UTILITY_CORNER_RADIUS}", source)
        self.assertIn("bottom_corner_radius_utility = {UTILITY_CORNER_RADIUS}", source)

    def test_updates_rev29_brings_the_settings_frame(self):
        """Revision 29: System Preferences' change of page keeps the
        framework's own logarithmic time, and its search the spotlight's
        pictures. See docs/re/RE_SPEC_SystemPreferences.md, 6 and 7.2."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = tomllib.load(file)["update"]
        rev29 = {update["revision"]: update for update in updates}[29]
        self.assertTrue(rev29["import_brings"])
        motion = rev29["settings"]["animation.settings_page"]
        self.assertEqual(motion, {"growth_ms": 80, "growth_per_point": 0.25,
                                  "shortest_ms": 250, "factor": 0.777, "curve": "sine"})
        # A fresh import writes the same, and the pictures' keys.
        source = (BACKEND / "make_theme.py").read_text()
        table = source.split("[animation.settings_page]\n")[1].split("\n[")[0]
        self.assertEqual(tomllib.loads(table), {"kind": "resize", **motion})
        overview = tomllib.loads(source.split("[settings.overview]\n")[1].split("\n[")[0]
                                 .split("\n# The window's toolbar")[0])
        self.assertEqual(overview["spotlight_found"], "images/settings/spotlight-found.png")
        self.assertEqual(overview["spotlight_chosen"], "images/settings/spotlight-chosen.png")
        self.assertEqual(overview["spotlight_middle"], 56)
        self.assertEqual(overview["spotlight_shade"], 0.25)
        # Measured off the 10.9.5 screenshot: these stripes are the original's.
        self.assertEqual((overview["stripe"], overview["stripe_alternate"]), ("#ededed", "#e5e5e5"))
        self.assertEqual(overview["line_colors"], ["#d4d4d4", "#cdcdcd"])
        self.assertEqual(overview["light_line_colors"], ["#efefef", "#f4f4f4"])

    def test_rev29_reaches_a_theme_imported_before_it(self):
        import updates as look_updates

        with tempfile.TemporaryDirectory() as temporary:
            for name in ("sea-lion", "sea-lion-dark"):
                theme_file = Path(temporary) / name / "theme.toml"
                theme_file.parent.mkdir()
                theme_file.write_text('[theme]\nrevision = 28\n[dock]\n\n[animation.settings_page]\n'
                                      'kind = "resize"\nduration_ms = 200\n')
                known = look_updates.read_updates(BACKEND / "looks" / "sea-lion")
                self.assertTrue(look_updates.refresh_theme(theme_file, known))
                theme = tomllib.loads(theme_file.read_text())
                self.assertEqual(theme["animation"]["settings_page"]["growth_ms"], 80)
                self.assertEqual(theme["theme"]["updated_to"], look_updates.newest_revision(known))
                self.assertFalse(look_updates.refresh_theme(theme_file, known))

    def test_later_updates_bring_the_settings_search_results(self):
        """Revisions 30 and 31 write what a fresh import does, the colours
        only to the light theme."""
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = {update["revision"]: update for update in tomllib.load(file)["update"]}
        source = (BACKEND / "make_theme.py").read_text()
        fresh = tomllib.loads(source.split("[settings.search_results]\n")[1].split("\n\n")[0])
        metrics = updates[30]["settings"]["settings.search_results"]
        colours = updates[31]["settings"]["settings.search_results"]
        self.assertEqual({**metrics, **colours}, fresh)
        self.assertEqual(updates[31]["themes"], ["sea-lion"])
        self.assertFalse([key for key, value in metrics.items() if isinstance(value, str)])
        overview = tomllib.loads(source.split("[settings.overview]\n")[1].split("\n\n")[0])
        added = updates[30]["settings"]["settings.overview"]
        self.assertEqual(added, {key: overview[key] for key in added})
        self.assertEqual((added["alphabetical_line_pitch"], added["alphabetical_bottom"]), (80, 40))
        toolbar = tomllib.loads(source.split("[settings.toolbar]\n")[-1].split("\n\n")[0]
                                .replace("{{", "{").replace("}}", "}"))
        tables = {"settings.overview": overview, "settings.toolbar": toolbar}
        # Revision 76 made the bar a row higher, and put the controls one lower.
        later = {(correction["table"], correction["key"]): correction for correction in updates[76]["corrections"]}
        self.assertEqual(later["settings.toolbar", "height"]["now"], toolbar["height"])
        for correction in updates[30]["corrections"] + updates[31]["corrections"]:
            if (again := later.get((correction["table"], correction["key"]))) is not None:
                self.assertEqual(correction["now"], again["was"])
                correction = again
            self.assertEqual(tables[correction["table"]][correction["key"]], correction["now"], correction)
        for key, value in (updates[30]["settings"]["settings.toolbar"]
                           | updates[31]["settings"]["settings.toolbar"]).items():
            self.assertEqual(toolbar[key], value)
        # Measured: 112 points from group to group, controls 2 under the bar's top,
        # which has 33 rows under the title bar's 22.
        self.assertEqual(overview["line_pitch"] + overview["group_bottom"] + overview["group_gap"], 112)
        self.assertEqual((toolbar["height"], toolbar["controls_top"], toolbar["search_field_size"]),
                         (33, 2, [165, 23]))

    def test_settings_arrows_are_engraved(self):
        with tempfile.TemporaryDirectory() as temporary:
            artwork, images = Path(temporary) / "artwork", Path(temporary) / "images"
            (artwork / "sartfile").mkdir(parents=True)
            for entry in make_theme.SETTINGS_ARROW_ENTRIES.values():
                for suffix, side in (("1x", 9), ("2x", 18)):
                    Image.new("RGBA", (side, side), (0, 0, 0, 255)).save(
                        artwork / "sartfile" / f"{entry:03d}-{suffix}.png")
            make_theme.make_settings_arrows(artwork, images)
            for name in ("back", "forward"):
                with Image.open(images / "settings" / f"{name}@2x.png") as usable, \
                        Image.open(images / "settings" / f"{name}-disabled@2x.png") as greyed:
                    self.assertEqual(usable.size, (22, 22))
                    # Darkest under its top edge, light under its bottom one.
                    self.assertLess(usable.getpixel((11, 2))[0], usable.getpixel((11, 12))[0])
                    self.assertEqual(usable.getpixel((11, 21))[:3], (255, 255, 255))
                    self.assertEqual(usable.getpixel((11, 12))[3], 255)
                    self.assertLess(greyed.getpixel((11, 12))[3], 160)

    def test_settings_pictures_are_copied_and_listed(self):
        with tempfile.TemporaryDirectory() as temporary:
            source, images = Path(temporary) / "source", Path(temporary) / "images"
            source.mkdir()
            for stem, kept in (("spotlight", 0), ("spotlightdim", 89)):
                for suffix, side in (("", 110), ("@2x", 220)):
                    Image.new("RGBA", (side, side), (0, 0, 0, kept)).save(source / f"{stem}{suffix}.png")
            make_theme.copy_settings_pictures(source, images)
            for name, kept in (("spotlight-found", 89), ("spotlight-chosen", 0)):
                for suffix, side in (("", 110), ("@2x", 220)):
                    with Image.open(images / "settings" / f"{name}{suffix}.png") as picture:
                        self.assertEqual(picture.size, (side, side))
                        self.assertEqual(picture.getpixel((0, 0))[3], kept)
        listed = (BACKEND / "looks" / "sea-lion" / "needed-files.txt").read_text()
        for stem in make_theme.SETTINGS_PICTURES.values():
            for suffix in ("", "@2x"):
                self.assertIn(f"\t{make_theme.SETTINGS_RESOURCES}/{stem}{suffix}.png\n", listed)

    def test_input_menu_has_the_layouts_pictures(self):
        import keyboard_pictures
        names = sorted(set(keyboard_pictures.LAYOUTS.values()))
        # An .icns as a layout's picture is: 16 pixels of packed colours and a
        # mask, 32 pixels as PNG.
        held = io.BytesIO()
        Image.new("RGBA", (32, 32), "red").save(held, "PNG")
        # Runs of 128 equal bytes, for red, green and blue.
        packed = b"".join(bytes([0xfd, level, 0xfd, level]) for level in (255, 0, 0))
        elements = b"".join(kind + struct.pack(">I", 8 + len(held_by)) + held_by for kind, held_by in (
            (b"icp4", packed), (b"s8mk", b"\xff" * 256), (b"ic11", held.getvalue())))
        picture = b"icns" + struct.pack(">I", 8 + len(elements)) + elements
        # The last layout has no picture.
        names.append("KANA")
        table, rest, rest_at = b"", b"", 36 + 48 * len(names)
        for name in names:
            own = b"" if name == "KANA" else picture
            words = [0] * 12
            words[0], words[9] = rest_at + len(rest), len(own)
            rest += name.encode() + b"\0"
            words[10] = rest_at + len(rest)
            rest += own
            table += struct.pack("<12I", *words)
        data = struct.pack("<9I", 0xabcdef02, len(names), *[0] * 7) + table + rest
        self.assertNotIn("KANA", keyboard_pictures.read_pictures(data))
        with tempfile.TemporaryDirectory() as temporary:
            written = keyboard_pictures.write_pictures(data, Path(temporary))
            self.assertEqual(written["us(dvorak-l)"], "us-dvorak-l.png")
            for suffix, side in (("", 16), ("@2x", 32)):
                with Image.open(Path(temporary) / f"pl{suffix}.png") as flag:
                    self.assertEqual(flag.size, (side, side))
                    self.assertEqual(flag.getpixel((8, 8)), (255, 0, 0, 255))
        self.assertEqual(keyboard_pictures.LAYOUTS["pl"], "Polish Pro")
        listed = (BACKEND / "looks" / "sea-lion" / "needed-files.txt").read_text()
        self.assertIn(f"\t{make_theme.KEYBOARD_LAYOUTS}\n", listed)

    def test_general_pane_pictures_are_made_and_listed(self):
        with tempfile.TemporaryDirectory() as temporary:
            source, images = Path(temporary) / "source", Path(temporary) / "images"
            source.mkdir()
            for file_name in make_theme.GENERAL_PANE_PICTURES.values():
                # As the installer's: the double density first.
                Image.new("RGBA", (48, 24), "red").save(
                    source / file_name, save_all=True, append_images=[Image.new("RGBA", (24, 12), "red")])
            make_theme.make_general_pane_pictures(source, images)
            for name in make_theme.GENERAL_PANE_PICTURES:
                for suffix, size in (("", (24, 12)), ("@2x", (48, 24))):
                    with Image.open(images / "settings" / f"{name}{suffix}.png") as picture:
                        self.assertEqual(picture.size, size)
        listed = (BACKEND / "looks" / "sea-lion" / "needed-files.txt").read_text()
        for file_name in make_theme.GENERAL_PANE_PICTURES.values():
            self.assertIn(f"\t{make_theme.GENERAL_PANE_RESOURCES}/{file_name}\n", listed)

    def test_notifications_pane_pictures_are_made_and_listed(self):
        files = [*make_theme.NOTIFICATIONS_PANE_PICTURES.values(), *make_theme.NOTIFICATIONS_PANE_LOZENGE]
        with tempfile.TemporaryDirectory() as temporary:
            source, images = Path(temporary) / "source", Path(temporary) / "images"
            source.mkdir()
            for file_name in files:
                color = "red" if "left" in file_name else "blue"
                Image.new("RGBA", (20, 40), color).save(
                    source / file_name, save_all=True, append_images=[Image.new("RGBA", (10, 20), color)])
            make_theme.make_notifications_pane_pictures(source, images)
            for name in make_theme.NOTIFICATIONS_PANE_PICTURES:
                self.assertTrue((images / "settings" / f"{name}@2x.png").is_file())
            for suffix, scale in (("", 1), ("@2x", 2)):
                with Image.open(images / "settings" / f"notifications-style-mark{suffix}.png") as whole:
                    self.assertEqual(whole.size, (30 * scale, 20 * scale))
                    self.assertEqual(whole.getpixel((10 * scale - 1, 5)), (255, 0, 0, 255))
                    self.assertEqual(whole.getpixel((10 * scale, 5)), (0, 0, 255, 255))
        listed = (BACKEND / "looks" / "sea-lion" / "needed-files.txt").read_text()
        for file_name in files:
            self.assertIn(f"\t{make_theme.NOTIFICATIONS_PANE_RESOURCES}/{file_name}\n", listed)

    def test_updates_rev64_brings_the_notifications_pane(self):
        source = (BACKEND / "make_theme.py").read_text()
        fresh = tomllib.loads(source.split("[settings.notifications]\n")[-1].split("\n\n")[0]
                              .replace("{{", "{").replace("}}", "}"))
        updates = tomllib.loads((BACKEND / "looks" / "sea-lion" / "updates.toml").read_text())["update"]
        brought = next(update for update in updates if update["revision"] == 64)
        self.assertEqual(brought["settings"]["settings.notifications"],
                         {key: value for key, value in fresh.items() if key.endswith(("_color", "_shadow"))})
        self.assertTrue(brought["import_brings"])

    def test_popup_buttons_get_their_label_end(self):
        """The left end comes from the label end, the rest stays."""
        with tempfile.TemporaryDirectory() as temporary:
            artwork, images = Path(temporary) / "artwork", Path(temporary) / "images"
            (images / "controls").mkdir(parents=True)
            for folder, suffix, density in (("artfile-1x", "", 1), ("artfile-2x", "@2x", 2)):
                (artwork / folder).mkdir(parents=True)
                for rest_name, tags in make_theme.POPUP_LABEL_ENDS.values():
                    rest = Image.new("RGBA", (29 * density, 25 * density))
                    rest.paste("red", (2 * density, 0, 27 * density, 25 * density))
                    rest.save(images / "controls" / f"{rest_name}{suffix}.png")
                    end = Image.new("RGBA", (22 * density, 25 * density))
                    end.paste("blue", (3 * density, 0, 19 * density, 25 * density))
                    end.save(artwork / folder / f"0001-{tags}.png")
            make_theme.join_popup_buttons(artwork, images)
            for name in make_theme.POPUP_LABEL_ENDS:
                with Image.open(images / "controls" / f"{name}@2x.png") as whole:
                    self.assertEqual(whole.size, (58, 50))
                    self.assertEqual(whole.getpixel((3, 20))[3], 0)
                    self.assertEqual(whole.getpixel((4, 20)), (0, 0, 255, 255))
                    self.assertEqual(whole.getpixel((15, 20)), (0, 0, 255, 255))
                    self.assertEqual(whole.getpixel((16, 20)), (255, 0, 0, 255))

    def test_updates_rev33_brings_the_general_pane(self):
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            rev33 = {update["revision"]: update for update in tomllib.load(file)["update"]}[33]
        self.assertTrue(rev33["import_brings"])
        source = (BACKEND / "make_theme.py").read_text()
        fresh = tomllib.loads("[settings.general]\n" + source.split("[settings.general]\n")[1].split("\n# -[NSPref")[0]
                              .replace("{{", "{").replace("}}", "}"))["settings"]["general"]
        self.assertEqual(rev33["settings"]["settings.general.highlight_colors"], fresh["highlight_colors"])
        self.assertEqual(rev33["settings"]["settings.general"], {"swatch_frame": fresh["swatch_frame"]})
        # The dark theme drops the light artwork, and only keys there are.
        for key in make_dark_theme.GENERAL_PANE_LIGHT_CONTROLS:
            self.assertIn(key, fresh)

    def test_dark_theme_changes_only_keys_the_light_theme_has(self):
        """An import stops at a key that is missing, and only a whole import,
        which needs the installer, would show it."""
        source = (BACKEND / "make_theme.py").read_text().replace("{{", "{").replace("}}", "}").replace('"""', "\n")
        light = {}
        for table, lines in make_dark_theme.ThemeText(source).tables:
            light.setdefault(table, set()).update(
                match.group(1) for match in map(make_dark_theme.KEY_LINE.match, lines) if match)
        dark = (BACKEND / "make_dark_theme.py").read_text()
        changed = re.findall(r'theme\.(?:set|substitute)\(\s*"([^"]+)",\s*"([^"]+)"', dark)
        self.assertGreater(len(changed), 50)
        self.assertIn(("controls.selected_item", "fill"), changed)
        for table, key in changed:
            with self.subTest(table=table, key=key):
                self.assertIn(key, light.get(table, ()))

        theme = make_dark_theme.ThemeText("[controls.selected_item]\nfill = 1\n")
        theme.put("controls.selected_item", "top_line", "2", "a key the light theme lacks")
        theme.put("controls.selected_item", "fill", "3", "a key it has")
        self.assertEqual(tomllib.loads(theme.text())["controls"]["selected_item"], {"top_line": 2, "fill": 3})

    def test_graphite_twins_are_found_by_their_tags(self):
        """File names list the tags in alphabetical order, so a twin's order differs."""
        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary)
            for name in ("0007-button-graphite-regular.png", "0008-button-graphite-pressed-regular.png"):
                (folder / name).touch()
            self.assertEqual(make_theme.graphite_picture(folder, "0001-button-blue-regular.png").name,
                             "0007-button-graphite-regular.png")
            self.assertIsNone(make_theme.graphite_picture(folder, "0002-button-clear-regular.png"))
            with self.assertRaises(SystemExit):
                make_theme.graphite_picture(folder, "0003-checkbox-blue-regular.png")

    def test_updates_bring_the_highlight_colours_of_a_fresh_import(self):
        with open(BACKEND / "looks" / "sea-lion" / "updates.toml", "rb") as file:
            updates = {update["revision"]: update for update in tomllib.load(file)["update"]}
        source = (BACKEND / "make_theme.py").read_text()
        choices = tomllib.loads(source.split("[controls.highlight_choices]\n")[1].split("\n\n")[0]
                                .replace("{{", "{").replace("}}", "}"))
        self.assertEqual(updates[33]["settings"]["controls.highlight_choices"], choices)
        self.assertEqual(updates[34]["themes"], ["sea-lion"])
        self.assertEqual(updates[34]["settings"]["controls"]["text_highlight_color"], choices["blue"]["text"])
        tomllib.loads(make_theme.GRAPHITE_THEME_TEXT)

    def test_selected_rows_are_made_flat_in_an_imported_theme(self):
        """Revisions 35 and 36 reach the theme and its Graphite appearance."""
        import updates as look_updates

        known = look_updates.read_updates(BACKEND / "looks" / "sea-lion")
        source = (BACKEND / "make_theme.py").read_text()
        fresh = tomllib.loads(source.split("\n[controls.selected_item]\n")[-1].split("\n\n")[0])
        with tempfile.TemporaryDirectory() as temporary:
            theme_dir = Path(temporary) / "sea-lion"
            graphite_file = theme_dir / "appearances" / "graphite" / "theme.toml"
            graphite_file.parent.mkdir(parents=True)
            (theme_dir / "theme.toml").write_text(
                '[theme]\nrevision = 34\n[dock]\n[controls]\nhighlight_color = "#5199db"\n[controls.selected_item]\n'
                'fill = ["#73b8ea", "#3984d2"]\ntop_line = "#5ea3df"\nbottom_line = "#3577c2"\n')
            graphite_file.write_text('[controls.selected_item]\nfill = ["#93a4b5", "#526a83"]\n'
                                     'top_line = "#7b8b9e"\nbottom_line = "#526a83"\n')
            self.assertTrue(look_updates.refresh_theme(theme_dir / "theme.toml", known))
            controls = tomllib.loads((theme_dir / "theme.toml").read_text())["controls"]
            graphite = tomllib.loads(graphite_file.read_text())
            self.assertEqual(controls["selected_item"]["fill"], fresh["fill"])
            self.assertEqual(controls["selected_item"]["fill_inactive"], fresh["fill_inactive"])
            self.assertEqual(controls["highlight_color"], "#3875d7")
            self.assertEqual(graphite["controls"]["selected_item"]["fill"], fresh["fill"])
            self.assertEqual(graphite["controls"]["accent_color"], "#738499")
            self.assertNotIn("theme", graphite)
            # Without the appearance there is nothing to change.
            self.assertFalse(look_updates.refresh_theme(theme_dir / "theme.toml", known))

    def test_colours_read_off_pictures_are_corrected(self):
        """Revisions 37 and 38 end at what a new import writes."""
        import make_theme
        import updates as look_updates

        source = (BACKEND / "make_theme.py").read_text().replace("{{", "{").replace("}}", "}")
        fresh = {37: source, 38: make_theme.GRAPHITE_THEME_TEXT}
        updates = {update["revision"]: update
                   for update in look_updates.read_updates(BACKEND / "looks" / "sea-lion")}
        text = (BACKEND / "looks" / "sea-lion" / "updates.toml").read_text()
        for revision, made in fresh.items():
            written = text.split(f"\nrevision = {revision}\n")[1].split("[[update]]")[0]
            values = re.findall(r"^now = (.*)$", written, re.MULTILINE)
            self.assertEqual(len(values), len(updates[revision]["corrections"]))
            for correction, value in zip(updates[revision]["corrections"], values):
                if (correction["table"], correction["key"]) == ("search", "field"):
                    continue  # a new import writes a picture instead (revision 40)
                if (correction["table"], correction["key"]) == ("lock.field", "fill"):
                    continue  # corrected once more in revisions 80 and 81
                if (correction["table"], correction["key"]) == ("desktop.icons", "name"):
                    continue  # corrected once more in revision 80
                with self.subTest(revision=revision, key=correction["key"]):
                    self.assertIn(f"\n{correction['key']} = {value}\n", made)
        self.assertIn('\nfield = { image = "images/controls/search-field.png", slice = [0, 11, 0, 11] }\n', source)
        self.assertIn("search-field", make_theme.CONTROL_PICTURES)
        self.assertNotIn("field", tomllib.loads(make_theme.GRAPHITE_THEME_TEXT)["search"])
        store = tomllib.loads(make_theme.APP_STORE_TABLE)["app_store"]
        for key, value in updates[39]["settings"]["app_store"].items():
            self.assertEqual(store[key], value)

    def test_system_preferences_has_no_fullscreen_button(self):
        with open(BACKEND / "looks" / "sea-lion" / "sea-lion.toml", "rb") as file:
            window = tomllib.load(file)["window"]
        self.assertIn("darwinism-settings", window["no_fullscreen_button_apps"])

    def test_button_geometry_follows_the_verified_cell_model(self):
        """AppKit 10.9.5 lays the titlebar widgets out in 14x16pt cells at
        x = 7, 27, 47 (regular) and 13x14pt cells at x = 5, 23, 41 (utility);
        the centred 16x16 pictures emit edge_inset 6/spacing 4. Utility
        windows use the variant2 17x17 artwork (11x11 solid circle at offset
        3,3): picture origins x = 3, 21, 39 (pitch 18), so the solid circles
        land at x = 6, 24, 42 — the reference PNG's measured positions.
        Emits size_utility [17, 17], spacing_utility 1, edge_inset_utility 3.
        See docs/re/RE_SPEC_Mavericks_Chrome.md §6."""
        self.assertEqual(make_theme.FIRST_BUTTON_INSET, 7)
        self.assertEqual(make_theme.BUTTON_CELL_WIDTH, 14)
        self.assertEqual(make_theme.BUTTON_CELL_GAP, 6)
        source = (BACKEND / "make_theme.py").read_text()
        self.assertIn("size_utility = [17, 17]", source)
        self.assertIn("spacing_utility = 1", source)
        self.assertIn("edge_inset_utility = 3", source)

    def test_full_screen_button_is_engraved(self):
        """CoreUI's "Fullscreen Control Effects": a plain shape lets three
        quarters of the bar through, and is darker under its upper edge."""
        with tempfile.TemporaryDirectory() as folder:
            artwork, images = Path(folder, "artwork"), Path(folder, "images")
            (artwork / "sartfile").mkdir(parents=True)
            images.mkdir()
            for suffix, density in (("1x", 1), ("2x", 2)):
                Image.new("RGBA", (14 * density, 14 * density), (0, 0, 0, 255)).save(
                    artwork / "sartfile" / f"329-{suffix}.png")
            make_theme.write_fullscreen_button_pictures(artwork, images, (16, 16))
            self.assertEqual(len(list(images.iterdir())), 10)
            normal = Image.open(images / "fullscreen-normal.png")
            pressed = Image.open(images / "fullscreen-pressed.png")
            self.assertEqual(Image.open(images / "fullscreen-normal@2x.png").size, (32, 32))
        self.assertEqual(normal.size, (16, 16))
        self.assertEqual(normal.getpixel((8, 8)), (0, 0, 0, 64))
        self.assertEqual(pressed.getpixel((8, 8)), (0, 0, 0, 140))
        self.assertGreater(normal.getpixel((8, 1))[3], normal.getpixel((14, 8))[3])
        self.assertEqual(normal.getpixel((8, 15)), (255, 255, 255, 128))
        self.assertEqual(normal.getpixel((0, 8))[3], 0)

    def test_button_that_leaves_full_screen_is_coloured(self):
        """A shape of CoreUI's SArtFile, in three states at both densities."""
        with tempfile.TemporaryDirectory() as folder:
            artwork, images = Path(folder, "artwork"), Path(folder, "images")
            (artwork / "sartfile").mkdir(parents=True)
            for density in (1, 2):
                shape = Image.new("RGBA", (21 * density, 15 * density), (0, 0, 0, 255))
                shape.save(artwork / "sartfile" / f"330-{density}x.png")
            make_theme.write_leave_full_screen_pictures(artwork, images)
            written = sorted(path.name for path in (images / "panel").iterdir())
            self.assertEqual(written, sorted(
                f"leave-full-screen{state}{density}.png"
                for state in ("", "-hover", "-pressed") for density in ("", "@2x")))
            normal = Image.open(images / "panel/leave-full-screen.png").convert("RGBA")
            red, _, blue, alpha = normal.getpixel((normal.width // 2, normal.height // 2))
        self.assertGreater(alpha, 0)
        self.assertGreater(blue, red)

    def test_window_buttons_are_twenty_apart(self):
        with open(BACKEND / "looks/sea-lion/updates.toml", "rb") as file:
            update = next(one for one in tomllib.load(file)["update"] if one["revision"] == 73)
        self.assertEqual(update["settings"]["window.buttons"], {"fullscreen_edge_inset": 3})
        self.assertIn({"table": "window.buttons", "key": "edge_inset", "was": 7, "now": 6}, update["corrections"])
        self.assertIn({"table": "window.buttons", "key": "spacing", "was": 5, "now": 4}, update["corrections"])

    def test_utility_button_normal_uses_key_window_artwork(self):
        """The utility title-bar buttons' NORMAL state must use ArtFile's
        key-window (coloured) variant2 variants, not the grey main-not-key
        ones. Pixel-verified against the extracted ArtFile artwork: the
        'active-...-utilwin' entries are grey; the '...-key-utilwin'
        variant2 entries (2500/2580/2582) are red/yellow/green with 11x11
        solid circles matching the reference screenshot.
        See docs/re/RE_SPEC_Mavericks_Chrome.md §6."""
        pics = make_theme.UTILITY_BUTTON_PICTURES
        # The key-window coloured variant2 variants (verified by pixel
        # inspection: 17x17 artwork, 11x11 solid circle at offset 3,3).
        self.assertEqual(pics["close"]["normal"], 2500)     # red
        self.assertEqual(pics["minimize"]["normal"], 2580)   # yellow
        self.assertEqual(pics["maximize"]["normal"], 2582)   # green
        # The grey main-not-key variants must NOT be used for "normal".
        self.assertNotEqual(pics["close"]["normal"], 2455)
        self.assertNotEqual(pics["minimize"]["normal"], 2468)
        self.assertNotEqual(pics["maximize"]["normal"], 2471)
        # Hover/pressed stay coloured; inactive/disabled stay grey.
        for button in ("close", "minimize", "maximize"):
            self.assertIn("hover", pics[button])
            self.assertIn("pressed", pics[button])
            self.assertIn("inactive", pics[button])
            self.assertIn("disabled", pics[button])

    def test_dark_theme_drops_the_light_tab_label_keys(self):
        """Sea Lion Dark keeps its own greys: the light theme's tab-label
        keys are removed, so its labels take [about]'s text colour."""
        theme_text = """[dialog]
button = { slice = [12, 20, 8, 20] }
button_pressed = { slice = [12, 20, 8, 20] }
button_default = { slice = [12, 20, 8, 20] }
button_default_pressed = { slice = [12, 20, 8, 20] }
button_default_pulse = { slice = [12, 20, 8, 20] }
button_pulse_ms = 1000
button_height = 32
button_text_baseline_row = 19
[about]
button = { slice = [0, 17, 0, 17] }
button_pressed = { slice = [0, 17, 0, 17] }
button_disabled = { slice = [0, 17, 0, 17] }
large_button = { slice = [12, 20, 8, 20] }
large_button_pressed = { slice = [12, 20, 8, 20] }
large_button_disabled = { slice = [12, 20, 8, 20] }
mini_button = { slice = [5, 20, 5, 20] }
mini_button_pressed = { slice = [5, 20, 5, 20] }
mini_button_disabled = { slice = [5, 20, 5, 20] }
button_height = 28
button_text_baseline_row = 17
large_button_height = 32
large_button_text_baseline_row = 19
mini_button_height = 20
mini_button_text_baseline_row = 14
tab_label_color = "#4d4d4d"
tab_label_emboss_color = "#ffffffcc"
"""
        theme = make_dark_theme.ThemeText(theme_text)
        make_dark_theme.change_dialog_and_about(theme)
        tables = {name: lines for name, lines in theme.tables}
        self.assertNotIn("pulse", "\n".join(tables["dialog"]))
        about = "\n".join(tables["about"])
        self.assertNotIn("tab_label_color", about)
        self.assertNotIn("tab_label_emboss_color", about)
        # A text from before the keys existed still transforms.
        old_theme = make_dark_theme.ThemeText(theme_text.split("tab_label_color", 1)[0])
        make_dark_theme.change_dialog_and_about(old_theme)

    def test_mavericks_sidebar_sources_are_listed(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text().splitlines()
        for name, filename in make_app_assets.MAVERICKS_SIDEBAR_ICNS.items():
            path = f"{make_app_assets.CORETYPES_RESOURCES}/{filename}"
            with self.subTest(name=name, path=path):
                lines = [line for line in needed if line.endswith(path)]
                self.assertEqual(len(lines), 1)
                part, checksum, _ = lines[0].split("\t")
                self.assertEqual(part, "Essentials")
                self.assertEqual(len(checksum), 64)
        sartfile = "System/Library/PrivateFrameworks/CoreUI.framework/Versions/A/Resources/SArtFile.bin"
        lines = [line for line in needed if line.endswith(sartfile)]
        self.assertEqual(len(lines), 1)
        self.assertEqual(lines[0].split("\t")[0], "BaseSystem")
        self.assertEqual(make_app_assets.MAVERICKS_SIDEBAR_ICNS["eject"], "EjectMediaIcon.icns")
        self.assertEqual(make_app_assets.SIDEBAR_ICNS["eject"], "EjectMediaIcon.icns")

    def test_mavericks_sidebar_extracts_native_sizes_and_sbpp(self):
        def chunk(kind, image):
            from io import BytesIO

            encoded = BytesIO()
            image.save(encoded, format="PNG")
            payload = encoded.getvalue()
            return kind + struct.pack(">I", len(payload) + 8) + payload

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            output = Path(temporary) / "app-assets"
            core = root / make_app_assets.CORETYPES_RESOURCES
            core.mkdir(parents=True)
            colours = {16: (10, 20, 30, 255), 18: (40, 50, 60, 255), 32: (70, 80, 90, 255)}
            outer = []
            normal = []
            for size, kind in make_app_assets.SIDEBAR_CHUNK_SIZES:
                outer.append(chunk(kind, Image.new("RGBA", (size * 2, size * 2), (1, 2, 3, 255))))
                normal.append(chunk(kind, Image.new("RGBA", (size * 2, size * 2), colours[size])))
            sbpp = b"".join(normal)
            outer.append(b"sbpp" + struct.pack(">I", len(sbpp) + 8) + sbpp)
            payload = b"".join(outer)
            (core / "SidebarAllMyFiles.icns").write_bytes(b"icns" + struct.pack(">I", len(payload) + 8) + payload)

            written = make_app_assets._extract_mavericks_sidebar_icons(
                root, output, make_app_assets.extract_icns_image
            )
            self.assertEqual(written, 14)  # three normal/template pairs and the legacy pair
            dest = output / "finder" / "sidebar"
            for size, colour in colours.items():
                with self.subTest(size=size):
                    artwork = Image.open(dest / f"allmyfiles-{size}@2x.png").convert("RGBA")
                    template = Image.open(dest / f"allmyfiles-{size}-template@2x.png").convert("RGBA")
                    self.assertEqual(artwork.size, (size * 2, size * 2))
                    self.assertEqual(template.size, (size * 2, size * 2))
                    self.assertEqual(artwork.getpixel((0, 0)), colour)
                    self.assertEqual(template.getpixel((0, 0)), (1, 2, 3, 255))
                    self.assertEqual(Image.open(dest / f"allmyfiles-{size}.png").size, (size, size))
            legacy = Image.open(dest / "allmyfiles@2x.png").convert("RGBA")
            self.assertEqual(legacy.size, (32, 32))
            self.assertEqual(legacy.getpixel((0, 0)), (1, 2, 3, 255))

    def test_mavericks_eject_uses_native_sartfile_artwork(self):
        with tempfile.TemporaryDirectory() as temporary:
            artwork = Path(temporary) / "artwork"
            output = Path(temporary) / "app-assets"
            sources = artwork / "sartfile"
            sources.mkdir(parents=True)
            colours = {257: (1, 2, 3, 166), 258: (255, 255, 255, 204)}
            for entry, colour in colours.items():
                Image.new("RGBA", (18, 18), colour).save(sources / f"{entry:03d}-1x.png")
                Image.new("RGBA", (36, 36), colour).save(sources / f"{entry:03d}-2x.png")

            written = make_app_assets._extract_mavericks_eject(artwork, output)
            self.assertEqual(written, 6)
            dest = output / "finder" / "sidebar"
            for base, entry in (("eject-18", 257), ("eject-18-template", 257),
                                ("eject-18-selected", 258)):
                for suffix, size in (("", 18), ("@2x", 36)):
                    with self.subTest(base=base, suffix=suffix):
                        image = Image.open(dest / f"{base}{suffix}.png").convert("RGBA")
                        self.assertEqual(image.size, (size, size))
                        self.assertEqual(image.getpixel((0, 0)), colours[entry])
            self.assertEqual(make_app_assets._extract_mavericks_eject(Path(temporary) / "missing", output), 0)
            self.assertEqual(make_app_assets._extract_mavericks_eject(None, output), 0)

            images = Path(temporary) / "images"
            images.mkdir()
            theme = Path(temporary) / "theme"
            written = make_app_assets.populate_app_assets(
                Path(temporary) / "empty", images, theme,
                design_prefix="sl", is_dark=False, artwork_dir=artwork,
            )
            self.assertEqual(written, 6)
            self.assertTrue((theme / "app-assets/finder/sidebar/eject-18-selected@2x.png").is_file())
            without_artwork = Path(temporary) / "without-artwork"
            self.assertEqual(make_app_assets.populate_app_assets(
                Path(temporary) / "empty", images, without_artwork,
                design_prefix="sl", is_dark=False,
            ), 0)

    def test_mavericks_eject_legacy_pair_keeps_its_icns(self):
        from io import BytesIO

        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            output = Path(temporary) / "app-assets"
            core = root / make_app_assets.CORETYPES_RESOURCES
            core.mkdir(parents=True)
            encoded = BytesIO()
            Image.new("RGBA", (32, 32), (9, 8, 7, 166)).save(encoded, format="PNG")
            payload = encoded.getvalue()
            chunk = b"ic11" + struct.pack(">I", len(payload) + 8) + payload
            (core / "EjectMediaIcon.icns").write_bytes(b"icns" + struct.pack(">I", len(chunk) + 8) + chunk)

            written = make_app_assets._extract_mavericks_sidebar_icons(
                root, output, make_app_assets.extract_icns_image,
            )
            self.assertEqual(written, 2)
            dest = output / "finder" / "sidebar"
            self.assertEqual(Image.open(dest / "eject.png").size, (16, 16))
            self.assertEqual(Image.open(dest / "eject@2x.png").size, (32, 32))
            self.assertEqual(Image.open(dest / "eject@2x.png").convert("RGBA").getpixel((0, 0)), (9, 8, 7, 166))
            self.assertFalse((dest / "eject-18@2x.png").exists())

    def test_mavericks_sidebar_missing_assets_are_clean(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "empty"
            output = Path(temporary) / "app-assets"
            self.assertEqual(
                make_app_assets._extract_mavericks_sidebar_icons(root, output, make_app_assets.extract_icns_image),
                0,
            )

    def test_sidebar_artwork_update_offers_a_new_import(self):
        updates = tomllib.loads((BACKEND / "looks/sea-lion/updates.toml").read_text())["update"]
        revision = next(update for update in updates if update["revision"] == 41)
        self.assertIn("16/18/32-point artwork", revision["import_brings"][0])
        self.assertIn("NSNavEjectButton", revision["import_brings"][0])

    def test_mavericks_tab_sources_are_listed(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text().splitlines()
        sources = [
            f"{source_stem}{suffix}.png"
            for source_stem in make_app_assets.FINDER_TAB_ARTWORK
            for suffix in ("", "@2x")
        ]
        sources.append(make_app_assets.FINDER_TAB_ADD_PDF)
        self.assertEqual(len(sources), 25)
        for filename in sources:
            path = f"{make_app_assets.FINDER_RESOURCES}/{filename}"
            with self.subTest(path=path):
                lines = [line for line in needed if line.endswith(path)]
                self.assertEqual(len(lines), 1)
                part, checksum, _ = lines[0].split("\t")
                self.assertEqual(part, "Essentials")
                self.assertEqual(len(checksum), 64)

    def test_mavericks_tabs_extract_pairs_and_rasterize_add_mask(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            output = Path(temporary) / "app-assets"
            sources = root / make_app_assets.FINDER_RESOURCES
            sources.mkdir(parents=True)
            for index, source_stem in enumerate(make_app_assets.FINDER_TAB_ARTWORK):
                size = (64, 24) if source_stem.endswith("Fill") else (11, 24)
                for density, suffix in ((1, ""), (2, "@2x")):
                    colour = (index, density * 20, 30, 255)
                    Image.new("RGBA", (size[0] * density, size[1] * density), colour).save(
                        sources / f"{source_stem}{suffix}.png"
                    )
            pdf = sources / make_app_assets.FINDER_TAB_ADD_PDF
            pdf.write_bytes(b"synthetic PDF; conversion is mocked")
            conversions = []

            def convert(source, target, density):
                conversions.append((source, target, density))
                Image.new("RGBA", (8 * density, 8 * density), (40, 50, 60, 255)).save(target)

            written = make_app_assets._extract_finder_tabs(root, output, convert)
            self.assertEqual(written, 2 * len(make_app_assets.FINDER_TAB_ARTWORK) + 2)
            dest = output / "finder" / "tabs"
            for index, output_stem in enumerate(make_app_assets.FINDER_TAB_ARTWORK.values()):
                size = (64, 24) if output_stem.endswith("fill") else (11, 24)
                for density, suffix in ((1, ""), (2, "@2x")):
                    with self.subTest(output_stem=output_stem, density=density):
                        with Image.open(dest / f"{output_stem}{suffix}.png") as picture:
                            self.assertEqual(picture.size, (size[0] * density, size[1] * density))
                            self.assertEqual(picture.getpixel((0, 0)), (index, density * 20, 30, 255))
            self.assertEqual([density for _, _, density in conversions], [1, 2])
            self.assertTrue(all(source == pdf for source, _, _ in conversions))
            self.assertEqual(Image.open(dest / "add-tab.png").size, (8, 8))
            self.assertEqual(Image.open(dest / "add-tab@2x.png").size, (16, 16))

    def test_mavericks_tabs_missing_sources_are_clean(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            output = Path(temporary) / "app-assets"
            sources = root / make_app_assets.FINDER_RESOURCES
            sources.mkdir(parents=True)
            stems = list(make_app_assets.FINDER_TAB_ARTWORK.items())
            complete_source, complete_output = stems[0]
            partial_source, partial_output = stems[1]
            Image.new("RGBA", (64, 24), (1, 2, 3, 255)).save(sources / f"{complete_source}.png")
            Image.new("RGBA", (128, 48), (1, 2, 3, 255)).save(sources / f"{complete_source}@2x.png")
            Image.new("RGBA", (11, 24), (4, 5, 6, 255)).save(sources / f"{partial_source}.png")

            self.assertEqual(make_app_assets._extract_finder_tabs(root, output), 2)
            dest = output / "finder" / "tabs"
            self.assertTrue((dest / f"{complete_output}.png").is_file())
            self.assertTrue((dest / f"{complete_output}@2x.png").is_file())
            self.assertFalse((dest / f"{partial_output}.png").exists())
            self.assertFalse((dest / f"{partial_output}@2x.png").exists())
            self.assertFalse((dest / "add-tab.png").exists())
            self.assertEqual(make_app_assets._extract_finder_tabs(Path(temporary) / "missing", output), 0)

    def test_tab_artwork_update_offers_a_new_import(self):
        updates = tomllib.loads((BACKEND / "looks/sea-lion/updates.toml").read_text())["update"]
        revision = next(update for update in updates if update["revision"] == 42)
        self.assertIn("active/inactive cap and fill artwork", revision["import_brings"][0])
        self.assertIn("add-tab mask", revision["import_brings"][0])

    def test_mavericks_toolbar_extracts_synthetic_pairs_and_tags(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            artwork = Path(temporary) / "artwork"
            output = Path(temporary) / "app-assets"
            sources = root / make_app_assets.FINDER_RESOURCES
            decoded = artwork / "sartfile"
            sources.mkdir(parents=True)
            decoded.mkdir(parents=True)
            for index, entry in enumerate(make_app_assets.FINDER_TOOLBAR_SARTFILE_ARTWORK.values()):
                colour = (index, 20, 40, 255)
                Image.new("RGBA", (8, 6), colour).save(decoded / f"{entry:03d}-1x.png")
                Image.new("RGBA", (16, 12), colour).save(decoded / f"{entry:03d}-2x.png")
            pdfs = [sources / name for name in make_app_assets.FINDER_TOOLBAR_PDFS.values()]
            for pdf in pdfs:
                pdf.write_bytes(b"synthetic PDF; conversion is mocked")
            conversions = []

            def convert(source, target, density):
                conversions.append((source, target, density))
                Image.new("RGBA", (22 * density, 16 * density), (50, 60, 70, 255)).save(target)

            written = make_app_assets._extract_finder_toolbar(root, artwork, output, convert)
            self.assertEqual(written, 2 * (len(make_app_assets.FINDER_TOOLBAR_SARTFILE_ARTWORK) + len(pdfs)))
            dest = output / "finder/toolbar"
            for index, name in enumerate(make_app_assets.FINDER_TOOLBAR_SARTFILE_ARTWORK):
                for suffix, size in (("", (8, 6)), ("@2x", (16, 12))):
                    with self.subTest(name=name, suffix=suffix):
                        with Image.open(dest / f"{name}{suffix}.png") as picture:
                            self.assertEqual(picture.size, size)
                            self.assertEqual(picture.getpixel((0, 0)), (index, 20, 40, 255))
            self.assertEqual([(source, density) for source, _, density in conversions], [(pdf, d) for pdf in pdfs for d in (1, 2)])
            for name in make_app_assets.FINDER_TOOLBAR_PDFS:
                self.assertEqual(Image.open(dest / f"{name}.png").size, (22, 16))
                self.assertEqual(Image.open(dest / f"{name}@2x.png").size, (44, 32))

    def test_customize_toolbar_and_burning_pictures_are_taken(self):
        needed = [line.split("\t") for line in (BACKEND / "looks/sea-lion/needed-files.txt").read_text().splitlines()]
        paths = {line[2]: line[1] for line in needed if len(line) == 3}
        wanted = [f"{make_app_assets.FINDER_RESOURCES}/{name}" for name in make_app_assets.FINDER_TOOLBAR_PDFS.values()]
        wanted += [f"{make_app_assets.CORETYPES_RESOURCES}/{name}" for name in ("BurnableFolderIcon.icns", "BurningIcon.icns")]
        for path in wanted:
            self.assertRegex(paths.get(path, ""), "^[0-9a-f]{64}$")
            self.assertNotEqual(paths[path], "0" * 64)
        updates = tomllib.loads((BACKEND / "looks/sea-lion/updates.toml").read_text())["update"]
        self.assertIn("burn folders", next(update for update in updates if update["revision"] == 57)["import_brings"][0])

    def test_mavericks_toolbar_missing_sources_are_clean(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            artwork = Path(temporary) / "artwork"
            output = Path(temporary) / "app-assets"
            decoded = artwork / "sartfile"
            decoded.mkdir(parents=True)
            entries = list(make_app_assets.FINDER_TOOLBAR_SARTFILE_ARTWORK.items())
            partial_name, partial_entry = entries[0]
            complete_name, complete_entry = entries[1]
            Image.new("RGBA", (8, 6), (1, 2, 3, 255)).save(decoded / f"{partial_entry:03d}-1x.png")
            for density, size in (("1x", (8, 6)), ("2x", (16, 12))):
                Image.new("RGBA", size, (4, 5, 6, 255)).save(decoded / f"{complete_entry:03d}-{density}.png")

            self.assertEqual(make_app_assets._extract_finder_toolbar(root, artwork, output), 2)
            dest = output / "finder/toolbar"
            self.assertFalse((dest / f"{partial_name}.png").exists())
            self.assertFalse((dest / f"{partial_name}@2x.png").exists())
            self.assertTrue((dest / f"{complete_name}.png").is_file())
            self.assertTrue((dest / f"{complete_name}@2x.png").is_file())
            self.assertFalse((dest / "tags.png").exists())
            self.assertEqual(make_app_assets._extract_finder_toolbar(root, None, output), 0)
            self.assertEqual(make_app_assets._extract_finder_toolbar(Path(temporary) / "missing", None, output), 0)

    def test_toolbar_artwork_update_offers_a_new_import(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text().splitlines()
        path = f"{make_app_assets.FINDER_RESOURCES}/{make_app_assets.FINDER_TOOLBAR_TAGS_PDF}"
        lines = [line for line in needed if line.endswith(path)]
        self.assertEqual(len(lines), 1)
        part, checksum, _ = lines[0].split("\t")
        self.assertEqual(part, "Essentials")
        self.assertEqual(checksum, "a493852c40671829a90634933f6ab40c0f6ca1c1ace39f31e5296cbe6d4d40e6")
        updates = tomllib.loads((BACKEND / "looks/sea-lion/updates.toml").read_text())["update"]
        revision = next(update for update in updates if update["revision"] == 43)
        self.assertIn("dropdown masks", revision["import_brings"][0])
        self.assertIn("Tags toggle mask", revision["import_brings"][0])
        self.assertIn("procedural fallbacks", revision["import_brings"][0])

    def test_finder_preferences_artwork(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            artwork = Path(temporary) / "artwork"
            output = Path(temporary) / "app-assets"
            finder = root / make_app_assets.FINDER_RESOURCES
            core = root / make_app_assets.CORETYPES_RESOURCES
            finder.mkdir(parents=True)
            core.mkdir(parents=True)
            for suffix, size in (("", 32), ("@2x", 64)):
                Image.new("RGBA", (size, size), (1, 2, 3, 255)).save(
                    finder / f"{make_app_assets.FINDER_PREFERENCES_TAGS}{suffix}.png")
            for icns_name in make_app_assets.FINDER_PREFERENCES_ICNS.values():
                (core / icns_name).write_bytes(b"synthetic; the reader is mocked")
            for folder, size in (("artfile-1x", 7), ("artfile-2x", 14)):
                (artwork / folder).mkdir(parents=True)
                for index, tags in enumerate(make_app_assets.FINDER_PREFERENCES_ARTFILE_ARTWORK.values()):
                    Image.new("RGBA", (size, size), (index, 0, 0, 255)).save(
                        artwork / folder / f"{index:04d}-{tags}.png")
                # A longer name that ends the same way must not be taken.
                Image.new("RGBA", (size, size), (99, 0, 0, 255)).save(
                    artwork / folder / "0900-ghost-sliders-horizontal-regular-ticks.png")

            def read_icns(_path, size):
                return Image.new("RGBA", (size, size), (9, 8, 7, 255))

            written = make_app_assets._extract_finder_preferences(root, artwork, output, read_icns)
            names = ["tags", *make_app_assets.FINDER_PREFERENCES_ICNS,
                     *make_app_assets.FINDER_PREFERENCES_ARTFILE_ARTWORK]
            self.assertEqual(written, 2 * len(names))
            dest = output / "finder/preferences"
            for name in names:
                with self.subTest(name=name):
                    single = Image.open(dest / f"{name}.png")
                    double = Image.open(dest / f"{name}@2x.png")
                    self.assertEqual((single.width * 2, single.height * 2), double.size)
            tick = list(make_app_assets.FINDER_PREFERENCES_ARTFILE_ARTWORK).index("slider-tick")
            self.assertEqual(Image.open(dest / "slider-tick.png").getpixel((0, 0)), (tick, 0, 0, 255))

            missing = Path(temporary) / "missing"
            nothing = Path(temporary) / "nothing"
            self.assertEqual(make_app_assets._extract_finder_preferences(missing, None, nothing, read_icns), 0)
            self.assertFalse((nothing / "finder/preferences").exists())

    def test_finder_small_icons(self):
        icons = {**make_app_assets.FINDER_MENU_ICNS, **make_app_assets.FINDER_INFO_ICNS}
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text()
        with tempfile.TemporaryDirectory() as temporary:
            root, output = Path(temporary) / "root", Path(temporary) / "menu"
            self.assertEqual(make_app_assets._extract_small_icons(root, output, icons), 0)
            self.assertFalse(output.exists())
            for path in icons.values():
                with self.subTest(path=path):
                    self.assertIn(f"\t{path}\n", needed)
                source = root / path
                source.parent.mkdir(parents=True, exist_ok=True)
                Image.new("RGBA", (32, 32), (1, 2, 3, 255)).save(
                    source, "ICNS", append_images=[Image.new("RGBA", (16, 16), (9, 8, 7, 255))])
            # Pillow leaves out the 16 pixel drawing of a synthetic icon, and a
            # picture without both sizes is left to the icon theme.
            written = make_app_assets._extract_small_icons(root, output, icons)
            self.assertIn(written, (0, 2 * len(icons)))

    def test_finder_grid_pictures_are_imported(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text()
        for path in make_app_assets.FINDER_GRID_PICTURES.values():
            self.assertIn(f"\t{path}\n", needed)
        with tempfile.TemporaryDirectory() as temporary:
            self.assertEqual(make_app_assets._extract_finder_grid_pictures(Path(temporary), Path(temporary) / "out"), 0)

    def test_finder_preferences_update_offers_a_new_import(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text().splitlines()
        paths = [f"{make_app_assets.FINDER_RESOURCES}/{make_app_assets.FINDER_PREFERENCES_TAGS}{suffix}.png"
                 for suffix in ("", "@2x")]
        paths += [f"{make_app_assets.CORETYPES_RESOURCES}/{name}"
                  for name in make_app_assets.FINDER_PREFERENCES_ICNS.values()]
        for path in paths:
            with self.subTest(path=path):
                self.assertEqual(sum(line.split("\t")[-1] == path for line in needed), 1)
        updates = tomllib.loads((BACKEND / "looks/sea-lion/updates.toml").read_text())["update"]
        revision = next(update for update in updates if update["revision"] == 44)
        self.assertIn("Finder's Preferences", revision["import_brings"][0])

    def test_calculator_lcd_pictures_are_taken(self):
        needed = (BACKEND / "looks/sea-lion/needed-files.txt").read_text().splitlines()
        expected = {
            "lcd-topleft.tiff": "af500c11c95d7ff1e8524708864f2f8f9a09597fa8e9b905e8c61f158f0974e1",
            "lcd-topmid.tiff": "39f620afb7f42d7cbe035dfa7cf04624197b9302547e6557c898a9ca57503196",
            "lcd-topright.tiff": "f9fa72f9920e9c6ba913d36cbd37ed36f7bf95b55e20583de94620ed15bb1b4d",
            "lcd-leftmid.tiff": "234c6bf7b75b1b42ec6f3b6d2c0c6a7c8ba6488ffded0ef0e8cad023a974c993",
            "lcd-mid.tiff": "b88eec55dc3c057891e6e23fbac2fe771233d65394e2d77644d2f45b8656e975",
            "lcd-rightmid.tiff": "ca8cfedee654b4de21b0c06c884f4454f8e67c5a79e0ab583fa803b97e3ab0c5",
            "lcd-bottomleft.tiff": "77eb29e70ea7a49e239de30ed78a18c9a50c93537e59fbcafbd2d0a96ff1727f",
            "lcd-bottommid.tiff": "a0b441a68f6292323a11543910a6e59321f77abf85cf43077c0347b10f47b024",
            "lcd-bottomright.tiff": "45623139d5c045a03f8bdd6e917b95f4e817ed88ac54a16a2e0942bf72994a3b",
            "Yahoologo.tiff": "4f163430c16ae20ad156401b40ab85aed9e2ffcd49cc5c6a955538b17ca00c85",
        }
        for directory, filename in make_theme.CALCULATOR_LCD_PICTURES.values():
            path = f"{directory}/{filename}"
            with self.subTest(path=path):
                lines = [line for line in needed if line.endswith(path)]
                self.assertEqual(len(lines), 1)
                part, checksum, _ = lines[0].split("\t")
                self.assertEqual(part, "Essentials")
                if filename in expected:
                    self.assertEqual(checksum, expected[filename])
        comma = f"{make_theme.CALCULATOR_KEYS_RESOURCES}/comma.tiff"
        lines = [line for line in needed if line.endswith(comma)]
        self.assertEqual(len(lines), 1)
        self.assertEqual(lines[0].split("\t")[1],
                         "eb701f21a71ef1551015c3b17d666e3f9695d7e5adeef0dc72db3e7a16b69b8b")
        updates = tomllib.loads((BACKEND / "looks/sea-lion/updates.toml").read_text())["update"]
        revision = next(update for update in updates if update["revision"] == 58)
        self.assertIn("LCD", revision["import_brings"][0])
        font = "/".join(make_theme.CALCULATOR_KEY_FONT)
        self.assertEqual(sum(line.split("\t")[-1] == font for line in needed), 1)
        revision = next(update for update in updates if update["revision"] == 62)
        self.assertIn("Calculator", revision["import_brings"][0])

    def test_calculator_lcd_pictures_half_densities(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary) / "root"
            images = Path(temporary) / "images"
            for directory, filename in make_theme.CALCULATOR_LCD_PICTURES.values():
                source = root / directory / filename
                source.parent.mkdir(parents=True, exist_ok=True)
                Image.new("RGBA", (20, 30), (240, 250, 202, 255)).save(source)
            artwork = Path(temporary) / "artwork"
            for folder in ("artfile-1x", "artfile-2x", "sartfile"):
                (artwork / folder).mkdir(parents=True)
            for number, tags in enumerate(make_theme.CALCULATOR_KEY_PICTURES.values()):
                Image.new("RGBA", (28, 23)).save(artwork / "artfile-1x" / f"{number:04d}-{tags}.png")
                Image.new("RGBA", (56, 46)).save(artwork / "artfile-2x" / f"{number:04d}-{tags}.png")
                # A longer name that must not be taken for this one.
                Image.new("RGBA", (1, 1)).save(artwork / "artfile-1x" / f"9{number:03d}-other-{tags}.png")
            Image.new("RGBA", (128, 128)).save(artwork / "sartfile" / "112-1x.png")
            Image.new("RGBA", (256, 256)).save(artwork / "sartfile" / "112-2x.png")
            font = root.joinpath(*make_theme.CALCULATOR_KEY_FONT)
            font.write_bytes(b"font")
            make_theme.make_calculator_pictures(root, artwork, images)
            target = images / "apps" / "calculator"
            for name, size in [(name, 28) for name in make_theme.CALCULATOR_KEY_PICTURES] + [("metal-grain", 128)]:
                with self.subTest(name=name):
                    self.assertEqual(Image.open(target / f"{name}.png").width, size)
                    self.assertEqual(Image.open(target / f"{name}@2x.png").width, 2 * size)
            self.assertEqual((target / "CalculatorKeys.ttf").read_bytes(), b"font")
            for name in make_theme.CALCULATOR_LCD_PICTURES:
                with self.subTest(name=name):
                    self.assertEqual(Image.open(target / f"{name}.png").size, (10, 15))
                    self.assertEqual(Image.open(target / f"{name}@2x.png").size, (20, 30))


if __name__ == "__main__":
    unittest.main()
