#include "LocalSend.h"

#include "FileUtil.h"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QNetworkInterface>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QProcess>
#include <QRandomGenerator>
#include <QSslConfiguration>
#include <QSslServer>
#include <QSslSocket>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSysInfo>
#include <QUrlQuery>

namespace {
constexpr quint16 kPort = 53317;
constexpr int kMostHeader = 64 * 1024;
constexpr qint64 kMostJson = 8 * 1024 * 1024;
constexpr int kMostFiles = 20000;
constexpr int kMostPeers = 50;
const QHostAddress kGroup(QStringLiteral("224.0.0.167"));

qint64 now()
{
    return QDateTime::currentMSecsSinceEpoch();
}

QString secret()
{
    quint32 words[8];
    QRandomGenerator::system()->fillRange(words);
    return QString::fromLatin1(QByteArray(reinterpret_cast<const char *>(words), sizeof words).toHex());
}

// Names come from other computers: one short line without control characters.
QString plain(const QString &text, int most)
{
    QString out;
    for (const QChar c : text)
        if (c.isPrint())
            out += c;
    return out.simplified().left(most);
}

// A path below a folder, whatever a sender put in it.
QStringList safeParts(const QString &name)
{
    QStringList parts;
    const QStringList given = QString(name).replace(QLatin1Char('\\'), QLatin1Char('/')).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    for (const QString &one : given) {
        QString part = plain(one, 200);
        while (part.toUtf8().size() > 240)
            part.chop(1);
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String(".."))
            continue;
        if (part.startsWith(QLatin1Char('.')))
            part[0] = QLatin1Char('_'); // nothing arrives unseen
        parts << part;
    }
    return parts;
}

bool sameHost(const QHostAddress &a, const QHostAddress &b)
{
    return a.isEqual(b, QHostAddress::TolerantConversion);
}
}

// One request from another computer.
class LocalSendConnection : public QObject {
public:
    LocalSendConnection(QSslSocket *socket, LocalSend *owner)
        : QObject(socket)
        , m_socket(socket)
        , m_owner(owner)
    {
        socket->setReadBufferSize(1024 * 1024);
        connect(socket, &QSslSocket::readyRead, this, &LocalSendConnection::read);
        connect(socket, &QSslSocket::disconnected, this, [this] {
            if (m_asked)
                emit m_owner->offerGone();
            dropFile();
            m_socket->deleteLater();
        });
        m_idle.setSingleShot(true);
        connect(&m_idle, &QTimer::timeout, socket, &QSslSocket::abort);
        m_idle.start(30000);
        read();
    }
    ~LocalSendConnection() override { dropFile(); }

private:
    enum State { Header, Body, Done };

    void read()
    {
        if (m_state == Done) {
            m_socket->readAll();
            return;
        }
        m_idle.start(30000);
        m_in += m_socket->readAll();
        if (m_state == Header) {
            const int end = int(m_in.indexOf("\r\n\r\n"));
            if (end < 0) {
                if (m_in.size() > kMostHeader)
                    m_socket->abort();
                return;
            }
            const QByteArray head = m_in.left(end);
            m_in.remove(0, end + 4);
            if (!begin(head))
                return;
            m_state = Body;
        }
        take();
    }

    bool begin(const QByteArray &head)
    {
        const QList<QByteArray> lines = head.split('\n');
        const QList<QByteArray> request = lines.first().trimmed().split(' ');
        if (request.size() < 2) {
            reply(400);
            return false;
        }
        for (int i = 1; i < lines.size(); ++i) {
            const int colon = int(lines[i].indexOf(':'));
            if (colon > 0)
                m_headers.insert(lines[i].left(colon).trimmed().toLower(), lines[i].mid(colon + 1).trimmed());
        }
        m_method = request[0];
        m_url = QUrl::fromEncoded(request[1]);
        m_chunked = m_headers.value("transfer-encoding").toLower().contains("chunked");
        bool number = true;
        m_length = m_headers.contains("content-length") ? m_headers.value("content-length").toLongLong(&number) : 0;
        if (!number || m_length < 0) {
            reply(400);
            return false;
        }
        m_upload = m_method == "POST" && m_url.path() == QLatin1String("/api/localsend/v2/upload");
        if (m_upload && !openFile())
            return false;
        if (!m_upload && m_length > kMostJson) {
            reply(413);
            return false;
        }
        if (m_headers.value("expect").toLower() == "100-continue")
            m_socket->write("HTTP/1.1 100 Continue\r\n\r\n");
        return true;
    }

    // What has arrived of the body, with or without chunks.
    void take()
    {
        if (!m_chunked) {
            const QByteArray part = m_in.left(m_length - m_taken);
            m_in.clear();
            m_taken += part.size();
            if (feed(part) && m_taken >= m_length)
                finish();
            return;
        }
        while (true) {
            if (m_chunk == 0) {
                const int end = int(m_in.indexOf("\r\n"));
                if (end < 0) {
                    if (m_in.size() > 64)
                        reply(400);
                    return;
                }
                bool number = false;
                m_chunk = m_in.left(end).split(';').first().trimmed().toLongLong(&number, 16);
                if (!number || m_chunk < 0) {
                    reply(400);
                    return;
                }
                m_in.remove(0, end + 2);
                if (m_chunk == 0) {
                    finish();
                    return;
                }
                m_chunk += 2; // and the line's end behind it
            }
            if (m_in.isEmpty())
                return;
            if (m_chunk > 2) {
                const QByteArray part = m_in.left(m_chunk - 2);
                m_in.remove(0, part.size());
                m_chunk -= part.size();
                if (!feed(part))
                    return;
            }
            if (m_chunk == 2) {
                if (m_in.size() < 2)
                    return;
                m_in.remove(0, 2);
                m_chunk = 0;
            }
        }
    }

    bool feed(const QByteArray &part)
    {
        if (!m_upload) {
            m_body += part;
            if (m_body.size() <= kMostJson)
                return true;
            reply(413);
            return false;
        }
        LocalSend::Session *s = m_owner->m_session.get();
        if (!s || s->id != m_sessionId) {
            reply(403);
            return false;
        }
        m_written += part.size();
        if (m_written > s->files[m_fileId].size || m_file->write(part) != part.size()) {
            reply(500);
            m_owner->endSession(false);
            return false;
        }
        s->got += part.size();
        s->touched = now();
        m_owner->setState(s->peer, s->bytes > 0 ? double(s->got) / double(s->bytes) : 1, LocalSend::tr("Receiving…"));
        return true;
    }

    bool openFile()
    {
        const QUrlQuery query(m_url);
        LocalSend::Session *s = m_owner->m_session.get();
        m_sessionId = query.queryItemValue(QStringLiteral("sessionId"));
        m_fileId = query.queryItemValue(QStringLiteral("fileId"), QUrl::FullyDecoded);
        const auto file = s ? s->files.find(m_fileId) : QHash<QString, LocalSend::Incoming>::iterator();
        if (!s || !s->agreed || s->id != m_sessionId || !sameHost(s->address, m_socket->peerAddress()) || file == s->files.end() ||
            file->token != query.queryItemValue(QStringLiteral("token")) || file->done || file->active) {
            reply(403);
            return false;
        }
        const QString path = m_owner->targetFor(file->remoteName);
        QDir().mkpath(QFileInfo(path).absolutePath());
        m_file = std::make_unique<QFile>(path);
        // NewOnly: what is there already is never written over.
        if (path.isEmpty() || !m_file->open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
            m_file.reset();
            reply(500);
            m_owner->endSession(false);
            return false;
        }
        file->path = path;
        file->active = true;
        return true;
    }

    // Half a file is of no use.
    void dropFile()
    {
        if (!m_file)
            return;
        m_file->close();
        m_file->remove();
        m_file.reset();
        LocalSend::Session *s = m_owner->m_session.get();
        if (s && s->id == m_sessionId)
            m_owner->endSession(false);
    }

    void finish()
    {
        const QString path = m_url.path();
        if (m_upload) {
            LocalSend::Session *s = m_owner->m_session.get();
            if (!s || s->id != m_sessionId || m_written != s->files[m_fileId].size || !m_file->flush()) {
                reply(500);
                dropFile();
                return;
            }
            m_file->close();
            m_file.reset();
            s->files[m_fileId].done = true;
            reply(200);
            bool all = true;
            for (const LocalSend::Incoming &f : std::as_const(s->files))
                all = all && f.done;
            if (all)
                m_owner->endSession(true);
        } else if (m_method == "GET" && path == QLatin1String("/api/localsend/v2/info")) {
            reply(200, QJsonDocument(m_owner->info(false)).toJson(QJsonDocument::Compact));
        } else if (m_method == "POST" && path == QLatin1String("/api/localsend/v2/register")) {
            m_owner->meet(QJsonDocument::fromJson(m_body).object(), m_socket->peerAddress());
            reply(200, QJsonDocument(m_owner->info(false)).toJson(QJsonDocument::Compact));
        } else if (m_method == "POST" && path == QLatin1String("/api/localsend/v2/prepare-upload")) {
            prepare();
        } else if (m_method == "POST" && path == QLatin1String("/api/localsend/v2/cancel")) {
            LocalSend::Session *s = m_owner->m_session.get();
            const QString id = QUrlQuery(m_url).queryItemValue(QStringLiteral("sessionId"));
            const bool theirs = s && sameHost(s->address, m_socket->peerAddress()) && (s->id == id || (!s->agreed && id.isEmpty()));
            reply(theirs ? 200 : 403);
            if (theirs) {
                emit m_owner->offerGone();
                m_owner->endSession(false);
            }
        } else {
            reply(404);
        }
    }

    void prepare()
    {
        if (m_owner->m_session || !m_owner->ask) {
            reply(409);
            return;
        }
        const QJsonObject all = QJsonDocument::fromJson(m_body).object();
        const QJsonObject from = all.value(QStringLiteral("info")).toObject(), files = all.value(QStringLiteral("files")).toObject();
        if (files.isEmpty() || files.size() > kMostFiles) {
            reply(400);
            return;
        }
        auto s = std::make_unique<LocalSend::Session>();
        LocalSend::Offer offer;
        for (auto it = files.begin(); it != files.end(); ++it) {
            const QJsonObject file = it.value().toObject();
            LocalSend::Incoming in;
            in.remoteName = file.value(QStringLiteral("fileName")).toString();
            in.size = qint64(file.value(QStringLiteral("size")).toDouble(-1));
            in.token = secret();
            const QStringList parts = safeParts(in.remoteName);
            if (in.size < 0 || in.size > (1ll << 50) || parts.isEmpty()) {
                reply(400);
                return;
            }
            s->bytes += in.size;
            if (!offer.names.contains(parts.first()))
                offer.names << parts.first();
            s->files.insert(it.key(), in);
        }
        const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        QDir().mkpath(downloads);
        if (QStorageInfo(downloads).bytesAvailable() < s->bytes + 100 * 1000 * 1000) {
            reply(500);
            return;
        }
        s->id = secret();
        s->peer = from.value(QStringLiteral("fingerprint")).toString().toUpper().left(128);
        s->from = plain(from.value(QStringLiteral("alias")).toString(), 60);
        if (s->from.isEmpty())
            s->from = m_socket->peerAddress().toString();
        s->address = m_socket->peerAddress();
        s->touched = now();
        offer.from = s->from;
        offer.bytes = s->bytes;
        const QString id = s->id;
        m_owner->m_session = std::move(s);
        m_state = Done;
        m_asked = true;
        m_idle.stop(); // as long as the person thinks
        QPointer<LocalSendConnection> self(this);
        QPointer<LocalSend> owner(m_owner);
        m_owner->ask(offer, [self, owner, id](bool yes) {
            if (!owner || !owner->m_session || owner->m_session->id != id)
                return;
            if (!self || !yes) {
                if (self) {
                    self->m_asked = false;
                    self->reply(403);
                }
                owner->endSession(false);
                return;
            }
            self->m_asked = false;
            LocalSend::Session *s = owner->m_session.get();
            s->agreed = true;
            s->touched = now();
            QJsonObject tokens;
            for (auto it = s->files.cbegin(); it != s->files.cend(); ++it)
                tokens.insert(it.key(), it->token);
            self->reply(200, QJsonDocument(QJsonObject{{QStringLiteral("sessionId"), id}, {QStringLiteral("files"), tokens}})
                                 .toJson(QJsonDocument::Compact));
        });
    }

    void reply(int code, const QByteArray &json = QByteArray())
    {
        m_state = Done;
        const QByteArray body = json.isEmpty() && code != 200 ? QByteArray("{\"message\":\"\"}") : json;
        m_socket->write("HTTP/1.1 " + QByteArray::number(code) + (code < 400 ? " OK" : " Error") +
                        "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size()) +
                        "\r\n\r\n" + body);
        m_socket->disconnectFromHost();
    }

    QSslSocket *m_socket;
    LocalSend *m_owner;
    QTimer m_idle;
    State m_state = Header;
    QByteArray m_in, m_body, m_method;
    QUrl m_url;
    QHash<QByteArray, QByteArray> m_headers;
    bool m_chunked = false, m_upload = false, m_asked = false;
    qint64 m_length = 0, m_taken = 0, m_chunk = 0, m_written = 0;
    QString m_sessionId, m_fileId;
    std::unique_ptr<QFile> m_file;
};

LocalSend &LocalSend::instance()
{
    static LocalSend *one = new LocalSend;
    return *one;
}

LocalSend::LocalSend()
{
    m_net.setProxy(QNetworkProxy::NoProxy);
    connect(&m_beat, &QTimer::timeout, this, [this] {
        ++m_beats;
        // Quick at first, as datagrams get lost, then only to stay known.
        if (m_beats <= 3 || m_beats % 5 == 0)
            announce(true);
        const qint64 old = now() - 25000;
        const auto gone = [this, old](const Peer &p) { return p.seen < old && p.progress < 0 && !busyWith(p.id); };
        const auto count = m_peers.size();
        m_peers.erase(std::remove_if(m_peers.begin(), m_peers.end(), gone), m_peers.end());
        if (m_peers.size() != count)
            emit changed();
        if (m_session && m_session->agreed && now() - m_session->touched > 60000)
            endSession(false);
    });
}

void LocalSend::hold(QObject *who)
{
    if (!m_holders.contains(who))
        m_holders << who;
    if (!m_server)
        start();
}

void LocalSend::release(QObject *who)
{
    m_holders.removeAll(who);
    m_holders.removeAll(nullptr);
    if (m_holders.isEmpty() && !m_sending && !m_session)
        stop();
}

bool LocalSend::loadIdentity()
{
    if (!m_key.isNull())
        return true;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/airdrop");
    const QString key = dir + QStringLiteral("/key.pem"), certificate = dir + QStringLiteral("/certificate.pem");
    auto load = [&] {
        QFile k(key), c(certificate);
        if (!k.open(QIODevice::ReadOnly) || !c.open(QIODevice::ReadOnly))
            return false;
        m_key = QSslKey(k.readAll(), QSsl::Rsa);
        m_certificate = QSslCertificate(c.readAll());
        return !m_key.isNull() && !m_certificate.isNull() && m_certificate.expiryDate() > QDateTime::currentDateTime().addDays(1);
    };
    if (!load()) {
        QDir().mkpath(dir);
        QFile::setPermissions(dir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        QProcess::execute(QStringLiteral("openssl"),
                          {QStringLiteral("req"), QStringLiteral("-x509"), QStringLiteral("-newkey"), QStringLiteral("rsa:2048"),
                           QStringLiteral("-nodes"), QStringLiteral("-days"), QStringLiteral("3650"), QStringLiteral("-subj"),
                           QStringLiteral("/CN=LocalSend User"), QStringLiteral("-keyout"), key, QStringLiteral("-out"), certificate});
        QFile::setPermissions(key, QFile::ReadOwner | QFile::WriteOwner);
        if (!load()) {
            m_key = QSslKey();
            return false;
        }
    }
    m_fingerprint = QString::fromLatin1(m_certificate.digest(QCryptographicHash::Sha256).toHex()).toUpper();
    return true;
}

void LocalSend::start()
{
    m_trouble.clear();
    if (!loadIdentity()) {
        m_trouble = tr("AirDrop needs the program openssl.");
        emit changed();
        return;
    }
    m_server = new QSslServer(this);
    QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
    ssl.setLocalCertificate(m_certificate);
    ssl.setPrivateKey(m_key);
    ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
    m_server->setSslConfiguration(ssl);
    connect(m_server, &QSslServer::pendingConnectionAvailable, this, [this] {
        while (auto *socket = qobject_cast<QSslSocket *>(m_server->nextPendingConnection()))
            new LocalSendConnection(socket, this);
    });
    // Another program may have the usual port; the announcement names ours.
    if (!m_server->listen(QHostAddress::AnyIPv4, kPort) && !m_server->listen(QHostAddress::AnyIPv4, 0)) {
        m_trouble = m_server->errorString();
        delete m_server;
        m_server = nullptr;
        emit changed();
        return;
    }
    m_udp = new QUdpSocket(this);
    m_udp->bind(QHostAddress::AnyIPv4, kPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint);
    const QList<QNetworkInterface> all = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &one : all)
        if (one.flags().testFlags(QNetworkInterface::IsUp | QNetworkInterface::CanMulticast))
            m_udp->joinMulticastGroup(kGroup, one);
    connect(m_udp, &QUdpSocket::readyRead, this, &LocalSend::readUdp);
    m_beats = 0;
    m_beat.start(1000);
    announce(true);
    emit changed();
}

void LocalSend::stop()
{
    m_beat.stop();
    delete m_server;
    m_server = nullptr;
    delete m_udp;
    m_udp = nullptr;
    m_peers.clear();
    emit changed();
}

QJsonObject LocalSend::info(bool withPort) const
{
    QJsonObject o{{QStringLiteral("alias"), QSysInfo::machineHostName()}, {QStringLiteral("version"), QStringLiteral("2.0")},
                  {QStringLiteral("deviceModel"), QStringLiteral("Linux")}, {QStringLiteral("deviceType"), QStringLiteral("desktop")},
                  {QStringLiteral("fingerprint"), m_fingerprint}, {QStringLiteral("download"), false}};
    if (withPort) {
        o.insert(QStringLiteral("port"), m_server ? m_server->serverPort() : kPort);
        o.insert(QStringLiteral("protocol"), QStringLiteral("https"));
    }
    return o;
}

void LocalSend::announce(bool question)
{
    if (!m_udp)
        return;
    QJsonObject o = info(true);
    o.insert(QStringLiteral("announce"), question);
    const QByteArray text = QJsonDocument(o).toJson(QJsonDocument::Compact);
    const QList<QNetworkInterface> all = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &one : all)
        if (one.flags().testFlags(QNetworkInterface::IsUp | QNetworkInterface::CanMulticast)) {
            m_udp->setMulticastInterface(one);
            m_udp->writeDatagram(text, kGroup, kPort);
        }
}

void LocalSend::readUdp()
{
    while (m_udp && m_udp->hasPendingDatagrams()) {
        QByteArray text(int(qMax(qint64(0), m_udp->pendingDatagramSize())), 0);
        QHostAddress from;
        m_udp->readDatagram(text.data(), text.size(), &from);
        const QJsonObject o = QJsonDocument::fromJson(text).object();
        meet(o, from);
        const Peer *p = peer(o.value(QStringLiteral("fingerprint")).toString().toUpper());
        if (!p || !o.value(QStringLiteral("announce")).toBool())
            continue;
        QNetworkReply *r = post(*p, QStringLiteral("register"), QJsonDocument(info(true)).toJson(QJsonDocument::Compact));
        connect(r, &QNetworkReply::finished, this, [this, r] {
            if (r->error() != QNetworkReply::NoError)
                announce(false);
            r->deleteLater();
        });
    }
}

void LocalSend::meet(const QJsonObject &o, const QHostAddress &from)
{
    const QString id = o.value(QStringLiteral("fingerprint")).toString().toUpper().left(128);
    const int port = o.value(QStringLiteral("port")).toInt(kPort);
    // Without https the other side can't be told from an impostor.
    if (id.isEmpty() || id == m_fingerprint || port <= 0 || port > 65535 ||
        o.value(QStringLiteral("protocol")).toString(QStringLiteral("https")) != QLatin1String("https"))
        return;
    Peer *known = peer(id);
    if (!known) {
        if (m_peers.size() >= kMostPeers)
            return;
        m_peers << Peer();
        known = &m_peers.last();
        known->id = id;
    }
    const QString name = plain(o.value(QStringLiteral("alias")).toString(), 40);
    known->name = name.isEmpty() ? from.toString() : name;
    known->mobile = o.value(QStringLiteral("deviceType")).toString() == QLatin1String("mobile");
    known->address = QHostAddress(from.toIPv4Address());
    known->port = quint16(port);
    known->seen = now();
    emit changed();
}

LocalSend::Peer *LocalSend::peer(const QString &id)
{
    for (Peer &p : m_peers)
        if (p.id == id)
            return &p;
    return nullptr;
}

void LocalSend::setState(const QString &id, double progress, const QString &status)
{
    if (Peer *p = peer(id)) {
        p->progress = progress;
        p->status = status;
    }
    emit changed();
}

// The other side has made its own certificate; it is right if it is the one
// whose fingerprint was announced.
void LocalSend::pin(QNetworkReply *reply, const QString &id)
{
    connect(reply, &QNetworkReply::sslErrors, reply, [reply, id] {
        const QSslCertificate c = reply->sslConfiguration().peerCertificate();
        if (!c.isNull() && QString::fromLatin1(c.digest(QCryptographicHash::Sha256).toHex()).toUpper() == id)
            reply->ignoreSslErrors();
    });
}

QNetworkReply *LocalSend::post(const Peer &to, const QString &path, const QByteArray &body)
{
    QUrl url;
    url.setScheme(QStringLiteral("https"));
    url.setHost(to.address.toString());
    url.setPort(to.port);
    url.setPath(QStringLiteral("/api/localsend/v2/") + path.section(QLatin1Char('?'), 0, 0));
    url.setQuery(path.section(QLatin1Char('?'), 1));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    if (path == QLatin1String("register"))
        request.setTransferTimeout(4000);
    QNetworkReply *reply = m_net.post(request, body);
    pin(reply, to.id);
    return reply;
}

void LocalSend::send(const QString &id, const QStringList &paths)
{
    const Peer *to = peer(id);
    if (!to || m_sending)
        return;
    m_sending = std::make_unique<Outgoing>();
    m_sending->peer = id;
    QJsonObject files;
    QMimeDatabase types;
    auto add = [&](const QFileInfo &fi, const QString &name) {
        if (!fi.isFile() || !fi.isReadable() || m_sending->files.size() >= kMostFiles)
            return;
        const Outgoing::File f{QString::number(m_sending->files.size()), fi.absoluteFilePath(), name, fi.size()};
        m_sending->files << f;
        m_sending->bytes += f.size;
        files.insert(f.id, QJsonObject{{QStringLiteral("id"), f.id}, {QStringLiteral("fileName"), name}, {QStringLiteral("size"), f.size},
                                       {QStringLiteral("fileType"), types.mimeTypeForFile(fi, QMimeDatabase::MatchExtension).name()}});
    };
    for (const QString &path : paths) {
        const QFileInfo fi(path);
        add(fi, fi.fileName());
        if (!fi.isDir())
            continue;
        QDirIterator it(path, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            add(it.fileInfo(), fi.fileName() + QLatin1Char('/') + QDir(path).relativeFilePath(it.filePath()));
        }
    }
    if (m_sending->files.isEmpty()) {
        endSending(QString(), tr("The operation can’t be completed for the selected items."));
        return;
    }
    const QString name = to->name;
    QNetworkReply *r = post(*to, QStringLiteral("prepare-upload"),
                            QJsonDocument(QJsonObject{{QStringLiteral("info"), info(true)}, {QStringLiteral("files"), files}})
                                .toJson(QJsonDocument::Compact));
    m_sending->reply = r;
    setState(id, 0, tr("Waiting…"));
    connect(r, &QNetworkReply::finished, this, [this, r, name] {
        r->deleteLater();
        if (!m_sending || m_sending->reply != r)
            return;
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (code == 204) {
            endSending(tr("Sent"));
        } else if (code == 200) {
            const QJsonObject o = QJsonDocument::fromJson(r->readAll()).object();
            m_sending->session = o.value(QStringLiteral("sessionId")).toString();
            m_sending->tokens = o.value(QStringLiteral("files")).toObject();
            sendNext();
        } else {
            endSending(tr("Declined"), code == 403   ? tr("“%1” declined your request.").arg(name)
                                       : code == 401 ? tr("“%1” asks for a PIN, which AirDrop can’t give.").arg(name)
                                       : code == 409 ? tr("“%1” is busy with another transfer.").arg(name)
                                                     : tr("“%1” can’t be reached.").arg(name));
        }
    });
}

void LocalSend::sendNext()
{
    // Only the files the other side wants have a token.
    while (m_sending->next < m_sending->files.size() && !m_sending->tokens.contains(m_sending->files[m_sending->next].id))
        ++m_sending->next;
    const Peer *to = peer(m_sending->peer);
    if (m_sending->next >= m_sending->files.size() || !to) {
        endSending(to ? tr("Sent") : QString());
        return;
    }
    const Outgoing::File f = m_sending->files[m_sending->next];
    auto *file = new QFile(f.path);
    if (!file->open(QIODevice::ReadOnly) || file->size() != f.size) {
        delete file;
        cancelSending();
        emit failed(tr("The file “%1” can’t be read.").arg(QFileInfo(f.path).fileName()));
        return;
    }
    QUrl url;
    url.setScheme(QStringLiteral("https"));
    url.setHost(to->address.toString());
    url.setPort(to->port);
    url.setPath(QStringLiteral("/api/localsend/v2/upload"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("sessionId"), m_sending->session);
    query.addQueryItem(QStringLiteral("fileId"), f.id);
    query.addQueryItem(QStringLiteral("token"), m_sending->tokens.value(f.id).toString());
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));
    request.setHeader(QNetworkRequest::ContentLengthHeader, f.size);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute, false);
    QNetworkReply *r = m_net.post(request, file);
    file->setParent(r);
    pin(r, to->id);
    m_sending->reply = r;
    const QString id = to->id, name = to->name;
    connect(r, &QNetworkReply::uploadProgress, this, [this, r, id](qint64 sent, qint64) {
        if (m_sending && m_sending->reply == r)
            setState(id, double(m_sending->sent + sent) / double(qMax(qint64(1), m_sending->bytes)), tr("Sending…"));
    });
    connect(r, &QNetworkReply::finished, this, [this, r, f, name] {
        r->deleteLater();
        if (!m_sending || m_sending->reply != r)
            return;
        if (r->error() != QNetworkReply::NoError) {
            endSending(QString(), tr("“%1” canceled the copy.").arg(name));
            return;
        }
        m_sending->sent += f.size;
        ++m_sending->next;
        sendNext();
    });
}

void LocalSend::cancelSending()
{
    if (!m_sending)
        return;
    const Peer *to = peer(m_sending->peer);
    QPointer<QNetworkReply> running = m_sending->reply;
    if (to) {
        QNetworkReply *r = post(*to, QStringLiteral("cancel?sessionId=") + m_sending->session, QByteArray());
        connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
    }
    endSending(QString());
    if (running)
        running->abort();
}

void LocalSend::endSending(const QString &status, const QString &failure)
{
    const QString id = m_sending->peer;
    m_sending.reset();
    setState(id, -1, status);
    if (!failure.isEmpty())
        emit failed(failure);
    if (m_holders.isEmpty() && !m_session)
        stop();
}

// Where a file goes in Downloads. All of a sent folder's files go into one
// new folder, so nothing already there is touched.
QString LocalSend::targetFor(const QString &remoteName)
{
    QStringList parts = safeParts(remoteName);
    if (parts.isEmpty())
        return QString();
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (parts.size() == 1)
        return QDir(downloads).filePath(FileUtil::uniqueName(downloads, parts.first(), false));
    QString &top = m_session->tops[parts.first()];
    if (top.isEmpty()) {
        top = FileUtil::uniqueName(downloads, parts.first(), false);
        QDir(downloads).mkdir(top);
    }
    parts[0] = top;
    const QString path = QDir(downloads).filePath(parts.join(QLatin1Char('/')));
    const QFileInfo fi(path);
    return QDir(fi.absolutePath()).filePath(FileUtil::uniqueName(fi.absolutePath(), fi.fileName(), false));
}

void LocalSend::endSession(bool good)
{
    if (!m_session)
        return;
    const std::unique_ptr<Session> s = std::move(m_session);
    QStringList paths;
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    for (const QString &top : std::as_const(s->tops))
        paths << QDir(downloads).filePath(top);
    for (const Incoming &f : std::as_const(s->files))
        if (f.done && QFileInfo(f.path).absolutePath() == QDir(downloads).absolutePath())
            paths << f.path;
    setState(s->peer, -1, good ? tr("Received") : QString());
    if (good)
        emit received(paths);
    if (m_holders.isEmpty() && !m_sending)
        stop();
}
