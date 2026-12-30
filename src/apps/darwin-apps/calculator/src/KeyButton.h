#pragma once

#include <QAbstractButton>
#include <QTimer>
#include <QVector>

// Title of a key: plain text, with a small raised or lowered part, or one of
// the root signs of the key font.
struct KeyTitle {
    enum Kind { Plain, Superscript, Subscript, Root };

    QString text;
    QString script;
    Kind kind = Plain;
};

// One key of the calculator: a textured square button, metal when the theme
// has its pictures.
class KeyButton : public QAbstractButton {
    Q_OBJECT
public:
    enum Size { Regular, Small };

    KeyButton(const KeyTitle &title, int fontSize, QWidget *parent, Size size = Regular);

    void setTitle(const KeyTitle &title);
    const KeyTitle &title() const { return m_title; }
    // A picture of the theme in place of the title, if there is one.
    void setPicture(const QString &name) { m_picture = name; }
    // Lights the key for a moment, as when it is typed on the keyboard.
    void flash();
    bool isLit() const { return isDown() || m_flash.isActive(); }

    // Keyboard equivalent. Null: none.
    QChar key;
    bool keyNeedsOption = false;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void drawTitle(QPainter &p, bool active) const;

    KeyTitle m_title;
    QString m_picture;
    int m_fontSize;
    Size m_size;
    QTimer m_flash;
};

// Segmented control in the look of the small keys.
class KeySegments : public QWidget {
    Q_OBJECT
public:
    explicit KeySegments(QWidget *parent = nullptr);

    void addSegment(const QString &text, int tag, qreal width);
    // A tag that no segment has clears the selection.
    void selectTag(int tag);
    int selectedTag() const;
    int count() const { return m_segments.size(); }
    QRectF segmentRect(int index) const;

signals:
    void tagClicked(int tag);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    struct Segment {
        QString text;
        int tag;
        qreal width;
    };
    int segmentAt(const QPointF &point) const;

    QVector<Segment> m_segments;
    int m_selected = -1;
    int m_tracked = -1;
    int m_pressed = -1;
};
