#include "ProgrammerEngine.h"

#include <cstdio>

namespace {
int failures = 0;

void compare(const QString &actual, const char *expected, int line)
{
    if (actual == QString::fromUtf8(expected))
        return;
    ++failures;
    std::fprintf(stderr, "line %d: got \"%s\", expected \"%s\"\n", line, qPrintable(actual), expected);
}

#define COMPARE(actual, expected) compare((actual), (expected), __LINE__)
#define CHECK(expression) \
    do { \
        if (!(expression)) { \
            ++failures; \
            std::fprintf(stderr, "line %d: CHECK(%s) failed\n", __LINE__, #expression); \
        } \
    } while (false)

using Radix = ProgrammerEngine::Radix;

struct Programmer {
    explicit Programmer(Radix radix = Radix::Dec, bool rpn = false)
        : engine(display)
    {
        engine.setRpn(rpn);
        engine.setRadix(radix);
        engine.beep = [this] { ++beeps; };
    }
    Programmer &type(const char *digits)
    {
        for (const char *c = digits; *c; ++c)
            engine.enterDigits(QString(QLatin1Char(*c)));
        return *this;
    }
    Programmer &op(ProgOp o) { return engine.press(o), *this; }
    Programmer &bits(ProgOp o) { return engine.pressBits(o), *this; }
    Programmer &equals() { return engine.equals(), *this; }
    Programmer &enter() { return engine.enter(), *this; }
    operator QString() const { return display.text(); }

    CalcDisplay display;
    ProgrammerEngine engine;
    int beeps = 0;
};

QString evaluate(const char *equation)
{
    const auto value = evaluateProgrammerEquation(QString::fromLatin1(equation).split(u' '));
    return value ? QString::number(*value) : QStringLiteral("error");
}

void testEquations()
{
    COMPARE(evaluate("1 + 2 * 3"), "7");
    COMPARE(evaluate("2 * 3 + 1"), "7");
    // Shifts take everything to their right.
    COMPARE(evaluate("1 << 2 + 3"), "32");
    COMPARE(evaluate("1 + 2 << 3"), "17");
    COMPARE(evaluate("7 * 2 << 1"), "28");
    // Sums finish before a bitwise operator, but not after it.
    COMPARE(evaluate("6 + 1 AND 3"), "3");
    COMPARE(evaluate("6 AND 1 + 3"), "4");
    COMPARE(evaluate("5 OR 2 XOR 1"), "6");
    COMPARE(evaluate("(5 << 1)"), "10");
    COMPARE(evaluate("3 + (5 << 1)"), "13");
    COMPARE(evaluate("(5"), "5");
    COMPARE(evaluate("5 / 0"), "error");
    COMPARE(evaluate("5 <<"), "error");
    COMPARE(evaluate("5 << 1)"), "error");
    COMPARE(evaluate("1 << 65"), "2");
    COMPARE(evaluate("0 - 1"), "18446744073709551615");
}

void testAlgebraic()
{
    COMPARE(Programmer().type("12").op(ProgOp::Add).type("3").equals(), "15");
    COMPARE(Programmer().type("5").op(ProgOp::Add).type("3").equals().equals(), "11");
    COMPARE(Programmer().type("5").op(ProgOp::Add).equals(), "10");
    // + and - show a running total, * does not.
    COMPARE(Programmer().type("2").op(ProgOp::Add).type("3").op(ProgOp::Add), "5");
    COMPARE(Programmer().type("2").op(ProgOp::Add).type("3").op(ProgOp::Multiply), "3");
    COMPARE(Programmer().type("2").op(ProgOp::Add).type("3").op(ProgOp::Multiply).type("4").equals(), "14");
    COMPARE(Programmer().type("5").op(ProgOp::Add).op(ProgOp::Multiply).type("3").equals(), "15");
    COMPARE(Programmer().type("5").op(ProgOp::Divide).type("0").equals(), "0");
    Programmer divide;
    divide.type("8").op(ProgOp::Divide);
    COMPARE(divide.display.operandText(), "÷");
    COMPARE(divide.type("2").equals(), "4");
    COMPARE(divide.display.operandText(), "");
}

void testOneBitShift()
{
    COMPARE(Programmer().type("5").op(ProgOp::ShiftLeft), "10");
    COMPARE(Programmer().type("5").op(ProgOp::ShiftLeft).op(ProgOp::ShiftLeft), "20");
    COMPARE(Programmer().type("5").op(ProgOp::ShiftLeft).op(ProgOp::Add).type("1").equals(), "11");
    // The original keeps the decimal digits of the result and reads them in
    // the current base when = follows.
    COMPARE(Programmer(Radix::Hex).type("5").op(ProgOp::ShiftLeft), "0xA");
    COMPARE(Programmer(Radix::Hex).type("5").op(ProgOp::ShiftLeft).equals(), "0x10");
}

void testBits()
{
    COMPARE(Programmer(Radix::Hex).bits(ProgOp::OnesComplement), "0xFFFFFFFFFFFFFFFF");
    COMPARE(Programmer(Radix::Hex).type("1").bits(ProgOp::TwosComplement), "0xFFFFFFFFFFFFFFFF");
    COMPARE(Programmer(Radix::Hex).type("1").bits(ProgOp::RotateRight), "0x8000000000000000");
    COMPARE(Programmer(Radix::Hex).type("1234").bits(ProgOp::ByteFlip), "0x3412");
    COMPARE(Programmer(Radix::Hex).type("12345678").bits(ProgOp::WordFlip), "0x56781234");
    Programmer toggled;
    toggled.engine.toggleBit(3, true);
    COMPARE(toggled, "8");
    toggled.engine.toggleBit(0, true);
    toggled.engine.toggleBit(3, false);
    COMPARE(toggled, "1");
    // Decimal digits show the whole unsigned range.
    COMPARE(Programmer().type("1").bits(ProgOp::TwosComplement), "18446744073709551615");
}

void testRadix()
{
    Programmer p(Radix::Hex);
    COMPARE(p, "0x0");
    p.type("ff");
    COMPARE(p, "0xFF");
    p.engine.advanceRadix();
    COMPARE(p, "377");
    p.engine.advanceRadix();
    COMPARE(p, "255");
    p.engine.enterDigits(QStringLiteral("00"));
    COMPARE(p, "25500");
    p.engine.deleteDigit();
    COMPARE(p, "2550");

    Programmer full(Radix::Hex);
    full.type("123456789abcdef01");
    COMPARE(full, "0x123456789ABCDEF0");
    CHECK(full.beeps == 1);
}

void testLeftDisplay()
{
    Programmer p(Radix::Hex);
    p.type("4142");
    p.display.setLeftMode(CalcDisplay::LeftMode::Ascii);
    COMPARE(p.display.leftText(), "AB");
    p.engine.clear();
    p.type("1f600");
    p.display.setLeftMode(CalcDisplay::LeftMode::Unicode);
    COMPARE(p.display.leftText(), "😀");
}

void testClear()
{
    Programmer p;
    p.type("5").op(ProgOp::Add).type("3");
    p.engine.clear();
    COMPARE(p, "0");
    COMPARE(p.type("4").equals(), "4"); // The pending sum is gone.
    p.type("5").op(ProgOp::Add).type("3");
    p.engine.clearAll();
    COMPARE(p.type("4").equals(), "4");
}

void testCarriedValue()
{
    Programmer p;
    p.display.setString(QStringLiteral("-5"), false);
    p.engine.setRadix(Radix::Hex);
    p.display.setString(QStringLiteral("42"), false);
    p.engine.activate();
    COMPARE(p, "0x2A");
    p.display.setString(QStringLiteral("2.5"), false);
    p.engine.activate();
    COMPARE(p, "0x0");
}

void testPaste()
{
    const auto paste = [](Radix radix, const char *text) {
        Programmer p(radix);
        p.engine.paste(QString::fromLatin1(text));
        return QString(p);
    };
    COMPARE(paste(Radix::Dec, "42"), "42");
    COMPARE(paste(Radix::Dec, "ff"), "255");
    COMPARE(paste(Radix::Hex, "10"), "0x10");
    COMPARE(paste(Radix::Hex, "0x1F"), "0x1F");
    COMPARE(paste(Radix::Dec, "o17"), "15");
    COMPARE(paste(Radix::Dec, ""), "0");
}

void testRpn()
{
    Programmer p(Radix::Dec, true);
    p.type("12").enter();
    COMPARE(p, "0"); // Enter clears the entry here, unlike in the other modes.
    CHECK(p.engine.stack() == QStringList(QStringLiteral("12")));
    COMPARE(p.type("5").op(ProgOp::Subtract), "7");
    COMPARE(p.type("2").op(ProgOp::Multiply), "14");
    p.type("0").op(ProgOp::Divide);
    COMPARE(p, "DivByZero");
    CHECK(p.engine.stack().size() == 1);

    Programmer empty(Radix::Dec, true);
    empty.type("5").op(ProgOp::Add);
    CHECK(empty.beeps == 1);

    Programmer roll(Radix::Dec, true);
    roll.type("1").enter().type("2").enter().type("3");
    roll.engine.rollUp();
    COMPARE(roll, "1");
    roll.engine.rollDown();
    COMPARE(roll, "3");
    roll.engine.exchange();
    COMPARE(roll, "2");
    roll.engine.drop();
    COMPARE(roll, "3");
}

} // namespace

int main()
{
    testEquations();
    testAlgebraic();
    testOneBitShift();
    testBits();
    testRadix();
    testLeftDisplay();
    testClear();
    testCarriedValue();
    testPaste();
    testRpn();
    return failures ? 1 : 0;
}
