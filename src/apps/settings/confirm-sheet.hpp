// The sheets of the settings window: panels that hang from its tool bar and
// keep it waiting for an answer. Qt has no sheets and the compositor draws no
// attached panels, so a sheet is an overlay over the window's content.
//
// ConfirmSheet is the panel of ConfirmationPanel.nib, AlertSheet what AppKit
// makes for NSBeginAlertSheet. Where everything goes is in
// docs/re/RE_SPEC_DisplaysPane.md §4.
//
// The look comes from the theme: [dialog.sheet], and the buttons from
// [dialog] (Kvantum has no default-button state, so the sheet paints them
// itself). A theme without [dialog.sheet] gets a sheet made from its windows'
// frame and its menus' shadow.

#pragma once

#include <QAbstractButton>
#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QList>
#include <QPixmap>
#include <QPoint>
#include <QString>
#include <QVariantMap>
#include <QWidget>

#include "settings-toolbar.hpp"

class Choices;
class QEventLoop;
class QKeyEvent;
class QPaintEvent;
class QTimer;
class QVariantAnimation;

// The theme's look for a sheet; empty values mean "not described".
struct ConfirmSheetLooks
{
    QColor background;       // [dialog.sheet] background, else [controls] window_color
    int background_blur = 0; // how far a translucent background blurs what is behind it
    int bottom_radius = 0;   // [dialog.sheet] corner_radius, else [window.frame]'s
    // The line just outside the edge: one colour, or a list for the edge above
    // (a sheet has none), beside and below.
    QList<QColor> rim;
    // What the bar above casts on the sheet: a colour for each row, from the top.
    QList<QColor> top_shadow;
    QColor shadow_color; // [dialog.sheet] shadow, else [menu] shadow
    QPoint shadow_offset;
    int shadow_blur = 0;           // twice the blur's standard deviation
    settings_toolbar::Fill button; // [dialog] button*
    settings_toolbar::Fill button_pressed;
    settings_toolbar::Fill button_default;
    settings_toolbar::Fill button_default_pressed;
    settings_toolbar::Fill button_default_pulse; // [dialog] button_default_pulse; empty for none
    int pulse_ms = 1000;                         // [dialog] button_pulse_ms: once in and out
    QString pictures;                            // where the fills' images are (the theme directory)
    int button_height = 0;                       // [dialog] button_height: the pictures' own; 0 fills the frame
    int button_baseline_row = 0;                 // [dialog] button_text_baseline_row, counting from 1
    bool buttons_described = false;              // the theme gives [dialog] button fills
};

// The look the theme describes, read from the session's settings.
ConfirmSheetLooks confirmSheetLooks(const Choices& choices);

// How long a sheet slides, in milliseconds: AppKit's animationResizeTime:
// with the sheet's height (docs/re/APPKIT_FACTS.md).
int confirmSheetSlideMs(int height);

// How wide an alert makes a button, from the width of its title: the visible
// button is a multiple of 6 points, at least 79, with 6 points of room at
// each side.
int alertButtonWidth(int title_width);

// One of a sheet's buttons, painted from the theme's [dialog] fills. It takes
// no focus: Return and Escape belong to the sheet.
class SheetButton : public QAbstractButton
{
  public:
    SheetButton(const QString& text, bool defaultButton, const ConfirmSheetLooks& looks, QWidget* parent = nullptr);

    bool isDefaultButton() const { return default_button; }
    // How much of the pulse's picture shows over the plain one, `ms` after it began.
    static qreal pulseAt(int ms, int period_ms);

  protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

  private:
    bool pulses() const;

    QTimer* beat = nullptr;
    QElapsedTimer beating;
    ConfirmSheetLooks looks;
    bool default_button;
};

// Text as an NSTextField label sets it: wrapped 2 points inside the frame at
// each side, lines a fixed distance apart, the first at the top.
class SheetText : public QWidget
{
  public:
    SheetText(const QString& text, const QFont& font, int line_height, QWidget* parent = nullptr);

    QString text() const { return shown; }
    void setText(const QString& text);
    int heightForWidth(int width) const override;

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    // Lays the text out in `width` and, with a painter, draws it. The number of lines.
    int layOut(int width, QPainter* painter) const;

    QString shown;
    int line_height;
};

// What both sheets share: the panel's place under the bar, its slide, its
// chrome and the wait for an answer.
class SheetOverlay : public QWidget
{
  public:
    // The panel's top, in the window: under the tool bar if it has one.
    int attachedTop() const;

  protected:
    SheetOverlay(QWidget* host, const ConfirmSheetLooks& looks);

    QAbstractButton* addButton(const QString& text, bool is_default);
    // Slides the panel down, waits for finish(), slides it up again.
    int run();
    void finish(int result);
    // The answer Return and Escape give; false for none.
    virtual bool answerFor(int key, int& result) const = 0;

    bool eventFilter(QObject* watched, QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

    ConfirmSheetLooks looks;
    QWidget* panel = nullptr; // holds the fields; the overlay paints its body

  private:
    void place();
    void slide(int from, int to);
    void takeBackdrop();
    // Tells the compositor, which draws the title bar, to grey the close button.
    void setCloseEnabled(bool enabled);

    QWidget* stage = nullptr; // the room under the bar, which cuts the panel off while it slides
    QImage shadow;            // of the whole panel, drawn once
    QImage backdrop;          // the window's content, blurred, for a translucent body
    QEventLoop* loop_ = nullptr;
    int result_ = -1;
    bool answered = false;
};

// Asks whether to keep a new display mode, and counts down. True from exec()
// only when Confirm was clicked; Revert, Return, Escape and the end of the
// count all revert.
class ConfirmSheet : public SheetOverlay
{
  public:
    ConfirmSheet(QWidget* host, const QVariantMap& words, const ConfirmSheetLooks& looks);

    bool exec();

  protected:
    bool answerFor(int key, int& result) const override;

  private:
    QString word(const char* key, const char* fallback) const;
    void showCountdown();

    QVariantMap words;
    SheetText* countdown = nullptr;
    QTimer* tick = nullptr;
    int seconds_left;
};

// An alert with the program's icon, a bold question, a note under it and its
// buttons.
class AlertSheet : public SheetOverlay
{
  public:
    // buttons: label -> is_default, from left to right. exec() returns the
    // index of the clicked button, or -1 for Escape.
    AlertSheet(QWidget* host, const ConfirmSheetLooks& looks, const QString& title, const QString& message,
        const QList<QPair<QString, bool>>& buttons, const QPixmap& icon = QPixmap());

    int exec();

  protected:
    bool answerFor(int key, int& result) const override;

  private:
    int default_index = 0;
    int button_count = 0;
};

// The two everyday alerts, on the window `pane` is in, with the program's icon.

// A question with the button `yes` and Cancel. Return presses the default
// button: Cancel for what can't be undone.
bool askOnSheet(QWidget* pane, const Choices& choices, const QString& question, const QString& note, const QString& yes,
    bool cancel_is_default);

// Something to know, with OK.
void tellOnSheet(QWidget* pane, const Choices& choices, const QString& title, const QString& note = QString());

// Says that a setting couldn't be saved, and why.
void tellNotSaved(QWidget* pane, const Choices& choices, const QString& problem);
