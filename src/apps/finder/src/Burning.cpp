#include "Burning.h"

#include "Alert.h"
#include "FileOps.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Panels.h"
#include "Theme.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#include <memory>

namespace {
QString words(const char *text)
{
    return QApplication::translate("Burning", text);
}

// The first drive the kernel says can write discs.
QString writer()
{
    QFile f(QStringLiteral("/proc/sys/dev/cdrom/info"));
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    QStringList names;
    QVector<bool> writes;
    const QStringList lines = QString::fromLatin1(f.readAll()).split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QStringList cells = line.mid(line.indexOf(QLatin1Char(':')) + 1).simplified().split(QLatin1Char(' '));
        if (line.startsWith(QLatin1String("drive name:"))) {
            names = cells;
            writes.fill(false, names.size());
        } else if (line.startsWith(QLatin1String("Can write CD-R")) || line.startsWith(QLatin1String("Can write DVD-R:"))) {
            for (int i = 0; i < qMin(cells.size(), writes.size()); ++i)
                writes[i] = writes[i] || cells[i] == QLatin1String("1");
        }
    }
    const int at = int(writes.indexOf(true));
    return at < 0 ? QString() : QStringLiteral("/dev/") + names[at];
}

struct Contents {
    qint64 bytes = 0;
    int files = 0;
    QStringList missing; // aliases whose original is gone
};

Contents measure(const QStringList &paths)
{
    Contents all;
    auto add = [&all](const QFileInfo &fi) {
        if (fi.isSymLink() && !fi.exists()) {
            all.missing << fi.fileName();
        } else if (fi.isFile()) {
            ++all.files;
            all.bytes += (fi.size() + 2047) / 2048 * 2048;
        }
    };
    for (const QString &path : paths) {
        const QFileInfo fi(path);
        add(fi);
        if (!fi.isDir())
            continue;
        QDirIterator it(path, QDir::AllEntries | QDir::System | QDir::Hidden | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
        while (it.hasNext()) {
            it.next();
            add(it.fileInfo());
        }
    }
    return all;
}

class Bar : public QWidget {
public:
    using QWidget::QWidget;
    void setValue(double value) // below 0: not known yet
    {
        m_value = value;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QLinearGradient track(0, 0, 0, height());
        track.setColorAt(0, QColor(205, 205, 205));
        track.setColorAt(1, QColor(245, 245, 245));
        p.setPen(QColor(140, 140, 140));
        p.setBrush(track);
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
        if (m_value <= 0)
            return;
        QLinearGradient fill(0, 0, 0, height());
        fill.setColorAt(0, QColor(158, 201, 246));
        fill.setColorAt(0.5, QColor(88, 160, 236));
        fill.setColorAt(1, QColor(140, 205, 250));
        p.setClipRect(QRectF(0, 0, width() * qMin(1.0, m_value), height()));
        p.setPen(QColor(60, 110, 190));
        p.setBrush(fill);
        p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
    }

private:
    double m_value = -1;
};

// One disc: waits for a blank one (PBFNewMediaWindow.nib), asks (Burn.nib),
// and burns it.
class BurnDialog : public MacDialog {
public:
    BurnDialog(QWidget *window, const QStringList &items, const QString &name, const Contents &contents, const QString &drive)
        : MacDialog(window)
        , m_items(items)
        , m_name(name)
        , m_contents(contents)
        , m_drive(drive)
    {
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle(words("Burn Disc"));
        setWindowModality(Qt::WindowModal);
        setLightsEnabled(false, false, false);
        waitForDisc();
        connect(&m_poll, &QTimer::timeout, this, [this] { look(); });
        m_poll.start(2500);
        look();
    }
    ~BurnDialog() override
    {
        if (m_process) {
            m_process->disconnect();
            m_process->terminate();
            m_process->waitForFinished(3000);
        }
    }

protected:
    void keyPressEvent(QKeyEvent *e) override
    {
        if (e->key() == Qt::Key_Escape)
            cancel();
        else if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && m_go)
            m_go->click();
    }
    void closeEvent(QCloseEvent *e) override
    {
        if (!m_burning)
            return MacDialog::closeEvent(e);
        e->ignore();
        cancel();
    }

private:
    // A page of the size and with the frames its nib gives it, counted from
    // the bottom.
    void page(int width, int height)
    {
        delete m_page;
        m_go = nullptr;
        m_bar = nullptr;
        m_status = nullptr;
        m_field = nullptr;
        m_speed = nullptr;
        m_page = new QWidget(body());
        m_page->setFixedSize(width, height);
        m_height = height;
        body()->setFixedSize(width, height);
        adjustSize();
        auto *icon = new QLabel(m_page);
        icon->setPixmap(FileUtil::themeIcon(QStringLiteral("media-optical-recordable"), QStringLiteral("media-optical")).pixmap(64, 64));
        icon->setGeometry(17, height - 193 - 64 > 0 ? height - 193 - 64 : 17, 64, 64);
    }
    QLabel *text(const QString &s, int x, int y, int w, int h, int px, bool bold = false, Qt::Alignment align = Qt::AlignLeft | Qt::AlignTop)
    {
        auto *l = new QLabel(s, m_page);
        l->setTextFormat(Qt::PlainText);
        l->setStyleSheet(Alerts::textStyle());
        l->setWordWrap(h > 20);
        l->setFont(Theme::font(px, bold));
        l->setAlignment(align);
        l->setGeometry(x, m_height - y - h, w, h);
        return l;
    }
    AquaButton *button(const QString &s, int x, int y, int w)
    {
        auto *b = new AquaButton(s, m_page);
        b->setFont(Theme::font(13));
        b->setAutoDefault(false);
        b->setGeometry(x, m_height - y - 28, w, 24);
        return b;
    }

    void waitForDisc()
    {
        page(464, 134);
        text(words("To begin, insert a blank disc."), 96, 97, 350, 17, 13, true);
        m_status = text(words("This disc will be burned with the contents of “%1”. You need a disc with a capacity of at least %2.")
                            .arg(m_name, FileUtil::sizeString(m_contents.bytes)),
                        96, 55, 350, 34, 11);
        connect(button(words("Cancel"), 368, 12, 82), &QPushButton::clicked, this, [this] { cancel(); });
        m_page->show();
    }

    void look()
    {
        if (m_process)
            return;
        run({QStringLiteral("-toc"), QStringLiteral("-list_speeds")}, [this](int, const QString &out) {
            // Only an empty disc: nothing on one is ever written over.
            const bool blank = out.contains(QRegularExpression(QStringLiteral("Media status : is blank")));
            if (blank == m_ready) {
                if (!blank)
                    explain(out);
                return;
            }
            m_ready = blank;
            if (blank)
                ask(out);
            else
                waitForDisc();
        });
    }

    void explain(const QString &out)
    {
        if (!m_status || !out.contains(QLatin1String("Media status :")) || out.contains(QLatin1String("is not present")))
            return;
        m_status->setText(words("“%1” can’t be burned because the disc already contains information.").arg(m_name));
    }

    void ask(const QString &out)
    {
        const QRegularExpressionMatch room =
            QRegularExpression(QStringLiteral("Media blocks : *\\d+ readable , *(\\d+) writable")).match(out);
        const qint64 capacity = room.hasMatch() ? room.captured(1).toLongLong() * 2048 : -1;
        if (capacity >= 0 && capacity < m_contents.bytes) {
            m_ready = false;
            if (m_status)
                m_status->setText(words("You can’t burn the disc because there isn’t enough room on the disc. Remove at least %1 from the "
                                        "items to be burned, and then try to burn the disc.")
                                      .arg(FileUtil::sizeString(m_contents.bytes - capacity)));
            return;
        }
        page(488, 274);
        text(words("Are you sure you want to burn the contents of “%1” to a disc?").arg(m_name), 96, 199, 375, 55, 13, true);
        text(words("You can use this disc on any Mac or Windows computer. To eject the disc without burning it, click Eject."), 96, 163,
             375, 28, 11);
        text(words("Disc Name:"), 60, 126, 120, 17, 13, false, Qt::AlignRight | Qt::AlignTop);
        m_field = new QLineEdit(m_name.left(32), m_page);
        m_field->setMaxLength(32);
        m_field->setFont(Theme::font(13));
        m_field->setStyleSheet(Alerts::fieldStyle());
        m_field->setGeometry(186, m_height - 124 - 22, 217, 22);
        text(words("Burn Speed:"), 60, 95, 120, 17, 13, false, Qt::AlignRight | Qt::AlignTop);
        m_speed = new AquaPopup(m_page);
        m_speed->setFont(Theme::font(13));
        QVector<AquaPopup::Item> speeds = {{QIcon(), words("Maximum Possible"), QString()}};
        auto lines = QRegularExpression(QStringLiteral("Write speed *: *(\\d+)k *, *([\\d.]+x)")).globalMatch(out);
        while (lines.hasNext()) {
            const auto one = lines.next();
            speeds << AquaPopup::Item{QIcon(), one.captured(2), one.captured(1) + QLatin1Char('k')};
        }
        m_speeds.clear();
        for (const AquaPopup::Item &one : std::as_const(speeds))
            m_speeds << one.data.toString();
        m_speed->setItems(speeds, 0);
        m_speed->setGeometry(184, m_height - 89 - 25, 219, 24);
        connect(button(words("Eject"), 14, 12, 82), &QPushButton::clicked, this, [this] {
            m_poll.stop();
            waitForIdle();
            run({QStringLiteral("-eject"), QStringLiteral("all")}, [this](int, const QString &) { close(); });
        });
        connect(button(words("Cancel"), 310, 12, 82), &QPushButton::clicked, this, [this] { cancel(); });
        m_go = button(words("Burn"), 392, 12, 82);
        m_go->setDefault(true);
        connect(m_go, &QPushButton::clicked, this, [this] { start(); });
        m_page->show();
        m_field->setFocus();
        m_field->selectAll();
    }

    void start()
    {
        const QString title = m_field->text().trimmed().isEmpty() ? m_name : m_field->text().trimmed();
        const QString speed = m_speeds.value(m_speed->current());
        m_poll.stop();
        waitForIdle();
        QStringList args = {QStringLiteral("-abort_on"), QStringLiteral("FAILURE"), QStringLiteral("-joliet"), QStringLiteral("on"),
                            QStringLiteral("-compliance"), QStringLiteral("joliet_long_names:joliet_long_paths"),
                            QStringLiteral("-volid"), title.left(32), QStringLiteral("-follow"), QStringLiteral("link")};
        if (!speed.isEmpty())
            args << QStringLiteral("-speed") << speed;
        for (const QString &item : m_items)
            args << QStringLiteral("-map") << item << QLatin1Char('/') + QFileInfo(item).fileName();
        args << QStringLiteral("-commit") << QStringLiteral("-eject") << QStringLiteral("all");
        page(464, 134);
        text(words("Burning “%1”").arg(title), 96, 97, 350, 17, 13, true);
        m_status = text(words("Preparing…"), 96, 44, 350, 15, 11);
        m_bar = new Bar(m_page);
        m_bar->setGeometry(96, m_height - 72 - 12, 350, 12);
        connect(button(words("Stop"), 368, 8, 82), &QPushButton::clicked, this, [this] { cancel(); });
        m_page->show();
        m_burning = true;
        run(args, [this, title](int code, const QString &out) {
            m_burning = false;
            const bool good = code == 0 && out.contains(QLatin1String("completed successfully"));
            QWidget *window = parentWidget();
            hide();
            if (!good && !m_stopped) {
                const QStringList lines = out.split(QLatin1Char('\n')).filter(QRegularExpression(QStringLiteral(" : (FAILURE|FATAL|SORRY) : ")));
                Alerts::warning(window, words("An error occurred while burning the disc. This disc can’t be used."),
                                lines.isEmpty() ? QString() : lines.last().section(QStringLiteral(" : "), 2).trimmed());
            }
            close();
        });
    }

    void cancel()
    {
        if (!m_burning) {
            close();
            return;
        }
        FinderAlert ask(this);
        ask.setMessage(words("If you stop burning now, the disc may be unreliable. You should discard it."));
        ask.setInformativeText(words("Some information has been written to this disc, but the operation is not complete."));
        const int go = ask.addButton(words("Don’t Stop"));
        const int stop = ask.addButton(words("Stop"));
        ask.setCancelButton(go);
        if (ask.run() != stop || !m_burning || !m_process)
            return;
        m_stopped = true;
        m_status->setText(words("Stopping…"));
        m_process->terminate();
    }

    void waitForIdle()
    {
        if (!m_process)
            return;
        m_process->disconnect();
        m_process->waitForFinished(8000);
        delete m_process;
    }

    void run(const QStringList &args, const std::function<void(int, const QString &)> &done)
    {
        m_process = new QProcess(this);
        QProcess *p = m_process;
        auto out = std::make_shared<QString>();
        p->setProcessChannelMode(QProcess::MergedChannels);
        connect(p, &QProcess::readyRead, this, [this, p, out] {
            *out += QString::fromUtf8(p->readAll()).replace(QLatin1Char('\r'), QLatin1Char('\n'));
            if (m_burning)
                follow(*out);
        });
        auto end = [this, p, out, done](int code) {
            if (m_process != p)
                return;
            *out += QString::fromUtf8(p->readAll());
            m_process = nullptr;
            p->deleteLater();
            done(code, *out);
        };
        connect(p, &QProcess::finished, this, [end](int code, QProcess::ExitStatus how) { end(how == QProcess::NormalExit ? code : -1); });
        connect(p, &QProcess::errorOccurred, this, [end](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart)
                end(-1);
        });
        // -no_rc: no settings of the user's own may change what is written.
        p->start(QStringLiteral("xorriso"),
                 QStringList{QStringLiteral("-no_rc"), QStringLiteral("-outdev"), m_drive} + args, QIODevice::ReadOnly);
    }

    void follow(const QString &out)
    {
        const QString tail = out.right(600);
        static const QRegularExpression ofMb(QStringLiteral("(\\d+) of +(\\d+) MB written"));
        static const QRegularExpression percent(QStringLiteral("Writing: +\\d+s +([\\d.]+)%|([\\d.]+)% done"));
        double part = -1;
        for (auto it = ofMb.globalMatch(tail); it.hasNext();) {
            const auto m = it.next();
            part = m.captured(1).toDouble() / qMax(1.0, m.captured(2).toDouble());
        }
        for (auto it = percent.globalMatch(tail); it.hasNext();) {
            const auto m = it.next();
            part = (m.captured(1).isEmpty() ? m.captured(2) : m.captured(1)).toDouble() / 100;
        }
        if (part >= 0 && !m_stopped) {
            m_bar->setValue(part);
            m_status->setText(part < 0.995 ? words("%1 of %2").arg(FileUtil::sizeString(qint64(part * double(m_contents.bytes))),
                                                                  FileUtil::sizeString(m_contents.bytes))
                                           : words("Finishing…"));
        }
    }

    QStringList m_items;
    QString m_name;
    Contents m_contents;
    QString m_drive;
    QWidget *m_page = nullptr;
    QLabel *m_status = nullptr;
    Bar *m_bar = nullptr;
    QLineEdit *m_field = nullptr;
    AquaPopup *m_speed = nullptr;
    QStringList m_speeds;
    AquaButton *m_go = nullptr;
    QProcess *m_process = nullptr;
    QTimer m_poll;
    int m_height = 0;
    bool m_ready = false, m_burning = false, m_stopped = false;
};
}

namespace Burning {
bool isBurnFolder(const QString &path)
{
    return path.endsWith(QLatin1String(".fpbf")) && QFileInfo(path).isDir();
}

QString newBurnFolder(QWidget *parent, const QString &dir)
{
    const QString name = FileUtil::uniqueName(dir, words("Burn Folder") + QStringLiteral(".fpbf"), false);
    if (QDir(dir).mkdir(name))
        return QDir(dir).filePath(name);
    Alerts::warning(parent, words("The operation can’t be completed because you don’t have permission to modify “%1”.")
                                .arg(FileUtil::displayName(QFileInfo(dir))));
    return QString();
}

void addToBurnFolder(QWidget *parent, const QStringList &paths, const QString &folder)
{
    QStringList made;
    for (const QString &path : paths) {
        const QFileInfo fi(path);
        if (fi.absolutePath() == QDir(folder).absolutePath() || folder.startsWith(fi.absoluteFilePath() + QLatin1Char('/')))
            continue;
        const QString alias = QDir(folder).filePath(FileUtil::uniqueName(folder, fi.fileName(), false));
        if (QFile::link(fi.absoluteFilePath(), alias))
            made << alias;
        else
            Alerts::warning(parent, words("The alias couldn’t be made."));
    }
    if (!made.isEmpty())
        emit FileOps::Notifier::instance().finished(made);
}

void burn(QWidget *window, const QStringList &paths)
{
    if (paths.isEmpty())
        return;
    if (QStandardPaths::findExecutable(QStringLiteral("xorriso")).isEmpty()) {
        Alerts::warning(window, words("To burn discs, install xorriso."), words("On Arch Linux it is part of the package libisoburn."));
        return;
    }
    const QString drive = writer();
    if (drive.isEmpty()) {
        Alerts::warning(window, words("The disc can’t be burned because no disc drive that can write is connected."));
        return;
    }
    const QFileInfo first(paths.first());
    const bool folder = paths.size() == 1 && first.isDir();
    QString name = paths.size() == 1 ? FileUtil::displayName(first) : words("Untitled Disc");
    QStringList items = paths;
    if (folder) {
        items.clear();
        const QFileInfoList inside =
            QDir(paths.first()).entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        for (const QFileInfo &fi : inside)
            items << fi.absoluteFilePath();
    }
    // Reading a large folder takes a while.
    auto contents = std::make_shared<Contents>();
    QThread *reader = QThread::create([contents, items] { *contents = measure(items); });
    QPointer<QWidget> owner(window);
    QObject::connect(reader, &QThread::finished, qApp, [reader, contents, items, name, drive, owner] {
        reader->deleteLater();
        if (!owner)
            return;
        if (contents->files == 0 &&
            !Alerts::confirm(owner, words("Are you sure you want to create an empty disc?"),
                             words("“%1” doesn’t appear to have any contents, so the disc will be empty.").arg(name), words("Burn")))
            return;
        QStringList usable = items;
        if (!contents->missing.isEmpty()) {
            const int n = int(contents->missing.size());
            const QString question =
                n == 1 ? words("The item “%1” can’t be burned because the original item can’t be found. Skip this item and continue burning?")
                             .arg(contents->missing.first())
                       : words("There are %1 items that can’t be burned because the original items can’t be found. Skip the items and "
                               "continue burning?")
                             .arg(n);
            if (!Alerts::confirm(owner, question, QString(), words("Skip")))
                return;
            usable.erase(std::remove_if(usable.begin(), usable.end(), [](const QString &p) { return !QFileInfo::exists(p); }), usable.end());
        }
        (new BurnDialog(owner, usable, name, *contents, drive))->show();
    });
    reader->start();
}
}

BurnBar::BurnBar(QWidget *parent)
    : QWidget(parent)
    , m_burn(new AquaButton(tr("Burn"), this))
{
    setFixedHeight(26);
    m_burn->setFont(Theme::font(11));
    m_burn->setFocusPolicy(Qt::NoFocus);
    m_burn->resize(62, 19);
    connect(m_burn, &QPushButton::clicked, this, &BurnBar::burnClicked);
}

void BurnBar::resizeEvent(QResizeEvent *)
{
    m_burn->move(width() - m_burn->width() - 10, 3);
}

void BurnBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const FinderColors &c = Theme::c();
    QLinearGradient g(0, 0, 0, height());
    g.setColorAt(0, c.scopeTop);
    g.setColorAt(1, c.scopeBottom);
    p.fillRect(rect(), g);
    p.fillRect(QRect(0, height() - 1, width(), 1), c.scopeLine);
    p.setFont(Theme::font(12, true));
    p.setPen(c.scopeText);
    p.drawText(QRect(10, 0, width() - 90, height() - 1), Qt::AlignLeft | Qt::AlignVCenter, tr("Burn Folder"));
}
