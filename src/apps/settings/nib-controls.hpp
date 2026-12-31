// The controls of panes laid out by their nibs' frames: words, checkboxes and
// radio buttons with their baselines where AppKit puts them, push
// buttons, a tab view's strip, a table view of one column, and the round help
// button.

#pragma once

#include <QAbstractButton>
#include <QCheckBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QTabBar>

#include "pane-parts.hpp"
#include "settings-toolbar.hpp"

class Choices;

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

// A push button in its nib's frame, 32 high, from the theme's pictures
// ([controls.button]). The style cuts their round ends off at this size; it is
// used only if the theme has no pictures.
class PushButton : public Marked<QPushButton>
{
  public:
    PushButton(const QString& text, const QString& directory, const QVariantMap& looks, QWidget* parent);

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    QString directory;
    settings_toolbar::Fill normal;
    settings_toolbar::Fill pressed;
    settings_toolbar::Fill disabled;
};

// The tabs of a tab view: segments of one capsule with a line between them,
// from the theme's pictures ([controls.tabs]). The style draws each tab as a
// piece of its own and leaves a gap beside the selected one; it is used only
// if the theme has no pictures.
class TabStrip : public Marked<QTabBar>
{
  public:
    TabStrip(const QString& directory, const QVariantMap& looks, QWidget* parent);

  protected:
    QSize tabSizeHint(int index) const override;
    QSize minimumTabSizeHint(int index) const override { return tabSizeHint(index); }
    void paintEvent(QPaintEvent* event) override;

  private:
    QString directory;
    settings_toolbar::Fill normal;
    settings_toolbar::Fill selected;
    QColor selected_text;
};

// A table view of one column in a scroll view with a one point border. The
// chosen row has the selection's color only while the list has the keyboard.
class TableList : public QListWidget
{
  public:
    TableList(const Choices& choices, QWidget* parent);

    QColor selectionColor() const;
    QColor selectedTextColor() const;

  protected:
    bool event(QEvent* event) override;

  private:
    QColor top_edge;
    QColor other_edges;
    QColor selection;
    QColor selected_text;
    QColor resting_selection;
};

// The rows of a TableList: 17 high with 2 between them.
class TableRows : public QStyledItemDelegate
{
  public:
    explicit TableRows(TableList* list) : QStyledItemDelegate(list), list(list) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

  private:
    TableList* list;
};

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
