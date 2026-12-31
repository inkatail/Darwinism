# <Part>: 10.9.5 against the port

<!-- Copy to RE_SPEC_<PART>.md, delete what does not apply, and add a row to PARITY.md. -->

## Status and gaps

Level N (see [PARITY.md](PARITY.md)), audited on YYYY-MM-DD. Keep this short and current: what works, what is
missing, what is `[UNKNOWN]`. The full table is §3. Correct findings in place; the history is in git.

## 1. Artifacts

| Artifact | Version | SHA-256 | Where |
|---|---|---|---|
| | | | package, path in the workspace, database |

Which process or framework draws it, and how that was established:

## 2. What it does

Findings, each with a label and its evidence (address, nib, resource):

- **[VERIFIED]** ... (`-[Class method]` @0x...)
- **[INFERRED]** ... because ...
- **[UNKNOWN]** ... Tried: ... Would be answered by: ...

## 3. Gaps

| Original | Evidence | Port (`file:line`) | Change needed | Done |
|---|---|---|---|---|
| | | | | |

## 4. States covered

Mark each: in the spec, implemented, compared with a reference. Write "n/a: why" or "open"
instead of leaving one empty. What each means: "What to check: the whole app" in
`docs/mavericks-porting.md`.

| | Spec | Port | Compared |
|---|---|---|---|
| All windows, panels, sheets, alerts (one row for each nib) | | | |
| Preferences: every pane, control, default and effect | | | |
| Menu bar: every item, submenu, shortcut, alternate, enabled state, action | | | |
| Context, pop-up, Dock and extra menus | | | |
| Toolbar and its customizing | | | |
| Launch, reopen, close, quit, restore | | | |
| Mouse, dragging, gestures | | | |
| Keyboard and focus outside the menus | | | |
| Undo, clipboard, find, print, share | | | |
| Files, open and save panels | | | |
| Notifications, badge, other programs | | | |
| Window size, resizing, layout | | | |
| Fonts, colors | | | |
| Active and inactive window | | | |
| Pressed, hover, disabled, focused | | | |
| Aqua and Graphite | | | |
| 1x and 2x | | | |
| Animations, sounds | | | |
| Empty and error states | | | |
| Settings kept (`NSUserDefaults`) | | | |
| Icon, About, document types, Help | | | |

## 5. Checks

Tests that pin the facts; date, command and result of each comparison; differences that remain, and why.
