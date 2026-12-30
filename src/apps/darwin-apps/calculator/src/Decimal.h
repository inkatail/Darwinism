#pragma once

#include <QString>

// Decimal floating point number with the range and rounding of the original's
// number type (docs/re/RE_SPEC_Calculator.md, "Second pass"): a 128-bit
// mantissa and an exponent of -128...127. Nothing throws. A result that does
// not fit, and a division by zero, is NaN.
class Decimal {
public:
    Decimal() = default;
    explicit Decimal(quint64 value)
        : m_mantissa(value)
    {
    }

    static Decimal nan();
    // Reads an optional sign, digits, a point and an exponent, and ignores
    // what follows. Text without a digit is NaN.
    static Decimal fromString(const QString &text);

    bool isNaN() const { return m_nan; }
    bool isZero() const { return !m_nan && m_mantissa == 0; }
    bool isNegative() const { return m_negative; }

    // Plain digits without an exponent, or "NaN".
    QString toString() const;
    // The original scales by ten step by step, so the last bit can differ from
    // the correctly rounded value.
    double toDouble() const;
    // Digits of the mantissa. The value is digits * 10^exponent().
    QString digits() const;
    int exponent() const { return m_exponent; }

    // Rounds half away from zero to a number of decimal places.
    Decimal rounded(int places) const;
    Decimal scaledByPowerOf10(int power) const;

    // Exact, or rounded to 128 bits when the result has more.
    friend Decimal operator+(Decimal a, Decimal b);
    friend Decimal operator-(Decimal a, Decimal b);
    friend Decimal operator*(const Decimal &a, const Decimal &b);
    friend Decimal operator/(const Decimal &a, const Decimal &b);
    friend bool operator==(const Decimal &a, const Decimal &b);

private:
    __extension__ typedef unsigned __int128 Mantissa;

    static Decimal make(Mantissa mantissa, int exponent, bool negative);
    void compact();

    Mantissa m_mantissa = 0;
    int m_exponent = 0;
    bool m_negative = false;
    bool m_nan = false;
};
