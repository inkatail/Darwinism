---
paths:
  - "src/compositor/**"
---
# Compositor & Window Frame Rules (10.9.5)
- **Metrics are not final in the constructor.** `simple_decorator_t` calls `set_tool_bar_joined()`, `set_fullscreen_button_suppressed()` and `set_utility_window()` on the theme *after* `decoration_layout_t` is constructed. Read title bar height, border size, corner radius and button sizes in `resize()`/layout or render passes, as `decoration_layout_t::resize()` does.
- **Two window kinds.** Regular windows (`NSWindow`) and utility panels (`NSPanel` with `NSUtilityWindowMask`) differ in bar height (22pt / 16pt), button artwork, corner radius and enabled buttons. Check both, active and inactive, at 1x and 2x.
- **Joined title bar and tool bar.** The app's tool bar gradient must continue `background_joined` with no visible step, and `separator_joined` stays empty: a joined window has no line between the two.
- **No look values in C++.** Colors, sizes and timings come from the theme. Read `docs/themes/window-frame.md` and `docs/re/RE_SPEC_Mavericks_Chrome.md` before adding a theme key or a `[themed-decoration]` matcher.
- **Formatting.** `decoration/` and `minimize/` keep Wayfire's own layout and are excluded from `clang-format`. Do not reformat them.
- **Testing.** Plugins load only into the exact Wayfire version they were built against. Test in the isolated headless session (`AGENTS.md` §7), never by reloading the user's compositor.
