// OS X 10.9's System Information (SystemProfiler) for Darwinism.
//
//   darwinism-system-information
//
// Shows what this machine is made of, as Mavericks' report window shows it:
// Hardware, Network and Software down the left, the items of each in the
// Contents list, and the chosen item's rows under them. The session's settings
// are found through DESKTOP_SHELL_SETTINGS.

#include <QApplication>
#include <QFont>
#include <QIcon>
#include <QTextStream>

#include "report.hpp"
#include "session.hpp"
#include "window.hpp"

int main(int argc, char** argv)
{
    QApplication application(argc, argv);
    // The dock and the panel recognise the windows by their desktop entry.
    QApplication::setDesktopFileName(QStringLiteral("darwinism-system-information"));
    QApplication::setOrganizationName(QStringLiteral("Darwinism"));

    Session session;
    const QString icon_theme = session.iconTheme();
    if (!icon_theme.isEmpty())
    {
        QIcon::setThemeName(icon_theme);
    }
    // The user's chosen font or the theme's interface face, as in the shell.
    const QString family = session.fontFamily();
    if (!family.isEmpty())
    {
        QFont font(family);
        font.setPixelSize(session.fontSize());
        QApplication::setFont(font);
    }
    QApplication::setWindowIcon(
        QIcon::fromTheme(session.iconName(), QIcon::fromTheme(QStringLiteral("com.apple.SystemProfiler"),
            QIcon::fromTheme(QStringLiteral("preferences-system")))));
    QApplication::setApplicationName(session.name());
    QApplication::setApplicationDisplayName(session.name());
    QApplication::setApplicationVersion(QStringLiteral(DARWINISM_VERSION));

    // "--text" prints the whole report and leaves, for checking what the
    // window would show without standing in front of it.
    if (application.arguments().contains(QStringLiteral("--text")))
    {
        QTextStream out(stdout);
        out << Report(session).as_text();
        return 0;
    }

    SystemInformationWindow window(session);
    // "--select Storage" opens the window on that part of the report, as a
    // click in its sidebar would.
    const QStringList arguments = application.arguments();
    const int chosen = arguments.indexOf(QStringLiteral("--select"));
    if (chosen >= 0 && chosen + 1 < arguments.size())
    {
        window.selectPart(arguments[chosen + 1]);
    }
    window.show();
    return application.exec();
}
