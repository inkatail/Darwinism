// The Settings window's toolbar controls as OS X 10.9 draws them: the theme's
// own pictures of ProKit's capsule (Back and Forward joined, and Show All) and
// of its toolbar search field, with the glyphs inside them, instead of the
// toolkit's buttons.
//
// The theme says all of it in [settings.toolbar] (docs/themes/programs.md).
// A theme without that table gets the window's ordinary controls.
//
// The values are the ones the App Store's toolbar reads from [app_store], with
// the same names, so a look describes its toolbars once.

#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QLineEdit>
#include <QList>
#include <QMargins>
#include <QPointer>
#include <QSize>
#include <QString>
#include <QVariant>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class QPainter;
class QPixmap;

namespace settings_toolbar
{
// A theme fill: a colour, a gradient (top to bottom), or a picture stretched
// by its slices, each with an optional radius and border.
struct Fill
{
    QColor color;
    QList<QColor> gradient;
    QList<double> positions;
    QString image;
    QMargins slice;
    int radius = 0;
    QColor border_color;
    double border_width = 0;
};

// A colour, a gradient's list, or a table with one of them.
Fill fill_from(const QVariant& value);

// [settings.toolbar], as the theme gives it.
struct Looks
{
    // False for a theme without the table: the window draws its own controls.
    bool present = false;
    // Where the theme's pictures are.
    QString directory;

    // The bar's height under the title bar, 0 for the toolkit's own.
    int height = 0;
    // Between the bar's ends and its controls, and between the pair and
    // Show All.
    int margin = 6;
    int gap = 8;
    // From the top of the bar to the controls: OS X puts them near the title
    // bar rather than in the middle of the bar.
    int controls_top = 2;
    // The size of the controls' words, in pixels.
    int text_size = 11;

    Fill search_field;

    QSize back_forward_size{52, 22};
    QSize show_all_size{52, 22};
    QSize search_field_size{148, 23};

    Fill back_forward;
    Fill back_forward_pressed;
    Fill back_forward_inactive;
    Fill separator;
    int separator_width = 1;
    int separator_top = 1;
    int separator_bottom = 2;

    // Show All is the same capsule unless the theme gives it its own fills.
    Fill show_all;
    Fill show_all_pressed;
    Fill show_all_inactive;

    QString back_glyph;
    QString back_glyph_disabled;
    QString forward_glyph;
    QString forward_glyph_disabled;
    QString search_icon;

    QColor arrow_color{45, 45, 45};
    QColor show_all_text_color;
    QColor search_text_color;
    // The ring around the field while it has the keyboard; the palette's
    // highlight when the theme names none.
    QColor focus_color;
    // The ring's strength, 0 to 1, for each half point from its outside in,
    // and how far outside the field it starts, in points.
    QList<qreal> focus_ring;
    qreal focus_ring_outside = 0;
    // Points of light under the controls that are part of their pictures; what
    // is in a control is centred over them.
    int light_below = 0;
};

Looks looks_from(const QVariantMap& table, const QString& directory);

// One of the theme's fills in a rectangle.
void paint_fill(QPainter& painter, const QRectF& box, const Fill& fill, const QString& directory);

// The theme's picture at the scale it is drawn at, else a null one.
QPixmap picture(const QString& path, qreal device_pixel_ratio);

// A theme's colour, #rrggbb or #rrggbbaa.
QColor read_color(const QVariant& value, const QColor& otherwise = QColor());

// Back and Forward, one capsule with a line between its halves, as OS X's
// toolbars have them. A half that has nowhere to go is greyed and can't be
// pressed; a pressed half darkens on its own. While the window isn't the
// active one the capsule is the lighter back_forward_inactive.
class HistoryPair : public QWidget
{
  public:
    explicit HistoryPair(Looks looks, QWidget* parent = nullptr);

    void setCanGoBack(bool can);
    void setCanGoForward(bool can);
    // The halves' tooltips, in the config's words.
    void setWords(const QString& back, const QString& forward);

    std::function<void()> backChosen;
    std::function<void()> forwardChosen;

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent*) override;
    void showEvent(QShowEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    // 0 is Back, 1 is Forward, -1 is neither.
    int half_at(const QPoint& point) const;
    bool usable(int half) const;
    bool window_active() const;

    Looks looks;
    bool can_go_back = false;
    bool can_go_forward = false;
    int pressed = -1;
    QString back_word;
    QString forward_word;
    QPointer<QWidget> watched_window;
};

// Show All: one segment of the same capsule, with the theme's words in it. The
// window draws it disabled while all the panes are shown.
class ShowAllButton : public QAbstractButton
{
  public:
    explicit ShowAllButton(Looks looks, QWidget* parent = nullptr);

  protected:
    void paintEvent(QPaintEvent*) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    bool window_active() const;

    Looks looks;
    QPointer<QWidget> watched_window;
};

// The toolbar's search field: the theme's rounded field, with its magnifier at
// the field's left end as NSSearchField draws it, and the word the field names
// itself with beside it while the field is empty. Escape empties it.
class SearchField : public QLineEdit
{
  public:
    explicit SearchField(Looks looks, QWidget* parent = nullptr);

    // The word in the field while it is empty, and its name for the screen reader.
    void setSearchWord(const QString& word);

  protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    // OS X keeps the magnifier 6 pixels from the field's left end, and the
    // words start a few pixels after it.
    static constexpr qreal magnifier_center = 12.5;
    static constexpr int magnifier_width = 13;

    bool window_active() const;
    void paint_magnifier(QPainter& painter, const QPointF& center);
    void place_ring();
    int word_width() const;

    Looks looks;
    QString word;
    QPointer<QWidget> watched_window;
    // The light around the field, which reaches past its edges and so lies
    // over the window.
    QPointer<QWidget> ring;
};
} // namespace settings_toolbar
