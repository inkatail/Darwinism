# Tools for working on Darwinism

| File | What it is for |
|---|---|
| `run-in-container` | Builds the desktop in a throwaway Podman container and opens it in a VNC window, without installing anything. `dev/run-in-container stop` ends it. |
| `test-session`, `session_driver.py` | Runs the build on a private headless screen, sends input and captures. |
| `compare-images` | Puts a capture beside a reference and measures the difference. |
| `compare-all`, `comparisons.toml` | Does that for many parts at once, and shows what got worse. |
| `re-tool` | Finds and reads what is known about OS X 10.9.5. |
| `Containerfile`, `container-session.sh` | The container's image, and what runs inside it: build, install, start the session. |
| `Containerfile.fedora` | The image for `DARWINISM_FEDORA=44 dev/run-in-container` (or 45): it builds the Fedora packages from `packaging/fedora` and runs the desktop from them. |
| `DARWINISM_THEMES=1`, `DARWINISM_KEEP=1` | Set for `dev/run-in-container`: lends the container the themes you imported, and keeps its home folder in `dev/out/home/`. |
| `Containerfile.ubuntu` | The image for `DARWINISM_UBUNTU=26.04 dev/run-in-container`: it builds the Ubuntu `.deb` packages from `packaging/ubuntu` and runs the desktop from them. |

What the container writes (logs, the session's state, the VNC socket) goes into `dev/out/`, which git ignores.

## Testing the build on a private screen

`test-session` starts the built compositor on a headless screen, with the menu
bar and Dock (`--shell`) or one program, and ends everything when done. It
takes a few seconds and never reaches the desktop you are using: the session
has its own processes, HOME, buses and socket, and starts from an empty
environment. It can write only to its own folder; the rest of the disk is
read-only for it. Build first; an installed copy is not used. Needs
`bubblewrap`, `wayfire`, `grim`, and `quickshell` for `--shell`.

```sh
# One program: starts it, captures the screen
dev/test-session -- build/src/apps/settings/darwinism-settings
# Menu bar and Dock, driven by a script, in Graphite
dev/test-session --shell --choice appearance.color=graphite drive.py
dev/test-session --shell --refresh-look drive.py    # the look as the repository has it now, without importing again
dev/test-session --shell --locale pl_PL.UTF-8 --user-folder DESKTOP=Pulpit --user-folder DOWNLOAD=Pobrane drive.py
# As a login starts it, with the session's first animation
dev/test-session --shell --autostart shell='…' drive.py
# Another build folder; a program from a CMake build
dev/test-session --build /path/to/build -- build-darwin-apps/calculator/darwinism-calculator
```

A driver uses `session_driver.py`. Positions are points, not pixels:

```python
from session_driver import *
click(20, 11)                       # the Apple menu
wait_for(lambda: layer("desktop-menu"))  # first menu only: the layer then stays
move(60, 35)
shot("apple-menu")                  # out/apple-menu.png
w = wait_window("System Preferences")["geometry"]
click(w["x"] + 580, w["y"] + 40)
type_text("sound"); press("ctrl+a"); press("escape")
scroll(5)                           # wheel down 5 notches at the pointer; -5 is up
```

- Results are in `../re-workspace/sessions/NAME/`: `out/`, the logs, and
  `calls.log` with the commands that were only recorded (`systemctl`, ...).
  NAME is the driver's or program's name. Two runs at once need different names
  (`--name`); a second with the same name is refused. Each run clears its
  folder first.
- The programs in `build/` take their QML from the repository, not from an
  installed copy.
- `Program("path/to/program")` starts another program from a driver, with fresh
  settings; `stop()` ends it.
- The defaults are 1440x900 at 2x in English, like most reference screenshots.
  Change them with `--size`, `--scale`, `--locale`.
- Looks come from the Theme Installer's folders in your HOME and are only
  read. Without imported looks, use
  `--look plain`.
- Another program is rebuilding `build/`? Use your own build folder with
  `--build`.
- Keep drivers outside git, in the RE workspace.

## Comparing with a reference

```sh
dev/compare-images REFERENCE.png CAPTURE.png OUT.png --ref 20,42,440,512 --ours 20,42,440,512 --align 2
```

OUT has the reference left, Darwinism in the middle and the difference right;
black means equal. It prints how much differs. **Open the image**: the numbers
cannot tell a wrong color from a menu that was not open. `--zoom 4` is for
single pixels. It refuses to write into the repository, since the reference is
Apple's artwork. The references are described in `docs/re/REFERENCES.md`.

### All of them at once

```sh
dev/compare-all                 # every case; about two minutes
dev/compare-all settings menu   # only cases with one of these words
dev/compare-all --keep          # remember these results to compare with later
```

Each case in `comparisons.toml` names the reference, what to start and do, and
the two regions to compare. Programs run one after the other in three shared
sessions, each with fresh settings; a case that opens a part of the desktop
itself, such as Launchpad, is marked `alone` and gets its own session. To see
what a session did, read `../re-workspace/comparisons/desktop-1.log` and so on. The pictures are in `../re-workspace/comparisons/`.
It ends with 1 when a case fails or differs more than at the last `--keep`, so
run it before and after a change to something shared. A case without a reference
(Graphite) is only captured. Needs `build/`, and for the programs made with
CMake `build-apps/` and `build-finder/`, or other folders with `--build`,
`--apps` and `--finder`.

A high number is no verdict: look at the picture. Wallpaper behind a menu,
other names in a list and other hardware all count as differences.

## Looking things up

`re-tool` finds what is already known about 10.9.5 and reads programs, menus,
nibs, pictures and code. Begin with

```sh
dev/re-tool find TextEdit.app
dev/re-tool inventory TextEdit.app
```

and see `docs/re/README.md` for the rest.

## Asking for a password in a test

Never try passwords with the real polkit: a few wrong ones lock your account.
In a `test-session` the shell has a stand-in, whose password is "right":

```sh
qs -p "$SHARE/shell" ipc call polkit-stand-in ask ACTION_ID "The message"
qs -p "$SHARE/shell" ipc call polkit-stand-in state
```

## Pitfalls

- `qmltestrunner` and `qml` offscreen never start a renderer. Use `test-session`.
- GLSL ES reserves `active` as a name for a uniform.
- Integer constants in decompiled code can really be floats; read them with `re-tool asm`.
- Dark wallpaper disturbs a search for dark text; look only inside the menu.
- `build/` made for another path does not compile: `meson setup --wipe build .`
