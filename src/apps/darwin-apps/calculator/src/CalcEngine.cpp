#include "CalcEngine.h"

#include "TapeText.h"

#include <QRandomGenerator>
#include <cmath>

namespace {

constexpr double kPi = 3.141592653589793;
constexpr double kHalfPi = 1.570796326794897;
constexpr int kImmediate = 99; // Precedence of functions applied at once.
constexpr int kScale = 14; // Decimals kept by the decimal operations.
constexpr int kTapePrecision = 16;

Decimal fromDouble(double v)
{
    return Decimal::fromString(QString::asprintf("%.16g", v));
}

QString numberText(const Decimal &value)
{
    return calcFormatDecimal(value, kTapePrecision, false);
}

bool isWhole(double v)
{
    double whole;
    return std::modf(v, &whole) == 0.0;
}

bool isMultiple(double degrees, double offset)
{
    return isWhole(degrees) && std::fmod(degrees - offset, 180.0) == 0.0;
}

} // namespace

QString CalcEngine::Number::tapeText() const
{
    if (tape.isEmpty())
        return numberText(value);
    return parenthesis ? u'(' + tape + u')' : tape;
}

CalcEngine::CalcEngine(CalcDisplay &display, TapeText &tape)
    : m_display(display)
    , m_tape(tape)
{
}

int CalcEngine::operandCount(CalcOp op)
{
    switch (op) {
    case CalcOp::Add:
    case CalcOp::Subtract:
    case CalcOp::Multiply:
    case CalcOp::Divide:
    case CalcOp::Power:
    case CalcOp::Root: return 2;
    case CalcOp::Random:
    case CalcOp::Pi:
    case CalcOp::E: return 0;
    default: return 1;
    }
}

int CalcEngine::precedence(CalcOp op)
{
    switch (op) {
    case CalcOp::LeftParen:
    case CalcOp::RightParen: return 0;
    case CalcOp::Add:
    case CalcOp::Subtract: return 3;
    case CalcOp::Multiply:
    case CalcOp::Divide: return 4;
    case CalcOp::Power:
    case CalcOp::Root: return 5;
    default: return kImmediate;
    }
}

QString CalcEngine::name(CalcOp op)
{
    switch (op) {
    case CalcOp::Add: return QStringLiteral("+");
    case CalcOp::Subtract: return QStringLiteral("-");
    case CalcOp::Multiply: return QStringLiteral("*");
    case CalcOp::Divide: return QStringLiteral("/");
    case CalcOp::Power: return QStringLiteral("y^x");
    case CalcOp::Root: return QStringLiteral("xrty");
    default: return QString();
    }
}

CalcEngine::Number CalcEngine::evaluate(CalcOp op, const QVector<Number> &operands) const
{
    const Decimal a = operands.isEmpty() ? Decimal() : operands.first().value;
    const Decimal b = operands.isEmpty() ? Decimal() : operands.last().value;
    const QString at = operands.isEmpty() ? QString() : operands.first().tapeText();
    const QString bt = operands.isEmpty() ? QString() : operands.last().tapeText();
    const double x = a.toDouble();

    const auto decimal = [](const Decimal &value, const QString &tape) {
        return Number{value.rounded(kScale), tape};
    };
    const auto real = [](double v, const QString &tape) {
        if (std::isinf(v))
            throw Failure{v < 0 ? CalcError::NegInf : CalcError::PosInf};
        return Number{fromDouble(v), tape};
    };
    const auto call = [&at](const char *function) { return QLatin1String(function) + u'(' + at + u')'; };
    // Angles carry a degree sign on the tape.
    const auto angleCall = [&](const char *function) {
        return QLatin1String(function) + u'(' + at + (m_radians ? QString() : QStringLiteral("\u00ba")) + u')';
    };
    const double angle = m_radians ? x : x * kPi / 180.0;
    const double toUnit = m_radians ? 1.0 : 180.0;
    const double perUnit = m_radians ? 1.0 : kPi;

    switch (op) {
    case CalcOp::Add: return decimal(a + b, at + QStringLiteral(" + ") + bt);
    case CalcOp::Subtract: return decimal(a - b, at + QStringLiteral(" - ") + bt);
    case CalcOp::Multiply: return decimal(a * b, at + QStringLiteral(" * ") + bt);
    case CalcOp::Divide: return decimal(a / b, at + QStringLiteral(" / ") + bt);
    case CalcOp::OneOverX: return decimal(Decimal(1) / a, QStringLiteral("1/") + at);
    case CalcOp::Squared: return decimal(a * a, QStringLiteral("pow(%1,2)").arg(at));
    case CalcOp::Cubed: return decimal(a * a * a, QStringLiteral("pow(%1,3)").arg(at));

    case CalcOp::Power: return real(std::pow(x, b.toDouble()), QStringLiteral("pow(%1,%2)").arg(at, bt));
    case CalcOp::Root: {
        const double index = b.toDouble();
        const QString tape = QStringLiteral("pow(%1,1/%2)").arg(at, bt);
        if (x >= 0.0)
            return real(std::pow(x, 1.0 / index), tape);
        // A negative number has a root only for an odd whole index.
        if (isWhole(index) && std::fmod(index, 2.0) != 0.0)
            return real(-std::pow(-x, 1.0 / index), tape);
        return Number{Decimal::nan(), QString()};
    }
    case CalcOp::Sqrt: return real(std::sqrt(x), QStringLiteral("pow(%1,1/2)").arg(at));
    case CalcOp::Cbrt: {
        const double root = std::pow(std::fabs(x), 0.3333333333333333);
        return real(x < 0.0 ? -root : root, QStringLiteral("pow(%1,1/3)").arg(at));
    }
    case CalcOp::ChangeSign: return real(-x, QString::asprintf("%.16g", -x));
    case CalcOp::Percent:
        return real(operands.size() == 1 ? x / 100.0 : x * (b.toDouble() / 100.0), u'%' + bt);
    case CalcOp::Factorial: {
        const QString tape = at + u'!';
        if (x == 0.0)
            return Number{Decimal(1), QStringLiteral("0!")};
        if (x > 170.0)
            throw Failure{CalcError::Overflow};
        if (x < 0.0)
            return Number{Decimal::nan(), QString()};
        if (!isWhole(x))
            return real(std::tgamma(x + 1.0), tape);
        double product = 1.0;
        for (double factor = x; factor > 1.0; factor -= 1.0)
            product *= factor;
        return real(product, tape);
    }

    // The exact zeros and poles are tested before the floating point function
    // gets a chance to miss them.
    case CalcOp::Sin:
        if (m_radians ? isWhole(x / kPi) : isMultiple(x, 0))
            return Number{Decimal(), call("sin")};
        return real(std::sin(angle), angleCall("sin"));
    case CalcOp::Cos:
        if (m_radians ? isWhole((x - kHalfPi) / kPi) : isMultiple(x, 90))
            return Number{Decimal(), call("cos")};
        return real(std::cos(angle), angleCall("cos"));
    case CalcOp::Tan:
        if (m_radians ? isWhole((x - kHalfPi) / kPi) : isMultiple(x, 90))
            return Number{Decimal::nan(), QString()};
        if (m_radians ? isWhole(x / kPi) : isMultiple(x, 0))
            return Number{Decimal(), angleCall("tan")};
        return real(std::tan(angle), angleCall("tan"));
    case CalcOp::ASin: return real(std::asin(x) * toUnit / perUnit, angleCall("asin"));
    case CalcOp::ACos: return real(std::acos(x) * toUnit / perUnit, angleCall("acos"));
    case CalcOp::ATan: return real(std::atan(x) * toUnit / perUnit, angleCall("atan"));

    case CalcOp::Sinh: return real(std::sinh(x), call("sinh"));
    case CalcOp::Cosh: return real(std::cosh(x), call("cosh"));
    case CalcOp::Tanh: return real(std::tanh(x), call("tanh"));
    case CalcOp::ASinh: return real(std::asinh(x), call("asinh"));
    case CalcOp::ACosh: return real(std::acosh(x), call("acosh"));
    case CalcOp::ATanh: return real(std::atanh(x), call("atanh"));
    case CalcOp::Log10: return real(std::log10(x), call("log_10"));
    case CalcOp::Log2: return real(std::log2(x), call("log_2"));
    case CalcOp::Ln: return real(std::log(x), call("ln"));
    case CalcOp::TenToX: return real(std::pow(10.0, x), QStringLiteral("pow(10,%1)").arg(at));
    case CalcOp::TwoToX: return real(std::exp2(x), QStringLiteral("pow(2,%1)").arg(at));
    case CalcOp::EToX: return real(std::exp(x), QStringLiteral("pow(e,%1)").arg(at));

    case CalcOp::Pi: return Number{fromDouble(kPi), QString()};
    case CalcOp::E: return Number{fromDouble(2.718281828459045), QString()};
    case CalcOp::Random: {
        const float r = float(QRandomGenerator::global()->generate() >> 1);
        return Number{fromDouble(double(r * 4.6566129e-10f)), QString()};
    }
    default: break;
    }
    return operands.isEmpty() ? Number{} : operands.last();
}

void CalcEngine::handleFailure(const Failure &failure)
{
    clear();
    m_display.setError(failure.error);
    m_hasError = true;
}

void CalcEngine::refuse() const
{
    if (beep)
        beep();
}

void CalcEngine::clear()
{
    m_hasError = false;
    m_lastNumber.reset();
}

bool CalcEngine::enterDigit(int digit)
{
    if (m_exponent) {
        if (m_exponent->size() == 3)
            return false;
        *m_exponent += QString::number(digit);
        showExponent();
        return true;
    }
    m_input += QString::number(digit);
    m_display.setString(m_input, true);
    return true;
}

bool CalcEngine::deleteDigit()
{
    if (m_exponent && !m_exponent->isEmpty()) {
        m_exponent->chop(1);
        showExponent();
        return true;
    }
    if (m_input.isEmpty())
        return false;
    m_input.chop(1);
    if (!m_input.isEmpty()) {
        m_display.setString(m_input, true);
    } else {
        enterNumber(Decimal());
        m_display.setNumber(Decimal());
    }
    return true;
}

bool CalcEngine::enterDecimalPoint()
{
    if (m_exponent)
        return false;
    if (m_input.isEmpty())
        m_input = QStringLiteral("0");
    if (m_input.contains(u'.'))
        return false;
    m_input += u'.';
    m_display.setString(m_input, true);
    return true;
}

bool CalcEngine::enterExponent()
{
    if (m_exponent)
        return false;
    m_exponent = QString();
    showExponent();
    return true;
}

void CalcEngine::showExponent()
{
    m_display.setExponent(QString::number(m_exponent->toInt()));
}

void CalcEngine::enterNumber(const Decimal &value)
{
    if (m_exponent) {
        *m_exponent = QString::number(int(value.toDouble()));
        showExponent();
        return;
    }
    numberToken(value);
    m_input.clear();
}

void CalcEngine::commitInput()
{
    if (!m_input.isEmpty())
        enterNumber(Decimal::fromString(m_input));
}

bool CalcEngine::completeExponent(CalcOp op)
{
    if (!m_exponent)
        return true;
    if (op == CalcOp::ChangeSign) {
        if (m_exponent->startsWith(u'-'))
            m_exponent->remove(0, 1);
        else
            m_exponent->prepend(u'-');
        showExponent();
        return false;
    }
    m_display.clearExponent();
    const int power = m_exponent->toInt();
    m_exponent.reset();
    const Decimal mantissa = m_input.isEmpty() ? displayNumber() : Decimal::fromString(m_input);
    enterNumber(mantissa.scaledByPowerOf10(power).rounded(kScale));
    m_display.setNumber(displayNumber());
    return true;
}

void CalcEngine::press(CalcOp op)
{
    if (m_exponent) {
        if (!completeExponent(op))
            return;
    } else {
        commitInput();
    }

    switch (op) {
    case CalcOp::Clear: clear(); return;
    case CalcOp::Pi:
    case CalcOp::E:
    case CalcOp::Random:
        enterNumber(evaluate(op, {}).value);
        m_display.setNumber(displayNumber());
        return;
    default: operatorToken(op);
    }
}

void CalcEngine::pressMemory(CalcOp op)
{
    const bool changes = op == CalcOp::MemoryAdd || op == CalcOp::MemorySubtract;
    if (m_hasError && changes) {
        refuse();
        return;
    }
    completeExponent(CalcOp::Clear);
    if (changes) {
        commitInput();
        const Decimal shown = displayNumber();
        m_memory = (op == CalcOp::MemoryAdd ? m_memory + shown : m_memory - shown).rounded(kScale);
        m_display.setMemoryVisible(true);
    } else if (op == CalcOp::MemoryClear) {
        m_memory = Decimal();
        m_display.setMemoryVisible(false);
    } else if (op == CalcOp::MemoryRecall) {
        enterNumber(m_memory);
        m_display.setNumber(m_memory);
    }
}

Decimal CalcEngine::displayNumber() const
{
    return m_input.isEmpty() ? lastValue() : Decimal::fromString(m_input);
}

AlgebraicEngine::AlgebraicEngine(CalcDisplay &display, TapeText &tape)
    : CalcEngine(display, tape)
    , m_postfix{Item{Number{}}}
{
}

void AlgebraicEngine::clear()
{
    CalcEngine::clear();
    m_lastToken = Token::None;
    m_lastFunction.reset();
    m_openParentheses = 0;
    m_operators.clear();
    m_postfix = {Item{Number{}}};
    m_display.clear();
}

bool AlgebraicEngine::enterExponent()
{
    if (!CalcEngine::enterExponent())
        return false;
    m_lastFunction.reset();
    return true;
}

Decimal AlgebraicEngine::lastValue() const
{
    return !m_postfix.isEmpty() && m_postfix.last().number ? m_postfix.last().number->value : Decimal();
}

void AlgebraicEngine::numberToken(const Decimal &value)
{
    m_hasError = false;
    // Without an operator in between, the new number takes the last one's place.
    if ((m_lastToken != Token::Operator || m_operators.isEmpty()) && !m_postfix.isEmpty())
        m_postfix.removeLast();
    m_postfix.append(Item{Number{value, QString()}});
    m_lastToken = Token::Number;
}

void AlgebraicEngine::operatorToken(CalcOp op)
{
    if (m_hasError) {
        refuse();
        return;
    }
    if (op == CalcOp::Equals) {
        equals();
    } else if (op == CalcOp::LeftParen) {
        if (m_lastToken == Token::Number) {
            refuse();
            return;
        }
        ++m_openParentheses;
        m_operators.append(op);
        m_display.setParenthesisVisible(true);
    } else if (op == CalcOp::RightParen) {
        if (m_openParentheses == 0) {
            refuse();
            return;
        }
        closeParenthesis();
    } else if (precedence(op) == kImmediate) {
        unary(op);
    } else {
        binary(op);
    }
}

int AlgebraicEngine::topPrecedence() const
{
    return m_operators.isEmpty() ? 0 : precedence(m_operators.last());
}

void AlgebraicEngine::binary(CalcOp op)
{
    // A second operator replaces the first.
    if (m_lastToken == Token::Operator && !m_operators.isEmpty())
        m_operators.removeLast();
    if (topPrecedence() >= precedence(op)) {
        do {
            m_postfix.append(Item{std::nullopt, m_operators.takeLast()});
        } while (topPrecedence() >= precedence(op));
        evaluateAll();
        updateTape();
    }
    m_operators.append(op);
    m_lastFunction = op;
    m_display.setOperandText(name(op));
    m_lastToken = Token::Operator;
    m_lastOperator = op;
}

void AlgebraicEngine::unary(CalcOp op)
{
    // Right after a binary operator the function works on a copy of the first
    // operand: 9 + sqrt adds 3 to 9.
    if (m_lastToken == Token::Operator && m_lastOperator != CalcOp::Equals && !m_postfix.isEmpty())
        m_postfix.append(m_postfix.last());

    QVector<Number> operands;
    if (!m_postfix.isEmpty() && m_postfix.last().number)
        operands.append(*m_postfix.takeLast().number);
    // Percent also looks at the number before, without using it up.
    if (op == CalcOp::Percent && !m_postfix.isEmpty() && m_postfix.last().number)
        operands.prepend(*m_postfix.last().number);
    try {
        accept(evaluate(op, operands));
    } catch (const Failure &failure) {
        handleFailure(failure);
    }
}

void AlgebraicEngine::closeParenthesis()
{
    if (!m_operators.contains(CalcOp::LeftParen)) {
        // An operator typed right after "(" took its place.
        m_openParentheses = 0;
        m_display.setParenthesisVisible(false);
        return;
    }
    --m_openParentheses;
    CalcOp op = m_operators.takeLast();
    if (op != CalcOp::LeftParen) {
        for (; op != CalcOp::LeftParen; op = m_operators.takeLast())
            m_postfix.append(Item{std::nullopt, op});
        if (Number *result = evaluateAll())
            result->parenthesis = true;
        updateTape();
        if (!m_operators.isEmpty()) {
            m_lastFunction.reset();
            if (m_operators.last() != CalcOp::LeftParen)
                m_lastFunction = m_operators.last();
            m_display.setOperandText(m_lastFunction ? name(*m_lastFunction) : QString());
        }
    }
    m_display.setParenthesisVisible(m_openParentheses > 0);
}

void AlgebraicEngine::equals()
{
    while (m_openParentheses > 0)
        closeParenthesis();
    if (m_operators.isEmpty()) {
        // Pressing = again repeats the last operation.
        if (m_lastNumber && m_lastFunction && m_postfix.size() == 1) {
            m_postfix.append(Item{*m_lastNumber});
            m_postfix.append(Item{std::nullopt, *m_lastFunction});
        }
    } else {
        while (!m_operators.isEmpty())
            m_postfix.append(Item{std::nullopt, m_operators.takeLast()});
    }
    const Number *result = evaluateAll();
    const QString text = result ? numberText(result->value) : calcErrorText(CalcError::Error);
    updateTape();
    m_tape.completeEquation(text);
    m_display.setOperandText(QString());
    m_lastToken = Token::Operator;
    m_lastOperator = CalcOp::Equals;
}

CalcEngine::Number *AlgebraicEngine::evaluateAll()
{
    QVector<Number> values;
    std::optional<Number> last;
    try {
        while (!m_postfix.isEmpty()) {
            const Item item = m_postfix.takeFirst();
            if (item.number) {
                last = item.number;
                values.append(*item.number);
                continue;
            }
            QVector<Number> operands;
            for (int i = 0; i < operandCount(item.op); ++i) {
                // A missing operand repeats the last number.
                const Number missing{last ? last->value : Decimal(), QString()};
                operands.prepend(values.isEmpty() ? missing : values.takeLast());
            }
            values.append(evaluate(item.op, operands));
        }
    } catch (const Failure &failure) {
        handleFailure(failure);
        return nullptr;
    }
    std::optional<Number> result;
    if (!values.isEmpty())
        result = values.takeLast();
    if (last)
        m_lastNumber = Number{last->value, QString()};
    for (const Number &rest : std::as_const(values))
        m_postfix.append(Item{rest});
    return accept(result);
}

CalcEngine::Number *AlgebraicEngine::accept(const std::optional<Number> &result)
{
    if (!result)
        return nullptr;
    if (result->value.isNaN()) {
        m_hasError = true;
        m_display.setError(CalcError::NaN);
        return nullptr;
    }
    m_postfix.append(Item{*result});
    m_display.setNumber(result->value);
    return &*m_postfix.last().number;
}

void AlgebraicEngine::updateTape()
{
    if (m_postfix.size() == 1) {
        m_tape.setCurrentEquation(m_postfix.first().number->tapeText());
    } else if (m_postfix.size() == 2 && m_operators.size() == 1) {
        m_tape.setCurrentEquation(m_postfix.first().number->tapeText() + name(m_operators.last())
                                  + m_postfix.last().number->tapeText());
    }
}

void RpnEngine::clear()
{
    CalcEngine::clear();
    m_display.clear();
}

bool RpnEngine::enterDigit(int digit)
{
    if (m_lastIsResult) {
        if (m_lastNumber)
            m_stack.prepend(*m_lastNumber);
        m_lastIsResult = false;
    }
    return CalcEngine::enterDigit(digit);
}

bool RpnEngine::enterExponent()
{
    m_lastIsResult = false;
    return CalcEngine::enterExponent();
}

QStringList RpnEngine::stack() const
{
    QStringList out;
    for (const Number &number : m_stack)
        out.append(number.value.toString());
    return out;
}

Decimal RpnEngine::lastValue() const
{
    return m_lastNumber ? m_lastNumber->value : Decimal();
}

void RpnEngine::numberToken(const Decimal &value)
{
    m_hasError = false;
    m_lastNumber = Number{value, QString()};
    m_lastIsResult = false;
}

void RpnEngine::show()
{
    m_display.setNumber(displayNumber());
}

void RpnEngine::operatorToken(CalcOp op)
{
    if (op == CalcOp::Drop) {
        m_hasError = false;
        m_lastIsResult = false;
        m_lastNumber = m_stack.isEmpty() ? Number{} : m_stack.takeFirst();
        show();
        return;
    }
    if (m_hasError) {
        refuse();
        return;
    }
    const Number x = m_lastNumber.value_or(Number{});
    switch (op) {
    case CalcOp::Enter:
        m_stack.prepend(x);
        show();
        return;
    case CalcOp::Exchange:
        if (m_stack.isEmpty())
            return;
        m_lastNumber = m_stack.first();
        m_stack.first() = x;
        break;
    case CalcOp::RollUp:
        m_stack.prepend(x);
        m_lastNumber = m_stack.takeLast();
        break;
    case CalcOp::RollDown:
        m_stack.append(x);
        m_lastNumber = m_stack.takeFirst();
        break;
    default: apply(op); return;
    }
    m_lastIsResult = false;
    show();
}

void RpnEngine::apply(CalcOp op)
{
    if (op == CalcOp::Equals || op == CalcOp::LeftParen || op == CalcOp::RightParen
        || operandCount(op) - 1 > m_stack.size()) {
        refuse();
        return;
    }
    const Number x = m_lastNumber.value_or(Number{});
    QVector<Number> operands{x};
    QString equation;
    if (operandCount(op) == 2) {
        const Number y = m_stack.takeFirst();
        operands.prepend(y);
        // The original writes X first, then Y.
        equation = x.tapeText() + name(op) + y.tapeText();
    } else if (op == CalcOp::Percent && !m_stack.isEmpty()) {
        operands.prepend(m_stack.first());
    }

    Number result;
    try {
        result = evaluate(op, operands);
    } catch (const Failure &failure) {
        handleFailure(failure);
        return;
    }
    if (result.value.isNaN()) {
        m_hasError = true;
        m_display.setError(CalcError::NaN);
        return;
    }
    m_tape.setCurrentEquation(equation.isEmpty() ? result.tapeText() : equation);
    m_tape.completeEquation(numberText(result.value));
    m_lastNumber = Number{result.value, QString()};
    m_lastIsResult = true;
    show();
}
