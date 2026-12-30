#pragma once

#include <QWidget>

class QLabel;

// The value in letters that fill the width of the screen. Goes away on a key,
// a click or when another window becomes active.
class LargeType : public QWidget {
    Q_OBJECT
public:
    explicit LargeType(QWidget *parent = nullptr);

    void showText(const QString &text);
    // Size of the letters for a text this wide at 72 points.
    static qreal fontSizeFor(qreal textWidth, qreal screenWidth);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    QLabel *m_label;
};
