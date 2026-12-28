#pragma once

#include <QColor>
#include <QImage>
#include <QQuickPaintedItem>

// The well behind a selected toolbar tab, as OS X 10.9.5's CoreUI draws its
// ToolbarItemWell widget (kCUIWidgetToolbarItemWell): five full-height
// strips — 1-point edge columns, 1-point inner columns and a middle fill
// that stretches with the tab — each a vertical gradient that is clear at
// the top and bottom and darkest halfway down. The window's inactive state
// uses the same ramps at half the alpha; QML picks the colours, so this
// item only knows the geometry and holds no colours of its own.
//
// Verified from CoreUI 10.9.5 disassembly (CUIArtFileRenderer::
// DrawToolbarItemWell @0x3df32, ShadeRectMulti @0x3dae8): docs/re/
// RE_SPEC_SystemInformation_About.md, section U2b.
class ToolbarWellItem : public QQuickPaintedItem
{
    Q_OBJECT
    Q_PROPERTY(QColor edgeEnd READ edgeEnd WRITE setEdgeEnd NOTIFY edgeEndChanged)
    Q_PROPERTY(QColor edgeMid READ edgeMid WRITE setEdgeMid NOTIFY edgeMidChanged)
    Q_PROPERTY(QColor innerEnd READ innerEnd WRITE setInnerEnd NOTIFY innerEndChanged)
    Q_PROPERTY(QColor innerMid READ innerMid WRITE setInnerMid NOTIFY innerMidChanged)
    Q_PROPERTY(QColor middleEnd READ middleEnd WRITE setMiddleEnd NOTIFY middleEndChanged)
    Q_PROPERTY(QColor middleMid READ middleMid WRITE setMiddleMid NOTIFY middleMidChanged)

  public:
    explicit ToolbarWellItem(QQuickItem* parent = nullptr);

    QColor edgeEnd() const { return m_edgeEnd; }
    QColor edgeMid() const { return m_edgeMid; }
    QColor innerEnd() const { return m_innerEnd; }
    QColor innerMid() const { return m_innerMid; }
    QColor middleEnd() const { return m_middleEnd; }
    QColor middleMid() const { return m_middleMid; }

    void setEdgeEnd(const QColor& color);
    void setEdgeMid(const QColor& color);
    void setInnerEnd(const QColor& color);
    void setInnerMid(const QColor& color);
    void setMiddleEnd(const QColor& color);
    void setMiddleMid(const QColor& color);

    // Renders the well at device resolution: pixelWidth × pixelHeight
    // device pixels for a tab `pixelWidth / scale` points wide. Each strip
    // is composited source-over in CoreUI's call order, so overlapping
    // strips (a tab only a few points wide) accumulate as they do there.
    // Exposed so the pixel test can check exact values without a window.
    static QImage renderWell(int pixelWidth, int pixelHeight, qreal scale, const QColor& edgeEnd, const QColor& edgeMid,
        const QColor& innerEnd, const QColor& innerMid, const QColor& middleEnd, const QColor& middleMid);

    void paint(QPainter* painter) override;

  signals:
    void edgeEndChanged();
    void edgeMidChanged();
    void innerEndChanged();
    void innerMidChanged();
    void middleEndChanged();
    void middleMidChanged();

  private:
    QColor m_edgeEnd;
    QColor m_edgeMid;
    QColor m_innerEnd;
    QColor m_innerMid;
    QColor m_middleEnd;
    QColor m_middleMid;
};
