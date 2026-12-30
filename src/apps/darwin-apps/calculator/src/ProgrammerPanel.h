#pragma once

#include "KeyButton.h"
#include "ProgrammerEngine.h"

#include <QWidget>

// The 64 bits of the value as digits that toggle on a click.
class BitField : public QWidget {
    Q_OBJECT
public:
    explicit BitField(QWidget *parent = nullptr);

    void setValue(quint64 value);
    // Frame of a bit's digit.
    static QRect bitFrame(int bit);

signals:
    void bitToggled(int bit, bool on);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    bool event(QEvent *event) override;

private:
    static int bitAt(const QPoint &point);

    quint64 m_value = 0;
    int m_tracked = -1;
    int m_pressed = -1;
};

// The keys of the Programmer mode
// (docs/re/RE_SPEC_Calculator.md, "Programmer mode layout").
class ProgrammerPanel : public QWidget {
    Q_OBJECT
public:
    explicit ProgrammerPanel(QWidget *parent = nullptr);

    static constexpr int kWidth = 346;
    static constexpr int kBitsHeight = 56;
    static int heightFor(bool bitsVisible) { return bitsVisible ? 274 : 274 - kBitsHeight; }

    // Does not change the size. The keys stay at the lower edge.
    void setBitsVisible(bool on);
    bool bitsVisible() const { return m_bitsVisible; }
    void setRadix(ProgrammerEngine::Radix radix);
    void setCharacterMode(CalcDisplay::LeftMode mode);
    void setRpn(bool on);
    void setValue(quint64 value) { m_bits->setValue(value); }

    KeyButton *keyFor(QChar character, bool option) const;
    KeyButton *digitKey(int digit) const { return m_digits[digit]; }
    KeyButton *enterKey() const { return m_enter; }

signals:
    void digitsPressed(const QString &digits);
    void operatorPressed(ProgOp op);
    void bitsPressed(ProgOp op); // Works on the bits of the value at once.
    void enterPressed();
    void clearPressed();
    void clearAllPressed();
    void bitToggled(int bit, bool on);
    void bitsVisibleRequested(bool on);
    void radixChosen(ProgrammerEngine::Radix radix);
    void characterModeChosen(CalcDisplay::LeftMode mode);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    KeyButton *addKey(const QRect &frame, const QString &title, int fontSize, QChar key = QChar(),
                      const QString &toolTip = QString());

    QWidget *m_keyBox;
    BitField *m_bits;
    KeySegments *m_characters;
    KeySegments *m_radix;
    KeyButton *m_showBits;
    QVector<KeyButton *> m_keys;
    KeyButton *m_digits[16] = {};
    KeyButton *m_twoFs = nullptr;
    KeyButton *m_enter = nullptr;
    bool m_bitsVisible = true;
};
