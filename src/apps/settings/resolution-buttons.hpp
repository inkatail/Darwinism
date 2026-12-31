// The five pictures a high-density screen's size is chosen with, from Larger
// Text to More Space: Display.nib's _4KGroup and the ResolutionButtons in it
// (docs/re/RE_SPEC_DisplaysPane.md). The pictures are the theme's
// ([settings.display] resolution_pictures).

#pragma once

#include <QAbstractButton>
#include <QList>
#include <QString>
#include <QVariantMap>
#include <QWidget>

#include "settings-toolbar.hpp"

class Choices;
class QTimer;

// One picture, with a ring behind it while it is chosen, pointed at or has the
// keyboard.
class ResolutionButton : public QAbstractButton
{
  public:
    ResolutionButton(const QString& picture, const QString& selected, const QString& hover, QWidget* parent);

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    QString picture;
    QString selected;
    QString hover;
};

class ResolutionButtons : public QWidget
{
    Q_OBJECT

  public:
    // `words` is the config's [settings.words].
    ResolutionButtons(const Choices& choices, const QVariantMap& words, QWidget* parent);

    // Whether the theme has the pictures; without them the sizes are a list.
    bool usable() const { return !buttons.isEmpty(); }
    // The first size is the one with the largest text, at the left.
    int count() const { return int(buttons.size()); }
    void setChosen(int index);
    int chosen() const { return chosen_index; }
    // The line under the box about a slower scaled size.
    void setWarning(bool shown);

  signals:
    void picked(int index);
    // The size pointed at; -1 a moment after the pointer left them all.
    void pointedAt(int index);

  protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    QList<ResolutionButton*> buttons;
    int chosen_index = -1;
    bool warning = false;
    QTimer* left_later = nullptr;
    QString directory;
    settings_toolbar::Fill box;
    QString line;
    QString larger_text;
    QString more_space;
    QString warning_text;
};
