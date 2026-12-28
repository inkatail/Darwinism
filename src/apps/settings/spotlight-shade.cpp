#include "spotlight-shade.hpp"

#include <QFile>
#include <QPainter>
#include <QTimer>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>
#include <utility>

SpotlightShade::SpotlightShade(const QVariantMap& looks, const QString& theme_directory, QWidget* parent)
    : QWidget(parent), shade(looks.value(QStringLiteral("spotlight_shade"), 0.25).toDouble()),
      fading(new QVariantAnimation(this)), blinking(new QTimer(this)),
      blinks(looks.value(QStringLiteral("spotlight_blinks"), 2).toInt())
{
    const auto path = [&looks, &theme_directory](const char* key) {
        const QString named = looks.value(QLatin1String(key)).toString();
        return named.isEmpty() ? QString() : theme_directory + QLatin1Char('/') + named;
    };
    found_picture = path("spotlight_found");
    chosen_picture = path("spotlight_chosen");

    setAttribute(Qt::WA_TransparentForMouseEvents);
    setFocusPolicy(Qt::NoFocus);
    hide();

    fading->setDuration(looks.value(QStringLiteral("spotlight_fade_ms"), 200).toInt());
    fading->setEasingCurve(QEasingCurve::InOutSine);
    connect(fading, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        strength = value.toDouble();
        update();
    });
    blinking->setInterval(looks.value(QStringLiteral("spotlight_blink_ms"), 100).toInt());
    connect(blinking, &QTimer::timeout, this, &SpotlightShade::changeBlink);
    connect(fading, &QVariantAnimation::finished, this, [this]() {
        if (leaving)
        {
            hide();
        }
    });
}

void SpotlightShade::blink(const std::function<void()>& done)
{
    const bool any_chosen =
        std::any_of(lights.cbegin(), lights.cend(), [](const Light& light) { return light.chosen; });
    if (blinking->isActive())
    {
        return;
    }
    if (isHidden() || !any_chosen || blinks <= 0)
    {
        done();
        return;
    }
    after_blinking = done;
    changes_left = 2 * blinks;
    changeBlink();
    blinking->start();
}

void SpotlightShade::changeBlink()
{
    chosen_out = !chosen_out;
    changes_left--;
    // Drawn before anything `after_blinking` does.
    repaint();
    if (changes_left > 0)
    {
        return;
    }
    blinking->stop();
    chosen_out = false;
    std::exchange(after_blinking, {})();
}

bool SpotlightShade::usable() const
{
    return !found_picture.isEmpty() && !chosen_picture.isEmpty() && QFile::exists(found_picture) &&
           QFile::exists(chosen_picture);
}

void SpotlightShade::shine(const QList<Light>& wanted)
{
    lights = wanted;
    if (isHidden() || leaving)
    {
        leaving = false;
        show();
        raise();
        fadeTo(shade);
    }
    update();
}

void SpotlightShade::fadeOut()
{
    if (isHidden() || leaving)
    {
        return;
    }
    // System Preferences puts the lights out first, so what fades is even.
    lights.clear();
    leaving = true;
    fadeTo(0);
}

void SpotlightShade::fadeTo(double wanted)
{
    fading->stop();
    fading->setStartValue(strength);
    fading->setEndValue(wanted);
    fading->start();
}

QImage SpotlightShade::picture(const QString& path, qreal density)
{
    QString dense = path;
    dense.insert(dense.lastIndexOf(QLatin1Char('.')), QStringLiteral("@2x"));
    const bool use_dense = density > 1 && QFile::exists(dense);
    QImage image(use_dense ? dense : path);
    image.setDevicePixelRatio(use_dense ? 2 : 1);
    return image;
}

QImage SpotlightShade::mask() const
{
    const qreal density = devicePixelRatioF();
    QImage mask(QSize(int(std::ceil(width() * density)), int(std::ceil(height() * density))),
        QImage::Format_ARGB32_Premultiplied);
    mask.setDevicePixelRatio(density);
    mask.fill(Qt::black);

    const QImage found = picture(found_picture, density);
    const QImage chosen = picture(chosen_picture, density);
    QPainter painter(&mask);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    // Each light keeps only as much of the shade as its own picture has, so
    // two that overlap light their shared part twice.
    painter.setCompositionMode(QPainter::CompositionMode_DestinationIn);
    for (const Light& light : lights)
    {
        if (light.chosen && chosen_out)
        {
            continue;
        }
        const QImage& image = light.chosen ? chosen : found;
        const QSizeF size = image.deviceIndependentSize();
        const QRectF place(light.middle - QPointF(size.width() / 2, size.height() / 2), size);
        painter.setClipRect(place);
        painter.drawImage(place, image);
    }
    return mask;
}

void SpotlightShade::paintEvent(QPaintEvent*)
{
    if (strength <= 0 || !usable())
    {
        return;
    }
    QPainter painter(this);
    painter.setOpacity(strength);
    painter.drawImage(QPointF(0, 0), mask());
}
