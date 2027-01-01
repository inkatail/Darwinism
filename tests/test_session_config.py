"""The session's decisions at login (src/session): for each shipped desktop
config, the compositor's settings and the shell's are written without error and
name the right theme; the desktop that starts when none is named is the right
one; and themes are held to the format and may build on one another.

Run by `meson test`, which says where the sources are (tests/meson.build).
"""

import configparser
import contextlib
import fnmatch
import importlib.machinery
import importlib.util
import io
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import textwrap
import tomllib
import unittest
import unittest.mock
import zipfile
from pathlib import Path

SESSION_SOURCE_DIR = Path(os.environ["SESSION_SOURCE_DIR"])
CONFIG_DIR = Path(os.environ["CONFIG_SOURCE_DIR"])
THEMES_DIR = Path(os.environ["THEMES_SOURCE_DIR"])
THEME_DOCS_DIR = Path(os.environ["THEME_DOCS_DIR"])
LOOKS_DIR = Path(os.environ["LOOKS_SOURCE_DIR"])
SHELL_SOURCE_DIR = Path(os.environ["SHELL_SOURCE_DIR"])

# The desktops whose themes are shipped.
DESKTOPS = ["plain"]


class SessionTestCase(unittest.TestCase):
    """Runs the session's scripts as if the desktop were installed, from the
    sources: a paths module of its own points at the shipped configs and
    themes, and a home of its own keeps the user's files out of it."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        folder = Path(self.folder.name)
        # Run from inside a desktop session, the scripts would ask its compositor about its screens.
        without_compositor = unittest.mock.patch.dict(os.environ)
        without_compositor.start()
        self.addCleanup(without_compositor.stop)
        os.environ.pop("WAYFIRE_SOCKET", None)

        # The installed data folder, made of the sources' configs and themes.
        data = folder / "share" / "darwinism"
        data.mkdir(parents=True)
        (data / "config").symlink_to(CONFIG_DIR)
        (data / "themes").symlink_to(THEMES_DIR)
        (data / "shell").symlink_to(SHELL_SOURCE_DIR)
        subprocess.run([sys.executable, str(SESSION_SOURCE_DIR / "check_theme.py"), "--collect",
                        str(THEME_DOCS_DIR), str(data / "theme-keys.json")], check=True)
        paths = (SESSION_SOURCE_DIR / "paths.py.in").read_text()
        paths = paths.replace("@LIBRARY_DIR@", str(folder / "lib" / "darwinism"))
        paths = paths.replace("@DATA_DIR@", str(data))
        (folder / "paths.py").write_text(paths)

        self.home = folder / "home"
        self.environment = {
            **os.environ,
            "HOME": str(self.home),
            "XDG_CONFIG_HOME": str(self.home / ".config"),
            "XDG_DATA_HOME": str(self.home / ".local" / "share"),
            "PYTHONPATH": str(folder),
        }

    def tearDown(self):
        self.folder.cleanup()

    def run_script(self, script, *arguments, may_fail=False):
        result = subprocess.run([sys.executable, str(SESSION_SOURCE_DIR / script), *map(str, arguments)],
                                env=self.environment, capture_output=True, text=True)
        if may_fail:
            return result
        self.assertEqual(result.returncode, 0, f"{script} failed:\n{result.stderr}")
        return result.stdout

    def user_theme(self, name, text):
        """A theme of the user's own, with theme.toml holding `text`."""
        folder = self.home / ".local" / "share" / "darwinism" / "themes" / name
        folder.mkdir(parents=True)
        (folder / "theme.toml").write_text(text)
        return folder


class TestWrittenSettings(SessionTestCase):
    def test_compositor_settings(self):
        for desktop in DESKTOPS:
            with self.subTest(desktop=desktop):
                written = self.home / f"{desktop}.ini"
                self.run_script("make_wayfire_config.py", CONFIG_DIR / f"{desktop}.toml", written)
                settings = configparser.ConfigParser(interpolation=None, strict=False)
                settings.read(written)
                self.assertIn("themed-decoration", settings["core"]["plugins"].split())
                self.assertEqual(Path(settings["themed-decoration"]["theme"]).name, desktop)

    def test_a_maximized_window_can_be_dragged_off_its_tile(self):
        """Snap-off must stay on even with edge snapping off: with it off,
        dragging a maximized window drops it back into its tile (the window
        snaps back), while 10.9.5 moves a dragged zoomed window freely and
        leaves it where it is dropped (docs/re/RE_SPEC_Mavericks_Chrome.md)."""
        for desktop in DESKTOPS:
            with self.subTest(desktop=desktop):
                written = self.home / f"{desktop}.ini"
                self.run_script("make_wayfire_config.py", CONFIG_DIR / f"{desktop}.toml", written)
                settings = configparser.ConfigParser(interpolation=None, strict=False)
                settings.read(written)
                self.assertEqual(settings["move"]["enable_snap_off"], "true")
                # Edge snapping itself follows the desktop's snap_to_edges.
                config = tomllib.loads((CONFIG_DIR / f"{desktop}.toml").read_text())
                wanted = "true" if config.get("window", {}).get("snap_to_edges", False) else "false"
                self.assertEqual(settings["move"]["enable_snap"], wanted)

    def test_no_fullscreen_button_apps_reach_the_decoration(self):
        text = (CONFIG_DIR / "plain.toml").read_text()
        self.home.mkdir(parents=True, exist_ok=True)
        desktop = self.home / "plain.toml"
        desktop.write_text(text.replace("no_fullscreen_button_apps = []",
                                        'no_fullscreen_button_apps = ["darwinism-about"]'))
        written = self.home / "plain.ini"
        self.run_script("make_wayfire_config.py", desktop, written)
        settings = configparser.ConfigParser(interpolation=None, strict=False)
        settings.read(written)
        self.assertEqual(settings["themed-decoration"]["no_fullscreen_views"],
                         'app_id is "darwinism-about"')
        # The plain desktop lists none, so the matcher stays "none".
        plain = self.home / "plain2.ini"
        self.run_script("make_wayfire_config.py", CONFIG_DIR / "plain.toml", plain)
        settings.read(plain)
        self.assertEqual(settings["themed-decoration"]["no_fullscreen_views"], "none")

    def test_the_themes_full_screen_zoom_reaches_the_plugin(self):
        for name, curve, wanted in (("numbers", "[0.25, 0.1, 0.25, 1.0]", "cubic-bezier 0.25 0.1 0.25 1.0"),
                                    ("named", '"ease-in-out-sine"', "cubic-bezier 0.37 0 0.63 1")):
            with self.subTest(curve=curve):
                self.user_theme(name, (THEMES_DIR / "plain" / "theme.toml").read_text()
                                + f"\n[animation.fullscreen]\nduration_ms = 500\ncurve = {curve}\n")
                desktop = self.home / "zooming.toml"
                desktop.write_text(re.sub(r'(?m)^theme = "plain"', f'theme = "{name}"',
                                          (CONFIG_DIR / "plain.toml").read_text(), count=1))
                written = self.home / "zooming.ini"
                self.run_script("make_wayfire_config.py", desktop, written)
                settings = configparser.ConfigParser(interpolation=None, strict=False)
                settings.read(written)
                self.assertEqual(settings["fullscreen-spaces"]["zoom"], f"500ms {wanted}")
                # The desktops slide like it, with nothing behind, unless the theme says otherwise.
                self.assertEqual(settings["fullscreen-spaces"]["slide"], f"500ms {wanted}")
                self.assertEqual(settings["fullscreen-spaces"]["backdrop"], "")

    def test_the_themes_slide_and_backdrop_reach_the_plugin(self):
        plain = (THEMES_DIR / "plain" / "theme.toml").read_text()
        self.assertIn("\n[desktops]\n", plain)
        glow = '{ gradient = ["#ff0000", "#000000"], radial = { from = [0.5, 0.4], to = [1.2, -0.5] } }'
        self.user_theme("sliding", plain.replace("\n[desktops]\n", f"\n[desktops]\nfull_screen_backdrop = {glow}\n", 1)
                        + "\n[animation.fullscreen]\nduration_ms = 1000\ncurve = [0.25, 0.1, 0.25, 1.0]\n"
                        + 'slide_curve = "ease-in-out-sine"\n')
        desktop = self.home / "sliding.toml"
        desktop.write_text(re.sub(r'(?m)^theme = "plain"', 'theme = "sliding"',
                                  (CONFIG_DIR / "plain.toml").read_text(), count=1))
        written = self.home / "sliding.ini"
        self.run_script("make_wayfire_config.py", desktop, written)
        settings = configparser.ConfigParser(interpolation=None, strict=False)
        settings.read(written)
        spaces = settings["fullscreen-spaces"]
        self.assertEqual(spaces["zoom"], "1000ms cubic-bezier 0.25 0.1 0.25 1.0")
        self.assertEqual(spaces["slide"], "1000ms cubic-bezier 0.37 0 0.63 1")
        # Two colours, the middle and how far it reaches.
        self.assertEqual(spaces["backdrop"].split()[-4:], ["0.5", "0.4", "0.7", "0.9"])

    def test_only_the_dashboard_takes_no_windows(self):
        text = re.sub(r"(?m)^dashboard = .*\n", "", (CONFIG_DIR / "plain.toml").read_text())
        for shown in (True, False):
            with self.subTest(dashboard=shown):
                desktop = self.home / "dashboard.toml"
                desktop.parent.mkdir(parents=True, exist_ok=True)
                desktop.write_text(text.replace("[desktops]\n", f"[desktops]\ndashboard = {str(shown).lower()}\n", 1))
                written = self.home / "dashboard.ini"
                self.run_script("make_wayfire_config.py", desktop, written)
                settings = configparser.ConfigParser(interpolation=None, strict=False)
                settings.read(written)
                self.assertEqual(settings.get("program-rules", "windowless_desktops", fallback="0"),
                                 "1" if shown else "0")

    def test_the_users_own_wayfire_settings_come_last(self):
        own = self.home / ".config" / "darwinism" / "wayfire.ini"
        own.parent.mkdir(parents=True)
        own.write_text("[workarounds]\ndisable_primary_selection = true\n")
        written = self.home / "plain.ini"
        self.run_script("make_wayfire_config.py", CONFIG_DIR / "plain.toml", written)
        text = written.read_text()
        self.assertIn("disable_primary_selection = false", text)
        self.assertTrue(text.rstrip().endswith("disable_primary_selection = true"))

    def test_the_users_own_plugins_are_added_to_the_list(self):
        own = self.home / ".config" / "darwinism" / "wayfire.ini"
        own.parent.mkdir(parents=True)
        own.write_text("[core]\nplugins = oswitch move\n\n[oswitch]\nnext_output_with_win = <shift> <super> KEY_RIGHT\n")
        written = self.home / "plain.ini"
        self.run_script("make_wayfire_config.py", CONFIG_DIR / "plain.toml", written)
        settings = configparser.ConfigParser(interpolation=None, strict=False)
        settings.read(written)
        plugins = settings["core"]["plugins"].split()
        self.assertIn("themed-decoration", plugins)
        self.assertIn("oswitch", plugins)
        self.assertEqual(plugins.count("move"), 1)
        self.assertEqual(written.read_text().count("plugins ="), 1)
        self.assertEqual(settings["oswitch"]["next_output_with_win"], "<shift> <super> KEY_RIGHT")

    def test_closed_programs_are_noted_unless_switched_off(self):
        for note in (True, False):
            with self.subTest(note=note):
                text = (CONFIG_DIR / "plain.toml").read_text()
                self.home.mkdir(parents=True, exist_ok=True)
                desktop = self.home / "plain.toml"
                desktop.write_text(text.replace("note_closed_programs = true",
                                                f"note_closed_programs = {str(note).lower()}"))
                written = self.home / "plain.ini"
                self.run_script("make_wayfire_config.py", desktop, written)
                settings = configparser.ConfigParser(interpolation=None, strict=False)
                settings.read(written)
                self.assertEqual("closed-programs" in settings["core"]["plugins"].split(), note)

    def test_shell_settings(self):
        for desktop in DESKTOPS:
            with self.subTest(desktop=desktop):
                written = self.home / f"{desktop}.json"
                self.run_script("make_shell_config.py", CONFIG_DIR / f"{desktop}.toml", written)
                settings = json.loads(written.read_text())
                self.assertEqual(settings["desktop"], desktop)
                self.assertEqual(Path(settings["theme_directory"]).name, desktop)
                self.assertIn("window", settings["theme"])

    def test_a_half_installed_extension_is_not_taken_for_one(self):
        folder = self.home / ".config" / "darwinism" / "extensions"
        for name in ("echo", ".echo-old"):
            (folder / name).mkdir(parents=True)
            (folder / name / "extension.toml").write_text('title = "Echo"\n')
        written = self.home / "plain.json"
        self.run_script("make_shell_config.py", CONFIG_DIR / "plain.toml", written)
        self.assertEqual(list(json.loads(written.read_text())["extensions"]), ["echo"])


class TestUserFolders(SessionTestCase):
    """The configs say ~/Desktop; the user's folder may be ~/Pulpit."""

    def setUp(self):
        super().setUp()
        config_home = self.home / ".config"
        (config_home / "darwinism").mkdir(parents=True)
        (config_home / "user-dirs.dirs").write_text(textwrap.dedent("""\
            # A comment
            XDG_DESKTOP_DIR="$HOME/Pulpit"
            XDG_DOWNLOAD_DIR="$HOME/Moje \\"Pobrane\\""
            XDG_DOCUMENTS_DIR="/srv/dokumenty"
            XDG_PICTURES_DIR="$HOME/"
            """))

    def shell_settings(self, name="plain"):
        written = self.home / "shell.json"
        self.run_script("make_shell_config.py", CONFIG_DIR / f"{name}.toml", written)
        return json.loads(written.read_text())

    def test_settings_name_the_users_folders(self):
        settings = self.shell_settings()
        for part in ("config", "default_config"):
            config = settings[part]
            self.assertEqual(config["desktop_files"]["folder"], "~/Pulpit")
            text = json.dumps(config, ensure_ascii=False)
            self.assertNotRegex(text, r"(~|\$HOME)/(Desktop|Documents|Downloads)\b")
            self.assertIn('"/srv/dokumenty"', text)
            # Switched off, so there is no other place to name.
            self.assertIn('"~/Pictures"', text)

    def test_screenshots_go_to_the_users_desktop(self):
        written = self.home / "plain.ini"
        self.run_script("make_wayfire_config.py", CONFIG_DIR / "plain.toml", written)
        self.assertNotIn("/Desktop/", written.read_text())
        self.assertIn(f"{self.home}/Pulpit/Screenshot", written.read_text())

    def test_a_folder_the_user_picked_stays(self):
        choices = self.home / ".config" / "darwinism" / "plain.json"
        choices.write_text(json.dumps({"dock": {"groups": [[{"name": "D", "folder": "~/Downloads"}]]}}))
        folder = self.shell_settings()["config"]["dock"]["groups"][0][0]["folder"]
        self.assertEqual(folder, '~/Moje "Pobrane"')
        (self.home / "Downloads").mkdir()
        folder = self.shell_settings()["config"]["dock"]["groups"][0][0]["folder"]
        self.assertEqual(folder, "~/Downloads")

    def test_without_the_file_nothing_changes(self):
        (self.home / ".config" / "user-dirs.dirs").unlink()
        self.assertEqual(self.shell_settings()["config"]["desktop_files"]["folder"], "~/Desktop")


class TestRefreshedExtensions(SessionTestCase):
    """An extension installed while the desktop runs (refresh_extensions.py)."""

    def setUp(self):
        super().setUp()
        self.settings_file = self.home / "state" / "shell.json"
        self.run_script("make_shell_config.py", CONFIG_DIR / "plain.toml", self.settings_file)
        self.settings = json.loads(self.settings_file.read_text())

        # A shell of its own, which notes what it is asked and whether the
        # list was written by then.
        shell_bin = Path(self.folder.name) / "bin"
        shell_bin.mkdir()
        self.asked_shell = Path(self.folder.name) / "asked-shell"
        shell = shell_bin / "qs"
        shell.write_text(f"""#!/bin/sh
listed=no; [ -f {self.settings["extensions_file"]} ] && listed=yes
echo "$* (list written: $listed)" >> {self.asked_shell}
""")
        shell.chmod(0o755)
        self.environment["PATH"] = f"{shell_bin}:{self.environment['PATH']}"

    def add_extension(self, name):
        folder = self.home / ".config" / "darwinism" / "extensions" / name
        folder.mkdir(parents=True)
        (folder / "extension.toml").write_text(f'title = "{name}"\n')

    def found(self):
        return list(json.loads(Path(self.settings["extensions_file"]).read_text())["extensions"])

    def asked(self):
        """What the shell was asked, one line for each time, without the shell's folder."""
        if not self.asked_shell.exists():
            return []
        return [line.split(" ipc ", 1)[1] for line in self.asked_shell.read_text().splitlines()]

    def test_the_list_beside_the_settings_follows_the_folder(self):
        self.assertEqual(Path(self.settings["extensions_file"]), self.settings_file.with_name("extensions.json"))
        self.run_script("refresh_extensions.py", self.settings_file)
        self.assertEqual(self.found(), [])
        self.add_extension("echo")
        self.run_script("refresh_extensions.py", self.settings_file)
        self.assertEqual(self.found(), ["echo"])
        self.assertEqual(self.asked(), [])

    def test_an_update_is_loaded_through_a_new_link(self):
        # The shell keeps code by its path; an update must come by a new one.
        def load_directory():
            self.run_script("refresh_extensions.py", self.settings_file)
            found = json.loads(Path(self.settings["extensions_file"]).read_text())["extensions"]
            return Path(found["echo"]["load_directory"])

        self.add_extension("echo")
        folder = self.home / ".config" / "darwinism" / "extensions" / "echo"
        first = load_directory()
        self.assertEqual(first.resolve(), folder.resolve())
        self.assertEqual(load_directory(), first)

        # As the App Store updates it: a new folder swapped in.
        staged = folder.with_name(".echo-new")
        staged.mkdir()
        (staged / "extension.toml").write_text('title = "echo"\nversion = "2"\n')
        shutil.rmtree(folder)
        staged.rename(folder)
        second = load_directory()
        self.assertNotEqual(second, first)
        self.assertEqual(second.resolve(), folder.resolve())

        # As someone working on it: a file changed in place.
        manifest = folder / "extension.toml"
        manifest.write_text(manifest.read_text() + 'description = "longer"\n')
        os.utime(manifest, ns=(1, manifest.stat().st_mtime_ns + 1))
        self.assertNotIn(load_directory(), (first, second))

    def test_enable_asks_the_shell_once_the_list_is_written(self):
        self.add_extension("echo")
        self.run_script("refresh_extensions.py", self.settings_file, "--enable", "echo")
        self.assertEqual(self.asked(), ["call extensions switchOn echo (list written: yes)"])

    def test_the_users_choices_are_left_to_the_shell(self):
        self.add_extension("echo")
        self.run_script("refresh_extensions.py", self.settings_file, "--enable", "echo")
        self.assertFalse(Path(self.settings["user_choices_file"]).exists())

    def test_a_name_not_found_still_writes_the_list(self):
        self.add_extension("echo")
        result = self.run_script("refresh_extensions.py", self.settings_file, "--enable", "nothing", may_fail=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("no extension called nothing", result.stderr)
        self.assertEqual(self.found(), ["echo"])
        self.assertEqual(self.asked(), [])

    def test_a_shell_that_fails_is_reported(self):
        (Path(self.folder.name) / "bin" / "qs").write_text("#!/bin/sh\necho 'no shell running' >&2\nexit 1\n")
        self.add_extension("echo")
        result = self.run_script("refresh_extensions.py", self.settings_file, "--enable", "echo", may_fail=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("no shell running", result.stderr)
        self.assertEqual(self.found(), ["echo"])


class TestPickedDesktop(SessionTestCase):
    def picked(self):
        return self.run_script("pick_desktop.py").strip()

    def choose(self, name):
        chosen = self.home / ".config" / "darwinism" / "desktop"
        chosen.parent.mkdir(parents=True, exist_ok=True)
        chosen.write_text(name + "\n")

    def import_sea_lion(self):
        """What the Theme Installer leaves: Sea Lion's themes and its desktops.
        Any theme will do as the imported one; the plain theme is at hand."""
        data = self.home / ".local" / "share" / "darwinism"
        for theme in ("sea-lion-dark", "sea-lion"):
            shutil.copytree(THEMES_DIR / "plain", data / "themes" / theme)
        (data / "config").mkdir(parents=True)
        for desktop in ("sea-lion-dark", "sea-lion"):
            shutil.copyfile(LOOKS_DIR / "sea-lion" / f"{desktop}.toml", data / "config" / f"{desktop}.toml")

    def test_plain_before_anything_is_imported(self):
        self.assertEqual(self.picked(), "plain")

    def test_sea_lion_once_its_theme_is_imported(self):
        self.import_sea_lion()
        self.assertEqual(self.picked(), "sea-lion")

    def test_the_users_choice_comes_first(self):
        self.import_sea_lion()
        self.choose("plain")
        self.assertEqual(self.picked(), "plain")

    def test_the_schedule_picks_by_the_time_of_login(self):
        self.import_sea_lion()
        self.choose("sea-lion")
        choices = self.home / ".config" / "darwinism" / "plain.json"
        choices.write_text(json.dumps({"theme_schedule": TestThemeSchedule.SCHEDULE}))

        def at(hour):
            asked = ("import datetime, sys; sys.path.insert(1, sys.argv[1]); import pick_desktop; "
                     "print(pick_desktop.for_time_of_day('sea-lion', datetime.datetime(2026, 11, 7, int(sys.argv[2]))))")
            result = subprocess.run([sys.executable, "-c", asked, str(SESSION_SOURCE_DIR), str(hour)],
                                    env=self.environment, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            return result.stdout.strip()

        self.assertEqual(at(22), "sea-lion-dark")
        self.assertEqual(at(12), "sea-lion")
        # A night desktop that cannot start is passed over.
        shutil.rmtree(self.home / ".local" / "share" / "darwinism" / "themes" / "sea-lion-dark")
        self.assertEqual(at(22), "sea-lion")

    def test_a_choice_whose_theme_is_missing_is_passed_over(self):
        self.choose("sea-lion")
        self.assertEqual(self.picked(), "plain")
        self.choose("no-such-desktop")
        self.assertEqual(self.picked(), "plain")


class TestFeatures(SessionTestCase):
    """features.py: what a feature.toml may say, and which variant holds."""

    def add_feature(self, name, text, **files):
        folder = self.home / ".config" / "darwinism" / "features" / name
        folder.mkdir(parents=True)
        (folder / "feature.toml").write_text(text)
        for file in files.values():
            (folder / file).write_text("import QtQuick\nItem {}\n")

    def write_choices(self, setup, choices):
        path = self.home / ".config" / "darwinism" / f"{setup}.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(choices))

    def features(self):
        written = self.home / "plain.json"
        self.run_script("make_shell_config.py", CONFIG_DIR / "plain.toml", written)
        return json.loads(written.read_text())["features"]

    def compositor(self):
        written = self.home / "plain.ini"
        self.run_script("make_wayfire_config.py", CONFIG_DIR / "plain.toml", written)
        settings = configparser.ConfigParser(interpolation=None, strict=False)
        settings.read(written)
        return settings

    def test_every_shipped_feature_is_whole(self):
        shipped = {folder.name for folder in (SHELL_SOURCE_DIR / "features").iterdir()}
        self.assertEqual(set(self.features()), shipped)

    def test_a_variant_can_be_added_to_a_feature(self):
        self.add_feature("mine", 'api = 1\nvariant_of = "notification_center"\n'
                                 '[variants.mine]\ntitle = "Mine"\nfile = "Mine.qml"\n', a="Mine.qml")
        variants = self.features()["notification_center"]["variants"]
        self.assertEqual(list(variants), ["off", "list", "launcher", "today", "mine"])
        self.assertTrue(Path(variants["mine"]["file"]).is_file())

    def test_broken_features_are_left_out(self):
        self.add_feature("no_file", 'api = 1\ntitle = "A"\ndefault = "a"\n[variants.a]\ntitle = "A"\nfile = "Gone.qml"\n')
        self.add_feature("newer", 'api = 2\ntitle = "B"\ndefault = "b"\n[variants.b]\ntitle = "B"\noff = true\n')
        self.add_feature("no_toml", "= broken")
        self.add_feature("orphan", 'api = 1\nvariant_of = "nothing"\n[variants.a]\ntitle = "A"\noff = true\n')
        found = self.features()
        self.assertIn("notification_center", found)
        self.assertFalse({"no_file", "newer", "no_toml", "orphan"} & set(found))

    def test_values_of_the_wrong_kind_leave_a_feature_out(self):
        # At login the desktop does not start if this ends in an exception.
        wrong = ("5", "true", '["list"]', "{ a = 1 }")
        own = 'api = 1\ntitle = "A"\n{key} = {value}\n{default}[variants.a]\ntitle = "A"\nset = {{ dock = {{ autohide = true }} }}\n'
        for key in ("default", "summary", "area", "since"):
            for number, value in enumerate(wrong):
                self.add_feature(f"{key}_{number}", own.format(key=key, value=value, default=""))
        added = 'api = 1\nvariant_of = {name}\n[variants.{variant}]\ntitle = "A"\noff = true\n{more}'
        for number, value in enumerate(wrong):
            self.add_feature(f"of_{number}", added.format(name=value, variant="x", more=""))
            for key in ("requires_theme", "since", "needs"):
                self.add_feature(f"with_{key}_{number}", added.format(
                    name='"notification_center"', variant=f"x_{key}_{number}",
                    more=f"{key} = {value}\n" if key != "needs" else f"needs = {{ features = {{ dock = [{value}] }} }}\n"))
        found = self.features()
        self.assertEqual(set(found), {folder.name for folder in (SHELL_SOURCE_DIR / "features").iterdir()})
        self.assertEqual(list(found["notification_center"]["variants"]), ["off", "list", "launcher", "today"])
        self.compositor()

    def test_every_feature_with_files_has_a_place_in_the_shell(self):
        places = set()
        for path in SHELL_SOURCE_DIR.rglob("*.qml"):
            places.update(re.findall(r'FeatureSlot \{[^{}]*?\bfeature: "(\w+)"', path.read_text()))
        with_files = {name for name, feature in self.features().items()
                      if any("file" in variant for variant in feature["variants"].values())}
        self.assertEqual(with_files, places)

    def test_a_new_feature_of_ones_own_is_made_of_settings(self):
        self.add_feature("no_place", 'api = 1\ntitle = "A"\ndefault = "a"\n[variants.a]\ntitle = "A"\nfile = "A.qml"\n',
                         a="A.qml")
        self.add_feature("settings", 'api = 1\ntitle = "B"\n[variants.b]\ntitle = "B"\nset = { dock = { autohide = true } }\n')
        found = self.features()
        self.assertNotIn("no_place", found)
        self.assertIn("settings", found)

    def test_a_variant_of_a_theme_that_is_missing_is_not_offered(self):
        self.add_feature("mine", 'api = 1\nvariant_of = "notification_center"\n[variants.mine]\ntitle = "Mine"\n'
                                 'file = "Mine.qml"\nrequires_theme = "no-such-theme"\n', a="Mine.qml")
        self.assertNotIn("mine", self.features()["notification_center"]["variants"])

    def test_a_feature_that_is_off_takes_its_key_along(self):
        choices = {"shortcuts": {"notification_list": "<super> KEY_N"}}
        self.write_choices("plain", choices)
        self.assertIn("binding_notification_list", self.compositor()["command"])
        self.write_choices("plain", {**choices, "features": {"notification_center": "off"}})
        self.assertNotIn("binding_notification_list", self.compositor()["command"])

    def test_snapping_off_is_off_for_keys_too(self):
        self.assertEqual(self.compositor()["snap-keys"]["left"], "<super> KEY_LEFT")
        self.write_choices("plain", {"window": {"snap_to_edges": False, "snap_keys": False}})
        settings = self.compositor()
        self.assertEqual(settings["snap-keys"]["left"], "none")
        self.assertEqual(settings["move"]["enable_snap"], "false")


class TestSetups(SessionTestCase):
    """setups.py and settle_choices.py: setups, each with its own choices."""

    import_sea_lion = TestPickedDesktop.import_sea_lion

    def setUp(self):
        super().setUp()
        self.choices = self.home / ".config" / "darwinism"
        self.choices.mkdir(parents=True)
        self.environment.pop("DESKTOP_SHELL_SETTINGS", None)

    def setups(self, *arguments):
        return json.loads(self.run_script("setups.py", *arguments))

    def named(self, answer, name):
        return next(setup for setup in answer["setups"] if setup["name"] == name)

    def chosen(self, setup, feature):
        return next(one["chosen"] for one in setup["features"] if one["name"] == feature)

    def config_of(self, name):
        for folder in (self.home / ".local" / "share" / "darwinism" / "config", CONFIG_DIR):
            if (folder / f"{name}.toml").is_file():
                return folder / f"{name}.toml"
        raise AssertionError(name)

    def settle(self, name):
        self.run_script("settle_choices.py", self.config_of(name))

    def held(self, name):
        return json.loads((self.choices / f"{name}.json").read_text())

    def test_only_what_can_start_is_offered(self):
        self.assertEqual([setup["name"] for setup in self.setups("list")["setups"]], ["plain", "plain-remix"])
        self.import_sea_lion()
        answer = self.setups("list")
        self.assertEqual([setup["name"] for setup in answer["setups"]],
                         ["sea-lion", "sea-lion-classic", "sea-lion-remix"])
        self.assertEqual([one["name"] for one in self.named(answer, "sea-lion")["appearances"]],
                         ["sea-lion", "sea-lion-dark"])
        self.assertEqual(self.chosen(self.named(answer, "sea-lion-classic"), "notification_center"), "off")
        self.assertEqual(self.chosen(self.named(answer, "sea-lion-classic"), "window_snapping"), "off")

    def test_a_choice_stays_with_its_setup(self):
        self.setups("pick", "plain", "notification_center", "today")
        answer = self.setups("pick", "plain", "window_snapping", "keys")
        self.assertEqual(self.chosen(self.named(answer, "plain"), "notification_center"), "today")
        self.assertEqual(self.chosen(self.named(answer, "plain"), "window_snapping"), "keys")
        self.assertEqual(self.held("plain")["window"], {"snap_to_edges": False, "snap_keys": True})
        self.assertFalse((self.choices / "plain-remix.json").exists())
        self.assertIn("problem", self.setups("pick", "plain", "notification_center", "no-such"))

    def test_choices_from_before_the_features_go_on_holding(self):
        (self.choices / "plain.json").write_text(json.dumps({
            "app_grid": {"layout": [{"type": "app", "id": "calculator"},
                                    {"type": "folder", "id": "folder-1", "name": "Games", "apps": ["chess", 5]},
                                    "damaged"],
                         "linen_folders": True, "show_search": False},
            "classic": {"mountain_lion_notifications": "true", "old_dock": True},
            "window": {"green_button": "fullscreen", "fullscreen_spaces": False},
        }))
        (self.choices / "notification-today.json").write_text(json.dumps({"widgets": ["clock", "calendar"]}))
        self.settle("plain")
        held = self.held("plain")
        self.assertEqual(held["app_grid"], {
            "order": ["calculator", {"folder": "folder-1", "name": "Games", "apps": ["chess"]}], "search_field": False})
        self.assertEqual(held["features"], {"notification_center": "launcher", "app_grid_folders": "linen"})
        self.assertEqual(held["dock"], {"flat_shelf": True})
        self.assertEqual(held["window"], {"maximize_button": "full_screen"})
        self.assertEqual(held["desktops"], {"full_screen_apart": False})
        self.assertEqual(held["notifications"], {"today_widgets": ["clock", "calendar"]})
        self.assertNotIn("classic", held)
        chosen = self.named(self.setups("list"), "plain")
        self.assertEqual(self.chosen(chosen, "notification_center"), "launcher")
        self.assertEqual(self.chosen(chosen, "app_grid_folders"), "linen")
        self.assertEqual(self.chosen(chosen, "dock_shelf"), "flat")
        # Once: what is chosen afterwards stays.
        self.setups("pick", "plain", "dock_shelf", "theme")
        self.settle("plain")
        self.assertEqual(self.chosen(self.named(self.setups("list"), "plain"), "dock_shelf"), "theme")

    def test_a_feature_is_named_with_the_setups_words(self):
        areas = {one["name"]: one["area"] for one in self.setups("list")["setups"][0]["features"]}
        self.assertEqual(areas["app_grid_search"], "App Grid")

    def test_every_feature_has_a_variant_that_holds(self):
        for one in self.setups("list")["setups"][0]["features"]:
            self.assertNotEqual(one["original"], "", one["name"])

    def test_a_new_setup_is_built_on_a_theme(self):
        self.import_sea_lion()
        self.setups("pick", "sea-lion", "notification_center", "today")
        self.assertEqual([one["name"] for one in self.setups("list")["setups"] if one["base"]], ["sea-lion"])
        answer = self.setups("create", "sea-lion", "My Mix")
        made = self.named(answer, answer["created"])
        self.assertEqual((made["name"], made["title"], made["own"]), ("my-mix", "My Mix", True))
        # As the theme comes, not as the user changed that setup; light and dark.
        self.assertEqual(self.chosen(made, "notification_center"), "list")
        self.assertEqual([one["name"] for one in made["appearances"]], ["my-mix", "my-mix-dark"])
        self.assertEqual(self.setups("create", "sea-lion", "My Mix")["created"], "my-mix-2")
        self.assertIn("problem", self.setups("create", "sea-lion", "  "))
        names = [one["name"] for one in self.setups("remove", "my-mix")["setups"]]
        self.assertNotIn("my-mix", names)
        self.assertFalse((self.home / ".local/share/darwinism/config/my-mix-dark.toml").exists())

    def test_a_new_setup_can_start_as_an_older_version(self):
        self.import_sea_lion()
        answer = self.setups("create", "sea-lion", "Old", "10.6")
        old = self.named(answer, "my-old")
        self.assertEqual({name: self.chosen(old, name) for name in
                          ("notification_center", "window_snapping", "app_grid_folders", "full_screen", "zoom_button")},
                         {"notification_center": "off", "window_snapping": "off", "app_grid_folders": "off",
                          "full_screen": "in_place", "zoom_button": "zoom"})
        # That is how it came: nothing counts as changed.
        self.assertFalse(old["changed"])
        self.assertTrue(all(one["chosen"] == one["original"] for one in old["features"]))
        answer = self.setups("create", "sea-lion", "New", "10.14")
        self.assertEqual(self.chosen(self.named(answer, "my-new"), "notification_center"), "today")
        self.assertIn("problem", self.setups("create", "sea-lion", "Odd", "9.1"))

    def test_a_variant_without_what_it_needs_is_not_picked(self):
        mine = self.choices / "features" / "mine"
        mine.mkdir(parents=True)
        (mine / "feature.toml").write_text('''
            api = 1
            variant_of = "app_grid_folders"
            [variants.on]
            title = "On"
            file = "On.qml"
            needs = { features = { notification_center = ["list", "today"] } }
            [variants.glass]
            title = "Glass"
            file = "On.qml"
            needs = { theme = { "dock.no_such" = true }, because = "No glass here." }
        ''')
        (mine / "On.qml").write_text("")
        self.setups("pick", "plain", "notification_center", "off")
        self.assertIn("needs", self.setups("pick", "plain", "app_grid_folders", "on")["problem"])
        self.assertEqual(self.setups("pick", "plain", "app_grid_folders", "glass")["problem"], "No glass here.")
        self.setups("pick", "plain", "notification_center", "list")
        answer = self.setups("pick", "plain", "app_grid_folders", "on")
        self.assertEqual(self.chosen(self.named(answer, "plain"), "app_grid_folders"), "on")

    def test_a_setup_of_an_older_version_stays_so_when_features_come(self):
        self.import_sea_lion()
        self.setups("create", "sea-lion", "Old", "10.6")
        self.setups("create", "sea-lion", "Plain Mix")
        # What a later Darwinism might bring: on by default, unknown to 10.6.
        later = self.choices / "features" / "later"
        later.mkdir(parents=True)
        (later / "feature.toml").write_text('''
            api = 1
            title = "Later"
            [variants.off]
            title = "Off"
            set = { dock = { labels_later = false } }
            usual_from = "10.0"
            [variants.on]
            title = "On"
            set = { dock = { labels_later = true } }
            usual_from = "10.8"
        ''')
        config = self.config_of("sea-lion")
        config.write_text(config.read_text().replace("[dock]\n", "[dock]\nlabels_later = true\n", 1))
        answer = self.setups("list")
        self.assertEqual(self.chosen(self.named(answer, "my-plain-mix"), "later"), "on")
        self.assertEqual(self.chosen(self.named(answer, "my-old"), "later"), "off")
        self.assertFalse(self.named(answer, "my-old")["changed"])
        # The shell and the dark look go by it too, and the user has the last word.
        written = self.home / "old.json"
        self.run_script("make_shell_config.py", self.config_of("my-old-dark"), written)
        held = json.loads(written.read_text())["config"]
        self.assertEqual((held["dock"]["labels_later"], held["features"]["notification_center"]), (False, "off"))
        answer = self.setups("pick", "my-old", "later", "on")
        self.assertEqual(self.chosen(self.named(answer, "my-old"), "later"), "on")

    def test_a_setup_of_no_known_version_still_starts(self):
        folder = self.home / ".local" / "share" / "darwinism" / "config"
        folder.mkdir(parents=True)
        (folder / "odd.toml").write_text('based_on = "plain"\n[setup]\ntitle = "Odd"\nbehaves_as = "old"\n')
        self.assertEqual(self.chosen(self.named(self.setups("list"), "odd"), "notification_center"), "list")

    def test_only_habits_are_shared_between_setups(self):
        script = textwrap.dedent("""
            import json, sys
            sys.path.insert(0, sys.argv[1])
            from features import load_features
            from user_choices import shared_part
            print(json.dumps([name for name, feature in load_features().items()
                              for variant in feature["variants"].values() if shared_part(variant.get("set", {}))]))
            print(len(load_features()))
        """)
        result = subprocess.run([sys.executable, "-c", script, str(SESSION_SOURCE_DIR)],
                                env=self.environment, capture_output=True, text=True, check=True)
        shared, count = result.stdout.splitlines()
        self.assertEqual(sorted(set(json.loads(shared))), [
            "app_grid_order", "dock_badges", "dock_click", "dock_hiding", "dock_magnification", "minimize_target",
            "quit", "title_double_click"])
        self.assertGreater(int(count), 0)
        for shared_feature in set(json.loads(shared)):
            # All of it, or a pick would be torn in two.
            manifest = Path(os.environ["SHELL_SOURCE_DIR"]) / "features" / shared_feature / "feature.toml"
            variants = tomllib.loads(manifest.read_text())["variants"]
            for variant in variants.values():
                self.assertEqual(sum(map(len, variant["set"].values())), 1)

    def test_every_menu_bar_has_a_place_for_what_features_bring(self):
        for config in [CONFIG_DIR / "plain.toml", *LOOKS_DIR.glob("*/*.toml")]:
            listed = tomllib.loads(config.read_text()).get("panel", {}).get("right")
            if listed is not None:
                self.assertIn("notifications", listed, config.name)

    def running(self, name):
        file = self.home / "running.json"
        file.write_text(json.dumps({"desktop": name}))
        self.environment["DESKTOP_SHELL_SETTINGS"] = str(file)

    def test_a_habit_picked_for_one_setup_holds_in_all(self):
        self.settle("plain")
        self.running("plain")
        answer = self.setups("pick", "plain-remix", "dock_magnification", "off")
        for name in ("plain", "plain-remix"):
            self.assertEqual(self.chosen(self.named(answer, name), "dock_magnification"), "off")
        self.assertEqual(self.held("plain"), {"dock": {"magnification": False}})
        self.assertFalse((self.choices / "plain-remix.json").exists())
        # What System Preferences writes shows in every setup too, over an older value there.
        (self.choices / "plain-remix.json").write_text(json.dumps({"dock": {"magnification": False}}))
        (self.choices / "plain.json").write_text(json.dumps({"dock": {"magnification": True}}))
        self.assertEqual(self.chosen(self.named(self.setups("list"), "plain-remix"), "dock_magnification"), "on")
        self.settle("plain-remix")
        self.assertEqual(self.held("plain-remix"), {"dock": {"magnification": True}})

    def test_habits_from_when_each_setup_had_its_own_are_gathered_once(self):
        self.settle("plain")
        self.settle("plain-remix")
        (self.choices / "plain.json").write_text(json.dumps(
            {"dock": {"magnification": True, "icon_size": 40, "window_reflections": True}, "input": {"mouse_speed": 1}}))
        (self.choices / "plain-remix.json").write_text(json.dumps({"dock": {"icon_size": 60}}))
        state = json.loads((self.choices / ".setups.json").read_text())
        del state["shared_habits"]
        (self.choices / ".setups.json").write_text(json.dumps(state))
        self.settle("plain-remix")
        self.assertEqual(self.held("plain-remix"), {"dock": {"icon_size": 60, "magnification": True}})
        # Only once: taken back, it stays so.
        (self.choices / "plain-remix.json").write_text("{}")
        self.settle("plain")
        self.assertEqual(self.held("plain"), {"dock": {"window_reflections": True}})

    def test_reset_keeps_what_every_setup_shares(self):
        (self.choices / "plain.json").write_text(json.dumps(
            {"input": {"keyboard_layout": "de"}, "dock": {"groups": [["foot"]], "window_reflections": True}}))
        answer = self.setups("reset", "plain")
        self.assertFalse(self.named(answer, "plain")["changed"])
        self.assertEqual(self.held("plain"), {"input": {"keyboard_layout": "de"}, "dock": {"groups": [["foot"]]}})

    def test_shared_settings_go_along_and_others_stay(self):
        (self.choices / "plain.json").write_text(json.dumps(
            {"input": {"keyboard_layout": "de"}, "dock": {"groups": [["foot"]], "window_reflections": True}}))
        self.settle("plain")
        self.settle("plain-remix")
        self.assertEqual(self.held("plain-remix"),
                         {"input": {"keyboard_layout": "de"}, "dock": {"groups": [["foot"]]}})
        # Changed there, it comes back; what was taken back there is gone here.
        (self.choices / "plain-remix.json").write_text(json.dumps({"input": {"keyboard_layout": "us"}}))
        self.settle("plain")
        self.assertEqual(self.held("plain"), {"input": {"keyboard_layout": "us"}, "dock": {"window_reflections": True}})

    def test_an_imported_desktop_goes_on_with_what_was_chosen_before_setups(self):
        before = {"input": {"keyboard_layout": "de"}, "dock": {"magnification": True}, "desktop": {"picture": "a.jpg"}}
        (self.choices / "plain.json").write_text(json.dumps(before))
        self.import_sea_lion()
        self.settle("sea-lion-dark")
        self.assertEqual(self.held("sea-lion"), before)
        self.assertEqual(self.held("plain"), before)

    def test_a_file_from_before_is_added_to_and_kept(self):
        self.settle("plain")
        (self.choices / "plain.json").write_text(json.dumps({"input": {"keyboard_layout": "de"}}))
        old = {"input": {"tap_to_click": False}, "window": {"snap_to_edges": False}}
        (self.choices / "plain-remix.json").write_text(json.dumps(old))
        self.settle("plain-remix")
        self.assertEqual(self.held("plain-remix"),
                         {"input": {"tap_to_click": False, "keyboard_layout": "de"}, "window": {"snap_to_edges": False}})
        self.assertEqual(json.loads((self.choices / "plain-remix.json.before-setups").read_text()), old)

    def test_a_damaged_file_is_never_written_over(self):
        self.settle("plain-remix")
        (self.choices / "plain.json").write_text("{ broken")
        self.settle("plain")
        self.assertIn("damaged", self.setups("pick", "plain", "window_snapping", "off")["problem"])
        self.assertEqual((self.choices / "plain.json").read_text(), "{ broken")
        self.assertTrue(self.named(self.setups("list"), "plain")["damaged"])

    def test_a_setup_of_ones_own(self):
        self.setups("pick", "plain", "notification_center", "off")
        answer = self.setups("copy", "plain", "Büro & more")
        name = answer["created"]
        self.assertTrue(self.named(answer, name)["own"])
        self.assertEqual(self.named(answer, name)["title"], "Büro & more")
        self.assertEqual(self.chosen(self.named(answer, name), "notification_center"), "off")
        self.run_script("make_shell_config.py", self.config_of(name), self.home / "own.json")
        # On its own from then on.
        answer = self.setups("pick", name, "notification_center", "list")
        self.assertEqual(self.chosen(self.named(answer, "plain"), "notification_center"), "off")
        self.assertIn("problem", self.setups("remove", "plain"))
        self.assertNotIn(name, [setup["name"] for setup in self.setups("remove", name)["setups"]])
        self.assertFalse((self.choices / f"{name}.json").exists())

    def test_words_reach_the_texts(self):
        answer = self.setups("strings", "plain", json.dumps({"about_computer": "About My Box", "trash": "Bin"}))
        self.assertTrue(answer["restart"])
        written = self.home / "plain.json"
        self.run_script("make_shell_config.py", CONFIG_DIR / "plain.toml", written)
        settings = json.loads(written.read_text())
        self.assertEqual(settings["config"]["about"]["name"], "About My Box")
        self.assertEqual(settings["default_config"]["dock"]["words"]["empty_trash"], "Empty Bin")
        self.assertNotIn("{string:", written.read_text())
        # "" is the setup's own again.
        self.setups("strings", "plain", json.dumps({"trash": "", "about_computer": ""}))
        self.assertEqual(self.held("plain"), {})

    def test_words_go_through_a_file(self):
        file = self.home / "words.toml"
        self.setups("strings", "plain", json.dumps({"trash": "Bin"}))
        self.setups("save-strings", "plain", file)
        self.assertEqual(tomllib.loads(file.read_text())["strings"]["trash"], "Bin")
        file.write_text('trash = "Rubbish"\nunknown = "x"\nsettings = 5\n')
        self.setups("load-strings", "plain-remix", file)
        self.assertEqual(self.held("plain-remix"), {"strings": {"trash": "Rubbish"}})
        file.write_text("not toml at all")
        self.assertIn("problem", self.setups("load-strings", "plain", file))

    def test_every_place_for_a_word_names_one(self):
        known = tomllib.loads((CONFIG_DIR / "plain.toml").read_text())["strings"]
        for config in [*CONFIG_DIR.glob("*.toml"), *LOOKS_DIR.glob("*/*.toml")]:
            for name in re.findall(r"\{string:([^}]*)\}", config.read_text()):
                self.assertTrue(name in known or name == "NAME", f"{config.name} asks for {name}")


PNG = b"\x89PNG\r\n\x1a\n" + b"picture"


class SetupsTestCase(SessionTestCase):
    """What tests of setups.py need, without TestSetups' own tests."""

    import_sea_lion = TestPickedDesktop.import_sea_lion
    setups = TestSetups.setups
    named = TestSetups.named
    config_of = TestSetups.config_of
    settle = TestSetups.settle
    held = TestSetups.held

    def setUp(self):
        super().setUp()
        self.choices = self.home / ".config" / "darwinism"
        self.choices.mkdir(parents=True)
        self.environment.pop("DESKTOP_SHELL_SETTINGS", None)


class TestSetupIcons(SetupsTestCase):
    """The programs' icons and names, which are each setup's own."""

    def test_icons_and_names_stay_with_their_setup(self):
        self.settle("plain")
        self.setups("app-icon", "plain", "firefox", "web-browser")
        answer = self.setups("app-name", "plain", "firefox", "  The   Web ")
        self.assertEqual(self.named(answer, "plain")["app_names"], {"firefox": "The Web"})
        self.settle("plain-remix")
        self.assertEqual(self.named(self.setups("list"), "plain-remix")["app_icons"], {})
        answer = self.setups("icons-from", "plain-remix", "plain")
        self.assertEqual(self.named(answer, "plain-remix")["app_icons"], {"firefox": "web-browser"})
        # A copy: later changes stay where they are made.
        self.setups("app-icon", "plain", "firefox", "")
        self.setups("app-name", "plain", "firefox", "")
        self.assertEqual(self.held("plain"), {})
        self.assertEqual(self.held("plain-remix")["app_names"], {"firefox": "The Web"})

    def test_everyones_icons_go_to_every_setup_once(self):
        self.import_sea_lion()
        icons = {"app_icons": {"firefox": "new"}, "app_names": {"firefox": "Web"}}
        (self.choices / "sea-lion.json").write_text(json.dumps(icons))
        (self.choices / "sea-lion-remix.json").write_text(json.dumps(
            {"app_icons": {"firefox": "old", "gimp": "taken-back"}, "window": {"snap_to_edges": False}}))
        (self.choices / ".setups.json").write_text(json.dumps(
            {"last": "sea-lion", "known": ["sea-lion", "sea-lion-remix"]}))
        self.settle("sea-lion-remix")
        self.assertEqual(self.held("sea-lion-remix"), {**icons, "window": {"snap_to_edges": False}})
        self.assertEqual(self.held("sea-lion-classic"), icons)
        # Only once: what is changed after that stays.
        self.setups("app-icon", "sea-lion-remix", "firefox", "")
        self.settle("sea-lion")
        self.settle("sea-lion-remix")
        self.assertNotIn("app_icons", self.held("sea-lion-remix"))
        self.assertEqual(self.held("sea-lion"), icons)

    def test_an_icon_theme_for_one_setup(self):
        answer = self.setups("icon-theme", "plain", "programs", "Papirus")
        self.assertTrue(answer["restart"])
        self.assertEqual(self.named(answer, "plain")["icon_themes"], {"programs": "Papirus", "dock_and_menu_bar": ""})
        self.setups("icon-theme", "plain", "programs", "")
        self.assertEqual(self.held("plain"), {})
        self.assertIn("problem", self.setups("icon-theme", "plain", "other", "Papirus"))

    def test_hidden_in_the_app_grid_is_hidden_in_every_setup(self):
        self.assertEqual(self.setups("app-shown", "plain", "gimp", "no")["hidden_apps"], ["gimp"])
        self.assertEqual(self.setups("app-shown", "plain", "gimp", "yes")["hidden_apps"], [])


class TestBorrowedParts(SetupsTestCase):
    """[parts]: a part of the look from another theme."""

    def setUp(self):
        super().setUp()
        self.import_sea_lion()
        self.lend("lender", "#aa0000", [14, 18])
        configs = self.home / ".local" / "share" / "darwinism" / "config"
        (configs / "lender.toml").write_text(
            (CONFIG_DIR / "plain.toml").read_text().replace('theme = "plain"', 'theme = "lender"')
            .replace('title = "Plain"', 'title = "Lender"'))

    def lend(self, name, color, size):
        """A theme whose close button is a picture called as any other's."""
        folder = self.user_theme(name, f'''based_on = "plain"
[window.buttons]
size = {size}
[window.buttons.close]
normal = {{ image = "images/close-normal.png" }}
hover = {{ color = "{color}" }}
''')
        (folder / "images").mkdir()
        (folder / "images" / "close-normal.png").write_text(name)
        (folder / "images" / "close-normal@2x.png").write_text(name)

    def shell_settings(self, desktop):
        written = self.home / "out" / f"{desktop}.json"
        self.run_script("make_shell_config.py", self.config_of(desktop), written)
        return json.loads(written.read_text())

    def test_the_buttons_come_with_their_pictures_and_sizes(self):
        own = Path(self.shell_settings("sea-lion")["theme_directory"])
        (own / "images" / "close-normal.png").write_text("own")
        answer = self.setups("part", "sea-lion", "window_buttons", "lender")
        self.assertTrue(answer["restart"])
        part = self.named(answer, "sea-lion")["parts"][0]
        self.assertEqual((part["chosen"], part["original"]), ("lender", ""))
        settings = self.shell_settings("sea-lion")
        folder, buttons = Path(settings["theme_directory"]), settings["theme"]["window"]["buttons"]
        self.assertEqual(buttons["size"], [14, 18])
        picture = folder / buttons["close"]["normal"]["image"]
        self.assertEqual(picture.read_text(), "lender")
        self.assertTrue(picture.with_name("close-normal@2x.png").is_file())
        self.assertEqual((folder / "images" / "close-normal.png").read_text(), "own")
        # The compositor's frames are drawn from the same folder.
        ini = self.home / "out" / "session.ini"
        self.run_script("make_wayfire_config.py", self.config_of("sea-lion"), ini)
        self.assertIn(f"theme = {folder}\n", ini.read_text())
        # Writing it again leaves the folder a running desktop reads alone.
        before = folder.stat().st_ino
        self.shell_settings("sea-lion")
        self.assertEqual(folder.stat().st_ino, before)

    def test_dock_menu_bar_and_menus(self):
        folder = self.user_theme("glass", '''based_on = "plain"
[dock.shelf]
background = { image = "images/shelf.png" }
[dock.icons]
"view-app-grid" = "images/lent.svg"
[panel]
text_color = "#010203"
[menu]
corner_radius = 7
''')
        (folder / "images").mkdir()
        (folder / "images" / "shelf.png").write_text("glass")
        configs = self.home / ".local" / "share" / "darwinism" / "config"
        (configs / "glass.toml").write_text(
            (CONFIG_DIR / "plain.toml").read_text().replace('theme = "plain"', 'theme = "glass"'))
        own = self.shell_settings("lender")["theme"]
        for part in ("dock", "menu_bar", "menus"):
            answer = self.setups("part", "lender", part, "glass")
        chosen = {part["name"]: part["chosen"] for part in self.named(answer, "lender")["parts"]}
        self.assertEqual(chosen, {"window_buttons": "", "dock": "glass", "menu_bar": "glass", "menus": "glass"})
        settings = self.shell_settings("lender")
        mixed = settings["theme"]
        shelf = Path(settings["theme_directory"]) / mixed["dock"]["shelf"]["background"]["image"]
        self.assertEqual(shelf.read_text(), "glass")
        self.assertEqual((mixed["panel"]["text_color"], mixed["menu"]["corner_radius"]), ("#010203", 7))
        # The pictures for icons in the Dock stay the theme's own.
        self.assertEqual(mixed["dock"]["icons"], own["dock"]["icons"])
        self.assertEqual(mixed["window"]["buttons"], own["window"]["buttons"])
        # A theme with no pictures of its own does not get the lender's.
        self.setups("part", "sea-lion", "dock", "glass")
        self.assertNotIn("lent.svg", json.dumps(self.shell_settings("sea-lion")["theme"]["dock"]))

    def test_a_file_that_changed_is_read_again(self):
        sys.path.insert(0, str(SESSION_SOURCE_DIR))
        self.addCleanup(sys.path.remove, str(SESSION_SOURCE_DIR))
        from toml_text import read_toml
        file = self.home / "one.toml"
        file.write_text("[a]\nb = 1\n")
        read_toml(file)["a"]["b"] = 5
        self.assertEqual(read_toml(file), {"a": {"b": 1}})
        file.write_text("[a]\nb = 22\n")
        self.assertEqual(read_toml(file), {"a": {"b": 22}})

    def test_back_to_its_own(self):
        self.setups("part", "sea-lion", "window_buttons", "lender")
        answer = self.setups("part", "sea-lion", "window_buttons", "")
        self.assertEqual(self.named(answer, "sea-lion")["parts"][0]["chosen"], "")
        self.assertEqual(self.held("sea-lion"), {})
        self.assertIn("problem", self.setups("part", "sea-lion", "window_buttons", "nowhere"))
        self.assertIn("problem", self.setups("part", "sea-lion", "wheels", "lender"))

    def test_a_dark_look_borrows_from_the_dark_look(self):
        themes = self.home / ".local" / "share" / "darwinism" / "themes"
        theme = themes / "sea-lion-dark" / "theme.toml"
        theme.write_text(theme.read_text().replace("edge_inset = 6", "edge_inset = 61"))
        configs = self.home / ".local" / "share" / "darwinism" / "config"
        (configs / "lender-dark.toml").write_text('based_on = "lender"\nvariant_title = "Dark"\n')
        self.setups("part", "lender", "window_buttons", "sea-lion")
        self.assertEqual(self.shell_settings("lender")["theme"]["window"]["buttons"]["edge_inset"], 6)
        self.assertEqual(self.shell_settings("lender-dark")["theme"]["window"]["buttons"]["edge_inset"], 61)

    def test_a_theme_that_is_gone_does_not_stop_the_desktop(self):
        self.setups("part", "sea-lion", "window_buttons", "lender")
        shutil.rmtree(self.home / ".local" / "share" / "darwinism" / "themes" / "lender")
        settings = self.shell_settings("sea-lion")
        self.assertEqual(settings["theme"]["window"]["buttons"]["size"], [16, 16])
        self.assertEqual(self.named(self.setups("list"), "sea-lion")["parts"][0]["chosen"], "")

    def test_a_shared_setup_names_the_theme(self):
        name = self.setups("create", "sea-lion", "Mix")["created"]
        self.setups("part", name, "window_buttons", "lender")
        file = self.home / "mix.toml"
        self.setups("export", name, file)
        self.assertEqual(tomllib.loads(file.read_text())["settings"]["parts"], {"window_buttons": "lender"})
        answer = self.setups("import", file, "Again")
        self.assertEqual(self.named(answer, answer["created"])["parts"][0]["chosen"], "lender")
        shutil.rmtree(self.home / ".local" / "share" / "darwinism" / "themes" / "lender")
        notes = self.setups("inspect", file)["offered"]["notes"]
        self.assertTrue(any("lender" in note for note in notes), notes)
        file.write_text(file.read_text().replace('"lender"', '"../../lender"'))
        answer = self.setups("import", file, "Third")
        self.assertEqual(self.named(answer, answer["created"])["parts"][0]["original"], "")


class TestSharedSetups(SetupsTestCase):
    """share_setups.py: a setup as a file for others."""

    def setUp(self):
        super().setUp()
        self.file = self.home / "mix.zip"

    def everything(self):
        """Every file of the user's, to see that nothing was changed."""
        return {path: path.read_bytes() for path in self.home.rglob("*")
                if path.is_file() and path != self.file and ".cache" not in path.parts}

    def shared(self, text, **pictures):
        with zipfile.ZipFile(self.file, "w", zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("setup.toml", text)
            for name, data in pictures.items():
                archive.writestr(f"icons/{name}.png", data)

    def refused(self, saying):
        before = self.everything()
        for command in (("inspect", self.file), ("import", self.file, "Mix")):
            self.assertIn(saying, self.setups(*command).get("problem", ""), command)
        self.assertEqual(self.everything(), before)

    def make_mix(self):
        self.import_sea_lion()
        name = self.setups("create", "sea-lion", "Mix", "10.6")["created"]
        picture = self.home / "Pictures" / "web.png"
        picture.parent.mkdir()
        picture.write_bytes(PNG)
        (self.choices / f"{name}.json").write_text(json.dumps({
            "features": {"notification_center": "today"}, "dock": {"magnification": True, "groups": [["private"]],
                                                                   "trash_command": ["evil"]},
            "commands": {"terminal": {"run": ["evil"]}}, "input": {"keyboard_layout": "de"},
            "desktop": {"picture": "/home/me/secret.jpg"}, "strings": {"trash": "Bin"},
            "app_icons": {"firefox": str(picture), "gimp": "web-browser", "gone": "/no/such.png"},
            "app_names": {"firefox": "Web"}}))
        return name

    def test_there_and_back(self):
        name = self.make_mix()
        answer = self.setups("export", name, self.file, "pictures")
        self.assertEqual(self.named(answer, name)["own_pictures"], 1)
        self.assertEqual(len(answer["exported"]["notes"]), 2)
        with zipfile.ZipFile(self.file) as archive:
            self.assertEqual(sorted(archive.namelist()), ["icons/1.png", "setup.toml"])
            text = archive.read("setup.toml").decode()
        for private in ("private", "evil", "keyboard", "secret", str(self.home), "trash_command"):
            self.assertNotIn(private, text)

        offered = self.setups("inspect", self.file)["offered"]
        self.assertEqual((offered["title"], offered["theme"], offered["icons"]), ("Mix 2", "Sea Lion", 2))
        answer = self.setups("import", self.file, offered["title"])
        made = self.named(answer, answer["created"])
        self.assertEqual([one["name"] for one in made["appearances"]], ["my-mix-2", "my-mix-2-dark"])
        chosen = {one["name"]: one["chosen"] for one in made["features"]}
        mine = {one["name"]: one["chosen"] for one in self.named(answer, name)["features"]}
        self.assertEqual(chosen, mine)
        self.assertEqual((chosen["notification_center"], chosen["window_snapping"]), ("today", "off"))
        self.assertEqual(made["strings"]["trash"]["text"], "Bin")
        self.assertEqual((made["changed"], made["own"], made["app_names"]), (False, True, {"firefox": "Web"}))
        # The picture is a copy of its own.
        picture = Path(made["app_icons"]["firefox"])
        self.assertEqual(picture.read_bytes(), PNG)
        self.assertNotEqual(picture.parent, self.home / "Pictures")
        # It stays while another setup uses it.
        self.setups("icons-from", "sea-lion", made["name"])
        self.setups("remove", made["name"])
        self.assertTrue(picture.is_file())
        again = self.setups("import", self.file, "Again")["created"]
        self.assertEqual(len(list(picture.parent.parent.iterdir())), 2)
        self.setups("remove", again)
        self.assertEqual(list(picture.parent.parent.iterdir()), [picture.parent])

    def test_icons_go_alone_into_any_setup(self):
        name = self.make_mix()
        notes = self.setups("export-icons", name, self.file, "pictures")["exported"]["notes"]
        self.assertEqual(len(notes), 1, notes)
        with zipfile.ZipFile(self.file) as archive:
            held = tomllib.loads(archive.read("setup.toml").decode())
        self.assertEqual(set(held), {"format", "holds", "title", "app_icons", "app_names"})
        self.setups("app-icon", "sea-lion", "vlc", "video")
        answer = self.setups("import-icons", "sea-lion", self.file)
        self.assertEqual((answer["icons_added"]["icons"], answer["icons_added"]["names"]), (2, 1))
        made = self.named(answer, "sea-lion")
        self.assertEqual((made["app_icons"]["gimp"], made["app_icons"]["vlc"]), ("web-browser", "video"))
        self.assertEqual(Path(made["app_icons"]["firefox"]).read_bytes(), PNG)
        self.assertEqual(made["app_names"], {"firefox": "Web"})
        # It is no setup; but a setup's file gives its icons.
        self.assertIn("only app icons", self.setups("inspect", self.file)["problem"])
        self.setups("export", name, self.file, "pictures")
        self.assertEqual(self.setups("import-icons", "sea-lion-remix", self.file)["icons_added"]["icons"], 2)
        # Nothing chosen, nothing to save.
        self.assertIn("problem", self.setups("export-icons", "sea-lion-classic", self.file))
        self.file.write_text("format = 1\nholds = \"icons\"\n")
        self.assertIn("problem", self.setups("import-icons", "sea-lion", self.file))

    def test_without_the_pictures_it_is_a_text(self):
        name = self.make_mix()
        file = self.home / "mix.toml"
        notes = self.setups("export", name, file)["exported"]["notes"]
        self.assertTrue(any("of your own was left out" in note for note in notes), notes)
        self.assertEqual(tomllib.loads(file.read_text())["app_icons"], {"gimp": "web-browser"})
        self.assertIn("created", self.setups("import", file, "Text"))

    def test_a_themes_own_pictures_are_named_not_copied(self):
        self.import_sea_lion()
        theme = self.home / ".local" / "share" / "darwinism" / "themes" / "sea-lion"
        (theme / "own.png").write_bytes(PNG)
        self.setups("app-icon", "sea-lion", "firefox", theme / "own.png")
        self.setups("export", "sea-lion", self.file, "pictures")
        self.assertEqual(tomllib.loads(self.file.read_text())["app_icons"], {"firefox": "theme:sea-lion/own.png"})
        answer = self.setups("import", self.file, "Named")
        self.assertEqual(self.named(answer, answer["created"])["app_icons"], {"firefox": str(theme / "own.png")})

    def test_a_missing_theme_ends_it_before_anything(self):
        self.setups("list")
        self.shared('format = 1\nbase = "sea-lion"\nbase_title = "Sea Lion"\n[app_icons]\na = "icons/a.png"\n', a=PNG)
        self.refused("needs the theme “Sea Lion”")
        self.shared('format = 1\nbase = "../../etc/passwd"\n')
        self.refused("needs the theme")

    def test_files_that_are_no_setups(self):
        self.setups("list")
        self.refused("There is no file")
        for content in (b"", b"\x00\xff nothing", b"title = 5\n", b"[broken", PNG):
            self.file.write_bytes(content)
            self.refused("is not a setup")
        self.shared('format = 2\nbase = "plain"\n')
        self.refused("newer Darwinism")
        with zipfile.ZipFile(self.file, "w") as archive:
            archive.writestr("other.txt", "x")
        self.refused("is not a setup")
        self.shared('format = 1\nbase = "plain"\n', a=b"\0" * 10_000_001)
        self.refused("too large")
        self.shared('format = 1\nbase = "plain"\n' + "# long\n" * 200)
        damaged = bytearray(self.file.read_bytes())
        damaged[45:60] = b"\xff" * 15
        self.file.write_bytes(damaged)
        self.refused("damaged")
        # No such kind of block, which every zlib refuses: the data starts after
        # the entry's header (30 bytes) and name.
        damaged[30 + len("setup.toml")] = 0x07
        self.file.write_bytes(damaged)
        self.refused("damaged")
        with zipfile.ZipFile(self.file, "w", zipfile.ZIP_BZIP2) as archive:
            archive.writestr("setup.toml", 'format = 1\nbase = "plain"\n')
        self.refused("cannot be unpacked")

    def test_a_strangers_file_brings_no_commands_and_no_other_files(self):
        self.shared(textwrap.dedent("""
            format = 1
            title = "<img src='http://x'>Nice\\nname"
            base = "plain"
            theme = "other"
            based_on = "other"
            behaves_as = "10.6; rm"
            [settings.commands.terminal]
            run = ["evil"]
            [settings.dock]
            trash_command = ["evil"]
            icon_size = 100000
            magnification = 1
            autohide = true
            [settings.window]
            button_side = "left\\n[command]\\nbinding_x = <super> KEY_X"
            [settings.desktop]
            picture = "../../../etc/passwd"
            [settings.strings]
            trash = "<b>Bin</b>"
            unknown = "x"
            [app_icons]
            a = "/etc/passwd"
            b = "theme:plain/../../x.png"
            c = "icons/../../x.png"
            d = "icons/d.png"
            "../e" = "web-browser"
            f = "web-browser"
        """), d=b"#!/bin/sh")
        with zipfile.ZipFile(self.file, "a") as archive:
            archive.writestr("icons/../../x.png", PNG)
            archive.writestr("/tmp/x.png", PNG)
        offered = self.setups("inspect", self.file)["offered"]
        self.assertEqual(offered["title"], "img src='http://x'Nice name")
        answer = self.setups("import", self.file, "Odd")
        config = tomllib.loads(self.config_of(answer["created"]).read_text())
        self.assertEqual({key: value for key, value in config.items() if key != "setup"},
                         {"based_on": "plain", "dock": {"autohide": True}, "strings": {"trash": "bBin/b"},
                          "app_icons": {"f": "web-browser"}, "app_names": {}})
        self.assertNotIn("behaves_as", config["setup"])
        self.assertFalse((self.home / ".local/share/darwinism/setup-icons").exists())

    def test_smaller_gaps_are_told(self):
        self.shared(textwrap.dedent("""
            format = 1
            title = "Gaps"
            base = "plain"
            [settings.features]
            notification_center = "mine"
            no_such = "on"
            [settings.icons]
            programs = "No-Such-Icons"
            [settings.sounds]
            pack = "No-Such-Pack"
            [app_names]
            "no.such.app" = "Mine"
        """))
        notes = " ".join(self.setups("inspect", self.file)["offered"]["notes"])
        for part in ("Notification Center", "No Such", "No-Such-Icons", "No-Such-Pack", "no.such.app"):
            self.assertIn(part, notes)
        answer = self.setups("import", self.file, "Gaps")
        self.assertEqual(self.named(answer, answer["created"])["icon_themes"]["programs"], "")

    def test_what_would_not_start_is_not_added(self):
        self.setups("list")
        self.shared('format = 1\nbase = "plain"\n[settings.window]\nbutton_side = "middle"\n')
        before = self.everything()
        self.assertIn("would not start here", self.setups("import", self.file, "Bad")["problem"])
        self.assertEqual(self.everything(), before)


class TestNoThemeInTheCode(unittest.TestCase):
    """The code asks for a value or a feature's variant, never which theme it
    is under (docs/features.md): else every new theme needs new code."""

    NAMES = re.compile(r"sea[-_ ]?lion|mojave|mavericks|yosemite|snow[-_ ]?leopard", re.I)

    def test_shell_session_and_compositor_name_no_theme(self):
        source = SHELL_SOURCE_DIR.parent
        found = []
        for part in ("shell", "session", "compositor"):
            for path in (source / part).rglob("*"):
                if path.suffix not in (".qml", ".js", ".py", ".cpp", ".hpp") or not path.is_file():
                    continue
                text = path.read_text()
                # Comments and docstrings may say where something comes from.
                if path.suffix == ".py":
                    text = re.sub(r'"""[\s\S]*?"""', lambda block: "\n" * block.group().count("\n"), text)
                    text = re.sub(r"#.*", "", text)
                else:
                    text = re.sub(r"/\*[\s\S]*?\*/", lambda block: "\n" * block.group().count("\n"), text)
                    text = re.sub(r"(?<!:)//.*", "", text)
                found += [f"{path.relative_to(source)}:{number}: {line.strip()}"
                          for number, line in enumerate(text.splitlines(), 1) if self.NAMES.search(line)]
        self.assertEqual(found, [])


class TestThemeSchedule(unittest.TestCase):
    """theme_schedule.py: which desktop the clock wants."""

    SCHEDULE = {"enabled": True, "day": "sea-lion", "night": "sea-lion-dark",
                "night_from": "19:00", "day_from": "07:00"}

    def wanted(self, time, **changes):
        sys.path.insert(0, str(SESSION_SOURCE_DIR))
        try:
            import theme_schedule
        finally:
            del sys.path[0]
        return theme_schedule.wanted_desktop({**self.SCHEDULE, **changes}, theme_schedule.minutes_of(time))

    def test_a_night_that_runs_past_midnight(self):
        self.assertEqual(self.wanted("06:59"), "sea-lion-dark")
        self.assertEqual(self.wanted("07:00"), "sea-lion")
        self.assertEqual(self.wanted("18:59"), "sea-lion")
        self.assertEqual(self.wanted("19:00"), "sea-lion-dark")
        self.assertEqual(self.wanted("00:00"), "sea-lion-dark")

    def test_a_night_within_one_day(self):
        self.assertEqual(self.wanted("01:00", night_from="00:30", day_from="06:00"), "sea-lion-dark")
        self.assertEqual(self.wanted("12:00", night_from="00:30", day_from="06:00"), "sea-lion")

    def test_off_or_unclear_wants_nothing(self):
        self.assertIsNone(self.wanted("22:00", enabled=False))
        self.assertIsNone(self.wanted("22:00", night=""))
        self.assertIsNone(self.wanted("22:00", night="sea-lion"))
        # As the shell: a time it can't read, or none between the two, turns it all off.
        for odd in ("7 pm", "19:0", "7:5", " 19:00", "+19:00", "24:00"):
            self.assertIsNone(self.wanted("22:00", night_from=odd), odd)
        self.assertIsNone(self.wanted("22:00", night_from="07:00"))
        self.assertEqual(self.wanted("22:00", night_from="7:30"), "sea-lion-dark")


class TestThemes(SessionTestCase):
    def check(self, theme_folder):
        return self.run_script("check_theme.py", theme_folder, may_fail=True)

    def test_plain_follows_the_format(self):
        result = self.check(THEMES_DIR / "plain")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

    def test_a_misspelt_key_is_named(self):
        folder = self.user_theme("misspelt", 'based_on = "plain"\n[menu]\nbackgrund = "#000000"\n')
        result = self.check(folder)
        self.assertEqual(result.returncode, 1)
        self.assertIn("menu.backgrund", result.stdout)

    def test_a_theme_built_on_another(self):
        folder = self.user_theme("darker", 'based_on = "plain"\n[menu]\nbackground = "#000000"\n'
                                 '[panel]\nbackground = { image = "images/panel.png" }\n')
        (folder / "images").mkdir()
        (folder / "images" / "trash-full.svg").write_text("<svg/>")
        config = self.home / "darker.toml"
        config.write_text((CONFIG_DIR / "plain.toml").read_text().replace('theme = "plain"', 'theme = "darker"'))

        written = self.home / "darker.json"
        self.run_script("make_shell_config.py", config, written)
        settings = json.loads(written.read_text())
        theme = settings["theme"]
        self.assertEqual(theme["menu"]["background"], "#000000")
        # A fill is taken whole: plain's colour does not stay beside the picture.
        self.assertEqual(theme["panel"]["background"], {"image": "images/panel.png"})
        self.assertIn("height", theme["panel"])

        joined = Path(settings["theme_directory"])
        self.assertEqual((joined / "images" / "trash-full.svg").read_text(), "<svg/>")
        self.assertTrue((joined / "images" / "app-grid.svg").is_file())

    def test_a_missing_icon_theme_is_replaced_by_an_installed_one(self):
        self.user_theme("odd-icons", 'based_on = "plain"\n[icons]\ntheme = "NoSuchIcons"\n')
        icons = self.home / "data-dir" / "icons" / "breeze"
        icons.mkdir(parents=True)
        (icons / "index.theme").write_text("[Icon Theme]\nName=Breeze\n")
        self.environment["XDG_DATA_DIRS"] = str(self.home / "data-dir")
        config = self.home / "odd-icons.toml"
        config.write_text((CONFIG_DIR / "plain.toml").read_text().replace('theme = "plain"', 'theme = "odd-icons"'))

        written = self.home / "odd-icons.json"
        self.run_script("make_shell_config.py", config, written)
        self.assertEqual(json.loads(written.read_text())["theme"]["icons"]["theme"], "breeze")

    def icon_themes_picked(self, picked):
        """The shell settings' icon themes on plain, for programs and for the
        shell itself, when the user picked `picked` (Settings, App Style)."""
        for installed in ("breeze", "Papirus"):
            icons = self.home / "data-dir" / "icons" / installed
            icons.mkdir(parents=True, exist_ok=True)
            (icons / "index.theme").write_text(f"[Icon Theme]\nName={installed}\n")
        self.environment["XDG_DATA_DIRS"] = str(self.home / "data-dir")
        choices = self.home / ".config" / "darwinism" / "plain.json"
        choices.parent.mkdir(parents=True, exist_ok=True)
        choices.write_text(json.dumps({"icons": picked}))

        written = self.home / "plain.json"
        self.run_script("make_shell_config.py", CONFIG_DIR / "plain.toml", written)
        settings = json.loads(written.read_text())
        return settings["theme"]["icons"]["theme"], settings["shell_icon_theme"]

    def test_the_users_icon_theme_takes_the_themes_place(self):
        self.assertEqual(self.icon_themes_picked({"programs": "Papirus", "dock_and_menu_bar": "breeze"}),
                         ("Papirus", "breeze"))

    def test_programs_icons_leave_the_docks_alone(self):
        # plain's own is Adwaita; installed here only as the stand-in breeze.
        self.assertEqual(self.icon_themes_picked({"programs": "Papirus"}), ("Papirus", "breeze"))

    def test_a_picked_icon_theme_that_is_gone_is_replaced(self):
        self.assertEqual(self.icon_themes_picked({"programs": "Uninstalled", "dock_and_menu_bar": "Gone"}),
                         ("breeze", "breeze"))


class TestAppearance(SessionTestCase):
    """The config's [appearance], laid over the theme (themes.find_theme)."""

    def setUp(self):
        super().setUp()
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import themes
        finally:
            del sys.path[:2]
        self.themes = themes
        base = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.theme = base / "colourful"
        graphite = self.theme / "appearances" / "graphite"
        for folder, text in ((self.theme, "own"), (graphite, "gray")):
            (folder / "images").mkdir(parents=True)
            (folder / "images" / "close.png").write_text(text)
        (self.theme / "images" / "kept.png").write_text("own")
        (self.theme / "theme.toml").write_text(
            '[controls]\nwindow_color = "#eeeeee"\nhighlight_color = "#0000ff"\n'
            'text_highlight_color = "#aaaaff"\n[controls.selected_item]\nfill = ["#0000ff"]\n'
            '[controls.highlight_choices]\nblue = { text = "#aaaaff", selection = "#0000ee" }\n'
            'red = { text = "#ffaaaa", selection = "#ff0000" }\n')
        (graphite / "theme.toml").write_text('[controls.selected_item]\nfill = ["#777777"]\n')
        for name, value in (("theme_chain", lambda name: [self.theme]), ("joined_themes_dir", lambda: base / "made"),
                            ("FORMAT_KEYS_FILE", Path(self.folder.name) / "share" / "darwinism" / "theme-keys.json")):
            self.enterContext(unittest.mock.patch.object(themes, name, value))

    def look(self, **looks):
        folder = self.themes.find_theme("colourful", looks)
        return folder, tomllib.loads((folder / "theme.toml").read_text())["controls"]

    def test_the_themes_own_look_is_the_theme_itself(self):
        for looks in ({}, {"color": "", "highlight": ""}, {"color": "blue", "highlight": "blue"},
                      {"color": "../..", "highlight": "nosuch"}):
            self.assertEqual(self.look(**looks)[0], self.theme)

    def test_an_appearance_takes_the_place_of_what_it_has(self):
        folder, controls = self.look(color="graphite")
        self.assertNotEqual(folder, self.theme)
        self.assertEqual(folder.name, "colourful")
        self.assertEqual((folder / "images" / "close.png").read_text(), "gray")
        self.assertEqual((folder / "images" / "kept.png").read_text(), "own")
        self.assertEqual(controls["selected_item"]["fill"], ["#777777"])
        self.assertEqual(controls["highlight_color"], "#0000ff")

    def test_a_highlight_colour_marks_text_and_rows(self):
        controls = self.look(color="graphite", highlight="red")[1]
        self.assertEqual(controls["text_highlight_color"], "#ffaaaa")
        self.assertEqual(controls["highlight_color"], "#ff0000")
        self.assertEqual(controls["selected_item"]["fill"], ["#ff0000"])

    def test_the_controls_tint_does_not_follow_the_highlight(self):
        """As in AppKit, where checkboxes and menus know only the appearance."""
        theme = {"controls": {"accent_color": "#5199db",
                              "highlight_choices": {"red": {"text": "#ffaaaa", "selection": "#ff0000"}}},
                 "menu": {"highlight": "menu.png"}, "desktop": {"icons": {"name": {"height": 18}}}}
        changes = self.themes.highlight_changes(theme, "red")
        self.assertNotIn("accent_color", changes["controls"])
        self.assertNotIn("menu", changes)
        self.assertEqual(changes["desktop"]["icons"]["name_field"], {"selection_color": "#ffaaaa"})

    def test_a_mixed_colour_is_darkened_as_appkit_does(self):
        self.assertEqual(self.themes.selection_for("#808080"), "#4d4d4d")
        self.assertEqual(self.themes.selection_for("#ff8080"), "#cc3e3e")
        self.assertEqual(self.themes.selection_for("#000000"), "#000000")
        self.assertEqual(self.look(highlight="#FF8080")[1]["text_highlight_color"], "#ff8080")


class TestWindowAnimations(SessionTestCase):
    def test_pop_is_our_plugins_and_can_be_shortened(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        theme = {"animation": {"window_open": {"kind": "pop", "duration_ms": 200, "curve": "ease-out"}}}
        sections, plugins = make_wayfire_config.animation_sections(theme)
        self.assertIn("themed-open-close", plugins)
        self.assertIn("open_animation = pop", sections[0])
        # Not X11 menus, which Wayland menus are not either.
        self.assertIn('enabled_for = type equals "toplevel"', sections[0])
        self.assertIn(["[themed-open-close]", "pop_duration = 200ms circle"], sections)

        # A desktop's [window] quick_open_close_ms keeps the curve.
        make_wayfire_config.shorten_open_and_close(sections, 120)
        self.assertIn(["[themed-open-close]", "pop_duration = 120ms circle"], sections)


    def test_picked_minimize_effect_replaces_the_themes(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        theme = {"animation": {"minimize": {"kind": "genie", "duration_ms": 500, "scale_duration_ms": 200}}}
        picked = make_wayfire_config.with_minimize_effect(theme, "scale")
        sections, _plugins = make_wayfire_config.animation_sections(picked)
        self.assertIn("minimize_animation = scale", sections[0])
        self.assertIn(["[themed-minimize]", "scale_duration = 200ms linear"], sections)
        # Nothing picked, nonsense, or a theme without an effect: as it is.
        for effect in (None, "genie", "spin"):
            self.assertIs(make_wayfire_config.with_minimize_effect(theme, effect), theme)
        self.assertEqual(make_wayfire_config.with_minimize_effect({}, "scale"), {})

    def test_windows_that_pop_fade_or_come_out_of_icons(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        sections, plugins = make_wayfire_config.animation_sections({"animation": {
            "window_open": {"kind": "pop", "duration_ms": 200, "programs": ["one", "two"],
                            "fading_programs": ["three"], "from_icon_ms": [150, 270]},
            "window_close": {"kind": "return", "duration_ms": 150}}})
        ours = next(section for section in sections if section[0] == "[themed-open-close]")
        for line in ("popping = one two", "fading = three", "from_icon_ms = 150", "from_far_icon_ms = 120",
                     "return_duration = 150ms linear"):
            self.assertIn(line, ours)
        self.assertIn("close_animation = return", sections[0])
        self.assertIn("themed-open-close", plugins)

    def test_session_start_grows_the_first_desktop(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        motion = {"duration_ms": 800, "scale": 0.8, "curve": "linear"}
        section = make_wayfire_config.session_start_section({}, {"animation": {"session_start": motion}})
        self.assertEqual(section[:3], ["[session-start]", "motion = 800ms linear", "scale = 0.8"])
        section = make_wayfire_config.session_start_section(
            {}, {"animation": {"session_start": {**motion, "dock_ms": 370}}})
        self.assertIn("rise_motion = 370ms linear", section)
        self.assertIsNone(make_wayfire_config.session_start_section({}, {}))
        with self.assertRaises(SystemExit):
            make_wayfire_config.session_start_section({}, {"animation": {"session_start": {**motion, "scale": 2}}})

    def test_overlay_windows_never_fade_on_map_or_unmap(self):
        """Wayfire's animate defaults its separate map/unmap fade to
        overlay-layer windows (400 ms), which faded the shell's menus open;
        Mavericks' menus open at once (docs/mavericks-porting.md, "Menu animation"). A
        theme's own window fades are unaffected: they go through
        open_animation/close_animation and enabled_for."""
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        sections, _plugins = make_wayfire_config.animation_sections({})
        self.assertIn("fade_enabled_for = none", sections[0])
        self.assertIn('enabled_for = type equals "toplevel"', sections[0])


class TestReopeningPrograms(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.state = Path(self.folder.name)
        self.list = self.state / "darwinism" / "reopen-programs.json"
        self.programs = [{"id": "notes", "folder": "", "command": ["notes", "--new"]},
                         {"id": "terminal", "folder": "/srv", "command": ["terminal"]}]

    def end_session(self, programs):
        """Ends a session whose command leaves a file behind."""
        ended = self.state / "ended"
        result = subprocess.run(
            [sys.executable, SESSION_SOURCE_DIR / "bin" / "darwinism-end-session", programs, "touch", str(ended)],
            env={**os.environ, "XDG_STATE_HOME": str(self.state)}, capture_output=True, text=True)
        return result.returncode, ended.exists()

    def reopened(self):
        """The commands at_login.py starts."""
        script = ("import at_login\n"
                  "at_login.start = lambda command: print(*command)\n"
                  "at_login.reopen_programs()\n")
        (self.state / "paths.py").write_text(
            "from pathlib import Path\nLIBRARY_DIR = Path('/nowhere')\n"
            "def __getattr__(name): return Path('/nowhere')\n")
        result = subprocess.run(
            [sys.executable, "-c", script],
            env={**os.environ, "XDG_STATE_HOME": str(self.state),
                 "PYTHONPATH": f"{self.state}:{SESSION_SOURCE_DIR}"}, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        return result.stdout.splitlines()

    def test_programs_open_again_once(self):
        self.assertEqual(self.end_session(json.dumps(self.programs)), (0, True))
        self.assertEqual(json.loads(self.list.read_text()), self.programs)
        self.assertEqual(self.reopened(), ["darwinism-start-program notes notes --new",
                                           "darwinism-start-program --in /srv terminal terminal"])
        self.assertFalse(self.list.exists())
        self.assertEqual(self.reopened(), [])

    def test_a_broken_list_is_dropped(self):
        self.list.parent.mkdir()
        self.list.write_text("{")
        self.assertEqual(self.reopened(), [])
        self.assertFalse(self.list.exists())


class TestLoginProgram(unittest.TestCase):
    def run_script(self, home, on, entry):
        env = {**os.environ, "XDG_CONFIG_HOME": str(home), "XDG_CONFIG_DIRS": str(home / "system")}
        subprocess.run([sys.executable, SESSION_SOURCE_DIR / "bin" / "darwinism-login-program",
                        "on" if on else "off", str(entry)], env=env, check=True)

    def test_switches_an_entry_on_off_and_on(self):
        with tempfile.TemporaryDirectory() as folder:
            home = Path(folder)
            entry = home / "clock.desktop"
            entry.write_text("[Desktop Entry]\nName=Clock\nExec=clock\nOnlyShowIn=GNOME;\n\n"
                             "[Desktop Action new]\nName=New\nExec=clock --new\n")
            own = home / "autostart" / "clock.desktop"
            self.run_script(home, False, entry)
            self.assertFalse(own.exists())
            self.run_script(home, True, entry)
            self.assertEqual(own.read_text(),
                             "[Desktop Entry]\nName=Clock\nExec=clock\nHidden=false\n\n"
                             "[Desktop Action new]\nName=New\nExec=clock --new\n")
            own.write_text(own.read_text().replace("Exec=clock\n", "Exec=clock --quiet\n", 1))
            self.run_script(home, False, entry)
            self.assertIn("Hidden=true", own.read_text())
            self.run_script(home, True, entry)
            self.assertIn("Hidden=false", own.read_text())
            self.assertIn("Exec=clock --quiet\n", own.read_text())


class TestUncoveredColour(SessionTestCase):
    def test_pushed_desktop_uncovers_the_lists_colour(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        theme = {"animation": {"notification_list": {"kind": "push"}},
                 "notifications": {"list": {"background": {"gradient": ["#000000", "#336699", "#ffffff"]}}}}
        self.assertEqual(make_wayfire_config.uncovered_color_lines(theme),
                         ["background_color = 0.200 0.400 0.600 1.000"])
        theme["notifications"]["list"]["background"] = {"color": "#ff000080"}
        self.assertEqual(make_wayfire_config.uncovered_color_lines(theme),
                         ["background_color = 1.000 0.000 0.000 0.502"])
        # A list that slides in over the desktop uncovers nothing.
        theme["animation"]["notification_list"]["kind"] = "slide"
        self.assertEqual(make_wayfire_config.uncovered_color_lines(theme), [])


class TestScreenScale(SessionTestCase):
    def test_the_panels_own_density_decides_the_auto_scale(self):
        # As on macOS, a dense panel keeps its 2x UI across the modes, so
        # changing the mode never flips the scale under a running program.
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        panel = {"eDP-1": {"width": 2560, "dpi": 227.0}}
        with unittest.mock.patch.object(make_wayfire_config, "connected_screens", return_value=panel):
            native = make_wayfire_config.display_sections({})
            stretched = make_wayfire_config.display_sections(
                {"display": {"screens": {"eDP-1": {"mode": "1280x800@60000"}}}})
            explicit = make_wayfire_config.display_sections(
                {"display": {"screens": {"eDP-1": {"mode": "1280x800@60000", "scale": 1}}}})
        self.assertIn("scale = 2", native[0])
        self.assertIn("scale = 2", stretched[0])
        self.assertIn("scale = 1", explicit[0])
        ordinary = {"DP-1": {"width": 1920, "dpi": 96.0}}
        with unittest.mock.patch.object(make_wayfire_config, "connected_screens", return_value=ordinary):
            small_mode = make_wayfire_config.display_sections(
                {"display": {"screens": {"DP-1": {"mode": "1280x800@60000"}}}})
        self.assertIn("scale = 1", small_mode[0])

    def test_a_size_the_screen_does_not_list_gets_its_timings(self):
        # Wayfire sets only a listed size on a real screen; any other is
        # added to the list from a modeline, here as `cvt -r 1920 1200 120`.
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        panel = {"eDP-1": {"width": 2560, "dpi": 227.0, "sizes": {"2560x1600"}}}

        def written(mode):
            with unittest.mock.patch.object(make_wayfire_config, "connected_screens", return_value=panel):
                return make_wayfire_config.display_sections({"display": {"screens": {"eDP-1": {"mode": mode}}}})[0]

        self.assertIn("custom_mode = 317.00 1920 1968 2000 2080 1200 1203 1209 1271 +hsync -vsync",
                      written("1920x1200@120000"))
        self.assertFalse(any(line.startswith("custom_mode") for line in written("2560x1600@120000")))


    def test_an_unplaced_screen_keeps_where_it_is(self):
        # With several screens, rewriting the config keeps the running
        # arrangement; the config's own position still wins.
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        screens = {"DP-1": {"width": 2560, "height": 1440, "dpi": 93.0},
                   "HDMI-A-1": {"width": 1920, "height": 1080, "dpi": 96.0}}
        current = {"DP-1": {"position": "0,0", "width": 2560}, "HDMI-A-1": {"position": "2560,300", "width": 1920}}
        with unittest.mock.patch.object(make_wayfire_config, "connected_screens", return_value=screens), \
                unittest.mock.patch.object(make_wayfire_config, "screen_positions", return_value=current):
            kept = make_wayfire_config.display_sections({})
            placed = make_wayfire_config.display_sections(
                {"display": {"screens": {"HDMI-A-1": {"position": "0,1440"}}}})
            # DP-1 at scale 2 is half as wide, and HDMI-A-1 would stand off by itself.
            rescaled = make_wayfire_config.display_sections({"display": {"screens": {"DP-1": {"scale": 2}}}})
        self.assertIn("position = 2560,300", kept[1])
        self.assertIn("position = 0,1440", placed[1])
        self.assertEqual(1, sum(line.startswith("position") for line in placed[1]))
        self.assertFalse(any(line.startswith("position") for section in rescaled for line in section))

    def test_placed_screens_touch_again_after_a_change_of_size(self):
        # DP-1 at scale 2 is half as wide: HDMI-A-1, placed beside it at its
        # old width, is moved back to its edge instead of standing apart.
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        screens = {"DP-1": {"width": 2560, "height": 1440, "dpi": 93.0},
                   "HDMI-A-1": {"width": 1920, "height": 1080, "dpi": 96.0}}
        placed = {"DP-1": {"position": "0,0"}, "HDMI-A-1": {"position": "2560,0"}}
        with unittest.mock.patch.object(make_wayfire_config, "connected_screens", return_value=screens), \
                unittest.mock.patch.object(make_wayfire_config, "screen_positions", return_value={}):
            same = make_wayfire_config.display_sections({"display": {"screens": placed}})
            placed["DP-1"]["scale"] = 2
            rescaled = make_wayfire_config.display_sections({"display": {"screens": placed}})
        self.assertIn("position = 2560,0", same[1])
        self.assertIn("position = 0,0", rescaled[0])
        self.assertIn("position = 1280,0", rescaled[1])


class TestRefreshDesktops(SessionTestCase):
    def test_an_imported_desktop_is_brought_up_to_date(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import refresh_desktops
        finally:
            del sys.path[:2]
        folder = Path(self.folder.name)
        looks = folder / "looks"
        (looks / "lion").mkdir(parents=True)
        (looks / "lion" / "look.toml").write_text('desktops = ["lion", "lion-dark"]\n')
        (looks / "lion" / "lion.toml").write_text('theme = "lion"\nnew_word = "Zoom"\n')
        (looks / "lion" / "lion-dark.toml").write_text('theme = "lion-dark"\n')
        (looks / "other").mkdir()
        (looks / "other" / "look.toml").write_text('desktops = ["other"]\n')
        (looks / "other" / "other.toml").write_text('theme = "other"\n')
        configs = folder / "configs"
        configs.mkdir()
        # Imported before records were kept, and up to date: one stale, one not.
        (configs / "lion.toml").write_text('theme = "lion"\n')
        (configs / "lion-dark.toml").write_text('theme = "lion-dark"\n')

        self.assertEqual(refresh_desktops.refresh(looks, configs), ["lion"])
        self.assertIn("new_word", (configs / "lion.toml").read_text())
        # Without a record it may have been changed by hand, so it is kept.
        self.assertEqual((configs / "lion.toml.before-update").read_text(), 'theme = "lion"\n')
        # A look never imported is not added.
        self.assertFalse((configs / "other.toml").exists())

        # Next time, a copy as it was installed is replaced without a spare.
        (configs / "lion.toml.before-update").unlink()
        (looks / "lion" / "lion.toml").write_text('theme = "lion"\nnewer_word = "Zoom"\n')
        self.assertEqual(refresh_desktops.refresh(looks, configs), ["lion"])
        self.assertFalse((configs / "lion.toml.before-update").exists())
        self.assertEqual(refresh_desktops.refresh(looks, configs), [])


class TestSeaLionUpdates(unittest.TestCase):
    """Sea Lion's updates.toml carries tables to themes imported before they
    existed: the App Store's and the menus' fade. Each is a copy of what an
    import writes, so it must stay the same as make_theme's, and Sea Lion
    Dark's App Store table must have the same keys."""

    def setUp(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import make_theme
        self.make_theme = make_theme
        with open(LOOKS_DIR / "sea-lion" / "updates.toml", "rb") as file:
            self.updates = {update["revision"]: update for update in tomllib.load(file)["update"]}

    def brought_up_to_date(self, table):
        """The table as the updates for every theme leave it where it was missing."""
        values = {}
        for _, update in sorted(self.updates.items()):
            if "themes" in update:
                continue
            for correction in update.get("corrections", []):
                if correction["table"] == table and values.get(correction["key"]) == correction["was"]:
                    values[correction["key"]] = correction["now"]
            values = update.get("settings", {}).get(table, {}) | values
        return values

    def test_the_light_table_is_the_imports(self):
        made = tomllib.loads(self.make_theme.APP_STORE_TABLE + self.make_theme.APP_STORE_STAND_INS)
        self.assertEqual(self.updates[2]["themes"], ["sea-lion"])
        # The Updates page's buttons came later.
        given = self.updates[2]["settings"]["app_store"] | self.updates[39]["settings"]["app_store"]
        # So did the one slope of its bar. What an update corrects was there.
        for correction in self.updates[82]["corrections"]:
            if correction["table"] == "app_store":
                self.assertEqual(given[correction["key"]], correction["was"])
                given[correction["key"]] = correction["now"]
        self.assertEqual(given, made["app_store"])

    def test_the_dark_table_has_the_same_keys(self):
        self.assertEqual(self.updates[3]["themes"], ["sea-lion-dark"])
        self.assertEqual(self.updates[3]["settings"]["app_store"].keys(), self.updates[2]["settings"]["app_store"].keys())
        self.assertEqual(self.updates[3]["settings"]["fonts"], self.updates[2]["settings"]["fonts"])

    def test_older_themes_get_the_imports_menu_fade(self):
        made = tomllib.loads(self.make_theme.MENU_CLOSE_TABLE)
        self.assertNotIn("themes", self.updates[5])
        self.assertEqual(self.brought_up_to_date("animation.menu_close"), made["animation"]["menu_close"])

    def test_older_themes_get_the_imports_dashboard(self):
        made = tomllib.loads(self.make_theme.DASHBOARD_TABLE)["dashboard"]
        # The pictures come with a new import only.
        pictures = {"grid", "exit_arrow"}
        self.assertEqual(self.brought_up_to_date("dashboard.ripple"), made.pop("ripple"))
        self.assertEqual(self.brought_up_to_date("dashboard"),
                         {key: value for key, value in made.items() if key not in pictures})

    def test_the_widgets_pictures_are_taken_from_the_installer(self):
        """Patterns carry no checksum, so a list written anew once lost them."""
        import installer_image
        taken = installer_image.needed_files(LOOKS_DIR / "sea-lion")
        widgets = taken["AdditionalEssentials"]
        kinds = {"Calculator", "Calendar", "Contacts", "Dictionary", "ESPN", "Flight Tracker", "Movies", "Ski Report",
                 "Stickies", "Stocks", "Tile Game", "Translation", "Unit Converter", "Weather", "Web Clip", "World Clock"}
        for kind in kinds:
            with self.subTest(widget=kind):
                self.assertIn(f"Library/Widgets/{kind}.wdgt/Icon.icns", widgets)
                folder = "img" if kind in ("Flight Tracker", "Movies", "Stocks") else "Images"
                self.assertEqual(widgets.get(f"Library/Widgets/{kind}.wdgt/{folder}/*.png"), "*")
        for part in ("button", "ibutton"):
            self.assertIn(f"System/Library/WidgetResources/{part}/*.png", taken["Essentials"])
        listed = {path for files in taken.values() for path in files}
        self.assertEqual(set(self.make_theme.WIDGET_FONT_FILES) - listed, set())

    def test_a_list_written_anew_keeps_its_patterns(self):
        import contextlib
        import io
        from unittest import mock

        import import_theme
        looks = {"some": {"folder": LOOKS_DIR / "sea-lion"}}
        printed = io.StringIO()
        with (mock.patch.object(import_theme, "read_looks", return_value=looks),
              mock.patch.object(import_theme, "identify", return_value="some"),
              mock.patch.object(import_theme.installer_image, "find_installer", return_value=(None, None)),
              mock.patch.object(import_theme, "unpack", return_value=LOOKS_DIR / "nothing"),
              mock.patch.object(import_theme.installer_image, "needed_files",
                                return_value={"Essentials": {"a/*.png": "*", "a/gone.png": "00"}}),
              contextlib.redirect_stdout(printed)):
            import_theme.fingerprint(Path("source"), Path("work"))
        self.assertEqual(printed.getvalue(), "Essentials\t*\ta/*.png\n")

    def test_older_light_themes_get_the_imports_panel_edge(self):
        self.assertEqual(self.updates[8]["themes"], ["sea-lion"])
        [correction] = self.updates[8]["corrections"]
        self.assertEqual((correction["table"], correction["key"]), ("panel", "separator"))
        later = [one for one in self.updates[48]["corrections"]
                 if (one["table"], one["key"]) == ("panel", "separator")]
        self.assertEqual([one["was"] for one in later], [correction["now"]])
        self.assertEqual(later[0]["now"], [self.make_theme.PANEL_EDGE])

    def test_the_shells_pictures_are_taken_from_the_installer(self):
        """An import fails on a picture that needed-files.txt leaves out."""
        import installer_image
        taken = {path for files in installer_image.needed_files(LOOKS_DIR / "sea-lion").values()
                 for path in files}
        make_theme = self.make_theme
        wanted = {f"{make_theme.NOTIFICATION_PICTURES_DIR}/{name}"
                  for name, _ in make_theme.NOTIFICATION_LIST_PICTURES.values()}
        wanted |= {source for source in make_theme.STATUS_PICTURES.values() if isinstance(source, str)}
        wanted.add(f"{make_theme.DOCK_RESOURCES}/stackitemshadow.png")
        self.assertEqual(wanted - taken, set())

    def test_older_themes_get_the_procedural_tab_well(self):
        """Revision 17 hands the About window's tab_well_* colours to themes
        imported before them; they are a copy of what an import writes."""
        self.assertNotIn("themes", self.updates[17])
        self.assertEqual(self.updates[17]["settings"]["about"], self.make_theme.ABOUT_TAB_WELL)


def session_program(name):
    """A Python program of src/session/bin as a module."""
    path = SESSION_SOURCE_DIR / "bin" / name
    loader = importlib.machinery.SourceFileLoader(name.replace("-", "_"), str(path))
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
    dont_write = sys.dont_write_bytecode
    sys.dont_write_bytecode = True
    try:
        loader.exec_module(module)
    finally:
        sys.dont_write_bytecode = dont_write
    return module


class TestWifiDetails(unittest.TestCase):
    """darwinism-wifi, for the Wi-Fi menu opened with Option."""

    def setUp(self):
        self.wifi = session_program("darwinism-wifi")

    def test_the_network_in_use(self):
        networks = ("  :11\\:22\\:33\\:44\\:55\\:66:1:2412 MHz:WPA2\n"
                    "*:AA\\:BB\\:CC\\:DD\\:EE\\:FF:36:5180 MHz:WPA1 WPA2\n")
        link = ("Connected to aa:bb:cc:dd:ee:ff (on wlan0)\n\tsignal: -52 dBm\n"
                "\trx bitrate: 780.0 MBit/s VHT-MCS 8 80MHz\n\ttx bitrate: 866.7 MBit/s VHT-MCS 9 80MHz\n")
        self.assertEqual(self.wifi.details(networks, link), {
            "bssid": "aa:bb:cc:dd:ee:ff", "channel": 36, "band": "5 GHz", "security": "WPA/WPA2 Personal",
            "phy": "802.11ac", "rssi": -52, "rate": 867, "mcs": 9})

    def test_without_a_network_or_iw(self):
        self.assertEqual(self.wifi.details("", ""), {})
        self.assertEqual(self.wifi.details("*:AA:6:2437 MHz:\n", ""),
                         {"bssid": "aa", "channel": 6, "band": "2.4 GHz", "security": "None"})

    def test_security(self):
        self.assertEqual(self.wifi.security_name("WPA2 802.1X"), "WPA2 Enterprise")
        self.assertEqual(self.wifi.security_name("WEP"), "WEP")

    def test_the_password_stays_out_of_the_command(self):
        with unittest.mock.patch.object(self.wifi.subprocess, "run") as run:
            run.return_value.returncode = 0
            self.assertEqual(self.wifi.create("wlan0", "Desk", "secret password"), 0)
        self.assertNotIn("secret", str([call.args for call in run.call_args_list]))
        self.assertIn("secret password", run.call_args.kwargs["input"])


class TestDiscDrives(unittest.TestCase):
    """darwinism-disc-drives, for the menu bar's Eject menu."""

    def setUp(self):
        self.program = session_program("darwinism-disc-drives")
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.program.BLOCK_DEVICES = self.root / "block"
        self.program.UDEV_DATA = self.root / "udev"
        self.program.BLOCK_DEVICES.mkdir()
        self.program.UDEV_DATA.mkdir()

    def add_drive(self, name, bus, number, label=None):
        real = self.root / "devices" / bus / name
        (real / "device").mkdir(parents=True)
        (real / "device/vendor").write_text("ACME    \n")
        (real / "device/model").write_text("DVD  RW \n")
        (real / "dev").write_text(f"11:{number}\n")
        (self.program.BLOCK_DEVICES / name).symlink_to(real)
        if label is not None:
            (self.program.UDEV_DATA / f"b11:{number}").write_text(f"E:ID_CDROM=1\nE:ID_FS_LABEL_ENC={label}\n")

    def test_no_drives(self):
        self.assertEqual(self.program.drives(), [])

    def test_drives_and_the_disc_in_one(self):
        self.add_drive("sr1", "usb2", 1)
        self.add_drive("sr0", "ata1", 0, "Summer\\x202013")
        answers = {"/dev/sr0": ("disc", 3), "/dev/sr1": ("empty", 0)}
        with unittest.mock.patch.object(self.program, "ask", side_effect=answers.get):
            first, second = self.program.drives()
        self.assertEqual(first, {"device": "/dev/sr0", "name": "ACME DVD RW", "external": False, "state": "disc",
                                 "volume": "Summer 2013", "can_open": True, "can_close": True})
        self.assertEqual((second["external"], second["volume"], second["can_open"]), (True, "", False))

    def test_what_the_actions_run(self):
        for action, command in (("open", ["eject", "/dev/sr0"]), ("eject", ["eject", "/dev/sr0"]),
                                ("close", ["eject", "-t", "/dev/sr0"])):
            with unittest.mock.patch.object(self.program.os, "execvp") as run:
                self.program.main([action, "/dev/sr0"])
            run.assert_called_once_with("eject", command)


class TestSeaLionMusic(unittest.TestCase):
    """Bandstand's [music] table names pictures make_music_pictures cuts from
    iTunes' resource files, which the import must take from the installer;
    Sea Lion Dark writes ProKit's under the same names."""

    def setUp(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import installer_image
        import make_dark_theme
        import make_theme
        self.installer_image = installer_image
        self.make_dark_theme = make_dark_theme
        self.make_theme = make_theme

    def pictures_named(self, table):
        names = set()
        for value in table.values():
            if isinstance(value, dict):
                names |= self.pictures_named(value)
            elif isinstance(value, str) and value.startswith("images/music/"):
                names.add(value.removeprefix("images/music/").removesuffix(".png"))
        return names

    def test_every_named_picture_is_cut(self):
        music = tomllib.loads(self.make_theme.MUSIC_TABLE)["music"]
        self.assertLessEqual(self.pictures_named(music), set(self.make_theme.MUSIC_PICTURES))

    def test_itunes_files_are_taken_and_read_by_position(self):
        taken = self.installer_image.needed_files(LOOKS_DIR / "sea-lion")["Essentials"]
        for name in self.make_theme.ITUNES_NORMAL_FILES + self.make_theme.ITUNES_DOUBLE_FILES:
            path = f"{self.make_theme.ITUNES_RESOURCES}/{name}.rsrc"
            with self.subTest(path=path):
                self.assertIn(path, taken)
                self.assertIn(path, self.installer_image.DECODED_BY_POSITION)

    def test_the_dark_pictures_have_light_names(self):
        dark = self.make_dark_theme
        written = {name + suffix for name in dark.MUSIC_GLYPHS for suffix in dark.MUSIC_GLYPH_STATES}
        written |= set(dark.MUSIC_PICTURES) - set(dark.MUSIC_DARK_ONLY)
        # the -inactive glyphs are the dark theme's own addition
        self.assertLessEqual({name for name in written if not name.endswith("-inactive")},
                             set(self.make_theme.MUSIC_PICTURES))


class TestEnlarge(unittest.TestCase):
    """enlarge.py: the @2x pictures a look's own source does not have."""

    def setUp(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import enlarge
        from PIL import Image
        self.enlarge, self.image = enlarge, Image

    def test_halved_again_it_is_nearly_the_picture_it_came_from(self):
        picture = self.image.new("RGBA", (12, 8), (0, 0, 0, 0))
        picture.paste((40, 90, 200, 255), (3, 2, 9, 6))
        larger = self.enlarge.doubled(picture)
        self.assertEqual(larger.size, (24, 16))

        def error(candidate):
            halved = candidate.resize(picture.size, self.image.BOX).getchannel("A").tobytes()
            return sum(abs(held - wanted) for held, wanted in zip(halved, picture.getchannel("A").tobytes(), strict=True))

        self.assertLess(error(larger), error(picture.resize((24, 16), self.image.BICUBIC)) / 2)

    def test_a_texture_still_joins_itself(self):
        stripes = self.image.new("RGBA", (4, 4), (255, 255, 255, 255))
        stripes.paste((200, 200, 200, 255), (0, 2, 4, 4))
        larger = self.enlarge.doubled(stripes, repeating=True)
        column = [larger.getpixel((3, y))[0] for y in range(8)]
        # Mirrored about the middle of each stripe, also across the edge.
        self.assertEqual(column[:4], column[:4][::-1])
        self.assertEqual(column[4:], column[4:][::-1])

    def test_a_real_double_size_picture_is_kept(self):
        with tempfile.TemporaryDirectory() as folder:
            self.image.new("RGBA", (4, 4)).save(Path(folder) / "a.png")
            self.image.new("RGBA", (4, 4)).save(Path(folder) / "b.png")
            self.image.new("RGBA", (8, 8), (1, 2, 3, 255)).save(Path(folder) / "a@2x.png")
            subprocess.run([sys.executable, str(LOOKS_DIR.parent / "enlarge.py"), folder], check=True, capture_output=True)
            self.assertEqual(sorted(path.name for path in Path(folder).iterdir()),
                             ["a.png", "a@2x.png", "b.png", "b@2x.png"])
            with self.image.open(Path(folder) / "a@2x.png") as kept:
                self.assertEqual(kept.getpixel((0, 0)), (1, 2, 3, 255))


class TestSeaLionIcons(unittest.TestCase):
    """make_icons.py reads only what the import takes from the installer, so
    every icon it names must be in needed-files.txt."""

    def setUp(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import installer_image
        import make_icons
        self.make_icons = make_icons
        self.taken = {path for files in installer_image.needed_files(LOOKS_DIR / "sea-lion").values()
                      for path in files}

    def test_every_source_is_taken(self):
        icons = self.make_icons
        sources = [source for _, source in [*icons.ICONS.values(), *icons.SIDE_BAR_ICONS.values()]]
        for source in sources + icons.BUNDLES:
            with self.subTest(source=source):
                if source.endswith(".icns"):
                    self.assertIn(source if "/" in source else f"{icons.SYSTEM_ICONS}/{source}", self.taken)
                else:
                    # The icon's file name is in the Info.plist, which only the installer has.
                    self.assertIn(f"{source}/Contents/Info.plist", self.taken)
                    resources = f"{source}/Contents/Resources/"
                    self.assertTrue(any(path.startswith(resources) and path.endswith(".icns") for path in self.taken))


class TestThemeUpdates(unittest.TestCase):
    """The Theme Installer's updates.py: what imported themes get at login,
    and when a new import is offered."""

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.folder)
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import updates
        self.updates = updates
        self.look = self.folder / "looks" / "lion"
        self.look.mkdir(parents=True)
        (self.look / "look.toml").write_text('themes = ["lion"]\n')
        self.themes = self.folder / "themes"
        (self.themes / "lion").mkdir(parents=True)

    def write_updates(self, text):
        (self.look / "updates.toml").write_text(text)

    def theme_text(self):
        return (self.themes / "lion" / "theme.toml").read_text()

    def test_settings_and_corrections_are_applied_once(self):
        self.write_updates('[[update]]\nrevision = 1\n'
                           '[update.settings."dock.grid"]\nshare = 0.8\n'
                           '[update.settings.fan]\nmost = 8\n'
                           '[[update.corrections]]\ntable = "dock.grid"\nkey = "width"\nwas = 96\nnow = 100\n')
        # From before revisions were kept; a comment after a header, too.
        (self.themes / "lion" / "theme.toml").write_text(
            '# made by hand\n[theme]\nname = "Lion"\n\n[dock.grid]  # the grid\nwidth = 96\n')

        self.assertEqual(self.updates.refresh(self.folder / "looks", self.themes), ["lion"])
        theme = tomllib.loads(self.theme_text())
        self.assertEqual(theme["dock"]["grid"], {"share": 0.8, "width": 100})
        self.assertEqual(theme["fan"], {"most": 8})
        self.assertEqual(theme["theme"]["updated_to"], 1)
        self.assertTrue(self.theme_text().startswith("# made by hand\n"))

        # What the user changes afterwards stays, even back to the old value.
        edited = self.theme_text().replace("width = 100", "width = 96").replace("share = 0.8\n", "")
        (self.themes / "lion" / "theme.toml").write_text(edited)
        self.assertEqual(self.updates.refresh(self.folder / "looks", self.themes), [])
        self.assertEqual(self.theme_text(), edited)

    def test_an_update_can_be_for_some_themes_only(self):
        (self.look / "look.toml").write_text('themes = ["lion", "lion-dark"]\n')
        (self.themes / "lion-dark").mkdir()
        self.write_updates('[[update]]\nrevision = 1\nthemes = ["lion"]\n[update.settings.window]\ncolor = "#ffffff"\n'
                           '[[update]]\nrevision = 2\nthemes = ["lion-dark"]\n[update.settings.window]\ncolor = "#202020"\n')
        for name in ("lion", "lion-dark"):
            (self.themes / name / "theme.toml").write_text('[theme]\nname = "Lion"\n')

        self.assertEqual(sorted(self.updates.refresh(self.folder / "looks", self.themes)), ["lion", "lion-dark"])
        light = tomllib.loads(self.theme_text())
        dark = tomllib.loads((self.themes / "lion-dark" / "theme.toml").read_text())
        self.assertEqual((light["window"]["color"], light["theme"]["updated_to"]), ("#ffffff", 2))
        self.assertEqual((dark["window"]["color"], dark["theme"]["updated_to"]), ("#202020", 2))

    def test_a_table_written_inline_is_left_alone(self):
        self.write_updates('[[update]]\nrevision = 1\n[update.settings."dock.grid"]\nshare = 0.8\n')
        old = '[theme]\nname = "Lion"\n[dock]\ngrid = { width = 96 }\n'
        (self.themes / "lion" / "theme.toml").write_text(old)
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(self.updates.refresh(self.folder / "looks", self.themes), [])
        self.assertEqual(self.theme_text(), old)

    def test_later_holds_until_an_update_brings_more(self):
        os.environ["XDG_CONFIG_HOME"] = str(self.folder / "config")
        self.addCleanup(os.environ.pop, "XDG_CONFIG_HOME")
        look = {"themes": ["lion"], "folder": self.look}
        (self.themes / "lion" / "theme.toml").write_text('[theme]\nname = "Lion"\n')
        self.write_updates('[[update]]\nrevision = 1\nimport_brings = ["An icon."]\n')
        self.assertTrue(self.updates.offers_import("lion", look, self.themes))

        self.updates.put_off({"lion": 1})
        self.assertFalse(self.updates.offers_import("lion", look, self.themes))
        # An update with settings only does not bring the offer back.
        self.write_updates('[[update]]\nrevision = 1\nimport_brings = ["An icon."]\n'
                           '[[update]]\nrevision = 2\n[update.settings.fan]\nmost = 8\n')
        self.assertFalse(self.updates.offers_import("lion", look, self.themes))
        # One that brings something new does.
        self.write_updates('[[update]]\nrevision = 1\nimport_brings = ["An icon."]\n'
                           '[[update]]\nrevision = 2\nimport_brings = ["A button."]\n')
        self.assertTrue(self.updates.offers_import("lion", look, self.themes))


class TestPointerSettings(SessionTestCase):
    def test_speed_and_acceleration_reach_the_compositor(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        lines = make_wayfire_config.input_section(
            {"input": {"mouse_speed": -0.5, "mouse_acceleration": False, "touchpad_acceleration": True}}, {})
        self.assertIn("mouse_cursor_speed = -0.5", lines)
        self.assertIn("mouse_accel_profile = flat", lines)
        self.assertIn("touchpad_accel_profile = adaptive", lines)
        self.assertFalse(any(line.startswith("touchpad_cursor_speed") for line in lines))
        more = make_wayfire_config.input_section({"input": {"mouse_scroll_speed": 2.5, "left_handed": True}}, {})
        self.assertIn("mouse_scroll_speed = 2.5", more)
        self.assertIn("left_handed_mode = true", more)
        with self.assertRaises(SystemExit):
            make_wayfire_config.input_section({"input": {"mouse_speed": 2}}, {})


class TestGtkSettingsFile(SessionTestCase):
    def test_x11_gtk_programs_get_the_font_and_pointer(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_app_theme
        finally:
            del sys.path[:2]
        theme = {"controls": {}, "fonts": {"interface": {"family": "Lucida Grande", "size": 13}},
                 "cursors": {"theme": "Aqua", "size": 32}}
        make_app_theme.write_gtk_settings(theme, self.home)
        written = (self.home / "xdg" / "gtk-3.0" / "settings.ini").read_text().splitlines()
        self.assertIn("gtk-font-name=Lucida Grande 9.75", written)
        self.assertIn("gtk-cursor-theme-name=Aqua", written)
        self.assertIn("gtk-cursor-theme-size=32", written)

    def test_scroll_bars_stay_in_view_while_a_mouse_is_connected(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_app_theme
        finally:
            del sys.path[:2]
        mouse = 'N: Name="A mouse"\nH: Handlers=event4 mouse1 \nB: EV=17\n'
        touchpad = 'N: Name="A touchpad"\nH: Handlers=event5 mouse2 \nB: EV=b\n'
        keyboard = 'N: Name="Keys"\nH: Handlers=sysrq kbd event1 \nB: EV=120017\n'
        self.assertTrue(make_app_theme.lists_mouse(touchpad + mouse))
        self.assertFalse(make_app_theme.lists_mouse(touchpad + keyboard))

    def test_gtk_csd_window_buttons_and_scaled_syntax(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_app_theme
        finally:
            del sys.path[:2]
        theme = {
            "controls": {"window_color": "#ededed", "text_color": "#000000"},
            "window": {
                "buttons": {
                    "size": [16, 16],
                    "spacing": 4,
                    "hover_together": True,
                    "close": {"normal": {"image": "images/close-normal.png"},
                              "hover": {"image": "images/close-hover.png"}},
                }
            },
        }
        for version in ("gtk-3.0", "gtk-4.0"):
            css, _ = make_app_theme.gtk_css(theme, self.home, version)
            with self.subTest(version=version):
                self.assertNotIn("!important", css)
                self.assertNotIn("image-set(", css)
                self.assertIn('-gtk-scaled(url("assets/close-normal.png")', css)
                self.assertIn("min-width: 16px;", css)
                if version == "gtk-4.0":
                    self.assertIn("border-spacing: 4px;", css)
                    self.assertIn("windowcontrols:hover > button.image-button.close", css)
                else:
                    self.assertIn("margin: 0 2px;", css)
                    self.assertIn("headerbar button.titlebutton.close:not(.appmenu)", css)


class TestGameSettings(SessionTestCase):
    def setUp(self):
        super().setUp()
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        self.make = make_wayfire_config

    def test_variable_refresh_rate_per_screen(self):
        screens = {"DP-1": {"vrr": "always"}, "DP-2": {"vrr": "games"}, "HDMI-A-1": {}}
        config = {"display": {"screens": screens}}
        with unittest.mock.patch.object(self.make, "connected_screens", return_value={}):
            sections = {section[0]: section for section in self.make.display_sections(config)}
        self.assertIn("vrr = true", sections["[output:DP-1]"])
        self.assertNotIn("vrr = true", sections["[output:DP-2]"])
        self.assertNotIn("vrr = true", sections["[output:HDMI-A-1]"])
        self.assertEqual(self.make.game_vrr_section(config), (["[game-vrr]", "screens = DP-2"], ["game-vrr"]))
        self.assertEqual(self.make.game_vrr_section({}), (None, []))
        with self.assertRaises(SystemExit):
            self.make.game_vrr_section({"display": {"screens": {"DP-1": {"vrr": "sometimes"}}}})

    def test_screens_can_show_the_same_picture(self):
        screens = {name: {"width": 1920, "height": 1080, "dpi": None, "sizes": {"1920x1080"}}
                   for name in ("DP-1", "HDMI-A-1")}

        def sections(display):
            with unittest.mock.patch.object(self.make, "connected_screens", return_value=screens), \
                    unittest.mock.patch.object(self.make, "screen_modes", return_value={}):
                return {section[0]: section for section in self.make.display_sections({"display": display})}

        mirrored = sections({"mirror_displays": True, "main_screen": "HDMI-A-1"})
        self.assertEqual(mirrored["[output:DP-1]"], ["[output:DP-1]", "mode = mirror HDMI-A-1"])
        self.assertFalse(any("mirror" in line for line in mirrored["[output:HDMI-A-1]"]))
        self.assertFalse(any("mirror" in line for section in sections({}).values() for line in section))
        # Without a chosen main screen the first is shown; one alone mirrors nothing.
        self.assertEqual(self.make.mirror_source({"mirror_displays": True}, ["DP-1", "HDMI-A-1"]), "DP-1")
        self.assertIsNone(self.make.mirror_source({"mirror_displays": True}, ["DP-1"]))

    def test_color_profile_per_screen(self):
        with tempfile.TemporaryDirectory() as directory:
            profile = Path(directory, "Screen #1.icc")
            profile.write_bytes(b"profile")
            config = {"display": {"screens": {"DP-1": {"profile": str(profile)},
                                              "DP-2": {"profile": directory + "/gone.icc"}}}}
            with unittest.mock.patch.object(self.make, "connected_screens", return_value={}):
                sections = self.make.display_sections(config)
        named = {section[0]: section for section in sections}
        self.assertIn(f"icc_profile = {directory}/Screen \\#1.icc", named["[output:DP-1]"])
        self.assertFalse(any("icc_profile" in line for line in named["[output:DP-2]"]))
        self.assertEqual(self.make.color_plugins(sections), ["vk-color-management"])
        self.assertEqual(self.make.color_plugins([["[output:DP-1]", "scale = 1"]]), [])

    def test_screens_can_be_turned_off(self):
        config = {"display": {"screens": {"HDMI-A-1": {"enabled": False}}}}
        self.assertEqual(self.make.screens_off(config, ["eDP-1", "HDMI-A-1"]), {"HDMI-A-1"})
        # One screen always stays on.
        self.assertEqual(self.make.screens_off(config, ["HDMI-A-1"]), set())
        lid = {"power": {"lid_turns_off_screen": True}}
        with unittest.mock.patch.object(self.make, "lid_is_closed", return_value=True):
            self.assertEqual(self.make.screens_off(lid, ["eDP-1", "HDMI-A-1"]), {"eDP-1"})
            self.assertEqual(self.make.screens_off(lid, ["eDP-1"]), set())
            # Shut lid, external turned off by hand: the external one stays off.
            both = {**lid, **config}
            self.assertEqual(self.make.screens_off(both, ["eDP-1", "HDMI-A-1"]), {"HDMI-A-1"})
        with unittest.mock.patch.object(self.make, "lid_is_closed", return_value=False):
            self.assertEqual(self.make.screens_off(lid, ["eDP-1", "HDMI-A-1"]), set())
        screens = {"eDP-1": {"width": 1920, "height": 1080, "dpi": None, "sizes": {"1920x1080"}},
                   "HDMI-A-1": {"width": 1920, "height": 1080, "dpi": None, "sizes": {"1920x1080"}}}
        with unittest.mock.patch.object(self.make, "connected_screens", return_value=screens):
            sections = {section[0]: section for section in self.make.display_sections(config)}
        self.assertEqual(sections["[output:HDMI-A-1]"], ["[output:HDMI-A-1]", "mode = off"])
        self.assertNotIn("mode = off", sections["[output:eDP-1]"])
        # While the compositor shows only eDP-1 (HDMI-A-1 turned off), turning
        # HDMI-A-1 on again writes it on; a connector the compositor never
        # shows (a nested session's host screen) is no screen of ours.
        shown = {"eDP-1": {"width": 1920, "height": 1080}}
        with unittest.mock.patch.object(self.make, "connected_screens", return_value=screens), \
                unittest.mock.patch.object(self.make, "screen_modes", return_value=shown):
            on_again = {section[0]: section for section in self.make.display_sections({})}
            hidden_host = self.make.display_sections({"display": {"screens": {"eDP-1": {"enabled": False}}}})
        self.assertNotIn("mode = off", on_again["[output:HDMI-A-1]"])
        # eDP-1 is the only one shown, so it stays on.
        self.assertNotIn(["[output:eDP-1]", "mode = off"], hidden_host)

    def test_quit_can_close_the_whole_program(self):
        config = {"shortcuts": {"close_window": "<super> KEY_Q"}, "window": {"quit_closes_app": True}}
        self.assertEqual(self.make.with_quit_closing_app(config)["shortcuts"],
                         {"quit_app": "<super> KEY_Q", "close_window": ""})
        # Wayfire's own close key ("<super> KEY_Q | <alt> KEY_F4") must not come back.
        keys = self.make.compositor_key_sections(self.make.with_quit_closing_app(config))
        self.assertIn("close_top_view = none", keys["core"])
        own_key = {"shortcuts": {"close_window": "KEY_W", "quit_app": "KEY_Q"}, "window": {"quit_closes_app": True}}
        self.assertEqual(self.make.with_quit_closing_app(own_key)["shortcuts"], own_key["shortcuts"])
        off = {"shortcuts": {"close_window": "<super> KEY_Q"}}
        self.assertEqual(self.make.with_quit_closing_app(off)["shortcuts"], off["shortcuts"])
        command = self.make.shortcut_section(self.make.with_quit_closing_app(config), {})
        self.assertIn("binding_quit_app = <super> KEY_Q", command)

    def test_shake_sensitivity(self):
        self.assertEqual(self.make.shake_to_find_section({}), ["[shake-to-find]", "sensitivity = 3"])
        self.assertEqual(self.make.shake_to_find_section({"input": {"shake_sensitivity": 5}})[1], "sensitivity = 5")
        with self.assertRaises(SystemExit):
            self.make.shake_to_find_section({"input": {"shake_sensitivity": 9}})

    def test_x11_primary_and_middle_click_paste(self):
        self.assertEqual(self.make.x11_windows_section({}),
                         ["[x11-windows]", "games = true", "moves_need_button = true"])
        self.assertEqual(self.make.x11_windows_section({"window": {"borderless_full_screen": False}})[1],
                         "games = false")
        self.assertEqual(self.make.x11_windows_section({"window": {"x11_moves_need_button": False}})[2],
                         "moves_need_button = false")
        self.assertEqual(self.make.x11_settings_section({}),
                         ["[x11-settings]", "primary_screen = true", "dpi = false"])
        sharp = {"display": {"x11_primary": False, "sharp_x11": True}}
        self.assertEqual(self.make.x11_settings_section(sharp),
                         ["[x11-settings]", "primary_screen = false", "dpi = true"])
        self.assertIn("force_xwayland_scaling = true", self.make.workarounds_section(sharp))
        self.assertIn("force_xwayland_scaling = false", self.make.workarounds_section({}))
        self.assertIn("disable_primary_selection = false", self.make.workarounds_section({}))
        self.assertIn("disable_primary_selection = true",
                      self.make.workarounds_section({"input": {"middle_click_paste": False}}))
        with self.assertRaises(SystemExit):
            self.make.workarounds_section({"input": {"middle_click_paste": "no"}})

    def test_shake_to_find_loads_its_plugin_only_when_asked(self):
        self.assertEqual(self.make.shake_to_find_plugins({}), [])
        self.assertEqual(self.make.shake_to_find_plugins({"input": {"shake_to_find": True}}), ["shake-to-find"])
        with self.assertRaises(SystemExit):
            self.make.shake_to_find_plugins({"input": {"shake_to_find": "yes"}})


class TestGameKeys(SessionTestCase):
    def test_bare_function_keys_are_let_through_but_not_full_screens(self):
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
        finally:
            del sys.path[:2]
        section = make_wayfire_config.game_keys_section({
            "shortcuts": {
                "window_overview": "KEY_F3 | KEY_SCALE | <ctrl> KEY_UP",
                "show_desktop": "<super> KEY_F11",
                "app_grid": "KEY_F4",
                "fullscreen_window": "KEY_F11",
                "lock": "",
            },
            "commands": {"terminal": {"key": "KEY_F12", "run": ["foot"]}, "gone": None},
        })
        self.assertEqual(section, ["[game-keys]", "keys = KEY_F3 KEY_F4 KEY_F12",
                                   "programs = steam_app_* Minecraft*", "all_x11 = false",
                                   "full_screen = all"])
        own = make_wayfire_config.game_keys_section({"game_keys": {"games": ["osu!"], "all_x11": True}})
        self.assertEqual(own[2:], ["programs = osu!", "all_x11 = true", "full_screen = all"])
        apart = make_wayfire_config.game_keys_section({"game_keys": {"full_screen": "x11"}})
        self.assertEqual(apart[-1], "full_screen = x11")
        with self.assertRaises(SystemExit):
            make_wayfire_config.game_keys_section({"game_keys": {"games": "steam_app_*"}})


class TestShellBlur(SessionTestCase):
    def setUp(self):
        super().setUp()
        sys.path[:0] = [self.folder.name, str(SESSION_SOURCE_DIR)]
        try:
            import make_wayfire_config
            self.generator = make_wayfire_config
        finally:
            del sys.path[:2]

    # The menu bar's translucency checkbox, and the Desktop pane's blur
    # checkboxes (blur.menu_bar and blur.dock_shelf).
    SWITCHED_ON = {"panel": {"translucent_menu_bar": True}}
    WANTED = {"menu_bar": True, "dock_shelf": True}

    def matcher(self, config, theme=None):
        section, plugins = self.generator.blur_section(config, theme or {})
        self.assertEqual(plugins, ["blur"] if section else [])
        return next((line for line in section if line.startswith("blur_by_default")), "")

    def test_blur_is_opt_in_and_targets_only_selected_shell_surfaces(self):
        self.assertEqual(self.generator.blur_section({}, {}), ([], []))
        for enabled, expected in (({"panel": True}, ['desktop-panel']),
                                  ({"dock": True}, ['darwinism-dock']),
                                  ({"panel": True, "dock": True}, ['desktop-panel', 'darwinism-dock'])):
            with self.subTest(enabled=enabled):
                section, plugins = self.generator.blur_section(
                    {"blur": {**enabled, **self.WANTED}, **self.SWITCHED_ON}, {})
                self.assertEqual(plugins, ["blur"])
                matcher = next(line for line in section if line.startswith("blur_by_default"))
                self.assertEqual(matcher, "blur_by_default = " + " | ".join(f'app_id is "{name}"' for name in expected))
                self.assertNotIn("toplevel", matcher)
                self.assertIn("toggle = none", section)
        self.assertEqual(self.generator.blur_section(
            {"blur": {"panel": False, **self.WANTED}, **self.SWITCHED_ON}, {"blur": {"panel": True}}), ([], []))

    def test_older_imports_blur_nothing_until_a_checkbox_is_on(self):
        # Sea Lion imports before 0.5.8 wrote panel = true and dock = true.
        older = {"blur": {"panel": True, "dock": True}}
        self.assertEqual(self.generator.blur_section(older, {}), ([], []))
        self.assertEqual(self.generator.blur_section({**older, **self.SWITCHED_ON}, {}), ([], []))

    def test_opaque_menu_bar_does_not_disable_dock_blur(self):
        matcher = self.matcher({"blur": {"panel": True, "dock": True, **self.WANTED},
                                "panel": {"translucent_menu_bar": False}})
        self.assertEqual(matcher, 'blur_by_default = app_id is "darwinism-dock"')

    def test_menu_bar_blur_is_independent_and_optional(self):
        for translucent, blurred, expected in ((True, False, False), (True, True, True),
                                                (False, True, False), (False, False, False)):
            with self.subTest(translucent=translucent, blurred=blurred):
                matcher = self.matcher({"panel": {"translucent_menu_bar": translucent},
                                        "blur": {"panel": True, "dock": True,
                                                 "menu_bar": blurred, "dock_shelf": True}})
                self.assertEqual('desktop-panel' in matcher, expected)
                self.assertIn('darwinism-dock', matcher)

    def test_dock_blur_is_its_own_checkbox(self):
        for wanted, expected in ((False, False), (True, True)):
            with self.subTest(wanted=wanted):
                matcher = self.matcher({"blur": {"dock": True, "dock_shelf": wanted}})
                self.assertEqual('darwinism-dock' in matcher, expected)

    def test_reflective_shelf_gets_dock_blur(self):
        config = {"dock": {"window_reflections": True}, "blur": {"dock": True, "dock_shelf": True}}
        lines, _ = self.generator.blur_section(config, {})
        self.assertIn('blur_by_default = app_id is "darwinism-dock-shelf"', lines)

    def test_strength_values_are_validated(self):
        for key, value in (("method", "bad"), ("iterations", -1), ("iterations", 2.5),
                           ("degrade", 0), ("saturation", 4), ("offset", float("nan"))):
            with self.subTest(key=key, value=value), self.assertRaises(SystemExit):
                self.generator.blur_section({"blur": {"panel": True, key: value, **self.WANTED}, **self.SWITCHED_ON}, {})

    def test_overlay_blur_is_opt_in(self):
        self.assertEqual(self.generator.blur_section({}, {"blur": {"overlays": False}}), ([], []))
        lines, plugins = self.generator.blur_section({}, {"blur": {"overlays": True}})
        self.assertEqual(plugins, ["blur"])
        matcher = next(line for line in lines if line.startswith("blur_by_default"))
        for surface in ("desktop-menu", "desktop-search", "desktop-volume-display",
                        "desktop-notifications", "desktop-banner", "desktop-folder",
                        "desktop-program-switcher"):
            self.assertIn(f'app_id is "{surface}"', matcher)

    def test_mojave_blur_avoids_full_res_passes(self):
        mojave_blur = tomllib.loads((LOOKS_DIR / "mojave" / "mojave.toml").read_text())["blur"]
        self.assertGreaterEqual(mojave_blur["degrade"], 2)
        self.assertLessEqual(mojave_blur["iterations"], 4)

    def test_folder_overlay_does_not_blur_kept_made_fullscreen_surface(self):
        qml_dir = SESSION_SOURCE_DIR.parent / "shell"
        folder_overlay = (qml_dir / "FolderOverlay.qml").read_text()
        ns_pos = folder_overlay.index('WlrLayershell.namespace: "desktop-folder"')
        kept_pos = folder_overlay.index("keptMade")
        # The root full-screen window keeps keptMade; desktop-folder must live on gridWindow below it.
        self.assertLess(kept_pos, ns_pos)
        grid_block = folder_overlay[ns_pos:folder_overlay.index("mask:", ns_pos)]
        self.assertIn('visible: overlay.showing && overlay.view === "grid"', grid_block)
        self.assertNotIn("keptMade", grid_block)


class TestKdeColours(SessionTestCase):
    def test_kvantum_color_converts_rrggbbaa_to_qt_order(self):
        import make_app_theme
        self.assertEqual(make_app_theme.kvantum_color("#323232ff"), "#323232")
        self.assertEqual(make_app_theme.kvantum_color("#ffffff19"), "#19ffffff")
        self.assertEqual(make_app_theme.kvantum_color("#0a84ff"), "#0a84ff")

    def test_windows_without_a_menu_bar_get_the_window_colour(self):
        # Kvantum paints them with [Dialog]'s picture, a grey gradient in some stock themes; others have no [Dialog].
        for base in ("KvFlatLight", "KvMojaveLight"):
            if not Path("/usr/share/Kvantum", base).is_dir():
                self.skipTest("Kvantum is not installed")
            theme = self.home / base
            shutil.copytree(THEMES_DIR / "plain", theme)
            text = (theme / "theme.toml").read_text()
            (theme / "theme.toml").write_text(text.replace('"KvFlatLight"', f'"{base}"'))
            output = self.home / f"{base}-out"
            self.run_script("make_app_theme.py", theme, output)
            settings = configparser.RawConfigParser(strict=False)
            settings.read(output / "share/themes/DesktopTheme/Kvantum/DesktopTheme.kvconfig")
            for section in ("Window", "Dialog"):
                self.assertEqual(settings[section]["interior"], "false")
                self.assertNotIn("interior.element", settings[section])

    def test_default_scheme_is_the_themes(self):
        # A KDE program set to "Default" takes Breeze's scheme by its file
        # name; the session's own copy of that name must hold the theme's.
        output = self.home / "app-theme"
        self.run_script("make_app_theme.py", THEMES_DIR / "plain", output)
        schemes = output / "share" / "color-schemes"

        def colours(path):
            scheme = configparser.ConfigParser(interpolation=None, strict=False)
            scheme.optionxform = str
            scheme.read(path)
            return {name: dict(scheme[name]) for name in scheme.sections() if name.startswith("Colors:")}

        theme = colours(schemes / "DesktopTheme.colors")
        self.assertIn("Colors:View", theme)
        for name in ("BreezeLight", "BreezeDark"):
            with self.subTest(scheme=name):
                self.assertEqual(colours(schemes / f"{name}.colors"), theme)

    def test_the_picked_icon_theme_is_locked_over_plasmas(self):
        # Unlocked, a Plasma user's ~/.config/kdeglobals wins and KDE programs
        # alone show Plasma's icons.
        icons = self.home / "data-dir" / "icons" / "Papirus"
        icons.mkdir(parents=True)
        (icons / "index.theme").write_text("[Icon Theme]\nName=Papirus\n")
        self.environment["XDG_DATA_DIRS"] = str(self.home / "data-dir")
        output = self.home / "app-theme"
        self.run_script("make_app_theme.py", THEMES_DIR / "plain", output, "--icon-theme", "Papirus")
        written = (output / "xdg" / "kdeglobals").read_text().splitlines()
        self.assertEqual(written[:2], ["[Icons][$i]", "Theme=Papirus"])
        self.assertIn("gtk-icon-theme-name=Papirus",
                      (output / "xdg" / "gtk-3.0" / "settings.ini").read_text().splitlines())


class TestTellCompositor(unittest.TestCase):
    """tell_compositor.py: a changed settings file, over the control socket."""

    def changes(self, before, now):
        script = textwrap.dedent("""
            import json, sys
            sys.path.insert(0, sys.argv[1])
            from tell_compositor import changes, read_settings
            print(json.dumps(changes(read_settings(sys.argv[2]), read_settings(sys.argv[3]))))
        """)
        with tempfile.TemporaryDirectory() as folder:
            files = [Path(folder) / "before.ini", Path(folder) / "now.ini"]
            for file, text in zip(files, (before, now)):
                file.write_text(text)
            return json.loads(subprocess.run([sys.executable, "-c", script, str(SESSION_SOURCE_DIR), *map(str, files)],
                                             check=True, capture_output=True, text=True).stdout)

    def test_only_what_changed_is_told(self):
        self.assertEqual(self.changes("[move]\nsnap = true\nsize = 3\n[keys]\nleft = A\n",
                                      "[move]\nsnap = false\nsize = 3\n[output:X]\nscale = 2\n"),
                         {"move/snap": "false", "keys/left": None})

    def test_shortcuts_are_told_as_one_list(self):
        lock = "binding_lock = L\ncommand_lock = run lock = now\n"
        self.assertEqual(self.changes("[command]\n" + lock + "binding_grid = G\ncommand_grid = grid\n",
                                      "[command]\n" + lock),
                         {"command/bindings": {"lock": {"command": "run lock = now", "binding": "L"}}})


class TestLogGuard(unittest.TestCase):
    """The shell's log keeps repeated lines short, and a shell stuck saying
    one line over and over is ended so keep-running starts it again."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.log = Path(self.folder.name) / "login.log"
        self.pid_file = Path(self.folder.name) / "shell.pid"

    def guard(self, text):
        subprocess.run([sys.executable, SESSION_SOURCE_DIR / "log_guard.py", self.log, self.pid_file],
                       input=text.encode(), check=True, timeout=30)
        return self.log.read_text()

    def test_repeated_lines_are_counted(self):
        log = self.guard("starting\n" + "same\n" * 4 + "done\n")
        self.assertEqual(log, "starting\nsame\nlog_guard: the line above came 3 more times\ndone\n")

    def test_count_comes_at_the_end_too(self):
        log = self.guard("same\n" * 3)
        self.assertEqual(log, "same\nlog_guard: the line above came 2 more times\n")

    def start_fake_shell(self):
        # A stand-in shell whose process name (/proc/<pid>/comm) is "qs". Do
        # not copy `sleep`: Ubuntu 26.04 ships multi-call uutils coreutils,
        # which rejects argv[0] == "qs".
        shell_program = Path(self.folder.name) / "qs"
        shell_program.write_text(f"#!{sys.executable}\nimport time\ntime.sleep(60)\n")
        shell_program.chmod(0o755)
        shell = subprocess.Popen([shell_program])
        self.addCleanup(shell.kill)
        return shell

    def test_stuck_shell_is_ended(self):
        shell = self.start_fake_shell()
        self.pid_file.write_text(f"{shell.pid}\n")
        log = self.guard("Invalid socket 285\n" * 6000)
        self.assertEqual(shell.wait(timeout=10), -15)
        self.assertIn("seems stuck; starting it again", log)
        self.assertLess(len(log), 1000)

    def test_stuck_shell_saying_two_things_is_ended(self):
        shell = self.start_fake_shell()
        self.pid_file.write_text(f"{shell.pid}\n")
        log = self.guard("Invalid socket 285\nInvalid socket 286\n" * 3000)
        self.assertEqual(shell.wait(timeout=10), -15)
        self.assertIn("seems stuck; starting it again", log)

    def test_other_program_is_left_alone(self):
        other = subprocess.Popen(["sleep", "60"])
        self.addCleanup(other.kill)
        self.pid_file.write_text(f"{other.pid}\n")
        self.guard("Invalid socket 285\n" * 6000)
        self.assertIsNone(other.poll())



class TestStartProgram(unittest.TestCase):
    """bin/darwinism-start-program, which starts programs as their own services."""

    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.script = SESSION_SOURCE_DIR / "bin" / "darwinism-start-program"

    def tearDown(self):
        self.folder.cleanup()

    def run_it(self, note, *arguments):
        settings = Path(self.folder.name) / "shell.json"
        settings.write_text(json.dumps({"config": {"session": {"note_program_ends": note}}}))
        return subprocess.run([sys.executable, str(self.script), *arguments], capture_output=True, text=True,
                              env={**os.environ, "DESKTOP_SHELL_SETTINGS": str(settings)})

    def test_switched_off_it_runs_the_program_itself(self):
        result = self.run_it(False, "echo", "echo", "started")
        self.assertEqual((result.returncode, result.stdout), (0, "started\n"))

    def test_it_starts_in_the_entrys_folder(self):
        result = self.run_it(False, "--in", self.folder.name, "pwd", "pwd")
        self.assertEqual(result.stdout.strip(), str(Path(self.folder.name).resolve()))

    def test_ids_are_escaped_for_unit_names(self):
        loader = importlib.machinery.SourceFileLoader("start_program", str(self.script))
        module = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader))
        loader.exec_module(module)
        self.assertEqual(module.unit_part("org.kde.dolphin"), "org.kde.dolphin")
        self.assertEqual(module.unit_part("google-chrome"), "google\\x2dchrome")
        self.assertEqual(module.how_long(7500), "2 h 5 min")
        self.assertEqual(module.exec_word('my$app "50%" \\'), '"my$$app \\"50%%\\" \\\\"')


class TestMojaveTheme(SessionTestCase):
    """macOS 10.14 Mojave theme generation, archive decoders, and schema checks."""

    def test_apple_lzfse_decodes_raw_and_lzvn(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import apple_lzfse

        payload = b"Mojave-CoreUI-Test"
        # bvx- uncompressed block (magic, raw_size u32, raw_bytes, bvx$)
        raw_stream = b"bvx-" + len(payload).to_bytes(4, "little") + payload + b"bvx$"
        self.assertEqual(apple_lzfse.decode(raw_stream), payload)

        # bvxn LZVN block: sml_l literals (0xE1..0xEF), lrg_m repeat match (0xF0 + len-16), and sml_m (0xF1..0xFF).
        # Build "AppleMojave!AAAA" + 20x 'A' using sml_l + sml_d(dist=1, len=4) + lrg_m(len=16) + eos
        short = b"AppleMojave!"
        lzvn_body = bytes([0xE0 | len(short)]) + short + b"\x48\x01A" + b"\xf0\x00" + b"\x06"
        expected = short + (b"A" * (1 + 4 + 16))
        lzvn_stream = b"bvxn" + len(expected).to_bytes(4, "little") + len(lzvn_body).to_bytes(4, "little") + lzvn_body + b"bvx$"
        self.assertEqual(apple_lzfse.decode(lzvn_stream), expected)

    def test_pbzx_streaming_mixed_chunks(self):
        import io
        import lzma

        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import installer_image

        part1 = b"chunk-one-xz-" * 20
        part2 = b"chunk-two-raw-" * 10
        comp1 = lzma.compress(part1)
        pbzx_bytes = (
            b"pbzx"
            + (0).to_bytes(8, "big")
            + (0).to_bytes(8, "big") + len(comp1).to_bytes(8, "big") + comp1
            + (0).to_bytes(8, "big") + len(part2).to_bytes(8, "big") + part2
            + (0).to_bytes(8, "big") + (0).to_bytes(8, "big")
        )
        src = io.BytesIO(pbzx_bytes)
        first = src.read(64)
        out = io.BytesIO()

        class SilentReport:
            def fraction(self, _value):
                pass

        installer_image._stream_pbzx(first, src, out, len(pbzx_bytes), SilentReport())
        self.assertEqual(out.getvalue(), part1 + part2)

    def test_identify_distinguishes_sea_lion_and_mojave(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import import_theme
        import installer_image

        listings = {
            # A disc for PCs and Macs: the Mac's volume is one file in its list.
            "disc.iso": [
                installer_image.Member("Boot Camp/setup.exe", 1),
                installer_image.Member("Mac_OS_X.hfs", 6000, installer_image.HYBRID_DISC_TYPE),
            ],
            "mavericks.dmg": [
                installer_image.Member("BaseSystem.dmg", 10),
                installer_image.Member("Packages/Essentials.pkg", 20),
            ],
            "mojave-esd.dmg": [
                installer_image.Member("Packages/Core.pkg", 30),
            ],
            "Install-Mojave.iso": [
                installer_image.Member("Install macOS Mojave.app/Contents/SharedSupport/InstallESD.dmg", 40),
            ],
            "not-macos.iso": [
                installer_image.Member("README.txt", 5),
            ],
        }

        def fake_list(path):
            return listings[Path(path).name]

        dummy_dir = Path(self.folder.name) / "imgs"
        dummy_dir.mkdir(exist_ok=True)
        for name in listings:
            (dummy_dir / name).write_bytes(b"stub")

        self.assertEqual(import_theme.identify(dummy_dir / "mavericks.dmg", list_image=fake_list), "sea-lion")
        self.assertEqual(import_theme.identify(dummy_dir / "mojave-esd.dmg", list_image=fake_list), "mojave")
        self.assertEqual(import_theme.identify(dummy_dir / "Install-Mojave.iso", list_image=fake_list), "mojave")
        self.assertEqual(import_theme.identify(dummy_dir / "disc.iso", list_image=fake_list), "snow-leopard")
        with self.assertRaises(installer_image.InstallerProblem):
            import_theme.identify(dummy_dir / "not-macos.iso", list_image=fake_list)

    def test_every_looks_recipe_can_be_carried_out(self):
        for look_file in sorted(LOOKS_DIR.glob("*/look.toml")):
            look = tomllib.loads(look_file.read_text())
            needed = [line.split("\t")[2] for line in (look_file.parent / "needed-files.txt").read_text().splitlines()
                      if line.count("\t") == 2]
            for step in look["decode"] + look["make"]:
                self.assertTrue(any((folder / step["tool"]).is_file() for folder in (look_file.parent, LOOKS_DIR.parent)),
                                step["tool"])
            for step in look["decode"]:
                self.assertTrue(any(fnmatch.fnmatch(step["file"], pattern) for pattern in needed), step["file"])
            self.assertLessEqual({step["stage"] for step in look["make"]},
                                 {"theme", "icons", "cursors", "sounds", "dark", "double-size"})

    def test_a_look_can_bring_its_own_tool(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        self.addCleanup(sys.path.remove, str(LOOKS_DIR.parent))
        import import_theme

        class Silent:
            def __getattr__(self, name):
                return lambda *arguments, **named: None

        base = Path(self.folder.name) / "own"
        for name in ("look", "root", "work", "themes"):
            (base / name).mkdir(parents=True)
        (base / "root/art.bin").write_text("art")
        # It finds the shared tools, and its own come first.
        (base / "look/make_theme.py").write_text(
            "import sys, installer_image, pathlib\npathlib.Path(sys.argv[2]).write_text(sys.argv[1] + sys.argv[3])\n")
        step = {"what": "x", "tool": "make_theme.py"}
        look = {"name": "Own", "source": "a disc", "folder": base / "look", "must_have": [["none", "art.bin"]],
                "decode": [{**step, "file": "missing.bin", "into": "{work}/a", "optional": True}],
                "make": [{**step, "stage": "theme", "arguments": ["--flag", "{themes}/own", "{work}"]}]}
        import_theme.run_steps(look, base / "root", base / "work", base / "themes", Silent())
        self.assertEqual((base / "themes/own").read_text(), "--flag" + str(base / "work"))
        with self.assertRaises(import_theme.InstallerProblem):
            import_theme.run_steps({**look, "must_have": [["none"]]}, base / "root", base / "work", base / "themes", Silent())

    def test_generated_mojave_themes_pass_check_theme(self):
        from PIL import Image

        work = Path(self.folder.name) / "mojave-work"
        root = work / "root"
        (root / "Library/Desktop Pictures").mkdir(parents=True)
        (root / "System/Library/Fonts").mkdir(parents=True)
        (root / "System/Library/Sounds").mkdir(parents=True)
        (root / "System/Library/CoreServices/CoreTypes.bundle/Contents/Resources").mkdir(parents=True)

        # Synthetic wallpaper + alert sound (only testing theme generator output + schema)
        Image.new("RGB", (64, 36), (180, 200, 220)).save(root / "Library/Desktop Pictures/Mojave.jpg")
        Image.new("RGBA", (12, 12), (255, 95, 87, 255)).save(
            root / "System/Library/CoreServices/CoreTypes.bundle/Contents/Resources/TrashIcon.png"
        )
        for car_dir in ("system-appearance", "dark-appearance"):
            d = work / "artwork" / car_dir / "assets"
            d.mkdir(parents=True)
            Image.new("RGBA", (12, 12), (255, 95, 87, 255)).save(d / "close.png")
            (work / "artwork" / car_dir / "index.json").write_text(json.dumps([{
                "name": "close", "source_name": "titlebar_close",
                "width": 12, "height": 12, "scale": 1,
                "theme_state": 0, "theme_presentation_state": 0,
                "file": "assets/close.png",
            }]))
            (work / "artwork" / car_dir / "colors.json").write_text(json.dumps({
                "controlAccentColor": "#0a60ff",
                "windowBackgroundColor": "#ececec" if car_dir == "system-appearance" else "#323232",
            }))

        light_out = Path(self.folder.name) / "themes" / "mojave"
        dark_out = Path(self.folder.name) / "themes" / "mojave-dark"
        backend = LOOKS_DIR.parent
        subprocess.run([sys.executable, str(backend / "make_mojave_theme.py"), str(work), str(light_out),
                        "--variant", "light"], check=True)
        subprocess.run([sys.executable, str(backend / "make_mojave_theme.py"), str(work), str(dark_out),
                        "--variant", "dark", "--light-theme", str(light_out)], check=True)

        for out in (light_out, dark_out):
            with self.subTest(theme=out.name):
                check = self.run_script("check_theme.py", out, may_fail=True)
                self.assertEqual((check.returncode, check.stdout, check.stderr), (0, "", ""))

        light_cfg = tomllib.loads((light_out / "theme.toml").read_text())
        dark_cfg = tomllib.loads((dark_out / "theme.toml").read_text())
        self.assertEqual(light_cfg["animation"]["notification_list"]["kind"], "slide")
        self.assertEqual(dark_cfg["animation"]["notification_list"]["kind"], "slide")
        self.assertEqual(light_cfg["dock"]["shelf"]["shape"], "box")
        self.assertEqual(dark_cfg["dock"]["shelf"]["shape"], "box")
        self.assertTrue(light_cfg["dock"]["shelf"]["flat_bottom"])
        for cfg in (light_cfg, dark_cfg):
            self.assertEqual(cfg["search"]["placement"], "centered")
            self.assertEqual(cfg["search"]["headings"], "above")
            self.assertEqual(cfg["search"]["header_background"], {"color": "#00000000"})
            self.assertEqual(cfg["search"]["box"]["corner_radius"], 12)
        self.assertEqual(light_cfg["dock"]["shelf"]["background"]["radius"], 5)
        for cfg in (light_cfg, dark_cfg):
            self.assertIsInstance(cfg["dock"]["base"], list)
            self.assertIsInstance(cfg["dock"]["end_padding"], list)
            self.assertIsInstance(cfg["dock"]["magnification_ramp_ms"], list)
            self.assertLessEqual(cfg["dock"]["magnification_reach"], 10)
        self.assertEqual(light_cfg["controls"]["kvantum_base"], "KvMojaveLight")
        self.assertEqual(dark_cfg["controls"]["kvantum_base"], "KvMojave")
        self.assertTrue(dark_cfg["controls"]["dark"])
        self.assertEqual(light_cfg["controls"]["tool_button"]["slice"], [5, 5, 5, 5])
        for cfg in (light_cfg, dark_cfg):
            self.assertRegex(cfg["controls"]["window_color"], r"^#[0-9a-f]{6}$")
            self.assertRegex(cfg["controls"]["text_color"], r"^#[0-9a-f]{6}$")
            self.assertRegex(cfg["controls"]["highlight_color"], r"^#[0-9a-f]{6}$")
            self.assertRegex(cfg["settings"]["overview"]["stripe"], r"^#[0-9a-f]{6}$")
            for line_c in cfg["settings"]["overview"]["line_colors"]:
                self.assertRegex(line_c, r"^#[0-9a-f]{6}$")
            ov = cfg["window_overview"]
            self.assertEqual(ov["stage_scale"], 1.0)
            self.assertEqual(ov["stage_top_share"], 0.0)
            self.assertGreater(ov["stage_blur"], 0)
            self.assertIn("stage_veil", ov)
            self.assertIn("background", ov["strip"])
            self.assertIs(ov["close_button"], False)
            self.assertEqual(ov["selection"]["border"]["color"], "#2e8bf7eb")
            self.assertEqual(ov["selection_reach"], 4)
            self.assertEqual(ov["hover_label"]["background"]["radius"], 5)
            self.assertEqual(cfg["notifications"]["banner"]["heights"], [52, 58, 70])
            self.assertEqual(cfg["panel"]["height"], 22)
            self.assertEqual(len(cfg["panel"]["separator"]), 1)
            self.assertNotEqual(cfg["window"]["frame"]["rim"][0][1:7], "ffffff")
            self.assertEqual(cfg["dock"]["end_padding"], [0.0, 4])
            self.assertEqual(cfg["dock"]["base"], [0.0, 6])
            self.assertEqual(cfg["dock"]["headroom"], 1)
            self.assertEqual(cfg["volume_display"]["segments"]["width"], 9)
            self.assertIn("track_color", cfg["volume_display"]["segments"])
            self.assertEqual(cfg["lock"]["backdrop_veil"], {"color": "#00000000"})
            self.assertEqual(cfg["lock"]["box"]["fill"], {"color": "#00000000"})
            self.assertEqual(cfg["dock"]["shelf"]["height_above_base"], [1.0, 2])
            self.assertEqual(cfg["dock"]["indicator"]["center_height"], 3)

        # Look desktop configs validate via mojave.toml + mojave-dark.toml
        look_mojave = tomllib.loads((LOOKS_DIR / "mojave" / "mojave.toml").read_text())
        look_dark = tomllib.loads((LOOKS_DIR / "mojave" / "mojave-dark.toml").read_text())
        look_sealion = tomllib.loads((LOOKS_DIR / "sea-lion" / "sea-lion.toml").read_text())
        self.assertEqual(look_mojave["theme"], "mojave")
        self.assertEqual(look_dark["based_on"], "mojave")
        self.assertEqual(look_dark["theme"], "mojave-dark")
        self.assertIs(look_mojave["window_overview"]["show_group_icons"], False)
        self.assertIsNot(look_sealion["window_overview"].get("show_group_icons"), False)

        # Every control 1x/@2x slice leaves positive middle crop box for make_app_theme.cut_middles.
        for cfg, td in ((light_cfg, light_out), (dark_cfg, dark_out)):
            for sec, img_k, sl_k in (
                ("button", "normal", "slice"),
                ("text_field", "normal", "slice"),
                ("progress_bar", "track", "track_slice"),
                ("tabs", "normal", "slice"),
                ("tabs", "pane", "pane_slice"),
                ("popup_button", "normal", "slice"),
                ("tool_button", "normal", "slice"),
                ("slider", "track", "track_slice"),
            ):
                top, right, bottom, left = cfg["controls"][sec][sl_k]
                p1 = td / cfg["controls"][sec][img_k]
                p2 = p1.parent / f"{p1.stem}@2x{p1.suffix}"
                for d, p in ((1, p1), (2, p2)):
                    with Image.open(p) as im:
                        w, h = im.size
                    self.assertGreater(w - right * d, left * d)
                    self.assertGreater(h - bottom * d, top * d)
                with Image.open(p1) as im1, Image.open(p2) as im2:
                    self.assertEqual(im2.size, (im1.width * 2, im1.height * 2))

            app_out = Path(self.folder.name) / f"app-theme-{td.name}"
            self.run_script("make_app_theme.py", td, app_out)
            self.assertTrue((app_out / "share/themes/DesktopTheme/gtk-3.0/gtk.css").is_file())
            self.assertTrue((app_out / "share/themes/DesktopTheme/gtk-4.0/gtk.css").is_file())
            self.assertTrue((app_out / "xdg/kdeglobals").is_file())
            if Path("/usr/share/Kvantum").is_dir():
                self.assertTrue((app_out / "share/themes/DesktopTheme/Kvantum/DesktopTheme.kvconfig").is_file())

    def test_carfile_unpremultiplies_ga8_grayscale_alpha(self):
        sys.path.insert(0, str(LOOKS_DIR.parent))
        import carfile
        img = carfile.to_picture(bytes([41, 41]), 1, 1, b" 8AG")
        self.assertEqual(img.getpixel((0, 0)), (255, 255, 255, 41))

    def test_cursor_asset_skips_32_byte_bitmap_header_without_breaking_kcgx(self):
        import struct
        from types import SimpleNamespace
        sys.path.insert(0, str(LOOKS_DIR.parent))
        import make_cursors

        class FakeBinary:
            def __init__(self, symbols, buf):
                self.path = Path("CursorAsset")
                self.symbols = symbols
                self._buf = buf

            def bytes_at(self, address, count):
                return bytes(self._buf[address:address + count])

        buf = bytearray(4096)

        # CursorAsset layout: _cursors -> (cid=1, entry_ptr) -> entry -> bmp_ptr -> 32-byte header + pixels
        cursors_addr = 64
        entry_ptr = 128
        bmp_ptr = 256
        struct.pack_into("<QQQQ", buf, cursors_addr, 1, entry_ptr, 0, 0)
        struct.pack_into("<4dQfIQ", buf, entry_ptr, 9.0, 18.0, 4.0, 9.0, 1, 0.0, 0, 1)
        struct.pack_into("<Q", buf, entry_ptr + 56, bmp_ptr)
        struct.pack_into("<QQdd", buf, bmp_ptr, 9, 18, 4.0, 9.0)
        pixels = bytearray(9 * 18 * 4)
        pixels[0:4] = bytes([10, 20, 30, 255])       # (0, 0) BGRA -> RGBA (30, 20, 10, 255)
        pixels[8 * 4:8 * 4 + 4] = bytes([40, 50, 60, 255])  # (8, 0) BGRA -> RGBA (60, 50, 40, 255)
        buf[bmp_ptr + 32:bmp_ptr + 32 + len(pixels)] = pixels

        ca_cursor = make_cursors.core_graphics_cursor(
            FakeBinary([SimpleNamespace(name="_cursors", address=cursors_addr)], buf),
            "IBeam",
        )
        ca_img = ca_cursor["bitmaps"][0][1][0]
        self.assertEqual(ca_img.size, (9, 18))
        self.assertEqual(ca_img.getpixel((0, 0)), (30, 20, 10, 255))
        self.assertEqual(ca_img.getpixel((8, 0)), (60, 50, 40, 255))

        # Sea Lion _kCGXIBeamCursor layout: 8-byte (<II) header + pixels
        cg_ptr = 1280
        cg_bmp_ptr = 1408
        struct.pack_into("<4d", buf, cg_ptr, 9.0, 18.0, 4.0, 9.0)
        struct.pack_into("<IfQ", buf, cg_ptr + 32, 1, 0.0, 1)
        struct.pack_into("<Q", buf, cg_ptr + 48, cg_bmp_ptr)
        struct.pack_into("<II", buf, cg_bmp_ptr, 9, 18)
        cg_pixels = bytearray(9 * 18 * 4)
        cg_pixels[0:4] = bytes([70, 80, 90, 255])
        buf[cg_bmp_ptr + 8:cg_bmp_ptr + 8 + len(cg_pixels)] = cg_pixels

        cg_cursor = make_cursors.core_graphics_cursor(
            FakeBinary([SimpleNamespace(name="_kCGXIBeamCursor", address=cg_ptr)], buf),
            "IBeam",
        )
        cg_img = cg_cursor["bitmaps"][0][1][0]
        self.assertEqual(cg_img.size, (9, 18))
        self.assertEqual(cg_img.getpixel((0, 0)), (90, 80, 70, 255))

    def test_backlight_and_media_keys_bind_to_shell_actions(self):
        sys.path.insert(0, str(SESSION_SOURCE_DIR))
        import make_wayfire_config
        plain = tomllib.loads((CONFIG_DIR / "plain.toml").read_text())
        for action, key in (
            ("brightness_up", "KEY_BRIGHTNESSUP"),
            ("brightness_down", "KEY_BRIGHTNESSDOWN"),
            ("media_play_pause", "KEY_PLAYPAUSE"),
            ("media_next", "KEY_NEXTSONG"),
            ("media_previous", "KEY_PREVIOUSSONG"),
        ):
            self.assertEqual(plain["shortcuts"][action], key)
        lines = make_wayfire_config.shortcut_section(plain, {})
        self.assertIn("repeatable_binding_brightness_up = KEY_BRIGHTNESSUP", lines)
        self.assertIn("repeatable_binding_brightness_down = KEY_BRIGHTNESSDOWN", lines)
        self.assertIn("binding_media_play_pause = KEY_PLAYPAUSE", lines)
        self.assertIn("binding_media_next = KEY_NEXTSONG", lines)
        self.assertIn("binding_media_previous = KEY_PREVIOUSSONG", lines)


def load_tests(loader, tests, pattern):
    """With TEST_PART=2/4, every fourth test from the second on."""
    part, _, parts = os.environ.get("TEST_PART", "1/1").partition("/")
    every = [test for group in tests for test in group]
    return unittest.TestSuite(every[int(part) - 1::int(parts)])


if __name__ == "__main__":
    unittest.main()
