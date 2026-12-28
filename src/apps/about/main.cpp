// The desktop's "about this computer" window: a picture, the system's
// name, and a few rows saying what the machine is made of.
//
//   darwinism-about
//   darwinism-about --facts     prints every fact it can find and ends
//                              (for trying it on a new machine)
//   darwinism-about --classic   opens the original OS X logo panel when the
//                               theme provides an [about_classic] table
//   darwinism-about --tab NAME  opens the Mavericks layout on overview,
//                              displays, storage, memory, support or service
//
// Its look is QML (qml/Main.qml), which takes every colour, size and
// picture from the theme's [about] table and every word from the config's
// [about] table; --classic uses their [about_classic] counterparts. Both
// reach it the way they reach the shell: as the JSON file named by
// DESKTOP_SHELL_SETTINGS, written by make_shell_config.py when the session
// starts.

#include <QApplication>
#include <QFile>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QtQml>

#include <cstdio>
#include <memory>

#include "launcher.hpp"
#include "machine.hpp"
#include "menus.hpp"
#include "wellitem.hpp"

// Reads the settings file; ends the program with a message if it cannot.
static QVariantMap read_settings()
{
    const QString path = qEnvironmentVariable("DESKTOP_SHELL_SETTINGS");
    if (path.isEmpty())
    {
        std::fprintf(stderr, "darwinism-about: DESKTOP_SHELL_SETTINGS is not set. "
                             "The program is meant to be started inside the desktop session, "
                             "which sets it (start-desktop).\n");
        std::exit(1);
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        std::fprintf(stderr, "darwinism-about: cannot read the settings file %s\n", qPrintable(path));
        std::exit(1);
    }

    return QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}

// Prints every fact with its name, one a line.
static void print_facts(const Machine& machine)
{
    const char* names[] = {"os_name", "os_version", "kernel", "host_name", "computer", "processor", "memory",
        "graphics", "startup_disk", "serial_number", "software", "copyright_year"};
    for (const char* name : names)
    {
        std::printf("%-13s %s\n", name, qPrintable(machine.fact(QString::fromLatin1(name))));
    }
}

int main(int argc, char** argv)
{
    Machine machine;
    QStringList arguments;
    for (int index = 0; index < argc; ++index)
    {
        arguments.append(QString::fromLocal8Bit(argv[index]));
    }
    if (arguments.size() == 2 && arguments.at(1) == QLatin1String("--facts"))
    {
        print_facts(machine);
        return 0;
    }

    int start_tab = 0;
    bool classic = arguments.size() == 2 && arguments.at(1) == QLatin1String("--classic");
    if (arguments.size() == 3 && arguments.at(1) == QLatin1String("--tab"))
    {
        const QStringList tabs = {QStringLiteral("overview"), QStringLiteral("displays"), QStringLiteral("storage"),
            QStringLiteral("memory"), QStringLiteral("support"), QStringLiteral("service")};
        start_tab = tabs.indexOf(arguments.at(2).toLower());
        if (start_tab < 0)
        {
            std::fprintf(stderr, "darwinism-about: unknown tab \"%s\"\n", qPrintable(arguments.at(2)));
            return 1;
        }
    }
    else if (arguments.size() != 1 && !classic)
    {
        std::fprintf(stderr, "usage: darwinism-about [--facts | --classic | --tab "
                             "overview|displays|storage|memory|support|service]\n");
        return 1;
    }

    QApplication application(argc, argv);
    // The name by which the dock and the panel recognise the program's
    // window. The classic panel has another id so the compositor does not
    // join its title bar to the Mavericks toolbar.
    QApplication::setDesktopFileName(
        classic ? QStringLiteral("darwinism-about-classic") : QStringLiteral("darwinism-about"));

    const QVariantMap settings = read_settings();
    QApplication::setOrganizationName(QStringLiteral("Darwinism"));
    // The exported application menu has its own Mavericks name. Setting Qt's
    // application display name as well makes the shell append it to the About
    // window's title ("About This Mac — System Information"), unlike 10.9.
    QApplication::setApplicationVersion(QStringLiteral(DARWINISM_VERSION));
    const QString icon_theme = settings.value(QStringLiteral("theme")).toMap().value(QStringLiteral("icons")).toMap().value(QStringLiteral("theme")).toString();
    if (!icon_theme.isEmpty())
    {
        QIcon::setThemeName(icon_theme);
    }

    Launcher launcher;

    // The selected tab's well, painted the way CoreUI 10.9.5 draws its
    // ToolbarItemWell widget (docs/re/RE_SPEC_SystemInformation_About.md U2b).
    qmlRegisterType<ToolbarWellItem>("Darwinism.About", 1, 0, "ToolbarWellItem");

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("launcher"), &launcher);
    engine.rootContext()->setContextProperty(QStringLiteral("settings"), settings);
    engine.rootContext()->setContextProperty(QStringLiteral("machine"), &machine);
    engine.rootContext()->setContextProperty(QStringLiteral("startTab"), start_tab);
    engine.rootContext()->setContextProperty(QStringLiteral("aboutVariant"), classic ? QStringLiteral("classic")
                                                                                       : QStringLiteral("default"));
    engine.load(QStringLiteral(QML_DIRECTORY "/Main.qml"));
    if (engine.rootObjects().isEmpty())
    {
        std::fprintf(stderr, "darwinism-about: could not load %s/Main.qml (messages above)\n", QML_DIRECTORY);
        return 1;
    }

    std::unique_ptr<AboutMenus> menus;
    if (!classic)
    {
        auto* window = qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst());
        if (!window)
        {
            std::fprintf(stderr, "darwinism-about: Main.qml did not create a window\n");
            return 1;
        }
        menus = std::make_unique<AboutMenus>(window, settings, &launcher);
    }

    return application.exec();
}
