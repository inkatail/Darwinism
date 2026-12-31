// The confirmation sheet a display-mode change asks for: the panel of
// ConfirmationPanel.nib (docs/re/RE_SPEC_DisplaysPane.md §4), hosted as an
// overlay attached under the window's title bar, since Qt has no sheets and
// the compositor draws no attached panels.
//
// Its look comes from the theme, not from here: the body's colour from
// [controls] window_color, the bottom corner radius and rim from
// [window.frame], the buttons from [dialog] button* (the pictures with the
// room the default button's glow needs; Kvantum has no default-button state,
// so the sheet paints its buttons itself), and the shadow on the content
// under it from [menu] shadow, the closest contract an attached overlay has
// ([INFERRED] — the sheet's own shadow was not measured, see the spec).

#pragma once

#include <QColor>
#include <QList>
#include <QPixmap>
#include <QPoint>
#include <QString>
#include <QVariantMap>
#include <QWidget>

#include "settings-toolbar.hpp"

class QAbstractButton;
class Choices;
class QEventLoop;
class QKeyEvent;
class QLabel;
class QPaintEvent;
class QTimer;

// The theme's look for the sheet; empty values mean "not described", and the
// sheet keeps the toolkit's own look for what is missing.
struct ConfirmSheetLooks
{
    QColor background;               // [controls] window_color
    int bottom_radius = 0;           // [window.frame] bottom_corner_radius, else corner_radius
    // [window.frame] rim: one colour, or a list whose entries colour the edge
    // above, beside and below; stroked as one hairline just outside the edge
    // (none above: the sheet hangs from the title bar).
    QList<QColor> rim;
    settings_toolbar::Fill button;   // [dialog] button*
    settings_toolbar::Fill button_pressed;
    settings_toolbar::Fill button_default;
    settings_toolbar::Fill button_default_pressed;
    QString pictures;                // where the fills' images are (the theme directory)
    int button_baseline_row = 0;     // [dialog] button_text_baseline_row, counting from 1
    QColor shadow_color;             // [menu] shadow
    QPoint shadow_offset;
    int shadow_blur = 0;
    bool buttons_described = false;  // the theme gives [dialog] button fills
};

// The look the theme describes, read from the session's settings.
ConfirmSheetLooks confirmSheetLooks(const Choices& choices);

// The sheet's slide-down time in milliseconds, as AppKit's
// animationResizeTime: takes it with d the sheet's height:
// min(0.35, 181 ln(d/100 + 1) / 750) s, curve sin²(tπ/2) — QEasingCurve's
// InOutSine. The examples in docs/re/APPKIT_FACTS.md match: 100 pt 167 ms,
// 200 pt 265 ms, 327 pt and more the 350 ms cap. A metal window takes 1.5x;
// System Preferences has no metal.
int confirmSheetSlideMs(int height);

// One of the sheet's buttons, painted from the theme's [dialog] fills so the
// default button keeps the glow Kvantum cannot draw. No focus of its own:
// Return and Escape are the sheet's, and both revert.
class SheetButton : public QAbstractButton
{
  public:
    SheetButton(const QString& text, bool defaultButton, const ConfirmSheetLooks& looks, QWidget* parent = nullptr);

    bool isDefaultButton() const { return default_button; }

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    ConfirmSheetLooks looks;
    bool default_button;
};

// The sheet itself: a 390x158 panel centered under the title bar, its fields
// at the nib's places, sliding down over the window's content. True from
// exec() only when Confirm was clicked; Revert, Return, Escape and the count
// running out all revert.
class ConfirmSheet : public QWidget
{
  public:
    ConfirmSheet(QWidget* host, const QVariantMap& words, const ConfirmSheetLooks& looks);

    bool exec();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    QString word(const char* key, const char* fallback) const;
    void showCountdown();
    void finish(bool kept);

    ConfirmSheetLooks looks;
    QVariantMap words;
    QWidget* panel = nullptr;
    QLabel* countdown = nullptr;
    QTimer* tick = nullptr;
    QEventLoop* loop_ = nullptr;
    bool kept_ = false;
    int seconds_left;
};

// An NSBeginAlertSheet alert hosted the same way as the confirmation sheet:
// an overlay over the host window's content, the panel centered at its top,
// no title bar of its own, sliding down on the same AppKit timing. AppKit's
// alert sizes its panel to its text (390 pt is the floor here) and carries
// the application icon at the left of the texts; the icon is drawn when the
// theme names one, else the texts keep the whole width ([INFERRED] margins —
// docs/re/RE_SPEC_DisplaysPane.md §9). Used for the display-mode warning
// alerts and the Color tab's delete confirmation and its error sheet.
class AlertSheet : public QWidget
{
  public:
    // buttons: label -> is_default; the default button sits rightmost and
    // takes Return. exec() returns the clicked button's index, or -1 for
    // Escape (NSBeginAlertSheet's Cancel return code path).
    AlertSheet(QWidget* host, const ConfirmSheetLooks& looks, const QString& title, const QString& message,
               const QList<QPair<QString, bool>>& buttons, const QPixmap& icon = QPixmap());

    int exec();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

  private:
    void finish(int index);

    ConfirmSheetLooks looks;
    QWidget* panel = nullptr;
    QEventLoop* loop_ = nullptr;
    int result_ = -1;
    int default_index = 0;
};
