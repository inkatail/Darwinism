// The menu of a window's title ("The title's menu" in docs/re/APPKIT_FACTS.md).
#include "AquaWindow.h"
#include "PathParts.h"

#include <QApplication>
#include <QMenu>

#include <cstdio>
#include <memory>

static int failures = 0;

static void check(bool ok, const char *what)
{
    if (!ok) {
        std::fprintf(stderr, "FAILED: %s\n", what);
        ++failures;
    }
}

static QStringList listed(const QString &path, const QStringList &mounts)
{
    QStringList out;
    for (const PathPart &part : pathParts(path, mounts))
        out << QStringList{QStringLiteral("item "), QStringLiteral("disk "), QStringLiteral("computer ")}.at(part.kind) + part.path;
    return out;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const QStringList mounts{QStringLiteral("/"), QStringLiteral("/home"), QStringLiteral("/mnt/data"), QStringLiteral("/mnt/data/inner"),
                             QStringLiteral("/run/media/someone/STICK")};

    check(listed(QStringLiteral("/home/someone/a.txt"), mounts)
              == QStringList({QStringLiteral("item /home/someone/a.txt"), QStringLiteral("item /home/someone"), QStringLiteral("item /home"),
                              QStringLiteral("disk /"), QStringLiteral("computer /")}),
          "the system's disk has all its folders, mounted or not");
    check(listed(QStringLiteral("/mnt/data/project/"), mounts)
              == QStringList({QStringLiteral("item /mnt/data/project"), QStringLiteral("disk /mnt/data"), QStringLiteral("computer /")}),
          "a mounted disk stands right below the computer");
    check(listed(QStringLiteral("/mnt/data/inner/x"), mounts).at(1) == QLatin1String("disk /mnt/data/inner"), "the innermost disk counts");
    check(listed(QStringLiteral("/mnt/database/x"), mounts).contains(QLatin1String("disk /")), "a name that only begins the same is no disk");
    check(listed(QStringLiteral("/run/media/someone/STICK"), mounts).size() == 2, "a disk itself");
    check(listed(QStringLiteral("a.txt"), mounts).isEmpty(), "no path, no menu");

    Aqua::TitleBar bar;
    check(!bar.hasPathMenu() && !bar.pathMenu(), "a window about nothing has no menu");
    bar.setProxyPath(QStringLiteral("/usr/share"));
    const std::unique_ptr<QMenu> file(bar.pathMenu());
    check(file && file->actions().size() == 4 && file->actions().constFirst()->text() == QLatin1String("share"), "a file's menu");
    bar.setProxyPath(QString());
    bar.setPathMenu([](QMenu *menu) { menu->addAction(QStringLiteral("Subject")); });
    const std::unique_ptr<QMenu> own(bar.pathMenu());
    check(own && own->actions().size() == 1, "a program's own menu");
    return failures ? 1 : 0;
}
