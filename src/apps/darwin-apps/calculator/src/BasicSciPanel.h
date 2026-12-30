#pragma once

#include "CalcEngine.h"
#include "KeyButton.h"

#include <QWidget>

// The keys of the Basic and Scientific modes
// (docs/re/RE_SPEC_Calculator.md, "Basic & Scientific mode layout").
class BasicSciPanel : public QWidget {
    Q_OBJECT
public:
    explicit BasicSciPanel(QWidget *parent = nullptr);

    void setScientific(bool on);
    // Turns some keys into their inverse functions.
    void setSecondFunction(bool on);
    bool secondFunction() const { return m_secondFunction; }
    void setRadians(bool on);
    void setRpn(bool on);

    // The visible key with this keyboard equivalent.
    KeyButton *keyFor(QChar character, bool option) const;
    KeyButton *digitKey(int digit) const { return m_digits[digit]; }
    KeyButton *decimalKey() const { return m_decimal; }
    KeyButton *equalsKey() const { return m_equals; }
    KeyButton *clearKey() const { return m_clear; }

signals:
    void digitPressed(int digit);
    void decimalPressed();
    void exponentPressed();
    void operatorPressed(CalcOp op);
    void memoryPressed(CalcOp op);
    void anglePressed();
    void secondFunctionPressed();

private:
    struct Function {
        KeyTitle title;
        CalcOp op;
        QString toolTip;
    };
    struct FunctionKey {
        KeyButton *button;
        Function functions[2];
    };

    KeyButton *addKey(QWidget *box, const QRect &frame, const KeyTitle &title, QChar key, const QString &toolTip);
    KeyButton *addOperator(QWidget *box, const QRect &frame, const KeyTitle &title, CalcOp op, QChar key,
                           const QString &toolTip);
    void addFunction(const QRect &frame, const Function &first, const Function &second, QChar key = QChar());

    QWidget *m_scientificBox;
    QWidget *m_basicBox;
    QVector<KeyButton *> m_keys;
    QVector<FunctionKey> m_functions;
    KeyButton *m_digits[10] = {};
    KeyButton *m_second = nullptr;
    KeyButton *m_angle = nullptr;
    KeyButton *m_leftParenthesis = nullptr;
    KeyButton *m_rightParenthesis = nullptr;
    KeyButton *m_decimal = nullptr;
    KeyButton *m_equals = nullptr;
    KeyButton *m_clear = nullptr;
    CalcOp m_equalsOp = CalcOp::Equals;
    bool m_secondFunction = false;
};
