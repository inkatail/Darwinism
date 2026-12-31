// Sizes, times and clicks of the scroll bars over the contents
// ("Scroll bars" in docs/re/APPKIT_FACTS.md).
#include "OverlayScrollBar.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QImage>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QThread>

#include <cstdio>
#include <functional>

static int failures = 0;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

static bool waitFor(const std::function<bool()> &done, int ms)
{
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < ms) {
        QApplication::processEvents();
        QThread::msleep(5);
    }
    return done();
}

static QImage drawn(QScrollBar *bar)
{
    QImage image(bar->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    bar->render(&image, QPoint(), QRegion(), {});
    return image;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    // The one passed with -style, else one without bars over the contents.
    if (app.style()->name() != QLatin1String("kvantum"))
        QApplication::setStyle(QStringLiteral("fusion"));
    const bool overlaysByItself = app.style()->styleHint(QStyle::SH_ScrollBar_Transient) != 0;

    QScrollArea area;
    area.setFrameShape(QFrame::NoFrame);
    auto *contents = new QWidget;
    contents->setFixedSize(180, 1000);
    area.setWidget(contents);
    QScrollBar *bar = area.verticalScrollBar();
    auto *overlay = OverlayScrollBar::attachWithStyle(bar, false);
    check(OverlayScrollBar::attachWithStyle(bar, false) == overlay, "attached once");
    area.resize(200, 202);
    area.show();
    QApplication::processEvents();

    check(area.viewport()->width() == 200, "takes no room from the contents");
    check(bar->width() == 16, "16 wide");
    check(!overlay->isShown(), "hidden before scrolling");
    check(drawn(bar).pixelColor(10, 10) == QColor(Qt::white), "nothing drawn while hidden");
    check(area.childAt(195, 20) != bar, "clicks go through while hidden");

    bar->setValue(1);
    bar->setValue(0);
    check(overlay->isShown(), "shows when scrolled");
    check(area.childAt(195, 20) == bar, "takes clicks while shown");
    // 200 of 1000 + 2: 1 from the end, 1 from the edge.
    const QRectF rest = overlay->knobRect();
    check(rest.x() == 6 && rest.width() == 9 && rest.y() == 1, "knob at rest");
    check(qAbs(rest.height() - 200 * 202 / 1000.0) < 1, "length by what shows");
    const QColor middle = drawn(bar).pixelColor(10, 20);
    check(qAbs(middle.red() - 127) <= 1, "half black");
    check(drawn(bar).pixelColor(2, 100) == QColor(Qt::white), "no track at rest");
    bar->setValue(bar->maximum());
    check(qAbs(overlay->knobRect().bottom() - 201) < 0.01, "ends 1 from the end");

    QEnterEvent enter(QPointF(8, 20), QPointF(8, 20), QPointF(8, 20));
    QApplication::sendEvent(bar, &enter);
    check(waitFor([&] { return overlay->expansion() == 1.0; }, 1000), "grows under the pointer");
    check(overlay->knobRect().x() == 2 && overlay->knobRect().width() == 13, "knob under the pointer");
    check(drawn(bar).pixelColor(0, 10) != QColor(Qt::white), "track under the pointer");

    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(bar, &leave);
    check(overlay->expansion() == 1.0, "stays wide until it hides");
    QElapsedTimer clock;
    clock.start();
    check(waitFor([&] { return !overlay->isShown(); }, 3000) && clock.elapsed() >= 450, "hides after half a second");
    check(waitFor([&] { return overlay->expansion() == 0.0; }, 3000), "narrow again when it is gone");

    contents->setFixedHeight(100000);
    QApplication::processEvents();
    check(overlay->knobRect().height() == 26, "shortest knob");

    OverlayScrollBar::detach(bar);
    QApplication::processEvents();
    check(overlaysByItself || area.viewport()->width() < 200, "takes room again");
    return failures ? 1 : 0;
}
