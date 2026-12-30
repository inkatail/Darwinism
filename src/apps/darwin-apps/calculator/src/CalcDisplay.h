#pragma once

#include "Decimal.h"

#include <QString>

enum class CalcError { None, DivisionByZero, Underflow, Overflow, NaN, PosInf, NegInf, Error };

QString calcErrorText(CalcError error);

// A finite result as the display shows it: at most `precision` decimals,
// half-even, without trailing zeros. From 1e16 it turns scientific and
// `precision` counts significant digits.
QString calcFormatDecimal(const Decimal &value, int precision, bool separators);

// What the LCD holds. The engines write to it, the window reads from it.
// The programmer mode keeps an unsigned integer in decimal digits here
// whatever base it shows.
class CalcDisplay {
public:
    enum class Mode { Automatic, Hex, Oct, Dec };
    enum class LeftMode { None, Ascii, Unicode };

    void clear();
    // Digits as they are being typed, or a result when `input` is false.
    void setString(const QString &text, bool input);
    void setInteger(quint64 value, bool input);
    // A result, rounded to the chosen precision.
    void setNumber(const Decimal &value);
    void setExponent(const QString &exponent);
    void clearExponent();
    void setError(CalcError error) { m_error = error; }

    void setMode(Mode mode) { m_mode = mode; }
    Mode mode() const { return m_mode; }
    void setLeftMode(LeftMode mode) { m_leftMode = mode; }
    LeftMode leftMode() const { return m_leftMode; }
    void setPrecision(int places) { m_precision = places; }
    int precision() const { return m_precision; }
    void setSeparators(bool on) { m_separators = on; }
    bool separators() const { return m_separators; }

    void setOperandText(const QString &text) { m_operand = text; }
    QString operandText() const { return m_operand; }
    void setParenthesisVisible(bool on) { m_parenthesis = on; }
    bool parenthesisVisible() const { return m_parenthesis; }
    void setMemoryVisible(bool on) { m_memory = on; }
    bool memoryVisible() const { return m_memory; }

    QString text() const;
    QString leftText() const;
    // Stack rows get the precision but not the extra digits of small values.
    QString stackText(const QString &value) const;
    QString copyText() const;

    QString stringValue() const { return m_value; }
    quint64 integerValue() const;
    double doubleValue() const;
    QString hexString() const;
    QString octString() const;

private:
    QString automaticText() const;
    QString withSeparators(const QString &text) const;

    QString m_value = QStringLiteral("0");
    QString m_exponent;
    QString m_operand;
    CalcError m_error = CalcError::None;
    Mode m_mode = Mode::Automatic;
    LeftMode m_leftMode = LeftMode::None;
    int m_precision = 15;
    bool m_input = false;
    bool m_exponentVisible = false;
    bool m_separators = false;
    bool m_parenthesis = false;
    bool m_memory = false;
};
