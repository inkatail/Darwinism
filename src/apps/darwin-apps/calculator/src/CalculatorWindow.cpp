#include "CalculatorWindow.h"

#include "BasicSciPanel.h"
#include "CompositorPlace.h"
#include "ConversionData.h"
#include "ConversionSheet.h"
#include "LargeType.h"
#include "LcdWidget.h"
#include "Metal.h"
#include "PaperTape.h"
#include "ProgrammerPanel.h"

#include "AquaApp.h"
#include "AquaTheme.h"

#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QLayout>
#include <QLocale>
#include <QMenuBar>
#include <QPainter>

#include <algorithm>
#include <optional>
#include <utility>

namespace {
constexpr int kSideMargin = 7;
constexpr int kDisplayLeft = 9;
constexpr int kDisplayRight = 8;
constexpr int kDisplayGap = 8;
constexpr int kDisplayHeight = 56;
constexpr int kStackGrowth = 76;
constexpr int kRollStripHeight = 35;
constexpr int kRollColumnWidth = 52;
constexpr int kBottomMargin = 7;
// The Basic mode sits higher when it is entered with the stack already shown.
constexpr int kRpnBasicBottomMargin = 10;
constexpr int kKeysHeight = 197;
constexpr int kMaximumPlaces = 15;
constexpr int kMaximumRecent = 20;
constexpr double kResizeMillisecondsPerPoint = 200 / 150.0;

const char *const kModeKeys[] = {"Basic", "Scientific", "Programmer"};

class MetalContent : public QWidget {
protected:
    void paintEvent(QPaintEvent *) override
    {
        if (Metal::available()) {
            QPainter p(this);
            Metal::drawWindow(p, rect(), -Metal::kTitleHeight, Aqua::Theme::isActive(this));
        }
    }
};

int panelWidth(CalculatorWindow::Mode mode)
{
    switch (mode) {
    case CalculatorWindow::Mode::Scientific: return 409;
    case CalculatorWindow::Mode::Programmer: return ProgrammerPanel::kWidth;
    default: return 204;
    }
}
}

CalculatorWindow::CalculatorWindow(QWidget *parent)
    : Aqua::Window(parent)
    , m_engine(std::make_unique<AlgebraicEngine>(m_display, m_tapeText))
    , m_programmer(m_display)
    , m_bottomMargin(kBottomMargin)
    , m_settings(QStringLiteral("Darwinism"), QStringLiteral("Calculator"))
{
    setTitle(tr("Calculator"));
    titleBar()->setButtonsEnabled(true, true, false);
    Metal::setTitleBar(this);

    m_engine->beep = [this] { beep(); };
    m_programmer.beep = [this] { beep(); };

    buildContent();
    m_tape = std::make_unique<PaperTape>(m_tapeText);
    connect(m_tape.get(), &PaperTape::usableChanged, this, &CalculatorWindow::updateTapeActions);
    connect(m_tape.get(), &PaperTape::closedByUser, this,
            [this] { m_settings.setValue(QStringLiteral("PaperTapeVisibleDefaultsKey"), false); });

    m_resize.setEasingCurve(QEasingCurve::InOutSine);
    connect(&m_resize, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        m_content->setFixedSize(value.toSize());
        layoutContent();
        // From the inside out, or the size hint is the one of the step before.
        m_content->parentWidget()->layout()->activate();
        layout()->activate();
        setFixedSize(sizeHint());
    });
    connect(&m_resize, &QVariantAnimation::finished, this, [this] {
        if (const auto finished = std::exchange(m_resizeFinished, {}))
            finished();
    });

    buildMenus();
    loadSettings();
    publishMenus();
    m_tape->publishMenus();
    restoreFrame(QStringLiteral("Calc_Main_Window"), sizeHint());
}

CalculatorWindow::~CalculatorWindow() = default;

void CalculatorWindow::buildContent()
{
    m_content = new MetalContent;
    m_content->setFocusPolicy(Qt::StrongFocus);

    m_lcd = new LcdWidget(m_display, m_content);
    connect(m_lcd, &LcdWidget::contextMenuRequested, this, &CalculatorWindow::showContextMenu);

    m_keys = new BasicSciPanel(m_content);
    connect(m_keys, &BasicSciPanel::digitPressed, this, [this](int digit) {
        if (!m_engine->enterDigit(digit))
            beep();
        refresh();
    });
    connect(m_keys, &BasicSciPanel::decimalPressed, this, [this] {
        if (!m_engine->enterDecimalPoint())
            beep();
        refresh();
    });
    connect(m_keys, &BasicSciPanel::exponentPressed, this, [this] {
        if (!m_engine->enterExponent())
            beep();
        refresh();
    });
    connect(m_keys, &BasicSciPanel::operatorPressed, this, &CalculatorWindow::press);
    connect(m_keys, &BasicSciPanel::memoryPressed, this, [this](CalcOp op) {
        m_engine->pressMemory(op);
        refresh();
    });
    connect(m_keys, &BasicSciPanel::anglePressed, this, [this] {
        m_engine->setRadians(!m_engine->radians());
        m_settings.setValue(QStringLiteral("degrees"), !m_engine->radians());
        refresh();
    });

    m_programmerKeys = new ProgrammerPanel(m_content);
    m_programmerKeys->hide();
    const auto update = [this](auto action) {
        return [this, action](auto... arguments) {
            (m_programmer.*action)(arguments...);
            refresh();
        };
    };
    connect(m_programmerKeys, &ProgrammerPanel::digitsPressed, this, update(&ProgrammerEngine::enterDigits));
    connect(m_programmerKeys, &ProgrammerPanel::operatorPressed, this, update(&ProgrammerEngine::press));
    connect(m_programmerKeys, &ProgrammerPanel::bitsPressed, this, update(&ProgrammerEngine::pressBits));
    connect(m_programmerKeys, &ProgrammerPanel::clearPressed, this, update(&ProgrammerEngine::clear));
    connect(m_programmerKeys, &ProgrammerPanel::clearAllPressed, this, update(&ProgrammerEngine::clearAll));
    connect(m_programmerKeys, &ProgrammerPanel::bitToggled, this, update(&ProgrammerEngine::toggleBit));
    connect(m_programmerKeys, &ProgrammerPanel::enterPressed, this, [this] {
        if (m_rpn)
            m_programmer.enter();
        else
            m_programmer.equals();
        refresh();
    });
    connect(m_programmerKeys, &ProgrammerPanel::radixChosen, this, &CalculatorWindow::setRadix);
    connect(m_programmerKeys, &ProgrammerPanel::bitsVisibleRequested, this, &CalculatorWindow::setBitsVisible);
    connect(m_programmerKeys, &ProgrammerPanel::characterModeChosen, this, [this](CalcDisplay::LeftMode mode) {
        m_display.setLeftMode(mode);
        m_programmerKeys->setCharacterMode(mode);
        m_settings.setValue(QStringLiteral("Programmer_AltDisplayMode"), mode == CalcDisplay::LeftMode::Ascii ? 4 : 5);
        refresh();
    });

    const struct {
        const char *title;
        CalcOp op;
        QString toolTip;
    } rollKeys[] = {{"x↔y", CalcOp::Exchange, tr("Exchange registers. (Cmd-E)")},
                    {"R↓", CalcOp::RollDown, tr("Roll down. (Cmd-Down)")},
                    {"R↑", CalcOp::RollUp, tr("Roll up. (Cmd-Up)")},
                    {"drop", CalcOp::Drop, tr("Drop. (Cmd-Delete)")}};
    for (const auto &item : rollKeys) {
        auto *button = new KeyButton({QString::fromUtf8(item.title), {}, KeyTitle::Plain}, 13, m_content);
        button->setToolTip(item.toolTip);
        button->hide();
        connect(button, &KeyButton::clicked, this, [this, op = item.op] { rollStack(op); });
        m_rollKeys.push_back(button);
    }

    m_content->setFixedSize(contentSizeFor(m_mode, m_rpn, true));
    setCentralWidget(m_content);
}

QWidget *CalculatorWindow::panel() const
{
    return m_mode == Mode::Programmer ? static_cast<QWidget *>(m_programmerKeys) : m_keys;
}

void CalculatorWindow::beep() const
{
    QApplication::beep();
}

// ---------------------------------------------------------------- layout

int CalculatorWindow::displayHeightFor(Mode mode, bool rpn)
{
    return kDisplayHeight + (rpn ? kStackGrowth + (mode == Mode::Basic ? kRollStripHeight : 0) : 0);
}

QSize CalculatorWindow::contentSizeFor(Mode mode, bool rpn, bool bitsVisible)
{
    const int panelHeight = mode == Mode::Programmer ? ProgrammerPanel::heightFor(bitsVisible) : kKeysHeight;
    return {panelWidth(mode) + 2 * kSideMargin, displayHeightFor(mode, rpn) + kDisplayGap + panelHeight};
}

void CalculatorWindow::layoutContent()
{
    const bool wide = m_mode != Mode::Basic;
    const int width = m_content->width();
    const int displayHeight = kDisplayHeight + (m_rpn ? kStackGrowth : 0);
    m_lcd->setGeometry(kDisplayLeft, 0, width - kDisplayLeft - kDisplayRight - (m_rpn && wide ? kRollColumnWidth : 0),
                       displayHeight);
    for (int i = 0; i < m_rollKeys.size(); ++i) {
        const QPoint origin = wide ? QPoint(width - kSideMargin - kRollColumnWidth + 1, 2 + 32 * i)
                                   : QPoint(kDisplayLeft - 1 + 2 + 50 * i, displayHeight + kRollStripHeight - 30);
        m_rollKeys[i]->setGeometry(QRect(origin, QSize(49, 30)));
    }
    if (m_mode == Mode::Programmer) {
        // The upper row keeps its place below the display while the window
        // changes its height, the keys follow the lower edge.
        const int top = displayHeight + kDisplayGap - kBottomMargin;
        m_programmerKeys->setGeometry(kSideMargin, top, ProgrammerPanel::kWidth,
                                      m_content->height() - kBottomMargin - top);
    } else {
        m_keys->move(kSideMargin, m_content->height() - m_bottomMargin - kKeysHeight);
    }
}

void CalculatorWindow::resizeContent(bool bitsVisible, const std::function<void()> &finished)
{
    m_resize.stop();
    const QSize from = m_content->size();
    const QSize to = contentSizeFor(m_mode, m_rpn, bitsVisible);
    m_resizeFinished = finished;
    m_resize.setStartValue(from);
    m_resize.setEndValue(to);
    const int distance = qMax(qAbs(to.width() - from.width()), qAbs(to.height() - from.height()));
    m_resize.setDuration(isVisible() ? qRound(distance * kResizeMillisecondsPerPoint) : 0);
    layoutContent();
    m_resize.start();
}

void CalculatorWindow::refresh()
{
    const bool programmer = m_mode == Mode::Programmer;
    m_lcd->setBaseVisible(programmer);
    m_lcd->setAngleText(m_mode != Mode::Scientific ? QString() : m_engine->radians() ? tr("Rad") : tr("Deg"));
    m_lcd->setStack(!m_rpn ? QStringList() : programmer ? m_programmer.stack() : m_engine->stack());
    m_keys->setRadians(m_engine->radians());
    if (programmer)
        m_programmerKeys->setValue(m_programmer.value());
    m_clearAction->setEnabled(programmer);
    updateConvertActions();
}

// ----------------------------------------------------------------- modes

// Hands the shown number to the keys that are now in charge.
void CalculatorWindow::enterMode()
{
    if (m_mode == Mode::Programmer) {
        m_programmer.setRpn(m_rpn);
        m_programmer.activate();
        m_programmerKeys->setRpn(m_rpn);
        const int characters = m_settings.value(QStringLiteral("Programmer_AltDisplayMode")).toInt();
        const auto left = characters == 4   ? CalcDisplay::LeftMode::Ascii
                          : characters == 5 ? CalcDisplay::LeftMode::Unicode
                                            : CalcDisplay::LeftMode::None;
        m_display.setLeftMode(left);
        m_programmerKeys->setCharacterMode(left);
        m_display.setMemoryVisible(false);
        m_display.setParenthesisVisible(false);
        return;
    }
    m_display.setMode(CalcDisplay::Mode::Automatic);
    m_display.setLeftMode(CalcDisplay::LeftMode::None);
    m_keys->setRpn(m_rpn);
    const bool hasStack = dynamic_cast<RpnEngine *>(m_engine.get());
    if (hasStack == m_rpn) {
        m_engine->enterNumber(Decimal::fromString(QString::number(m_display.doubleValue(), 'g', 16)));
    } else {
        const Decimal value = m_engine->displayNumber();
        const bool radians = m_engine->radians();
        if (m_rpn)
            m_engine = std::make_unique<RpnEngine>(m_display, m_tapeText);
        else
            m_engine = std::make_unique<AlgebraicEngine>(m_display, m_tapeText);
        m_engine->beep = [this] { beep(); };
        m_engine->setRadians(radians);
        m_engine->enterNumber(value);
        m_display.setParenthesisVisible(false);
        m_display.clearExponent();
        m_display.setOperandText(QString());
    }
}

void CalculatorWindow::setMode(Mode mode)
{
    panel()->hide();
    m_mode = mode;
    m_bottomMargin = mode == Mode::Basic && m_rpn ? kRpnBasicBottomMargin : kBottomMargin;
    for (int i = 0; i < 3; ++i)
        m_modeActions[i]->setChecked(i == int(mode));
    m_settings.setValue(QStringLiteral("ViewDefaultsKey"), QLatin1String(kModeKeys[int(mode)]));

    m_keys->setScientific(mode == Mode::Scientific);
    m_keys->setSecondFunction(false);
    m_shiftFunction = false;
    enterMode();
    if (mode != Mode::Programmer && !m_started) {
        m_started = true;
        m_engine->press(CalcOp::Clear);
    }
    refresh();
    resizeContent(m_programmerKeys->bitsVisible(), [this] { panel()->show(); });
}

void CalculatorWindow::setRpn(bool on)
{
    if (m_rpn == on)
        return;
    m_rpn = on;
    m_rpnAction->setChecked(on);
    m_settings.setValue(QStringLiteral("RPNDefaultsKey"), on);
    enterMode();
    m_lcd->setRpn(on);
    for (KeyButton *button : std::as_const(m_rollKeys))
        button->setVisible(on);
    refresh();
    resizeContent(m_programmerKeys->bitsVisible(), [this] { panel()->show(); });
}

void CalculatorWindow::setRadix(ProgrammerEngine::Radix radix)
{
    m_programmer.setRadix(radix);
    m_programmerKeys->setRadix(radix);
    m_settings.setValue(QStringLiteral("Programmer_InputMode"), int(radix));
    refresh();
}

void CalculatorWindow::setBitsVisible(bool on)
{
    m_settings.setValue(QStringLiteral("Programmer_BinaryIsHidden"), !on);
    if (on) {
        // They appear when there is room for them.
        resizeContent(true, [this] { m_programmerKeys->setBitsVisible(true); });
    } else {
        m_programmerKeys->setBitsVisible(false);
        resizeContent(false);
    }
}

// ------------------------------------------------------------------ keys

void CalculatorWindow::press(CalcOp op)
{
    m_lcd->blink();
    m_engine->press(op);
    refresh();
}

void CalculatorWindow::rollStack(CalcOp op)
{
    if (m_mode != Mode::Programmer)
        m_engine->press(op);
    else if (op == CalcOp::Exchange)
        m_programmer.exchange();
    else if (op == CalcOp::RollDown)
        m_programmer.rollDown();
    else if (op == CalcOp::RollUp)
        m_programmer.rollUp();
    else
        m_programmer.drop();
    refresh();
}

// Keys that work without a button, or light one without pressing it.
bool CalculatorWindow::calculatorKey(QKeyEvent *event, QChar character)
{
    if (event->key() == Qt::Key_Clear || event->key() == Qt::Key_Escape || character == u'c' || character == u'C') {
        m_keys->clearKey()->flash();
        m_engine->press(CalcOp::Clear);
    } else if (event->key() == Qt::Key_Backspace) {
        if (!m_engine->deleteDigit())
            beep();
    } else if (character == u'=') {
        if (!m_rpn) {
            m_keys->equalsKey()->flash();
            press(CalcOp::Equals);
        }
    } else if (character == u'.' || character == u',') {
        m_keys->decimalKey()->flash();
        if (!m_engine->enterDecimalPoint())
            beep();
    } else if (character == u'^') {
        m_engine->press(CalcOp::Power);
    } else if (character == u'/' || character == u'÷') {
        m_keys->keyFor(u'/', false)->flash();
        press(CalcOp::Divide);
    } else if (character.digitValue() >= 0) {
        m_keys->digitKey(character.digitValue())->flash();
        if (!m_engine->enterDigit(character.digitValue()))
            beep();
    } else {
        return false;
    }
    refresh();
    return true;
}

bool CalculatorWindow::programmerKey(QKeyEvent *event, QChar character)
{
    const QChar letter = character.toLower();
    const int digit = character.digitValue() >= 0            ? character.digitValue()
                      : letter >= u'a' && letter <= u'f' ? letter.unicode() - u'a' + 10
                                                             : -1;
    if (event->key() == Qt::Key_Clear) {
        m_programmer.clearAll();
    } else if (event->key() == Qt::Key_Backspace) {
        m_programmer.deleteDigit();
    } else if (character == u'=') {
        m_programmerKeys->enterKey()->flash();
        if (m_rpn)
            m_programmer.enter();
        else
            m_programmer.equals();
    } else if (letter == u'r') {
        m_programmer.advanceRadix();
        setRadix(m_programmer.radix());
    } else if (digit >= 0) {
        m_programmerKeys->digitKey(digit)->flash();
        m_programmer.enterDigits(QString(character));
    } else {
        return false;
    }
    refresh();
    return true;
}

void CalculatorWindow::keyPressEvent(QKeyEvent *event)
{
    const int key = event->key();
    if (key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt || key == Qt::Key_Meta) {
        const Qt::KeyboardModifier own = key == Qt::Key_Shift     ? Qt::ShiftModifier
                                         : key == Qt::Key_Control ? Qt::ControlModifier
                                         : key == Qt::Key_Alt     ? Qt::AltModifier
                                                                  : Qt::MetaModifier;
        updateShiftFunction(event->modifiers() | own);
        return;
    }

    if (event->modifiers() & Qt::ControlModifier) {
        const std::optional<CalcOp> op = key == Qt::Key_Up          ? std::optional(CalcOp::RollUp)
                                         : key == Qt::Key_Down      ? std::optional(CalcOp::RollDown)
                                         : key == Qt::Key_E         ? std::optional(CalcOp::Exchange)
                                         : key == Qt::Key_Backspace ? std::optional(CalcOp::Drop)
                                                                    : std::nullopt;
        if (m_rpn && op)
            rollStack(*op);
        else
            Aqua::Window::keyPressEvent(event);
        return;
    }

    const bool option = event->modifiers() & Qt::AltModifier;
    const QChar character = key == Qt::Key_Return || key == Qt::Key_Enter ? QChar(u'\r')
                            : key == Qt::Key_Escape                      ? QChar(u'\x1b')
                            : event->text().size() == 1                  ? event->text().at(0)
                                                                         : QChar();
    const bool programmer = m_mode == Mode::Programmer;
    if (!(option && character == u'-')
        && (programmer ? programmerKey(event, character) : calculatorKey(event, character)))
        return;
    if (character.isNull()) {
        Aqua::Window::keyPressEvent(event);
        return;
    }
    if (m_rpn && m_mode != Mode::Basic && character == u'\\') {
        m_rollKeys[2]->flash();
        rollStack(CalcOp::RollUp);
        return;
    }
    if (KeyButton *button = programmer ? m_programmerKeys->keyFor(character, option) : m_keys->keyFor(character, option)) {
        button->flash();
        button->click();
        return;
    }
    beep();
}

void CalculatorWindow::keyReleaseEvent(QKeyEvent *event)
{
    const int key = event->key();
    const Qt::KeyboardModifiers own = key == Qt::Key_Shift     ? Qt::ShiftModifier
                                      : key == Qt::Key_Control ? Qt::ControlModifier
                                      : key == Qt::Key_Alt     ? Qt::AltModifier
                                      : key == Qt::Key_Meta    ? Qt::MetaModifier
                                                               : Qt::NoModifier;
    if (own)
        updateShiftFunction(event->modifiers() & ~own);
    else
        Aqua::Window::keyReleaseEvent(event);
}

void CalculatorWindow::updateShiftFunction(Qt::KeyboardModifiers modifiers)
{
    if (m_mode != Mode::Scientific)
        return;
    const auto relevant = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier;
    const bool on = (modifiers & relevant) == Qt::ShiftModifier;
    if (on || m_shiftFunction)
        m_keys->setSecondFunction(on);
    m_shiftFunction = on;
}

void CalculatorWindow::changeEvent(QEvent *event)
{
    // The release of the key goes to another window then.
    if (event->type() == QEvent::ActivationChange && !isActiveWindow())
        updateShiftFunction(Qt::NoModifier);
    Aqua::Window::changeEvent(event);
}

// ----------------------------------------------------------------- menus

void CalculatorWindow::buildMenus()
{
    QMenuBar *bar = menuBar();
    Aqua::AppInfo info;
    info.name = tr("Calculator");
    info.version = QApplication::applicationVersion();
    info.icon = QApplication::windowIcon();
    Aqua::addAppMenu(bar, this, info);

    const auto add = [this](QMenu *menu, const QString &text, const QKeySequence &key, auto action) {
        QAction *item = menu->addAction(text);
        item->setShortcut(key);
        connect(item, &QAction::triggered, this, action);
        return item;
    };
    // Items the original has too but that nothing in it answers to.
    const auto addDead = [](QMenu *menu, const QString &text, const QKeySequence &key = {}) {
        QAction *item = menu->addAction(text);
        item->setShortcut(key);
        item->setEnabled(false);
    };

    QMenu *file = bar->addMenu(tr("File"));
    add(file, tr("Close"), QKeySequence(Qt::CTRL | Qt::Key_W), [this] {
        if (m_tape->isActiveWindow())
            m_tape->close();
        else
            close();
    });
    m_saveTapeAction = add(file, tr("Save Tape As…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S),
                           [this] { m_tape->saveAs(); });
    file->addSeparator();
    add(file, tr("Page Setup…"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_P), [this] { m_tape->pageSetup(this); });
    m_printTapeAction = add(file, tr("Print Tape…"), QKeySequence(Qt::CTRL | Qt::Key_P), [this] { m_tape->print(); });

    QMenu *edit = bar->addMenu(tr("Edit"));
    addDead(edit, tr("Undo"), QKeySequence(Qt::CTRL | Qt::Key_Z));
    addDead(edit, tr("Redo"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z));
    edit->addSeparator();
    addDead(edit, tr("Cut"), QKeySequence(Qt::CTRL | Qt::Key_X));
    add(edit, tr("Copy"), QKeySequence(Qt::CTRL | Qt::Key_C), &CalculatorWindow::copy);
    add(edit, tr("Paste"), QKeySequence(Qt::CTRL | Qt::Key_V), &CalculatorWindow::paste);
    // The original answers Clear only where a responder implements it: the
    // Programmer view, where it clears the entry like the C key.
    m_clearAction = add(edit, tr("Clear"), {}, [this] {
        m_programmer.clear();
        refresh();
    });
    m_clearAction->setEnabled(false);
    addDead(edit, tr("Select All"), QKeySequence(Qt::CTRL | Qt::Key_A));

    QMenu *view = bar->addMenu(tr("View"));
    auto *modes = new QActionGroup(view);
    const QString modeNames[] = {tr("Basic"), tr("Scientific"), tr("Programmer")};
    for (int i = 0; i < 3; ++i) {
        m_modeActions[i] = add(view, modeNames[i], QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_1 + i)),
                               [this, i] { setMode(Mode(i)); });
        m_modeActions[i]->setCheckable(true);
        modes->addAction(m_modeActions[i]);
    }
    view->addSeparator();
    m_separatorsAction = view->addAction(tr("Show Thousands Separators"));
    m_separatorsAction->setCheckable(true);
    connect(m_separatorsAction, &QAction::toggled, this, [this](bool on) {
        m_display.setSeparators(on);
        m_settings.setValue(QStringLiteral("SeparatorsDefaultsKey"), on);
        refresh();
    });
    view->addSeparator();
    m_rpnAction = view->addAction(tr("RPN Mode"));
    m_rpnAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    m_rpnAction->setCheckable(true);
    connect(m_rpnAction, &QAction::toggled, this, &CalculatorWindow::setRpn);
    view->addSeparator();
    QMenu *places = view->addMenu(tr("Decimal Places"));
    auto *placesGroup = new QActionGroup(places);
    for (int i = 0; i <= kMaximumPlaces; ++i) {
        QAction *item = add(places, QString::number(i), {}, [this, i] {
            m_display.setPrecision(i);
            m_settings.setValue(QStringLiteral("PrecisionDefaultsKey_2"), i);
            refresh();
        });
        item->setCheckable(true);
        placesGroup->addAction(item);
        m_placesActions.push_back(item);
    }

    QMenu *convertMenu = bar->addMenu(tr("Convert"));
    m_recentMenu = convertMenu->addMenu(tr("Recent Conversions"));
    convertMenu->addSeparator();
    for (const ConversionCategory &category : ConversionData::categories())
        m_convertActions.push_back(add(convertMenu, category.name + QStringLiteral("…"), {},
                                       [this, id = category.id] { showConversion(id); }));

    // There is no voice to speak with.
    QMenu *speech = bar->addMenu(tr("Speech"));
    addDead(speech, tr("Speak Button Pressed"));
    addDead(speech, tr("Speak Result"));

    QMenu *window = bar->addMenu(tr("Window"));
    add(window, tr("Minimize"), QKeySequence(Qt::CTRL | Qt::Key_M), [this] {
        (m_tape->isActiveWindow() ? static_cast<QWidget *>(m_tape.get()) : this)->showMinimized();
    });
    addDead(window, tr("Zoom"));
    window->addSeparator();
    m_showTapeAction = add(window, tr("Show Paper Tape"), QKeySequence(Qt::CTRL | Qt::Key_T),
                           &CalculatorWindow::toggleTape);
    window->addSeparator();
    add(window, tr("Bring All to Front"), {}, [this] {
        if (m_tape->isVisible())
            m_tape->raise();
        raise();
    });

    Aqua::addHelpMenu(bar, tr("Calculator"),
                      tr("<h2>Calculator Help</h2>"
                         "<p><b>Modes.</b> View › Basic, Scientific or Programmer (⌘1, ⌘2, ⌘3). Hold Shift in "
                         "Scientific mode for the inverse functions.</p>"
                         "<p><b>RPN.</b> View › RPN Mode (⌘R) keeps the numbers on a stack. Type a number, press "
                         "enter, type the next one, then press an operator.</p>"
                         "<p><b>Paper tape.</b> Window › Show Paper Tape (⌘T) lists the calculations.</p>"
                         "<p><b>Converting.</b> The Convert menu converts the displayed value between units.</p>"));

    // Shortcuts work in both windows, also while the shell shows the menus and
    // the menu bar is hidden.
    for (QAction *top : bar->actions()) {
        m_tape->menuBar()->addAction(top);
        for (QAction *item : top->menu()->actions()) {
            if (!item->shortcut().isEmpty()) {
                addAction(item);
                m_tape->addAction(item);
            }
        }
    }
}

void CalculatorWindow::loadSettings()
{
    const int places = m_settings.value(QStringLiteral("PrecisionDefaultsKey_2"), kMaximumPlaces).toInt();
    m_placesActions[places >= 0 && places <= kMaximumPlaces ? places : kMaximumPlaces]->trigger();
    m_engine->setRadians(!m_settings.value(QStringLiteral("degrees"), true).toBool());

    using Radix = ProgrammerEngine::Radix;
    const int radix = m_settings.value(QStringLiteral("Programmer_InputMode")).toInt();
    m_programmer.setRadix(radix == 8 ? Radix::Oct : radix == 10 ? Radix::Dec : Radix::Hex);
    m_programmerKeys->setRadix(m_programmer.radix());
    m_programmerKeys->setBitsVisible(!m_settings.value(QStringLiteral("Programmer_BinaryIsHidden")).toBool());
    m_display.clear();

    for (const QVariant &value : m_settings.value(QStringLiteral("RecentConversionsDefaultsKey_2")).toList()) {
        const QVariantMap map = value.toMap();
        m_recent.push_back({map.value(QStringLiteral("typeKey")).toString(), map.value(QStringLiteral("fromKey")).toString(),
                            map.value(QStringLiteral("toKey")).toString()});
    }
    rebuildRecentConversions();

    const QString mode = m_settings.value(QStringLiteral("ViewDefaultsKey")).toString();
    setMode(mode == QLatin1String(kModeKeys[1])   ? Mode::Scientific
            : mode == QLatin1String(kModeKeys[2]) ? Mode::Programmer
                                                  : Mode::Basic);
    setRpn(m_settings.value(QStringLiteral("RPNDefaultsKey")).toBool());
    m_separatorsAction->setChecked(m_settings.value(QStringLiteral("SeparatorsDefaultsKey")).toBool());
    // The original brings the last value and the tape text back after a quit
    // (window:willEncodeRestorableState:), but closing the window clears them
    // (applicationShouldTerminateAfterLastWindowClosed:). The programmer
    // mode's own representation is not recovered, so the value returns in
    // the decimal modes only, and the next digit starts a new entry.
    const QString restored = m_settings.value(QStringLiteral("LCDStringValueKey")).toString();
    if (!restored.isEmpty() && m_mode != Mode::Programmer) {
        const Decimal value = Decimal::fromString(restored);
        if (!value.isNaN()) {
            m_engine->enterNumber(value);
            m_display.setString(restored, false);
        }
    }
    const QString tapeText = m_settings.value(QStringLiteral("PaperTapeRestorableValue")).toString();
    if (!tapeText.isEmpty())
        m_tapeText.setText(tapeText);
    if (m_settings.value(QStringLiteral("PaperTapeVisibleDefaultsKey")).toBool())
        QMetaObject::invokeMethod(this, &CalculatorWindow::toggleTape, Qt::QueuedConnection);
    updateTapeActions();
}

void CalculatorWindow::closeEvent(QCloseEvent *event)
{
    saveFrame(QStringLiteral("Calc_Main_Window"));
    // A menu quit keeps the last value and the tape text for the next launch,
    // as the original's window:willEncodeRestorableState: does; a plain window
    // close clears them, like applicationShouldTerminateAfterLastWindowClosed:.
    // quit() closes the windows synchronously, so this runs inside the quit.
    if (qApp->property("darwinismMenuQuit").toBool()) {
        m_settings.setValue(QStringLiteral("LCDStringValueKey"), m_display.stringValue());
        m_settings.setValue(QStringLiteral("PaperTapeRestorableValue"), m_tapeText.text());
        qApp->setProperty("darwinismMenuQuit", false);
    } else {
        m_settings.remove(QStringLiteral("LCDStringValueKey"));
        m_settings.remove(QStringLiteral("PaperTapeRestorableValue"));
    }
    m_settings.sync();
    // The tape's own close during this quit is not a user close.
    qApp->setProperty("darwinismQuitting", true);
    Aqua::Window::closeEvent(event);
    if (event->isAccepted()) {
        m_tape->hide();
        QApplication::quit();
    }
}

void CalculatorWindow::copy()
{
    QApplication::clipboard()->setText(m_display.copyText());
}

void CalculatorWindow::paste()
{
    QString text = QApplication::clipboard()->text();
    if (m_mode == Mode::Programmer) {
        if (!text.isEmpty())
            m_programmer.paste(text);
        refresh();
        return;
    }
    // Keep the digits, the minus signs and the first decimal separator.
    const QString point = QLocale().decimalPoint();
    QString number;
    bool hasPoint = false;
    for (const QChar c : std::as_const(text)) {
        if ((c >= u'0' && c <= u'9') || c == u'-')
            number += c;
        else if (point == c && !std::exchange(hasPoint, true))
            number += u'.';
    }
    const Decimal value = Decimal::fromString(number);
    if (value.isNaN())
        return;
    m_engine->enterNumber(value);
    m_display.setNumber(m_engine->displayNumber());
    refresh();
}

void CalculatorWindow::showLargeType()
{
    if (!m_largeType)
        m_largeType = new LargeType(this);
    m_largeType->showText(m_display.doubleValue() == 0 ? QStringLiteral("0") : m_display.text());
}

void CalculatorWindow::showContextMenu(const QPoint &position)
{
    QMenu menu;
    menu.addAction(tr("Large Type"), this, &CalculatorWindow::showLargeType);
    menu.addSeparator();
    QAction *stack = menu.addAction(tr("RPN"));
    stack->setCheckable(true);
    stack->setChecked(m_rpn);
    connect(stack, &QAction::toggled, this, &CalculatorWindow::setRpn);
    menu.exec(position);
}

// ------------------------------------------------------------ paper tape

void CalculatorWindow::toggleTape()
{
    if (m_tape->isVisible()) {
        m_tape->close();
        return;
    }
    // To the right of this window, with the lower edges in line.
    const QRect frame = frameRect();
    m_tape->move(frame.right() + 1 + 20 - m_tape->frameRect().left() + m_tape->x(),
                 frame.bottom() - m_tape->frameRect().bottom() + m_tape->y());
    m_tape->show();
    m_tape->raise();
    // Wayland ignores the move above; the compositor can place the tape.
    placeTapeNextToMainWindow(m_tape.get(), this);
    m_settings.setValue(QStringLiteral("PaperTapeVisibleDefaultsKey"), true);
}

void CalculatorWindow::updateTapeActions()
{
    m_showTapeAction->setText(m_tape->isVisible() ? tr("Hide Paper Tape") : tr("Show Paper Tape"));
    m_saveTapeAction->setEnabled(m_tape->isUsable());
    m_printTapeAction->setEnabled(m_tape->isUsable());
}

// ----------------------------------------------------------- conversions

bool CalculatorWindow::isReadyToConvert() const
{
    return m_mode != Mode::Programmer && !m_engine->isEnteringExponent() && !m_engine->displayNumber().isNaN();
}

void CalculatorWindow::updateConvertActions()
{
    const bool ready = isReadyToConvert();
    for (QAction *item : std::as_const(m_convertActions))
        item->setEnabled(ready);
    // The last two are the separator and Clear Menu.
    const QList<QAction *> recent = m_recentMenu->actions();
    for (int i = 0; i < recent.size() - 2; ++i)
        recent[i]->setEnabled(ready);
}

void CalculatorWindow::showConversion(const QString &category)
{
    const QVector<ConversionCategory> &categories = ConversionData::categories();
    const auto it = std::find_if(categories.cbegin(), categories.cend(),
                                 [&](const ConversionCategory &candidate) { return candidate.id == category; });
    if (it == categories.cend())
        return;
    ConversionSheet sheet(categories, int(it - categories.cbegin()), this);
    for (const Conversion &recent : std::as_const(m_recent)) {
        if (recent.category == category) {
            sheet.selectUnits(recent.from, recent.to);
            break;
        }
    }
    if (sheet.exec() == QDialog::Accepted && sheet.conversionPerformed())
        convert({sheet.categoryId(), sheet.fromUnitId(), sheet.toUnitId()});
}

void CalculatorWindow::convert(const Conversion &conversion)
{
    const ConversionCategory *category = ConversionData::findCategory(conversion.category);
    const ConversionUnit *from = category ? ConversionData::findUnit(*category, conversion.from) : nullptr;
    const ConversionUnit *to = category ? ConversionData::findUnit(*category, conversion.to) : nullptr;
    if (!from || !to || !isReadyToConvert())
        return;
    const Decimal result = ConversionData::convert(*category, *from, *to, m_engine->displayNumber());
    m_engine->enterNumber(result);
    m_display.setNumber(result);

    if (m_recent.isEmpty() || !(m_recent.first() == conversion)) {
        m_recent.removeAll(conversion);
        m_recent.prepend(conversion);
        if (m_recent.size() > kMaximumRecent)
            m_recent.resize(kMaximumRecent);
        saveRecentConversions();
        // The menu may still be busy with the item that was chosen.
        QMetaObject::invokeMethod(this, &CalculatorWindow::rebuildRecentConversions, Qt::QueuedConnection);
    }
    refresh();
}

void CalculatorWindow::saveRecentConversions()
{
    QVariantList list;
    for (const Conversion &conversion : std::as_const(m_recent))
        list.push_back(QVariantMap{{QStringLiteral("typeKey"), conversion.category},
                                   {QStringLiteral("fromKey"), conversion.from},
                                   {QStringLiteral("toKey"), conversion.to}});
    m_settings.setValue(QStringLiteral("RecentConversionsDefaultsKey_2"), list);
}

void CalculatorWindow::rebuildRecentConversions()
{
    m_recentMenu->clear();
    for (const Conversion &conversion : std::as_const(m_recent)) {
        const ConversionCategory *category = ConversionData::findCategory(conversion.category);
        const ConversionUnit *from = category ? ConversionData::findUnit(*category, conversion.from) : nullptr;
        const ConversionUnit *to = category ? ConversionData::findUnit(*category, conversion.to) : nullptr;
        if (from && to)
            m_recentMenu->addAction(tr("%1 to %2").arg(from->name, to->name), this,
                                    [this, conversion] { convert(conversion); });
    }
    m_recentMenu->addSeparator();
    QAction *clear = m_recentMenu->addAction(tr("Clear Menu"));
    clear->setEnabled(!m_recent.isEmpty());
    connect(clear, &QAction::triggered, this, [this] {
        m_recent.clear();
        saveRecentConversions();
        QMetaObject::invokeMethod(this, &CalculatorWindow::rebuildRecentConversions, Qt::QueuedConnection);
    });
    updateConvertActions();
}
