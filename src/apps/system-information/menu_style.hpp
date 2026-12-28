#pragma once

#include <QProxyStyle>
#include <QString>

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

// The menu background picture the active theme carries, as a file path
// (theme key [system_information] menu_background, resolved against the
// theme's directory). The picture is CoreUI's menu-allround facet, extracted
// from the user's own installer by the Theme Installer; no Apple file lives
// in this repository. Pass an empty string, or a path that does not load, and
// the style paints a logged procedural fallback in the recovered interior
// colour instead, so the menu still works before any theme is installed.
void setMavericksReportMenuBackground(const QString& file);
