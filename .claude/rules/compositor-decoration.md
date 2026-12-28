---
paths:
  - "src/compositor/**"
---
# Wayfire Compositor & Window Chrome Rules (10.9.5)
- Never cache theme-dependent metrics (`get_title_height()`, `get_border_size()`, corner radius, button sizes) in `decoration_layout_t` constructors — `set_utility_window()` and `set_joined_tool_bar()` run *after* construction, so `resize()`/layout passes must re-read them dynamically.
- Regular Aqua windows (`NSWindow`) vs Utility panels (`NSPanel` / `NSUtilityWindowMask`) have distinct metrics (e.g., 22pt vs 16pt bar, regular vs utility button artwork, corner radius, enabled close-only vs full buttons).
- For unified/joined toolbars, avoid Mach-band seams by keeping titlebar + toolbar gradient slopes continuous without baking a bottom separator row on joined windows.
- Always check `docs/themes/window-frame.md` and `docs/re/RE_SPEC_Mavericks_Chrome.md` before adding new `[themed-decoration]` config keys or matchers.
