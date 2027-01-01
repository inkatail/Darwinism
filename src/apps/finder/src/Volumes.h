#pragma once

#include <QFile>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>

#include <functional>

class QWidget;

struct Volume {
    QString device;
    QString disk;
    QString name;
    QString mountPoint;
    QString fsType;
    qint64 size = 0;
    bool removable = false;
    bool optical = false;
    QString image;
    bool phone = false;

    // The three kinds Finder's Preferences tell apart.
    bool isRemovableMedia() const { return optical || phone; }
    bool isExternalDisk() const { return !isRemovableMedia() && (removable || !image.isEmpty()); }
    bool isHardDisk() const { return !isRemovableMedia() && !isExternalDisk(); }
};

// The part of a tool's answer that says what went wrong, and whether it was only
// that the person closed the window asking for a password.
QString plainReason(const QString &answer);
bool passwordDismissed(const QString &answer);

class Volumes : public QObject {
    Q_OBJECT
public:
    static Volumes &instance();
    const QList<Volume> &list() const { return m_list; }
    const Volume *find(const QString &device) const;

    void mount(const QString &device, QWidget *parent, std::function<void(const QString &)> done);
    void eject(const QString &device, QWidget *parent);

    static bool isDiskImage(const QString &path);
    void openImage(const QString &file, QWidget *parent, std::function<void(const QString &)> done);

signals:
    void changed();

private:
    Volumes();
    void watch();
    void poll();
    void parse(const QByteArray &json);
    void pollPhones();
    void parsePhones(const QByteArray &text);
    QList<Volume> m_phones;
    QByteArray m_lastLsblk;
    QProcess *m_gio = nullptr;
    QList<Volume> m_list;
    QString m_signature;
    QProcess *m_proc = nullptr;
    QTimer m_timer, m_settle;
    QFile m_mounts;
};
