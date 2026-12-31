"""The reverse engineering tools in dev/, on small files made here."""

import os
import plistlib
import struct
import subprocess
import sys
import tempfile
import tomllib
import types
import unittest
from pathlib import Path

from PIL import Image

DEV = Path(os.environ["DEV_TOOLS_DIR"])


def run(tool, *arguments, workspace="/nonexistent", ida="/nonexistent"):
    return subprocess.run([sys.executable, DEV / tool, *map(str, arguments)], capture_output=True, text=True,
                          env=os.environ | {"DARWINISM_RE_WORKSPACE": str(workspace), "IDA_DIR": str(ida)})


class NibTest(unittest.TestCase):
    def test_menu_shows_keys_and_actions(self):
        """An item points back to its menu; that must not hide the menu."""
        uid = plistlib.UID
        objects = [
            "$null",
            {"$classname": "NSMenu"},
            {"$classname": "NSMenuItem"},
            {"$classname": "NSNibControlConnector"},
            {"$class": uid(1), "NSTitle": "Window", "NSMenuItems": uid(5)},
            {"NS.objects": [uid(6), uid(7)]},
            {"$class": uid(2), "NSTitle": "Minimize", "NSKeyEquiv": "m", "NSKeyEquivModMask": 0x100000,
             "NSMenu": uid(4)},
            {"$class": uid(2), "NSTitle": "", "NSKeyEquiv": "", "NSIsSeparator": True, "NSMenu": uid(4)},
            {"$class": uid(3), "NSSource": uid(6), "NSLabel": "performMiniaturize:"},
        ]
        with tempfile.TemporaryDirectory() as folder:
            nib = Path(folder, "MainMenu.nib")
            nib.write_bytes(plistlib.dumps({"$objects": objects}, fmt=plistlib.FMT_BINARY))
            result = run("re-tool", "nib", nib)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("menu 'Window'", result.stdout)
        self.assertIn("'Minimize' key='m' mask=0x100000 performMiniaturize:", result.stdout)
        self.assertIn("---", result.stdout)


def fake_ida(folder):
    """Enough for what must be refused before IDA starts; it makes nothing."""
    program = Path(folder, "idat")
    program.write_text("#!/bin/sh\nexit 1\n")
    program.chmod(0o755)
    return folder


class AnalyzeTest(unittest.TestCase):
    def test_encrypted_program_is_refused(self):
        """IDA would make a database of noise, and it would look like a real one."""
        header = struct.pack("<8I", 0xFEEDFACF, 0x01000007, 3, 2, 1, 72, 0, 0)
        segment = struct.pack("<2I16s4Q4I", 0x19, 72, b"__TEXT", 0, 0x1000, 0, 0x1000, 7, 5, 0, 0x8)
        thin = header + segment
        fat = struct.pack(">2I5I", 0xCAFEBABE, 1, 0x01000007, 3, 28, len(thin), 0) + thin
        with tempfile.TemporaryDirectory() as folder:
            program = Path(folder, "Locked")
            program.write_bytes(fat)
            result = run("re-tool", "analyze", program, workspace=folder, ida=fake_ida(folder))
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("stored encrypted", result.stdout)

    def test_programs_inside_are_named(self):
        """Disk Utility keeps its tabs in plug-ins; missing them silently hides most of it."""
        program = struct.pack("<8I", 0xFEEDFACF, 0x01000007, 3, 2, 0, 0, 0, 0)
        with tempfile.TemporaryDirectory() as folder:
            contents = Path(folder, "system/Applications/Outer.app/Contents")
            for path in (contents / "MacOS/Outer", contents / "PlugIns/Info.module/Contents/MacOS/Info"):
                path.parent.mkdir(parents=True)
                path.write_bytes(program)
            (contents / "Info.plist").write_bytes(plistlib.dumps({"CFBundleExecutable": "Outer"}))
            Path(folder, "ida").mkdir()
            for label in ("Outer.app", "Outer.app Info.module"):
                Path(folder, "ida", f"{label}.i64").touch()
            alone = run("re-tool", "analyze", "Outer.app", workspace=folder, ida=fake_ida(folder))
            together = run("re-tool", "analyze", "--parts", "Outer.app", workspace=folder, ida=fake_ida(folder))
        self.assertIn("other programs inside, not analyzed without --parts: Info.module", alone.stdout)
        self.assertNotIn("Info.module.i64", alone.stdout)
        self.assertIn("Outer.app Info.module.i64 exists already", together.stdout)

    def test_wrong_name_does_not_stop_the_list(self):
        with tempfile.TemporaryDirectory() as folder:
            result = run("re-tool", "analyze", "None.app", "Neither.app", workspace=folder, ida=fake_ida(folder))
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("None.app", result.stdout)
        self.assertIn("Neither.app", result.stdout)


class ReadingTest(unittest.TestCase):
    def test_strings_files_of_both_formats(self):
        """Half of 10.9.5's are binary; the others are the old text format."""
        with tempfile.TemporaryDirectory() as folder:
            old, new = Path(folder, "old.strings"), Path(folder, "new.strings")
            old.write_text('/* A = "no"; */\n"Save" = "Say \\"yes\\"";\nbare = "2";\n', encoding="utf-16")
            new.write_bytes(plistlib.dumps({"Erase": "Erase…"}, fmt=plistlib.FMT_BINARY))
            result = run("re-tool", "plist", old, new)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("Save: 'Say", result.stdout)
        self.assertIn("bare: '2'", result.stdout)
        self.assertNotIn("'no'", result.stdout)
        self.assertIn("Erase: 'Erase…'", result.stdout)

    def test_text_is_found_with_three_dots(self):
        with tempfile.TemporaryDirectory() as folder:
            for language, text in (("English", "Erase Free Space…"), ("fr", "Effacer")):
                path = Path(folder, f"system/A.app/Contents/Resources/{language}.lproj/L.strings")
                path.parent.mkdir(parents=True)
                path.write_bytes(plistlib.dumps({"KEY": text}))
            result = run("re-tool", "text", "free space...", workspace=folder)
            other = run("re-tool", "text", "Effacer", workspace=folder)
        self.assertIn("KEY", result.stdout, result.stderr)
        self.assertIn("texts: 0", other.stdout)

    def test_nib_from_before_keyed_archives(self):
        """Archive Utility and Keychain Access still have some. By hand: a view
        with a frame and a title, then a reference to the same view."""
        archive = (
            b"\x04\x0btypedstream\x81\x03\xe8"
            b"\x84\x01@" b"\x84\x84\x84\x06NSView\x01\x85"
            b"\x84\x04ffff" b"\x05\x83\x41\x24\x00\x00\x81\x01\x6e\x05"
            b"\x92" b"\x84\x84\x84\x08NSString\x01\x85" b"\x84\x01+\x06Cancel" b"\x86" b"\x86"
            b"\x92\x92"
        )
        with tempfile.TemporaryDirectory() as folder:
            nib = Path(folder, "Old.nib")
            nib.mkdir()
            (nib / "objects.nib").write_bytes(archive)
            result = run("re-tool", "nib", nib)
        self.assertIn("NSView #1 5 10.25 366 5 'Cancel'", result.stdout, result.stderr)
        self.assertIn("NSView #1 (above)", result.stdout)


class ProgramTest(unittest.TestCase):
    """What a port of a program has to cover."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.workspace = Path(folder.name)
        contents = self.workspace / "system/Applications/Pad.app/Contents"
        (contents / "MacOS").mkdir(parents=True)
        (contents / "MacOS/Pad").write_bytes(struct.pack("<8I", 0xFEEDFACF, 0x01000007, 3, 2, 0, 0, 0, 0))
        (contents / "Info.plist").write_bytes(plistlib.dumps({
            "CFBundleExecutable": "Pad", "CFBundleIdentifier": "org.example.Pad",
            "CFBundleDocumentTypes": [{"CFBundleTypeRole": "Editor", "CFBundleTypeName": "Note",
                                       "LSItemContentTypes": ["org.example.note"]}]}))
        uid = plistlib.UID
        objects = [
            "$null", {"$classname": "NSMenu"}, {"$classname": "NSMenuItem"}, {"$classname": "NSWindowTemplate"},
            {"$class": uid(1), "NSTitle": "Main", "NSMenuItems": uid(5)}, {"NS.objects": [uid(6)]},
            {"$class": uid(2), "NSTitle": "Rename", "NSKeyEquiv": "r", "NSKeyEquivModMask": 0x100000, "NSMenu": uid(4)},
            {"$class": uid(3), "NSWindowTitle": "Preferences", "NSWindowRect": "{{10, 20}, {300, 200}}"},
        ]
        for language in ("English", "fr"):
            nib = contents / f"Resources/{language}.lproj/Preferences.nib"
            nib.parent.mkdir(parents=True)
            nib.write_bytes(plistlib.dumps({"$objects": objects}, fmt=plistlib.FMT_BINARY))
        (self.workspace / "ida").mkdir()
        (self.workspace / "ida/Pad.app.c.txt").write_text(
            '// 0x10 -[Pad load]\nx = +[NSUserDefaults standardUserDefaults](a);\n'
            'y = objc_msgSend(x, "boolForKey:",\n  CFSTR("ShowRuler"));\n\n'
            '// 0x20 -[Pad other]\nobjc_msgSend(d, "objectForKey:", CFSTR("NotASetting"));\n\n'
            '// 0x30 -[Pad validateMenuItem:]\nreturn 1;\n')

    def test_inventory_names_everything(self):
        result = run("re-tool", "inventory", "Pad.app", workspace=self.workspace)
        self.assertEqual(result.returncode, 0, result.stderr)
        for wanted in ("Editor: Note (org.example.note)", "'Preferences' 300 x 200", "every control of `Preferences`",
                       "[INFERRED]: ShowRuler\n", "-[Pad validateMenuItem:]", "spec: none"):
            self.assertIn(wanted, result.stdout)
        self.assertNotIn("fr.lproj", result.stdout)

    def test_menus_and_nibs_by_the_program_name(self):
        menus = run("re-tool", "menus", "Pad.app", workspace=self.workspace)
        self.assertIn("'Rename' key='r' mask=0x100000", menus.stdout, menus.stderr)
        self.assertNotIn("window", menus.stdout)
        one = run("re-tool", "nib", "Pad.app/preferences", workspace=self.workspace)
        self.assertIn("window 'Preferences'", one.stdout, one.stderr)
        wrong = run("re-tool", "nib", "Pad.app/Edit", workspace=self.workspace)
        self.assertEqual(wrong.returncode, 1)
        self.assertIn("it has Preferences", wrong.stderr)

    def test_nothing_found_is_told(self):
        """An empty answer must not look like proof that there is none."""
        result = run("re-tool", "text", "no such words", workspace=self.workspace)
        self.assertEqual(result.returncode, 1)
        self.assertIn("nothing found", result.stderr)
        missing = run("re-tool", "decompile", "Pad.app", "load", workspace=self.workspace)
        self.assertIn('analyze "Pad.app"', missing.stderr)

    def test_usage_of_one_command(self):
        result = run("re-tool", "menus", "--help")
        self.assertEqual(result.returncode, 0)
        self.assertEqual(len(result.stdout.splitlines()), 1)
        self.assertEqual(run("re-tool", "menus").returncode, 1)

    def test_pictures_by_word_and_size(self):
        folder = self.workspace / "system/Applications/Pad.app/Contents/Resources"
        Image.new("RGBA", (18, 18), "red").save(folder / "Bold.png")
        Image.new("RGBA", (40, 18), "red").save(folder / "BoldWide.png")
        found = run("re-tool", "art", "--sheet", self.workspace / "sheet.png", "bold", "18x18", workspace=self.workspace)
        self.assertIn("pictures: 1\n", found.stdout, found.stderr)
        self.assertTrue((self.workspace / "sheet.png").is_file())
        inside = run("re-tool", "art", "--sheet", DEV / "sheet.png", "bold", workspace=self.workspace)
        self.assertEqual(inside.returncode, 1)
        self.assertFalse((DEV / "sheet.png").exists())


class CompareAllTest(unittest.TestCase):
    def test_the_list_is_understood(self):
        """Only the screenshots are missing here, which is looked at last."""
        result = run("compare-all")
        self.assertIn("mavericks-screenshots not found", result.stderr)

    def test_every_case_makes_a_driver(self):
        """The sessions hold every case once, and those marked alone share with nobody."""
        tool = types.ModuleType("compare_all")
        tool.__file__ = str(DEV / "compare-all")
        exec((DEV / "compare-all").read_text(), tool.__dict__)
        cases = tomllib.loads((DEV / "comparisons.toml").read_text())
        folders = {"build": "/b", "apps": "/a", "finder": "/f"}
        sessions = tool.sessions_of(cases)
        for group in sessions.values():
            compile(tool.driver_of(group, folders), "driver", "exec")
            if any(case.get("alone") for case in group.values()):
                self.assertEqual(len(group), 1)
        self.assertEqual(sorted(name for group in sessions.values() for name in group), sorted(cases))

    def test_a_misspelled_key_is_refused(self):
        with tempfile.TemporaryDirectory() as folder:
            cases = Path(folder, "cases.toml")
            cases.write_text('[menu]\nreference = "Menu"\nours = [0, 0, 9, 9]\nshel = true\n')
            result = run("compare-all", "--list", cases)
        self.assertIn("unknown shel", result.stderr)


class CompareTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        self.reference = self.picture("reference.png", (10, 10))

    def picture(self, name, corner, side=8):
        picture = Image.new("RGB", (40, 40), "white")
        picture.paste("black", (*corner, corner[0] + side, corner[1] + side))
        picture.save(self.folder / name)
        return self.folder / name

    def test_align_finds_a_shift(self):
        capture = self.picture("capture.png", (12, 11))
        region = "5,5,20,20"
        result = run("compare-images", self.reference, capture, self.folder / "out.png",
                     "--ref", region, "--ours", region, "--align", 3)
        self.assertIn("moved by 2,1 px", result.stdout, result.stderr)
        self.assertIn("mean difference 0.00", result.stdout)

    def test_scales_are_matched(self):
        capture = Image.open(self.reference).resize((80, 80), Image.Resampling.NEAREST)
        capture.save(self.folder / "double.png")
        result = run("compare-images", self.reference, self.folder / "double.png", self.folder / "out.png",
                     "--ref-scale", 1, "--ours-scale", 2)
        self.assertIn("mean difference 0.00", result.stdout, result.stderr)

    def test_never_writes_into_the_repository(self):
        out = DEV / "comparison.png"
        result = run("compare-images", self.reference, self.reference, out)
        self.assertNotEqual(result.returncode, 0)
        self.assertFalse(out.exists())


if __name__ == "__main__":
    unittest.main()
