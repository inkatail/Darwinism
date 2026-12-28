// The selected tab's well, pixel for pixel against the values CoreUI
// 10.9.5's CUIArtFileRenderer::DrawToolbarItemWell @0x3df32 computes
// (docs/re/RE_SPEC_SystemInformation_About.md, section U2b): five
// full-height strips — 1pt edge columns, 1pt inner columns, a stretching
// middle fill — each a vertical gradient with stops at 0, 0.5 and 1 (end
// colour, mid colour, end colour), non-premultiplied channels lerped
// linearly, composited source-over in call order; the right-hand strips
// move one point further in when the context scale is above 1.

#include <QtTest>

#include "../src/apps/about/wellitem.hpp"

class TestAboutWell : public QObject
{
    Q_OBJECT

  private:
    // The verified Sea Lion values (CoreUI colour blobs @0xcbff0/0xcc0b0/
    // 0xcc170): edge mid (48,48,48) at alpha 176, inner mid (48,48,48) at
    // 96, middle mid (96,96,96) at 96 over (80,80,80) at 0; the inactive
    // window carries half the alpha (88, 48, 48).
    static void seaLionColors(QColor& edgeEnd, QColor& edgeMid, QColor& innerEnd, QColor& innerMid, QColor& middleEnd,
        QColor& middleMid, bool inactive = false)
    {
        edgeEnd = QColor(0, 0, 0, 0);
        edgeMid = QColor(48, 48, 48, inactive ? 88 : 176);
        innerEnd = QColor(0, 0, 0, 0);
        innerMid = QColor(48, 48, 48, inactive ? 48 : 96);
        middleEnd = QColor(80, 80, 80, 0);
        middleMid = QColor(96, 96, 96, inactive ? 48 : 96);
    }

    static QImage render(int width, int height, qreal scale, bool inactive = false)
    {
        QColor edgeEnd, edgeMid, innerEnd, innerMid, middleEnd, middleMid;
        seaLionColors(edgeEnd, edgeMid, innerEnd, innerMid, middleEnd, middleMid, inactive);
        return ToolbarWellItem::renderWell(
            width, height, scale, edgeEnd, edgeMid, innerEnd, innerMid, middleEnd, middleMid);
    }

    static QColor pixel(const QImage& image, int x, int y)
    {
        const uchar* p = image.constScanLine(y) + x * 4;
        return QColor(p[0], p[1], p[2], p[3]);
    }

  private slots:
    void edgeColumnsPeakHalfwayDown()
    {
        const QImage image = render(20, 20, 1.0);
        // Row 10 of 20: t = 0.525, share = 0.95.
        QCOMPARE(pixel(image, 0, 10), QColor(46, 46, 46, 167));  // 48*0.95, 176*0.95
        QCOMPARE(pixel(image, 19, 10), QColor(46, 46, 46, 167)); // right edge column
        // Rows 0 and 19: t = 0.025 / 0.975, share = 0.05 — and symmetric.
        QCOMPARE(pixel(image, 0, 0), QColor(2, 2, 2, 9));
        QCOMPARE(pixel(image, 0, 19), pixel(image, 0, 0));
        QCOMPARE(pixel(image, 19, 0), pixel(image, 0, 0));
    }

    void innerColumnsAndMiddleFill()
    {
        const QImage image = render(20, 20, 1.0);
        QCOMPARE(pixel(image, 1, 10), QColor(46, 46, 46, 91));  // inner, 96*0.95
        QCOMPARE(pixel(image, 18, 10), QColor(46, 46, 46, 91)); // right inner column
        QCOMPARE(pixel(image, 2, 10), QColor(95, 95, 95, 91));  // middle: 80+16*0.95
        QCOMPARE(pixel(image, 17, 10), QColor(95, 95, 95, 91));
        QCOMPARE(pixel(image, 2, 0), QColor(81, 81, 81, 5)); // middle near the top
        QCOMPARE(pixel(image, 10, 0), pixel(image, 10, 19)); // vertically symmetric
    }

    void inactiveWindowCarriesHalfTheAlpha()
    {
        const QImage image = render(20, 20, 1.0, true);
        QCOMPARE(pixel(image, 0, 10), QColor(46, 46, 46, 84)); // 88*0.95
        QCOMPARE(pixel(image, 1, 10), QColor(46, 46, 46, 46)); // 48*0.95
        QCOMPARE(pixel(image, 2, 10), QColor(95, 95, 95, 46));
    }

    void scaledContextInsetsTheRightStrips()
    {
        // 40 device pixels at scale 2 is a 20-point tab; CoreUI pulls the
        // right-hand strips one point in, leaving the last point clear.
        const QImage image = render(40, 40, 2.0);
        QCOMPARE(image.width(), 40);
        // Row 20 of 40: t = 0.5125, share = 0.975.
        QCOMPARE(pixel(image, 36, 20), QColor(47, 47, 47, 172)); // edge, 176*0.975
        QCOMPARE(pixel(image, 37, 20), QColor(47, 47, 47, 172));
        QCOMPARE(pixel(image, 34, 20), QColor(47, 47, 47, 94)); // inner, 96*0.975
        QCOMPARE(pixel(image, 10, 20), QColor(96, 96, 96, 94)); // middle: 80+16*0.975
        QCOMPARE(pixel(image, 38, 20).alpha(), 0);              // last point unpainted
        QCOMPARE(pixel(image, 39, 20).alpha(), 0);
        QCOMPARE(pixel(image, 0, 0), pixel(image, 0, 39)); // symmetric at 2x too
    }

    void aNarrowTabCompositesOverlappingStrips()
    {
        // 3 points wide: both inner strips land on column 1 and composite
        // twice, as CoreUI's clipped source-over draws do; the middle fill
        // has negative width and is skipped.
        const QImage image = render(3, 10, 1.0);
        QCOMPARE(pixel(image, 0, 5), QColor(43, 43, 43, 158)); // edge, 176*0.9
        QCOMPARE(pixel(image, 2, 5), QColor(43, 43, 43, 158));
        QVERIFY(pixel(image, 1, 5).alpha() > 86); // inner twice, not once
    }

    void anEmptyTabPaintsNothing() { QVERIFY(render(0, 10, 1.0).isNull()); }
};

QTEST_MAIN(TestAboutWell)
#include "test_about_well.moc"
