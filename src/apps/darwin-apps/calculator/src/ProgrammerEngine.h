#pragma once

#include "CalcDisplay.h"

#include <QStringList>
#include <functional>
#include <optional>

// Operator numbers of the Programmer keys (docs/re/RE_SPEC_Calculator.md).
enum class ProgOp {
    Add = 100,
    Subtract = 101,
    Multiply = 102,
    Divide = 103,
    TwosComplement = 104,
    And = 105,
    Or = 106,
    Nor = 107,
    Xor = 108,
    ShiftLeft = 109,
    ShiftRight = 110,
    ShiftLeftBy = 111,
    ShiftRightBy = 112,
    ByteFlip = 113,
    WordFlip = 114,
    OnesComplement = 117,
    RotateLeft = 118,
    RotateRight = 119,
};

// Value of an equation of unsigned integers. Operators do not follow the usual
// precedence: see the operator matrix in the spec. No value: malformed text or
// a division by zero.
std::optional<quint64> evaluateProgrammerEquation(const QStringList &parts);

// The Programmer mode. Outside RPN the keys build an equation as text parts,
// in RPN they work on the stack at once.
class ProgrammerEngine {
public:
    enum class Radix { Oct = 8, Dec = 10, Hex = 16 };

    explicit ProgrammerEngine(CalcDisplay &display);

    std::function<void()> beep;

    // Takes over the value on the display when the mode becomes visible.
    void activate();
    void setRadix(Radix radix);
    Radix radix() const { return m_radix; }
    void advanceRadix();
    void setRpn(bool on);
    bool rpn() const { return m_rpn; }

    void enterDigits(const QString &digits); // One key: a digit, FF or 00.
    void deleteDigit();
    void press(ProgOp op); // + - * / and the bitwise and shift operators.
    void pressBits(ProgOp op); // Complements, rotations and flips.
    void equals();
    void enter();
    void clear();
    void clearAll();
    void toggleBit(int bit, bool on);
    void paste(QString text);

    void rollUp();
    void rollDown();
    void drop();
    void exchange();
    QStringList stack() const { return m_stack; } // Y first, decimal digits.

    // The value shown by the bit buttons.
    quint64 value() const { return m_value; }
    bool isWaitingForOperand() const { return m_state == State::Operator; }

private:
    enum class State { Initial, Entering, Operator, Entered, Equals, Immediate };

    static quint64 parse(const QString &text, Radix radix);
    static QString format(quint64 value, Radix radix);
    quint64 parseInput() const { return parse(m_input, m_radix); }

    bool hasRoomForDigit();
    void submit();
    void showResult(quint64 value);
    void push(const QString &text);
    void showStackValue(const QString &decimal);
    void performRpn(ProgOp op, quint64 x);
    void refuse() const;

    CalcDisplay &m_display;
    State m_state = State::Initial;
    Radix m_radix = Radix::Hex;
    bool m_rpn = false;
    QString m_input;
    QStringList m_equation;
    QString m_lastEntry;
    QStringList m_lastOperator;
    QStringList m_stack;
    quint64 m_value = 0;
};
