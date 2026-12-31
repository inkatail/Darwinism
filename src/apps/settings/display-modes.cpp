#include "display-modes.hpp"

#include <QIcon>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>

#include <algorithm>

#include "choices.hpp"
#include "compositor-call.hpp"
#include "confirm-sheet.hpp"

// How long a new mode is shown before it is undone, unless kept. OS X counts
// the same 15 seconds (Display.monitorPanel's _confirmationSecs).
static const int millihertz_per_hertz = 1000;

static ScreenMode mode_from_json(const QJsonObject& json)
{
    ScreenMode mode;
    mode.width = json.value(QStringLiteral("width")).toInt();
    mode.height = json.value(QStringLiteral("height")).toInt();
    mode.refresh = json.value(QStringLiteral("refresh")).toInt();
    mode.preferred = json.value(QStringLiteral("preferred")).toBool();
    return mode;
}

DisplayModes::DisplayModes(Choices& choices, QObject* parent) : QObject(parent), choices(choices)
{
    words = choices.configTable(QStringLiteral("settings")).value(QStringLiteral("words")).toMap();
}

const QList<double>& DisplayModes::scaleStops()
{
    // From everything drawn largest to most room, as the pane's slider had
    // them; OS X offers the scaled modes a Retina display knows.
    static const QList<double> stops = {2.0, 1.75, 1.5, 1.25, 1.0};
    return stops;
}

QString DisplayModes::written(int width, int height, int refresh)
{
    return QStringLiteral("%1x%2@%3").arg(width).arg(height).arg(refresh);
}

void DisplayModes::ask()
{
    ask_compositor(
        QStringLiteral("screen-modes/list"), this, [this](const QJsonObject& answer, const QString& problem) {
        if (!problem.isEmpty())
        {
            qWarning("darwinism-settings: the screens' modes are not known (%s)", qPrintable(problem));
            return;
        }
        QList<ModedScreen> screens;
        for (const QJsonValue& entry : answer.value(QStringLiteral("screens")).toArray())
        {
            const QJsonObject json = entry.toObject();
            ModedScreen screen;
            screen.name = json.value(QStringLiteral("name")).toString();
            screen.description = json.value(QStringLiteral("description")).toString();
            screen.current = mode_from_json(json.value(QStringLiteral("current")).toObject());
            QList<ScreenMode> reported;
            for (const QJsonValue& mode : json.value(QStringLiteral("modes")).toArray())
            {
                reported.append(mode_from_json(mode.toObject()));
            }
            // A built-in panel is offered the usual smaller sizes too.
            screen.modes = offered_modes(screen.name, screen.current, reported);
            screen.vrrSupported = json.value(QStringLiteral("vrr_supported")).toBool();
            screens.append(screen);
        }
        found = screens;
        mirrored = !answer.value(QStringLiteral("mirrored")).toArray().isEmpty();
        emit changed();
    });
}

const ModedScreen* DisplayModes::screenNamed(const QString& name) const
{
    for (const ModedScreen& screen : found)
    {
        if (screen.name == name)
        {
            return &screen;
        }
    }
    return nullptr;
}

ModedScreen* DisplayModes::screenNamed(const QString& name)
{
    for (ModedScreen& screen : found)
    {
        if (screen.name == name)
        {
            return &screen;
        }
    }
    return nullptr;
}

QString DisplayModes::screenValue(const QString& name, const QString& key) const
{
    const QVariantMap all = choices.value(QStringLiteral("display"), QStringLiteral("screens")).toMap();
    return all.value(name).toMap().value(key).toString();
}

void DisplayModes::writeScreenValue(const QString& name, const QString& key, const QString& value)
{
    // The whole table is written: a screen's other keys stay as they are.
    QVariantMap all = choices.value(QStringLiteral("display"), QStringLiteral("screens")).toMap();
    QVariantMap own = all.value(name).toMap();
    if (value.isEmpty())
    {
        own.remove(key);
    }
    else
    {
        own.insert(key, value);
    }
    all.insert(name, own);
    choices.set(QStringLiteral("display"), QStringLiteral("screens"), all);
}

void DisplayModes::applyChanges()
{
    QProcess::startDetached(QStringLiteral("darwinism-reconfigure"), {});
}

ModeChangeAction modeChangeAction(const ScreenMode& mode, const ScreenMode& current, const QString& transform,
                                   bool markedSafe)
{
    // The rate shown for the current mode may be a hair off it.
    if (mode.width == current.width && mode.height == current.height &&
        std::abs(mode.refresh - current.refresh) <= same_rate_millihertz)
    {
        return ModeChangeAction::None;
    }
    // Display.monitorPanel's selectResolutionAtIndex:/refreshHit: (REA,
    // docs/re/RE_SPEC_DisplaysPane.md §4): the width/height thresholds are
    // 1024x720, swapped on a 90/270-rotated screen.
    const bool rotated = transform == QLatin1String("90") || transform == QLatin1String("270") ||
                         transform == QLatin1String("flipped-90") || transform == QLatin1String("flipped-270");
    const int min_width = rotated ? 720 : 1024;
    const int min_height = rotated ? 1024 : 720;
    const bool small = mode.width < min_width || mode.height < min_height;
    if (markedSafe)
    {
        return small ? ModeChangeAction::AskScaledWarning : ModeChangeAction::ApplySilently;
    }
    return ModeChangeAction::AskModeChangeWarning;
}

void DisplayModes::chooseMode(const QString& name, const ScreenMode& mode, QWidget* sheet_parent)
{
    ModedScreen* screen = screenNamed(name);
    if (screen == nullptr)
    {
        return;
    }
    const QString before = screenValue(name, QStringLiteral("mode"));
    const QString wanted = written(mode.width, mode.height, mode.refresh);
    QWidget* host = sheet_parent != nullptr ? sheet_parent->window() : nullptr;

    const ModeChangeAction action =
        modeChangeAction(mode, screen->current, screenValue(name, QStringLiteral("transform")),
                         modeMarkedSafe(name, wanted));
    if (action == ModeChangeAction::None)
    {
        return;
    }

    if (action == ModeChangeAction::ApplySilently || action == ModeChangeAction::AskScaledWarning)
    {
        // A mode already confirmed once: applied without asking, unless it
        // is small enough that applications may not fit — then the
        // scaled-resolution warning asks first.
        if (action == ModeChangeAction::AskScaledWarning && host != nullptr && !warningAsked(host, true))
        {
            emit changed(); // nothing is applied; the list goes back to the mode in use
            return;
        }
        writeScreenValue(name, QStringLiteral("mode"), wanted);
        applyChanges();
        // The compositor is not re-asked afterwards, so the kept mode becomes
        // the cached current one: the pane moves its selection to it, as OS X
        // does once the new setting is confirmed.
        screen->current = mode;
        emit modeKept(name, mode);
        return;
    }

    // A mode not confirmed yet: the mode-change warning asks BEFORE anything
    // is applied (NSBeginAlertSheet with the BlackScreenWarning text); Cancel
    // or Escape leaves the screen as it was.
    if (host != nullptr && !warningAsked(host, false))
    {
        emit changed();
        return;
    }

    writeScreenValue(name, QStringLiteral("mode"), wanted);
    applyChanges();

    // The mode is live now; the confirmation sheet counts down over it, as
    // the re-presented ConfirmationPanel does after the change is applied.
    if (keepAsked(sheet_parent))
    {
        markModeSafe(name, wanted);
        screen->current = mode;
        emit modeKept(name, mode);
    }
    else
    {
        writeScreenValue(name, QStringLiteral("mode"), before);
        applyChanges();
        emit changed();
    }
}

ScreenMode DisplayModes::bestMode(const ModedScreen& screen)
{
    for (const ScreenMode& mode : screen.modes)
    {
        if (mode.preferred)
        {
            return mode;
        }
    }
    return screen.modes.value(0, screen.current);
}

bool DisplayModes::isBest(const ModedScreen& screen)
{
    const ScreenMode best = bestMode(screen);
    return best.width == screen.current.width && best.height == screen.current.height;
}

void DisplayModes::chooseBest(const QString& name)
{
    ModedScreen* screen = screenNamed(name);
    if (screen == nullptr || isBest(*screen))
    {
        return;
    }
    // Without a mode of its own the compositor gives a screen the one it asks for.
    writeScreenValue(name, QStringLiteral("mode"), QString());
    applyChanges();
    screen->current = bestMode(*screen);
    emit modeKept(name, screen->current);
}

// One of the two NSBeginAlertSheet warnings of Display.monitorPanel
// (selectResolutionAtIndex: @0x8122 and @0x7f8a): an OK/Cancel alert hosted
// like the confirmation sheet. scaled=false is the mode-change warning with
// the BlackScreenWarning text; scaled=true is the small-mode warning. True
// when OK was clicked; false on Cancel or Escape.
bool DisplayModes::warningAsked(QWidget* host, bool scaled)
{
    const ConfirmSheetLooks looks = confirmSheetLooks(choices);
    const QString title = scaled ? word("display_scaled_warning_title",
                                        "Are you sure you want to switch to this scaled resolution?")
                                 : word("display_mode_change_title", "About to change the display mode…");
    const QString message = scaled
        ? word("display_scaled_warning",
               "When using this scaled resolution, some applications may not fit entirely on screen.")
        : word("display_black_screen_warning",
               "If your display becomes black, wait 15 seconds or press the Return key to return the display’s "
               "settings to what they are now.");
    // NSBeginAlertSheet shows the presenting application's icon at the left
    // of the texts; the theme's System Preferences icon is that icon here.
    const QPixmap icon = QIcon::fromTheme(QStringLiteral("preferences-system")).pixmap(64, 64);
    auto* alert = new AlertSheet(host, looks, title, message,
                                 {{word("display_cancel_button", "Cancel"), false},
                                  {word("display_ok_button", "OK"), true}},
                                 icon);
    const int answer = alert->exec();
    alert->deleteLater();
    return answer == 1;
}

bool DisplayModes::modeMarkedSafe(const QString& name, const QString& mode) const
{
    const QVariantMap all = choices.value(QStringLiteral("display"), QStringLiteral("screens")).toMap();
    const QStringList safe = all.value(name).toMap().value(QStringLiteral("safe_modes")).toStringList();
    return safe.contains(mode);
}

void DisplayModes::markModeSafe(const QString& name, const QString& mode)
{
    QVariantMap all = choices.value(QStringLiteral("display"), QStringLiteral("screens")).toMap();
    QVariantMap own = all.value(name).toMap();
    QStringList safe = own.value(QStringLiteral("safe_modes")).toStringList();
    if (!safe.contains(mode))
    {
        safe.append(mode);
        own.insert(QStringLiteral("safe_modes"), safe);
        all.insert(name, own);
        choices.set(QStringLiteral("display"), QStringLiteral("screens"), all);
    }
}

bool DisplayModes::keepAsked(QWidget* parent)
{
    QWidget* host = parent != nullptr ? parent->window() : nullptr;
    if (host == nullptr)
    {
        return false;
    }
    auto* sheet = new ConfirmSheet(host, words, confirmSheetLooks(choices));
    const bool kept = sheet->exec();
    sheet->deleteLater();
    return kept;
}

QString DisplayModes::word(const char* key, const char* fallback) const
{
    return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
}
