#pragma once

#include <QBasicTimer>
#include <QRectF>
#include <QObject>
#include <QVariantAnimation>

class QPainter;
class QScrollBar;

// Draws a scroll bar over the contents: only the knob, only while scrolling,
// and wider on a track while the pointer is over it. A bar that is not shown
// lets clicks through to what is below. Sizes and times: "Scroll bars" in
// docs/re/APPKIT_FACTS.md.
class OverlayScrollBar : public QObject {
    Q_OBJECT
public:
    // Whether bars are to be drawn so: the config's `interface.scroll_bars`.
    // Unless that says "always" or "when_scrolling", they are as long as no
    // mouse is connected, like 10.9's "Automatically based on mouse or trackpad".
    static bool wanted();
    // Whether the kernel's list of input devices has a mouse. A touchpad's
    // movements are absolute, so only what reports relative ones counts.
    static bool listsMouse(const QByteArray &devices);

    static constexpr int Extent = 16;
    static constexpr int ShortestKnob = 26;

    // Takes over the drawing of a bar; a second call only changes the colors.
    static OverlayScrollBar *attach(QScrollBar *bar, bool lightKnob);
    // The same for a bar whose style knows nothing of such bars: also gives it
    // the size and the place over the contents.
    static OverlayScrollBar *attachWithStyle(QScrollBar *bar, bool lightKnob);
    // Gives the bar back to the style, or to the program's if it got its own.
    static void detach(QScrollBar *bar);

    bool isShown() const { return m_shown; }
    qreal expansion() const { return m_expansion.currentValue().toReal(); }
    // The knob with its outline, in the bar.
    QRectF knobRect() const;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void timerEvent(QTimerEvent *event) override;

private:
    OverlayScrollBar(QScrollBar *bar, bool lightKnob);
    void show();
    void hideAfter(int ms);
    void letClicksThrough(bool through);
    void paint(QPainter &p) const;

    QScrollBar *m_bar;
    bool m_lightKnob;
    bool m_shown = false;
    QBasicTimer m_hide;
    QVariantAnimation m_opacity;
    QVariantAnimation m_expansion;
};
