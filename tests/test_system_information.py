"""Integration checks for the Mavericks System Information report.

The test uses a temporary, minimal shell settings file and Qt's offscreen
platform. It never reads the user's session settings or captures a screen.
"""

import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


BINARY = os.environ["SYSTEM_INFORMATION_BINARY"]

EXPECTED = {
    "Hardware": [
        "Hardware Overview", "ATA", "Audio", "Bluetooth", "Camera", "Card Reader",
        "Diagnostics", "Disc Burning", "Ethernet Cards", "Fibre Channel", "FireWire",
        "Graphics/Displays", "Hardware RAID", "Memory", "PCI Cards", "Parallel SCSI",
        "Power", "Printers", "SAS", "SATA/SATA Express", "SPI", "Storage",
        "Thunderbolt", "USB",
    ],
    "Network": ["Active Services", "Firewall", "Locations", "Volumes", "WWAN", "Wi-Fi"],
    "Software": [
        "System Software Overview", "Accessibility", "Applications", "Components",
        "Developer", "Disabled Software", "Extensions", "Fonts", "Frameworks",
        "Installations", "Logs", "Managed Client", "Preference Panes", "Printer Software",
        "Profiles", "Startup Items", "Sync Services",
    ],
}


class SystemInformationReportTest(unittest.TestCase):
    def test_mavericks_flat_export_and_physical_cores(self):
        with tempfile.TemporaryDirectory() as folder:
            settings = Path(folder) / "shell.json"
            settings.write_text(json.dumps({
                "config": {"system_information": {"name": "System Information", "words": {}}},
                "theme": {},
                "extensions": {},
            }))
            environment = dict(os.environ)
            environment.update({
                "DESKTOP_SHELL_SETTINGS": str(settings),
                "QT_QPA_PLATFORM": "offscreen",
            })
            result = subprocess.run(
                [BINARY, "--text"], env=environment, text=True,
                stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=90,
            )
        self.assertEqual(result.returncode, 0, result.stderr)

        lines = result.stdout.splitlines()
        # SPDocument exports a flat, localized-name-sorted list of reports,
        # not the sidebar tree. Reports with no _items are omitted; their
        # no_info_found text belongs to SPWindowController's GUI text view.
        roots = [line[:-1] for line in lines
                 if line and not line[0].isspace() and line.endswith(":")]
        allowed = set(EXPECTED).union(*(set(parts) for parts in EXPECTED.values()))
        self.assertTrue(set(roots).issubset(allowed), set(roots) - allowed)
        self.assertEqual(roots, sorted(roots))
        self.assertTrue({"Hardware", "Network", "Software"}.issubset(roots))
        self.assertIn("    Hardware Overview:", lines)
        self.assertIn("    Active Services:", lines)
        self.assertIn("    System Software Overview:", lines)

        # On x86, logical CPUs must not be reported as physical cores.
        pairs = set()
        package = None
        core = None
        for line in Path("/proc/cpuinfo").read_text().splitlines():
            if not line.strip():
                package = core = None
            elif line.startswith("physical id"):
                package = line.split(":", 1)[1].strip()
            elif line.startswith("core id"):
                core = line.split(":", 1)[1].strip()
                if package is not None:
                    pairs.add((package, core))
        if pairs:
            match = re.search(r"^      Total Number of Cores: (\d+)$", result.stdout, re.MULTILINE)
            self.assertIsNotNone(match)
            self.assertEqual(int(match.group(1)), len(pairs))


if __name__ == "__main__":
    unittest.main()
