#include "Metal.h"

#include "AquaTheme.h"
#include "AquaWindow.h"

#include <QHash>
#include <QPainter>
#include <QPixmap>

#include <cmath>

namespace Metal {
bool available()
{
    return !Aqua::Theme::assetPath(QStringLiteral("calculator/key-active.png")).isEmpty();
}

QImage picture(const QString &name, qreal scale)
{
    static QHash<QString, QImage> cache;
    const bool large = scale > 1;
    QString path = Aqua::Theme::assetPath(QStringLiteral("calculator/") + name
                                          + (large ? QStringLiteral("@2x.png") : QStringLiteral(".png")));
    if (path.isEmpty())
        return {};
    const auto known = cache.constFind(path);
    if (known != cache.constEnd())
        return *known;
    QImage image(path);
    image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(large ? 2 : 1);
    cache.insert(path, image);
    return image;
}

void drawNinePart(QPainter &p, const QRectF &target, const QImage &picture, qreal left, qreal top, qreal right,
                  qreal bottom)
{
    if (picture.isNull())
        return;
    const qreal ratio = picture.devicePixelRatio();
    const QSizeF size = picture.deviceIndependentSize();
    const qreal sourceX[] = {0, left, size.width() - right, size.width()};
    const qreal sourceY[] = {0, top, size.height() - bottom, size.height()};
    const qreal targetX[] = {target.left(), target.left() + left, target.right() - right, target.right()};
    const qreal targetY[] = {target.top(), target.top() + top, target.bottom() - bottom, target.bottom()};
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            const QRectF from(QPointF(sourceX[column], sourceY[row]) * ratio,
                              QPointF(sourceX[column + 1], sourceY[row + 1]) * ratio);
            const QRectF to(QPointF(targetX[column], targetY[row]), QPointF(targetX[column + 1], targetY[row + 1]));
            if (from.isValid() && to.isValid())
                p.drawImage(to, picture, from);
        }
    }
    p.restore();
}

void drawWindow(QPainter &p, const QRectF &area, qreal windowTop, bool active, int contentBorder)
{
    if (!available()) {
        p.fillRect(area, Aqua::Theme::c().window);
        return;
    }
    const auto grey = [](int level) { return QColor(level, level, level); };
    const qreal borderEnd = windowTop + kTitleHeight + contentBorder;
    QLinearGradient light(0, borderEnd, 0, windowTop);
    if (active) {
        light.setColorAt(0, grey(180));
        light.setColorAt(0.25, grey(195));
        light.setColorAt(0.5, grey(210));
        light.setColorAt(1, grey(235));
    } else {
        light.setColorAt(0, grey(225));
        light.setColorAt(1, grey(250));
    }
    p.save();
    p.setClipRect(area, Qt::IntersectClip);
    p.fillRect(area, light);
    // The grain begins at the left edge and where the lighter part ends.
    const QPixmap grain = QPixmap::fromImage(picture(QStringLiteral("metal-grain"), p.device()->devicePixelRatio()));
    if (!grain.isNull()) {
        const QSizeF tile = grain.deviceIndependentSize();
        p.setCompositionMode(QPainter::CompositionMode_Overlay);
        p.setOpacity(0.3);
        const qreal offset = std::fmod(area.top() - borderEnd, tile.height());
        p.drawTiledPixmap(area, grain, QPointF(area.left(), offset < 0 ? offset + tile.height() : offset));
        p.setOpacity(1);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    p.restore();
}

void setTitleBar(Aqua::Window *window, int contentBorder)
{
    if (!available())
        return;
    window->titleBar()->setBackground(
        [contentBorder](QPainter &p, const QRectF &area, bool active) {
            drawWindow(p, area, area.top(), active, contentBorder);
            // Light from above on the window's edge.
            p.fillRect(QRectF(area.left(), area.top(), area.width(), 1 / p.device()->devicePixelRatio()),
                       QColor(255, 255, 255, 90));
        },
        QColor(0, 0, 0, 200));
}
}
