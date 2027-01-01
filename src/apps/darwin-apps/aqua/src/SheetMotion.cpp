#include "SheetMotion.h"

#include <QCoreApplication>
#include <QPainter>
#include <QVariantAnimation>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace Aqua {
namespace {
constexpr double Pi = M_PI;
constexpr double EyeDistance = 500;
constexpr double Bulge = 75;
constexpr double Start = 0.03; // the first step already shows something

double resizeMs(double way)
{
    return std::min(350.0, 181 * std::log(std::max(0.0, way) / 100 + 1) / 0.75);
}
} // namespace

SheetMotion SheetMotion::of(const QSizeF &sheet, double window, bool bends)
{
    return {sheet, std::min(sheet.width(), window), bends || sheet.width() > window};
}

double SheetMotion::fallMs() const
{
    return resizeMs(sheet.height());
}

double SheetMotion::spreadMs() const
{
    return resizeMs((sheet.width() - slit) / 2);
}

int SheetMotion::duration() const
{
    if (slit < sheet.width())
        return qRound(fallMs() + spreadMs());
    return qRound(bends ? fallMs() * 1.5 : fallMs());
}

double SheetMotion::eased(double time)
{
    const double s = std::sin(std::clamp(time, 0.0, 1.0) * Pi / 2);
    return s * s;
}

SheetMotion::Shape SheetMotion::shape(double progress) const
{
    const double falls = !bends ? 1 : std::max(0.1, fallMs() / std::max(1, duration()));
    const double fallen = (std::clamp(progress, Start, falls) - Start) / (falls - Start);
    const double spread = falls < 1 ? std::clamp((progress - falls) / (1 - falls), 0.0, 1.0) : 1;
    const double depth = bends ? Bulge * (1 - fallen * fallen) : 0;
    return {sheet.height() * fallen, depth, depth * Pi / 2, (sheet.width() - slit) / 2 * (1 - spread), fallen};
}

SheetMotion::Row SheetMotion::row(const Shape &shape, double along) const
{
    double y = along;
    double towards = 0;
    if (shape.depth > 0 && along <= shape.roll) {
        const double angle = along / shape.depth;
        y = shape.depth * (1 - std::cos(angle));
        towards = shape.depth * std::sin(angle);
    } else if (shape.depth > 0) {
        y = shape.depth + along - shape.roll;
        towards = shape.depth * std::cos((along - shape.roll) / sheet.height() * Pi / 2);
    }
    const double near = EyeDistance / (EyeDistance - towards);
    const double missing = shape.spread * (1 - std::sin(along / sheet.height() * Pi / 2));
    return {y * near, (sheet.width() / 2 - missing) * near};
}

SheetPicture::SheetPicture(QWidget *window, const QPixmap &picture, const QPoint &slit, const SheetMotion &motion)
    : QWidget(window)
    , m_picture(picture)
    , m_slit(slit)
    , m_motion(motion)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setGeometry(0, slit.y(), window->width(), window->height() - slit.y());
}

void SheetPicture::setProgress(double progress)
{
    m_progress = progress;
    update();
}

void SheetPicture::run(QWidget *sheet, const SheetMotion &motion, bool out)
{
    QWidget *window = sheet->parentWidget();
    const QRect at = sheet->geometry();
    QPointer<SheetPicture> picture = new SheetPicture(window, sheet->grab(), {at.x() + at.width() / 2, at.y()}, motion);
    QVariantAnimation way;
    way.setDuration(motion.duration());
    way.setStartValue(0.0);
    way.setEndValue(1.0);
    connect(&way, &QVariantAnimation::valueChanged, picture, [picture, out](const QVariant &time) {
        const double done = SheetMotion::eased(time.toDouble());
        picture->setProgress(out ? done : 1 - done);
    });
    picture->show();
    picture->raise();
    sheet->hide();
    way.start();
    // The picture goes with its window.
    while (picture && window->isVisible() && way.state() == QAbstractAnimation::Running)
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents);
    delete picture;
}

void SheetPicture::paintEvent(QPaintEvent *)
{
    const SheetMotion::Shape shape = m_motion.shape(m_progress);
    if (shape.out <= 0)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const double scale = m_picture.devicePixelRatio();
    const double height = m_motion.sheet.height();
    // Row by row of the screen, each from the place of the sheet that is there.
    const double line = 1 / devicePixelRatioF();
    double along = 0;
    for (double y = 0; y < this->height(); y += line) {
        const double middle = y + line / 2;
        while (along < shape.out && m_motion.row(shape, along).y < middle)
            along += line / 4;
        if (along >= shape.out)
            break;
        const double half = m_motion.row(shape, along).half;
        const QRectF target(m_slit.x() - half, y, 2 * half, line);
        const double from = std::floor((height - shape.out + along) * scale);
        p.drawPixmap(target, m_picture, QRectF(0, from, m_picture.width(), 1));
        if (shape.depth <= 0)
            continue;
        // The roll shines, the part that hangs is darker in its middle.
        const auto wave = [](double share) { return (1 - std::cos(share * 2 * Pi)) / 2; };
        const double away = 1 - shape.flat;
        if (along <= shape.roll)
            p.fillRect(target, QColor::fromRgbF(1, 1, 1, float(0.75 * wave(along / shape.roll) * (away + 1) / 2)));
        else
            p.fillRect(target, QColor::fromRgbF(0, 0, 0, float(0.35 * wave((along - shape.roll) / height) * away)));
    }
}

} // namespace Aqua
