#pragma once

#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QPointer>
#include <QSslCertificate>
#include <QSslKey>
#include <QStringList>
#include <QTimer>
#include <QUdpSocket>

#include <functional>
#include <memory>

class QFile;
class QNetworkReply;
class QSslServer;
class QSslSocket;

// Sends files to computers and phones on the network, and receives them, by
// the LocalSend protocol, version 2 (github.com/localsend/protocol). Apple's
// own AirDrop needs Apple's hardware and certificates.
//
// Nothing listens and nothing is announced except while someone holds this
// open: an AirDrop window. Files are only received after the user agreed.
class LocalSend : public QObject {
    Q_OBJECT
public:
    struct Peer {
        QString id; // of its certificate
        QString name;
        bool mobile = false;
        QHostAddress address;
        quint16 port = 0;
        qint64 seen = 0;
        // What is going on with it: below 0 nothing, else how much is done.
        double progress = -1;
        QString status;
    };
    struct Offer {
        QString from;
        QStringList names;
        qint64 bytes = 0;
    };

    static LocalSend &instance();
    void hold(QObject *who);
    void release(QObject *who);
    // Why it does not run, or nothing.
    QString trouble() const { return m_trouble; }
    const QList<Peer> &peers() const { return m_peers; }
    bool busyWith(const QString &id) const { return m_sending && m_sending->peer == id; }
    void send(const QString &id, const QStringList &paths);
    void cancelSending();

    // Asked before anything is received; `answer` may be called later.
    std::function<void(const Offer &, const std::function<void(bool)> &answer)> ask;

signals:
    void changed();
    void offerGone();
    void received(const QStringList &paths);
    // A text for the person: "x" declined your request.
    void failed(const QString &message);

private:
    friend class LocalSendConnection;
    struct Incoming {
        QString remoteName, path;
        qint64 size = 0;
        QString token;
        bool done = false, active = false;
    };
    struct Session {
        QString id, peer, from;
        QHostAddress address;
        QHash<QString, Incoming> files;
        QHash<QString, QString> tops; // a sent folder's name, and what it became
        qint64 bytes = 0, got = 0;
        qint64 touched = 0;
        bool agreed = false;
    };
    struct Outgoing {
        struct File {
            QString id, path, name;
            qint64 size;
        };
        QString peer, session;
        QList<File> files;
        QJsonObject tokens;
        int next = 0;
        qint64 bytes = 0, sent = 0;
        QPointer<QNetworkReply> reply;
    };

    LocalSend();
    void start();
    void stop();
    bool loadIdentity();
    QJsonObject info(bool withPort) const;
    void announce(bool question);
    void readUdp();
    void meet(const QJsonObject &info, const QHostAddress &from);
    Peer *peer(const QString &id);
    void setState(const QString &id, double progress, const QString &status);
    QNetworkReply *post(const Peer &to, const QString &path, const QByteArray &body);
    void pin(QNetworkReply *reply, const QString &id);
    void sendNext();
    void endSending(const QString &status, const QString &failure = QString());
    void endSession(bool good);
    QString targetFor(const QString &remoteName);

    QList<QPointer<QObject>> m_holders;
    QList<Peer> m_peers;
    QString m_trouble, m_fingerprint;
    QSslCertificate m_certificate;
    QSslKey m_key;
    QSslServer *m_server = nullptr;
    QUdpSocket *m_udp = nullptr;
    QNetworkAccessManager m_net;
    QTimer m_beat;
    int m_beats = 0;
    std::unique_ptr<Session> m_session;
    std::unique_ptr<Outgoing> m_sending;
};
