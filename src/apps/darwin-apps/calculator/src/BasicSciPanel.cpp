#include "BasicSciPanel.h"

#include <QLocale>

namespace {
constexpr int kFontSize = 13;
constexpr int kPanelHeight = 197;
constexpr int kBoxWidth = 205;

KeyTitle plain(const QString &text)
{
    return {text, {}, KeyTitle::Plain};
}

KeyTitle raised(const QString &text, const QString &script)
{
    return {text, script, KeyTitle::Superscript};
}

KeyTitle lowered(const QString &text, const QString &script)
{
    return {text, script, KeyTitle::Subscript};
}

KeyTitle inverse(const QString &text)
{
    return raised(text, QStringLiteral("-1"));
}

KeyTitle root(char16_t sign)
{
    return {QString(QChar(sign)), {}, KeyTitle::Root};
}
}

BasicSciPanel::BasicSciPanel(QWidget *parent)
    : QWidget(parent)
    , m_scientificBox(new QWidget(this))
    , m_basicBox(new QWidget(this))
{
    m_scientificBox->setGeometry(0, 0, kBoxWidth, kPanelHeight);
    const auto cell = [](int left, int column, int row) { return QRect(left + 50 * column, 4 + 32 * row, 49, 30); };
    const auto sci = [cell](int column, int row) { return cell(3, column, row); };
    const auto basic = [cell](int column, int row) { return cell(2, column, row); };
    QWidget *const s = m_scientificBox;
    QWidget *const b = m_basicBox;

    m_second = addKey(s, sci(0, 0), plain(QStringLiteral("⇧")), {}, tr("Change some buttons to their inverse functions"));
    m_second->setCheckable(true);
    connect(m_second, &KeyButton::clicked, this, [this](bool on) {
        setSecondFunction(on);
        emit secondFunctionPressed();
    });
    m_leftParenthesis = addOperator(s, sci(1, 0), plain(QStringLiteral("(")), CalcOp::LeftParen, u'(', {});
    m_rightParenthesis = addOperator(s, sci(2, 0), plain(QStringLiteral(")")), CalcOp::RightParen, u')', {});
    addOperator(s, sci(3, 0), plain(QStringLiteral("%")), CalcOp::Percent, u'%', tr("Percent (or press %)"));

    addOperator(s, sci(0, 1), plain(QStringLiteral("1/x")), CalcOp::OneOverX, {},
                tr("Calculate the Inverse of the displayed value"));
    addOperator(s, sci(1, 1), raised(QStringLiteral("x"), QStringLiteral("2")), CalcOp::Squared, {},
                tr("Square the displayed value"));
    addFunction(sci(2, 1),
                {raised(QStringLiteral("x"), QStringLiteral("3")), CalcOp::Cubed, tr("Cube the displayed value")},
                {root(0xe900), CalcOp::Cbrt, tr("Calculate the cube root of the displayed value")});
    addFunction(sci(3, 1),
                {raised(QStringLiteral("y"), QStringLiteral("x")), CalcOp::Power,
                 tr("Raise the displayed value to the power of the next value entered (or press ^)")},
                {root(0xe901), CalcOp::Root,
                 tr("Compute the nth root of the displayed value, where n is the next value entered")});

    addOperator(s, sci(0, 2), plain(QStringLiteral("x!")), CalcOp::Factorial, u'!',
                tr("Calculate the factorial of the displayed value (or press !)"));
    addOperator(s, sci(1, 2), root(0xe902), CalcOp::Sqrt, {}, tr("Calculate the square root of the displayed value"));
    m_angle = addKey(s, sci(2, 2), plain(QString()), {}, tr("Toggle between degrees and radians"));
    connect(m_angle, &KeyButton::clicked, this, &BasicSciPanel::anglePressed);
    addFunction(sci(3, 2),
                {lowered(QStringLiteral("log"), QStringLiteral("2")), CalcOp::Log2,
                 tr("Calculate the base 2 logarithm of the displayed value")},
                {raised(QStringLiteral("2"), QStringLiteral("x")), CalcOp::TwoToX,
                 tr("Calculate 2 to the power of the displayed value")});

    addFunction(sci(0, 3),
                {plain(QStringLiteral("sin")), CalcOp::Sin, tr("Calculate the sine of the displayed value")},
                {inverse(QStringLiteral("sin")), CalcOp::ASin, tr("Calculate the inverse sine of the displayed value")});
    addFunction(sci(1, 3),
                {plain(QStringLiteral("cos")), CalcOp::Cos, tr("Calculate the cosine of the displayed value")},
                {inverse(QStringLiteral("cos")), CalcOp::ACos,
                 tr("Calculate the inverse cosine of the displayed value")});
    addFunction(sci(2, 3),
                {plain(QStringLiteral("tan")), CalcOp::Tan, tr("Calculate the tangent of the displayed value")},
                {inverse(QStringLiteral("tan")), CalcOp::ATan,
                 tr("Calculate the inverse tangent of the displayed value")});
    addFunction(sci(3, 3),
                {lowered(QStringLiteral("log"), QStringLiteral("10")), CalcOp::Log10,
                 tr("Calculate the base 10 logarithm of the displayed value")},
                {raised(QStringLiteral("10"), QStringLiteral("x")), CalcOp::TenToX,
                 tr("Calculate 10 to the power of the displayed value")});

    addFunction(sci(0, 4),
                {plain(QStringLiteral("sinh")), CalcOp::Sinh,
                 tr("Calculate the hyperbolic sine of the displayed value")},
                {inverse(QStringLiteral("sinh")), CalcOp::ASinh,
                 tr("Calculate the inverse hyperbolic sine of the displayed value")});
    addFunction(sci(1, 4),
                {plain(QStringLiteral("cosh")), CalcOp::Cosh,
                 tr("Calculate the hyperbolic cosine of the displayed value")},
                {inverse(QStringLiteral("cosh")), CalcOp::ACosh,
                 tr("Calculate the inverse hyperbolic cosine of the displayed value")});
    addFunction(sci(2, 4),
                {plain(QStringLiteral("tanh")), CalcOp::Tanh,
                 tr("Calculate the hyperbolic tangent of the displayed value")},
                {inverse(QStringLiteral("tanh")), CalcOp::ATanh,
                 tr("Calculate the inverse hyperbolic tangent of the displayed value")});
    // This key and the constant e share the letter. The first one gets it.
    addFunction(sci(3, 4),
                {plain(QStringLiteral("ln")), CalcOp::Ln,
                 tr("Calculate the natural logarithm of the displayed value (or press e)")},
                {raised(QStringLiteral("e"), QStringLiteral("x")), CalcOp::EToX,
                 tr("Calculate e to the power of the displayed value")},
                u'e');

    addOperator(s, sci(0, 5), plain(QStringLiteral("π")), CalcOp::Pi, u'p', tr("Enter pi (3.14159...) (or press p)"));
    addOperator(s, sci(1, 5), plain(QStringLiteral("e")), CalcOp::E, u'e', tr("Enter e (2.71828...)"));
    addOperator(s, sci(2, 5), plain(QStringLiteral("Rand")), CalcOp::Random, {},
                tr("Enter a random number between 0 and 1"));
    KeyButton *exponent = addKey(s, sci(3, 5), plain(QStringLiteral("EE")), u'E',
                                 tr("Exponential notation (or press Shift-E)"));
    connect(exponent, &KeyButton::clicked, this, &BasicSciPanel::exponentPressed);

    const struct {
        const char *title;
        CalcOp op;
        QString toolTip;
    } memory[] = {{"MC", CalcOp::MemoryClear, tr("Clear the memory")},
                  {"M+", CalcOp::MemoryAdd, tr("Add the displayed value to the memory")},
                  {"M-", CalcOp::MemorySubtract, tr("Subtract the displayed value from the memory")},
                  {"MR", CalcOp::MemoryRecall, tr("Recall the value stored in memory")}};
    for (int i = 0; i < 4; ++i) {
        KeyButton *button = addKey(b, basic(i, 0), plain(QLatin1String(memory[i].title)), {}, memory[i].toolTip);
        connect(button, &KeyButton::clicked, this, [this, op = memory[i].op] { emit memoryPressed(op); });
    }

    m_clear = addOperator(b, basic(0, 1), plain(QStringLiteral("C")), CalcOp::Clear, u'\x1b', {});
    KeyButton *sign = addOperator(b, basic(1, 1), plain(QStringLiteral("±")), CalcOp::ChangeSign, u'-',
                                  tr("Negate the displayed value (or press Option-- [minus])"));
    sign->keyNeedsOption = true;
    addOperator(b, basic(2, 1), plain(QStringLiteral("÷")), CalcOp::Divide, u'/', tr("Divide (or press /)"));
    addOperator(b, basic(3, 1), plain(QStringLiteral("×")), CalcOp::Multiply, u'*', tr("Multiply (or press *)"));
    addOperator(b, basic(3, 2), plain(QStringLiteral("−")), CalcOp::Subtract, u'-', tr("Subtract (or press -)"));
    addOperator(b, basic(3, 3), plain(QStringLiteral("+")), CalcOp::Add, u'+', tr("Add (or press +)"));

    for (int digit = 0; digit < 10; ++digit) {
        const QRect frame = digit == 0 ? QRect(2, 164, 99, 30) : basic((digit - 1) % 3, 4 - (digit - 1) / 3);
        m_digits[digit] = addKey(b, frame, plain(QString::number(digit)), QChar(u'0' + digit), {});
        connect(m_digits[digit], &KeyButton::clicked, this, [this, digit] { emit digitPressed(digit); });
    }
    const QString point = QLocale().decimalPoint();
    m_decimal = addKey(b, basic(2, 5), plain(point), u'.', {});
    if (point == QLatin1String(","))
        m_decimal->setPicture(QStringLiteral("comma"));
    connect(m_decimal, &KeyButton::clicked, this, &BasicSciPanel::decimalPressed);

    m_equals = addKey(b, QRect(152, 132, 49, 62), plain(QString()), u'\r', {});
    connect(m_equals, &KeyButton::clicked, this, [this] { emit operatorPressed(m_equalsOp); });

    setSecondFunction(false);
    setRadians(false);
    setRpn(false);
    setScientific(false);
}

KeyButton *BasicSciPanel::addKey(QWidget *box, const QRect &frame, const KeyTitle &title, QChar key,
                                 const QString &toolTip)
{
    auto *button = new KeyButton(title, kFontSize, box);
    button->setGeometry(frame);
    button->setToolTip(toolTip);
    button->key = key;
    m_keys.push_back(button);
    return button;
}

KeyButton *BasicSciPanel::addOperator(QWidget *box, const QRect &frame, const KeyTitle &title, CalcOp op, QChar key,
                                      const QString &toolTip)
{
    KeyButton *button = addKey(box, frame, title, key, toolTip);
    connect(button, &KeyButton::clicked, this, [this, op] { emit operatorPressed(op); });
    return button;
}

void BasicSciPanel::addFunction(const QRect &frame, const Function &first, const Function &second, QChar key)
{
    KeyButton *button = addKey(m_scientificBox, frame, first.title, key, first.toolTip);
    const int index = m_functions.size();
    m_functions.push_back({button, {first, second}});
    connect(button, &KeyButton::clicked, this,
            [this, index] { emit operatorPressed(m_functions[index].functions[m_secondFunction].op); });
}

void BasicSciPanel::setScientific(bool on)
{
    m_scientificBox->setVisible(on);
    m_basicBox->setGeometry(on ? kBoxWidth : 0, 0, kBoxWidth, kPanelHeight);
    setFixedSize(on ? 2 * kBoxWidth : kBoxWidth, kPanelHeight);
}

void BasicSciPanel::setSecondFunction(bool on)
{
    m_secondFunction = on;
    m_second->setChecked(on);
    for (const FunctionKey &key : std::as_const(m_functions)) {
        key.button->setTitle(key.functions[on].title);
        key.button->setToolTip(key.functions[on].toolTip);
    }
}

void BasicSciPanel::setRadians(bool on)
{
    // The key names the mode it switches to.
    m_angle->setTitle(plain(on ? tr("Deg") : tr("Rad")));
}

void BasicSciPanel::setRpn(bool on)
{
    m_equalsOp = on ? CalcOp::Enter : CalcOp::Equals;
    m_equals->setTitle(plain(on ? tr("enter") : QStringLiteral("=")));
    m_clear->setToolTip(on ? tr("Clear (Esc); Clear All (Opt-Esc)") : tr("Clear (Esc)"));
    m_leftParenthesis->setEnabled(!on);
    m_rightParenthesis->setEnabled(!on);
}

KeyButton *BasicSciPanel::keyFor(QChar character, bool option) const
{
    for (KeyButton *button : m_keys)
        if (button->key == character && button->keyNeedsOption == option && button->isEnabled()
            && !button->parentWidget()->isHidden())
            return button;
    return nullptr;
}
