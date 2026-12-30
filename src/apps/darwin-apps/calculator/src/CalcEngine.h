#pragma once

#include "CalcDisplay.h"
#include "Decimal.h"

#include <QStringList>
#include <QVector>
#include <functional>
#include <optional>

class TapeText;

// Operator numbers of the Basic and Scientific keys, as in the original's
// function table (docs/re/RE_SPEC_Calculator.md, "Calculation engine").
enum class CalcOp {
    Clear = 4,
    Enter = 6,
    Equals = 7,
    Add = 8,
    Subtract = 9,
    Multiply = 10,
    Divide = 11,
    Power = 12,
    Sqrt = 13,
    LeftParen = 14,
    RightParen = 15,
    ChangeSign = 16,
    Percent = 17,
    Squared = 18,
    Cubed = 19,
    Sin = 20,
    ASin = 21,
    Cos = 22,
    ACos = 23,
    Tan = 24,
    ATan = 25,
    Log10 = 26,
    TenToX = 27,
    OneOverX = 28,
    EToX = 29,
    Ln = 30,
    Factorial = 31,
    Sinh = 32,
    ASinh = 33,
    Cosh = 34,
    ACosh = 35,
    Root = 36,
    Tanh = 37,
    ATanh = 38,
    Random = 39,
    Drop = 42,
    RollUp = 43,
    RollDown = 44,
    Exchange = 45,
    MemoryAdd = 46,
    MemorySubtract = 47,
    MemoryClear = 48,
    MemoryRecall = 49,
    Pi = 50,
    E = 51,
    Cbrt = 52,
    Log2 = 53,
    TwoToX = 54,
};

// Shared part of the two engines: typing a number, the exponent, the memory.
class CalcEngine {
public:
    // A value together with the way it is written on the tape.
    struct Number {
        Decimal value;
        QString tape; // Empty: write the value itself.
        bool parenthesis = false;

        QString tapeText() const;
    };

    CalcEngine(CalcDisplay &display, TapeText &tape);
    virtual ~CalcEngine() = default;
    CalcEngine(const CalcEngine &) = delete;
    CalcEngine &operator=(const CalcEngine &) = delete;

    std::function<void()> beep;

    // False: the input was refused.
    virtual bool enterDigit(int digit);
    bool deleteDigit();
    bool enterDecimalPoint();
    virtual bool enterExponent();

    void enterNumber(const Decimal &value);
    void press(CalcOp op);
    void pressMemory(CalcOp op);

    void setRadians(bool on) { m_radians = on; }
    bool radians() const { return m_radians; }
    bool isEnteringExponent() const { return m_exponent.has_value(); }
    bool hasError() const { return m_hasError; }

    Decimal displayNumber() const;
    // Y first, then Z, T and so on. Empty without RPN.
    virtual QStringList stack() const { return {}; }

protected:
    struct Failure {
        CalcError error;
    };

    static int operandCount(CalcOp op);
    static int precedence(CalcOp op);
    static QString name(CalcOp op);
    // Throws Failure for infinities and overflow. NaN is an ordinary result.
    Number evaluate(CalcOp op, const QVector<Number> &operands) const;
    void handleFailure(const Failure &failure);
    void refuse() const;

    virtual void clear();
    virtual void numberToken(const Decimal &value) = 0;
    virtual void operatorToken(CalcOp op) = 0;
    virtual Decimal lastValue() const = 0;

    CalcDisplay &m_display;
    TapeText &m_tape;
    std::optional<Number> m_lastNumber;
    bool m_hasError = false;

private:
    bool completeExponent(CalcOp op);
    void showExponent();
    void commitInput();

    QString m_input;
    std::optional<QString> m_exponent;
    Decimal m_memory;
    bool m_radians = false;
};

class AlgebraicEngine : public CalcEngine {
public:
    AlgebraicEngine(CalcDisplay &display, TapeText &tape);

    bool enterExponent() override;

protected:
    void clear() override;
    void numberToken(const Decimal &value) override;
    void operatorToken(CalcOp op) override;
    Decimal lastValue() const override;

private:
    struct Item {
        std::optional<Number> number; // Without a number this is an operator.
        CalcOp op = CalcOp::Clear;
    };
    enum class Token { None, Number, Operator };

    void binary(CalcOp op);
    void unary(CalcOp op);
    void equals();
    void closeParenthesis();
    int topPrecedence() const;
    Number *evaluateAll();
    Number *accept(const std::optional<Number> &result);
    void updateTape();

    QVector<Item> m_postfix;
    QVector<CalcOp> m_operators;
    Token m_lastToken = Token::None;
    CalcOp m_lastOperator = CalcOp::Clear;
    std::optional<CalcOp> m_lastFunction;
    int m_openParentheses = 0;
};

class RpnEngine : public CalcEngine {
public:
    using CalcEngine::CalcEngine;

    bool enterDigit(int digit) override;
    bool enterExponent() override;
    QStringList stack() const override;

protected:
    void clear() override;
    void numberToken(const Decimal &value) override;
    void operatorToken(CalcOp op) override;
    Decimal lastValue() const override;

private:
    void apply(CalcOp op);
    void show();

    QVector<Number> m_stack;
    bool m_lastIsResult = false;
};
