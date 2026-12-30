#include "Panels.h"
#include "Alert.h"

#include "Chrome.h"
#include "DesktopMenu.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Glyphs.h"
#include "Servers.h"
#include "Sidebar.h"
#include "Theme.h"
#include "Views.h"
#include "Models.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QClipboard>
#include <QMimeData>
#include <QUrl>
#include <QImage>
#include <QFormLayout>
#include <QFrame>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QDesktopServices>
#include <QCoreApplication>
#include <QAbstractButton>
#include <QFileInfo>
#include <QListWidget>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QSettings>
#include <QPainter>
#include <QMouseEvent>
#include <QStackedWidget>
#include <QSlider>
#include <QHBoxLayout>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>

#include <unistd.h>

PrefsNotifier &PrefsNotifier::instance()
{
    static PrefsNotifier *n = new PrefsNotifier;
    return *n;
}

static QCheckBox *settingBox(const QString &text, const QString &key, bool def, QWidget *parent,
                             std::function<void()> after = {})
{
    auto *box = new QCheckBox(text, parent);
    box->setChecked(QSettings().value(key, def).toBool());
    QObject::connect(box, &QCheckBox::toggled, parent, [key, after](bool on) {
        QSettings().setValue(key, on);
        FileUtil::loadPrefs();
        if (after)
            after();
        PrefsNotifier::instance().notify();
    });
    return box;
}

void PreferencesDialog::showFor(QWidget *parent)
{
    static QPointer<PreferencesDialog> open;
    if (!open)
        open = new PreferencesDialog(parent);
    open->show();
    open->raise();
    open->activateWindow();
}

static QWidget *hardDiskIconRow(QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *v = new QVBoxLayout(row);
    v->setContentsMargins(0, 0, 0, 0);
    auto *h = new QHBoxLayout;
    auto *preview = new QLabel(row);
    preview->setFixedSize(36, 36);
    auto *choose = new QPushButton(QApplication::translate("Finder", "Choose…"), row);
    auto *reset = new QPushButton(QApplication::translate("Finder", "Use Default"), row);
    h->addWidget(preview);
    h->addWidget(choose);
    h->addWidget(reset);
    h->addStretch();
    v->addLayout(h);
    auto *note = new QLabel(QApplication::translate("Finder", "Set in System Preferences, App Icons."), row);
    QFont small = note->font();
    small.setPointSizeF(small.pointSizeF() * 0.85);
    note->setFont(small);
    v->addWidget(note);

    auto refresh = [=] {
        const bool fromSystem = !FileUtil::hardDiskIconChoice().isEmpty();
        preview->setPixmap(FileUtil::themeIcon(FileUtil::hardDiskIcon(), QStringLiteral("drive-harddisk")).pixmap(32, 32));
        choose->setEnabled(!fromSystem);
        reset->setEnabled(!fromSystem && !QSettings().value(QStringLiteral("General/HardDiskIcon")).toString().isEmpty());
        note->setVisible(fromSystem);
    };
    auto apply = [=](const QString &icon) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        const QString old = QSettings().value(QStringLiteral("General/HardDiskIcon")).toString();
        if (old.startsWith(dir + QLatin1Char('/')) && old != icon)
            QFile::remove(old);
        if (icon.isEmpty())
            QSettings().remove(QStringLiteral("General/HardDiskIcon"));
        else
            QSettings().setValue(QStringLiteral("General/HardDiskIcon"), icon);
        DesktopMenu::syncHardDiskIcon();
        Sidebar::refreshAll();
        for (QWidget *w : QApplication::allWidgets())
            w->update();
        refresh();
    };
    QObject::connect(choose, &QPushButton::clicked, row, [=] {
        const QString file = FilePanel::getOpenFileName(
            row, QApplication::translate("Finder", "Choose an Icon"), QStringLiteral("/usr/share/icons"),
            {{QApplication::translate("Finder", "Images"),
              {QStringLiteral("*.png"), QStringLiteral("*.svg"), QStringLiteral("*.svgz"), QStringLiteral("*.xpm"),
               QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"), QStringLiteral("*.ico"), QStringLiteral("*.webp")},
              {}}});
        if (file.isEmpty())
            return;
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dir);
        const QString copy = QDir(dir).filePath(QStringLiteral("hard-disk-icon-%1.%2")
                                                    .arg(QDateTime::currentMSecsSinceEpoch())
                                                    .arg(QFileInfo(file).suffix().toLower()));
        apply(QFile::copy(file, copy) ? copy : file);
    });
    QObject::connect(reset, &QPushButton::clicked, row, [=] { apply(QString()); });
    auto *timer = new QTimer(row);
    QObject::connect(timer, &QTimer::timeout, row, refresh);
    timer->start(2500);
    refresh();
    return row;
}

namespace {
QIcon prefsIcon(int which)
{
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor ink(96, 96, 100), light(236, 236, 238);
    if (which == 0) {
        QLinearGradient g(0, 14, 0, 50);
        g.setColorAt(0, QColor(170, 170, 176));
        g.setColorAt(1, QColor(120, 120, 128));
        p.setPen(QPen(QColor(80, 80, 86), 1.5));
        p.setBrush(g);
        p.drawRoundedRect(QRectF(10, 18, 44, 28), 14, 14);
        QLinearGradient k(0, 20, 0, 44);
        k.setColorAt(0, Qt::white);
        k.setColorAt(1, QColor(214, 214, 218));
        p.setBrush(k);
        p.setPen(QPen(QColor(90, 90, 96), 1));
        p.drawEllipse(QPointF(40, 32), 12, 12);
    } else if (which == 1) {
        p.setPen(QPen(QColor(80, 80, 86), 1.5));
        p.setBrush(light);
        p.drawRoundedRect(QRectF(7, 12, 50, 40), 3, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(196, 206, 220));
        p.drawRect(QRectF(8, 19, 15, 32));
        p.setBrush(QColor(178, 178, 184));
        p.drawRect(QRectF(8, 13, 48, 6));
        p.setBrush(ink);
        for (int i = 0; i < 4; ++i)
            p.drawRect(QRectF(11, 23 + i * 6, 9, 2));
    } else {
        p.translate(6, 6);
        p.scale(3.25, 3.25);
        Glyph::paint(p, Glyph::Action, QRectF(0, 0, 16, 16), ink);
    }
    p.end();
    return QIcon(pm);
}

class PrefsPages : public QWidget {
public:
    explicit PrefsPages(QWidget *parent)
        : QWidget(parent)
        , m_bar(new Bar(this))
        , m_stack(new QStackedWidget(this))
    {
        auto *v = new QVBoxLayout(this);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(0);
        v->addWidget(m_bar);
        v->addWidget(m_stack);
        m_bar->chosen = [this](int i) { setCurrent(i); };
    }
    std::function<void(const QString &)> pageChanged;
    void addTab(QWidget *page, const QString &title, const QIcon &icon)
    {
        m_stack->addWidget(page);
        page->setContentsMargins(20, 14, 20, 18);
        m_bar->items.append({title, icon});
        m_bar->update();
    }
    void setCurrent(int i)
    {
        m_stack->setCurrentIndex(i);
        for (int k = 0; k < m_stack->count(); ++k)
            m_stack->widget(k)->setSizePolicy(QSizePolicy::Preferred, k == i ? QSizePolicy::Preferred : QSizePolicy::Ignored);
        m_bar->current = i;
        m_bar->update();
        if (pageChanged && i < m_bar->items.size())
            pageChanged(m_bar->items[i].first);
    }

private:
    class Bar : public QWidget {
    public:
        explicit Bar(QWidget *parent)
            : QWidget(parent)
        {
            setFixedHeight(56);
        }
        QList<QPair<QString, QIcon>> items;
        int current = 0;
        std::function<void(int)> chosen;

    protected:
        QRect itemRect(int i) const { return QRect(8 + i * 76, 2, 72, 52); }
        void paintEvent(QPaintEvent *) override
        {
            QPainter p(this);
            const FinderColors &c = Theme::c();
            const bool active = window()->isActiveWindow();
            QLinearGradient g(0, 0, 0, height());
            g.setColorAt(0, active ? c.toolbarTop.darker(108) : c.toolbarBottomInactive);
            g.setColorAt(1, active ? c.toolbarBottom : c.toolbarBottomInactive);
            p.fillRect(rect(), g);
            p.fillRect(QRect(0, height() - 1, width(), 1), c.toolbarLine);
            p.setRenderHint(QPainter::Antialiasing, true);
            for (int i = 0; i < items.size(); ++i) {
                const QRect r = itemRect(i);
                if (i == current) {
                    p.setPen(Qt::NoPen);
                    p.setBrush(c.dark ? QColor(255, 255, 255, 30) : QColor(0, 0, 0, 34));
                    p.drawRoundedRect(QRectF(r).adjusted(4, 0, -4, 0), 4, 4);
                }
                items[i].second.paint(&p, QRect(r.center().x() - 16, r.top() + 4, 32, 32));
                p.setFont(Theme::font(11));
                p.setPen(c.dark ? QColor(225, 225, 225) : QColor(30, 30, 30));
                p.drawText(QRect(r.left(), r.top() + 36, r.width(), 14), Qt::AlignCenter, items[i].first);
            }
        }
        void mousePressEvent(QMouseEvent *e) override
        {
            for (int i = 0; i < items.size(); ++i)
                if (itemRect(i).contains(e->pos()) && chosen)
                    chosen(i);
        }
    };
    Bar *m_bar;
    QStackedWidget *m_stack;
};
}

PreferencesDialog::PreferencesDialog(QWidget *parent)
    : MacDialog(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::NonModal);
    setLightsEnabled(true, true, false);
    setUnifiedToolbar(true);
    setWindowTitle(tr("Finder Preferences"));
    const bool mavericks = Theme::mavericks() && !Theme::plain();
    connect(&Theme::instance(), &Theme::changed, this, [this, mavericks] {
        if (mavericks != (Theme::mavericks() && !Theme::plain()))
            close();
    });
    if (mavericks) {
        buildMavericks();
        return;
    }
    auto *tabs = new PrefsPages(body());
    tabs->pageChanged = [this](const QString &title) {
        setWindowTitle(title);
        QTimer::singleShot(0, this, [this] { adjustSize(); });
    };
    auto *v = new QVBoxLayout(body());
    v->setContentsMargins(0, 0, 0, 0);
    v->addWidget(tabs);

    auto *general = new QWidget;
    auto *gf = new QFormLayout(general);
    auto *newWin = new QComboBox(general);
    const QList<QPair<QString, QString>> places = {
        {FileUtil::displayName(QFileInfo(QDir::homePath())), QDir::homePath()},
        {tr("Desktop"), QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)},
        {tr("Documents"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)},
        {FileUtil::rootDiskName(), QStringLiteral("/")},
        {(Theme::mojave() ? tr("Recents") : tr("All My Files")), QString::fromLatin1(Sidebar::RecentsToken)},
    };
    const QString current = QSettings().value(QStringLiteral("General/NewWindowPath"), QDir::homePath()).toString();
    for (const auto &pl : places)
        newWin->addItem(pl.first, pl.second);
    if (newWin->findData(current) < 0)
        newWin->addItem(QFileInfo(current).fileName(), current);
    newWin->addItem(tr("Other…"));
    newWin->setCurrentIndex(newWin->findData(current));
    connect(newWin, QOverload<int>::of(&QComboBox::activated), this, [this, newWin](int i) {
        QString path = newWin->itemData(i).toString();
        if (path.isEmpty()) {
            path = FilePanel::getExistingDirectory(this, tr("New Finder windows show"), QDir::homePath());
            if (path.isEmpty())
                return;
            newWin->insertItem(i, QFileInfo(path).fileName(), path);
            newWin->setCurrentIndex(i);
        }
        QSettings().setValue(QStringLiteral("General/NewWindowPath"), path);
    });
    gf->addRow(tr("New Finder windows show:"), newWin);
    gf->addRow(tr("Show these items on the desktop:"),
               settingBox(tr("Hard disks"), QStringLiteral("General/ShowHardDisksOnDesktop"), true, general, [] {
                   QSettings().setValue(QStringLiteral("General/HardDiskIconPlaced"), false);
                   DesktopMenu::syncHardDiskIcon();
               }));
    gf->addRow(tr("Macintosh HD icon:"), hardDiskIconRow(general));
    gf->addRow(QString(), settingBox(tr("Open folders in tabs instead of new windows"), QStringLiteral("General/OpenInTabs"), true, general));
    gf->addRow(QString(), settingBox(tr("Show status bar"), QStringLiteral("View/ShowStatusBar"), true, general));

    auto *spring = new QWidget(general);
    auto *sl = new QHBoxLayout(spring);
    sl->setContentsMargins(0, 0, 0, 0);
    auto *springDelay = new QSlider(Qt::Horizontal, spring);
    springDelay->setRange(150, 1500);
    springDelay->setValue(FileUtil::prefs().springDelay);
    springDelay->setEnabled(FileUtil::prefs().springLoading);
    springDelay->setToolTip(tr("How long a dragged item waits over a folder before it opens"));
    auto *springBox = settingBox(tr("Spring-loaded folders"), QStringLiteral("General/SpringLoading"), true, spring,
                                 [springDelay] { springDelay->setEnabled(FileUtil::prefs().springLoading); });
    sl->addWidget(springBox);
    sl->addSpacing(8);
    sl->addWidget(new QLabel(tr("Short"), spring));
    sl->addWidget(springDelay, 1);
    sl->addWidget(new QLabel(tr("Long"), spring));
    connect(springDelay, &QSlider::valueChanged, this, [](int ms) {
        QSettings().setValue(QStringLiteral("General/SpringDelay"), ms);
        FileUtil::loadPrefs();
    });
    gf->addRow(QString(), spring);

    auto *look = new QComboBox(general);
    look->addItems({tr("Automatic"), tr("Light"), tr("Dark")});
    look->setCurrentIndex(int(Theme::instance().mode()));
    connect(look, QOverload<int>::of(&QComboBox::activated), this, [](int i) { Theme::instance().setMode(Theme::Mode(i)); });
    gf->addRow(tr("Appearance:"), look);

    auto *bar = new QComboBox(general);
    bar->addItem(tr("Desktop menu bar, or in the window"), QStringLiteral("auto"));
    bar->addItem(tr("In the window"), QStringLiteral("window"));
    bar->addItem(tr("Hidden"), QStringLiteral("hidden"));
    bar->setCurrentIndex(qMax(0, bar->findData(QSettings().value(QStringLiteral("Window/MenuBar"), QStringLiteral("auto")))));
    connect(bar, QOverload<int>::of(&QComboBox::activated), this, [bar](int i) {
        QSettings().setValue(QStringLiteral("Window/MenuBar"), bar->itemData(i));
        emit PrefsNotifier::instance().menuBarModeChanged();
    });
    gf->addRow(tr("Menu bar:"), bar);
    tabs->addTab(general, tr("General"), prefsIcon(0));

    auto *side = new QWidget;
    auto *sv = new QVBoxLayout(side);
    sv->addWidget(new QLabel(tr("Show these items in the sidebar:"), side));
    auto *fav = new QGroupBox(tr("Favorites"), side);
    auto *fv = new QVBoxLayout(fav);
    const QList<QPair<QString, QString>> favs = {
        {(Theme::mojave() ? tr("Recents") : tr("All My Files")), QString::fromLatin1(Sidebar::RecentsToken)},
        {tr("Desktop"), QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)},
        {FileUtil::displayName(QFileInfo(QDir::homePath())), QDir::homePath()},
        {tr("Applications"), FileUtil::applicationsPath()},
        {tr("Documents"), QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)},
        {tr("Downloads"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)},
        {FileUtil::displayName(QFileInfo(QStandardPaths::writableLocation(QStandardPaths::MoviesLocation))),
         QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)},
        {tr("Music"), QStandardPaths::writableLocation(QStandardPaths::MusicLocation)},
        {tr("Pictures"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)},
        {tr("Trash"), FileUtil::trashFilesPath()},
    };
    QStringList shown = QSettings().value(QStringLiteral("Sidebar/Favorites")).toStringList();
    const bool defaults = shown.isEmpty();
    for (const auto &f : favs) {
        auto *box = new QCheckBox(f.first, fav);
        box->setChecked(defaults ? f.second != FileUtil::trashFilesPath() : shown.contains(f.second));
        const QString path = f.second;
        connect(box, &QCheckBox::toggled, this, [path](bool on) {
            QStringList list = QSettings().value(QStringLiteral("Sidebar/Favorites")).toStringList();
            if (list.isEmpty()) {
                list << QString::fromLatin1(Sidebar::RecentsToken) << FileUtil::applicationsPath();
                for (QStandardPaths::StandardLocation l :
                     {QStandardPaths::DesktopLocation, QStandardPaths::DocumentsLocation, QStandardPaths::DownloadLocation,
                      QStandardPaths::MoviesLocation, QStandardPaths::MusicLocation, QStandardPaths::PicturesLocation,
                      QStandardPaths::HomeLocation})
                    list << QStandardPaths::writableLocation(l);
            }
            list.removeAll(path);
            if (on)
                list << path;
            QSettings().setValue(QStringLiteral("Sidebar/Favorites"), list);
            Sidebar::refreshAll();
        });
        fv->addWidget(box);
    }
    sv->addWidget(fav);
    auto *dev = new QGroupBox(tr("Devices"), side);
    auto *dv = new QVBoxLayout(dev);
    dv->addWidget(settingBox(FileUtil::rootDiskName(), QStringLiteral("Sidebar/ShowRootDisk"), true, dev, &Sidebar::refreshAll));
    dv->addWidget(settingBox(tr("Other disks (USB, SD cards, other drives)"), QStringLiteral("Sidebar/ShowExternal"), true, dev, &Sidebar::refreshAll));
    dv->addWidget(settingBox(tr("Connected servers"), QStringLiteral("Sidebar/ShowServers"), true, dev, &Sidebar::refreshAll));
    sv->addWidget(dev);
    sv->addWidget(settingBox(tr("Tags"), QStringLiteral("Sidebar/ShowTags"), true, side, &Sidebar::refreshAll));
    sv->addStretch(1);
    tabs->addTab(side, tr("Sidebar"), prefsIcon(1));

    auto *adv = new QWidget;
    auto *av = new QFormLayout(adv);
    av->addRow(settingBox(tr("Show all filename extensions"), QStringLiteral("Advanced/ShowExtensions"), true, adv));
    av->addRow(settingBox(tr("Show warning before emptying the Trash"), QStringLiteral("Advanced/WarnEmptyTrash"), true, adv));
    auto *scripts = new QComboBox(adv);
    scripts->addItem(tr("Ask what to do"), QStringLiteral("ask"));
    scripts->addItem(tr("Run them"), QStringLiteral("run"));
    scripts->addItem(tr("Display them"), QStringLiteral("display"));
    scripts->setCurrentIndex(qMax(0, scripts->findData(QSettings().value(QStringLiteral("Advanced/ExecutableText"), QStringLiteral("ask")))));
    connect(scripts, QOverload<int>::of(&QComboBox::activated), this,
            [scripts](int i) { QSettings().setValue(QStringLiteral("Advanced/ExecutableText"), scripts->itemData(i)); });
    av->addRow(tr("Executable text files:"), scripts);
    auto *term = new QComboBox(adv);
    term->addItem(tr("Automatic"), QString());
    for (const QString &t : FileUtil::installedTerminals())
        term->addItem(t, t);
    term->setCurrentIndex(qMax(0, term->findData(QSettings().value(QStringLiteral("Advanced/Terminal")).toString())));
    connect(term, QOverload<int>::of(&QComboBox::activated), this, [term](int i) {
        QSettings().setValue(QStringLiteral("Advanced/Terminal"), term->itemData(i).toString());
    });
    av->addRow(tr("Terminal app:"), term);
    auto *scope = new QComboBox(adv);
    scope->addItems({tr("Search This Mac"), tr("Search the Current Folder")});
    scope->setCurrentIndex(QSettings().value(QStringLiteral("Advanced/SearchScope"), 1).toInt());
    connect(scope, QOverload<int>::of(&QComboBox::activated), this,
            [](int i) { QSettings().setValue(QStringLiteral("Advanced/SearchScope"), i); });
    av->addRow(tr("When performing a search:"), scope);
    auto *disk = new QLineEdit(FileUtil::rootDiskName(), adv);
    connect(disk, &QLineEdit::editingFinished, this, [disk] {
        QSettings().setValue(QStringLiteral("Sidebar/RootDiskName"), disk->text().trimmed().isEmpty() ? QStringLiteral("Macintosh HD") : disk->text().trimmed());
        Sidebar::refreshAll();
        DesktopMenu::syncHardDiskIcon();
        PrefsNotifier::instance().notify();
    });
    av->addRow(tr("Startup disk name:"), disk);
    av->addRow(settingBox(tr("Rounded window corners and shadow (needs a compositor)"), QStringLiteral("Window/Shadow"),
                          Frame::ownShadow(), adv));
    av->addRow(settingBox(tr("Let the window manager draw the title bar"), QStringLiteral("Window/SystemTitleBar"), false, adv));
    av->addRow(new QLabel(tr("Window changes apply to new windows."), adv));
    tabs->addTab(adv, tr("Advanced"), prefsIcon(2));
    tabs->setCurrent(0);
}

ViewOptions::ViewOptions(Mode mode, const QString &folderName, int sortColumn, int iconSize, QWidget *parent,
                         const QString &modeKey, GroupBy groupBy)
    : MacDialog(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::NonModal);
    setWindowTitle(folderName);
    if (Theme::mavericks()) {
        buildMavericks(mode, sortColumn, iconSize, modeKey, groupBy);
        return;
    }
    auto *v = new QVBoxLayout(body());
    v->setContentsMargins(16, 10, 16, 14);

    if (mode == Icons) {
        auto *f = new QFormLayout;
        auto *size = new QSlider(Qt::Horizontal, this);
        size->setRange(16, 256);
        size->setValue(qBound(16, iconSize, 256));
        auto *label = new QLabel(tr("%1 × %1").arg(size->value()), this);
        connect(size, &QSlider::valueChanged, this, [this, label](int px) {
            label->setText(tr("%1 × %1").arg(px));
            emit iconSizeChanged(px);
        });
        f->addRow(tr("Icon size:"), label);
        f->addRow(size);
        v->addLayout(f);
    }

    auto *f = new QFormLayout;
    auto *text = new QComboBox(this);
    for (int px = 10; px <= 16; ++px)
        text->addItem(QString::number(px), px);
    text->setCurrentIndex(text->findData(Theme::listTextPx()));
    connect(text, QOverload<int>::of(&QComboBox::activated), this, [text](int i) {
        Theme::setListTextPx(text->itemData(i).toInt());
        PrefsNotifier::instance().notify();
    });
    f->addRow(tr("Text size:"), text);
    auto *sort = new QComboBox(this);
    const QPair<int, QString> cols[] = {{0, tr("Name")}, {2, tr("Kind")}, {3, tr("Date Modified")}, {1, tr("Size")}};
    for (const auto &c : cols)
        sort->addItem(c.second, c.first);
    const int sortIdx = sort->findData(sortColumn);
    sort->setCurrentIndex(sortIdx >= 0 ? sortIdx : 0);
    connect(sort, QOverload<int>::of(&QComboBox::activated), this, [this, sort](int i) {
        const int col = sort->itemData(i).toInt();
        emit sortChanged(col, col == 3 || col == 1 ? Qt::DescendingOrder : Qt::AscendingOrder);
    });
    f->addRow(tr("Sort by:"), sort);
    v->addLayout(f);

    if (mode == List || mode == CoverFlow) {
        auto *cols = new QGroupBox(tr("Show Columns:"), this);
        auto *cv = new QVBoxLayout(cols);
        cv->addWidget(settingBox(tr("Date Modified"), QStringLiteral("View/ShowDateColumn"), true, cols));
        cv->addWidget(settingBox(tr("Size"), QStringLiteral("View/ShowSizeColumn"), true, cols));
        cv->addWidget(settingBox(tr("Kind"), QStringLiteral("View/ShowKindColumn"), true, cols));
        v->addWidget(cols);
        v->addWidget(settingBox(tr("Use relative dates"), QStringLiteral("View/RelativeDates"), true, this));
        v->addWidget(settingBox(tr("Calculate all sizes"), QStringLiteral("View/CalculateSizes"), false, this));
    }
    v->addWidget(settingBox(tr("Show icon preview"), QStringLiteral("View/IconPreview"), true, this));
    v->addWidget(settingBox(tr("Keep folders on top"), QStringLiteral("View/FoldersFirst"), false, this));
    v->addWidget(settingBox(tr("Show hidden files"), QStringLiteral("View/ShowHidden"), false, this));
    v->addStretch(1);
    auto *defaultsBtn = new AquaButton(tr("Use as Defaults"), this);
    connect(defaultsBtn, &QPushButton::clicked, this, [this] { emit useAsDefaultsRequested(); });
    v->addWidget(defaultsBtn, 0, Qt::AlignHCenter);
    setMinimumWidth(240);
}

namespace {
// The round button with a question mark in a dialog's corner.
class HelpButton : public QAbstractButton {
public:
    explicit HelpButton(QWidget *parent)
        : QAbstractButton(parent)
    {
        setFixedSize(22, 22);
        setAccessibleName(QCoreApplication::translate("ConnectDialog", "Help"));
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::dark();
        const QRectF r = QRectF(rect()).adjusted(1.5, 0.5, -1.5, -2.5);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 22));
        p.drawEllipse(r.translated(0, 1));
        QLinearGradient g(r.topLeft(), r.bottomLeft());
        const int top = dark ? 108 : 255, bottom = dark ? 86 : 240, down = isDown() ? 40 : 0;
        g.setColorAt(0, QColor(top - down, top - down, top - down));
        g.setColorAt(1, QColor(bottom - down, bottom - down, bottom - down));
        p.setBrush(g);
        p.setPen(QPen(dark ? QColor(0, 0, 0, 190) : QColor(0, 0, 0, 92), 1));
        p.drawEllipse(r);
        QFont font = Theme::font(14);
        font.setBold(true);
        p.setFont(font);
        p.setPen(dark ? QColor(236, 236, 236) : QColor(64, 64, 64));
        p.drawText(r, Qt::AlignCenter, QStringLiteral("?"));
    }
};
}

// The places of ConnectToWindow.nib: a 501 by 267 window that can grow, 20 pixels
// free at the sides, small labels.
ConnectDialog::ConnectDialog(QWidget *parent)
    : MacDialog(parent)
    , m_address(new QLineEdit(body()))
    , m_favorites(new QListWidget(body()))
    , m_recent(new AquaPopup(body()))
    , m_add(new AquaButton(QStringLiteral("+"), body()))
    , m_remove(new AquaButton(tr("Remove"), body()))
    , m_connect(new AquaButton(tr("Connect"), body()))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowModality(Qt::NonModal);
    setLightsEnabled(true, true, false);
    setWindowTitle(tr("Connect to Server"));
    auto label = [this](const QString &text) {
        auto *l = new QLabel(text, body());
        l->setFont(Theme::font(11));
        l->setStyleSheet(Alerts::textStyle());
        return l;
    };
    m_address->setStyleSheet(Alerts::fieldStyle());
    m_address->setFont(Theme::font(13));
    m_address->setFixedHeight(22);
    m_add->setFixedSize(30, 24);
    m_recent->setFixedSize(45, 24);
    m_recent->setPullsDown(true);
    m_recent->setAccessibleName(tr("recent servers"));
    m_remove->setFixedWidth(90);
    m_connect->setFixedWidth(84);
    m_connect->setDefault(true);
    m_favorites->setFont(Theme::font(13));
    m_favorites->setStyleSheet(Alerts::listStyle());
    m_favorites->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_favorites->addItems(QSettings().value(QStringLiteral("Go/Servers")).toStringList());
    auto *help = new HelpButton(body());
    auto *browse = new AquaButton(tr("Browse"), body());
    browse->setFixedWidth(84);

    auto *column = new QVBoxLayout(body());
    column->setContentsMargins(20, 7, 20, 18);
    column->setSpacing(0);
    column->addWidget(label(tr("Server Address:")));
    column->addSpacing(6);
    auto *row = new QHBoxLayout;
    row->setSpacing(6);
    row->addWidget(m_address, 1);
    row->addWidget(m_add);
    row->addWidget(m_recent);
    column->addLayout(row);
    column->addSpacing(9);
    column->addWidget(label(tr("Favorite Servers:")));
    column->addSpacing(8);
    column->addWidget(m_favorites, 1);
    column->addSpacing(12);
    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(9);
    buttons->addWidget(help);
    buttons->addWidget(m_remove);
    buttons->addStretch(1);
    buttons->addWidget(browse);
    buttons->addSpacing(3);
    buttons->addWidget(m_connect);
    column->addLayout(buttons);

    auto save = [this] {
        QStringList list;
        for (int i = 0; i < m_favorites->count(); ++i)
            list << m_favorites->item(i)->text();
        QSettings().setValue(QStringLiteral("Go/Servers"), list);
    };
    auto refresh = [this] {
        const bool any = !m_address->text().trimmed().isEmpty();
        m_add->setEnabled(any);
        m_connect->setEnabled(any);
        m_remove->setEnabled(!m_favorites->selectedItems().isEmpty());
    };
    connect(m_address, &QLineEdit::textChanged, this, refresh);
    connect(m_favorites, &QListWidget::itemSelectionChanged, this, refresh);
    connect(m_add, &QPushButton::clicked, this, [this, save] {
        const QString address = m_address->text().trimmed();
        if (!m_favorites->findItems(address, Qt::MatchExactly).isEmpty())
            return;
        m_favorites->addItem(address);
        save();
    });
    connect(m_remove, &QPushButton::clicked, this, [this, save] {
        qDeleteAll(m_favorites->selectedItems());
        save();
    });
    connect(m_favorites, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) { m_address->setText(item->text()); });
    connect(m_favorites, &QListWidget::itemDoubleClicked, this, [this] { connectNow(); });
    // The Network folder holds what gvfs has mounted.
    browse->setEnabled(QFileInfo(QStringLiteral("/run/user/%1/gvfs").arg(getuid())).isDir());
    connect(browse, &QPushButton::clicked, this, [this] { emit browsed(); });
    connect(help, &QAbstractButton::clicked, this, [this] { Panels::showHelp(this); });
    connect(m_connect, &QPushButton::clicked, this, &ConnectDialog::connectNow);
    connect(m_recent, &AquaPopup::activated, this, [this](int index) {
        const QString address = m_recent->item(index).data.toString();
        if (!address.isEmpty()) {
            m_address->setText(address);
        } else if (index > 0) {
            // Option clears without asking.
            if (QApplication::keyboardModifiers() == Qt::AltModifier ||
                Alerts::confirm(this, tr("Are you sure you want to clear the list of recent servers?"),
                                tr("You can’t undo this action."), tr("OK")))
                QSettings().remove(QStringLiteral("Go/Recent Servers"));
            listRecent();
        }
    });
    listRecent();
    refresh();
    m_address->setFocus();
    body()->setMinimumSize(501, 267);
    adjustSize();
    body()->setMinimumSize(353, 217);
}

void ConnectDialog::listRecent()
{
    const QIcon clock = FileUtil::themeIcon(QStringLiteral("document-open-recent"), QStringLiteral("document-open"));
    const QIcon server = FileUtil::themeIcon(QStringLiteral("network-server"), QStringLiteral("folder-remote"));
    const QStringList recent = QSettings().value(QStringLiteral("Go/Recent Servers")).toStringList();
    QVector<AquaPopup::Item> items{{clock, QString(), {}, false}, {{}, tr("Recent Servers"), {}, false, false}};
    for (const QString &address : recent)
        items.append({server, address, address, false});
    items.append({{}, {}, {}, true});
    items.append({{}, tr("Clear Recent Servers…"), {}, false, !recent.isEmpty()});
    m_recent->setItems(items, 0);
}

void ConnectDialog::connectNow()
{
    QString address = m_address->text().trimmed();
    if (address.isEmpty())
        return;
    if (!address.contains(QLatin1String("://")))
        address.prepend(QStringLiteral("smb://"));
    const QUrl url(address);
    static const QStringList known{QStringLiteral("smb"), QStringLiteral("afp"), QStringLiteral("nfs"), QStringLiteral("ftp"),
                                   QStringLiteral("ftps"), QStringLiteral("sftp"), QStringLiteral("dav"), QStringLiteral("davs"),
                                   QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("vnc")};
    if (!url.isValid() || url.host().isEmpty() || !known.contains(url.scheme())) {
        Alerts::warning(this, tr("The text entered doesn’t appear to be a recognized URL format."),
                        tr("URLs should begin with %1.").arg(QStringLiteral("smb://, afp://, nfs://, ftp://, sftp://, dav://")));
        return;
    }
    if (url.scheme() == QLatin1String("vnc")) { // Screen Sharing's
        QDesktopServices::openUrl(url);
        accept();
        return;
    }
    if (url.scheme().startsWith(QLatin1String("http"))) // a WebDAV server
        address.replace(0, 4, QStringLiteral("dav"));
    setEnabled(false);
    QPointer<ConnectDialog> self(this);
    Servers::connectTo(this, address, [self](const QString &mount) {
        if (!self)
            return;
        self->setEnabled(true);
        if (!mount.isEmpty())
            emit self->connected(mount);
        self->accept();
    }, [self] {
        if (self)
            self->setEnabled(true);
    });
}

namespace Panels {
void showAbout(QWidget *parent)
{
    auto *about = new MacDialog(parent);
    about->setAttribute(Qt::WA_DeleteOnClose);
    about->setWindowTitle(QString());
    auto *v = new QVBoxLayout(about->body());
    v->setContentsMargins(40, 16, 40, 22);
    v->setSpacing(4);
    auto *icon = new QLabel(about->body());
    QIcon appIcon = QApplication::windowIcon();
    if (appIcon.isNull())
        appIcon = FileUtil::themeIcon(QStringLiteral("darwinism-finder"), QStringLiteral("system-file-manager"));
    icon->setPixmap(appIcon.pixmap(64, 64));
    icon->setAlignment(Qt::AlignCenter);
    v->addWidget(icon);
    v->addSpacing(6);
    auto *name = new QLabel(QApplication::translate("Finder", "Finder"), about->body());
    name->setFont(Theme::font(14, true));
    name->setAlignment(Qt::AlignCenter);
    v->addWidget(name);
    auto *version = new QLabel(QApplication::translate("Finder", "Version %1").arg(QApplication::applicationVersion()), about->body());
    version->setFont(Theme::font(11));
    version->setAlignment(Qt::AlignCenter);
    v->addWidget(version);
    v->addSpacing(8);
    auto *blurb = new QLabel(QApplication::translate("Finder", "A Mavericks-style file manager for Darwinism."), about->body());
    blurb->setFont(Theme::font(10));
    blurb->setAlignment(Qt::AlignCenter);
    v->addWidget(blurb);
    about->show();
}

// TClipboardController: what is on the clipboard, and what that is.
void showClipboard(QWidget *parent)
{
    static QPointer<MacDialog> shown;
    if (shown) {
        shown->raise();
        shown->activateWindow();
        return;
    }
    shown = new MacDialog(parent, true);
    shown->setAttribute(Qt::WA_DeleteOnClose);
    shown->setWindowTitle(QApplication::translate("Finder", "Clipboard"));
    shown->resize(420, 260);
    auto *v = new QVBoxLayout(shown->body());
    v->setContentsMargins(10, 10, 10, 6);
    auto *content = new QLabel(shown->body());
    content->setTextFormat(Qt::PlainText);
    content->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    content->setWordWrap(true);
    content->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    auto *status = new QLabel(shown->body());
    status->setFont(Theme::font(11));
    status->setAlignment(Qt::AlignCenter);
    v->addWidget(content, 1);
    v->addWidget(status);
    auto update = [content, status] {
        const QMimeData *held = QApplication::clipboard()->mimeData();
        QString type = QApplication::translate("Finder", "none");
        content->clear();
        if (held && held->hasUrls()) {
            QStringList names;
            for (const QUrl &url : held->urls())
                names << (url.isLocalFile() ? FileUtil::displayName(QFileInfo(url.toLocalFile())) : url.toString());
            content->setText(names.join(QLatin1Char('\n')));
            type = QApplication::translate("Finder", "text / items");
        } else if (held && held->hasImage()) {
            const QImage image = qvariant_cast<QImage>(held->imageData());
            if (!image.isNull())
                content->setPixmap(QPixmap::fromImage(image.width() > 400 || image.height() > 200
                                                          ? image.scaled(400, 200, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                                          : image));
            type = QApplication::translate("Finder", "picture");
        } else if (held && held->hasText()) {
            content->setText(held->text().left(20000));
            type = QApplication::translate("Finder", "text");
        }
        status->setText(QApplication::translate("Finder", "Clipboard contents: %1").arg(type));
    };
    QObject::connect(QApplication::clipboard(), &QClipboard::dataChanged, shown.data(), update);
    update();
    shown->show();
}

void showHelp(QWidget *parent)
{
    auto *dlg = new MacDialog(parent, true);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setLightsEnabled(true, true, true);
    dlg->setWindowTitle(QApplication::translate("Finder", "Finder Help"));
    auto *v = new QVBoxLayout(dlg->body());
    v->setContentsMargins(0, 0, 0, 0);
    auto *text = new QTextBrowser(dlg->body());
    text->setFrameShape(QFrame::NoFrame);
    const QList<QPair<const char *, const char *>> keys = {
        {"Ctrl+N", "New Finder window"},       {"Ctrl+T", "New tab"},
        {"Ctrl+Shift+N", "New folder"},        {"Ctrl+W", "Close tab or window"},
        {"Ctrl+O / Ctrl+Down", "Open"},        {"Ctrl+Up", "Enclosing folder"},
        {"Ctrl+[ / Ctrl+]", "Back / Forward"}, {"Ctrl+1 … 4", "Icons, List, Columns, Cover Flow"},
        {"Return or F2", "Rename"},            {"Space / Ctrl+Y", "Quick Look"},
        {"Ctrl+I", "Get Info"},                {"Ctrl+D", "Duplicate"},
        {"Ctrl+L", "Make alias"},              {"Ctrl+R", "Show original"},
        {"Delete / Ctrl+Backspace", "Move to Trash"}, {"Shift+Delete", "Delete immediately"},
        {"Ctrl+Z", "Undo"},                    {"Ctrl+C / X / V", "Copy, cut, paste"},
        {"Ctrl+Alt+V", "Move item here"},      {"Ctrl+F", "Find"},
        {"Ctrl+J", "Show view options"},       {"Ctrl+,", "Preferences"},
        {"Ctrl+Shift+.  or Ctrl+H", "Show hidden files"}, {"Ctrl+Shift+G", "Go to folder"},
        {"Ctrl+K", "Connect to server"},       {"Ctrl+Shift+H / D / O / A / C / F", "Home, Desktop, Documents, Applications, Computer, All My Files"},
        {"Ctrl+Alt+L", "Downloads"},           {"Ctrl+Shift+Backspace", "Empty Trash"},
    };
    QString html = QStringLiteral("<h3>%1</h3><table cellpadding=3>").arg(QApplication::translate("Finder", "Keyboard shortcuts"));
    for (const auto &k : keys)
        html += QStringLiteral("<tr><td><b>%1</b></td><td>%2</td></tr>")
                    .arg(QString::fromUtf8(k.first), QApplication::translate("Finder", k.second));
    html += QStringLiteral("</table>");
    text->setHtml(html);
    v->addWidget(text);
    dlg->resize(460, 520);
    dlg->show();
}

bool editTags(QWidget *parent, const QStringList &paths)
{
    if (paths.isEmpty())
        return false;
    QStringList common = FileUtil::tags(paths.first());
    for (const QString &p : paths.mid(1)) {
        const QStringList t = FileUtil::tags(p);
        common.erase(std::remove_if(common.begin(), common.end(), [&](const QString &x) { return !t.contains(x); }), common.end());
    }
    bool ok = false;
    const QString text = Alerts::getText(parent, QApplication::translate("Finder", "Tags"), QApplication::translate("Finder", "Tags (separate with commas):"), common.join(QStringLiteral(", ")), &ok);
    if (!ok)
        return false;
    QStringList wanted;
    for (const QString &t : text.split(QLatin1Char(','), Qt::SkipEmptyParts))
        if (!t.trimmed().isEmpty())
            wanted << t.trimmed();
    for (const QString &p : paths) {
        QStringList t = FileUtil::tags(p);
        for (const QString &c : common)
            if (!wanted.contains(c))
                t.removeAll(c);
        for (const QString &w : wanted)
            if (!t.contains(w))
                t << w;
        FileUtil::setTags(p, t);
    }
    return true;
}
}
