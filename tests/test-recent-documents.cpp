// The desktop's list of recent documents, as our programs add to it.

#include <QXmlStreamReader>
#include <QtTest>

#include "RecentDocuments.h"

class TestRecentDocuments : public QObject
{
    Q_OBJECT

    const QString now = QStringLiteral("2026-12-29T10:00:00.000000Z");
    const QString later = QStringLiteral("2026-12-29T11:00:00.000000Z");
    const QString editor = QStringLiteral("editor");
    const QString viewer = QStringLiteral("viewer");

  private slots:
    void startsAList()
    {
        const QByteArray list = RecentDocuments::added({}, QStringLiteral("/tmp/A & b.txt"), editor, now);
        QVERIFY(list.startsWith("<?xml"));
        QVERIFY(list.trimmed().endsWith("</xbel>"));
        QVERIFY(list.contains("href=\"file:///tmp/A%20&amp;%20b.txt\""));
        QVERIFY(list.contains("name=\"editor\" exec=\"editor %u\""));
        // The short form an emptied list has.
        const QByteArray emptied = "<?xml version=\"1.0\"?>\n<xbel version=\"1.0\"\n  xmlns:mime=\"m\"/>\n";
        QCOMPARE(RecentDocuments::added(emptied, QStringLiteral("/tmp/A & b.txt"), editor, now), list);
    }

    void addsAProgramOnce()
    {
        const QString path = QStringLiteral("/tmp/a.txt");
        QByteArray list = RecentDocuments::added({}, path, editor, now);
        list = RecentDocuments::added(list, path, viewer, now);
        list = RecentDocuments::added(list, path, editor, later);
        QCOMPARE(list.count("<bookmark "), 1);
        QCOMPARE(list.count("name=\"editor\""), 1);
        QCOMPARE(list.count("name=\"viewer\""), 1);
        QVERIFY(list.contains(QStringLiteral("visited=\"%1\">").arg(later).toUtf8()));
        QXmlStreamReader xml(list);
        while (!xml.atEnd())
        {
            xml.readNext();
        }
        QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));
    }

    void leavesWhatItCannotRead()
    {
        QCOMPARE(RecentDocuments::added("<xbel><bookmark", QStringLiteral("/tmp/a"), editor, now),
            QByteArray("<xbel><bookmark"));
    }

    void clearsOneProgram()
    {
        QByteArray list = RecentDocuments::added({}, QStringLiteral("/tmp/a"), editor, now);
        list = RecentDocuments::added(list, QStringLiteral("/tmp/b"), editor, now);
        list = RecentDocuments::added(list, QStringLiteral("/tmp/b"), viewer, now);
        list = RecentDocuments::cleared(list, editor);
        QVERIFY(!list.contains("editor"));
        QVERIFY(!list.contains("/tmp/a"));
        QVERIFY(list.contains("/tmp/b"));
        QVERIFY(list.contains("viewer"));
    }
};

QTEST_GUILESS_MAIN(TestRecentDocuments)
#include "test-recent-documents.moc"
