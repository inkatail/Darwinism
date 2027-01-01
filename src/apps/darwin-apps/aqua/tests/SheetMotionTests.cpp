// How sheets come out ("Sheets" in docs/re/APPKIT_FACTS.md).
#include "SheetMotion.h"

#include <QApplication>
#include <QImage>

#include <cmath>
#include <cstdio>

using Aqua::SheetMotion;

static int failures = 0;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

static bool near(double a, double b, double by = 0.01)
{
    return std::abs(a - b) <= by;
}

static void times()
{
    check(SheetMotion::of({420, 100}, 800, false).duration() == 167, "a plain sheet of 100 takes 167 ms");
    check(SheetMotion::of({420, 200}, 800, false).duration() == 265, "one of 200 takes 265 ms");
    check(SheetMotion::of({420, 600}, 800, false).duration() == 350, "none falls longer than 350 ms");
    check(SheetMotion::of({420, 600}, 800, true).duration() == 525, "a bent one takes half as long again");
    check(SheetMotion::of({500, 100}, 300, false).duration() == 335, "a wide one also takes the time to spread");
    check(near(SheetMotion::eased(0.5), 0.5) && near(SheetMotion::eased(0.25), 0.146), "the way is sin²");
}

static void plain()
{
    const SheetMotion motion = SheetMotion::of({400, 100}, 800, false);
    const auto shape = motion.shape(0.5);
    const auto row = motion.row(shape, 30);
    check(near(row.y, 30) && near(row.half, 200), "a plain sheet only slides");
}

static void bent()
{
    const SheetMotion motion = SheetMotion::of({400, 300}, 800, true);
    const auto shape = motion.shape(0.35);
    check(shape.depth > 0 && shape.depth < 75, "it bulges by at most 75");
    check(near(motion.row(shape, 0).half, 200), "the slit is as wide as the sheet");
    check(near(motion.row(shape, 0).y, 0), "the sheet begins at the slit");
    const auto turn = motion.row(shape, shape.roll);
    check(near(turn.half, 200 * 500 / (500 - shape.depth)), "it is nearest where the roll ends");
    check(near(motion.row(shape, shape.roll + 0.001).y, turn.y), "roll and hanging part meet");
    const auto end = motion.shape(1);
    check(near(motion.row(end, 300).y, 300) && near(motion.row(end, 300).half, 200), "it ends flat");
}

static void wide()
{
    const SheetMotion motion = SheetMotion::of({420, 120}, 340, false);
    check(motion.bends, "a sheet wider than its window bends");
    check(near(motion.row(motion.shape(0.3), 0).half, 170), "its slit is as wide as the window");
    const auto end = motion.shape(1);
    check(near(motion.row(end, 0).half, 210), "it has spread at the end");
}

static void picture()
{
    QWidget window;
    window.resize(200, 120);
    QPixmap sheet(100, 50);
    sheet.fill(Qt::red);
    Aqua::SheetPicture shown(&window, sheet, {100, 20}, SheetMotion::of({100, 50}, 200, false));
    shown.setProgress(1);
    QImage image(shown.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    shown.render(&image, {}, {}, QWidget::DrawChildren);
    check(image.pixelColor(51, 1) == QColor(Qt::red) && image.pixelColor(148, 48) == QColor(Qt::red), "all of it is drawn");
    check(image.pixelColor(48, 10).alpha() == 0 && image.pixelColor(100, 52).alpha() == 0, "nothing beside it is");
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    times();
    plain();
    bent();
    wide();
    picture();
    return failures ? 1 : 0;
}
