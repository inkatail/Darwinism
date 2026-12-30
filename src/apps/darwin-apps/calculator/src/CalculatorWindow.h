#pragma once

#include "CalcDisplay.h"
#include "CalcEngine.h"
#include "ProgrammerEngine.h"
#include "TapeText.h"

#include "AquaWindow.h"

#include <QSettings>
#include <QVariantAnimation>

#include <functional>
#include <memory>

class BasicSciPanel;
class KeyButton;
class LargeType;
class LcdWidget;
class PaperTape;
class ProgrammerPanel;
class QAction;
class QMenu;

// The main window and what the menus do
// (docs/re/RE_SPEC_Calculator.md, "Runtime window metrics", "Behaviour").
class CalculatorWindow : public Aqua::Window {
    Q_OBJECT
public:
    enum class Mode { Basic, Scientific, Programmer };

    explicit CalculatorWindow(QWidget *parent = nullptr);
    ~CalculatorWindow() override;

    void setMode(Mode mode);
    Mode mode() const { return m_mode; }
    void setRpn(bool on);
    bool rpn() const { return m_rpn; }

    // Size of the content for a mode.
    static QSize contentSizeFor(Mode mode, bool rpn, bool bitsVisible);
    static int displayHeightFor(Mode mode, bool rpn);

    const CalcDisplay &display() const { return m_display; }

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    struct Conversion {
        QString category;
        QString from;
        QString to;

        bool operator==(const Conversion &other) const
        {
            return category == other.category && from == other.from && to == other.to;
        }
    };

    void buildContent();
    void buildMenus();
    void loadSettings();
    QWidget *panel() const;

    void layoutContent();
    // Changes the size step by step. The upper edge stays.
    void resizeContent(bool bitsVisible, const std::function<void()> &finished = {});
    void refresh();
    void beep() const;

    void enterMode();
    void press(CalcOp op);
    void rollStack(CalcOp op);
    bool programmerKey(QKeyEvent *event, QChar character);
    bool calculatorKey(QKeyEvent *event, QChar character);
    void updateShiftFunction(Qt::KeyboardModifiers modifiers);
    void setRadix(ProgrammerEngine::Radix radix);
    void setBitsVisible(bool on);

    void copy();
    void paste();
    void showLargeType();
    void showContextMenu(const QPoint &position);
    void toggleTape();
    void updateTapeActions();

    bool isReadyToConvert() const;
    void updateConvertActions();
    void showConversion(const QString &category);
    void convert(const Conversion &conversion);
    void rebuildRecentConversions();
    void saveRecentConversions();

    CalcDisplay m_display;
    TapeText m_tapeText;
    std::unique_ptr<CalcEngine> m_engine;
    ProgrammerEngine m_programmer;
    Mode m_mode = Mode::Basic;
    bool m_rpn = false;
    bool m_started = false; // Whether the keys have been shown once.
    bool m_shiftFunction = false; // Shift alone holds the inverse functions.
    int m_bottomMargin;

    QSettings m_settings;
    QWidget *m_content = nullptr;
    LcdWidget *m_lcd = nullptr;
    BasicSciPanel *m_keys = nullptr;
    ProgrammerPanel *m_programmerKeys = nullptr;
    QVector<KeyButton *> m_rollKeys;
    std::unique_ptr<PaperTape> m_tape;
    LargeType *m_largeType = nullptr;
    QVariantAnimation m_resize;
    std::function<void()> m_resizeFinished;

    QAction *m_modeActions[3] = {};
    QAction *m_rpnAction = nullptr;
    QAction *m_separatorsAction = nullptr;
    QAction *m_saveTapeAction = nullptr;
    QAction *m_printTapeAction = nullptr;
    QAction *m_showTapeAction = nullptr;
    QAction *m_clearAction = nullptr;
    QVector<QAction *> m_placesActions;
    QVector<QAction *> m_convertActions;
    QMenu *m_recentMenu = nullptr;
    QVector<Conversion> m_recent;
};
