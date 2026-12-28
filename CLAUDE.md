@AGENTS.md

# Claude Code Project Additions
- Keep `AGENTS.md` as the single cross-tool source of truth; do not duplicate its rules here.
- Path-scoped engineering rules live under `.claude/rules/` and load automatically when working on matching subsystems.
- Work strictly on top of existing uncommitted work unless asked otherwise; keep REA scratchpads out of git (`git status` must stay clean of temp RE notes).
- Never claim a visual or behavioral fix is verified without running the exact build/lint/test suite (`meson compile -C build`, `meson test -C build`, `ruff check`, `qmllint` on modified QML).
