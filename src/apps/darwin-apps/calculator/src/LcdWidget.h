#pragma once

#include "CalcDisplay.h"

#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

// The display: background, value, indicators and the RPN stack
// (docs/re/RE_SPEC_Calculator.md, "Main window / LCD geometry").
class LcdWidget : public QWidget {
    Q_OBJECT
public:
    explicit LcdWidget(const CalcDisplay &display, QWidget *parent = nullptr);

    void setAngleText(const QString &text); // Deg or Rad
    void setBaseVisible(bool on); // Hex, Dec or Oct
    // The stack fades in.
    void setRpn(bool on);
    // Values above the entry, the nearest first.
    void setStack(const QStringList &values);
    // Rows from top to bottom. The last one is the entry.
    QStringList rows() const;
    // Hides the value for a moment, as after an operator.
    void blink();

signals:
    void contextMenuRequested(const QPoint &globalPosition);

protected:
    void paintEvent(QPaintEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void drawStack(QPainter &p) const;

    const CalcDisplay &m_display;
    QString m_angle;
    bool m_base = false;
    bool m_rpn = false;
    QStringList m_stack;
    QTimer m_blink;
    QVariantAnimation m_stackOpacity;
    qreal m_scrolled = 0; // Points above the end of the stack.
};
