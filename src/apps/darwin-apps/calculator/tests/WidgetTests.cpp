#include "BasicSciPanel.h"
#include "CalculatorWindow.h"
#include "CompositorPlace.h"
#include "KeyButton.h"
#include "LargeType.h"
#include "LcdWidget.h"
#include "Metal.h"
#include "ProgrammerPanel.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QPainter>
#include <QSettings>
#include <QTemporaryDir>

#include <cstdio>

namespace {
int failures = 0;

void check(bool condition, const char *expression, int line)
{
    if (condition)
        return;
    ++failures;
    std::fprintf(stderr, "line %d: CHECK(%s) failed\n", line, expression);
}

#define CHECK(expression) check((expression), #expression, __LINE__)

void checkText(const QString &actual, const QString &expected, int line)
{
    if (actual == expected)
        return;
    ++failures;
    std::fprintf(stderr, "line %d: expected \"%s\", got \"%s\"\n", line, qPrintable(expected), qPrintable(actual));
}

#define CHECK_TEXT(actual, expected) checkText((actual), QStringLiteral(expected), __LINE__)

// The key with this title, at this place in its box if one is given.
KeyButton *findKey(const QWidget &root, const QString &text, const QPoint &at = QPoint(-1, -1))
{
    for (KeyButton *key : root.findChildren<KeyButton *>())
        if (key->title().text == text && (at.x() < 0 || key->pos() == at))
            return key;
    return nullptr;
}

void press(QWidget &root, const QString &text, const QPoint &at = QPoint(-1, -1))
{
    KeyButton *key = findKey(root, text, at);
    if (key)
        key->click();
    else
        std::fprintf(stderr, "no key %s\n", qPrintable(text)), ++failures;
}

void type(QWidget &target, int key, const QString &text = {}, Qt::KeyboardModifiers modifiers = {})
{
    QKeyEvent down(QEvent::KeyPress, key, modifiers, text);
    QApplication::sendEvent(&target, &down);
    QKeyEvent up(QEvent::KeyRelease, key, modifiers, text);
    QApplication::sendEvent(&target, &up);
}

void type(QWidget &target, const char *text)
{
    for (const char *c = text; *c; ++c)
        type(target, *c == '\n' ? int(Qt::Key_Return) : *c >= 'a' && *c <= 'z' ? *c - 32 : *c, QString(QLatin1Char(*c)));
}

QAction *findItem(const CalculatorWindow &window, const QString &text)
{
    for (QAction *top : window.menuBar()->actions())
        for (QAction *item : top->menu()->actions())
            if (item->text() == text)
                return item;
    return nullptr;
}

void testBasicScientificKeys()
{
    BasicSciPanel panel;
    CHECK(panel.size() == QSize(205, 197));
    panel.setScientific(true);
    CHECK(panel.size() == QSize(410, 197));
    CHECK(findKey(panel, QStringLiteral("⇧"))->geometry() == QRect(3, 4, 49, 30));
    CHECK(findKey(panel, QStringLiteral("EE"))->geometry() == QRect(153, 164, 49, 30));
    CHECK(findKey(panel, QStringLiteral("MC"))->geometry() == QRect(2, 4, 49, 30));
    CHECK(findKey(panel, QStringLiteral("0"))->geometry() == QRect(2, 164, 99, 30));
    CHECK(panel.equalsKey()->geometry() == QRect(152, 132, 49, 62));
    CHECK(panel.equalsKey()->parentWidget()->x() == 205);

    // The key names the mode it switches to.
    CHECK(findKey(panel, QStringLiteral("Rad")) != nullptr);
    panel.setRadians(true);
    CHECK(findKey(panel, QStringLiteral("Deg")) != nullptr);

    QVector<CalcOp> pressed;
    QObject::connect(&panel, &BasicSciPanel::operatorPressed, [&](CalcOp op) { pressed.push_back(op); });
    press(panel, QStringLiteral("sin"));
    panel.setSecondFunction(true);
    press(panel, QStringLiteral("sin"));
    CHECK_TEXT(findKey(panel, QStringLiteral("sin"))->title().script, "-1");
    panel.setSecondFunction(false);
    CHECK((pressed == QVector<CalcOp>{CalcOp::Sin, CalcOp::ASin}));

    CHECK(panel.keyFor(u'(', false) != nullptr);
    panel.setRpn(true);
    CHECK(panel.keyFor(u'(', false) == nullptr);
    CHECK_TEXT(panel.equalsKey()->title().text, "enter");
    panel.setRpn(false);
    CHECK_TEXT(panel.equalsKey()->title().text, "=");

    CHECK_TEXT(panel.keyFor(u'e', false)->title().text, "ln");
    CHECK_TEXT(panel.keyFor(u'E', false)->title().text, "EE");
    CHECK_TEXT(panel.keyFor(u'-', false)->title().text, "−");
    CHECK_TEXT(panel.keyFor(u'-', true)->title().text, "±");
    panel.setScientific(false);
    CHECK(panel.keyFor(u'p', false) == nullptr);
}

void testProgrammerKeys()
{
    using Radix = ProgrammerEngine::Radix;
    ProgrammerPanel panel;
    CHECK(panel.size() == QSize(346, 274));
    CHECK(findKey(panel, QStringLiteral("AND"))->geometry() == QRect(3, 8, 53, 29));
    CHECK(findKey(panel, QStringLiteral("Word Flip"))->geometry() == QRect(3, 163, 108, 29));
    CHECK(findKey(panel, QStringLiteral("F"))->geometry() == QRect(202, 8, 41, 29));
    CHECK(findKey(panel, QStringLiteral("1"))->geometry() == QRect(118, 132, 41, 29));
    CHECK(findKey(panel, QStringLiteral("0"))->geometry() == QRect(160, 163, 41, 29));
    CHECK(panel.enterKey()->geometry() == QRect(249, 163, 95, 29));
    panel.grab(); // Lays out the hidden widget.
    CHECK(panel.enterKey()->parentWidget()->pos() == QPoint(-1, 79));
    panel.setBitsVisible(false);
    panel.resize(ProgrammerPanel::kWidth, ProgrammerPanel::heightFor(false));
    panel.grab();
    CHECK(panel.enterKey()->parentWidget()->pos() == QPoint(-1, 23));
    CHECK(findKey(panel, QStringLiteral("Show Binary")) != nullptr);

    const auto enabled = [&](const char *title) { return findKey(panel, QLatin1String(title))->isEnabled(); };
    panel.setRadix(Radix::Oct);
    CHECK(enabled("7") && !enabled("8") && !enabled("A") && !enabled("FF") && enabled("00"));
    panel.setRadix(Radix::Dec);
    CHECK(enabled("9") && !enabled("A") && !enabled("FF"));
    panel.setRadix(Radix::Hex);
    CHECK(enabled("A") && enabled("FF"));

    CHECK_TEXT(panel.keyFor(u'\x1b', false)->title().text, "C");
    CHECK_TEXT(panel.keyFor(u'\x1b', true)->title().text, "AC");
    CHECK_TEXT(panel.keyFor(u'~', false)->title().text, "XOR");
    CHECK_TEXT(panel.keyFor(u'!', false)->title().text, "RoR");

    const auto segments = panel.findChildren<KeySegments *>();
    CHECK(segments.size() == 2);
    CHECK(segments[0]->geometry() == QRect(2, 2, 99, 19) && segments[0]->count() == 2);
    CHECK(segments[1]->geometry() == QRect(256, 2, 87, 19) && segments[1]->count() == 3);
    CHECK(segments[1]->selectedTag() == 16);
}

void testBits()
{
    CHECK(BitField::bitFrame(63) == QRect(8, 5, 10, 13));
    CHECK(BitField::bitFrame(31) == QRect(8, 27, 10, 13));
    CHECK(BitField::bitFrame(22).width() == 12 && BitField::bitFrame(9).width() == 12);
    CHECK(BitField::bitFrame(0) == QRect(328, 27, 10, 13));

    BitField bits;
    bits.setValue(0x8);
    QVector<QPair<int, bool>> toggled;
    QObject::connect(&bits, &BitField::bitToggled, [&](int bit, bool on) { toggled.push_back({bit, on}); });
    const auto mouse = [&](QEvent::Type type, const QPoint &at) {
        QMouseEvent event(type, QPointF(at), QPointF(at), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&bits, &event);
    };
    for (int bit : {3, 40}) {
        mouse(QEvent::MouseButtonPress, BitField::bitFrame(bit).center());
        mouse(QEvent::MouseButtonRelease, BitField::bitFrame(bit).center());
    }
    // Let go outside the digit: nothing happens.
    mouse(QEvent::MouseButtonPress, BitField::bitFrame(5).center());
    mouse(QEvent::MouseMove, QPoint(0, 0));
    mouse(QEvent::MouseButtonRelease, QPoint(0, 0));
    CHECK((toggled == QVector<QPair<int, bool>>{{3, false}, {40, true}}));
}

void testDisplayRows()
{
    CalcDisplay display;
    LcdWidget lcd(display);
    display.setNumber(Decimal(7));
    lcd.setRpn(true);
    lcd.setStack({QStringLiteral("1"), QStringLiteral("2")});
    CHECK((lcd.rows() == QStringList{QString(), QStringLiteral("2"), QStringLiteral("1"), QStringLiteral("7")}));
    lcd.setStack({QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("4")});
    CHECK(lcd.rows().size() == 5);
}

void testNinePart()
{
    // Corners of one colour, edges and middle of others.
    QImage picture(6, 6, QImage::Format_ARGB32_Premultiplied);
    picture.fill(Qt::blue);
    QPainter p(&picture);
    p.fillRect(2, 2, 2, 2, Qt::green);
    p.fillRect(0, 0, 2, 2, Qt::red);
    p.fillRect(4, 4, 2, 2, Qt::red);
    p.end();
    QImage output(30, 20, QImage::Format_ARGB32_Premultiplied);
    output.fill(Qt::black);
    p.begin(&output);
    Metal::drawNinePart(p, QRectF(5, 5, 20, 10), picture, 2, 2, 2, 2);
    p.end();
    CHECK(output.pixelColor(5, 5) == QColor(Qt::red) && output.pixelColor(6, 6) == QColor(Qt::red));
    CHECK(output.pixelColor(7, 5) == QColor(Qt::blue) && output.pixelColor(22, 14) == QColor(Qt::blue));
    CHECK(output.pixelColor(7, 7) == QColor(Qt::green) && output.pixelColor(22, 12) == QColor(Qt::green));
    CHECK(output.pixelColor(24, 14) == QColor(Qt::red));
    CHECK(output.pixelColor(4, 5) == QColor(Qt::black) && output.pixelColor(25, 14) == QColor(Qt::black));
}

void testSizes()
{
    using Mode = CalculatorWindow::Mode;
    CHECK(CalculatorWindow::contentSizeFor(Mode::Basic, false, true) == QSize(218, 261));
    CHECK(CalculatorWindow::contentSizeFor(Mode::Basic, true, true) == QSize(218, 372));
    CHECK(CalculatorWindow::contentSizeFor(Mode::Scientific, false, true) == QSize(423, 261));
    CHECK(CalculatorWindow::contentSizeFor(Mode::Scientific, true, true) == QSize(423, 337));
    CHECK(CalculatorWindow::contentSizeFor(Mode::Programmer, false, false) == QSize(360, 282));
    CHECK(CalculatorWindow::contentSizeFor(Mode::Programmer, false, true) == QSize(360, 338));

    CHECK(LargeType::fontSizeFor(100, 1440) == 200);
    CHECK(LargeType::fontSizeFor(1280, 1440) == 72);
}

void testWindow()
{
    using Mode = CalculatorWindow::Mode;
    CalculatorWindow window;
    const auto shown = [&] { return window.display().text(); };
    CHECK(window.mode() == Mode::Basic && !window.rpn());
    CHECK(window.centralWidget()->size() == QSize(218, 261));
    CHECK(!findItem(window, QStringLiteral("Clear"))->isEnabled());

    type(window, "1.5+2=");
    CHECK_TEXT(shown(), "3.5");
    type(window, Qt::Key_Minus, QStringLiteral("-"), Qt::AltModifier);
    CHECK_TEXT(shown(), "-3.5");
    type(window, "c12");
    type(window, Qt::Key_Backspace);
    CHECK_TEXT(shown(), "1");

    // The inverse functions stay as long as Shift is held alone.
    window.setMode(Mode::Scientific);
    CHECK_TEXT(shown(), "1");
    auto *keys = window.findChild<BasicSciPanel *>();
    QKeyEvent down(QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier);
    QApplication::sendEvent(&window, &down);
    CHECK(keys->secondFunction());
    QKeyEvent up(QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier);
    QApplication::sendEvent(&window, &up);
    CHECK(!keys->secondFunction());

    CHECK(findItem(window, QStringLiteral("Length…"))->isEnabled());
    type(window, "c26");
    window.setMode(Mode::Programmer);
    CHECK_TEXT(shown(), "0x1A");
    CHECK(!findItem(window, QStringLiteral("Length…"))->isEnabled());
    type(window, "r");
    CHECK_TEXT(shown(), "32");
    type(window, "rr");
    type(window, "cf&3\n");
    CHECK_TEXT(shown(), "0x3");

    // Edit › Clear is answered only in Programmer mode, where it clears the
    // entry like the C key (HexadecimalController clear:, RE_SPEC_Calculator).
    QAction *clearItem = findItem(window, QStringLiteral("Clear"));
    CHECK(clearItem->isEnabled());
    type(window, "ff");
    CHECK_TEXT(shown(), "0xFF");
    clearItem->trigger();
    CHECK_TEXT(shown(), "0x0");
    type(window, "3");

    // The stack mode takes the shown number along.
    window.setMode(Mode::Basic);
    CHECK(!clearItem->isEnabled());
    CHECK_TEXT(shown(), "3");
    window.setRpn(true);
    CHECK(window.centralWidget()->size() == QSize(218, 372));
    type(window, "\n4*");
    CHECK_TEXT(shown(), "12");
    window.setRpn(false);
    CHECK_TEXT(shown(), "12");

    // Paste keeps digits, minus signs and the first point.
    QApplication::clipboard()->setText(QStringLiteral("$ -1,234.5x6.7"));
    findItem(window, QStringLiteral("Paste"))->trigger();
    CHECK_TEXT(shown(), "-1234.567");
    findItem(window, QStringLiteral("Copy"))->trigger();
    CHECK_TEXT(QApplication::clipboard()->text(), "-1234.567");

    CHECK(!findItem(window, QStringLiteral("Save Tape As…"))->isEnabled());
    findItem(window, QStringLiteral("Show Paper Tape"))->trigger();
    CHECK(findItem(window, QStringLiteral("Save Tape As…"))->isEnabled());
    CHECK(findItem(window, QStringLiteral("Hide Paper Tape")) != nullptr);

    // The tape opens 20 pt right of the main window, lower edges in line.
    CHECK(tapeFrameNextTo(QRectF(531, 258.5, 218, 283), QSizeF(228, 292)) == QRectF(769, 249.5, 228, 292));

    // Large Type opens centred on the screen's visible frame, wherever the
    // main window stands.
    CHECK(largeTypeFrameCenteredOn(QRectF(0, 0, 1280, 800), QSizeF(326, 236)) == QRectF(477, 282, 326, 236));
    CHECK(largeTypeFrameCenteredOn(QRectF(0, 25, 1280, 775), QSizeF(326, 236)) == QRectF(477, 294.5, 326, 236));
}

void testRestoredSettings()
{
    // The window before saved what it did.
    QSettings settings(QStringLiteral("Darwinism"), QStringLiteral("Calculator"));
    settings.setValue(QStringLiteral("ViewDefaultsKey"), QStringLiteral("Scientific"));
    settings.setValue(QStringLiteral("RPNDefaultsKey"), true);
    settings.setValue(QStringLiteral("PrecisionDefaultsKey_2"), 2);
    settings.sync();
    CalculatorWindow window;
    CHECK(window.mode() == CalculatorWindow::Mode::Scientific && window.rpn());
    CHECK(window.centralWidget()->size() == QSize(423, 337));
    CHECK(window.display().precision() == 2);
}

void testRestoredValue()
{
    // The last value comes back after a quit, and the next digit starts a
    // new entry rather than appending to it.
    QSettings settings(QStringLiteral("Darwinism"), QStringLiteral("Calculator"));
    settings.setValue(QStringLiteral("ViewDefaultsKey"), QStringLiteral("Basic"));
    settings.setValue(QStringLiteral("RPNDefaultsKey"), false);
    settings.setValue(QStringLiteral("LCDStringValueKey"), QStringLiteral("42"));
    settings.setValue(QStringLiteral("PaperTapeRestorableValue"), QStringLiteral("1 + 1 = 2"));
    settings.sync();
    {
        CalculatorWindow window;
        CHECK_TEXT(window.display().stringValue(), "42");
        type(window, "5");
        CHECK_TEXT(window.display().stringValue(), "5");
        // Quitting from the menu saves the current value for the next launch.
        findItem(window, QStringLiteral("Quit Calculator"))->trigger();
        window.close();
    }
    QSettings saved(QStringLiteral("Darwinism"), QStringLiteral("Calculator"));
    CHECK_TEXT(saved.value(QStringLiteral("LCDStringValueKey")).toString(), "5");
    // A plain window close clears the saved state again.
    {
        CalculatorWindow window;
        window.close();
    }
    QSettings cleared(QStringLiteral("Darwinism"), QStringLiteral("Calculator"));
    CHECK(!cleared.contains(QStringLiteral("LCDStringValueKey")));
    CHECK(!cleared.contains(QStringLiteral("PaperTapeRestorableValue")));
    cleared.remove(QStringLiteral("LCDStringValueKey"));
    cleared.remove(QStringLiteral("PaperTapeRestorableValue"));
    cleared.sync();
    qApp->setProperty("darwinismMenuQuit", false);
    qApp->setProperty("darwinismQuitting", false);
}
}

int main(int argc, char **argv)
{
    QApplication application(argc, argv);
    // Leave the settings of whoever runs the tests alone.
    QTemporaryDir settings;
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));

    testBasicScientificKeys();
    testProgrammerKeys();
    testBits();
    testDisplayRows();
    testNinePart();
    testSizes();
    testWindow();
    testRestoredSettings();
    testRestoredValue();
    if (failures != 0) {
        std::fprintf(stderr, "%d calculator widget test(s) failed\n", failures);
        return 1;
    }
    std::puts("All calculator widget tests passed");
    return 0;
}
