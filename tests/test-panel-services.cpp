// What the menu bar's battery and keyboard menus work out themselves
// (src/shell/native): heavy programs and the layouts' codes.

#include <QLocalServer>
#include <QTemporaryDir>
#include <QtTest>

#include "compositor-socket.hpp"
#include "energy-use.hpp"
#include "keyboard-layouts.hpp"
#include "window-programs.hpp"

class TestPanelServices : public QObject
{
    Q_OBJECT

  private slots:
    void a_process_line_is_read()
    {
        const QByteArray line = "42 (a (b) c) S 7 1 1 0 -1 0 0 0 0 0 100 50 20 30 20 0 1 0 5 0 0";
        const auto [parent, seconds] = EnergyUse::readStat(line, 100);
        QCOMPARE(parent, 7);
        QCOMPARE(seconds, 2.0);
        QCOMPARE(EnergyUse::readStat("nothing", 100).first, -1);
    }

    void heavy_programs_come_heaviest_first()
    {
        const QList<EnergyUse::Count> counts = {
            {0, {{"old", 500}, {"busy", 10}}},
            {60000, {{"old", 510}, {"busy", 50}, {"new", 200}}},
            {120000, {{"old", 520}, {"busy", 90}, {"new", 300}}},
        };
        // "old" used little lately, "new" is counted from when it was first seen.
        QCOMPARE(EnergyUse::heaviest(counts, 60, 5), QStringList({"new", "busy"}));
        QCOMPARE(EnergyUse::heaviest(counts, 60, 1), QStringList({"new"}));
        QCOMPARE(EnergyUse::heaviest(counts.mid(0, 1), 60, 5), QStringList());
    }

    void a_connection_ends_with_a_question_open()
    {
        QTemporaryDir folder;
        QLocalServer compositor;
        QVERIFY(compositor.listen(folder.filePath("socket")));
        qputenv("WAYFIRE_SOCKET", compositor.fullServerName().toUtf8());
        auto* connection = new CompositorSocket;
        int ends = 0;
        connect(connection, &CompositorSocket::disconnected, this, [&ends]() { ends++; });
        connection->open();
        QTRY_VERIFY(connection->isConnected());
        connection->request("never/answered", {}, [](const QJsonObject&) {});
        delete connection;
        QCOMPARE(ends, 0);
    }

    void a_unit_names_the_program()
    {
        const auto idOf = [](const char* unit) {
            return WindowPrograms::entryIdOf(QByteArray("0::/user.slice/user@1000.service/app.slice/") + unit + "\n");
        };
        QCOMPARE(idOf("app-darwinism-freedownloadmanager@0a1b.service"), "freedownloadmanager");
        QCOMPARE(idOf("app-darwinism-my\\x2dprogram@0a1b.service"), "my-program");
        QCOMPARE(idOf("app-flatpak-com.obsproject.Studio-40702.scope"), "com.obsproject.Studio");
        QCOMPARE(idOf("app-org.kde.kate-12.scope"), "org.kde.kate");
        QCOMPARE(idOf("app-steam@autostart.service"), "steam");
        // The session's own programs only started what is in their units.
        QCOMPARE(idOf("app-darwinism-darwinism\\x2dfinder@0a1b.service"), "");
        QCOMPARE(idOf("session-2.scope"), "");
        QCOMPARE(WindowPrograms::entryIdOf("0::/\n"), "");
    }

    void a_window_belongs_to_the_program_that_came_first()
    {
        const QByteArray unit = "0::/app.slice/app-darwinism-launcher@1.service\n";
        WindowPrograms programs([unit](int pid) { return pid < 30 ? unit : QByteArray("0::/\n"); });
        const auto window = [](const char* app, int pid) {
            return QJsonObject{{"role", "toplevel"}, {"app-id", app}, {"pid", pid}};
        };
        programs.take(window("nil", 9));
        programs.take(window("Main Window", 10));
        programs.take(window("game", 11));
        programs.take(window("Other Window", 10));
        programs.take(window("stranger", 40));
        QCOMPARE(programs.entryIds(), (QVariantMap{{"Main Window", "launcher"}, {"Other Window", "launcher"}}));
    }

    void layouts_have_codes()
    {
        const auto codes = KeyboardLayouts::codesFrom("! model\n  pc104  Generic\n! layout\n  pl              Polish\n"
                                                      "! variant\n  dvorak          pl: Polish (Dvorak)\n");
        QCOMPARE(codes.value("Polish"), QString("pl"));
        QCOMPARE(codes.value("Polish (Dvorak)"), QString("pl(dvorak)"));
        QVERIFY(!codes.contains("Generic"));
    }
};

QTEST_GUILESS_MAIN(TestPanelServices)
#include "test-panel-services.moc"
