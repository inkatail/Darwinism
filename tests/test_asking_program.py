"""Which program asks for an administrator's password (darwinism-asking-program)."""
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
COMMAND = ROOT / "src/session/bin/darwinism-asking-program"

class AskingProgram(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.processes = Path(folder.name)

    def process(self, pid, parent, start, *arguments):
        folder = self.processes / str(pid)
        folder.mkdir()
        (folder / "cmdline").write_bytes(b"".join(argument.encode() + b"\0" for argument in arguments))
        fields = ["S", str(parent)] + ["0"] * 17 + [str(start)]
        (folder / "stat").write_text(f"{pid} (a (b) c) " + " ".join(fields))

    def answer(self):
        run = subprocess.run([sys.executable, COMMAND], env=os.environ | {"DARWINISM_PROC": str(self.processes)},
                             capture_output=True, text=True, check=True)
        return json.loads(run.stdout)

    def test_nobody_asks(self):
        self.process(1, 0, 1, "init")
        self.assertEqual(self.answer(), {})

    def test_newest_request_and_who_is_behind_it(self):
        self.process(1, 0, 1, "init")
        self.process(10, 1, 5, "/usr/bin/darwinism-finder", "--daemon")
        self.process(11, 10, 6, "/usr/bin/python3", "-u", "/opt/helper")
        self.process(12, 11, 9, "pkexec", "--user", "root", "--disable-internal-agent", "/usr/bin/pacman", "-S", "vim")
        self.process(13, 10, 7, "pkexec", "older")
        self.assertEqual(self.answer(), {"programs": ["helper", "darwinism-finder"],
                                         "command": ["/usr/bin/pacman", "-S", "vim"]})


if __name__ == "__main__":
    unittest.main()
