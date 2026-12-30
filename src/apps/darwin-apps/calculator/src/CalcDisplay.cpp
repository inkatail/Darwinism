#include "CalcDisplay.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

QString calcErrorText(CalcError error)
{
    switch (error) {
    case CalcError::None: return QString();
    case CalcError::DivisionByZero: return QStringLiteral("Division by zero");
    case CalcError::Underflow: return QStringLiteral("Underflow");
    case CalcError::Overflow: return QStringLiteral("Overflow");
    case CalcError::NaN: return QStringLiteral("Not a number");
    case CalcError::PosInf: return QStringLiteral("Infinity");
    case CalcError::NegInf: return QStringLiteral("-Infinity");
    case CalcError::Error: break;
    }
    return QStringLiteral("Error");
}

namespace {

QString grouped(QString digits)
{
    for (qsizetype i = digits.size() - 3; i > 0; i -= 3)
        digits.insert(i, QLatin1Char(','));
    return digits;
}

// Keeps the first `keep` digits, half-even. Returns true when that made the
// number one digit longer.
bool roundDigits(QString &digits, qsizetype keep)
{
    if (keep >= digits.size())
        return false;
    const QString rest = digits.mid(keep);
    digits.truncate(keep);
    const bool odd = keep > 0 && ((digits.back().unicode() - u'0') & 1);
    const bool tie = rest.front() == u'5' && rest.count(u'0') == rest.size() - 1;
    if (tie ? !odd : rest.front() < u'5')
        return false;
    for (qsizetype i = keep - 1; i >= 0; --i) {
        if (digits[i] != u'9') {
            digits[i] = QChar(digits[i].unicode() + 1);
            return false;
        }
        digits[i] = u'0';
    }
    digits.prepend(u'1');
    return true;
}

void trimZeros(QString &digits)
{
    while (digits.endsWith(u'0'))
        digits.chop(1);
}

// Zeros between the point and the first digit of a number below one.
int leadingZeros(double v)
{
    if (!(v != 0.0 && std::fabs(v) < 1.0))
        return 0;
    char buffer[160];
    std::snprintf(buffer, sizeof(buffer), "%.100f", std::fabs(v));
    int zeros = 0;
    for (const char *c = buffer + 2; *c == '0'; ++c)
        ++zeros;
    return zeros;
}

int precisionForValue(double v, int precision)
{
    const int zeros = leadingZeros(v);
    return zeros > precision ? qMin(zeros + 1, 15) : precision;
}

} // namespace

QString calcFormatDecimal(const Decimal &value, int precision, bool separators)
{
    if (value.isNaN())
        return QStringLiteral("NaN");

    QString digits = value.digits();
    qsizetype point = digits.size() + value.exponent(); // Digits before the point.
    QString out;
    if (std::fabs(value.toDouble()) >= 1e16) {
        if (precision > 0 && roundDigits(digits, precision))
            ++point;
        trimZeros(digits);
        out = digits.left(1);
        if (digits.size() > 1)
            out += u'.' + digits.mid(1);
        out += u'E' + QString::number(point - 1);
    } else {
        if (point < 0) {
            digits.prepend(QString(-point, u'0'));
            point = 0;
        }
        if (digits.size() < point)
            digits += QString(point - digits.size(), u'0');
        if (roundDigits(digits, point + precision))
            ++point;
        QString whole = digits.left(point);
        QString fraction = digits.mid(point);
        trimZeros(fraction);
        if (whole.isEmpty())
            whole = QStringLiteral("0");
        out = separators ? grouped(whole) : whole;
        if (!fraction.isEmpty())
            out += u'.' + fraction;
    }
    return value.isNegative() ? u'-' + out : out;
}

void CalcDisplay::clear()
{
    m_parenthesis = false;
    m_operand.clear();
    clearExponent();
    setString(QStringLiteral("0"), false);
}

void CalcDisplay::setString(const QString &text, bool input)
{
    m_value = text;
    m_input = input;
    m_error = CalcError::None;
}

void CalcDisplay::setInteger(quint64 value, bool input)
{
    setString(QString::number(value), input);
}

void CalcDisplay::setNumber(const Decimal &value)
{
    setString(value.rounded(precisionForValue(value.toDouble(), m_precision)).toString(), false);
}

void CalcDisplay::setExponent(const QString &exponent)
{
    m_exponent = exponent;
    m_exponentVisible = true;
}

void CalcDisplay::clearExponent()
{
    m_exponent.clear();
    m_exponentVisible = false;
}

quint64 CalcDisplay::integerValue() const
{
    return std::strtoull(m_value.toLatin1().constData(), nullptr, 10);
}

double CalcDisplay::doubleValue() const
{
    const Decimal value = Decimal::fromString(m_value);
    return value.isNaN() ? 0.0 : value.toDouble();
}

QString CalcDisplay::hexString() const
{
    return QStringLiteral("0x") + QString::number(integerValue(), 16).toUpper();
}

QString CalcDisplay::octString() const
{
    return QString::number(integerValue(), 8);
}

QString CalcDisplay::withSeparators(const QString &text) const
{
    if (text.contains(u'e'))
        return text;
    const bool negative = text.startsWith(u'-');
    const qsizetype point = text.indexOf(u'.');
    const QString whole = text.mid(negative ? 1 : 0, point < 0 ? -1 : point - (negative ? 1 : 0));
    const Decimal value = Decimal::fromString(whole);
    if (value.isNaN())
        return QStringLiteral("NaN");
    QString out = value.toString();
    if (m_separators)
        out = grouped(out);
    if (point >= 0)
        out += text.mid(point);
    return negative ? u'-' + out : out;
}

QString CalcDisplay::automaticText() const
{
    if (m_input && !m_exponentVisible)
        return withSeparators(m_value.startsWith(u'.') ? u'0' + m_value : m_value);

    const Decimal value = Decimal::fromString(m_value);
    QString out = calcFormatDecimal(value, precisionForValue(value.toDouble(), m_precision), m_separators);
    if (m_exponentVisible && !value.isNaN())
        out += QStringLiteral(" E ") + m_exponent;
    if (m_value.endsWith(u'.'))
        out += u'.';
    return out;
}

QString CalcDisplay::text() const
{
    if (m_error != CalcError::None)
        return calcErrorText(m_error);
    if (m_value.isEmpty())
        return calcErrorText(CalcError::Error);
    switch (m_mode) {
    case Mode::Automatic: return automaticText();
    case Mode::Hex: return hexString();
    case Mode::Oct: return octString();
    case Mode::Dec: break;
    }
    return withSeparators(m_value);
}

QString CalcDisplay::leftText() const
{
    if (m_error != CalcError::None)
        return QString();
    const quint64 value = integerValue();
    switch (m_leftMode) {
    case LeftMode::None: break;
    case LeftMode::Ascii: {
        // The low bytes up to the first zero byte, highest first.
        QByteArray bytes;
        for (quint64 rest = value; (rest & 0xff) != 0; rest >>= 8)
            bytes.prepend(char(rest & 0xff));
        return QString::fromLatin1(bytes);
    }
    case LeftMode::Unicode:
        if (value == 0)
            break;
        if (value >= 0x10000 && value <= 0x10ffff) {
            const char32_t character = char32_t(value);
            return QString::fromUcs4(&character, 1);
        }
        return QString(QChar(char16_t(value)));
    }
    return QString();
}

QString CalcDisplay::stackText(const QString &value) const
{
    switch (m_mode) {
    case Mode::Hex: return QStringLiteral("0x") + QString::number(value.toULongLong(), 16).toUpper();
    case Mode::Oct: return QString::number(value.toULongLong(), 8);
    case Mode::Automatic:
    case Mode::Dec: break;
    }
    return calcFormatDecimal(Decimal::fromString(value), m_precision, m_separators);
}

QString CalcDisplay::copyText() const
{
    switch (m_mode) {
    case Mode::Hex: return hexString();
    case Mode::Oct: return octString();
    case Mode::Automatic:
    case Mode::Dec: break;
    }
    return text();
}
