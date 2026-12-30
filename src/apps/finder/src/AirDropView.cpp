#include "AirDropView.h"

#include "Alert.h"
#include "FileUtil.h"
#include "LocalSend.h"
#include "Theme.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QSysInfo>
#include <QUrl>
#include <QtMath>

#include <pwd.h>
#include <unistd.h>

namespace {
constexpr int kPicture = 64;
constexpr qint64 kAppear = 600;

QStringList filesOf(const QMimeData *data)
{
    QStringList out;
    const QList<QUrl> urls = data->urls();
    for (const QUrl &u : urls)
        if (u.isLocalFile())
            out << u.toLocalFile();
    return out;
}

// The keyframes of a person's appearance.
double appearance(double t)
{
    static const double at[] = {0, 0.5, 0.6, 0.75, 0.85, 1}, scale[] = {2.5, 1, 1.3, 1, 1.05, 1};
    for (int i = 1; i < 6; ++i)
        if (t < at[i])
            return scale[i - 1] + (scale[i] - scale[i - 1]) * (t - at[i - 1]) / (at[i] - at[i - 1]);
    return 1;
}

QString myName()
{
    if (const passwd *pw = getpwuid(getuid())) {
        const QString full = QString::fromLocal8Bit(pw->pw_gecos).section(QLatin1Char(','), 0, 0).trimmed();
        return full.isEmpty() ? QString::fromLocal8Bit(pw->pw_name) : full;
    }
    return QSysInfo::machineHostName();
}
}

AirDropView::AirDropView(QWidget *parent)
    : QWidget(parent)
{
    setAcceptDrops(true);
    setMinimumSize(300, 260);
    if (const passwd *pw = getpwuid(getuid())) {
        const QString user = QString::fromLocal8Bit(pw->pw_name);
        for (const QString &path : {QStringLiteral("/var/lib/AccountsService/icons/") + user, QDir::homePath() + QStringLiteral("/.face")})
            if (m_myPicture.isNull())
                m_myPicture = QImage(path);
    }
    m_frames.setInterval(16);
    connect(&m_frames, &QTimer::timeout, this, [this] {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bool moving = false;
        for (const qint64 since : std::as_const(m_met))
            moving = moving || now - since < kAppear;
        if (!moving)
            m_frames.stop();
        update();
    });
    LocalSend &net = LocalSend::instance();
    connect(&net, &LocalSend::changed, this, [this] {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QHash<QString, qint64> met;
        for (const LocalSend::Peer &p : LocalSend::instance().peers())
            met.insert(p.id, m_met.value(p.id, now));
        if (met.size() > m_met.size())
            m_frames.start();
        m_met = met;
        update();
    });
    connect(&net, &LocalSend::failed, this, [this](const QString &message) {
        if (isVisible())
            QTimer::singleShot(0, this, [this, message] { Alerts::warning(this, message); });
    });
    if (!net.ask)
        net.ask = [](const LocalSend::Offer &offer, const std::function<void(bool)> &answer) {
            QTimer::singleShot(0, qApp, [offer, answer] {
                QPointer<FinderAlert> alert = new FinderAlert(QApplication::activeWindow());
                alert->setTitle(QStringLiteral("AirDrop"));
                alert->setMessage(offer.names.size() == 1
                                      ? AirDropView::tr("“%1” wants to send you “%2”.").arg(offer.from, offer.names.first())
                                      : AirDropView::tr("“%1” wants to send you %2 items.").arg(offer.from).arg(offer.names.size()));
                alert->setInformativeText(
                    AirDropView::tr("%1 will be saved in your Downloads folder.").arg(FileUtil::sizeString(offer.bytes)));
                const int save = alert->addButton(AirDropView::tr("Save"));
                alert->setCancelButton(alert->addButton(AirDropView::tr("Decline")));
                QObject::connect(&LocalSend::instance(), &LocalSend::offerGone, alert, &QDialog::reject);
                const bool yes = alert->run() == save;
                delete alert;
                answer(yes);
            });
        };
}

AirDropView::~AirDropView()
{
    LocalSend::instance().release(this);
}

void AirDropView::setPending(const QStringList &paths)
{
    m_pending = paths;
    update();
}

void AirDropView::showEvent(QShowEvent *)
{
    LocalSend::instance().hold(this);
}

void AirDropView::hideEvent(QHideEvent *)
{
    m_pending.clear();
    LocalSend::instance().release(this);
}

QPointF AirDropView::me() const
{
    return QPointF(width() / 2, height() - 78);
}

double AirDropView::firstRadius() const
{
    return qBound(175.0, qMin(width() / 2.0 - 92, height() - 60.0 - 176), 400.0);
}

// Up to five people on a circle, spread over 150 degrees; circleAnchorPointAtIndex:.
QPointF AirDropView::placeOf(int index, int count) const
{
    const int ring = index / 5, on = qMin(5, count - ring * 5), at = index % 5;
    double angle = 90;
    if (count > 1)
        angle = on <= 2 ? 15 + 50 * (on - at) : 15 + 150.0 * (on - 1 - at) / (on - 1);
    const double r = firstRadius() * (ring + 1);
    return me() + QPointF(r * qCos(qDegreesToRadians(angle)), -r * qSin(qDegreesToRadians(angle)));
}

QString AirDropView::personAt(const QPoint &at) const
{
    const auto &peers = LocalSend::instance().peers();
    for (int i = 0; i < peers.size(); ++i) {
        const QPointF p = placeOf(i, int(peers.size()));
        if (QRectF(p.x() - 50, p.y() - 40, 100, 100).contains(at))
            return peers[i].id;
    }
    return QString();
}

void AirDropView::paintPerson(QPainter &p, const QPointF &at, const QImage &picture, const QString &name, const QString &status,
                              double scale, double progress, bool lit)
{
    p.save();
    p.translate(at);
    p.scale(scale, scale);
    const QRectF r(-kPicture / 2.0, -kPicture / 2.0, kPicture, kPicture);
    QPainterPath round;
    round.addEllipse(r);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 40));
    p.drawEllipse(r.adjusted(-1, 0, 1, 3));
    p.save();
    p.setClipPath(round);
    if (!picture.isNull()) {
        const int side = qMin(picture.width(), picture.height());
        p.drawImage(r, picture, QRectF((picture.width() - side) / 2.0, (picture.height() - side) / 2.0, side, side));
    } else {
        QLinearGradient g(0, r.top(), 0, r.bottom());
        g.setColorAt(0, QColor(200, 206, 214));
        g.setColorAt(1, QColor(150, 158, 170));
        p.fillRect(r, g);
        p.setBrush(QColor(245, 246, 248));
        p.drawEllipse(QPointF(0, -7), 11, 13);
        p.drawEllipse(QPointF(0, 32), 24, 22);
    }
    p.restore();
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(lit ? QColor(56, 117, 215) : QColor(255, 255, 255), lit ? 4 : 3));
    p.drawEllipse(r);
    if (progress >= 0) {
        p.setPen(QPen(QColor(210, 214, 220), 5));
        p.drawEllipse(r.adjusted(-5, -5, 5, 5));
        p.setPen(QPen(QColor(56, 117, 215), 5));
        p.drawArc(r.adjusted(-5, -5, 5, 5), 90 * 16, -int(progress * 360 * 16));
    }
    p.restore();
    const FinderColors &c = Theme::c();
    p.setFont(Theme::font(12));
    p.setPen(c.listText);
    const QRectF line(at.x() - 70, at.y() + kPicture / 2.0 + 8, 140, 16);
    p.drawText(line, Qt::AlignCenter, p.fontMetrics().elidedText(name, Qt::ElideMiddle, 138));
    if (!status.isEmpty()) {
        QColor quiet = c.listText;
        quiet.setAlphaF(0.55);
        p.setFont(Theme::font(11));
        p.setPen(quiet);
        p.drawText(line.translated(0, 16), Qt::AlignCenter, status);
    }
}

void AirDropView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform, true);
    const FinderColors &c = Theme::c();
    p.fillRect(rect(), c.listBase);
    const LocalSend &net = LocalSend::instance();
    if (!net.trouble().isEmpty()) {
        p.setFont(Theme::font(13));
        p.setPen(c.listText);
        p.drawText(rect().adjusted(40, 0, -40, 0), Qt::AlignCenter | Qt::TextWordWrap, net.trouble());
        return;
    }
    // drawCircles: twenty, a third of the first radius apart, faint up close.
    const double step = firstRadius() / 3;
    for (int i = 1; i <= 20; ++i) {
        const double r = i * step;
        QColor line = c.dark ? QColor(255, 255, 255, 40) : QColor(0, 0, 0, 34);
        line.setAlphaF(line.alphaF() * qBound(0.0, (r - 34) / 34, 1.0));
        p.setPen(line);
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(me(), r, r);
    }
    const auto &peers = net.peers();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (int i = 0; i < peers.size(); ++i) {
        const double t = double(now - m_met.value(peers[i].id)) / kAppear;
        p.setOpacity(qBound(0.0, t * 2, 1.0));
        paintPerson(p, placeOf(i, int(peers.size())), QImage(), peers[i].name, peers[i].status, appearance(t), peers[i].progress,
                    m_over == peers[i].id);
    }
    p.setOpacity(1);
    paintPerson(p, me(), m_myPicture, myName(), QString(), 1, -1, false);
    if (!m_pending.isEmpty()) {
        const QString what = peers.isEmpty()
                                 ? (m_pending.size() == 1 ? tr("Other people nearby need to open AirDrop in the Finder in order to receive this file.")
                                                          : tr("Other people nearby need to open AirDrop in the Finder in order to receive these %1 files.")
                                                                .arg(m_pending.size()))
                                 : m_pending.size() == 1 ? tr("Click a person to send this file.") : tr("Click a person to send these %1 files.").arg(m_pending.size());
        p.setFont(Theme::font(12));
        p.setPen(c.listText);
        p.drawText(QRect(20, 14, width() - 40, 34), Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, what);
    }
}

void AirDropView::offer(const QString &person, QStringList paths)
{
    QString name;
    for (const LocalSend::Peer &p : LocalSend::instance().peers())
        if (p.id == person)
            name = p.name;
    if (paths.isEmpty() || name.isEmpty())
        return;
    const QString question = paths.size() == 1
                                 ? tr("Do you want to send “%1” to “%2”?").arg(FileUtil::displayName(QFileInfo(paths.first())), name)
                                 : tr("Do you want to send %1 items to “%2”?").arg(paths.size()).arg(name);
    if (Alerts::confirm(this, question, QString(), tr("Send"))) {
        m_pending.clear();
        LocalSend::instance().send(person, paths);
    }
}

void AirDropView::mousePressEvent(QMouseEvent *e)
{
    const QString person = personAt(e->pos());
    if (person.isEmpty() || e->button() != Qt::LeftButton)
        return;
    if (LocalSend::instance().busyWith(person)) {
        if (Alerts::confirm(this, tr("Do you want to stop sending?"), QString(), tr("Stop")))
            LocalSend::instance().cancelSending();
        return;
    }
    offer(person, m_pending);
}

void AirDropView::dragEnterEvent(QDragEnterEvent *e)
{
    if (!filesOf(e->mimeData()).isEmpty())
        e->acceptProposedAction();
}

void AirDropView::dragMoveEvent(QDragMoveEvent *e)
{
    const QString over = personAt(e->position().toPoint());
    if (over != m_over) {
        m_over = over;
        update();
    }
    e->setDropAction(Qt::CopyAction);
    e->setAccepted(!over.isEmpty());
}

void AirDropView::dragLeaveEvent(QDragLeaveEvent *)
{
    m_over.clear();
    update();
}

void AirDropView::dropEvent(QDropEvent *e)
{
    const QString person = personAt(e->position().toPoint());
    const QStringList paths = filesOf(e->mimeData());
    m_over.clear();
    update();
    e->setDropAction(Qt::CopyAction);
    e->accept();
    // After the drag has ended, for the question.
    QTimer::singleShot(0, this, [this, person, paths] { offer(person, paths); });
}
