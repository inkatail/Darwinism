// The Storage category scanner against mocked directory trees — never the
// real root. Covers the [INFERRED] Linux mapping of the verified 10.9.5
// categories (docs/re/RE_SPEC_SystemInformation_About.md): extension
// classification for Audio/Movies/Photos, whole-subtree counting for app
// bundles and backup/snapshot directories, AppImage files as Apps, and
// symlink skipping. Other-device skipping cannot be faked inside one tmp
// filesystem, so it is covered by code inspection only.

#include <QtTest>

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>

#include <atomic>

#include "../src/apps/about/machine.hpp"
#include "../src/apps/about/storage_scanner.hpp"

class TestAboutStorage : public QObject
{
    Q_OBJECT

  private:
    // Creates a file of the given size under the tmp tree.
    static void make_file(const QString& path, qint64 size)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.resize(size));
    }

    static QString entry_path(const QTemporaryDir& dir, const QString& relative)
    {
        return dir.path() + QLatin1Char('/') + relative;
    }

  private slots:
    void extensionClassification()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        make_file(entry_path(dir, "song.MP3"), 100);
        make_file(entry_path(dir, "track.flac"), 200);
        make_file(entry_path(dir, "movie.mkv"), 300);
        make_file(entry_path(dir, "clip.MOV"), 400);
        make_file(entry_path(dir, "photo.JPG"), 500);
        make_file(entry_path(dir, "image.png"), 600);
        make_file(entry_path(dir, "notes.txt"), 700);
        make_file(entry_path(dir, "no_extension"), 800);

        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()));
        QCOMPARE(categories.music, 300ULL);
        QCOMPARE(categories.movies, 700ULL);
        QCOMPARE(categories.photos, 1100ULL);
        QCOMPARE(categories.apps, 0ULL);
        QCOMPARE(categories.backups, 0ULL);
    }

    void appBundleCountsWholeSubtree()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(entry_path(dir, "MyApp.app/Contents/MacOS")));
        QVERIFY(QDir().mkpath(entry_path(dir, "MyApp.app/Contents/Resources")));
        make_file(entry_path(dir, "MyApp.app/Contents/MacOS/MyApp"), 1000);
        make_file(entry_path(dir, "MyApp.app/Contents/Info.plist"), 24);
        make_file(entry_path(dir, "MyApp.app/Contents/Resources/song.mp3"), 500);
        make_file(entry_path(dir, "installer.AppImage"), 2000);
        make_file(entry_path(dir, "plain.mp3"), 100);

        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()));
        // The bundle counts whole as Apps — the mp3 inside it is not
        // double-counted as Audio.
        QCOMPARE(categories.apps, 3524ULL);
        QCOMPARE(categories.music, 100ULL);
        QCOMPARE(categories.movies, 0ULL);
        QCOMPARE(categories.photos, 0ULL);
        QCOMPARE(categories.backups, 0ULL);
    }

    void selfContainedAppDirectoriesCountWhole()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // A Flatpak application and its runtime: the app counts whole as
        // Apps, the runtime does not.
        QVERIFY(QDir().mkpath(entry_path(dir, ".local/share/flatpak/app/org.example.App/files")));
        QVERIFY(QDir().mkpath(entry_path(dir, ".local/share/flatpak/runtime/org.example.Runtime/files")));
        make_file(entry_path(dir, ".local/share/flatpak/app/org.example.App/files/bin"), 1000);
        make_file(entry_path(dir, ".local/share/flatpak/app/org.example.App/files/song.mp3"), 500);
        make_file(entry_path(dir, ".local/share/flatpak/runtime/org.example.Runtime/files/lib"), 700);
        // An /opt prefix directly under the root counts whole as Apps.
        QVERIFY(QDir().mkpath(entry_path(dir, "opt/tool/bin")));
        make_file(entry_path(dir, "opt/tool/bin/tool"), 400);
        make_file(entry_path(dir, "opt/loose.txt"), 50);
        // A directory named "app" whose parent is not "flatpak" is not special.
        QVERIFY(QDir().mkpath(entry_path(dir, "projects/app")));
        make_file(entry_path(dir, "projects/app/song.mp3"), 200);

        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()));
        QCOMPARE(categories.apps, 1900ULL);
        // The runtime's and the plain project's files classify by extension.
        QCOMPARE(categories.music, 200ULL);
        QCOMPARE(categories.movies, 0ULL);
        QCOMPARE(categories.photos, 0ULL);
        QCOMPARE(categories.backups, 0ULL);
    }

    void backupDirectoriesCountWhole()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(entry_path(dir, "Backups.backupdb/machine")));
        QVERIFY(QDir().mkpath(entry_path(dir, ".snapshots/1/snapshot")));
        QVERIFY(QDir().mkpath(entry_path(dir, "timeshift/snapshots")));
        make_file(entry_path(dir, "Backups.backupdb/machine/backup.db"), 1000);
        make_file(entry_path(dir, ".snapshots/1/snapshot/file.png"), 2000);
        make_file(entry_path(dir, "timeshift/snapshots/data.tar"), 3000);
        make_file(entry_path(dir, "holiday.png"), 400);

        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()));
        QCOMPARE(categories.backups, 6000ULL);
        QCOMPARE(categories.photos, 400ULL);
        QCOMPARE(categories.music, 0ULL);
        QCOMPARE(categories.movies, 0ULL);
        QCOMPARE(categories.apps, 0ULL);
    }

    void symlinksAreNeitherFollowedNorCounted()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(entry_path(dir, "real")));
        make_file(entry_path(dir, "real/song.mp3"), 100);
        make_file(entry_path(dir, "photo.png"), 200);
        QVERIFY(QFile::link(entry_path(dir, "real/song.mp3"), entry_path(dir, "link.mp3")));
        QVERIFY(QFile::link(entry_path(dir, "real"), entry_path(dir, "dirlink")));

        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()));
        QCOMPARE(categories.music, 100ULL);
        QCOMPARE(categories.photos, 200ULL);
    }

    void nestedDirectoriesAreWalked()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(entry_path(dir, "a/b/c")));
        make_file(entry_path(dir, "a/b/c/deep.mp3"), 100);
        make_file(entry_path(dir, "a/movie.mp4"), 200);

        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()));
        QCOMPARE(categories.music, 100ULL);
        QCOMPARE(categories.movies, 200ULL);
    }

    void missingRootReturnsZeros()
    {
        const StorageCategories categories = scan_storage_tree("/nonexistent/path/xyz");
        QCOMPARE(categories.music, 0ULL);
        QCOMPARE(categories.movies, 0ULL);
        QCOMPARE(categories.photos, 0ULL);
        QCOMPARE(categories.apps, 0ULL);
        QCOMPARE(categories.backups, 0ULL);
    }

    void cancelStopsTheWalk()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        std::atomic<bool> cancel{true};
        make_file(entry_path(dir, "song.mp3"), 100);
        const StorageCategories categories = scan_storage_tree(qPrintable(dir.path()), &cancel);
        QCOMPARE(categories.music, 0ULL);
    }

    // The full Machine path: startStorageScan runs the walk on a worker
    // thread and delivers storageScanFinished on the main thread with the
    // five category keys the QML merges into the partition map.
    void machineScanDeliversCategoriesOnMainThread()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        make_file(entry_path(dir, "song.mp3"), 100);
        make_file(entry_path(dir, "movie.mp4"), 200);
        make_file(entry_path(dir, "photo.png"), 300);
        QVERIFY(QDir().mkpath(entry_path(dir, "Tool.app")));
        make_file(entry_path(dir, "Tool.app/tool"), 400);

        QStandardPaths::setTestModeEnabled(true);
        Machine machine;
        QVERIFY(machine.rememberedStorage(dir.path()).isEmpty());
        QSignalSpy spy(&machine, &Machine::storageScanFinished);
        machine.startStorageScan({dir.path()});
        QTRY_VERIFY_WITH_TIMEOUT(spy.count() == 1, 10000);

        const QVariantMap categories = spy.takeFirst().at(1).toMap();
        QCOMPARE(categories.value(QStringLiteral("music_bytes")).toLongLong(), 100);
        QCOMPARE(categories.value(QStringLiteral("movies_bytes")).toLongLong(), 200);
        QCOMPARE(categories.value(QStringLiteral("photos_bytes")).toLongLong(), 300);
        QCOMPARE(categories.value(QStringLiteral("apps_bytes")).toLongLong(), 400);
        QCOMPARE(categories.value(QStringLiteral("backups_bytes")).toLongLong(), 0);

        // The next window knows the sizes before its own scan ends.
        QCOMPARE(Machine().rememberedStorage(dir.path()).value(QStringLiteral("apps_bytes")).toLongLong(), 400);

        // A second call is a no-op: the profiler runs once per window.
        machine.startStorageScan({dir.path()});
        QTest::qWait(200);
        QCOMPARE(spy.count(), 0);
    }
};

QTEST_GUILESS_MAIN(TestAboutStorage)

#include "test_about_storage.moc"
