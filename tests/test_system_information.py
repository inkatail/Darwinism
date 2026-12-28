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

    def test_mavericks_wording_regressions(self):
        """Row labels keep the words the 10.9.5 reporters' own strings fix.

        Verified against the installer's reporter bundles: SPHardwareRAIDReporter
        names a RAID set's total groupTotalCapacity = "Capacity" (the "Size" a
        memory module keeps is SPMemoryReporter's dimm_size, a different row),
        and SPUSBReporter names the root hub simulations "USB Bus" (OHCI/UHCI),
        "USB Hi-Speed Bus" (EHCI) and "SuperSpeed USB Bus" (XHCI).
        """
        source_dir = Path(os.environ["SYSTEM_INFORMATION_SOURCE_DIR"])
        report = (source_dir / "report.cpp").read_text()
        session = (source_dir / "session.cpp").read_text()
        main = (source_dir / "main.cpp").read_text()
        plain = (Path(os.environ["CONFIG_SOURCE_DIR"]) / "plain.toml").read_text()

        # The RAID set's capacity row uses the capacity word, not the memory
        # module's "Size" word, and — groupTotalCapacityInBytes being flagged
        # _isByteSize — formats it with the verified NSLocalizedFileSizeDescription
        # (size, 0, 0) algorithm rather than the generic size text.
        self.assertIn('word("capacity", "Capacity"), file_size_description(capacity_bytes, word)', report)
        self.assertNotIn('word("size", "Size"), block_size(array)', report)
        self.assertIn("QString file_size_description(qint64 bytes, const Words& word)", report)
        # SPLogsReporter's byteSize is _isByteSize too: the Logs size row goes
        # through the same verified formatter.
        self.assertIn("file_size_description(qMax<qint64>(about.size(), 0), word)", report)

        # The USB bus names are SPUSBReporter's own root hub names.
        self.assertIn('word("usb_bus", "USB Bus")', report)
        self.assertIn('word("usb_bus_high", "USB Hi-Speed Bus")', report)
        self.assertIn('word("usb_bus_superspeed", "SuperSpeed USB Bus")', report)
        self.assertNotIn("USB Full-Speed Bus", report)
        self.assertNotIn("USB Low-Speed Bus", report)
        self.assertIn('usb_bus = "USB Bus"', plain)
        self.assertIn('usb_bus_superspeed = "SuperSpeed USB Bus"', plain)
        self.assertIn('usb_bus_high = "USB Hi-Speed Bus"', plain)
        self.assertNotIn("usb_bus_full", plain)
        self.assertNotIn("usb_bus_low", plain)

        # The application font keeps the no-hinting preference the desktop's
        # other Aqua programs set for Lucida Grande's metrics.
        self.assertIn("setHintingPreference(QFont::PreferNoHinting)", session)
        self.assertIn("session.applyApplicationFont(application)", main)

        # The cache rows follow SPPlatformReporter's verified selection: the
        # label depends on how many logical processors share the cache, and
        # all four of the reporter's own label strings exist as words.
        self.assertIn("add_cache_row(overview.rows, session, 2)", report)
        self.assertIn("add_cache_row(overview.rows, session, 3)", report)
        self.assertIn('key = "l2_cache_share"', report)
        self.assertIn('key = "l2_cache_core"', report)
        self.assertIn('key = "l3_cache_processor"', report)
        self.assertIn("shared_cpu_list", report)
        self.assertIn('l2_cache = "L2 Cache"', plain)
        self.assertIn('l2_cache_core = "L2 Cache (per Core)"', plain)
        self.assertIn('l2_cache_share = "L2 Cache (per Processor)"', plain)
        self.assertIn('l3_cache_processor = "L3 Cache (per Processor)"', plain)


if __name__ == "__main__":
    unittest.main()
