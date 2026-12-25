"""The Mavericks About window's artwork, made only from installer files."""

import os
import struct
import sys
import tempfile
import tomllib
import unittest
from pathlib import Path

from PIL import Image

BACKEND = Path(os.environ["ABOUT_THEME_BACKEND_DIR"])
sys.path.insert(0, str(BACKEND))

import make_theme  # noqa: E402
import make_dark_theme  # noqa: E402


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
                (make_theme.ABOUT_DISK_PICTURE, (7, 8, 9, 255)),
            ):
                write_icns(core / name, colour)

            loginwindow = root / make_theme.DIALOG_PICTURES_DIR
            loginwindow.mkdir(parents=True)
            write_tiff(loginwindow / make_theme.ABOUT_OS_PICTURE)

            information = root / make_theme.SYSTEM_INFORMATION_RESOURCES
            information.mkdir(parents=True)
            Image.new("RGBA", (103, 90), (11, 12, 13, 255)).save(information / "MacOSX.png")
            Image.new("RGBA", (128, 128), (14, 15, 16, 255)).save(information / "AppleCareBox.png")

            make_theme.copy_about_pictures(root, output)

            expected = {
                "about.png": (248, 248),
                "about@2x.png": (496, 496),
                "about-display.png": (256, 256),
                "about-display@2x.png": (512, 512),
                "about-disk.png": (80, 80),
                "about-disk@2x.png": (160, 160),
                "about-os.png": (214, 124),
                "about-os@2x.png": (428, 248),
                "about-service.png": (103, 90),
                "about-service@2x.png": (206, 180),
                "about-applecare.png": (128, 128),
                "about-applecare@2x.png": (256, 256),
            }
            for name, size in expected.items():
                with self.subTest(name=name), Image.open(output / name) as picture:
                    self.assertEqual(picture.size, size)
            with Image.open(output / "about.png") as picture:
                self.assertEqual(picture.getpixel((0, 0)), (1, 2, 3, 255))

    def test_reference_overview_uses_the_silver_cinema_display(self):
        self.assertEqual(make_theme.ABOUT_PICTURE, "com.apple.cinema-display.icns")
        self.assertEqual(make_theme.ABOUT_DISPLAY_PICTURE, "com.apple.led-cinema-display-27.icns")
        self.assertEqual(make_theme.ABOUT_FONT_FAMILY, "Lucida Grande")
        source = (BACKEND / "make_theme.py").read_text()
        self.assertIn('window_title = {{ family = "{TITLE_FONT_FAMILY}", size = {TITLE_FONT_SIZE}, bold = true }}', source)

    def test_overview_values_follow_their_own_labels(self):
        qml = (BACKEND.parents[3] / "src/apps/about/qml/Mavericks.qml").read_text()
        overview = qml.split("{ top: 97", 1)[1].split("Shell.PushButton", 1)[0]
        self.assertIn("x: 306", overview)
        self.assertIn("width: 263", overview)
        self.assertIn("spacing: 8", overview)
        self.assertIn("width: implicitWidth", overview)
        self.assertIn("horizontalAlignment: Text.AlignLeft", overview)
        self.assertIn("263 - labelText.implicitWidth - 8", overview)
        self.assertNotIn("Text.AlignRight", overview)

    def test_both_about_windows_have_their_own_settings(self):
        classic = tomllib.loads(make_theme.about_classic_table())["about_classic"]
        self.assertEqual(classic["layout"], "plain")
        self.assertEqual(classic["width"], 307)
        self.assertEqual(classic["picture"], "images/about-os.png")
        self.assertEqual(classic["picture_size"], [214, 124])
        self.assertEqual(classic["footer_color"], "#808080")
        self.assertEqual(make_theme.ABOUT_BACKGROUND, "#f7f7f7")

        config = tomllib.loads((BACKEND / "looks/sea-lion/sea-lion.toml").read_text())
        apple_about = config["panel"]["logo_menu"][0]
        self.assertEqual(apple_about["label"], "About This Mac")
        self.assertEqual(apple_about["command"], ["darwinism-about", "--classic"])
        self.assertEqual(config["about"]["name"], "About This Mac")
        self.assertEqual(config["about_classic"]["name"], "About This Mac")
        self.assertEqual(config["about_classic"]["version_lines"][:2],
                         ["Version {os_version}", "Version {kernel}"])
        self.assertEqual(config["about_classic"]["footer"], [
            "TM and © 1983–{copyright_year} Apple Inc.",
            "All Rights Reserved. License Agreement",
        ])
        self.assertEqual(config["about"]["more_command"], ["darwinism-system-information"])
        self.assertEqual(config["about_classic"]["more_command"], ["darwinism-system-information"])
        self.assertNotIn("darwinism-about-classic", config["window"]["joined_tool_bar_apps"])

    def test_theme_names_cover_windows_without_desktop_entries(self):
        repository = BACKEND.parents[3]
        plain = tomllib.loads((repository / "data/themes/plain/theme.toml").read_text())
        self.assertEqual(plain["apps"]["names"]["darwinism-about"], "About This Computer")
        self.assertEqual(plain["apps"]["names"]["darwinism-about-classic"], "About This Computer")
        for generator in ("make_theme.py", "make_mojave_theme.py"):
            with self.subTest(generator=generator):
                source = (BACKEND / generator).read_text()
                self.assertIn('darwinism-about = "About This Mac"', source)
                self.assertIn('darwinism-about-classic = "About This Mac"', source)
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
            "System Information.app/Contents/Resources/MacOSX.png",
            "System Information.app/Contents/Resources/AppleCareBox.png",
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


if __name__ == "__main__":
    unittest.main()
