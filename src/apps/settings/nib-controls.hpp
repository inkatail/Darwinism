// The controls of panes laid out by their nibs' frames: words, checkboxes and
// radio buttons with their baselines where AppKit puts them, and the round
// help button.

#pragma once

#include <QAbstractButton>
#include <QCheckBox>
#include <QLabel>
#include <QRadioButton>
#include <QStyle>
#include <QStyleOptionButton>
#include <QStylePainter>

#include "pane-parts.hpp"

// From the top of a field to the baseline, and from line to line: 13 point
// text, 11 point notes.
inline constexpr int baseline_px = 14;
inline constexpr int line_px = 17;
inline constexpr int small_baseline_px = 11;
inline constexpr int small_line_px = 14;
// From a checkbox's or radio button's left edge to its words.
inline constexpr int button_text_left = 20;

// Text with its first baseline on a given line of the page, whatever the font.
class Words : public QLabel
{
  public:
    Words(const QString& text, int baseline, int line_height, QWidget* parent);

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    int baseline;
    int line_height;
};

// A checkbox or radio button: the style's own, with its words where AppKit
// puts them.
template <class Button, QStyle::ControlElement element> class Choice : public Marked<Button>
{
  public:
    using Marked<Button>::Marked;

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QStylePainter painter(this);
        QStyleOptionButton option;
        this->initStyleOption(&option);
        option.text.clear();
        option.state &= ~QStyle::State_HasFocus;
        painter.drawControl(element, option);
        const auto group = this->isEnabled() ? QPalette::Active : QPalette::Disabled;
        painter.setPen(this->palette().color(group, QPalette::WindowText));
        painter.drawText(QPoint(button_text_left, baseline_px), this->text());
        const QSizeF box(16, 16);
        this->paintMark(painter, QRectF(QPointF(1, 1), box), element == QStyle::CE_RadioButton ? 8 : 3);
    }
};
using CheckBox = Choice<QCheckBox, QStyle::CE_CheckBox>;
using RadioButton = Choice<QRadioButton, QStyle::CE_RadioButton>;

// The round button with a question mark: AppKit's, from the theme's pictures
// ([settings.general] help_button).
class HelpButton : public Marked<QAbstractButton>
{
  public:
    HelpButton(const QString& directory, const QVariantMap& looks, QWidget* parent);

  protected:
    void paintEvent(QPaintEvent*) override;

  private:
    QString normal;
    QString pressed;
    QString inactive;
};
