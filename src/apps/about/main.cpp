// The desktop's "about this computer" window: a picture, the system's
// name, and a few rows saying what the machine is made of.
//
//   darwinism-about
//   darwinism-about --facts     prints every fact it can find and ends
//                              (for trying it on a new machine)
//   darwinism-about --tab NAME  opens the Mavericks layout on overview,
//                              displays, storage, memory, support or service
//
// Its look is QML (qml/Main.qml), which takes every colour, size and
// picture from the desktop theme's [about] table and every word from the
// desktop config's [about] table. Both reach it the way they reach the
// shell: as the JSON file named by DESKTOP_SHELL_SETTINGS, written by
// make_shell_config.py when the session starts.

#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>

#include <cstdio>

#include "launcher.hpp"
#include "machine.hpp"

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
        "graphics", "startup_disk", "serial_number", "software"};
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
    else if (arguments.size() != 1)
    {
        std::fprintf(stderr,
            "usage: darwinism-about [--facts | --tab overview|displays|storage|memory|support|service]\n");
        return 1;
    }

    QGuiApplication application(argc, argv);
    // The name by which the dock and the panel recognise the program's
    // window: that of its desktop entry.
    QGuiApplication::setDesktopFileName(QStringLiteral("darwinism-about"));

    const QVariantMap settings = read_settings();

    Launcher launcher;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("launcher"), &launcher);
    engine.rootContext()->setContextProperty(QStringLiteral("settings"), settings);
    engine.rootContext()->setContextProperty(QStringLiteral("machine"), &machine);
    engine.rootContext()->setContextProperty(QStringLiteral("startTab"), start_tab);
    engine.load(QStringLiteral(QML_DIRECTORY "/Main.qml"));
    if (engine.rootObjects().isEmpty())
    {
        std::fprintf(stderr, "darwinism-about: could not load %s/Main.qml (messages above)\n", QML_DIRECTORY);
        return 1;
    }

    return application.exec();
}
