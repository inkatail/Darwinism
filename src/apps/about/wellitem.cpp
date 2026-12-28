#include "wellitem.hpp"

#include <QPainter>
#include <QQuickWindow>
#include <cmath>

ToolbarWellItem::ToolbarWellItem(QQuickItem* parent) : QQuickPaintedItem(parent) {}

void ToolbarWellItem::setEdgeEnd(const QColor& color)
{
    if (m_edgeEnd == color)
    {
        return;
    }
    m_edgeEnd = color;
    emit edgeEndChanged();
    update();
}

void ToolbarWellItem::setEdgeMid(const QColor& color)
{
    if (m_edgeMid == color)
    {
        return;
    }
    m_edgeMid = color;
    emit edgeMidChanged();
    update();
}

void ToolbarWellItem::setInnerEnd(const QColor& color)
{
    if (m_innerEnd == color)
    {
        return;
    }
    m_innerEnd = color;
    emit innerEndChanged();
    update();
}

void ToolbarWellItem::setInnerMid(const QColor& color)
{
    if (m_innerMid == color)
    {
        return;
    }
    m_innerMid = color;
    emit innerMidChanged();
    update();
}

void ToolbarWellItem::setMiddleEnd(const QColor& color)
{
    if (m_middleEnd == color)
    {
        return;
    }
    m_middleEnd = color;
    emit middleEndChanged();
    update();
}

void ToolbarWellItem::setMiddleMid(const QColor& color)
{
    if (m_middleMid == color)
    {
        return;
    }
    m_middleMid = color;
    emit middleMidChanged();
    update();
}

// One strip's colour at height fraction t: CoreUI's ShadeRectMulti makes a
// vertical axial gradient with stops at 0, 0.5 and 1 — the end colour, the
// mid colour, the end colour again — and MultiGradientEvaluate lerps the
// non-premultiplied channels linearly between them, so the ramp is
// end + (mid - end) * (1 - |2t - 1|).
static void rampColor(
    const QColor& end, const QColor& mid, double t, double& red, double& green, double& blue, double& alpha)
{
    const double share = 1.0 - std::fabs(2.0 * t - 1.0);
    red = end.redF() + (mid.redF() - end.redF()) * share;
    green = end.greenF() + (mid.greenF() - end.greenF()) * share;
    blue = end.blueF() + (mid.blueF() - end.blueF()) * share;
    alpha = end.alphaF() + (mid.alphaF() - end.alphaF()) * share;
}

QImage ToolbarWellItem::renderWell(int pixelWidth, int pixelHeight, qreal scale, const QColor& edgeEnd,
    const QColor& edgeMid, const QColor& innerEnd, const QColor& innerMid, const QColor& middleEnd,
    const QColor& middleMid)
{
    QImage image(pixelWidth, pixelHeight, QImage::Format_RGBA8888);
    image.fill(Qt::transparent);
    if (pixelWidth <= 0 || pixelHeight <= 0 || scale <= 0.0)
    {
        return image;
    }

    // CoreUI works in points and pulls the right-hand strips one point
    // further in when the context is scaled up (descriptor scale > 1).
    const double width = pixelWidth / scale;
    const double inset = scale > 1.0 ? 1.0 : 0.0;

    struct Strip
    {
        double left;
        double right;
        const QColor* end;
        const QColor* mid;
    };
    // CoreUI's call order: left edge, right edge, left inner, right inner,
    // middle fill.
    const Strip strips[] = {
        {0.0, 1.0, &edgeEnd, &edgeMid},
        {width - 1.0 - inset, width - inset, &edgeEnd, &edgeMid},
        {1.0, 2.0, &innerEnd, &innerMid},
        {width - 2.0 - inset, width - 1.0 - inset, &innerEnd, &innerMid},
        {2.0, width - 2.0 - inset, &middleEnd, &middleMid},
    };

    for (const Strip& strip : strips)
    {
        if (strip.right <= strip.left)
        {
            continue;
        }
        // A device column belongs to the strip when its centre does.
        const int first = qMax(0, (int)std::ceil(strip.left * scale - 0.5));
        const int last = qMin(pixelWidth - 1, (int)std::ceil(strip.right * scale - 0.5) - 1);
        for (int column = first; column <= last; ++column)
        {
            for (int row = 0; row < pixelHeight; ++row)
            {
                const double t = (row + 0.5) / pixelHeight;
                double red, green, blue, alpha;
                rampColor(*strip.end, *strip.mid, t, red, green, blue, alpha);

                // Source-over onto what the earlier strips left, as
                // CGContextDrawShading composites each clipped strip.
                // Format_RGBA8888 stores one straight-alpha pixel as
                // four bytes, red, green, blue, alpha.
                const uchar* pixel = image.constScanLine(row) + column * 4;
                const double dstAlpha = pixel[3] / 255.0;
                const double outAlpha = alpha + dstAlpha * (1.0 - alpha);
                double outRed = 0.0, outGreen = 0.0, outBlue = 0.0;
                if (outAlpha > 0.0)
                {
                    outRed = (red * alpha + pixel[0] / 255.0 * dstAlpha * (1.0 - alpha)) / outAlpha;
                    outGreen = (green * alpha + pixel[1] / 255.0 * dstAlpha * (1.0 - alpha)) / outAlpha;
                    outBlue = (blue * alpha + pixel[2] / 255.0 * dstAlpha * (1.0 - alpha)) / outAlpha;
                }
                uchar* target = image.scanLine(row) + column * 4;
                target[0] = (uchar)qRound(outRed * 255.0);
                target[1] = (uchar)qRound(outGreen * 255.0);
                target[2] = (uchar)qRound(outBlue * 255.0);
                target[3] = (uchar)qRound(outAlpha * 255.0);
            }
        }
    }
    return image;
}

void ToolbarWellItem::paint(QPainter* painter)
{
    const qreal scale = window() ? window()->devicePixelRatio() : 1.0;
    const int pixelWidth = qMax(1, qRound(width() * scale));
    const int pixelHeight = qMax(1, qRound(height() * scale));
    const QImage image = renderWell(
        pixelWidth, pixelHeight, scale, m_edgeEnd, m_edgeMid, m_innerEnd, m_innerMid, m_middleEnd, m_middleMid);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter->drawImage(QRectF(0.0, 0.0, width(), height()), image);
}
