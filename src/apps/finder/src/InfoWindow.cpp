// "NAME Info" as OS X 10.9.5 has it. The frames are those of Finder's
// InfoWindow nibs; docs/re/RE_SPEC_Finder.md says what was read from where.

#include "Dialogs.h"

#include "Chrome.h"
#include "FileOps.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "PaneControls.h"
#include "Panels.h"
#include "Theme.h"
#include "Views.h"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QHelpEvent>
#include <QImageReader>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QThreadPool>
#include <QTimer>

#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

using namespace PaneControls;

namespace {
constexpr int kClosed = 20;
constexpr int kLabels = 14; // where the longest name of a column starts
constexpr int kRight = 253; // where values end
constexpr int kLine = 14;
constexpr int kSmall = 11;

QString tr(const char *text)
{
    return QApplication::translate("Finder", text);
}

QColor lineColor()
{
    return Theme::dark() ? QColor(30, 30, 32) : QColor(0xa5, 0xa5, 0xa5);
}

QImage infoArt(const QString &name, const QPainter &p)
{
    const QString file = Theme::assetPath(QStringLiteral("finder/info/%1.png").arg(name));
    return file.isEmpty() ? QImage() : picture(file, p.device()->devicePixelRatioF());
}

// Whether the file system refuses every change of a file, as Finder's Locked does.
bool isLocked(const QString &path)
{
    const int fd = open(QFile::encodeName(path).constData(), O_RDONLY | O_NONBLOCK | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0)
        return false;
    int flags = 0;
    const bool locked = ioctl(fd, FS_IOC_GETFLAGS, &flags) == 0 && (flags & FS_IMMUTABLE_FL);
    close(fd);
    return locked;
}

bool hasAccessList(const QString &path)
{
    return getxattr(QFile::encodeName(path).constData(), "system.posix_acl_access", nullptr, 0) > 0;
}

// Runs a command without holding up the window; done() hears whether it worked.
void runCommand(QObject *owner, const QString &program, const QStringList &arguments, const std::function<void(bool, QString)> &done)
{
    auto *process = new QProcess(owner);
    QObject::connect(process, &QProcess::finished, owner, [process, done](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        done(status == QProcess::NormalExit && code == 0, QString::fromUtf8(process->readAllStandardOutput()));
    });
    QObject::connect(process, &QProcess::errorOccurred, owner, [process, done](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart)
            return;
        process->deleteLater();
        done(false, QString());
    });
    process->start(program, arguments);
}

void runAsRoot(QObject *owner, const QStringList &command, const std::function<void(bool)> &done)
{
    runCommand(owner, QStringLiteral("pkexec"), command, [done](bool worked, const QString &) { done(worked); });
}

// A name for the share of a folder that no other share has.
QString shareName(const QString &path)
{
    return QFileInfo(path).fileName().remove(QRegularExpression(QStringLiteral("[%<>*?|/\\\\+=;:\",]")));
}

// "Kind: Folder" and the lines below it: names up to one column, values from
// there on, as many lines as they need.
class Rows : public QWidget {
public:
    using QWidget::QWidget;
    std::function<void()> grown;

    QLabel *add(const QString &name, const QString &value)
    {
        auto *title = new Text(name, Theme::font(kSmall, Theme::mojave()), this);
        auto *text = new QLabel(this);
        text->setFont(Theme::font(kSmall));
        text->setTextFormat(Qt::RichText);
        text->setWordWrap(true);
        text->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->setStyleSheet(QStringLiteral("color:%1;background:transparent;").arg(ink(true).name()));
        m_rows.append({title, text});
        set(text, value);
        return text;
    }
    void set(QLabel *label, const QString &value)
    {
        label->setText(QStringLiteral("<p style=\"margin:0;line-height:%1px\">%2</p>").arg(kLine).arg(value.toHtmlEscaped()));
        layOut();
        if (grown)
            grown();
    }
    // Names end where the longest of them does, and the values follow.
    int valuesAt() const { return m_values; }

private:
    void layOut()
    {
        int widest = 0;
        for (const Row &row : m_rows)
            widest = qMax(widest, row.title->fontMetrics().horizontalAdvance(row.title->accessibleName()));
        m_values = kLabels + widest + 4;
        const int room = kRight - m_values;
        int y = 0;
        for (const Row &row : m_rows) {
            const int words = row.title->fontMetrics().horizontalAdvance(row.title->accessibleName());
            row.title->setGeometry(kLabels + widest - words, y, words + 4, kLine);
            const int high = qMax(kLine, qRound(row.value->heightForWidth(room) / double(kLine)) * kLine);
            // The line height puts its room above the letters.
            row.value->setGeometry(m_values, y - 1, room, high + 1);
            y += high;
        }
        setFixedSize(InfoDialog::ContentWidth, y);
    }
    struct Row {
        Text *title;
        QLabel *value;
    };
    QList<Row> m_rows;
    int m_values = kLabels;
};

// The square buttons under a table, and the one with the gear.
class SquareButton : public QAbstractButton {
public:
    enum What { Plus, Minus, Gear };
    SquareButton(What what, QWidget *parent)
        : QAbstractButton(parent)
        , m_what(what)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const bool dark = Theme::dark();
        const bool down = isDown();
        QLinearGradient face(0, 0, 0, height());
        face.setColorAt(0, down ? QColor(0xa8, 0xa8, 0xa8) : dark ? QColor(80, 80, 82) : QColor(0xfd, 0xfd, 0xfd));
        face.setColorAt(1, down ? QColor(0xb8, 0xb8, 0xb8) : dark ? QColor(64, 64, 66) : QColor(0xf2, 0xf2, 0xf2));
        p.fillRect(rect(), face);
        p.setPen(dark ? QColor(30, 30, 30) : isEnabled() ? QColor(0x95, 0x95, 0x95) : QColor(0xbe, 0xbe, 0xbe));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        QColor mark = dark ? QColor(225, 225, 225) : QColor(0x40, 0x40, 0x40);
        if (!isEnabled())
            mark.setAlphaF(0.45);
        if (m_what == Gear) {
            Glyph::paint(p, Glyph::Action, QRectF(3, height() / 2.0 - 8, 16, 16), mark);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(Qt::NoPen);
            p.setBrush(mark);
            const QPointF at(width() - 9, height() / 2.0);
            p.drawPolygon(QPolygonF({at + QPointF(-3.5, -2), at + QPointF(3.5, -2), at + QPointF(0, 3)}));
            return;
        }
        const int x = width() / 2, y = height() / 2;
        p.fillRect(QRect(x - 4, y - 1, 8, 2), mark);
        if (m_what == Plus)
            p.fillRect(QRect(x - 1, y - 4, 2, 8), mark);
    }

private:
    What m_what;
};

enum Privilege { ReadWrite, ReadOnly, WriteOnly, NoAccess };

Privilege privilegeOf(bool reads, bool writes)
{
    return reads && writes ? ReadWrite : reads ? ReadOnly : writes ? WriteOnly : NoAccess;
}

QString privilegeName(Privilege what)
{
    switch (what) {
    case ReadWrite: return tr("Read & Write");
    case ReadOnly: return tr("Read Only");
    case WriteOnly: return tr("Write Only (Drop Box)");
    case NoAccess: break;
    }
    return tr("No Access");
}

struct Who {
    QString name, art;
    QFile::Permission reads, writes, runs;
};

// Who may do what with the item. A click on a privilege offers the others.
class PrivilegeTable : public QWidget {
public:
    static constexpr int kHeader = 17, kRow = 16, kFirst = 114;
    PrivilegeTable(const QList<Who> &who, QWidget *parent)
        : QWidget(parent)
        , m_who(who)
    {
    }
    QFile::Permissions permissions;
    bool canChange = false;
    std::function<void(QFile::Permissions)> chosen;

protected:
    QRect privilegeRect(int row) const { return QRect(kFirst + 1, kHeader + 1 + row * kRow, width() - kFirst - 2, kRow); }
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const bool dark = Theme::dark();
        const QColor edge = dark ? QColor(20, 20, 20) : QColor(0xb3, 0xb3, 0xb3);
        p.fillRect(rect(), dark ? QColor(40, 40, 42) : Qt::white);
        for (int y = kHeader + 1 + kRow; y < height(); y += 2 * kRow)
            p.fillRect(QRect(1, y, width() - 2, kRow), dark ? QColor(50, 50, 52) : QColor(0xf3, 0xf6, 0xfa));
        QLinearGradient head(0, 1, 0, kHeader);
        head.setColorAt(0, dark ? QColor(70, 70, 72) : Qt::white);
        head.setColorAt(0.5, dark ? QColor(62, 62, 64) : QColor(0xf7, 0xf7, 0xf7));
        head.setColorAt(1, dark ? QColor(56, 56, 58) : QColor(0xef, 0xef, 0xef));
        p.fillRect(QRect(1, 1, width() - 2, kHeader - 1), head);
        p.fillRect(QRect(1, kHeader, width() - 2, 1), edge);
        p.fillRect(QRect(kFirst, 3, 1, height() - 3), edge);
        p.setPen(edge);
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.setFont(Theme::font(kSmall));
        p.setPen(ink(true));
        p.drawText(QRect(33, 1, kFirst - 33, kHeader - 1), Qt::AlignLeft | Qt::AlignVCenter, tr("Name"));
        p.drawText(QRect(kFirst + 15, 1, width() - kFirst - 15, kHeader - 1), Qt::AlignLeft | Qt::AlignVCenter, tr("Privilege"));
        for (int i = 0; i < m_who.size(); ++i) {
            const QRect right = privilegeRect(i);
            const QRect icon(11, right.y(), 16, 16);
            const QImage art = infoArt(m_who[i].art, p);
            if (!art.isNull())
                p.drawImage(icon, art);
            else
                FileUtil::themeIcon(i ? QStringLiteral("system-users") : QStringLiteral("avatar-default")).paint(&p, icon);
            p.setPen(ink(true));
            const QRect name(33, right.y(), kFirst - 35, kRow);
            p.drawText(name, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(m_who[i].name, Qt::ElideMiddle, name.width()));
            if (canChange) {
                p.save();
                p.setRenderHint(QPainter::Antialiasing, true);
                p.setPen(Qt::NoPen);
                p.setBrush(ink(true));
                const QPointF at(right.x() + 5, right.y() + kRow / 2.0);
                p.drawPolygon(QPolygonF({at + QPointF(-2.5, -1.5), at + QPointF(2.5, -1.5), at + QPointF(0, -5)}));
                p.drawPolygon(QPolygonF({at + QPointF(-2.5, 1.5), at + QPointF(2.5, 1.5), at + QPointF(0, 5)}));
                p.restore();
            }
            p.drawText(right.adjusted(13, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, privilegeName(current(i)));
        }
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        for (int i = 0; canChange && i < m_who.size(); ++i) {
            const QRect at = privilegeRect(i);
            if (!at.contains(e->pos()))
                continue;
            QMenu menu(this);
            QAction *now = nullptr;
            for (Privilege one : {ReadWrite, ReadOnly, WriteOnly, NoAccess}) {
                QAction *action = menu.addAction(privilegeName(one));
                action->setData(int(one));
                action->setCheckable(true);
                if (one == current(i)) {
                    action->setChecked(true);
                    now = action;
                }
            }
            menu.ensurePolished();
            const QPoint corner = mapToGlobal(at.topLeft()) - QPoint(8, now ? menu.actionGeometry(now).y() : 0);
            if (QAction *picked = menu.exec(corner, now))
                choose(i, Privilege(picked->data().toInt()));
            return;
        }
    }

private:
    Privilege current(int row) const { return privilegeOf(permissions & m_who[row].reads, permissions & m_who[row].writes); }
    void choose(int row, Privilege what)
    {
        const Who &who = m_who[row];
        const bool reads = what == ReadWrite || what == ReadOnly, writes = what == ReadWrite || what == WriteOnly;
        QFile::Permissions next = permissions;
        next.setFlag(who.reads, reads);
        next.setFlag(who.writes, writes);
        // Folders can only be entered by whom they let in; files keep what runs.
        if (folder)
            next.setFlag(who.runs, reads || writes);
        if (next != permissions && chosen)
            chosen(next);
    }
    QList<Who> m_who;

public:
    bool folder = false;
};

// The user's own bits again under the names Qt reads them by.
QString octal(QFile::Permissions p)
{
    int mode = 0;
    const QPair<QFile::Permission, int> bits[] = {{QFile::ReadOwner, 0400}, {QFile::WriteOwner, 0200}, {QFile::ExeOwner, 0100},
                                                  {QFile::ReadGroup, 040}, {QFile::WriteGroup, 020}, {QFile::ExeGroup, 010},
                                                  {QFile::ReadOther, 04}, {QFile::WriteOther, 02}, {QFile::ExeOther, 01}};
    for (const auto &bit : bits)
        if (p & bit.first)
            mode |= bit.second;
    return QString::number(mode, 8);
}

// Changes only what was shown: the sticky bit and its like stay as they are.
bool changePermissions(const QString &path, QFile::Permissions to)
{
    struct stat now;
    const QByteArray name = QFile::encodeName(path);
    if (stat(name.constData(), &now) != 0)
        return false;
    bool ok = false;
    const mode_t mode = octal(to).toUInt(&ok, 8);
    return ok && chmod(name.constData(), (now.st_mode & 07000) | mode) == 0;
}

QString sizeText(qint64 bytes, qint64 onDisk)
{
    const QString all = bytes == 0 ? tr("Zero bytes") : tr("%1 bytes").arg(QLocale().toString(bytes));
    return tr("%1 (%2 on disk)").arg(all, FileUtil::sizeString(onDisk));
}

QString smallSize(qint64 bytes)
{
    return bytes == 0 ? tr("Zero KB") : FileUtil::sizeString(bytes);
}

qint64 sizeOnDisk(const QString &path)
{
    struct stat is;
    return lstat(QFile::encodeName(path).constData(), &is) == 0 ? qint64(is.st_blocks) * 512 : 0;
}
}

class InfoDialog::Slice : public QWidget {
public:
    Slice(const QString &title, const QString &key, bool open, int height, InfoDialog *owner)
        : QWidget(owner->m_content)
        , inside(new QWidget(this))
        , m_title(title)
        , m_key(key)
        , m_open(open || title.isEmpty())
        , m_height(height)
        , m_owner(owner)
    {
        inside->setGeometry(0, m_title.isEmpty() ? 0 : kClosed, ContentWidth, height - (m_title.isEmpty() ? 1 : kClosed + 1));
        inside->setVisible(m_open);
        setAccessibleName(title);
        setFocusPolicy(Qt::NoFocus);
        // docs/re/RE_SPEC_Finder.md, "Get Info": only the slice's height moves.
        m_moving.setDuration(150);
        m_moving.setEasingCurve(QEasingCurve::InOutSine);
        connect(&m_moving, &QVariantAnimation::valueChanged, this, [this] { m_owner->fit(); });
        connect(&m_moving, &QVariantAnimation::finished, this, [this] {
            inside->setVisible(m_open);
            m_owner->fit();
        });
    }
    // The nib counts from the bottom of the slice, and so does this.
    template <typename W> W *put(W *w, int x, int y, int width, int height)
    {
        w->setGeometry(x, m_height - y - height - inside->y(), width, height);
        return w;
    }
    void setHeight(int height)
    {
        m_height = height;
        inside->resize(ContentWidth, height - inside->y() - 1);
        m_owner->fit();
    }
    int shownHeight() const
    {
        return m_moving.state() == QAbstractAnimation::Running ? m_moving.currentValue().toInt()
                                                               : m_open ? m_height : kClosed;
    }
    bool isOpen() const { return m_open; }
    std::function<void()> opened;
    QWidget *inside;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(QRect(0, height() - 1, width(), 1), lineColor());
        if (m_title.isEmpty())
            return;
        Glyph::paint(p, m_open ? Glyph::DisclosureOpen : Glyph::Disclosure, QRectF(5.5, 1.5, 16, 16),
                     Theme::dark() ? QColor(170, 170, 172) : m_pressed ? QColor(60, 60, 60) : QColor(112, 112, 112));
        p.setFont(Theme::font(kSmall, Theme::mojave()));
        p.setPen(ink(true));
        p.drawText(QRect(22, 2, width() - 22, 14), Qt::AlignLeft | Qt::AlignVCenter, m_title);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        m_pressed = !m_title.isEmpty() && e->pos().y() < kClosed;
        update();
    }
    void mouseReleaseEvent(QMouseEvent *e) override
    {
        const bool was = m_pressed;
        m_pressed = false;
        update();
        if (!was || e->pos().y() >= kClosed || !rect().contains(e->pos()))
            return;
        const int from = height();
        m_open = !m_open;
        QSettings().setValue(m_key, m_open);
        if (m_open) {
            inside->show();
            if (opened)
                opened();
        }
        m_moving.stop();
        m_moving.setStartValue(from);
        m_moving.setEndValue(m_open ? m_height : kClosed);
        m_moving.start();
    }

private:
    QString m_title, m_key;
    bool m_open, m_pressed = false;
    int m_height;
    QVariantAnimation m_moving;
    InfoDialog *m_owner;
};

InfoDialog::InfoDialog(const QString &path, QWidget *parent)
    : MacDialog(parent)
    , m_path(path)
    , m_scroll(new QScrollArea(body()))
    , m_content(new QWidget)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setLightsEnabled(true, true, true);
    // While the window is still higher than its contents they stay at the top.
    layout()->setAlignment(body(), Qt::AlignTop);
    setWindowModality(Qt::NonModal);
    const QFileInfo fi(path);
    setWindowTitle(tr("%1 Info").arg(FileUtil::displayName(fi)));
    setTitleIcon(FileUtil::icon(fi));
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_content->setAutoFillBackground(false);
    m_scroll->setWidget(m_content);
    m_content->setAutoFillBackground(false);
    ViewKit::styleScrollBars(m_scroll);

    // The places Finder itself keeps have no name, tags or comments to change.
    const bool fixed = QDir::cleanPath(path) == QDir::cleanPath(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)) ||
        fi.isRoot();
    addHeader(!fixed);
    addGeneral();
    addMoreInfo();
    if (!fixed) {
        addName();
        addComments();
    }
    if (!fi.isDir())
        addOpenWith();
    addPreview();
    addPermissions();
    fit();
    body()->setFocusPolicy(Qt::ClickFocus);
    QTimer::singleShot(0, body(), [this] { body()->setFocus(); });
    if (fi.isDir())
        countFolder();
}

InfoDialog::Slice *InfoDialog::addSlice(const QString &title, const QString &key, bool openByDefault, int height)
{
    const QString at = QStringLiteral("Info/") + key;
    auto *slice = new Slice(title, at, QSettings().value(at, openByDefault).toBool(), height, this);
    m_slices.append(slice);
    return slice;
}

void InfoDialog::fit()
{
    int y = 0;
    for (Slice *slice : std::as_const(m_slices)) {
        slice->setGeometry(0, y, ContentWidth, slice->shownHeight());
        slice->setVisible(true);
        y += slice->shownHeight();
    }
    // The last line would lie on the window's edge.
    y = qMax(0, y - 1);
    m_content->setFixedSize(ContentWidth, y);
    const QScreen *on = screen();
    const int room = on ? on->availableGeometry().height() - titleHeight() - 100 : y;
    const int high = qMin(y, qMax(200, room));
    m_scroll->setGeometry(0, 0, ContentWidth, high);
    body()->setFixedSize(ContentWidth, high);
    const QMargins m = layout()->contentsMargins();
    setFixedSize(ContentWidth + m.left() + m.right(), high + m.top() + m.bottom());
}

void InfoDialog::addHeader(bool withTags)
{
    const QFileInfo fi(m_path);
    const int height = withTags ? 94 : 52, right = withTags ? 1 : 0, up = withTags ? 42 : 0;
    Slice *slice = addSlice(QString(), QString(), true, height);
    QWidget *in = slice->inside;
    auto *icon = slice->put(new QLabel(in), 10 + right, 9 + up, 32, 32);
    icon->setPixmap(FileUtil::icon(fi).pixmap(QSize(32, 32), devicePixelRatioF()));
    auto *size = new Text(fi.isDir() ? QStringLiteral("--") : smallSize(fi.size()), Theme::font(13), in);
    auto *name = new Text(QString(), Theme::font(13, true), in);
    auto place = [this, slice, size, name, right, up] {
        const int wide = size->fontMetrics().horizontalAdvance(size->accessibleName());
        slice->put(size, 256 + right - wide, 26 + up, wide + 2, 17);
        const int room = 256 - 8 - wide - 48;
        slice->put(name, 48 + right, 26 + up, room, 17);
        name->setText(name->fontMetrics().elidedText(FileUtil::displayName(QFileInfo(m_path)), Qt::ElideMiddle, room));
    };
    place();
    m_counted = [size, place](qint64 bytes, qint64, int) {
        size->setText(smallSize(bytes));
        place();
    };
    auto *modified = new Text(tr("Modified: %1").arg(FileUtil::dateString(fi.lastModified())), Theme::font(kSmall), in);
    modified->setColor(Theme::dark() ? QColor(170, 170, 172) : QColor(0x55, 0x55, 0x55));
    slice->put(modified, 48 + right, 9 + up, 208, 14);
    if (!withTags)
        return;
    auto *tags = slice->put(new TagField(in), 4, 5, 257, 37);
    tags->edit()->setPlaceholderText(tr("Add Tags…"));
    tags->setTags(FileUtil::tags(m_path));
    auto keep = [this, tags] {
        if (FileUtil::tags(m_path) != tags->tags())
            FileUtil::setTags(m_path, tags->tags());
    };
    connect(tags, &TagField::changed, this, keep);
    connect(tags->edit(), &QLineEdit::editingFinished, this, keep);
}

void InfoDialog::addGeneral()
{
    const QFileInfo fi(m_path);
    const bool isDir = fi.isDir();
    Slice *slice = addSlice(tr("General:"), QStringLiteral("General"), true, 100);
    auto *rows = new Rows(slice->inside);
    rows->move(0, 4);
    rows->add(tr("Kind:"), FileUtil::kind(fi));
    const QStorageInfo volume(m_path);
    const bool isVolume = isDir && volume.isValid() && QDir::cleanPath(volume.rootPath()) == QDir::cleanPath(fi.absoluteFilePath());
    if (!isVolume) {
        QLabel *size = rows->add(tr("Size:"), isDir ? QStringLiteral("--") : sizeText(fi.size(), sizeOnDisk(m_path)));
        m_counted = [before = m_counted, rows, size](qint64 bytes, qint64 onDisk, int items) {
            before(bytes, onDisk, items);
            rows->set(size, (items == 1 ? tr("%1 for 1 item") : tr("%1 for %2 items").arg(QStringLiteral("%1"), QLocale().toString(items)))
                                .arg(sizeText(bytes, onDisk)));
        };
    }
    if (!fi.isRoot())
        rows->add(tr("Where:"), fi.absolutePath());
    const QDateTime born = fi.birthTime().isValid() ? fi.birthTime() : fi.metadataChangeTime();
    rows->add(tr("Created:"), FileUtil::dateString(born));
    rows->add(tr("Modified:"), FileUtil::dateString(fi.lastModified()));
    if (isVolume) {
        rows->add(tr("Format:"), QString::fromUtf8(volume.fileSystemType()));
        rows->add(tr("Capacity:"), FileUtil::sizeString(volume.bytesTotal()));
        rows->add(tr("Available:"), FileUtil::sizeString(volume.bytesAvailable()));
        rows->add(tr("Used:"), tr("%1 bytes (%2 on disk)")
                                   .arg(QLocale().toString(volume.bytesTotal() - volume.bytesFree()),
                                        FileUtil::sizeString(volume.bytesTotal() - volume.bytesFree())));
    }
    QLabel *original = fi.isSymLink() ? rows->add(tr("Original:"), fi.symLinkTarget()) : nullptr;

    AquaButton *other = nullptr;
    if (original) {
        other = new AquaButton(tr("Select New Original…"), slice->inside);
        other->setFont(Theme::font(kSmall));
        connect(other, &QPushButton::clicked, this, [this, rows, original] {
            const QString target = FilePanel::getOpenFileName(this, tr("Select New Original…"), QFileInfo(m_path).symLinkTarget());
            if (target.isEmpty())
                return;
            // The new link takes the old one's place in one step.
            const QString beside = m_path + QStringLiteral(".new");
            if (!QFile::link(target, beside) ||
                ::rename(QFile::encodeName(beside).constData(), QFile::encodeName(m_path).constData()) != 0) {
                QFile::remove(beside);
                Alerts::warning(this, tr("The original couldn’t be changed."));
                return;
            }
            rows->set(original, target);
        });
    }

    const bool mine = fi.ownerId() == getuid();
    CheckBox *shared = nullptr;
    if (isDir && !isVolume && !QStandardPaths::findExecutable(QStringLiteral("net")).isEmpty()) {
        shared = new CheckBox(tr("Shared folder"), true, slice->inside);
        shared->setEnabled(false);
        // "net usershare info" has one [NAME] with its path= for every share.
        runCommand(this, QStringLiteral("net"), {QStringLiteral("usershare"), QStringLiteral("info")}, [this, shared, mine](bool worked, const QString &all) {
            if (!worked || !mine)
                return;
            QString name, found;
            for (const QString &line : all.split(QLatin1Char('\n'))) {
                if (line.startsWith(QLatin1Char('[')))
                    name = line.mid(1, line.lastIndexOf(QLatin1Char(']')) - 1);
                else if (line.startsWith(QStringLiteral("path=")) && QDir::cleanPath(line.mid(5)) == QDir::cleanPath(m_path))
                    found = name;
            }
            shared->setChecked(!found.isEmpty());
            shared->setProperty("share", found);
            shared->setEnabled(true);
            connect(shared, &QAbstractButton::clicked, this, [this, shared](bool on) {
                const QString share = on ? shareName(m_path) : shared->property("share").toString();
                const QStringList command = on ? QStringList{QStringLiteral("usershare"), QStringLiteral("add"), share, m_path}
                                               : QStringList{QStringLiteral("usershare"), QStringLiteral("delete"), share};
                shared->setEnabled(false);
                runCommand(this, QStringLiteral("net"), command, [this, shared, on, share](bool done, const QString &) {
                    shared->setEnabled(true);
                    shared->setProperty("share", on && done ? share : QString());
                    if (done)
                        return;
                    shared->setProperty("share", on ? QString() : share);
                    shared->setChecked(!on);
                    Alerts::warning(this, tr("The sharing of this folder couldn’t be changed."));
                });
            });
        });
    }
    CheckBox *locked = new CheckBox(tr("Locked"), true, slice->inside);
    locked->setChecked(isLocked(m_path));
    locked->setEnabled(mine && !isVolume && !fi.isSymLink());
    connect(locked, &QAbstractButton::clicked, this, [this, locked](bool on) {
        locked->setEnabled(false);
        runAsRoot(this, {QStringLiteral("chattr"), on ? QStringLiteral("+i") : QStringLiteral("-i"), QStringLiteral("--"), m_path}, [this, locked](bool) {
            locked->setEnabled(true);
            locked->setChecked(isLocked(m_path));
        });
    });

    auto place = [slice, rows, other, shared, locked] {
        int y = rows->y() + rows->height();
        if (other) {
            other->setGeometry(62, y + 2, 141, 24);
            y += 28;
        }
        for (CheckBox *box : {shared, locked})
            if (box) {
                box->setGeometry(rows->valuesAt() - 20, y, 160, 18);
                y += 18;
            }
        slice->setHeight(kClosed + y + 7 + 1);
    };
    rows->grown = place;
    place();
}

void InfoDialog::addMoreInfo()
{
    const QFileInfo fi(m_path);
    Slice *slice = addSlice(tr("More Info:"), QStringLiteral("More Info"), false, 47);
    auto *rows = new Rows(slice->inside);
    rows->move(0, 4);
    bool any = false;
    auto add = [rows, &any](const QString &name, const QString &value) {
        rows->add(name, value);
        any = true;
    };
    if (FileUtil::isImage(m_path)) {
        const QSize size = QImageReader(m_path).size();
        if (size.isValid())
            add(tr("Dimensions:"), QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()));
    }
    if (FileUtil::isDesktopFile(m_path))
        add(tr("Runs:"), FileUtil::desktopEntry(m_path).exec);
    if (!fi.isDir())
        add(tr("Last opened:"), FileUtil::dateString(fi.lastRead()));
    if (!any) {
        auto *nothing = new Text(QStringLiteral("--"), Theme::font(kSmall), slice->inside);
        nothing->setGeometry(14, 4, 30, kLine);
    }
    slice->setHeight(kClosed + 4 + qMax(kLine, rows->height()) + 9);
}

void InfoDialog::addName()
{
    const QFileInfo fi(m_path);
    Slice *slice = addSlice(tr("Name & Extension:"), QStringLiteral("Name & Extension"), false, 77);
    m_name = slice->put(new QLineEdit(fi.fileName(), slice->inside), 12, 31, 241, 22);
    m_name->setFont(Theme::font(13));
    m_name->setStyleSheet(Alerts::fieldStyle());
    connect(m_name, &QLineEdit::editingFinished, this, &InfoDialog::rename);
    auto *hide = slice->put(new CheckBox(tr("Hide extension"), true, slice->inside), 13, 7, 114, 18);
    hide->setEnabled(fi.isFile() && !fi.suffix().isEmpty() && !fi.completeBaseName().isEmpty());
    hide->setChecked(FileUtil::hidesExtension(fi));
    connect(hide, &QAbstractButton::toggled, this, [this](bool on) {
        FileUtil::setHidesExtension(m_path, on);
        PrefsNotifier::instance().notify();
    });
}

void InfoDialog::addComments()
{
    Slice *slice = addSlice(tr("Comments:"), QStringLiteral("Comments"), false, 75);
    auto *text = slice->put(new QPlainTextEdit(FileUtil::comment(m_path), slice->inside), 4, 5, 257, 46);
    text->setFont(Theme::font(kSmall));
    text->setStyleSheet(Alerts::fieldStyle().replace(QStringLiteral("QLineEdit"), QStringLiteral("QPlainTextEdit")));
    connect(text, &QPlainTextEdit::textChanged, this, [this, text] { FileUtil::setComment(m_path, text->toPlainText()); });
}

void InfoDialog::addOpenWith()
{
    Slice *slice = addSlice(tr("Open with:"), QStringLiteral("Open with"), false, 108);
    auto *programs = slice->put(new Popup(slice->inside), 12, 63, 241, 22);
    programs->setFont(Theme::font(kSmall));
    programs->setEnabled(false);
    auto *hint = new Text(tr("Use this application to open all documents like this one."), Theme::font(kSmall), slice->inside);
    slice->put(hint, 14, 34, 237, 28);
    auto *all = slice->put(new AquaButton(tr("Change All…"), slice->inside), 10, 4, 95, 24);
    all->setFont(Theme::font(kSmall));
    all->setEnabled(false);
    // Asking the system for a file's programs takes a moment, so only once
    // somebody looks at them.
    auto fill = [this, programs, all] {
        if (programs->property("asked").toBool())
            return;
        programs->setProperty("asked", true);
        runCommand(this, QStringLiteral("xdg-mime"), {QStringLiteral("query"), QStringLiteral("default"), FileUtil::mimeName(QFileInfo(m_path))},
                   [this, programs, all](bool, const QString &answer) {
                       const QString usual = answer.trimmed();
                       QVector<AquaPopup::Item> items;
                       int current = 0;
                       for (const FileUtil::App &app : FileUtil::appsFor(m_path)) {
                           const bool isUsual = QFileInfo(app.desktopPath).fileName() == usual;
                           if (isUsual)
                               current = items.size();
                           items.append({app.icon, isUsual ? tr("%1 (default)").arg(app.name) : app.name, app.desktopPath});
                       }
                       programs->setItems(items, items.isEmpty() ? -1 : current);
                       programs->setEnabled(!items.isEmpty());
                       all->setEnabled(!items.isEmpty());
                   });
    };
    slice->opened = fill;
    if (slice->isOpen())
        fill();
    connect(all, &QPushButton::clicked, this, [this, programs] {
        const QString program = programs->currentData().toString();
        if (program.isEmpty() ||
            !Alerts::confirm(this, tr("Are you sure you want to change all similar documents to open with the application “%1”?")
                                       .arg(FileUtil::desktopEntry(program).name),
                             tr("This change will apply to all %1 documents.").arg(FileUtil::kind(QFileInfo(m_path))), tr("Continue")))
            return;
        FileUtil::setDefaultApp(program, m_path);
    });
}

void InfoDialog::addPreview()
{
    Slice *slice = addSlice(tr("Preview:"), QStringLiteral("Preview"), true, 161);
    auto *shown = slice->put(new QLabel(slice->inside), 15, 9, 235, 128);
    shown->setAlignment(Qt::AlignCenter);
    auto fill = [this, shown] {
        const qreal density = devicePixelRatioF();
        QImage image;
        if (FileUtil::isImage(m_path)) {
            QImageReader reader(m_path);
            reader.setAutoTransform(true);
            image = reader.read();
        }
        if (image.isNull()) {
            shown->setPixmap(FileUtil::icon(QFileInfo(m_path)).pixmap(QSize(128, 128), density));
            return;
        }
        const QSize room = (QSizeF(shown->size()) * density).toSize();
        if (image.width() > room.width() || image.height() > room.height())
            image = image.scaled(room, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        image.setDevicePixelRatio(density);
        shown->setPixmap(QPixmap::fromImage(image));
    };
    slice->opened = fill;
    if (slice->isOpen())
        fill();
}

void InfoDialog::addPermissions()
{
    const QFileInfo fi(m_path);
    const bool isDir = fi.isDir(), mine = fi.ownerId() == getuid() || getuid() == 0;
    // The line about ignoring who owns a volume's files is left out with its room.
    constexpr int kIgnore = 22;
    Slice *slice = addSlice(tr("Sharing & Permissions:"), QStringLiteral("Sharing & Permissions"), false, 209 - kIgnore);
    QWidget *in = slice->inside;
    auto *summary = slice->put(new Text(QString(), Theme::font(kSmall), in), 17, 171 - kIgnore, 233, 14);

    const bool me = fi.ownerId() == getuid();
    const QList<Who> who = {{fi.owner() + (me ? tr(" (Me)") : QString()), QStringLiteral("user"), QFile::ReadOwner, QFile::WriteOwner, QFile::ExeOwner},
                            {fi.group(), QStringLiteral("group"), QFile::ReadGroup, QFile::WriteGroup, QFile::ExeGroup},
                            {tr("everyone"), QStringLiteral("everyone"), QFile::ReadOther, QFile::WriteOther, QFile::ExeOther}};
    auto *table = slice->put(new PrivilegeTable(who, in), 15, 50 - kIgnore, 235, 113);
    constexpr QFile::Permissions kShown = QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner | QFile::ReadGroup | QFile::WriteGroup |
        QFile::ExeGroup | QFile::ReadOther | QFile::WriteOther | QFile::ExeOther;
    table->permissions = fi.permissions() & kShown;
    table->canChange = mine;
    table->folder = isDir;
    const QFile::Permissions first = table->permissions;

    auto *plus = slice->put(new SquareButton(SquareButton::Plus, in), 15, 30 - kIgnore, 18, 17);
    auto *minus = slice->put(new SquareButton(SquareButton::Minus, in), 32, 30 - kIgnore, 18, 17);
    plus->setEnabled(false);
    minus->setEnabled(false);
    auto *gear = slice->put(new SquareButton(SquareButton::Gear, in), 58, 30 - kIgnore, 33, 17);

    class Lock : public QAbstractButton {
    public:
        using QAbstractButton::QAbstractButton;

    protected:
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            const QImage art = infoArt(isChecked() ? QStringLiteral("lock-open") : QStringLiteral("lock-closed"), p);
            const QRect at(1, 1, 16, 16);
            if (!art.isNull())
                p.drawImage(at, art);
            else
                FileUtil::themeIcon(isChecked() ? QStringLiteral("changes-allow") : QStringLiteral("changes-prevent")).paint(&p, at);
        }
        void nextCheckState() override {}
    };
    auto *lock = slice->put(new Lock(in), 232, 31 - kIgnore, 18, 18);
    lock->setCheckable(true);
    lock->setAccessibleName(tr("Click the lock to make changes."));
    lock->setToolTip(lock->accessibleName());

    auto describe = [this, summary, table] {
        const QFileInfo now(m_path);
        summary->setText(hasAccessList(m_path)                      ? tr("You have custom access")
                             : now.isReadable() && now.isWritable() ? tr("You can read and write")
                             : now.isReadable()                     ? tr("You can only read")
                             : now.isWritable()                     ? tr("You can only write (Drop Box)")
                                                                    : tr("You have no access"));
        table->update();
    };
    describe();
    auto change = [this, table, describe, mine](QFile::Permissions to) {
        auto show = [this, table, describe](bool worked) {
            table->permissions = QFileInfo(m_path).permissions() & kShown;
            describe();
            if (!worked)
                Alerts::warning(this, tr("The permissions couldn’t be changed."));
        };
        if (mine)
            show(changePermissions(m_path, to));
        else
            runAsRoot(this, {QStringLiteral("chmod"), QStringLiteral("--"), octal(to), m_path}, show);
    };
    table->chosen = change;

    connect(lock, &QAbstractButton::clicked, this, [this, lock, table, mine] {
        if (lock->isChecked()) {
            lock->setChecked(false);
            table->canChange = mine;
            table->update();
            return;
        }
        lock->setEnabled(false);
        runAsRoot(this, {QStringLiteral("true")}, [lock, table](bool allowed) {
            lock->setEnabled(true);
            lock->setChecked(allowed);
            table->canChange = table->canChange || allowed;
            table->update();
        });
    });

    connect(gear, &QAbstractButton::pressed, this, [this, gear, lock, table, change, first, isDir] {
        QMenu menu(gear);
        QAction *enclosed = isDir ? menu.addAction(tr("Apply to enclosed items…")) : nullptr;
        if (enclosed)
            enclosed->setEnabled(lock->isChecked());
        QAction *revert = menu.addAction(tr("Revert changes"));
        revert->setEnabled(table->canChange && table->permissions != first);
        QAction *chosen = menu.exec(gear->mapToGlobal(QPoint(0, gear->height())));
        gear->setDown(false);
        if (!chosen)
            return;
        if (chosen == revert) {
            change(first);
            return;
        }
        if (!Alerts::confirm(this, tr("Are you sure you want to apply the selected owner, group, and permissions to all the enclosed items?"),
                             tr("You can’t undo this."), tr("OK"), true))
            return;
        // Read and write as shown; what may be entered or run stays so.
        const QString mode = [table] {
            QStringList parts;
            const std::pair<char, std::pair<QFile::Permission, QFile::Permission>> who[] = {
                {'u', {QFile::ReadOwner, QFile::WriteOwner}}, {'g', {QFile::ReadGroup, QFile::WriteGroup}}, {'o', {QFile::ReadOther, QFile::WriteOther}}};
            for (const auto &one : who) {
                const bool reads = table->permissions & one.second.first, writes = table->permissions & one.second.second;
                parts << QLatin1Char(one.first) + QStringLiteral("=") + (reads ? QStringLiteral("r") : QString()) +
                        (writes ? QStringLiteral("w") : QString()) + (reads || writes ? QStringLiteral("X") : QString());
            }
            return parts.join(QLatin1Char(','));
        }();
        const QStringList command = {QStringLiteral("-R"), QStringLiteral("--"), mode, m_path};
        auto done = [this](bool worked) {
            if (!worked)
                Alerts::warning(this, tr("Some of the enclosed items couldn’t be changed."));
        };
        if (QFileInfo(m_path).ownerId() == getuid())
            runCommand(this, QStringLiteral("chmod"), command, [done](bool worked, const QString &) { done(worked); });
        else
            runAsRoot(this, QStringList{QStringLiteral("chmod")} + command, done);
    });
}

void InfoDialog::countFolder()
{
    QPointer<InfoDialog> self(this);
    QThreadPool::globalInstance()->start([self, path = m_path] {
        qint64 bytes = 0, onDisk = 0;
        int items = 0;
        QDirIterator it(path, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDirIterator::Subdirectories);
        while (self && it.hasNext()) {
            const QString one = it.next();
            struct stat is;
            if (lstat(QFile::encodeName(one).constData(), &is) == 0 && S_ISREG(is.st_mode)) {
                bytes += is.st_size;
                onDisk += qint64(is.st_blocks) * 512;
            }
            ++items;
        }
        QMetaObject::invokeMethod(qApp, [self, bytes, onDisk, items] {
            if (self && self->m_counted)
                self->m_counted(bytes, onDisk, items);
        }, Qt::QueuedConnection);
    });
}

void InfoDialog::rename()
{
    const QFileInfo fi(m_path);
    QString name = m_name->text().trimmed();
    if (name.isEmpty() || name == fi.fileName())
        return;
    if (name.contains(QLatin1Char('/'))) {
        m_name->setText(fi.fileName());
        return;
    }
    if (FileOps::renameChangesExtension(fi, name)) {
        // The question takes the focus, which would end this field's editing again.
        const QSignalBlocker quiet(m_name);
        name = FileOps::askAboutExtension(this, fi, name);
        m_name->setText(name);
        if (name == fi.fileName())
            return;
    }
    const QString dest = QDir(fi.absolutePath()).filePath(name);
    if (QFileInfo::exists(dest) || !QDir().rename(m_path, dest)) {
        Alerts::warning(this, tr("The name “%1” is already taken or can’t be used.").arg(name));
        m_name->setText(fi.fileName());
        return;
    }
    FileOps::recordRename(m_path, dest);
    m_path = dest;
    setWindowTitle(tr("%1 Info").arg(FileUtil::displayName(QFileInfo(dest))));
}
