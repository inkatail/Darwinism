#include "ProgrammerEngine.h"

#include <QHash>
#include <QLocale>
#include <algorithm>
#include <cstdlib>
#include <limits>

namespace {

// Without an entry: the operator is one of the bit keys.
QStringList operatorParts(ProgOp op)
{
    switch (op) {
    case ProgOp::Add: return {QStringLiteral("+")};
    case ProgOp::Subtract: return {QStringLiteral("-")};
    case ProgOp::Multiply: return {QStringLiteral("*")};
    case ProgOp::Divide: return {QStringLiteral("/")};
    case ProgOp::And: return {QStringLiteral("AND")};
    case ProgOp::Or: return {QStringLiteral("OR")};
    case ProgOp::Nor: return {QStringLiteral("NOR")};
    case ProgOp::Xor: return {QStringLiteral("XOR")};
    case ProgOp::ShiftLeft: return {QStringLiteral("<<"), QStringLiteral("1)")};
    case ProgOp::ShiftRight: return {QStringLiteral(">>"), QStringLiteral("1)")};
    case ProgOp::ShiftLeftBy: return {QStringLiteral("<<")};
    case ProgOp::ShiftRightBy: return {QStringLiteral(">>")};
    default: return {};
    }
}

std::optional<ProgOp> operatorFromPart(const QString &part)
{
    static const QHash<QString, ProgOp> operators{
        {QStringLiteral("+"), ProgOp::Add},          {QStringLiteral("-"), ProgOp::Subtract},
        {QStringLiteral("*"), ProgOp::Multiply},     {QStringLiteral("/"), ProgOp::Divide},
        {QStringLiteral("AND"), ProgOp::And},        {QStringLiteral("OR"), ProgOp::Or},
        {QStringLiteral("NOR"), ProgOp::Nor},        {QStringLiteral("XOR"), ProgOp::Xor},
        {QStringLiteral("<<"), ProgOp::ShiftLeftBy}, {QStringLiteral(">>"), ProgOp::ShiftRightBy},
    };
    const auto it = operators.constFind(part);
    return it == operators.cend() ? std::nullopt : std::optional(*it);
}

bool isBitwise(ProgOp op)
{
    return op == ProgOp::And || op == ProgOp::Or || op == ProgOp::Nor || op == ProgOp::Xor;
}

// Whether `pending` is worked out before `next` when both could take the
// number between them.
bool bindsFirst(ProgOp pending, ProgOp next)
{
    switch (pending) {
    case ProgOp::Add:
    case ProgOp::Subtract: return next == ProgOp::Add || next == ProgOp::Subtract || isBitwise(next);
    case ProgOp::Multiply:
    case ProgOp::Divide: return next != ProgOp::ShiftLeftBy && next != ProgOp::ShiftRightBy;
    case ProgOp::ShiftLeftBy:
    case ProgOp::ShiftRightBy: return false;
    default: return isBitwise(next);
    }
}

std::optional<quint64> apply(ProgOp op, quint64 a, quint64 b)
{
    switch (op) {
    case ProgOp::Add: return a + b;
    case ProgOp::Subtract: return a - b;
    case ProgOp::Multiply: return a * b;
    case ProgOp::Divide: return b ? std::optional(a / b) : std::nullopt;
    case ProgOp::And: return a & b;
    case ProgOp::Or: return a | b;
    case ProgOp::Nor: return ~(a | b);
    case ProgOp::Xor: return a ^ b;
    // Only the low six bits of a shift count matter.
    case ProgOp::ShiftLeftBy: return a << (b & 63);
    case ProgOp::ShiftRightBy: return a >> (b & 63);
    default: return std::nullopt;
    }
}

quint64 flip(quint64 value, int groupBits)
{
    // Only the groups up to the highest used one change places.
    quint64 out = 0;
    for (; value; value >>= groupBits)
        out = (out << groupBits) | (value & ((quint64(1) << groupBits) - 1));
    return out;
}

quint64 applyToBits(ProgOp op, quint64 v)
{
    switch (op) {
    case ProgOp::OnesComplement: return ~v;
    case ProgOp::TwosComplement: return ~v + 1;
    case ProgOp::RotateLeft: return (v << 1) | (v >> 63);
    case ProgOp::RotateRight: return (v >> 1) | (v << 63);
    case ProgOp::ByteFlip: return flip(v, 8);
    case ProgOp::WordFlip: return flip(v, 16);
    case ProgOp::ShiftLeft: return v << 1;
    case ProgOp::ShiftRight: return v >> 1;
    default: return v;
    }
}

bool isTwoOperand(ProgOp op)
{
    return op == ProgOp::ShiftLeftBy || op == ProgOp::ShiftRightBy || isBitwise(op)
           || (op >= ProgOp::Add && op <= ProgOp::Divide);
}

} // namespace

std::optional<quint64> evaluateProgrammerEquation(const QStringList &parts)
{
    QList<quint64> values;
    QList<std::optional<ProgOp>> operators; // No operator: an open parenthesis.
    const auto reduce = [&]() {
        const quint64 b = values.takeLast();
        const auto result = apply(*operators.takeLast(), values.takeLast(), b);
        if (result)
            values.append(*result);
        return result.has_value();
    };

    bool wantNumber = true;
    for (QString part : parts) {
        if (const auto op = operatorFromPart(part)) {
            if (wantNumber)
                return std::nullopt;
            while (!operators.isEmpty() && operators.last() && bindsFirst(*operators.last(), *op)) {
                if (!reduce())
                    return std::nullopt;
            }
            operators.append(op);
            wantNumber = true;
            continue;
        }
        if (!wantNumber)
            return std::nullopt;
        if (part.startsWith(u'(')) {
            operators.append(std::nullopt);
            part.remove(0, 1);
        }
        const bool closes = part.endsWith(u')');
        if (closes)
            part.chop(1);
        values.append(std::strtoull(part.toLatin1().constData(), nullptr, 10));
        wantNumber = false;
        if (closes) {
            while (!operators.isEmpty() && operators.last()) {
                if (!reduce())
                    return std::nullopt;
            }
            if (operators.isEmpty())
                return std::nullopt;
            operators.removeLast();
        }
    }
    if (wantNumber)
        return std::nullopt;
    while (!operators.isEmpty()) {
        if (!operators.last())
            operators.removeLast(); // A parenthesis may stay open.
        else if (!reduce())
            return std::nullopt;
    }
    return values.first();
}

ProgrammerEngine::ProgrammerEngine(CalcDisplay &display)
    : m_display(display)
{
}

quint64 ProgrammerEngine::parse(const QString &text, Radix radix)
{
    const QByteArray latin = text.toLatin1();
    // Decimal text goes through a signed conversion and stops at its limit.
    if (radix == Radix::Dec)
        return quint64(std::strtoll(latin.constData(), nullptr, 10));
    return std::strtoull(latin.constData(), nullptr, int(radix));
}

QString ProgrammerEngine::format(quint64 value, Radix radix)
{
    const QString digits = QString::number(value, int(radix)).toUpper();
    return radix == Radix::Hex ? QStringLiteral("0x") + digits : digits;
}

void ProgrammerEngine::refuse() const
{
    if (beep)
        beep();
}

void ProgrammerEngine::activate()
{
    setRpn(m_rpn);
    setRadix(m_radix);
}

void ProgrammerEngine::setRadix(Radix radix)
{
    m_radix = radix;
    m_display.setMode(radix == Radix::Hex   ? CalcDisplay::Mode::Hex
                      : radix == Radix::Oct ? CalcDisplay::Mode::Oct
                                            : CalcDisplay::Mode::Dec);
    m_input = format(m_value, radix);
    m_display.setInteger(m_value, true);
}

void ProgrammerEngine::advanceRadix()
{
    setRadix(m_radix == Radix::Dec ? Radix::Hex : m_radix == Radix::Hex ? Radix::Oct : Radix::Dec);
}

void ProgrammerEngine::setRpn(bool on)
{
    m_rpn = on;
    if (!on) {
        m_equation.clear();
        m_state = State::Initial;
    }
    // Whole numbers carry over from the other modes, others start at zero.
    const Decimal carried = Decimal::fromString(m_display.stringValue());
    if (!(carried == carried.rounded(0)))
        m_display.setInteger(0, false);
    const QString shown = m_display.stringValue();
    m_input = m_radix == Radix::Dec ? shown : m_radix == Radix::Hex ? m_display.hexString() : m_display.octString();
    m_value = parseInput();
}

bool ProgrammerEngine::hasRoomForDigit()
{
    const bool full = m_radix == Radix::Hex ? m_input.size() == 18 : (m_value >> 61) != 0;
    if (!full)
        return true;
    if (m_state == State::Operator || m_state == State::Equals) {
        m_lastOperator.clear();
        m_display.setOperandText(QString());
        m_state = State::Equals;
    }
    if (m_radix != Radix::Dec)
        refuse();
    return false;
}

void ProgrammerEngine::enterDigits(const QString &digits)
{
    if (m_rpn && (m_state == State::Operator || m_state == State::Immediate))
        push(m_input);

    if (m_state == State::Entering) {
        if (!hasRoomForDigit())
            return;
        m_input += digits;
    } else {
        if (m_state != State::Operator)
            m_equation.clear();
        if (m_state == State::Immediate)
            m_display.setOperandText(QString());
        m_input = (m_radix == Radix::Hex ? QStringLiteral("0x") : QString()) + digits;
    }
    m_state = State::Entering;
    m_value = parseInput();
    m_display.setInteger(m_value, true);
}

void ProgrammerEngine::deleteDigit()
{
    if (m_state != State::Entering || m_input.isEmpty())
        return;
    m_input.chop(1);
    m_value = parseInput();
    m_display.setInteger(m_value, true);
}

void ProgrammerEngine::submit()
{
    // A failed equation shows zero: the original writes the error to the
    // display and then replaces it with the number it reads from the message.
    const quint64 result = evaluateProgrammerEquation(m_equation).value_or(0);
    m_display.setInteger(result, false);
    if (m_state == State::Equals) {
        m_equation = {QString::number(result)};
    } else if (m_state == State::Immediate) {
        // Signed decimal digits, whatever the base is.
        m_input = QString::number(qint64(result));
    }
    m_value = result;
}

void ProgrammerEngine::press(ProgOp op)
{
    if (m_rpn && m_state == State::Entered)
        m_state = State::Entering;
    if ((op == ProgOp::Add || op == ProgOp::Multiply) && !hasRoomForDigit())
        return;
    if (m_rpn) {
        performRpn(op, m_state <= State::Entered ? parseInput() : 0);
        m_value = m_display.integerValue();
        return;
    }

    const bool oneBit = op == ProgOp::ShiftLeft || op == ProgOp::ShiftRight;
    if (op == ProgOp::Divide)
        m_display.setOperandText(QStringLiteral("\u00f7"));
    else if (!oneBit)
        m_display.setOperandText(operatorParts(op).first());

    switch (m_state) {
    case State::Operator:
        // A second operator replaces the first.
        if (!m_equation.isEmpty())
            m_equation.removeLast();
        break;
    case State::Initial:
    case State::Entering: {
        const quint64 entry = parseInput();
        m_lastEntry = QString::number(entry);
        m_equation.append(oneBit ? u'(' + m_lastEntry : m_lastEntry);
        if (oneBit)
            m_state = State::Immediate;
        break;
    }
    case State::Equals:
    case State::Immediate:
        if (oneBit) {
            m_equation = {u'(' + QString::number(parse(m_display.stringValue(), Radix::Dec))};
            m_state = State::Immediate;
        } else {
            m_state = State::Operator;
        }
        break;
    case State::Entered: break;
    }

    if (m_state == State::Immediate) {
        m_equation += operatorParts(op);
        submit();
    } else {
        // Sums show their running total.
        if ((op == ProgOp::Add || op == ProgOp::Subtract) && m_equation.size() != 1)
            submit();
        m_equation += operatorParts(op);
        m_state = State::Operator;
        m_lastOperator = operatorParts(op);
    }
    m_value = m_display.integerValue();
}

void ProgrammerEngine::pressBits(ProgOp op)
{
    if (m_rpn && m_state == State::Entered)
        m_state = State::Entering;
    if (m_rpn) {
        performRpn(op, m_state == State::Entering ? parseInput() : 0);
        return;
    }
    quint64 value = 0;
    if (m_state == State::Entering)
        value = parseInput();
    else if (m_state != State::Initial && m_state != State::Entered)
        value = m_display.integerValue();
    m_value = applyToBits(op, value);
    m_display.setInteger(m_value, true);
    m_equation.clear();
    m_input = format(m_value, m_radix);
    m_state = State::Entering;
}

void ProgrammerEngine::equals()
{
    const QString entry = QString::number(parseInput());
    if (m_state == State::Equals) {
        if (!m_lastOperator.isEmpty())
            m_equation << m_lastOperator << m_lastEntry;
    } else if (m_state == State::Entering || m_state == State::Operator) {
        m_lastEntry = entry;
        m_equation.append(entry);
    } else {
        m_equation = {entry};
    }
    m_state = State::Equals;
    m_display.setOperandText(QString());
    submit();
}

void ProgrammerEngine::enter()
{
    if (!m_input.isEmpty() && m_state != State::Initial) {
        push(m_input);
        m_input.clear();
        m_display.setString(QStringLiteral("0"), false);
    }
    m_state = State::Entered;
    m_display.setOperandText(QString());
}

void ProgrammerEngine::clear()
{
    m_input.clear();
    m_value = 0;
    m_lastEntry.clear();
    m_lastOperator.clear();
    m_display.setInteger(0, true);
    if (m_state == State::Equals)
        m_equation.clear();
    m_state = State::Initial;
}

void ProgrammerEngine::clearAll()
{
    clear();
    m_equation.clear();
    m_stack.clear();
    m_display.setOperandText(QString());
}

void ProgrammerEngine::toggleBit(int bit, bool on)
{
    const quint64 weight = quint64(1) << bit;
    m_value = on ? m_display.integerValue() + weight : m_display.integerValue() - weight;
    m_display.setInteger(m_value, true);
    m_equation.clear();
    m_state = State::Entering;
    m_input = format(m_value, m_radix);
}

void ProgrammerEngine::paste(QString text)
{
    const QLocale locale;
    const QString currency = locale.currencySymbol();
    text = text.toLower().remove(locale.groupSeparator());
    if (text.isEmpty())
        return;
    if (m_state == State::Equals || m_state == State::Immediate)
        m_equation.clear();
    // "$5" and "-$5".
    if (text.first(1) == currency)
        text.remove(0, 1);
    else if (text.size() > 1 && text.sliced(1, 1) == currency)
        text.remove(1, 1);

    const auto consistsOf = [&text](QLatin1String allowed) {
        return std::all_of(text.cbegin(), text.cend(), [allowed](QChar c) { return allowed.contains(c); });
    };
    quint64 value;
    if (text.startsWith(u'o'))
        value = parse(text.mid(1), Radix::Oct);
    else if (m_radix == Radix::Hex)
        value = parse(text, Radix::Hex);
    else if (consistsOf(QLatin1String("0123456789")))
        value = parse(text, Radix::Dec);
    else if (consistsOf(QLatin1String("0123456789abcdef")))
        value = parse(text, Radix::Hex);
    else
        value = quint64(qBound(qint64(std::numeric_limits<int>::min()), qint64(parse(text, Radix::Dec)),
                               qint64(std::numeric_limits<int>::max())));

    if (m_rpn && m_state != State::Initial)
        push(m_input);
    m_input = format(value, m_radix);
    m_state = m_rpn ? State::Entered : State::Entering;
    m_value = value;
    m_display.setInteger(value, true);
}

void ProgrammerEngine::push(const QString &text)
{
    m_stack.prepend(QString::number(parse(text, m_radix)));
}

void ProgrammerEngine::showStackValue(const QString &decimal)
{
    m_input = format(parse(decimal, Radix::Dec), m_radix);
    m_value = parseInput();
    m_display.setInteger(m_value, false);
    m_state = State::Initial;
}

void ProgrammerEngine::rollUp()
{
    if (m_stack.isEmpty())
        return;
    m_stack.prepend(QString::number(parseInput()));
    showStackValue(m_stack.takeLast());
}

void ProgrammerEngine::rollDown()
{
    if (m_stack.isEmpty())
        return;
    m_stack.append(QString::number(parseInput()));
    showStackValue(m_stack.takeFirst());
}

void ProgrammerEngine::drop()
{
    showStackValue(m_stack.isEmpty() ? QStringLiteral("0") : m_stack.takeFirst());
}

void ProgrammerEngine::exchange()
{
    if (m_stack.isEmpty())
        return;
    const QString y = m_stack.first();
    m_stack.first() = QString::number(parseInput());
    showStackValue(y);
}

void ProgrammerEngine::performRpn(ProgOp op, quint64 x)
{
    quint64 result;
    if (isTwoOperand(op)) {
        if (m_stack.isEmpty()) {
            refuse();
            return;
        }
        const QString y = m_stack.takeFirst();
        const auto value = apply(op, parse(y, Radix::Dec), x);
        if (!value) {
            // Both operands go back. The decimal text of Y is read in the
            // current base, as in the original.
            m_display.setString(QStringLiteral("DivByZero"), false);
            push(y);
            m_state = State::Operator;
            return;
        }
        result = *value;
    } else {
        result = applyToBits(op, x);
    }
    m_state = State::Operator;
    m_value = result;
    m_input = format(result, m_radix);
    m_display.setInteger(result, false);
}
