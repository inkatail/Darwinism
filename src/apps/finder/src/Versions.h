#pragma once

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>

// The version of a program in the Applications folder, for list view's Version
// column: its package's, or the one an AppImage names itself. The package
// manager is asked once for a folder, in the background.
class Versions : public QObject {
    Q_OBJECT
public:
    static Versions &instance();
    // Empty while it is not known.
    QString of(const QString &path);

signals:
    void ready(const QString &dir);

private:
    void ask(const QString &dir);
    QHash<QString, QString> m_known;
    QSet<QString> m_asked;
};
