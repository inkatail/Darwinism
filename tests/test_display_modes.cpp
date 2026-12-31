// The mode-change decision of the Displays pane: which dialog (if any)
// precedes applying a chosen mode, per Display.monitorPanel's
// selectResolutionAtIndex: (REA, docs/re/RE_SPEC_DisplaysPane.md §4).
// Pure logic; no dialogs are shown here.

#include <QTest>

#include "display-modes.hpp"
#include "panel-modes.hpp"

namespace
{
class TestDisplayModes : public QObject
{
    Q_OBJECT

  private slots:
    void currentModeIsNoOp()
    {
        const ScreenMode current{1600, 1000, 60000, true};
        // Same size and rate.
        QCOMPARE(modeChangeAction({1600, 1000, 60000, false}, current, QString(), false),
                 ModeChangeAction::None);
        // Rate a hair off (within same_rate_millihertz) is still the same mode.
        QCOMPARE(modeChangeAction({1600, 1000, 60400, false}, current, QString(), false),
                 ModeChangeAction::None);
        QCOMPARE(modeChangeAction({1600, 1000, 59600, false}, current, QString(), false),
                 ModeChangeAction::None);
        // A different rate is a different mode.
        QCOMPARE(modeChangeAction({1600, 1000, 50000, false}, current, QString(), false),
                 ModeChangeAction::AskModeChangeWarning);
        // A different size is a different mode.
        QCOMPARE(modeChangeAction({1280, 800, 60000, false}, current, QString(), false),
                 ModeChangeAction::AskModeChangeWarning);
    }

    void unmarkedModeAsksModeChangeWarning()
    {
        const ScreenMode current{1600, 1000, 60000, true};
        // Big mode, not confirmed yet: the mode-change warning asks first.
        QCOMPARE(modeChangeAction({1280, 800, 60000, false}, current, QString(), false),
                 ModeChangeAction::AskModeChangeWarning);
        // Small mode, not confirmed yet: still the mode-change warning (the
        // scaled warning is only for modes already confirmed once).
        QCOMPARE(modeChangeAction({800, 600, 60000, false}, current, QString(), false),
                 ModeChangeAction::AskModeChangeWarning);
    }

    void markedBigModeAppliesSilently()
    {
        const ScreenMode current{1600, 1000, 60000, true};
        // 1280x800 >= 1024x720: no warning.
        QCOMPARE(modeChangeAction({1280, 800, 60000, false}, current, QString(), true),
                 ModeChangeAction::ApplySilently);
        // Exactly at the threshold is not small.
        QCOMPARE(modeChangeAction({1024, 720, 60000, false}, current, QString(), true),
                 ModeChangeAction::ApplySilently);
        // Larger than current is fine too.
        QCOMPARE(modeChangeAction({1920, 1080, 60000, false}, current, QString(), true),
                 ModeChangeAction::ApplySilently);
    }

    void markedSmallModeAsksScaledWarning()
    {
        const ScreenMode current{1600, 1000, 60000, true};
        // Under 1024 wide.
        QCOMPARE(modeChangeAction({800, 600, 60000, false}, current, QString(), true),
                 ModeChangeAction::AskScaledWarning);
        // Under 720 tall.
        QCOMPARE(modeChangeAction({1280, 700, 60000, false}, current, QString(), true),
                 ModeChangeAction::AskScaledWarning);
        // One pixel under on either axis trips it.
        QCOMPARE(modeChangeAction({1023, 800, 60000, false}, current, QString(), true),
                 ModeChangeAction::AskScaledWarning);
        QCOMPARE(modeChangeAction({1280, 719, 60000, false}, current, QString(), true),
                 ModeChangeAction::AskScaledWarning);
    }

    void rotatedScreenSwapsThresholds()
    {
        const ScreenMode current{1000, 1600, 60000, true};
        // On a 90-rotated screen the thresholds swap: 720 wide, 1024 tall.
        // 800x600 would be small unrotated (800 < 1024) but is big rotated
        // (800 >= 720, 600 < 1024 — still small on height).
        QCOMPARE(modeChangeAction({800, 600, 60000, false}, current, QStringLiteral("90"), true),
                 ModeChangeAction::AskScaledWarning);
        // 800x1100: big rotated (800 >= 720, 1100 >= 1024), small unrotated.
        QCOMPARE(modeChangeAction({800, 1100, 60000, false}, current, QStringLiteral("90"), true),
                 ModeChangeAction::ApplySilently);
        QCOMPARE(modeChangeAction({800, 1100, 60000, false}, current, QString(), true),
                 ModeChangeAction::AskScaledWarning);
        // All four rotated transform names swap the thresholds.
        for (const QString& transform :
             {QStringLiteral("90"), QStringLiteral("270"), QStringLiteral("flipped-90"), QStringLiteral("flipped-270")})
        {
            QCOMPARE(modeChangeAction({800, 1100, 60000, false}, current, transform, true),
                     ModeChangeAction::ApplySilently);
        }
        // "normal" and empty do not.
        QCOMPARE(modeChangeAction({800, 1100, 60000, false}, current, QStringLiteral("normal"), true),
                 ModeChangeAction::AskScaledWarning);
        // Unmarked modes still ask the mode-change warning regardless.
        QCOMPARE(modeChangeAction({800, 1100, 60000, false}, current, QStringLiteral("90"), false),
                 ModeChangeAction::AskModeChangeWarning);
    }

    void writtenFormatMatchesConfig()
    {
        QCOMPARE(DisplayModes::written(1920, 1080, 60000), QStringLiteral("1920x1080@60000"));
        QCOMPARE(DisplayModes::written(800, 600, 59940), QStringLiteral("800x600@59940"));
    }
};
} // namespace

int main(int argc, char** argv)
{
    QCoreApplication application(argc, argv);
    TestDisplayModes test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_display_modes.moc"
