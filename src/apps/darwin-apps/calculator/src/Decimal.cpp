#include "Decimal.h"

#include <algorithm>
#include <array>
#include <limits>

namespace {

__extension__ typedef unsigned __int128 U128;

constexpr U128 kMax = ~U128(0);
constexpr int kMinExponent = -128;
constexpr int kMaxExponent = 127;

// 256-bit integer for the products and quotients, least significant word first.
struct Wide {
    std::array<quint32, 8> word{};

    static Wide product(U128 a, U128 b)
    {
        Wide r;
        for (int i = 0; i < 4; ++i) {
            quint64 carry = 0;
            for (int j = 0; j < 4; ++j) {
                const quint64 t = quint64(quint32(a >> (32 * i))) * quint32(b >> (32 * j)) + r.word[i + j] + carry;
                r.word[i + j] = quint32(t);
                carry = t >> 32;
            }
            r.word[i + 4] = quint32(carry);
        }
        return r;
    }

    bool fits() const
    {
        return std::all_of(word.begin() + 4, word.end(), [](quint32 w) { return w == 0; });
    }

    U128 low() const
    {
        U128 r = 0;
        for (int i = 3; i >= 0; --i)
            r = (r << 32) | word[i];
        return r;
    }

    int divideByTen()
    {
        quint64 rest = 0;
        for (int i = 7; i >= 0; --i) {
            const quint64 t = (rest << 32) | word[i];
            word[i] = quint32(t / 10);
            rest = t % 10;
        }
        return int(rest);
    }

    Wide dividedBy(U128 divisor) const
    {
        Wide quotient;
        U128 rest = 0;
        for (int bit = 255; bit >= 0; --bit) {
            const bool overflow = (rest >> 127) != 0;
            rest = (rest << 1) | ((word[bit / 32] >> (bit % 32)) & 1);
            if (overflow || rest >= divisor) {
                rest -= divisor;
                quotient.word[bit / 32] |= quint32(1) << (bit % 32);
            }
        }
        return quotient;
    }
};

U128 powerOfTen(int n)
{
    U128 r = 1;
    while (n-- > 0)
        r *= 10;
    return r;
}

} // namespace

Decimal Decimal::nan()
{
    Decimal d;
    d.m_nan = true;
    return d;
}

Decimal Decimal::make(Mantissa mantissa, int exponent, bool negative)
{
    Decimal d;
    d.m_mantissa = mantissa;
    d.m_exponent = exponent;
    d.m_negative = negative;
    d.compact();
    if (d.m_mantissa == 0)
        return Decimal();
    while (d.m_exponent > kMaxExponent && d.m_mantissa <= kMax / 10) {
        d.m_mantissa *= 10;
        --d.m_exponent;
    }
    if (d.m_exponent > kMaxExponent || d.m_exponent < kMinExponent)
        return nan();
    return d;
}

void Decimal::compact()
{
    if (m_mantissa == 0) {
        m_exponent = 0;
        m_negative = false;
        return;
    }
    while (m_mantissa % 10 == 0) {
        m_mantissa /= 10;
        ++m_exponent;
    }
}

Decimal Decimal::fromString(const QString &text)
{
    const QByteArray s = text.trimmed().toLatin1();
    int i = 0;
    bool negative = false;
    if (i < s.size() && (s[i] == '-' || s[i] == '+'))
        negative = s[i++] == '-';

    const auto isDigit = [&s](int at) { return at < s.size() && s[at] >= '0' && s[at] <= '9'; };
    U128 mantissa = 0;
    int exponent = 0;
    bool any = false;
    bool full = false;
    const auto take = [&](bool fraction) {
        for (; isDigit(i); ++i) {
            const int digit = s[i] - '0';
            any = true;
            // Digits beyond the mantissa are dropped, not rounded.
            if (full || mantissa > (kMax - digit) / 10) {
                full = true;
                if (!fraction)
                    ++exponent;
                continue;
            }
            mantissa = mantissa * 10 + digit;
            if (fraction)
                --exponent;
        }
    };
    take(false);
    if (i < s.size() && s[i] == '.') {
        ++i;
        take(true);
    }
    if (!any)
        return nan();
    if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        bool negativePower = false;
        if (i < s.size() && (s[i] == '-' || s[i] == '+'))
            negativePower = s[i++] == '-';
        int power = 0;
        for (; isDigit(i); ++i)
            power = std::min(power * 10 + (s[i] - '0'), 1000);
        exponent += negativePower ? -power : power;
    }
    if (mantissa != 0 && (exponent < kMinExponent || exponent > kMaxExponent))
        return nan();
    return make(mantissa, exponent, negative);
}

QString Decimal::digits() const
{
    if (m_mantissa == 0)
        return QStringLiteral("0");
    QString out;
    for (U128 m = m_mantissa; m != 0; m /= 10)
        out.prepend(QChar(u'0' + int(m % 10)));
    return out;
}

QString Decimal::toString() const
{
    if (m_nan)
        return QStringLiteral("NaN");
    QString out = digits();
    if (m_exponent > 0) {
        out += QString(m_exponent, QLatin1Char('0'));
    } else if (m_exponent < 0) {
        const int places = -m_exponent;
        if (out.size() <= places)
            out.prepend(QString(places - out.size() + 1, QLatin1Char('0')));
        out.insert(out.size() - places, QLatin1Char('.'));
    }
    if (m_negative)
        out.prepend(QLatin1Char('-'));
    return out;
}

double Decimal::toDouble() const
{
    if (m_nan)
        return std::numeric_limits<double>::quiet_NaN();
    double value = 0;
    for (int i = 7; i >= 0; --i)
        value = value * 65536.0 + double(quint16(m_mantissa >> (16 * i)));
    for (int e = m_exponent; e < 0; ++e)
        value /= 10.0;
    for (int e = m_exponent; e > 0; --e)
        value *= 10.0;
    return m_negative ? -value : value;
}

Decimal Decimal::rounded(int places) const
{
    if (m_nan || -m_exponent <= places)
        return *this;
    const int drop = -m_exponent - places;
    if (drop > 39)
        return Decimal();
    U128 mantissa = m_mantissa;
    int last = 0;
    for (int i = 0; i < drop; ++i) {
        last = int(mantissa % 10);
        mantissa /= 10;
    }
    if (last >= 5)
        ++mantissa;
    return make(mantissa, -places, m_negative);
}

Decimal Decimal::scaledByPowerOf10(int power) const
{
    if (m_nan || m_mantissa == 0)
        return *this;
    const int exponent = m_exponent + power;
    if (exponent < kMinExponent || exponent > kMaxExponent)
        return nan();
    return make(m_mantissa, exponent, m_negative);
}

Decimal operator+(Decimal a, Decimal b)
{
    if (a.m_nan || b.m_nan)
        return Decimal::nan();
    if (a.m_mantissa == 0)
        return b;
    if (b.m_mantissa == 0)
        return a;

    // Bring both to one exponent: widen the one with the larger exponent as
    // far as it goes, then shorten the other.
    if (a.m_exponent < b.m_exponent)
        std::swap(a, b);
    while (a.m_exponent > b.m_exponent && a.m_mantissa <= kMax / 10) {
        a.m_mantissa *= 10;
        --a.m_exponent;
    }
    const int drop = a.m_exponent - b.m_exponent;
    if (drop > 38)
        return a;
    if (drop > 0) {
        b.m_mantissa /= powerOfTen(drop);
        b.m_exponent = a.m_exponent;
    }

    if (a.m_negative == b.m_negative) {
        int exponent = a.m_exponent;
        U128 sum = a.m_mantissa + b.m_mantissa;
        if (sum < a.m_mantissa) {
            sum = a.m_mantissa / 10 + b.m_mantissa / 10 + (a.m_mantissa % 10 + b.m_mantissa % 10 + 5) / 10;
            ++exponent;
        }
        return Decimal::make(sum, exponent, a.m_negative);
    }
    if (a.m_mantissa >= b.m_mantissa)
        return Decimal::make(a.m_mantissa - b.m_mantissa, a.m_exponent, a.m_negative);
    return Decimal::make(b.m_mantissa - a.m_mantissa, a.m_exponent, b.m_negative);
}

Decimal operator-(Decimal a, Decimal b)
{
    b.m_negative = !b.m_negative && b.m_mantissa != 0;
    return a + b;
}

Decimal operator*(const Decimal &a, const Decimal &b)
{
    if (a.m_nan || b.m_nan)
        return Decimal::nan();
    if (a.m_mantissa == 0 || b.m_mantissa == 0)
        return Decimal();
    Wide product = Wide::product(a.m_mantissa, b.m_mantissa);
    int exponent = a.m_exponent + b.m_exponent;
    int last = 0;
    while (!product.fits()) {
        last = product.divideByTen();
        ++exponent;
    }
    U128 mantissa = product.low();
    if (last >= 5 && mantissa != kMax)
        ++mantissa;
    return Decimal::make(mantissa, exponent, a.m_negative != b.m_negative);
}

Decimal operator/(const Decimal &a, const Decimal &b)
{
    if (a.m_nan || b.m_nan || b.m_mantissa == 0)
        return Decimal::nan();
    if (a.m_mantissa == 0)
        return Decimal();
    Wide quotient = Wide::product(a.m_mantissa, powerOfTen(38)).dividedBy(b.m_mantissa);
    int exponent = a.m_exponent - b.m_exponent - 38;
    while (!quotient.fits()) {
        quotient.divideByTen();
        ++exponent;
    }
    return Decimal::make(quotient.low(), exponent, a.m_negative != b.m_negative);
}

bool operator==(const Decimal &a, const Decimal &b)
{
    if (a.m_nan || b.m_nan)
        return a.m_nan == b.m_nan;
    return a.m_mantissa == b.m_mantissa && a.m_negative == b.m_negative && a.m_exponent == b.m_exponent;
}
