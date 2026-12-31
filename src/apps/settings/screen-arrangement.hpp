// The Display pane's picture of the screens, laid out as the desktop has
// them, each drawn to scale: Arrange.monitorPanel's DisplayProxy
// (docs/re/RE_SPEC_DisplaysPane.md §6). Clicking one picks it for the pane;
// dragging one moves it along the others' edges (screen-layout.hpp). The main screen carries a bar for the menu
// bar, which can be dragged onto another screen to move the menu bar and
// dock there.

#pragma once

#include <QColor>
#include <QList>
#include <QMap>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QVariantMap>
#include <QWidget>

struct ArrangedScreen
{
    QString name;
    QString label;
    // On the desktop, in logical pixels.
    QRect at;
};

class ScreenArrangement : public QWidget
{
    Q_OBJECT

  public:
    // `looks` is the theme's [settings.display].
    explicit ScreenArrangement(const QVariantMap& looks, QWidget* parent = nullptr);

    void setScreens(const QList<ArrangedScreen>& screens);
    void setMain(const QString& name);
    void setPicked(const QString& name);

    QSize sizeHint() const override;

  signals:
    void picked(const QString& name);
    // A screen was let go: where every screen now stands.
    void arranged(const QMap<QString, QRect>& screens);
    void mainChosen(const QString& name);

  protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

  private:
    // From the desktop's pixels to the widget's and back. The fit is worked
    // out once per press, so a screen being dragged does not rescale the rest.
    void fit();
    QRectF drawn(const QRect& at) const;
    QRectF menuBarOf(const QRectF& screen) const;
    int screenAt(const QPointF& point) const;
    // Where the screen `index` may stand nearest to `wanted`.
    QPoint besideOthers(const QRect& wanted, int index) const;

    QColor background;
    QColor border;
    QColor screen_color;
    QColor held_line;
    QColor bar_color;
    QColor held_bar_color;
    QColor line;

    QList<ArrangedScreen> screens;
    QString main;
    QString picked_name;
    double ratio = 1;
    QPointF offset;

    // While the pointer is down: the screen held, or the menu bar.
    int held = -1;
    bool holding_menu_bar = false;
    bool dragged = false;
    QPointF pressed_at;
    QPoint held_from;
    QPointF menu_bar_at;
    // News of the screens that came while one was held.
    QList<ArrangedScreen> waiting;
    bool has_waiting = false;
};
