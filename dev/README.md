# Tools for working on Darwinism

| File | What it is for |
|---|---|
| `run-in-container` | Builds the desktop in a throwaway Podman container and opens it in a VNC window, without installing anything. `dev/run-in-container stop` ends it. |
| `Containerfile`, `container-session.sh` | The container's image, and what runs inside it: build, install, start the session. |
| `Containerfile.fedora` | The image for `DARWINISM_FEDORA=44 dev/run-in-container` (or 45): it builds the Fedora packages from `packaging/fedora` and runs the desktop from them. |

What the container writes (logs, the session's state, the VNC socket) goes into `dev/out/`, which git ignores.

## Headless side-by-side checks against OS X references

`run-in-container` gives you a visible desktop; for pixel comparisons against
the OS X 10.9.5 reference screenshots you want a **headless, fully isolated
session** instead: no window on your screen, deterministic captures, and no
risk of disturbing a live session. The pattern below was used to verify the
menu-bar glass/logo shader port (findings in
`docs/re/RE_SPEC_MenuBar_Glass.md`, "Live side-by-side verification"); the
worked example lives outside git in `re-workspace/test-session/`
(`run_logo.sh` + `logo_drive.py`).

What you need on the host: `wayfire` (with the Darwinism plugins built),
`quickshell` (`qs`), `grim`, `wlr-randr`, and a Wayland IPC client for input
(`stipc`, or a small Python socket client speaking the Wayfire IPC protocol).

The recipe:

1. **Isolated environment.** Point `HOME`, `XDG_DATA_HOME`, `XDG_CONFIG_HOME`
   at a throwaway test home that carries its own copy of the theme (run
   theme-installer into it, or copy an extracted theme there). Give the
   session its own `XDG_RUNTIME_DIR` (e.g. `/tmp/vibe-1000/ts`, mode 700) and
   set `DESKTOP_SHELL_SETTINGS` to a shell.json inside it. **Also export a
   sandbox-local `XDG_DATA_DIRS`** — otherwise a shell started from inside a
   live Darwinism session inherits the live session's data dirs
   (`start-desktop` prepends `$state_dir/theme-share`) and the sandbox reads
   the live theme's sounds and icons. Unset `WAYLAND_DISPLAY`, `DISPLAY`,
   `WAYFIRE_SOCKET`, `DBUS_SESSION_BUS_ADDRESS` first.
2. **Headless compositor.** `WLR_BACKENDS=headless WLR_RENDERER=gles2
   WLR_LIBINPUT_NO_DEVICES=1 wayfire -c <ini>` under `dbus-run-session`, with
   `WAYFIRE_PLUGIN_PATH` pointing at the freshly built plugin `.so`s. For
   Retina-matched captures set the headless output to
   `mode = 2880x1800` + `scale = 2` (wlroots `mode` is framebuffer pixels;
   logical size = mode/scale = 1440x900). Confirm with `wlr-randr`.
3. **Shell.** `qs -p <shelldir>` against the same runtime dir, with
   `QML_IMPORT_PATH` for any patched QML and `QT_QPA_PLATFORM=wayland`.
   Stub the session helper commands (`darwinism-*`, `systemctl`, `loginctl`,
   `gio`, `nmcli`) with logging scripts in a fakebin dir so nothing escapes
   the sandbox.
4. **Reference-matched state.** Patch the test home's user-choices JSON
   (`~/.config/darwinism/plain.json`) so the sandbox looks like the reference
   screenshot: `appearance.color`, `desktop.picture`, `dock.position`,
   `panel.clock_format`. Remember `appearance.color = ""` means the theme's
   own look (blue Aqua), while a named value selects a folder under the
   theme's `appearances/`.
5. **Drive and capture.** Send input over the Wayfire IPC socket — note that
   pointer coordinates are **logical points**, not framebuffer pixels — then
   capture with `grim <name>` (grim appends `.png` itself; pass the name
   without extension). A driver script that clicks the Apple logo, hovers the
   first menu item, and captures full/bar/menu/after states replicates a
   reference screenshot's exact conditions.
6. **Compare.** Assemble side-by-side images with PIL: reference **left**,
   Darwinism **right**, labeled, matched scale/crop (nearest-neighbor zooms
   for glyph-level checks). Inspect them, then probe pixels with numpy
   (selected-row colors, text extents, gradient values, ink bounding boxes).
   Keep every artifact — captures, comparisons, reference screenshots —
   **outside git** (zero-Apple-assets rule); record the numbers and labels
   ([VERIFIED]/[INFERRED]/[UNKNOWN]) in `docs/re/`.

Pitfalls found the hard way: `qmltestrunner`/`qml` offscreen never
initializes a render backend (use headless Wayfire + grim instead); GLSL ES
reserves `active` as a uniform name; decompiler integer constants mislead —
read float constants from the binary; dark-wallpaper pixels pollute naive
"dark text" probes (restrict probe regions to inside the menu); the repo's
`build/` dir may hold a stale meson cache — build in a fresh external
directory.
