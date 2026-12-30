#include "ProgrammerPanel.h"

#include "Metal.h"

#include "AquaTheme.h"

#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>

namespace {
constexpr int kKeyBoxHeight = 197;
constexpr int kTopRowHeight = 23;
}

BitField::BitField(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(ProgrammerPanel::kWidth, ProgrammerPanel::kBitsHeight);
}

QRect BitField::bitFrame(int bit)
{
    // Groups of four, not quite evenly spaced.
    static constexpr int groups[8] = {6, 47, 89, 131, 173, 215, 257, 299};
    const int column = 31 - bit % 32;
    const int group = column / 4;
    const int within = column % 4;
    const int x = groups[group] + (within < 3 ? 9 * within : group == 1 || group == 5 ? 26 : 27);
    const bool wide = bit == 22 || bit == 9;
    return QRect(2 + x, bit >= 32 ? 5 : 27, wide ? 12 : 10, 13);
}

int BitField::bitAt(const QPoint &point)
{
    for (int bit = 0; bit < 64; ++bit)
        if (bitFrame(bit).contains(point))
            return bit;
    return -1;
}

void BitField::setValue(quint64 value)
{
    if (m_value != value) {
        m_value = value;
        update();
    }
}

void BitField::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QImage box = Metal::picture(QStringLiteral("group-box"), devicePixelRatio());
    if (box.isNull()) {
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Aqua::Theme::c().groupBorder);
        p.setBrush(Aqua::Theme::c().groupFill);
        p.drawRoundedRect(QRectF(rect()).adjusted(3.5, 2.5, -3.5, -4.5), 4, 4);
    } else {
        Metal::drawNinePart(p, rect(), box, 10, 10, 10, 10);
    }

    p.setPen(Qt::black);
    p.setFont(Aqua::Theme::font(10));
    const int ascent = qRound(QFontMetricsF(p.font()).ascent());
    for (int bit = 0; bit < 64; ++bit) {
        const bool on = ((m_value >> bit) & 1) != (bit == m_pressed);
        const QRect frame = bitFrame(bit);
        p.drawText(QPointF(frame.left() + 2, frame.top() + ascent), on ? QStringLiteral("1") : QStringLiteral("0"));
    }

    static constexpr struct {
        int number;
        QRect frame;
    } labels[] = {{63, {2, 16, 24, 15}}, {47, {168, 16, 24, 15}}, {32, {321, 16, 25, 11}},
                  {31, {2, 39, 24, 11}}, {15, {170, 39, 20, 17}}, {0, {327, 39, 13, 17}}};
    p.setPen(Qt::blue);
    p.setFont(Aqua::Theme::font(9));
    const QFontMetricsF metrics(p.font());
    for (const auto &label : labels) {
        const QString text = QString::number(label.number);
        p.drawText(QPointF(label.frame.left() + (label.frame.width() - metrics.horizontalAdvance(text)) / 2,
                           label.frame.top() + qRound(metrics.ascent())),
                   text);
    }
}

void BitField::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    m_tracked = m_pressed = bitAt(event->position().toPoint());
    update();
}

void BitField::mouseMoveEvent(QMouseEvent *event)
{
    m_pressed = bitAt(event->position().toPoint()) == m_tracked ? m_tracked : -1;
    update();
}

void BitField::mouseReleaseEvent(QMouseEvent *)
{
    const int bit = m_pressed;
    m_tracked = m_pressed = -1;
    update();
    if (bit >= 0)
        emit bitToggled(bit, !((m_value >> bit) & 1));
}

bool BitField::event(QEvent *event)
{
    if (event->type() != QEvent::ToolTip)
        return QWidget::event(event);
    const auto *help = static_cast<QHelpEvent *>(event);
    const int bit = bitAt(help->pos());
    QToolTip::showText(help->globalPos(), bit < 0 ? tr("Click bits to change value.") : tr("bit %1").arg(bit), this);
    return true;
}

ProgrammerPanel::ProgrammerPanel(QWidget *parent)
    : QWidget(parent)
    , m_keyBox(new QWidget(this))
    , m_bits(new BitField(this))
    , m_characters(new KeySegments(this))
    , m_radix(new KeySegments(this))
{
    using LeftMode = CalcDisplay::LeftMode;
    using Radix = ProgrammerEngine::Radix;

    m_characters->setGeometry(2, 2, 99, 19);
    m_characters->addSegment(QStringLiteral("ASCII"), int(LeftMode::Ascii), 48);
    m_characters->addSegment(QStringLiteral("Unicode"), int(LeftMode::Unicode), 48);
    connect(m_characters, &KeySegments::tagClicked, this, [this](int tag) { emit characterModeChosen(LeftMode(tag)); });

    m_radix->setGeometry(256, 2, 87, 19);
    for (Radix radix : {Radix::Oct, Radix::Dec, Radix::Hex})
        m_radix->addSegment(QString::number(int(radix)), int(radix), 83 / 3.0);
    connect(m_radix, &KeySegments::tagClicked, this, [this](int tag) { emit radixChosen(Radix(tag)); });

    m_showBits = new KeyButton({}, 10, this, KeyButton::Small);
    m_showBits->setGeometry(128, 1, 103, 20);
    connect(m_showBits, &KeyButton::clicked, this, [this] { emit bitsVisibleRequested(!m_bitsVisible); });

    m_bits->move(-1, kTopRowHeight);
    connect(m_bits, &BitField::bitToggled, this, &ProgrammerPanel::bitToggled);
    m_keyBox->resize(kWidth, kKeyBoxHeight);

    const struct {
        QRect frame;
        const char *title;
        int fontSize;
        ProgOp op;
        QChar key;
        QString toolTip;
        bool atOnce;
    } operators[] = {
        {{3, 8, 53, 29}, "AND", 10, ProgOp::And, u'&', {}, false},
        {{58, 8, 53, 29}, "OR", 10, ProgOp::Or, u'|', {}, false},
        {{3, 39, 53, 29}, "NOR", 10, ProgOp::Nor, {}, {}, false},
        {{58, 39, 53, 29}, "XOR", 10, ProgOp::Xor, u'~', {}, false},
        {{3, 70, 53, 29}, "<<", 10, ProgOp::ShiftLeft, u'<', tr("Shift X 1 bit to the left."), false},
        {{58, 70, 53, 29}, ">>", 10, ProgOp::ShiftRight, u'>', tr("Shift X 1 bit to the right."), false},
        {{3, 101, 53, 29}, "X<<Y", 10, ProgOp::ShiftLeftBy, {}, tr("Shift X Y bits to the left."), false},
        {{58, 101, 53, 29}, "X>>Y", 10, ProgOp::ShiftRightBy, {}, tr("Shift X Y bits to the right."), false},
        {{3, 132, 108, 29}, "Byte Flip", 10, ProgOp::ByteFlip, {}, tr("Flip each byte in X.  0xabcd becomes 0xcdab."), true},
        {{3, 163, 108, 29}, "Word Flip", 10, ProgOp::WordFlip, {}, tr("Flip each word in X.  0xabcd1234 becomes 0x1234abcd."), true},
        {{249, 39, 47, 29}, "÷", 13, ProgOp::Divide, u'/', {}, false},
        {{297, 39, 47, 29}, "−", 13, ProgOp::Subtract, u'-', {}, false},
        {{249, 70, 47, 29}, "×", 13, ProgOp::Multiply, u'*', {}, false},
        {{297, 70, 47, 29}, "+", 13, ProgOp::Add, u'+', {}, false},
        {{249, 101, 47, 29}, "RoL", 11, ProgOp::RotateLeft, {}, tr("Rotate left."), true},
        {{297, 101, 47, 29}, "RoR", 11, ProgOp::RotateRight, u'!', tr("Rotate right."), true},
        {{249, 132, 47, 29}, "2’s", 13, ProgOp::TwosComplement, {}, tr("Take two's complement of X."), true},
        {{297, 132, 47, 29}, "1’s", 13, ProgOp::OnesComplement, {}, tr("Take one's complement of X."), true},
    };
    for (const auto &item : operators) {
        KeyButton *button = addKey(item.frame, QString::fromUtf8(item.title), item.fontSize, item.key, item.toolTip);
        connect(button, &KeyButton::clicked, this, [this, op = item.op, atOnce = item.atOnce] {
            if (atOnce)
                emit bitsPressed(op);
            else
                emit operatorPressed(op);
        });
    }

    const auto addDigits = [this](const QRect &frame, const QString &digits, int fontSize, QChar key) {
        KeyButton *button = addKey(frame, digits, fontSize, key);
        connect(button, &KeyButton::clicked, this, [this, digits] { emit digitsPressed(digits); });
        return button;
    };
    static constexpr int columns[3] = {118, 160, 202};
    for (int digit = 0; digit < 16; ++digit) {
        const QRect frame = digit == 0 ? QRect(columns[1], 163, 41, 29)
                                       : QRect(columns[(digit - 1) % 3], 132 - 31 * ((digit - 1) / 3), 41, 29);
        const QString title = QString::number(digit, 16).toUpper();
        m_digits[digit] = addDigits(frame, title, 13, title.at(0).toLower());
    }
    m_twoFs = addDigits(QRect(columns[0], 163, 41, 29), QStringLiteral("FF"), 10, {});
    addDigits(QRect(columns[2], 163, 41, 29), QStringLiteral("00"), 10, {});

    KeyButton *clearAll = addKey(QRect(249, 8, 47, 29), QStringLiteral("AC"), 13, u'\x1b', tr("Clear All (Opt-Esc)"));
    clearAll->keyNeedsOption = true;
    connect(clearAll, &KeyButton::clicked, this, &ProgrammerPanel::clearAllPressed);
    KeyButton *clear = addKey(QRect(297, 8, 47, 29), QStringLiteral("C"), 13, u'\x1b', tr("Clear (Esc)"));
    connect(clear, &KeyButton::clicked, this, &ProgrammerPanel::clearPressed);
    m_enter = addKey(QRect(249, 163, 95, 29), {}, 12, u'\r');
    connect(m_enter, &KeyButton::clicked, this, &ProgrammerPanel::enterPressed);

    setBitsVisible(true);
    resize(kWidth, heightFor(true));
    setRadix(Radix::Hex);
    setRpn(false);
}

KeyButton *ProgrammerPanel::addKey(const QRect &frame, const QString &title, int fontSize, QChar key,
                                   const QString &toolTip)
{
    auto *button = new KeyButton({title, {}, KeyTitle::Plain}, fontSize, m_keyBox);
    button->setGeometry(frame);
    button->setToolTip(toolTip);
    button->key = key;
    m_keys.push_back(button);
    return button;
}

void ProgrammerPanel::setBitsVisible(bool on)
{
    m_bitsVisible = on;
    m_bits->setVisible(on);
    m_showBits->setTitle({on ? tr("Hide Binary") : tr("Show Binary"), {}, KeyTitle::Plain});
}

void ProgrammerPanel::resizeEvent(QResizeEvent *)
{
    m_keyBox->move(-1, height() - heightFor(false) + kTopRowHeight);
}

void ProgrammerPanel::setRadix(ProgrammerEngine::Radix radix)
{
    m_radix->selectTag(int(radix));
    for (int digit = 0; digit < 16; ++digit)
        m_digits[digit]->setEnabled(digit < int(radix));
    m_twoFs->setEnabled(radix == ProgrammerEngine::Radix::Hex);
}

void ProgrammerPanel::setCharacterMode(CalcDisplay::LeftMode mode)
{
    m_characters->selectTag(int(mode));
}

void ProgrammerPanel::setRpn(bool on)
{
    m_enter->setTitle({on ? tr("enter") : QStringLiteral("="), {}, KeyTitle::Plain});
}

KeyButton *ProgrammerPanel::keyFor(QChar character, bool option) const
{
    for (KeyButton *button : m_keys)
        if (button->key == character && button->keyNeedsOption == option && button->isEnabled())
            return button;
    return nullptr;
}
