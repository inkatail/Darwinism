#include "CalculatorWindow.h"

#include "AquaApp.h"
#include "AquaStyle.h"
#include "AquaTheme.h"
#include "AquaWidgets.h"

#include <QApplication>
#include <QPainter>

// Fallback app icon (drawn, not Apple artwork): a small LCD-green
// calculator body. The themed Calculator.icns comes from theme-installer
// via Aqua::appIcon when present.
static QIcon drawnIcon()
{
    QIcon icon;
    for (int s : {16, 32, 64, 128, 256}) {
        QPixmap pm(s, s);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal k = s / 128.0;
        const QRectF body(14 * k, 8 * k, 100 * k, 112 * k);
        p.setPen(QPen(QColor(90, 90, 90), 1.2 * k));
        p.setBrush(QColor(214, 214, 214));
        p.drawRoundedRect(body, 10 * k, 10 * k);
        const QRectF lcd(24 * k, 18 * k, 80 * k, 26 * k);
        p.setPen(QPen(QColor(120, 130, 90), 1 * k));
        p.setBrush(QColor(240, 250, 202));
        p.drawRoundedRect(lcd, 3 * k, 3 * k);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(120, 120, 120));
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                p.drawRoundedRect(QRectF((26 + c * 20) * k, (54 + r * 15) * k, 14 * k, 10 * k), 2 * k, 2 * k);
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Calculator"));
    QApplication::setOrganizationName(QStringLiteral("Darwinism"));
    QApplication::setApplicationVersion(QStringLiteral(DARWINISM_APPS_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("darwinism-calculator"));
    Aqua::install();
    QApplication::setWindowIcon(Aqua::appIcon({QStringLiteral("darwinism-calculator"), QStringLiteral("calculator")},
                                               drawnIcon()));

    Aqua::SingleInstance single;
    if (!single.claim(QStringLiteral("calculator"), QApplication::arguments().mid(1)))
        return 0;

    CalculatorWindow window;
    window.show();
    QObject::connect(&single, &Aqua::SingleInstance::received, &window, [&window](const QStringList &) {
        window.raise();
        window.activateWindow();
    });
    return app.exec();
}
