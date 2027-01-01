// The order files are shown in, and the walk through folders that searches use.
#include "FileUtil.h"
#include "FolderReader.h"
#include "Models.h"
#include "Volumes.h"

#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileSystemModel>
#include <QSet>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <cstdio>

static int failures = 0;

static void check(bool right, const char *what, const QString &got = QString())
{
    if (right)
        return;
    std::fprintf(stderr, "%s%s%s\n", what, got.isEmpty() ? "" : ": ", qPrintable(got));
    ++failures;
}

template <typename Done> static bool waitFor(Done done)
{
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < 5000)
        QCoreApplication::processEvents(QEventLoop::WaitForMoreEvents, 50);
    return done();
}

static void write(const QString &path, int size, int day)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QByteArray(size, 'x'));
    file.flush();
    file.setFileTime(QDateTime(QDate(2013, 10, day), QTime(12, 0)), QFileDevice::FileModificationTime);
}

static QString shown(const FinderModel &model, const QString &folder)
{
    const QModelIndex root = model.indexForPath(folder);
    QStringList names;
    for (int row = 0; row < model.rowCount(root); ++row)
        names << QFileInfo(model.path(model.index(row, 0, root))).fileName();
    return names.join(QLatin1Char(' '));
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("darwinism-tests"));
    app.setApplicationName(QStringLiteral("finder-models"));

    QTemporaryDir made;
    const QString folder = QDir(made.path()).canonicalPath();
    write(folder + QStringLiteral("/a10.txt"), 30, 3);
    write(folder + QStringLiteral("/a9.txt"), 10, 4);
    write(folder + QStringLiteral("/B.png"), 20, 5);
    write(folder + QStringLiteral("/.secret"), 5, 6);
    QDir(folder).mkpath(QStringLiteral("inside/deep"));
    write(folder + QStringLiteral("/inside/deep/find me.txt"), 7, 7);
    QFile::link(folder + QStringLiteral("/inside"), folder + QStringLiteral("/link"));

    FinderModel model;
    model.fs()->setRootPath(folder);
    model.sort(Col::Name);
    check(waitFor([&] { return model.rowCount(model.indexForPath(folder)) == 5; }), "the folder is not read");
    check(shown(model, folder) == QLatin1String("a9.txt a10.txt B.png inside link"), "by name", shown(model, folder));
    model.sort(Col::Name, Qt::DescendingOrder);
    check(shown(model, folder) == QLatin1String("link inside B.png a10.txt a9.txt"), "by name, backwards", shown(model, folder));
    model.sort(Col::Size, Qt::DescendingOrder);
    check(shown(model, folder).startsWith(QLatin1String("a10.txt B.png a9.txt")), "by size", shown(model, folder));
    model.sort(Col::Date);
    check(shown(model, folder).startsWith(QLatin1String("a10.txt a9.txt B.png")), "by date", shown(model, folder));
    // What a file was sorted by must not outlive the file.
    model.sort(Col::Name);
    QFile::rename(folder + QStringLiteral("/a9.txt"), folder + QStringLiteral("/z.txt"));
    check(waitFor([&] { return shown(model, folder) == QLatin1String("a10.txt B.png inside link z.txt"); }), "after a new name",
          shown(model, folder));

    ResultsModel results;
    results.append({folder + QStringLiteral("/z.txt"), folder + QStringLiteral("/B.png"), folder + QStringLiteral("/a10.txt")});
    results.sort(Col::Name, Qt::AscendingOrder);
    check(QFileInfo(results.path(0)).fileName() == QLatin1String("a10.txt") &&
              QFileInfo(results.path(2)).fileName() == QLatin1String("z.txt"),
          "results by name", results.paths().join(QLatin1Char(' ')));
    results.sort(Col::Size, Qt::DescendingOrder);
    check(QFileInfo(results.path(0)).fileName() == QLatin1String("a10.txt"), "results by size", results.paths().join(QLatin1Char(' ')));

    QSet<QString> names, folders, links;
    for (FolderReader reader(folder, FolderReader::WithHidden); reader.next();) {
        names << reader.name();
        if (reader.isFolder())
            folders << reader.name();
        if (reader.isLink())
            links << reader.name();
        if (reader.name() == QLatin1String("B.png"))
            check(reader.size() == 20 && reader.path() == folder + QStringLiteral("/B.png"), "a file's size and path");
    }
    check(names.size() == 6 && names.contains(QStringLiteral(".secret")), "the items of a folder");
    check(folders == QSet<QString>{QStringLiteral("inside")} && links == QSet<QString>{QStringLiteral("link")}, "folders and links");
    int visible = 0;
    for (FolderReader reader(folder, FolderReader::WithoutHidden); reader.next();)
        ++visible;
    check(visible == 5, "hidden items stay out");
    check(!FolderReader(folder + QStringLiteral("/none"), FolderReader::WithHidden).next(), "a folder that is not there");

    QStringList found;
    SearchJob job(folder, [](const QString &, const QFileInfo &file) { return file.fileName().contains(QLatin1String("find")); }, false);
    QObject::connect(&job, &SearchJob::found, &app, [&](const QStringList &paths) { found << paths; });
    job.start();
    job.wait();
    QCoreApplication::processEvents();
    // Once: the link leads to the same folder.
    check(found == QStringList{folder + QStringLiteral("/inside/deep/find me.txt")}, "a search", found.join(QLatin1Char(' ')));

    const QString dismissed = QStringLiteral("Error mounting /dev/sdb1: GDBus.Error:org.freedesktop.UDisks2.Error."
                                             "NotAuthorizedDismissed: The authentication dialog was dismissed");
    check(passwordDismissed(dismissed), "a closed password window");
    check(plainReason(dismissed) == QLatin1String("The authentication dialog was dismissed"), "a reason in plain words");
    check(!passwordDismissed(QStringLiteral("wrong fs type")) &&
              plainReason(QStringLiteral("wrong fs type")) == QLatin1String("wrong fs type"), "a reason as it is");
    return failures ? 1 : 0;
}
