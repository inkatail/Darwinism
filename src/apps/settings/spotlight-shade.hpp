// The shade a search lays over the overview, with a round light left on every
// pane it finds, as System Preferences' SpotlightView draws it. The lights are
// the theme's pictures: black, and see-through where the light falls.

#pragma once

#include <QImage>
#include <QList>
#include <QPointF>
#include <QString>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class QTimer;
class QVariantAnimation;

class SpotlightShade : public QWidget
{
  public:
    // `looks` is the theme's [settings.overview].
    SpotlightShade(const QVariantMap& looks, const QString& theme_directory, QWidget* parent);

    // Whether the theme has the pictures; without them nothing is drawn.
    bool usable() const;

    struct Light
    {
        QPointF middle;
        // The one pane the search is sure of is lit fully.
        bool chosen;
    };
    // Shades everything but these, fading in unless it is shown already.
    void shine(const QList<Light>& lights);
    void fadeOut();
    // Puts the chosen light out and on again a few times, then calls `done`.
    void blink(const std::function<void()>& done);

    // The whole shade as drawn at full strength, before `spotlight_shade`.
    QImage mask() const;

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    void fadeTo(double strength);
    void changeBlink();
    static QImage picture(const QString& path, qreal density);

    QString found_picture;
    QString chosen_picture;
    double shade;
    QList<Light> lights;
    QVariantAnimation* fading;
    double strength = 0;
    bool leaving = false;
    QTimer* blinking;
    int blinks;
    int changes_left = 0;
    // While blinking, whether the chosen light is out.
    bool chosen_out = false;
    std::function<void()> after_blinking;
};
