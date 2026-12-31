// Small parts that more than one pane is built from.

#pragma once

#include <QColor>
#include <QComboBox>
#include <QFocusEvent>
#include <QFont>
#include <QList>
#include <QFontMetrics>
#include <QPainter>
#include <QSize>
#include <QString>
#include <QVariantMap>

#include <functional>

#include "settings-toolbar.hpp"

class QCheckBox;
class QFocusEvent;
class QKeyEvent;
class QMenu;
class QSlider;
class QWheelEvent;
class QWidget;
class Choices;

// A slider with a small word under each end ("Small" ... "Large").
QWidget* with_end_words(QSlider* slider, const QString& low, const QString& high);

// Calls `apply` with the slider's value as it moves, at most once every
// `every_ms` and always with where it stops: for a setting that is felt at
// once (volume, brightness), each step would be a command of its own.
void follow_slider(QSlider* slider, int every_ms, const std::function<void(int)>& apply);

// A slider over fixed `stops`, at the one nearest to `current`. It calls
// `write` with the stop it rests on: when let go, or a moment after a key
// moved it, so a setting the session must rewrite its files for is written
// once, not at every step.
QSlider* stops_slider(const QList<double>& stops, double current, const std::function<void(double)>& write);

// A checkbox with a line of smaller text under it that says what it means.
QWidget* with_note(QCheckBox* box, const QString& note);

// The same for any control, the note `indent_px` in from its left edge.
QWidget* with_note_under(QWidget* control, const QString& note, int indent_px);

// Broken at spaces into lines no wider than `widest`.
QString in_lines_of(const QString& text, const QFontMetrics& metrics, int widest);

QFont scaled_font(const QFont& font, double scale);

// Pop-up menus and fields in a pane's forms as wide as OS X draws them: the
// Sound pane's output menu is 262 wide in its 642-wide page, and the password
// sheet's fields are 225. Panes that fix a width keep it.
void widen_fields(QWidget* pane);

inline constexpr int aqua_popup_width_px = 262;
inline constexpr int aqua_field_width_px = 225;

// A pane with a list and the chosen item's details beside it, inside the
// window's 20 px margin.
inline const QSize source_list_size(232, 361);
inline const QSize detail_box_size(391, 367);
inline constexpr int list_to_box_px = 5;
inline constexpr int box_margin_px = 18;
// A little narrower than the box: a line that fits to the pixel is cut off
// by the box's own frame.
inline constexpr int box_text_width_px = 391 - 2 * 18 - 12;
// The pane's text at the top is as wide as the pane (668 less the 20 px margins).
inline constexpr int intro_width_px = 628;
// Notes are 11 pt where the rest is 13 pt.
inline constexpr double small_words_scale = 11.0 / 13.0;
inline constexpr int pane_spacing_px = 14;

// Inside a pop-up button's frame: where the words' baseline sits and where a
// swatch would stand, as AppKit draws them. Measured on the original's
// pictures; every pane's pop-up buttons share them.
inline constexpr int pop_up_content_left = 11;
inline constexpr int pop_up_swatch_top = 6;
inline constexpr int pop_up_swatch_gap = 4;
inline constexpr int pop_up_baseline = 17;
inline const QSize swatch_size(24, 12);

// The ring of the control with the keyboard; the palette's highlight if
// unset. A pane sets it once from ring_color() when it builds its controls.
extern QColor mark_color;

// The focus ring's color, as [settings.toolbar] focus_color has it.
QColor ring_color(const Choices& choices);

// Marks the control the keyboard has reached with Tab. A click leaves no mark,
// as OS X's controls don't take the keyboard by one.
template <class Control> class Marked : public Control
{
  public:
    using Control::Control;

  protected:
    void focusInEvent(QFocusEvent* event) override
    {
        marked = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
        Control::focusInEvent(event);
    }

    void paintMark(QPainter& painter, const QRectF& box, qreal radius)
    {
        if (!marked || !this->hasFocus())
        {
            return;
        }
        QColor color = mark_color.isValid() ? mark_color : this->palette().color(QPalette::Highlight);
        color.setAlphaF(0.6F);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(color, 2));
        painter.drawRoundedRect(box, radius, radius);
    }

  private:
    bool marked = false;
};

// A pop-up menu's bezel in its three states, and its menu's looks.
struct PopUpLooks
{
    QString directory;
    QVariantMap menu;
    settings_toolbar::Fill normal;
    settings_toolbar::Fill pressed;
    settings_toolbar::Fill disabled;
};

// The bezels of [settings.general], or else those the theme's other pop-up
// menus have ([controls.popup_button]).
PopUpLooks pop_up_looks(Choices& choices);

// A pop-up button drawn with the theme's picture at its own height, its
// swatch and words where AppKit puts them; the style's own box without a
// picture. Its menu opens over the button with the chosen item ticked, as
// AppKit's does, instead of the toolkit's list dropping below it. Neither
// the wheel nor the arrow keys change it with the menu shut.
class PopUpMenu : public Marked<QComboBox>
{
  public:
    PopUpMenu(PopUpLooks looks, QWidget* parent);

  protected:
    void showPopup() override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void hidePopup() override;
    void paintEvent(QPaintEvent* event) override;

  private:
    PopUpLooks looks;
    QMenu* menu = nullptr;
};

// Sets whether a pop-up menu's item can be chosen.
void set_item_enabled(QComboBox* menu, int index, bool enabled);
