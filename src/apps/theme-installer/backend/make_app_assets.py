"""Populate <theme_output>/app-assets/ from an unpacked macOS installer root
and the theme's already-generated images/ directory.

Zero Apple assets are shipped in the Darwinism repository; every icon and
caption button placed into app-assets/ is derived directly from the user's
own macOS installer when the Theme Installer runs.
"""

from __future__ import annotations

import re
import shutil
import subprocess
import tempfile
from io import BytesIO
from pathlib import Path
from typing import Callable

from PIL import IcnsImagePlugin, Image, ImageChops, ImageSequence

ICNS_PNG_TYPES: dict[bytes, int] = {
    b"icp4": 16,
    b"icp5": 32,
    b"icp6": 64,
    b"ic07": 128,
    b"ic08": 256,
    b"ic09": 512,
    b"ic10": 1024,
    b"ic11": 32,
    b"ic12": 64,
    b"ic13": 256,
    b"ic14": 512,
}


def _extract_icns_from_bytes(data: bytes, wanted_size: int = 128) -> Image.Image | None:
    """Reads the closest PNG element >= wanted_size from raw .icns bytes."""
    best: bytes | None = None
    best_size = 0
    pos = 8
    while pos + 8 <= len(data):
        kind = data[pos:pos + 4]
        length = int.from_bytes(data[pos + 4:pos + 8], "big")
        if length < 8:
            break
        payload = data[pos + 8:pos + length]
        sz = ICNS_PNG_TYPES.get(kind, 0)
        if sz and payload.startswith(b"\x89PNG\r\n\x1a\n"):
            if sz >= wanted_size and (best is None or sz < best_size):
                best = payload
                best_size = sz
            elif best is None or sz > best_size:
                best = payload
                best_size = sz
        pos += length
    if best is not None:
        return Image.open(BytesIO(best)).convert("RGBA")
    return None


def _unwrap_icns_element(data: bytes, element_type: bytes) -> bytes | None:
    """Returns a nested .icns container (e.g. b'sbpp') as standalone .icns bytes."""
    pos = 8
    while pos + 8 <= len(data):
        kind = data[pos:pos + 4]
        length = int.from_bytes(data[pos + 4:pos + 8], "big")
        if length < 8:
            break
        if kind == element_type:
            content = data[pos + 8:pos + length]
            return b"icns" + (8 + len(content)).to_bytes(4, "big") + content
        pos += length
    return None


def extract_icns_image(icns_path: Path, wanted_size: int = 128) -> Image.Image | None:
    """Reads the closest PNG element >= wanted_size from an .icns file, falling
    back to `icns2png -x` for packed/JP2/older icon kinds used in Mojave."""
    if not icns_path.is_file():
        return None
    img = _extract_icns_from_bytes(icns_path.read_bytes(), wanted_size)
    if img is not None:
        return img
    if shutil.which("icns2png") is None:
        return None
    with tempfile.TemporaryDirectory() as td:
        subprocess.run(
            ["icns2png", "-x", "-o", td, str(icns_path)],
            capture_output=True, text=True,
        )
        candidates: list[tuple[int, Path]] = []
        for pic in Path(td).glob("*.png"):
            m = re.search(r"_(\d+)x(\d+)x32\.png$", pic.name)
            if m and m.group(1) == m.group(2):
                candidates.append((int(m.group(1)), pic))
        if not candidates:
            return None
        ge = [c for c in candidates if c[0] >= wanted_size]
        best = min(ge, key=lambda c: c[0]) if ge else max(candidates, key=lambda c: c[0])
        with Image.open(best[1]) as im:
            return im.convert("RGBA")

CORETYPES_RESOURCES = "System/Library/CoreServices/CoreTypes.bundle/Contents/Resources"
FINDER_RESOURCES = "System/Library/CoreServices/Finder.app/Contents/Resources"

# Steady-state Finder tab artwork verified against the 10.9.5 Home and Cover
# Flow captures. Interactive close/pulled/overflow artwork is intentionally not
# included until its composition and controller states are recovered.
FINDER_TAB_ARTWORK: dict[str, str] = {
    "AW ActiveTabFill": "aw-active-tab-fill",
    "AW ActiveTabLeftCap": "aw-active-tab-left-cap",
    "AW ActiveTabRightCap": "aw-active-tab-right-cap",
    "AW InactiveTabFill": "aw-inactive-tab-fill",
    "AW InactiveTabLeftCap": "aw-inactive-tab-left-cap",
    "AW InactiveTabRightCap": "aw-inactive-tab-right-cap",
    "IW ActiveTabFill": "iw-active-tab-fill",
    "IW ActiveTabLeftCap": "iw-active-tab-left-cap",
    "IW ActiveTabRightCap": "iw-active-tab-right-cap",
    "IW InactiveTabFill": "iw-inactive-tab-fill",
    "IW InactiveTabLeftCap": "iw-inactive-tab-left-cap",
    "IW InactiveTabRightCap": "iw-inactive-tab-right-cap",
}
FINDER_TAB_ADD_PDF = "AddTab.pdf"

# Finder toolbar alpha masks verified against the 10.9.5 Home and Cover Flow
# captures (docs/re/RE_SPEC_Finder.md, section 11). These are masks, not final
# tinted artwork. The second group is only in the Customize sheet; its entries
# were told apart by what they show. New Item stays procedural.
FINDER_TOOLBAR_SARTFILE_ARTWORK: dict[str, int] = {
    "back": 134,
    "forward": 165,
    "view-icons": 353,
    "view-list": 354,
    "view-columns": 351,
    "view-cover-flow": 148,
    "arrange": 331,
    "action": 169,
    "share": 298,
    "dropdown": 336,
    "delete": 150,
    "get-info": 153,
    "eject": 157,
    "quick-look": 178,
    "new-folder": 188,
    "path": 277,
}
FINDER_TOOLBAR_TAGS_PDF = "TagToolbarIconTemplate.pdf"
FINDER_TOOLBAR_PDFS: dict[str, str] = {
    "tags": FINDER_TOOLBAR_TAGS_PDF,
    "burn": "ToolbarBurnTemplate.pdf",
    "connect": "ToolbarConnectTemplate.pdf",
}

# Finder Preferences (docs/re/RE_SPEC_FinderPreferences.md). CoreUI resolves the
# General, Sidebar and Advanced toolbar images to the icon codes gnrl, sdbp and
# tbav, which are these CoreTypes files. Finder brings its own Tags picture.
FINDER_PREFERENCES_ICNS: dict[str, str] = {
    "general": "General.icns",
    "sidebar": "SidebarPrefs.icns",
    "advanced": "ToolbarAdvanced.icns",
}
FINDER_PREFERENCES_TAGS = "PrefToolbarTagsIcon_32"

# Controls the window needs beyond images/controls: the slider with tick marks
# below it, whose thumb points down, and small controls.
FINDER_PREFERENCES_ARTFILE_ARTWORK: dict[str, str] = {
    "slider-thumb": "sliders-active-clear-regular-south-thumb",
    "slider-thumb-pressed": "sliders-clear-pressed-regular-south-thumb",
    "slider-thumb-disabled": "sliders-clear-disabled-regular-south-thumb",
    "slider-tick": "sliders-horizontal-regular-ticks",
    # View Options' sliders.
    "slider-small-thumb": "sliders-active-clear-small-south-thumb",
    "slider-small-thumb-pressed": "sliders-clear-pressed-small-south-thumb",
    "slider-small-thumb-disabled": "sliders-clear-disabled-small-south-thumb",
    "slider-small-tick": "sliders-horizontal-small-ticks",
    "slider-small-track": "sliders-active-horizontal-small-track",
    # An unchecked box is clear, whatever the appearance.
    "checkbox-small-off": "checkbox-active-clear-off-small",
    "checkbox-small-off-pressed": "checkbox-clear-off-pressed-small",
    "checkbox-small-off-disabled": "checkbox-clear-disabled-off-small",
    "checkbox-small-on": "checkbox-active-blue-onchecked-small",
    "checkbox-small-on-pressed": "checkbox-blue-onchecked-pressed-small",
    "checkbox-small-on-disabled": "checkbox-clear-disabled-onchecked-small",
    "checkbox-small-mixed": "checkbox-active-blue-mixed-small",
    "checkbox-small-mixed-pressed": "checkbox-blue-mixed-pressed-small",
    "radio-small-off": "radiobutton-active-clear-off-small",
    "radio-small-off-pressed": "radiobutton-clear-off-pressed-small",
    "radio-small-off-disabled": "radiobutton-clear-disabled-off-small",
    "radio-small-on": "radiobutton-active-blue-on-small",
    "radio-small-on-pressed": "radiobutton-blue-on-pressed-small",
    "radio-small-on-disabled": "radiobutton-clear-disabled-on-small",
    # A pop-up button is two pictures: its left end, and the rest with the arrows.
    "popup-small": "popup-clear-rightsidebutton-small",
    "popup-small-pressed": "popup-clear-pressed-rightsidebutton-small",
    "popup-small-disabled": "popup-clear-disabled-rightsidebutton-small",
    "popup-small-end": "popup-labelend-rightsidebutton-small",
    "popup-small-end-pressed": "popup-labelend-pressed-rightsidebutton-small",
    "popup-small-end-disabled": "popup-disabled-labelend-rightsidebutton-small",
}

TERMINAL_RESOURCES = "Applications/Utilities/Terminal.app/Contents/Resources"
TERMINAL_PICTURES = {
    "split-open": f"{TERMINAL_RESOURCES}/splitopen.tiff",
    "split-close": f"{TERMINAL_RESOURCES}/splitclose.tiff",
    "startup": f"{TERMINAL_RESOURCES}/Startup.tiff",
    "settings": f"{TERMINAL_RESOURCES}/WindowSettings.tiff",
    "window-groups": f"{TERMINAL_RESOURCES}/WindowGroups.tiff",
    "encodings": f"{TERMINAL_RESOURCES}/Encodings.tiff",
}

# The Go menu's 16 pt pictures, in the order they were seen in the reference
# capture of that menu; the rest of its places use the icon theme's.
FINDER_MENU_ICNS: dict[str, str] = {
    "all-my-files": f"{FINDER_RESOURCES}/MyLibraries/myDocuments.cannedSearch/Resources/allMyFiles.icns",
    "documents": f"{CORETYPES_RESOURCES}/ToolbarDocumentsFolderIcon.icns",
    "desktop": f"{CORETYPES_RESOURCES}/ToolbarDesktopFolderIcon.icns",
    "downloads": f"{CORETYPES_RESOURCES}/ToolbarDownloadsFolderIcon.icns",
    "home": f"{CORETYPES_RESOURCES}/HomeFolderIcon.icns",
    "library": f"{CORETYPES_RESOURCES}/ToolbarLibraryFolderIcon.icns",
    "airdrop": f"{CORETYPES_RESOURCES}/AirDrop.icns",
    "applications": f"{CORETYPES_RESOURCES}/ToolbarAppsFolderIcon.icns",
    "utilities": f"{CORETYPES_RESOURCES}/ToolbarUtilitiesFolderIcon.icns",
}

# Get Info's 16 pt pictures: who may use an item, and the lock.
FINDER_INFO_ICNS: dict[str, str] = {
    "user": f"{CORETYPES_RESOURCES}/UserIcon.icns",
    "group": f"{CORETYPES_RESOURCES}/GroupIcon.icns",
    "everyone": f"{CORETYPES_RESOURCES}/Everyone.icns",
    "lock-closed": f"{CORETYPES_RESOURCES}/LockedIcon.icns",
    "lock-open": f"{CORETYPES_RESOURCES}/UnlockedIcon.icns",
}

# The ends of View Options' grid slider, each file drawn at its own size.
FINDER_GRID_PICTURES: dict[str, str] = {
    "grid-small": f"{FINDER_RESOURCES}/Grid16.pdf",
    "grid-large": f"{FINDER_RESOURCES}/Grid25.pdf",
}

FOLDER_ICNS: dict[str, str] = {
    "applications": "ApplicationsFolderIcon.icns",
    "desktop": "DesktopFolderIcon.icns",
    "documents": "DocumentsFolderIcon.icns",
    "downloads": "DownloadsFolder.icns",
    "generic": "GenericFolderIcon.icns",
    "home": "HomeFolderIcon.icns",
    "library": "LibraryFolderIcon.icns",
    "movies": "MovieFolderIcon.icns",
    "music": "MusicFolderIcon.icns",
    "pictures": "PicturesFolderIcon.icns",
    "public": "PublicFolderIcon.icns",
    "sites": "SitesFolderIcon.icns",
    "utilities": "UtilitiesFolder.icns",
}

SIDEBAR_ICNS: dict[str, str] = {
    "airdrop": "SidebarAirDrop.icns",
    "applications": "SidebarApplicationsFolder.icns",
    "computer": "SidebariMac.icns",
    "desktop": "SidebarDesktopFolder.icns",
    "disc": "SidebarOpticalDisk.icns",
    "display": "SidebarDisplay.icns",
    "documents": "SidebarDocumentsFolder.icns",
    "downloads": "SidebarDownloadsFolder.icns",
    "eject": "EjectMediaIcon.icns",
    "folder": "SidebarGenericFolder.icns",
    "harddisk": "SidebarInternalDisk.icns",
    "home": "SidebarHomeFolder.icns",
    "movies": "SidebarMoviesFolder.icns",
    "music": "SidebarMusicFolder.icns",
    "network": "SidebarNetwork.icns",
    "phone": "SidebariPhone.icns",
    "pictures": "SidebarPicturesFolder.icns",
    "recents": "SidebarRecents.icns",
    "server": "SidebarNetwork.icns",
    "smartfolder": "SidebarSmartFolder.icns",
    "timemachine": "SidebarTimeMachine.icns",
    "trash": "SidebarTrash.icns",
    "utilities": "SidebarUtilitiesFolder.icns",
    "disk": "SidebarInternalDisk.icns",
    "externaldisk": "SidebarExternalDisk.icns",
}

# Mavericks has no SidebarTrash.icns and uses TrashIcon.icns for the canonical
# empty-trash artwork. Its size-specific sidebar Eject is NSNavEjectButton
# artwork in SArtFile.bin; EjectMediaIcon.icns remains only the legacy pair for
# older designs and pre-revision-41 imports. Mojave keeps the mapping above.
MAVERICKS_SIDEBAR_ICNS: dict[str, str] = {
    **SIDEBAR_ICNS,
    "airportexpress": "SidebarAirportExpress.icns",
    "airportextreme": "SidebarAirportExtreme.icns",
    "airporttower": "SidebarAirportExtremeTower.icns",
    "allmyfiles": "SidebarAllMyFiles.icns",
    "laptop": "SidebarLaptop.icns",
    "macmini": "SidebarMacMini.icns",
    "macpro": "SidebarMacPro.icns",
    "macprocylinder": "SidebarMacProCylinder.icns",
    "pc": "SidebarPC.icns",
    "phone": "SidebariPhone.icns",
    "removabledisk": "SidebarRemovableDisk.icns",
    "timecapsule": "SidebarTimeCapsule.icns",
    "trash": "TrashIcon.icns",
    "xserve": "SidebarXserve.icns",
}

MAVERICKS_EJECT_SARTFILE_ENTRIES = {"normal": 257, "selected": 258}

SIDEBAR_CHUNK_SIZES: tuple[tuple[int, bytes], ...] = ((16, b"ic11"), (18, b"icsB"), (32, b"ic12"))


def _tint_dark_glyph(src: Path, dst: Path) -> None:
    """Writes the glyph for dark title bars: what is black and white changes places."""
    with Image.open(src) as picture:
        red, green, blue, alpha = picture.convert("RGBA").split()
    Image.merge("RGBA", (*map(ImageChops.invert, (red, green, blue)), alpha)).save(dst, "PNG")


def copy_caption_buttons(images_dir: Path, app_assets: Path, is_dark: bool) -> int:
    """Copies generated traffic-light and fullscreen PNGs into app-assets/{aqua,finder,messages}/caption/."""
    count = 0
    patterns = ("close-*.png", "minimize-*.png", "maximize-*.png", "fullscreen-*.png")
    sources: list[Path] = []
    for pat in patterns:
        sources.extend(sorted(images_dir.glob(pat)))
    if not sources:
        return 0
    fs_1x = images_dir / "fullscreen-normal.png"
    fs_2x = images_dir / "fullscreen-normal@2x.png"
    for target in ("aqua", "finder", "messages"):
        dest = app_assets / target / "caption"
        dest.mkdir(parents=True, exist_ok=True)
        dest_dark = dest / "dark"
        if is_dark or fs_1x.is_file() or fs_2x.is_file():
            dest_dark.mkdir(parents=True, exist_ok=True)
        for src in sources:
            shutil.copy2(src, dest / src.name)
            count += 1
            if is_dark:
                shutil.copy2(src, dest_dark / src.name)
                count += 1
            elif src.name.startswith("fullscreen-"):
                _tint_dark_glyph(src, dest_dark / src.name)
                count += 1
        for src, alias in ((fs_1x, "fullscreen.png"), (fs_2x, "fullscreen@2x.png")):
            if src.is_file():
                shutil.copy2(src, dest / alias)
                count += 1
                shutil.copy2(dest_dark / src.name, dest_dark / alias)
                count += 1
    return count


def _extract_folder_icons(
    root: Path,
    app_assets: Path,
    prefix: str,
    extract_icns_fn: Callable[[Path, int], Image.Image | None],
) -> int:
    """Extracts Finder folder icons (1x 128px + @2x 256px) from CoreTypes.bundle.

    The 16 and 32 pt drawings differ from the large one, so they come along.
    """
    count = 0
    core_dir = root / CORETYPES_RESOURCES
    if not core_dir.is_dir():
        return 0
    dest = app_assets / "finder" / "art"
    dest.mkdir(parents=True, exist_ok=True)
    for name, icns_name in FOLDER_ICNS.items():
        icns = core_dir / icns_name
        if not icns.is_file():
            continue
        img2 = extract_icns_fn(icns, 256)
        if img2 is None:
            continue
        if img2.size != (256, 256):
            img2 = img2.resize((256, 256), Image.LANCZOS)
        img1 = img2.resize((128, 128), Image.LANCZOS)
        # Finder maps Sea Lion (design=1) to "mav-folder-*" and Snow Leopard
        # (design=0) to "sl-folder-*"; write both when building Sea Lion.
        prefixes = ("sl", "mav") if prefix == "sl" else (prefix,)
        for p in prefixes:
            img1.save(dest / f"{p}-folder-{name}.png", "PNG")
            img2.save(dest / f"{p}-folder-{name}@2x.png", "PNG")
            count += 2
            for points in (16, 32):
                count += _save_icon_pair(icns, points, dest / f"{p}-folder-{name}-{points}")
    return count


def _center_in_canvas(img: Image.Image, canvas_size: int) -> Image.Image:
    """Centers `img` on a transparent square canvas, scaling down only if larger."""
    out = Image.new("RGBA", (canvas_size, canvas_size), (0, 0, 0, 0))
    work = img.copy()
    if work.width > canvas_size or work.height > canvas_size:
        work.thumbnail((canvas_size, canvas_size), Image.LANCZOS)
    x = (canvas_size - work.width) // 2
    y = (canvas_size - work.height) // 2
    out.paste(work, (x, y), work)
    return out


def _extract_sidebar_icons(
    root: Path,
    app_assets: Path,
    prefix: str,
    extract_icns_fn: Callable[[Path, int], Image.Image | None],
) -> int:
    """Extracts Finder sidebar glyphs (1x 16px + @2x 32px) from CoreTypes.bundle.

    On Mavericks/Sea Lion (`prefix == "sl"`), each Sidebar*.icns stores a black
    template at the top level and the real blue-grey engraved Finder set inside
    a nested `sbpp` element. Unwrapping `sbpp` and preserving its native padding
    matches real Mavericks instead of stretching black glyphs edge-to-edge.
    """
    count = 0
    core_dir = root / CORETYPES_RESOURCES
    if not core_dir.is_dir():
        return 0
    dest = app_assets / "finder" / "sidebar"
    dest.mkdir(parents=True, exist_ok=True)
    for name, icns_name in SIDEBAR_ICNS.items():
        icns = core_dir / icns_name
        if not icns.is_file() and name == "applications":
            alt = core_dir / "SidebarAppsFolder.icns"
            if alt.is_file():
                icns = alt
        if not icns.is_file():
            continue
        img1: Image.Image | None = None
        img2: Image.Image | None = None
        raw = icns.read_bytes()
        sbpp = _unwrap_icns_element(raw, b"sbpp")
        if prefix == "sl" and sbpp is not None:
            got2 = _extract_icns_from_bytes(sbpp, 32)
            got1 = _extract_icns_from_bytes(sbpp, 16)
            if got2 is not None:
                img2 = _center_in_canvas(got2, 32)
                img1 = _center_in_canvas(got1, 16) if got1 is not None else img2.resize((16, 16), Image.LANCZOS)
        if img2 is None:
            got2 = extract_icns_fn(icns, 32)
            if got2 is None and sbpp is not None:
                # Some macOS versions store Sidebar*.icns artwork only inside nested sbpp.
                got2 = _extract_icns_from_bytes(sbpp, 32)
                if got2 is None and shutil.which("icns2png"):
                    with tempfile.TemporaryDirectory() as td:
                        tmp_icns = Path(td) / "sbpp.icns"
                        tmp_icns.write_bytes(sbpp)
                        got2 = extract_icns_fn(tmp_icns, 32)
            if got2 is None:
                continue
            if got2.size != (32, 32):
                got2 = got2.resize((32, 32), Image.LANCZOS)
            img2 = got2
            img1 = got2.resize((16, 16), Image.LANCZOS)
        # Write both unprefixed (Sea Lion / fallback) and moj-prefixed (Mojave)
        out_name = f"{prefix}-{name}" if prefix == "moj" else name
        img1.save(dest / f"{out_name}.png", "PNG")
        img2.save(dest / f"{out_name}@2x.png", "PNG")
        count += 2
        if prefix == "moj" and not (dest / f"{name}.png").exists():
            img1.save(dest / f"{name}.png", "PNG")
            img2.save(dest / f"{name}@2x.png", "PNG")
            count += 2
    return count


def _icns_chunks(data: bytes) -> dict[bytes, bytes]:
    """Returns the top-level chunks of an ICNS payload or a nested chunk set."""
    chunks: dict[bytes, bytes] = {}
    pos = 0
    while pos + 8 <= len(data):
        kind = data[pos:pos + 4]
        length = int.from_bytes(data[pos + 4:pos + 8], "big")
        if length < 8 or pos + length > len(data):
            break
        chunks[kind] = data[pos + 8:pos + length]
        pos += length
    return chunks


def _png_chunk(chunks: dict[bytes, bytes], kind: bytes) -> Image.Image | None:
    payload = chunks.get(kind, b"")
    if not payload.startswith(b"\x89PNG\r\n\x1a\n"):
        return None
    return Image.open(BytesIO(payload)).convert("RGBA")


def _sidebar_chunk_sets(icns: Path) -> tuple[dict[bytes, bytes], dict[bytes, bytes]]:
    """Returns (normal sbpp artwork, outer black templates) for a sidebar ICNS."""
    data = icns.read_bytes()
    if not data.startswith(b"icns"):
        return {}, {}
    outer = _icns_chunks(data[8:])
    normal = outer
    sbpp = outer.get(b"sbpp")
    if sbpp:
        nested = _icns_chunks(sbpp)
        if any(_png_chunk(nested, kind) is not None for _, kind in SIDEBAR_CHUNK_SIZES):
            normal = nested
    return normal, outer


def _save_sidebar_pair(image: Image.Image, size: int, dest: Path, base: str) -> int:
    image2 = image if image.size == (size * 2, size * 2) else image.resize((size * 2, size * 2), Image.LANCZOS)
    image1 = image2.resize((size, size), Image.LANCZOS)
    image1.save(dest / f"{base}.png", "PNG")
    image2.save(dest / f"{base}@2x.png", "PNG")
    return 2


def _extract_mavericks_sidebar_icons(
    root: Path,
    app_assets: Path,
    extract_icns_fn: Callable[[Path, int], Image.Image | None],
) -> int:
    """Extracts Mavericks' native 16/18/32 pt sbpp artwork and black templates.

    RE_SPEC_FinderSidebar.md verifies that sbpp contains the normal gradient and
    emboss, while the outer ic11/icsB/ic12 images are the selected/dark masks.
    The legacy 16 px pair remains as a fallback for themes imported before these
    size-specific files existed.
    """
    count = 0
    core_dir = root / CORETYPES_RESOURCES
    if not core_dir.is_dir():
        return 0
    dest = app_assets / "finder" / "sidebar"
    dest.mkdir(parents=True, exist_ok=True)
    for name, icns_name in MAVERICKS_SIDEBAR_ICNS.items():
        icns = core_dir / icns_name
        if not icns.is_file():
            continue
        normal, outer = _sidebar_chunk_sets(icns)
        if name == "eject":
            # Only the old designs and pre-revision-41 fallback use this ICNS.
            # SArtFile supplies every size-specific Mavericks Eject image.
            template = _png_chunk(outer, b"ic11") or extract_icns_fn(icns, 32)
            if template is not None:
                count += _save_sidebar_pair(template, 16, dest, name)
            continue
        legacy_saved = False
        for size, kind in SIDEBAR_CHUNK_SIZES:
            template = _png_chunk(outer, kind)
            artwork = _png_chunk(normal, kind)
            if template is None and artwork is None:
                template = extract_icns_fn(icns, size * 2)
                artwork = template
            if artwork is None:
                artwork = template
            if template is None:
                template = artwork
            if artwork is None or template is None:
                continue
            count += _save_sidebar_pair(artwork, size, dest, f"{name}-{size}")
            count += _save_sidebar_pair(template, size, dest, f"{name}-{size}-template")
            if size == 16 and not legacy_saved:
                count += _save_sidebar_pair(template, size, dest, name)
                legacy_saved = True
    return count


def _extract_mavericks_eject(artwork_dir: Path | None, app_assets: Path) -> int:
    """Copies the verified NSNavEjectButton normal/selected SArtFile images.

    CoreUI maps NSNavEjectButton.normal/normalSelected to entries 257/258;
    entry 257 also remains the black template used by the dark-state fallback.
    Both native densities are copied unchanged. See RE_SPEC_FinderSidebar.md.
    """
    if artwork_dir is None:
        return 0
    source_dir = artwork_dir / "sartfile"
    dest = app_assets / "finder" / "sidebar"
    normal = MAVERICKS_EJECT_SARTFILE_ENTRIES["normal"]
    selected = MAVERICKS_EJECT_SARTFILE_ENTRIES["selected"]
    pairs = (
        (normal, "eject-18"),
        (normal, "eject-18-template"),
        (selected, "eject-18-selected"),
    )
    count = 0
    for entry, base in pairs:
        sources = tuple((source_dir / f"{entry:03d}-{density}.png", suffix) for density, suffix in (("1x", ""), ("2x", "@2x")))
        if not all(source.is_file() for source, _ in sources):
            continue
        dest.mkdir(parents=True, exist_ok=True)
        for source, suffix in sources:
            shutil.copy2(source, dest / f"{base}{suffix}.png")
            count += 1
    return count


def _extract_finder_tabs(
    root: Path,
    app_assets: Path,
    convert_pdf_fn: Callable[[Path, Path, int], None] | None = None,
) -> int:
    """Copies verified steady-state Finder tab art and rasterizes AddTab.pdf.

    Both densities are required for each PNG pair, so a partial import never
    leaves a mixed-resolution tab. Missing sources simply produce no files;
    the Finder keeps its procedural fallback until a complete import exists.
    """
    source_dir = root / FINDER_RESOURCES
    dest = app_assets / "finder" / "tabs"
    count = 0
    for source_stem, output_stem in FINDER_TAB_ARTWORK.items():
        sources = tuple(
            (source_dir / f"{source_stem}{suffix}.png", suffix)
            for suffix in ("", "@2x")
        )
        if not all(source.is_file() for source, _ in sources):
            continue
        dest.mkdir(parents=True, exist_ok=True)
        for source, suffix in sources:
            shutil.copy2(source, dest / f"{output_stem}{suffix}.png")
            count += 1
    pdf = source_dir / FINDER_TAB_ADD_PDF
    if convert_pdf_fn is not None and pdf.is_file():
        dest.mkdir(parents=True, exist_ok=True)
        for density, suffix in ((1, ""), (2, "@2x")):
            convert_pdf_fn(pdf, dest / f"add-tab{suffix}.png", density)
            count += 1
    return count


def _extract_finder_toolbar(
    root: Path,
    artwork_dir: Path | None,
    app_assets: Path,
    convert_pdf_fn: Callable[[Path, Path, int], None] | None = None,
) -> int:
    """Copies verified Finder toolbar masks and rasterizes those that are PDFs.

    Every SArtFile glyph requires both densities. A missing source writes no
    partial pair, and the corresponding production glyph keeps its procedural
    fallback. See RE_SPEC_Finder.md section 11 for the evidence and open states.
    """
    count = 0
    dest = app_assets / "finder" / "toolbar"
    if artwork_dir is not None:
        source_dir = artwork_dir / "sartfile"
        for output_stem, entry in FINDER_TOOLBAR_SARTFILE_ARTWORK.items():
            sources = tuple(
                (source_dir / f"{entry:03d}-{density}.png", suffix)
                for density, suffix in (("1x", ""), ("2x", "@2x"))
            )
            if not all(source.is_file() for source, _ in sources):
                continue
            dest.mkdir(parents=True, exist_ok=True)
            for source, suffix in sources:
                shutil.copy2(source, dest / f"{output_stem}{suffix}.png")
                count += 1
    for output_stem, name in FINDER_TOOLBAR_PDFS.items():
        pdf = root / FINDER_RESOURCES / name
        if convert_pdf_fn is None or not pdf.is_file():
            continue
        dest.mkdir(parents=True, exist_ok=True)
        for density, suffix in ((1, ""), (2, "@2x")):
            convert_pdf_fn(pdf, dest / f"{output_stem}{suffix}.png", density)
            count += 1
    return count


def _icns_32pt_pair(icns: Path, extract_icns_fn: Callable[[Path, int], Image.Image | None]) -> tuple[Image.Image, Image.Image] | None:
    """Returns an ICNS picture at 32 pt: its own 1x drawing if it has one, and 2x."""
    double = extract_icns_fn(icns, 64)
    if double is None:
        return None
    if double.size != (64, 64):
        double = double.resize((64, 64), Image.LANCZOS)
    try:
        with IcnsImagePlugin.IcnsFile(icns.open("rb")).getimage((32, 32, 1)) as single:
            return single.convert("RGBA"), double
    except (KeyError, OSError, SyntaxError, ValueError):
        return double.resize((32, 32), Image.LANCZOS), double


def _extract_terminal_pictures(root: Path, app_assets: Path) -> int:
    """Writes the buttons of a pane and the pictures of Preferences' tool bar; each file holds two sizes."""
    dest = app_assets / "terminal"
    count = 0
    for name, path in TERMINAL_PICTURES.items():
        try:
            with Image.open(root / path) as picture:
                frames = sorted((frame.convert("RGBA") for frame in ImageSequence.Iterator(picture)), key=lambda frame: frame.size)
        except (OSError, SyntaxError, ValueError):
            continue
        single, double = frames[0], frames[-1]
        twice = (single.width * 2, single.height * 2)
        # The flag's large drawing is four times the small one.
        if double.size != twice:
            double = double.resize(twice, Image.LANCZOS)
        dest.mkdir(parents=True, exist_ok=True)
        for image, suffix in ((single, ""), (double, "@2x")):
            image.save(dest / f"{name}{suffix}.png", "PNG")
            count += 1
    return count


def _save_icon_pair(icns_path: Path, points: int, target: Path) -> int:
    """Writes one size of an icon, also at twice that, if it has both drawings."""
    try:
        with icns_path.open("rb") as stream:
            icns = IcnsImagePlugin.IcnsFile(stream)
            pair = [icns.getimage((points, points, scale)).convert("RGBA") for scale in (1, 2)]
    except (KeyError, OSError, SyntaxError, ValueError):
        return 0
    target.parent.mkdir(parents=True, exist_ok=True)
    for image, suffix in zip(pair, ("", "@2x"), strict=True):
        image.save(target.with_name(f"{target.name}{suffix}.png"), "PNG")
    return 2


def _extract_small_icons(root: Path, dest: Path, icons: dict[str, str]) -> int:
    """Writes 16 pt pictures, each also at twice that."""
    return sum(_save_icon_pair(root / path, 16, dest / name) for name, path in icons.items())


def _extract_finder_grid_pictures(root: Path, app_assets: Path) -> int:
    """Draws the two grids at the ends of View Options' spacing slider."""
    dest = app_assets / "finder" / "preferences"
    count = 0
    for name, path in FINDER_GRID_PICTURES.items():
        if not (root / path).is_file() or shutil.which("pdftocairo") is None:
            continue
        dest.mkdir(parents=True, exist_ok=True)
        for dpi, suffix in ((72, ""), (144, "@2x")):
            drawn = subprocess.run(
                ["pdftocairo", "-png", "-singlefile", "-transp", "-r", str(dpi), str(root / path), str(dest / f"{name}{suffix}")],
                check=False, capture_output=True)
            count += drawn.returncode == 0
    return count


def _extract_finder_preferences(
    root: Path,
    artwork_dir: Path | None,
    app_assets: Path,
    extract_icns_fn: Callable[[Path, int], Image.Image | None],
) -> int:
    """Writes the toolbar icons and extra controls of Finder's Preferences window.

    Each picture needs both densities; a missing source leaves that picture out
    and the window draws its neutral fallback.
    """
    dest = app_assets / "finder" / "preferences"
    pairs: dict[str, tuple[Image.Image, Image.Image]] = {}
    for name, icns_name in FINDER_PREFERENCES_ICNS.items():
        icns = root / CORETYPES_RESOURCES / icns_name
        if icns.is_file():
            pair = _icns_32pt_pair(icns, extract_icns_fn)
            if pair is not None:
                pairs[name] = pair
    copies: dict[str, tuple[Path, Path]] = {
        "tags": (root / FINDER_RESOURCES / f"{FINDER_PREFERENCES_TAGS}.png",
                 root / FINDER_RESOURCES / f"{FINDER_PREFERENCES_TAGS}@2x.png"),
    }
    if artwork_dir is not None:
        for name, tags in FINDER_PREFERENCES_ARTFILE_ARTWORK.items():
            found = []
            for folder in ("artfile-1x", "artfile-2x"):
                # Decoded pictures are "NUMBER-tags.png"; the tags must match whole.
                found += [path for path in (artwork_dir / folder).glob(f"*-{tags}.png")
                          if path.name.split("-", 1)[1] == f"{tags}.png"]
            if len(found) == 2:
                copies[name] = (found[0], found[1])
    count = 0
    dest.mkdir(parents=True, exist_ok=True)
    for name, (single, double) in pairs.items():
        single.save(dest / f"{name}.png", "PNG")
        double.save(dest / f"{name}@2x.png", "PNG")
        count += 2
    for name, (single_path, double_path) in copies.items():
        if single_path.is_file() and double_path.is_file():
            shutil.copy2(single_path, dest / f"{name}.png")
            shutil.copy2(double_path, dest / f"{name}@2x.png")
            count += 2
    if count == 0:
        dest.rmdir()
    return count


def _mirror_generated_app_art(images_dir: Path, app_assets: Path) -> int:
    """Copies toolbar/app PNGs extracted under images/apps/ into the exact
    app-assets/ subdirectories that Aqua, Finder, Mail, Notes, iCal, and iTunes read.
    """
    apps_dir = images_dir / "apps"
    if not apps_dir.is_dir():
        return 0
    count = 0
    aqua_art = app_assets / "aqua" / "art"
    aqua_art.mkdir(parents=True, exist_ok=True)

    # Top-level PNGs (if any) go into aqua/art/.
    for src in sorted(apps_dir.glob("*.png")):
        shutil.copy2(src, aqua_art / src.name)
        count += 1

    # Subdirectories map to each app's expected Theme::assetPath() folder.
    direct_subdirs = {"mail", "ical", "itunes", "calculator"}
    for subdir in sorted(p for p in apps_dir.iterdir() if p.is_dir()):
        if subdir.name in direct_subdirs:
            dest = app_assets / subdir.name
            dest.mkdir(parents=True, exist_ok=True)
            for src in sorted(subdir.glob("*.png")):
                shutil.copy2(src, dest / src.name)
                count += 1
            # The Calculator's key font.
            for src in sorted(subdir.glob("*.ttf")):
                shutil.copy2(src, dest / src.name)
                count += 1
            # iTunes Display.cpp loads "itunes/moj-<name>.png" and sets DPR=2,
            # so promote "@2x.png" files to the unsuffixed filename.
            if subdir.name == "itunes":
                for src in sorted(subdir.glob("moj-*@2x.png")):
                    base = src.name.replace("@2x.png", ".png")
                    shutil.copy2(src, dest / base)
                    count += 1
            continue

        # activity-monitor, font-book, preview, notes, textedit -> aqua/art/
        for src in sorted(subdir.glob("*.png")):
            shutil.copy2(src, aqua_art / src.name)
            count += 1
            # TextEdit's Ruler.cpp asks for "mav-align-*" / "mav-list" while
            # make_theme.py writes "align-*" / "list".
            if subdir.name == "textedit" and not src.name.startswith("mav-"):
                shutil.copy2(src, aqua_art / f"mav-{src.name}")
                count += 1
            # NotesApp.cpp reads ml-leather / ml-torn from app-assets/notes/.
            if subdir.name == "notes" and src.name.startswith("ml-"):
                notes_dest = app_assets / "notes"
                notes_dest.mkdir(parents=True, exist_ok=True)
                shutil.copy2(src, notes_dest / src.name)
                count += 1
    return count


def _extract_classic_linen(root: Path, images_dir: Path, app_assets: Path) -> int:
    """Copies Mountain Lion / Sea Lion linen background tiles into classic-images/
    when present in the unpacked installer or generated images/.
    """
    dest = app_assets / "classic-images"
    candidates = [
        ("linen.png", [
            root / "System/Library/CoreServices/NotificationCenter.app/Contents/Resources/linen.png",
            root / "System/Library/CoreServices/NotificationCenter.app/Contents/Resources/linen.tiff",
            images_dir / "app_grid" / "folder-tile.png",
        ]),
        ("linen@2x.png", [
            root / "System/Library/CoreServices/NotificationCenter.app/Contents/Resources/linen@2x.png",
            images_dir / "app_grid" / "folder-tile@2x.png",
        ]),
        ("list-linen.png", [
            root / "System/Library/CoreServices/NotificationCenter.app/Contents/Resources/linen.png",
            images_dir / "app_grid" / "folder-tile.png",
        ]),
    ]
    count = 0
    for out_name, srcs in candidates:
        target = dest / out_name
        if target.exists():
            continue
        for src in srcs:
            if not src.is_file():
                continue
            dest.mkdir(parents=True, exist_ok=True)
            if src.suffix.lower() == ".tiff":
                Image.open(src).convert("RGBA").save(target, "PNG")
            else:
                shutil.copy2(src, target)
            count += 1
            break
    return count


def populate_app_assets(
    root: Path,
    images_dir: Path,
    output_dir: Path,
    *,
    design_prefix: str,
    is_dark: bool,
    extract_icns_fn: Callable[[Path, int], Image.Image | None] | None = None,
    artwork_dir: Path | None = None,
    convert_pdf_fn: Callable[[Path, Path, int], None] | None = None,
) -> int:
    """Populates <output_dir>/app-assets/ directly from the unpacked installer root
    and already-generated theme images/. Returns the total number of files written.
    """
    if extract_icns_fn is None:
        extract_icns_fn = extract_icns_image
    app_assets = output_dir / "app-assets"
    app_assets.mkdir(parents=True, exist_ok=True)
    total = 0
    total += copy_caption_buttons(images_dir, app_assets, is_dark)
    total += _extract_folder_icons(root, app_assets, design_prefix, extract_icns_fn)
    if design_prefix == "moj":
        total += _extract_sidebar_icons(root, app_assets, design_prefix, extract_icns_fn)
    else:
        total += _extract_mavericks_sidebar_icons(root, app_assets, extract_icns_fn)
        total += _extract_mavericks_eject(artwork_dir, app_assets)
        total += _extract_finder_tabs(root, app_assets, convert_pdf_fn)
        total += _extract_finder_toolbar(root, artwork_dir, app_assets, convert_pdf_fn)
        total += _extract_finder_preferences(root, artwork_dir, app_assets, extract_icns_fn)
        total += _extract_small_icons(root, app_assets / "finder" / "menu", FINDER_MENU_ICNS)
        total += _extract_small_icons(root, app_assets / "finder" / "info", FINDER_INFO_ICNS)
        total += _extract_finder_grid_pictures(root, app_assets)
        total += _extract_terminal_pictures(root, app_assets)
    total += _mirror_generated_app_art(images_dir, app_assets)
    if design_prefix == "sl":
        total += _extract_classic_linen(root, images_dir, app_assets)
    return total
