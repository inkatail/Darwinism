#pragma once

#include <QProxyStyle>

class QMenu;

// App-local Aqua menu rendering recovered from the OS X 10.9 CoreUI artifacts.
// It is deliberately not installed on QApplication or the menu bar: the shared
// Darwinism style serves other apps and other OS releases with different metrics.
class MavericksReportMenuStyle final : public QProxyStyle
{
  public:
    explicit MavericksReportMenuStyle(QObject* parent = nullptr);

    int pixelMetric(PixelMetric metric, const QStyleOption* option = nullptr,
        const QWidget* widget = nullptr) const override;
    QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size,
        const QWidget* widget) const override;
    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
        const QWidget* widget = nullptr) const override;
    void drawControl(ControlElement element, const QStyleOption* option, QPainter* painter,
        const QWidget* widget = nullptr) const override;
};

// Styles this report menu and every submenu below it, leaving unrelated menus
// and the application-wide style untouched.
void configureMavericksReportContextMenu(QMenu* menu);
