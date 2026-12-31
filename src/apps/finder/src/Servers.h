#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>

class QProcess;
class QWidget;

// Connecting to servers, and the computers that announce themselves on the
// local network (Bonjour; here Avahi).
namespace Servers {
// Mounts an address with gio, asking for a name and password as needed, and
// tells the folder it is in. A server without a volume in its address offers
// its volumes first. `failed` is told after the alert, or when given up.
void connectTo(QWidget *parent, const QString &address, std::function<void(const QString &mount)> done,
               std::function<void()> failed = {});
}

struct Neighbor {
    QString name;
    // An address for Servers::connectTo.
    QString address;
    QString host;
    // Such as "Macmini6,2"; empty if it does not tell.
    QString model;
};

class Neighbors : public QObject {
    Q_OBJECT
public:
    static Neighbors &instance();
    // Whether this system can look for them at all.
    static bool available();
    // Looks for them from the first call on.
    QList<Neighbor> list();

signals:
    void changed();

private:
    Neighbors();
    void look(const QString &service);
    void read(const QString &service, const QByteArray &line);
    struct Found {
        QString name, host, scheme, port, model;
    };
    QHash<QString, Found> m_found;
    QTimer m_settles;
    bool m_looking = false;
};
