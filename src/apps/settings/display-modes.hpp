// The screens' modes, as the compositor reports them, and the writing of a
// chosen one. No widgets of its own: the Displays pane draws its controls as
// OS X 10.9 does (docs/re/RE_SPEC_DisplaysPane.md), and this class only knows
// the modes, the config keys and the confirmation sheet a mode change asks
// for.
//
// A mode is chosen in the config ([display.screens.NAME] mode), applied by
// darwinism-reconfigure, which rewrites the compositor's settings; the
// compositor reloads them on change.

#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include "panel-modes.hpp"

class Choices;
class QWidget;

struct ModedScreen
{
    QString name;
    QString description;
    ScreenMode current;
    QList<ScreenMode> modes;
    bool vrrSupported = false;
};

Q_DECLARE_METATYPE(ScreenMode)

// What the mode-change flow does with a chosen mode, before any dialog is
// shown (Display.monitorPanel's selectResolutionAtIndex:, REA in
// docs/re/RE_SPEC_DisplaysPane.md §4). Pure decision, no side effects.
enum class ModeChangeAction
{
    // The mode is the current one (within same_rate_millihertz): nothing.
    None,
    // A mode already confirmed once, big enough: apply silently.
    ApplySilently,
    // A mode already confirmed once but small (apps may not fit): the
    // scaled-resolution warning asks first, then apply silently on OK.
    AskScaledWarning,
    // A mode not confirmed yet: the mode-change warning asks first, then
    // the mode goes live and the confirmation sheet counts down over it.
    AskModeChangeWarning,
};

// The action for `mode` on screen `name`, given the config's `transform`
// and `safe_modes` for that screen and the screen's `current` mode.
// Thresholds are 1024x720, swapped on a 90/270-rotated screen.
ModeChangeAction modeChangeAction(const ScreenMode& mode, const ScreenMode& current, const QString& transform,
                                  bool markedSafe);

class DisplayModes : public QObject
{
    Q_OBJECT

  public:
    DisplayModes(Choices& choices, QObject* parent = nullptr);

    // Asks the compositor for every screen's modes; changed() follows.
    void ask();

    const QList<ModedScreen>& screens() const { return found; }
    // Whether some screen now shows another one's picture.
    bool mirroring() const { return mirrored; }
    const ModedScreen* screenNamed(const QString& name) const;
    ModedScreen* screenNamed(const QString& name);

    // The mode string as the config writes it: "1920x1080@60000".
    static QString written(int width, int height, int refresh);

    QString screenValue(const QString& name, const QString& key) const;
    void writeScreenValue(const QString& name, const QString& key, const QString& value);

    // Rewrites the compositor's settings from the choices, so a written key
    // takes hold without logging out.
    void applyChanges();

    // Asks before a mode change and applies it, as OS X 10.9 does
    // (Display.monitorPanel's selectResolutionAtIndex:/refreshHit:, REA in
    // docs/re/RE_SPEC_DisplaysPane.md §4): a mode not confirmed yet gets the
    // mode-change warning (OK/Cancel) first, then the mode goes live and the
    // confirmation sheet counts down over it — Revert (or the count running
    // out, or Return) puts the earlier one back. A mode already confirmed
    // once is written without asking, unless it is small enough (under
    // 1024x720, swapped on a rotated screen) that applications may not fit —
    // then the scaled-resolution warning asks first. Apple's separate
    // safe-mode flag is not exposed by the compositor IPC yet.
    void chooseMode(const QString& name, const ScreenMode& mode, QWidget* sheet_parent);

    // The mode the screen asks for, and whether it has that size now.
    static ScreenMode bestMode(const ModedScreen& screen);
    static bool isBest(const ModedScreen& screen);
    // Best for display: applied without a question, as bestForRadioHit: does.
    void chooseBest(const QString& name);

    // The scales on offer for a scaled screen, from everything drawn largest
    // to most room; "Best for display" is no entry here (scale "auto").
    static const QList<double>& scaleStops();

  signals:
    void changed();
    // A mode was kept: the pane re-reads what the screen shows now.
    void modeKept(const QString& name, const ScreenMode& mode);

  private:
    // The confirmation sheet of ConfirmationPanel.nib: 390x158, the title,
    // the body, the countdown and Revert/Confirm, hosted as an overlay
    // attached under the window's title bar (no title bar or traffic lights
    // of its own, as the original's document-modal panel has none when
    // sheeted). True when Confirm was clicked; false on Revert, Return,
    // Escape or the count running out.
    bool keepAsked(QWidget* parent);
    // The NSBeginAlertSheet warning before a change: scaled=false is the
    // mode-change warning (BlackScreenWarning text), scaled=true the
    // small-mode warning. True on OK, false on Cancel or Escape.
    bool warningAsked(QWidget* host, bool scaled);
    bool modeMarkedSafe(const QString& name, const QString& mode) const;
    void markModeSafe(const QString& name, const QString& mode);
    QString word(const char* key, const char* fallback) const;

    Choices& choices;
    QVariantMap words;
    QList<ModedScreen> found;
    bool mirrored = false;
};
