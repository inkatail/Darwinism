"""The user's own folders (Desktop, Downloads ...), wherever they are.

A desktop config names them as they are called in English: "~/Desktop". In
another language, or moved by the user, they are somewhere else, such as
~/Pulpit; $XDG_CONFIG_HOME/user-dirs.dirs says where
(https://www.freedesktop.org/wiki/Software/xdg-user-dirs/). The settings
written for a session name the folders that file does.
"""

import os
import re
from pathlib import Path

# The names a config uses, and the file's name for each folder.
FOLDER_KEYS = {
    "Desktop": "DESKTOP",
    "Documents": "DOCUMENTS",
    "Downloads": "DOWNLOAD",
    "Movies": "VIDEOS",
    "Music": "MUSIC",
    "Pictures": "PICTURES",
    "Public": "PUBLICSHARE",
    "Templates": "TEMPLATES",
    "Videos": "VIDEOS",
}
FOLDER_LINE = re.compile(r'\s*XDG_([A-Z]+)_DIR\s*=\s*"(.*)"\s*$')
NAMES = "|".join(FOLDER_KEYS)
# A path of its own, and one inside a shell command's double quotes.
PLAIN_PATH = re.compile(rf"~/({NAMES})(?=/|$)")
SHELL_PATH = re.compile(rf"\$(?:HOME|\{{HOME\}})/({NAMES})(?=[/\"\s;]|$)")


def user_folders():
    """Where each folder named in FOLDER_KEYS is. Left out: one the file does
    not name, and one switched off, which it puts at the home folder."""
    home = str(Path.home())
    config_home = os.environ.get("XDG_CONFIG_HOME") or os.path.join(home, ".config")
    try:
        text = Path(config_home, "user-dirs.dirs").read_text(errors="surrogateescape")
    except OSError:
        return {}
    held = {}
    for line in text.splitlines():
        match = FOLDER_LINE.match(line)
        if match is None:
            continue
        path = re.sub(r"\\(.)", r"\1", match.group(2))
        if path == "$HOME" or path.startswith("$HOME/"):
            path = home + path.removeprefix("$HOME")
        path = path.rstrip("/")
        if path.startswith("/") and path != home:
            held[match.group(1)] = path
    return {name: held[key] for name, key in FOLDER_KEYS.items() if key in held}


def with_user_folders(value, folders, only_missing=False):
    """`value`, a config or a part of one, with the folders of `folders` in
    the place of their usual names. With `only_missing`, a path that is there
    as it is written stays: the user may have picked that very folder."""
    if isinstance(value, dict):
        return {key: with_user_folders(held, folders, only_missing) for key, held in value.items()}
    if isinstance(value, list):
        return [with_user_folders(held, folders, only_missing) for held in value]
    if not isinstance(value, str):
        return value
    home = str(Path.home())

    def folder_for(place):
        name = place.group(1)
        if name not in folders or (only_missing and os.path.exists(os.path.join(home, name))):
            return None
        return folders[name]

    def plain(place):
        folder = folder_for(place)
        if folder is None:
            return place.group(0)
        # Written with "~", as the shell writes what is dropped on the dock.
        return "~" + folder.removeprefix(home) if folder.startswith(home + "/") else folder

    def quoted(place):
        folder = folder_for(place)
        return place.group(0) if folder is None else re.sub(r'([\\"$`])', r"\\\1", folder)

    if value.startswith("~/"):
        return PLAIN_PATH.sub(plain, value, count=1)
    return SHELL_PATH.sub(quoted, value)
