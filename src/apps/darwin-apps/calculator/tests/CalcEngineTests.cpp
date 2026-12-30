#include "CalcDisplay.h"
#include "CalcEngine.h"
#include "Decimal.h"
#include "TapeText.h"

#include <QHash>
#include <cstdio>
#include <memory>

// Expected values follow the behaviour recorded in
// docs/re/RE_SPEC_Calculator.md, not what a modern calculator would show.

namespace {
int failures = 0;

void compare(const QString &actual, const char *expected, int line)
{
    if (actual == QString::fromUtf8(expected))
        return;
    ++failures;
    std::fprintf(stderr, "line %d: got \"%s\", expected \"%s\"\n", line, qPrintable(actual), expected);
}

void check(bool condition, const char *expression, int line)
{
    if (condition)
        return;
    ++failures;
    std::fprintf(stderr, "line %d: CHECK(%s) failed\n", line, expression);
}

#define COMPARE(actual, expected) compare((actual), (expected), __LINE__)
#define CHECK(expression) check((expression), #expression, __LINE__)

struct Calculator {
    explicit Calculator(bool rpn = false)
    {
        if (rpn)
            engine = std::make_unique<RpnEngine>(display, tape);
        else
            engine = std::make_unique<AlgebraicEngine>(display, tape);
        engine->beep = [this] { ++beeps; };
    }

    // Digits, "." and E (exponent) are typed, the rest are keys.
    Calculator &operator()(const char *keys)
    {
        for (const QString &word : QString::fromUtf8(keys).split(u' ', Qt::SkipEmptyParts)) {
            static const QHash<QString, CalcOp> ops{
                {QStringLiteral("+"), CalcOp::Add},        {QStringLiteral("-"), CalcOp::Subtract},
                {QStringLiteral("*"), CalcOp::Multiply},   {QStringLiteral("/"), CalcOp::Divide},
                {QStringLiteral("="), CalcOp::Equals},     {QStringLiteral("^"), CalcOp::Power},
                {QStringLiteral("("), CalcOp::LeftParen},  {QStringLiteral(")"), CalcOp::RightParen},
                {QStringLiteral("%"), CalcOp::Percent},    {QStringLiteral("neg"), CalcOp::ChangeSign},
                {QStringLiteral("C"), CalcOp::Clear},      {QStringLiteral("inv"), CalcOp::OneOverX},
                {QStringLiteral("sq"), CalcOp::Squared},   {QStringLiteral("cube"), CalcOp::Cubed},
                {QStringLiteral("sqrt"), CalcOp::Sqrt},    {QStringLiteral("cbrt"), CalcOp::Cbrt},
                {QStringLiteral("root"), CalcOp::Root},    {QStringLiteral("fact"), CalcOp::Factorial},
                {QStringLiteral("sin"), CalcOp::Sin},      {QStringLiteral("cos"), CalcOp::Cos},
                {QStringLiteral("tan"), CalcOp::Tan},      {QStringLiteral("asin"), CalcOp::ASin},
                {QStringLiteral("ln"), CalcOp::Ln},        {QStringLiteral("log"), CalcOp::Log10},
                {QStringLiteral("10x"), CalcOp::TenToX},   {QStringLiteral("pi"), CalcOp::Pi},
                {QStringLiteral("enter"), CalcOp::Enter},  {QStringLiteral("drop"), CalcOp::Drop},
                {QStringLiteral("up"), CalcOp::RollUp},    {QStringLiteral("down"), CalcOp::RollDown},
                {QStringLiteral("swap"), CalcOp::Exchange},
            };
            if (const auto it = ops.constFind(word); it != ops.cend())
                engine->press(*it);
            else if (word == u"M+")
                engine->pressMemory(CalcOp::MemoryAdd);
            else if (word == u"M-")
                engine->pressMemory(CalcOp::MemorySubtract);
            else if (word == u"MR")
                engine->pressMemory(CalcOp::MemoryRecall);
            else if (word == u"MC")
                engine->pressMemory(CalcOp::MemoryClear);
            else
                for (QChar c : word) {
                    const bool ok = c == u'.'   ? engine->enterDecimalPoint()
                                    : c == u'E' ? engine->enterExponent()
                                    : c == u'<' ? engine->deleteDigit()
                                                : engine->enterDigit(c.digitValue());
                    refused += !ok;
                }
        }
        return *this;
    }
    operator QString() const { return display.text(); }

    CalcDisplay display;
    TapeText tape;
    std::unique_ptr<CalcEngine> engine;
    int beeps = 0;
    int refused = 0;
};

QString algebraic(const char *keys) { return Calculator()(keys); }
QString rpn(const char *keys) { return Calculator(true)(keys); }
Decimal dec(const char *text) { return Decimal::fromString(QString::fromLatin1(text)); }

void testDecimal()
{
    COMPARE((dec("0.1") + dec("0.2")).toString(), "0.3");
    COMPARE((dec("1") / dec("3")).toString(), "0.33333333333333333333333333333333333333");
    COMPARE((dec("1") / dec("3")).rounded(14).toString(), "0.33333333333333");
    COMPARE((dec("2") / dec("3")).rounded(14).toString(), "0.66666666666667");
    COMPARE((dec("1") / dec("0")).toString(), "NaN");
    COMPARE((dec("0") / dec("0")).toString(), "NaN");
    COMPARE((dec("-2.5") * dec("4")).toString(), "-10");
    COMPARE((dec("5") - dec("5")).toString(), "0");
    COMPARE((dec("3") - dec("5.25")).toString(), "-2.25");
    COMPARE((dec("1e30") + dec("1")).toString(), "1000000000000000000000000000001");
    COMPARE((dec("1e100") + dec("1")).toString(), ("1" + QByteArray(100, '0')).constData());
    COMPARE((dec("1e100") * dec("1e100")).toString(), "NaN");
    COMPARE(dec("0.5").rounded(0).toString(), "1");
    COMPARE(dec("-0.5").rounded(0).toString(), "-1");
    COMPARE(dec("-0.4").rounded(0).toString(), "0");
    COMPARE(dec("0.0001").toString(), "0.0001");
    COMPARE(dec("1.5e+3").toString(), "1500");
    COMPARE(dec("1e200").toString(), "NaN");
    COMPARE(dec("5.").toString(), "5");
    COMPARE(dec("inf").toString(), "NaN");
    // Largest mantissa: 2^128 - 1.
    COMPARE(dec("340282366920938463463374607431768211455").toString(), "340282366920938463463374607431768211455");
    COMPARE((dec("340282366920938463463374607431768211455") + dec("5")).toString(),
            "340282366920938463463374607431768211460");
    CHECK(dec("2.50") == dec("2.5"));
    CHECK(dec("0.25").toDouble() == 0.25);
}

void testFormat()
{
    const auto format = [](const char *v, int p, bool s = false) { return calcFormatDecimal(dec(v), p, s); };
    COMPARE(format("1234567.891", 15, true), "1,234,567.891");
    COMPARE(format("-1234.5", 0, true), "-1,234");
    COMPARE(format("1.25", 1), "1.2");
    COMPARE(format("1.35", 1), "1.4");
    COMPARE(format("9.99", 1), "10");
    COMPARE(format("0.004", 2), "0");
    COMPARE(format("0.06", 1), "0.1");
    COMPARE(format("3.141592653589793", 15), "3.141592653589793");
    COMPARE(format("9999999999999998", 15), "9999999999999998");
    // The nearest double is 1e16 already.
    COMPARE(format("9999999999999999", 15), "1E16");
    COMPARE(format("10000000000000000", 15), "1E16");
    COMPARE(format("12345678901234567", 15), "1.23456789012346E16");
    COMPARE(format("99999999999999995", 15), "1E17");
}

void testTyping()
{
    COMPARE(algebraic("5"), "5");
    COMPARE(algebraic("."), "0.");
    COMPARE(algebraic("1.50"), "1.50");
    COMPARE(algebraic("007"), "7");
    COMPARE(algebraic("12<"), "1");
    COMPARE(algebraic("1<"), "0");
    COMPARE(algebraic("12345678901234567890"), "12345678901234567890");
    CHECK(Calculator()("1.2.").refused == 1);
    CHECK(Calculator()("<").refused == 1);
    Calculator c;
    c.display.setSeparators(true);
    COMPARE(c("1234567.125"), "1,234,567.125");
}

void testArithmetic()
{
    COMPARE(algebraic("1 + 2 * 3 ="), "7");
    COMPARE(algebraic("2 * 3 + 1 ="), "7");
    COMPARE(algebraic("1 + 2 +"), "3");
    COMPARE(algebraic("1 + 2 *"), "2");
    COMPARE(algebraic("2 ^ 3 ^ 2 ="), "64");
    COMPARE(algebraic("5 + * 3 ="), "15");
    COMPARE(algebraic("5 + ="), "10");
    COMPARE(algebraic("5 + 3 = ="), "11");
    COMPARE(algebraic("5 + 3 = 1 ="), "4");
    COMPARE(algebraic("0.1 + 0.2 ="), "0.3");
    COMPARE(algebraic("1 / 3 ="), "0.33333333333333");
    COMPARE(algebraic("1 / 3 * 3 ="), "0.99999999999999");
    COMPARE(algebraic("2 * ( 3 + 4 ) ="), "14");
    COMPARE(algebraic("2 * ( 3 + 4 ="), "14");
    COMPARE(algebraic("200 + 10 %"), "20");
    COMPARE(algebraic("200 + 10 % ="), "220");
    COMPARE(algebraic("50 %"), "0.5");
    COMPARE(algebraic("9 + sqrt ="), "12");
    COMPARE(algebraic("5 neg"), "-5");
    COMPARE(algebraic("8 root 3 ="), "2");
    COMPARE(algebraic("8 neg root 3 ="), "-2");
    COMPARE(algebraic("pi"), "3.141592653589793");
}

void testErrors()
{
    // Division by zero is an ordinary NaN here.
    COMPARE(algebraic("1 / 0 ="), "Not a number");
    COMPARE(algebraic("4 neg sqrt"), "Not a number");
    COMPARE(algebraic("0 ln"), "-Infinity");
    COMPARE(algebraic("999 10x"), "Infinity");
    COMPARE(algebraic("171 fact"), "Overflow");
    COMPARE(algebraic("5 neg fact"), "Not a number");
    COMPARE(algebraic("1 / 0 = 7"), "7");
    COMPARE(algebraic("1 / 0 = C"), "0");
    Calculator c;
    c("1 / 0 = +");
    CHECK(c.beeps == 1);
    c("M+");
    CHECK(c.beeps == 2);
    CHECK(Calculator()("5 (").beeps == 1);
    CHECK(Calculator()("5 )").beeps == 1);
}

void testFunctions()
{
    COMPARE(algebraic("30 sin"), "0.5");
    COMPARE(algebraic("180 sin"), "0");
    COMPARE(algebraic("90 cos"), "0");
    COMPARE(algebraic("90 tan"), "Not a number");
    COMPARE(algebraic("45 tan"), "1");
    COMPARE(algebraic("1 asin"), "90");
    COMPARE(algebraic("5 fact"), "120");
    COMPARE(algebraic("0 fact"), "1");
    COMPARE(algebraic("8 cbrt"), "2");
    COMPARE(algebraic("1000 log"), "3");
    COMPARE(algebraic("4 inv"), "0.25");
    COMPARE(algebraic("1.5 sq"), "2.25");
    COMPARE(algebraic("2 cube"), "8");
    Calculator c;
    c.engine->setRadians(true);
    COMPARE(c("pi sin"), "0");
}

void testExponent()
{
    COMPARE(algebraic("1.5E"), "1.5 E 0");
    COMPARE(algebraic("1.5E12"), "1.5 E 12");
    COMPARE(algebraic("1.5E12 neg"), "1.5 E -12");
    COMPARE(algebraic("1.5E3 ="), "1500");
    COMPARE(algebraic("1.5E3 + 1 ="), "1501");
    COMPARE(algebraic("5E3 neg ="), "0.005");
    CHECK(Calculator()("1E1234").refused == 1);
    CHECK(Calculator()("1E1.").refused == 1);
    CHECK(Calculator()("1EE").refused == 1);
    COMPARE(algebraic("1E200 ="), "Not a number");
}

void testMemory()
{
    Calculator c;
    c("5 M+");
    CHECK(c.display.memoryVisible());
    COMPARE(c("3 M- 9 MR"), "2");
    c("MC");
    CHECK(!c.display.memoryVisible());
    COMPARE(c("MR"), "0");
}

void testPrecision()
{
    Calculator c;
    c.display.setPrecision(2);
    COMPARE(c("1 / 3 ="), "0.33");
    // Small results get enough decimals to show their first digits.
    COMPARE(c("1 / 3000 ="), "0.0003");
    COMPARE(c("0.125 + 0 ="), "0.13");
}

void testTape()
{
    Calculator c;
    c("3 + 4 = 2 * ( 1 + 5 ) =");
    COMPARE(c.tape.text(), "3 + 4\n= 7\n\n2 * (1 + 5)\n= 12\n\n");
    Calculator f;
    f("9 sqrt =");
    COMPARE(f.tape.text(), "pow(9,1/2)\n= 3\n\n");
    Calculator s;
    s("30 sin =");
    // One digit more than the LCD, so the floating point error shows.
    COMPARE(s.tape.text(), "sin(30\u00ba)\n= 0.4999999999999999\n\n");
}

void testRpn()
{
    COMPARE(rpn("5 enter 3 -"), "2");
    COMPARE(rpn("5 enter 3 + 4 *"), "32");
    COMPARE(rpn("200 enter 10 %"), "20");
    COMPARE(rpn("1 enter 2 enter 3 up"), "1");
    COMPARE(rpn("1 enter 2 enter 3 down"), "2");
    COMPARE(rpn("1 enter 2 swap"), "1");
    COMPARE(rpn("1 enter 2 drop"), "1");
    COMPARE(rpn("1 enter 0 /"), "Not a number");
    CHECK(Calculator(true)("5 +").beeps == 1);
    Calculator c(true);
    c("1 enter 2 enter 3");
    CHECK(c.engine->stack() == QStringList({QStringLiteral("2"), QStringLiteral("1")}));
    c("C");
    CHECK(c.engine->stack().size() == 2);
    COMPARE(QString(c), "0");
    Calculator t(true);
    t("5 enter 3 -");
    COMPARE(t.tape.text(), "3-5\n= 2\n\n");
}

} // namespace

int main()
{
    testDecimal();
    testFormat();
    testTyping();
    testArithmetic();
    testErrors();
    testFunctions();
    testExponent();
    testMemory();
    testPrecision();
    testTape();
    testRpn();
    return failures ? 1 : 0;
}
