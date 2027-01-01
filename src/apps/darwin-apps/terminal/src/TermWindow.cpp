#include "TermWindow.h"
#include "AquaFileDialog.h"
#include "Prefs.h"
#include "TermView.h"

#include "AquaApp.h"
#include "AquaPaint.h"
#include "AquaTheme.h"
#include "AquaWidgets.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QContextMenuEvent>
#include <QDesktopServices>
#include <QDir>
#include <QFileIconProvider>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

#include <memory>

using namespace Aqua;

static QList<TermWindow *> s_windows;

// The word a man-page item acts on: the first whitespace-delimited token of
// the first selected line (the “%@” forms in Localizable.strings).
static QString selectedWord(TermView *t)
{
    if (!t || !t->hasSelection())
        return QString();
    return t->selectedText().section(QLatin1Char('\n'), 0, 0).trimmed()
        .section(QRegularExpression(QStringLiteral("\\s+")), 0, 0);
}

TabStrip::TabStrip(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setFixedHeight(23);
    connect(&Theme::instance(), &Theme::changed, this, qOverload<>(&QWidget::update));
}

void TabStrip::setTabs(const QStringList &titles, int current, const QList<bool> &bells)
{
    m_titles = titles;
    m_current = current;
    m_bells = bells;
    update();
}

QRectF TabStrip::plusRect() const
{
    return QRectF(width() - 24, 0, 24, height());
}

QRectF TabStrip::tabRect(int i) const
{
    const qreal w = (width() - 24) / qreal(qMax(1, int(m_titles.size())));
    return QRectF(i * w, 0, w, height());
}

QRectF TabStrip::closeRect(int i) const
{
    const QRectF r = tabRect(i);
    return QRectF(r.left() + 7, r.center().y() - 6.5, 13, 13);
}

void TabStrip::paintEvent(QPaintEvent *)
{
    const Colors &c = Theme::c();
    const bool active = window()->isActiveWindow();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor top = c.dark ? QColor(44, 44, 46) : (active ? QColor(152, 152, 152) : QColor(196, 196, 196));
    const QColor bottom = c.dark ? QColor(56, 56, 58) : (active ? QColor(171, 171, 171) : QColor(212, 212, 212));
    Paint::vgradient(p, rect(), top, bottom);
    p.fillRect(QRectF(0, 0, width(), 1), c.dark ? QColor(20, 20, 20) : QColor(active ? 104 : 150, active ? 104 : 150, active ? 104 : 150));
    p.fillRect(QRectF(0, height() - 1, width(), 1), c.dark ? QColor(20, 20, 20) : QColor(active ? 81 : 140, active ? 81 : 140, active ? 81 : 140));
    QFont f = Theme::font(11);
    p.setFont(f);
    for (int i = 0; i < m_titles.size(); ++i) {
        const QRectF r = tabRect(i);
        if (i == m_current) {
            const QColor st = c.dark ? QColor(74, 74, 76) : (active ? c.barBottom : c.barBottomInactive);
            const QColor sb = c.dark ? QColor(66, 66, 68) : st.darker(104);
            Paint::vgradient(p, r.adjusted(0, 0, 0, -1), st, sb);
        } else if (i == m_hover) {
            p.fillRect(r.adjusted(0, 1, 0, -1), QColor(255, 255, 255, c.dark ? 14 : 30));
        }
        if (i > 0) {
            p.fillRect(QRectF(r.left(), 1, 1, height() - 2), c.dark ? QColor(20, 20, 20) : QColor(active ? 111 : 160, active ? 111 : 160, active ? 111 : 160));
        }
        QString t = m_titles[i];
        if (i < m_bells.size() && m_bells[i])
            t = QStringLiteral("\U0001F514 ") + t;
        const QColor text = c.dark ? QColor(220, 220, 220) : (active ? QColor(30, 30, 30) : QColor(90, 90, 90));
        const QRectF tr = r.adjusted(24, 0, -24, 0);
        p.setPen(Qt::NoPen);
        Paint::embossText(p, tr, Qt::AlignCenter, QFontMetrics(f).elidedText(t, Qt::ElideMiddle, int(tr.width())), text,
                          c.dark ? QColor(0, 0, 0, 120) : QColor(255, 255, 255, 110));
        if (i == m_hover) {
            const QRectF cr = closeRect(i);
            p.setPen(Qt::NoPen);
            p.setBrush(m_hoverClose ? QColor(0, 0, 0, m_pressClose == i ? 150 : 100) : QColor(0, 0, 0, 0));
            p.drawEllipse(cr);
            p.setPen(QPen(m_hoverClose ? QColor(240, 240, 240) : (c.dark ? QColor(200, 200, 200) : QColor(70, 70, 70)), 1.5));
            const QRectF x = cr.adjusted(4, 4, -4, -4);
            p.drawLine(x.topLeft(), x.bottomRight());
            p.drawLine(x.topRight(), x.bottomLeft());
        }
    }
    const QRectF pr = plusRect();
    p.fillRect(QRectF(pr.left(), 1, 1, height() - 2), c.dark ? QColor(20, 20, 20) : QColor(111, 111, 111));
    p.setPen(QPen(c.dark ? QColor(200, 200, 200) : QColor(60, 60, 60), 1.6));
    const QPointF ctr = pr.center();
    p.drawLine(QPointF(ctr.x() - 4.5, ctr.y()), QPointF(ctr.x() + 4.5, ctr.y()));
    p.drawLine(QPointF(ctr.x(), ctr.y() - 4.5), QPointF(ctr.x(), ctr.y() + 4.5));
}

void TabStrip::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const QPointF pos = e->position();
    if (plusRect().contains(pos)) {
        emit newTabRequested();
        return;
    }
    for (int i = 0; i < m_titles.size(); ++i) {
        if (closeRect(i).contains(pos) && i == m_hover) {
            m_pressClose = i;
            update();
            return;
        }
        if (tabRect(i).contains(pos)) {
            emit activated(i);
            return;
        }
    }
}

void TabStrip::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_pressClose >= 0 && closeRect(m_pressClose).contains(e->position())) {
        const int i = m_pressClose;
        m_pressClose = -1;
        emit closeRequested(i);
    }
    m_pressClose = -1;
    update();
}

void TabStrip::mouseMoveEvent(QMouseEvent *e)
{
    int h = -1;
    for (int i = 0; i < m_titles.size(); ++i)
        if (tabRect(i).contains(e->position()))
            h = i;
    const bool hc = h >= 0 && closeRect(h).contains(e->position());
    if (h != m_hover || hc != m_hoverClose) {
        m_hover = h;
        m_hoverClose = hc;
        update();
    }
}

void TabStrip::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (!plusRect().contains(e->position()))
        for (int i = 0; i < m_titles.size(); ++i)
            if (tabRect(i).contains(e->position()))
                return;
    emit newTabRequested();
}

void TabStrip::contextMenuEvent(QContextMenuEvent *e)
{
    int at = -1;
    for (int i = 0; i < m_titles.size(); ++i)
        if (tabRect(i).contains(e->pos()))
            at = i;
    emit menuWanted(at, e->globalPos());
}

void TabStrip::leaveEvent(QEvent *)
{
    m_hover = -1;
    m_hoverClose = false;
    update();
}

TermWindow::TermWindow(const QString &profile, const QString &dir, const QString &command)
{
    setAttribute(Qt::WA_DeleteOnClose);
    s_windows << this;
    titleBar()->setToolbarVisible(false);
    titleBar()->setTextured(true);
    auto *body = new QWidget;
    auto *v = new QVBoxLayout(body);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    m_tabs = new TabStrip;
    m_tabs->hide();
    m_stack = new QStackedWidget;
    v->addWidget(m_tabs);
    v->addWidget(m_stack, 1);
    setCentralWidget(body);
    connect(m_tabs, &TabStrip::activated, this, &TermWindow::selectTab);
    connect(m_tabs, &TabStrip::closeRequested, this, [this](int i) {
        if (auto *tv = qobject_cast<TermView *>(m_stack->widget(i)))
            closeTab(tv);
    });
    connect(m_tabs, &TabStrip::newTabRequested, this, [this] { addTab(); });
    connect(m_tabs, &TabStrip::menuWanted, this, [this](int index, const QPoint &at) {
        auto *tab = qobject_cast<TermView *>(m_stack->widget(index));
        const std::unique_ptr<QMenu> menu(tab ? tabMenu(tab) : edgeMenu());
        menu->exec(at);
    });
    connect(m_stack, &QStackedWidget::currentChanged, this, [this] {
        updateTitle();
        updateTabs();
        if (TermView *t = current())
            t->setFocus();
        Inspector::instance()->follow(this);
    });

    buildMenus();
    addTab(profile, dir, command);
    publishMenus();
    layout()->activate();
    const QMargins m = layout()->contentsMargins();
    restoreFrame(QString(), sizeHint().shrunkBy(m));
    if (s_windows.size() > 1) {
        if (TermWindow *prev = s_windows.at(s_windows.size() - 2))
            move(prev->pos() + QPoint(22, 22));
    }
}

TermWindow::~TermWindow()
{
    s_windows.removeAll(this);
}

TermWindow *TermWindow::active()
{
    if (auto *w = qobject_cast<TermWindow *>(QApplication::activeWindow()))
        return w;
    for (int i = s_windows.size() - 1; i >= 0; --i)
        if (s_windows[i]->isVisible())
            return s_windows[i];
    return nullptr;
}

QList<TermWindow *> TermWindow::all()
{
    return s_windows;
}

TermView *TermWindow::current() const
{
    return qobject_cast<TermView *>(m_stack->currentWidget());
}

QList<TermView *> TermWindow::views() const
{
    QList<TermView *> l;
    for (int i = 0; i < m_stack->count(); ++i)
        if (auto *t = qobject_cast<TermView *>(m_stack->widget(i)))
            l << t;
    return l;
}

TermView *TermWindow::addTab(const QString &profileName, const QString &dir, const QString &command)
{
    QString name = profileName;
    if (name.isEmpty()) {
        name = (Prefs::newTabsSameSettings() && current()) ? current()->profileName() : Profiles::instance().defaultName();
    }
    QString cwd = dir;
    if (cwd.isEmpty() && current() && Prefs::newTabsSameDirectory())
        cwd = current()->workingDirectory();
    auto *tv = new TermView(Profiles::instance().get(name));
    if (current())
        tv->resize(current()->size());
    m_stack->addWidget(tv);
    connect(tv, &TermView::titleChanged, this, [this] {
        updateTitle();
        updateTabs();
    });
    connect(tv, &TermView::bell, this, &TermWindow::updateTabs);
    connect(tv, &TermView::gridChanged, this, &TermWindow::updateTitle);
    connect(tv, &TermView::panesChanged, this, &TermWindow::updateMenus);
    connect(tv, &TermView::selectionChanged, this, &TermWindow::updateMenus);
    connectMenus(tv);
    connect(tv, &TermView::finished, this, [this, tv](int, bool clean) {
        const Profile::ExitAction a = tv->profile().onExit;
        if (a == Profile::CloseAlways || (a == Profile::CloseIfClean && clean))
            QTimer::singleShot(0, this, [this, tv] { closeTab(tv, false); });
    });
    if (!tv->start(cwd, command)) {
        alert(this, tr("The shell could not be started."), tr("A new pseudo-terminal could not be opened."), {tr("OK")});
    }
    m_stack->setCurrentWidget(tv);
    if (m_stack->count() > 1)
        showTabBar(true);
    updateTabs();
    tv->setFocus();
    return tv;
}

void TermWindow::closeTab(TermView *v, bool ask)
{
    if (!v)
        return;
    if (m_stack->count() == 1) {
        if (ask) {
            close();
        } else {
            setProperty("noAsk", true);
            close();
        }
        return;
    }
    if (ask && !confirmTerminate({v}, tr("tab")))
        return;
    m_stack->removeWidget(v);
    v->deleteLater();
    if (m_stack->count() == 1 && !m_tabBarForced)
        showTabBar(false);
    updateTabs();
    updateTitle();
}

void TermWindow::selectTab(int index)
{
    if (index >= 0 && index < m_stack->count())
        m_stack->setCurrentIndex(index);
}

void TermWindow::showTabBar(bool on)
{
    if (m_tabs->isVisible() == on)
        return;
    const int dh = m_tabs->height();
    m_tabs->setVisible(on);
    resize(width(), height() + (on ? dh : -dh));
    updateMenus();
}

void TermWindow::fitToGrid()
{
    TermView *t = current();
    if (!t)
        return;
    if (layout())
        layout()->activate();
    if (centralWidget() && centralWidget()->layout())
        centralWidget()->layout()->activate();
    const QSize want = t->sizeForGrid(t->profile().columns, t->profile().rows);
    resize(size() + (want - m_stack->size()));
}

static QIcon folderIcon(const QString &folder)
{
    const QIcon icon = QFileIconProvider().icon(QFileInfo(folder));
    return folder == QDir::homePath() ? QIcon::fromTheme(QStringLiteral("user-home"), icon) : icon;
}

void TermWindow::updateTitle()
{
    if (TermView *t = current()) {
        setTitle(t->title());
        setProxyIcon(t->isFinished() ? QIcon() : folderIcon(t->workingDirectory()));
        setProxyPath(t->isFinished() ? QString() : t->workingDirectory());
    }
    Inspector::instance()->follow(TermWindow::active());
}

void TermWindow::updateTabs()
{
    QStringList titles;
    QList<bool> bells;
    for (TermView *t : views()) {
        titles << t->tabTitle();
        bells << t->bellPending();
    }
    m_tabs->setTabs(titles, m_stack->currentIndex(), bells);
    updateMenus();
}

bool TermWindow::confirmTerminate(const QList<TermView *> &list, const QString &what)
{
    if (Prefs::promptOnClose() == 1)
        return true;
    QStringList procs;
    for (TermView *t : list) {
        if (t->isFinished())
            continue;
        if (Prefs::promptOnClose() == 0 || t->hasRunningProcesses()) {
            QStringList p = t->processes();
            if (!p.isEmpty())
                p.removeFirst();
            // These do not hold a window open on their own.
            if (Prefs::promptOnClose() != 0)
                for (const QString &name : Prefs::processesWithoutPrompt())
                    p.removeAll(name);
            procs << p;
        }
    }
    procs.removeDuplicates();
    if (procs.isEmpty() && Prefs::promptOnClose() != 0)
        return true;
    if (procs.isEmpty())
        procs << tr("the shell");
    const QString msg = tr("Do you want to terminate running processes in this %1?").arg(what);
    const QString info = tr("Closing this %1 will terminate the running processes: %2.").arg(what, procs.join(QStringLiteral(", ")));
    return alert(this, msg, info, {tr("Terminate"), tr("Cancel")}, 1) == 0;
}

void TermWindow::closeEvent(QCloseEvent *e)
{
    if (!property("noAsk").toBool() && !confirmTerminate(views(), tr("window"))) {
        e->ignore();
        return;
    }
    Window::closeEvent(e);
}

void TermWindow::changeEvent(QEvent *e)
{
    Window::changeEvent(e);
    if (e->type() == QEvent::ActivationChange && isActiveWindow()) {
        Inspector::instance()->follow(this);
        if (TermView *t = current())
            t->setFocus();
        updateTabs();
    }
}

void TermWindow::moveTabToNewWindow()
{
    TermView *t = current();
    if (!t || m_stack->count() < 2)
        return;
    m_stack->removeWidget(t);
    disconnect(t, nullptr, this, nullptr);
    auto *w = new TermWindow(QStringLiteral("\x01adopt"));
    TermView *placeholder = w->current();
    w->m_stack->addWidget(t);
    connect(t, &TermView::titleChanged, w, [w] {
        w->updateTitle();
        w->updateTabs();
    });
    connect(t, &TermView::gridChanged, w, &TermWindow::updateTitle);
    connect(t, &TermView::panesChanged, w, &TermWindow::updateMenus);
    connect(t, &TermView::selectionChanged, w, &TermWindow::updateMenus);
    w->connectMenus(t);
    connect(t, &TermView::finished, w, [w, t](int, bool clean) {
        const Profile::ExitAction a = t->profile().onExit;
        if (a == Profile::CloseAlways || (a == Profile::CloseIfClean && clean))
            QTimer::singleShot(0, w, [w, t] { w->closeTab(t, false); });
    });
    w->m_stack->setCurrentWidget(t);
    w->m_stack->removeWidget(placeholder);
    placeholder->deleteLater();
    w->showTabBar(false);
    w->resize(size());
    w->show();
    if (m_stack->count() == 1 && !m_tabBarForced)
        showTabBar(false);
    updateTabs();
}

void TermWindow::mergeAllWindows()
{
    for (TermWindow *w : all()) {
        if (w == this)
            continue;
        for (TermView *t : w->views()) {
            w->m_stack->removeWidget(t);
            disconnect(t, nullptr, w, nullptr);
            m_stack->addWidget(t);
            connect(t, &TermView::titleChanged, this, [this] {
                updateTitle();
                updateTabs();
            });
            connect(t, &TermView::gridChanged, this, &TermWindow::updateTitle);
            connect(t, &TermView::panesChanged, this, &TermWindow::updateMenus);
            connect(t, &TermView::finished, this, [this, t](int, bool clean) {
                const Profile::ExitAction a = t->profile().onExit;
                if (a == Profile::CloseAlways || (a == Profile::CloseIfClean && clean))
                    QTimer::singleShot(0, this, [this, t] { closeTab(t, false); });
            });
        }
        w->setProperty("noAsk", true);
        w->close();
    }
    if (m_stack->count() > 1)
        showTabBar(true);
    updateTabs();
}

// saveTextAs: / saveSelectedTextAs: — the Shell menu titles are
// "Export Text As…" / "Export Selected Text As…" (MainMenu.nib).
void TermWindow::saveText(bool selection)
{
    TermView *t = current();
    if (!t || (selection && !t->hasSelection()))
        return;
    const QString path = Aqua::getSaveFileName(this, selection ? tr("Export Selected Text As…") : tr("Export Text As…"),
                                                      QDir::homePath() + QLatin1Char('/') + t->tabTitle() + QStringLiteral(".txt"));
    if (path.isEmpty())
        return;
    QSaveFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write((selection ? t->selectedText() + QLatin1Char('\n') : t->allText()).toUtf8());
        f.commit();
    }
}

// printTerminal: prints the whole buffer; printTerminalSelection: only the
// selection (a separate menu item, disabled without one).
void TermWindow::printText(bool selectionOnly)
{
    TermView *t = current();
    if (!t || (selectionOnly && !t->hasSelection()))
        return;
    QPrinter printer;
    QPrintDialog dlg(&printer, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    QTextDocument doc;
    QFont f = t->profile().font();
    f.setPointSizeF(9);
    doc.setDefaultFont(f);
    doc.setPlainText(selectionOnly ? t->selectedText() : t->allText());
    doc.print(&printer);
}

// selectTitleField: reveals the Inspector and focuses its title field rather
// than opening a dialog.
void TermWindow::editTitle()
{
    Inspector *i = Inspector::instance();
    i->follow(this);
    i->show();
    i->raise();
    i->focusTitleField();
}

// _cycleWindows: focuses the next Terminal window.
void TermWindow::cycleThroughWindows()
{
    if (s_windows.size() < 2)
        return;
    const int i = s_windows.indexOf(this);
    TermWindow *w = s_windows.at((i + 1) % s_windows.size());
    w->showNormal();
    w->raise();
    w->activateWindow();
}

// openManPageForSelection: / searchManPagesForSelection: run man in a new
// window; on Linux man(1) and man -k serve the same purpose.
void TermWindow::openManPage(const QString &word, bool index)
{
    if (word.isEmpty())
        return;
    const QString cmd = (index ? QStringLiteral("man -k ") : QStringLiteral("man "))
                        + TermView::escapePath(word, true);
    auto *w = new TermWindow(QString(), QString(), cmd);
    w->show();
}

void TermWindow::connectMenus(TermView *tab)
{
    connect(tab, &TermView::textMenuWanted, this, [this](const QPoint &at, const TermView::Target &target) {
        const std::unique_ptr<QMenu> menu(textMenu(target));
        menu->exec(at);
    });
    connect(tab, &TermView::edgeMenuWanted, this, [this](const QPoint &at) {
        const std::unique_ptr<QMenu> menu(edgeMenu());
        menu->exec(at);
    });
}

// -[TTView menuForEvent:] (docs/re/RE_SPEC_Terminal.md, "Context menus").
QMenu *TermWindow::textMenu(const TermView::Target &target)
{
    auto *menu = new QMenu(this);
    const QString word = target.text.section(QLatin1Char('\n'), 0, 0);
    if (!target.text.isEmpty()) {
        const bool address = target.url.isValid();
        if (address)
            menu->addAction(tr("Open URL"), this, [url = target.url] { QDesktopServices::openUrl(url); });
        if (!target.folder.isEmpty()) {
            menu->addAction(tr("New Window at Folder"), this, [folder = target.folder] { (new TermWindow(QString(), folder))->show(); });
            menu->addAction(tr("New Tab at Folder"), this, [this, folder = target.folder] { addTab(QString(), folder); });
        } else if (!address) {
            menu->addAction(tr("Open man Page"), this, [word] { openManPage(word, false); });
        }
        if (!address)
            menu->addAction(tr("Search man Page Index"), this, [word] { openManPage(word, true); });
        menu->addSeparator();
        constexpr int longest = 24;
        QAction *lookUp = menu->addAction((target.text.size() <= longest ? tr("Look Up “%1”") : tr("Look Up “%1…”"))
                                              .arg(target.text.left(longest).replace(QLatin1Char('&'), QLatin1String("&&"))));
        // There is no Dictionary to ask.
        lookUp->setEnabled(false);
        menu->addAction(tr("Search with %1").arg(QStringLiteral("Google")), this, [text = target.text] {
            QUrl url(QStringLiteral("https://www.google.com/search"));
            QUrlQuery query;
            query.addQueryItem(QStringLiteral("q"), QString::fromLatin1(QUrl::toPercentEncoding(text)));
            url.setQuery(query);
            QDesktopServices::openUrl(url);
        });
        menu->addSeparator();
    }
    QAction *copy = menu->addAction(tr("Copy"), this, [this] {
        if (current())
            current()->copy();
    });
    copy->setEnabled(current() && current()->hasSelection());
    QAction *paste = menu->addAction(tr("Paste"), this, [this] {
        if (current())
            current()->paste();
    });
    paste->setEnabled(!QApplication::clipboard()->text().isEmpty());
    menu->addSeparator();
    addInspectorItem(menu);
    return menu;
}

QMenu *TermWindow::tabMenu(TermView *tab)
{
    auto *menu = new QMenu(this);
    const QPointer<TermView> kept(tab);
    menu->addAction(tr("New Tab with Settings – %1").arg(tab->profileName()), this, [this, name = tab->profileName()] { addTab(name); });
    QAction *same = menu->addAction(tr("New Tab with Same Command"), this, [this, kept] {
        if (kept)
            addTab(kept->profileName(), kept->workingDirectory(), kept->command());
    });
    same->setEnabled(!tab->command().isEmpty());
    menu->addAction(tr("Inspect Tab"), this, [this, kept] {
        if (kept)
            m_stack->setCurrentWidget(kept);
        showInspector();
    });
    menu->addAction(tr("Close Tab"), this, [this, kept] { closeTab(kept); });
    QAction *others = menu->addAction(tr("Close Other Tabs"), this, [this, kept] {
        QList<TermView *> rest = views();
        rest.removeAll(kept);
        if (!kept || rest.isEmpty() || !confirmTerminate(rest, tr("tab")))
            return;
        for (TermView *one : std::as_const(rest))
            closeTab(one, false);
    });
    others->setEnabled(m_stack->count() > 1);
    QAction *move = menu->addAction(tr("Move Tab to New Window"), this, [this, kept] {
        if (!kept)
            return;
        m_stack->setCurrentWidget(kept);
        moveTabToNewWindow();
    });
    move->setEnabled(m_stack->count() > 1);
    return menu;
}

QMenu *TermWindow::edgeMenu()
{
    auto *menu = new QMenu(this);
    menu->addMenu(m_newTabMenu);
    addInspectorItem(menu);
    return menu;
}

// toggleProfileInspector:
void TermWindow::addInspectorItem(QMenu *menu)
{
    const bool shown = Inspector::instance()->isVisible();
    menu->addAction(shown ? tr("Hide Inspector") : tr("Show Inspector"), this, [this, shown] {
        if (shown)
            Inspector::instance()->hide();
        else
            showInspector();
    });
}

void TermWindow::showInspector()
{
    Inspector *inspector = Inspector::instance();
    inspector->follow(this);
    inspector->show();
    inspector->raise();
}

void TermWindow::newCommand()
{
    bool ok = false;
    const QString cmd = QInputDialog::getText(this, tr("New Command"), tr("Command:"), QLineEdit::Normal, QString(), &ok);
    if (ok && !cmd.trimmed().isEmpty()) {
        auto *w = new TermWindow(QString(), QString(), cmd);
        w->show();
    }
}

void TermWindow::newRemoteConnection()
{
    bool ok = false;
    const QString host = QInputDialog::getText(this, tr("New Remote Connection"), tr("Secure Shell (ssh) to server, as user@host:"),
                                               QLineEdit::Normal, QString(), &ok);
    if (ok && !host.trimmed().isEmpty()) {
        auto *w = new TermWindow(QString(), QString(), QStringLiteral("ssh ") + host.trimmed());
        w->show();
    }
}

void TermWindow::buildMenus()
{
    QMenuBar *bar = menuBar();
    AppInfo info;
    info.name = QStringLiteral("Terminal");
    info.version = QStringLiteral(DARWINISM_APPS_VERSION);
    info.copyright = tr("Darwinism Terminal\nDrawn after Terminal 2.4 for OS X 10.9");
    info.icon = QApplication::windowIcon();
    info.preferences = [] { PrefsWindow::showPrefs(); };
    QMenu *appMenu = addAppMenu(bar, this, info);
    // The shared ⌘H/⌘Q bindings are physical Ctrl+H/Ctrl+Q, which the shell
    // needs (^H backspace, ^Q XON); like Terminal's other conflicting
    // shortcuts they move to Ctrl+Shift (docs/re/RE_SPEC_Terminal.md §3).
    for (QAction *a : appMenu->actions()) {
        if (a->shortcut() == QKeySequence(QStringLiteral("Ctrl+H")))
            a->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+H")));
        else if (a->shortcut() == QKeySequence(QStringLiteral("Ctrl+Q")))
            a->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Q")));
    }

    auto act = [this](QMenu *m, const QString &id, const QString &text, const QKeySequence &key, auto fn) {
        QAction *a = m->addAction(text);
        if (!key.isEmpty())
            a->setShortcut(key);
        a->setShortcutContext(Qt::WindowShortcut);
        connect(a, &QAction::triggered, this, fn);
        addAction(a);
        if (!id.isEmpty())
            m_act.insert(id, a);
        return a;
    };
    auto seq = [](const char *s) { return QKeySequence(QString::fromLatin1(s)); };

    // Menus follow MainMenu.nib order and titles. Shortcut policy (user
    // decision, RE_SPEC_Terminal.md §3): conflicting ⌘X stay on the shipped
    // Ctrl+Shift+X, their ⇧⌘X partners on Ctrl+Shift+Alt+X; safe combinations
    // map directly (⌥⌘X → Ctrl+Alt+X, ⌃⌘X → Ctrl+Meta+X, ⌘+navigation → Ctrl+same).
    QMenu *shell = bar->addMenu(tr("Shell"));
    QMenu *newWin = shell->addMenu(tr("New Window"));
    QMenu *newTab = shell->addMenu(tr("New Tab"));
    m_newTabMenu = newTab;
    auto fillProfiles = [this, seq](QMenu *m, bool tab) {
        const QString def = Profiles::instance().defaultName();
        const QString key = def + QLatin1Char('\n') + Profiles::instance().names().join(QLatin1Char('\n'));
        if (!m->isEmpty() && m->property("profilesKey").toString() == key)
            return;
        m->setProperty("profilesKey", key);
        m->clear();
        // Localizable.strings: "New Window with Settings - %@" (hyphen) but
        // "New Tab with Settings – %@" (en dash).
        const QString title = tab ? tr("New Tab with Settings – %1").arg(def)
                                  : tr("New Window with Settings - %1").arg(def);
        QAction *first = m->addAction(title, this, [this, def, tab] {
            if (tab)
                addTab(def);
            else
                (new TermWindow(Prefs::newWindowsSameSettings() && current() ? current()->profileName() : def,
                                Prefs::newWindowsSameDirectory() && current() ? current()->workingDirectory() : QString()))->show();
        });
        first->setShortcut(seq(tab ? "Ctrl+Shift+T" : "Ctrl+Shift+N"));
        // A submenu item's shortcut does not fire while the menu is closed;
        // associating the same action with the window keeps one shortcut
        // owner (a second action with the same key made it ambiguous).
        addAction(first);
        m->addSeparator();
        for (const QString &n : Profiles::instance().names())
            m->addAction(n, this, [this, n, tab] {
                if (tab)
                    addTab(n);
                else
                    (new TermWindow(n))->show();
            });
    };
    fillProfiles(newWin, false);
    fillProfiles(newTab, true);
    connect(newWin, &QMenu::aboutToShow, this, [=] { fillProfiles(newWin, false); });
    connect(newTab, &QMenu::aboutToShow, this, [=] { fillProfiles(newTab, true); });
    // The submenu's first item carries the shortcut; a second hidden action
    // with the same key made the shortcut ambiguous and it never fired
    // (pinned by newWindowShortcutFires).
    act(shell, QString(), tr("New Command…"), seq("Ctrl+Shift+Alt+N"), [this] { newCommand(); });
    act(shell, QString(), tr("New Remote Connection…"), seq("Ctrl+Shift+Alt+K"), [this] { newRemoteConnection(); });
    shell->addSeparator();
    act(shell, QString(), tr("Close Window"), seq("Ctrl+Shift+Alt+W"), [this] { close(); });
    act(shell, QStringLiteral("closeTab"), tr("Close Tab"), seq("Ctrl+Shift+W"), [this] { closeTab(current()); });
    shell->addSeparator();
    act(shell, QString(), tr("Use Settings as Default"), QKeySequence(), [this] {
        if (current())
            Profiles::instance().setDefaultName(current()->profileName());
    });
    shell->addSeparator();
    act(shell, QString(), tr("Export Text As…"), seq("Ctrl+Shift+S"), [this] { saveText(false); });
    act(shell, QStringLiteral("saveSel"), tr("Export Selected Text As…"), seq("Ctrl+Shift+Alt+S"), [this] { saveText(true); });
    shell->addSeparator();
    act(shell, QStringLiteral("inspector"), tr("Show Inspector"), seq("Ctrl+Shift+I"), [this] {
        // toggleInspectorPanel:
        if (Inspector::instance()->isVisible())
            Inspector::instance()->hide();
        else
            showInspector();
    });
    act(shell, QString(), tr("Edit Title"), seq("Ctrl+Shift+Alt+I"), [this] { editTitle(); });
    shell->addSeparator();
    act(shell, QString(), tr("Send Reset"), seq("Ctrl+Shift+R"), [this] {
        if (current())
            current()->reset(false);
    });
    act(shell, QString(), tr("Send Hard Reset"), seq("Ctrl+Alt+R"), [this] {
        if (current())
            current()->reset(true);
    });
    shell->addSeparator();
    act(shell, QStringLiteral("printSel"), tr("Print Selection…"), seq("Ctrl+Alt+P"), [this] { printText(true); });
    act(shell, QString(), tr("Print…"), seq("Ctrl+Shift+P"), [this] { printText(false); });

    QMenu *edit = bar->addMenu(tr("Edit"));
    // undo:/redo:/cut: are first-responder actions in the original: they
    // apply to a focused text field, never to the terminal screen.
    auto focusedLineEdit = []() -> QLineEdit * {
        return qobject_cast<QLineEdit *>(QApplication::focusWidget());
    };
    act(edit, QStringLiteral("undo"), tr("Undo"), seq("Ctrl+Shift+Z"), [focusedLineEdit] {
        if (QLineEdit *e = focusedLineEdit())
            e->undo();
    });
    act(edit, QStringLiteral("redo"), tr("Redo"), seq("Ctrl+Shift+Alt+Z"), [focusedLineEdit] {
        if (QLineEdit *e = focusedLineEdit())
            e->redo();
    });
    edit->addSeparator();
    act(edit, QStringLiteral("cut"), tr("Cut"), seq("Ctrl+Shift+X"), [focusedLineEdit] {
        if (QLineEdit *e = focusedLineEdit())
            e->cut();
    });
    act(edit, QStringLiteral("copy"), tr("Copy"), seq("Ctrl+Shift+C"), [this] {
        if (current())
            current()->copy();
    });
    act(edit, QStringLiteral("paste"), tr("Paste"), seq("Ctrl+Shift+V"), [this] {
        if (current())
            current()->paste();
    });
    act(edit, QStringLiteral("pasteEsc"), tr("Paste Escaped Text"), seq("Ctrl+Meta+V"), [this] {
        if (current())
            current()->pasteEscaped(false);
    });
    act(edit, QStringLiteral("pasteSel"), tr("Paste Selection"), seq("Ctrl+Shift+Alt+V"), [this] {
        if (current())
            current()->pasteSelection();
    });
    act(edit, QStringLiteral("pasteSelEsc"), tr("Paste Escaped Selection"), seq("Ctrl+Meta+Shift+V"), [this] {
        if (current())
            current()->pasteEscaped(true);
    });
    act(edit, QString(), tr("Select All"), seq("Ctrl+Shift+A"), [this] {
        if (current())
            current()->selectAll();
    });
    edit->addSeparator();
    act(edit, QString(), tr("Clear All"), seq("Ctrl+Shift+K"), [this] {
        if (current())
            current()->clearAll();
    });
    act(edit, QString(), tr("Clear Scrollback"), seq("Ctrl+Alt+K"), [this] {
        if (current())
            current()->clearScrollback();
    });
    edit->addSeparator();
    QMenu *find = edit->addMenu(tr("Find"));
    act(find, QString(), tr("Find…"), seq("Ctrl+Shift+F"), [] { TermFindPanel::instance()->showPanel(); });
    act(find, QString(), tr("Find Next"), seq("Ctrl+Shift+G"), [] { TermFindPanel::instance()->findNext(false); });
    act(find, QString(), tr("Find Previous"), seq("Ctrl+Shift+Alt+G"), [] { TermFindPanel::instance()->findNext(true); });
    act(find, QString(), tr("Use Selection for Find"), seq("Ctrl+Shift+E"), [] { TermFindPanel::instance()->useSelection(); });
    act(find, QStringLiteral("jumpSel"), tr("Jump to Selection"), seq("Ctrl+Shift+J"), [this] {
        if (current())
            current()->centerSelectionInVisibleArea();
    });
    edit->addSeparator();
    act(edit, QString(), tr("Special Characters…"), QKeySequence(), [] {
        QProcess::startDetached(QStringLiteral("gnome-characters"), {});
    });

    QMenu *view = bar->addMenu(tr("View"));
    act(view, QStringLiteral("tabBar"), tr("Show Tab Bar"), seq("Ctrl+Shift+Alt+T"), [this] {
        m_tabBarForced = !m_tabs->isVisible();
        showTabBar(!m_tabs->isVisible());
    });
    view->addSeparator();
    act(view, QStringLiteral("splitPane"), tr("Split Pane"), seq("Ctrl+Shift+D"), [this] {
        if (current())
            current()->splitPane(current()->chosenPane());
    });
    act(view, QStringLiteral("closePane"), tr("Close Split Pane"), seq("Ctrl+Shift+Alt+D"), [this] {
        if (current())
            current()->closePane(current()->chosenPane());
    });
    view->addSeparator();
    act(view, QString(), tr("Bigger"), seq("Ctrl++"), [this] {
        if (current())
            current()->zoomFont(1);
    });
    act(view, QString(), tr("Smaller"), seq("Ctrl+-"), [this] {
        if (current())
            current()->zoomFont(-1);
    });
    view->addSeparator();
    act(view, QString(), tr("Scroll to Top"), seq("Ctrl+Home"), [this] {
        if (current())
            current()->scrollToTop();
    });
    act(view, QString(), tr("Scroll to Bottom"), seq("Ctrl+End"), [this] {
        if (current())
            current()->scrollToBottom();
    });
    view->addSeparator();
    act(view, QString(), tr("Page Up"), seq("Ctrl+PgUp"), [this] {
        if (current())
            current()->scrollPages(-1);
    });
    act(view, QString(), tr("Page Down"), seq("Ctrl+PgDown"), [this] {
        if (current())
            current()->scrollPages(1);
    });
    view->addSeparator();
    act(view, QString(), tr("Line Up"), seq("Ctrl+Up"), [this] {
        if (current())
            current()->scrollLines(-1);
    });
    act(view, QString(), tr("Line Down"), seq("Ctrl+Down"), [this] {
        if (current())
            current()->scrollLines(1);
    });
    view->addSeparator();
    act(view, QStringLiteral("fullScreen"), tr("Enter Full Screen"), seq("Ctrl+Meta+F"), [this] {
        // toggleFullScreen:
        if (isFullScreen())
            showNormal();
        else
            showFullScreen();
    });

    // Shared Window menu: Minimize, Zoom, sep, Bring All to Front, sep, list.
    // MainMenu.nib order: Minimize, Zoom, Cycle Through Windows, sep, [window
    // groups — not ported yet], Return to Default Size, sep, tab items, sep,
    // Bring All to Front. ⌘M is physical Ctrl+M (^M = Return), so Minimize
    // moves to Ctrl+Shift+M with the other conflicting shortcuts.
    QMenu *win = addWindowMenu(bar, this);
    const QList<QAction *> wa = win->actions();
    QAction *sep1 = wa.value(2);
    QAction *bringToFront = wa.value(3);
    if (wa.value(0)->shortcut() == QKeySequence(QStringLiteral("Ctrl+M")))
        wa.value(0)->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+M")));
    auto *cycle = new QAction(tr("Cycle Through Windows"), this);
    cycle->setShortcut(seq("Ctrl+`"));
    cycle->setShortcutContext(Qt::WindowShortcut);
    connect(cycle, &QAction::triggered, this, &TermWindow::cycleThroughWindows);
    addAction(cycle);
    win->insertAction(sep1, cycle);
    auto *defSize = new QAction(tr("Return to Default Size"), this);
    connect(defSize, &QAction::triggered, this, &TermWindow::fitToGrid);
    addAction(defSize);
    auto *next = new QAction(tr("Select Next Tab"), this);
    next->setShortcut(seq("Ctrl+Shift+]"));
    next->setShortcutContext(Qt::WindowShortcut);
    connect(next, &QAction::triggered, this, [this] { selectTab((m_stack->currentIndex() + 1) % qMax(1, m_stack->count())); });
    addAction(next);
    auto *prev = new QAction(tr("Select Previous Tab"), this);
    prev->setShortcut(seq("Ctrl+Shift+["));
    prev->setShortcutContext(Qt::WindowShortcut);
    connect(prev, &QAction::triggered, this,
            [this] { selectTab((m_stack->currentIndex() + m_stack->count() - 1) % qMax(1, m_stack->count())); });
    addAction(prev);
    auto *moveTab = new QAction(tr("Move Tab to New Window"), this);
    connect(moveTab, &QAction::triggered, this, &TermWindow::moveTabToNewWindow);
    addAction(moveTab);
    m_act.insert(QStringLiteral("moveTab"), moveTab);
    auto *merge = new QAction(tr("Merge All Windows"), this);
    connect(merge, &QAction::triggered, this, &TermWindow::mergeAllWindows);
    addAction(merge);
    win->insertAction(bringToFront, defSize);
    win->insertSeparator(bringToFront);
    win->insertAction(bringToFront, next);
    win->insertAction(bringToFront, prev);
    win->insertAction(bringToFront, moveTab);
    win->insertAction(bringToFront, merge);
    win->insertSeparator(bringToFront);

    QMenu *help = addHelpMenu(bar, QStringLiteral("Terminal"),
                tr("<h2>Terminal Help</h2>"
                   "<p>Terminal gives you a Unix shell. Each window or tab runs its own login shell.</p>"
                   "<p><b>Keys.</b> Control keys go to the shell, so Terminal's own commands use Control-Shift: "
                   "⌃⇧T new tab, ⌃⇧N new window, ⌃⇧C copy, ⌃⇧V paste, ⌃⇧F find, ⌃⇧W close tab. "
                   "Control-Home and Control-End scroll back.</p>"
                   "<p><b>Settings.</b> Terminal &gt; Preferences &gt; Settings holds Basic, Pro, Grass, Homebrew, Man Page, "
                   "Novel, Ocean, Red Sands and Silver Aerogel. Colors that programs choose are adjusted, when needed, "
                   "so that text is always readable on the background.</p>"));
    // Help menu man-page items (MainMenu.nib: openManPageForSelection: /
    // searchManPagesForSelection:, ⌃⌘? and ⌃⌥⌘/). The original runs man in a
    // new window; on Linux man(1) and man -k serve the same purpose.
    auto *manPage = new QAction(tr("Open man Page for Selection"), this);
    manPage->setShortcut(seq("Ctrl+Meta+?"));
    manPage->setShortcutContext(Qt::WindowShortcut);
    connect(manPage, &QAction::triggered, this, [this] { openManPage(selectedWord(current()), false); });
    addAction(manPage);
    m_act.insert(QStringLiteral("manPage"), manPage);
    auto *manIndex = new QAction(tr("Search man Page Index for Selection"), this);
    manIndex->setShortcut(seq("Ctrl+Meta+Alt+/"));
    manIndex->setShortcutContext(Qt::WindowShortcut);
    connect(manIndex, &QAction::triggered, this, [this] { openManPage(selectedWord(current()), true); });
    addAction(manIndex);
    m_act.insert(QStringLiteral("manIndex"), manIndex);
    help->addSeparator();
    help->addAction(manPage);
    help->addAction(manIndex);
    connect(shell, &QMenu::aboutToShow, this, &TermWindow::updateMenus);
    connect(edit, &QMenu::aboutToShow, this, &TermWindow::updateMenus);
    connect(view, &QMenu::aboutToShow, this, &TermWindow::updateMenus);
    connect(help, &QMenu::aboutToShow, this, &TermWindow::updateMenus);
}

void TermWindow::updateMenus()
{
    TermView *t = current();
    const bool sel = t && t->hasSelection();
    if (QAction *a = m_act.value(QStringLiteral("copy")))
        a->setEnabled(sel);
    if (QAction *a = m_act.value(QStringLiteral("saveSel")))
        a->setEnabled(sel);
    if (QAction *a = m_act.value(QStringLiteral("printSel")))
        a->setEnabled(sel);
    if (QAction *a = m_act.value(QStringLiteral("jumpSel")))
        a->setEnabled(t != nullptr);
    if (QAction *a = m_act.value(QStringLiteral("tabBar")))
        a->setText(m_tabs->isVisible() ? tr("Hide Tab Bar") : tr("Show Tab Bar"));
    if (QAction *a = m_act.value(QStringLiteral("splitPane")))
        a->setEnabled(t && t->canBeSplit(t->chosenPane()));
    if (QAction *a = m_act.value(QStringLiteral("closePane")))
        a->setEnabled(t && t->isSplit());
    if (QAction *a = m_act.value(QStringLiteral("moveTab")))
        a->setEnabled(m_stack->count() > 1);
    if (QAction *a = m_act.value(QStringLiteral("fullScreen")))
        a->setText(isFullScreen() ? tr("Exit Full Screen") : tr("Enter Full Screen"));
    // undo:/redo:/cut: are first-responder actions: enabled only while a text
    // field has focus.
    const bool field = qobject_cast<QLineEdit *>(QApplication::focusWidget()) != nullptr;
    for (const char *id : {"undo", "redo", "cut"})
        if (QAction *a = m_act.value(QString::fromLatin1(id)))
            a->setEnabled(field);
    // pasteboardHasText: gates the paste items.
    const bool clip = !QApplication::clipboard()->text().isEmpty();
    const bool selClip = !QApplication::clipboard()->text(QClipboard::Selection).isEmpty() || sel;
    for (const char *id : {"paste", "pasteEsc"})
        if (QAction *a = m_act.value(QString::fromLatin1(id)))
            a->setEnabled(clip);
    for (const char *id : {"pasteSel", "pasteSelEsc"})
        if (QAction *a = m_act.value(QString::fromLatin1(id)))
            a->setEnabled(selClip);
    // The man-page items take the selected word as their title.
    const QString word = selectedWord(t);
    if (QAction *a = m_act.value(QStringLiteral("manPage"))) {
        a->setEnabled(!word.isEmpty());
        a->setText(word.isEmpty() ? tr("Open man Page for Selection")
                                 : tr("Open man Page for “%1”").arg(word));
    }
    if (QAction *a = m_act.value(QStringLiteral("manIndex"))) {
        a->setEnabled(!word.isEmpty());
        a->setText(word.isEmpty() ? tr("Search man Page Index for Selection")
                                 : tr("Search man Page Index for “%1”").arg(word));
    }
}

Inspector *Inspector::instance()
{
    static Inspector *i = new Inspector;
    return i;
}

Inspector::Inspector()
    : Panel(nullptr, true)
{
    setTitle(tr("Inspector"));
    m_tabsWidget = new QTabWidget;
    auto *info = new QWidget;
    auto *f = new QFormLayout(info);
    f->setContentsMargins(12, 10, 12, 10);
    m_title = new QLineEdit;
    f->addRow(tr("Title:"), m_title);
    m_procs = new QListWidget;
    m_procs->setFont(Theme::font(11));
    m_procs->setMinimumHeight(90);
    f->addRow(tr("Processes:"), m_procs);
    auto *size = new QHBoxLayout;
    m_cols = new QSpinBox;
    m_cols->setRange(10, 500);
    m_rows = new QSpinBox;
    m_rows->setRange(2, 300);
    size->addWidget(m_cols);
    size->addWidget(new QLabel(tr("columns")));
    size->addSpacing(8);
    size->addWidget(m_rows);
    size->addWidget(new QLabel(tr("rows")));
    size->addStretch();
    f->addRow(tr("Size:"), size);
    m_tabsWidget->addTab(info, tr("Info"));

    auto *settings = new QWidget;
    auto *sv = new QVBoxLayout(settings);
    sv->setContentsMargins(12, 10, 12, 10);
    m_profiles = new QListWidget;
    m_profiles->addItems(Profiles::instance().names());
    sv->addWidget(m_profiles);
    m_tabsWidget->addTab(settings, tr("Settings"));
    setCentralWidget(m_tabsWidget);
    // TTInspector.nib: a utility NSPanel of 262×435, minimum 261×413. As
    // with Preferences, the original size is initial only until the compact
    // nib layout is ported (RE_SPEC_Terminal.md §3).
    resize(262, 435);

    connect(m_title, &QLineEdit::editingFinished, this, [this] {
        if (m_window && m_window->current())
            m_window->current()->setCustomTitle(m_title->text());
    });
    auto applySize = [this] {
        TermWindow *w = m_window;
        if (!w || !w->current())
            return;
        TermView *t = w->current();
        if (t->columns() == m_cols->value() && t->rows() == m_rows->value())
            return;
        const QSize want = t->sizeForGrid(m_cols->value(), m_rows->value());
        w->resize(w->size() + (want - t->size()));
    };
    connect(m_cols, &QSpinBox::editingFinished, this, applySize);
    connect(m_rows, &QSpinBox::editingFinished, this, applySize);
    connect(m_profiles, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        if (m_window && m_window->current())
            m_window->current()->setProfile(Profiles::instance().get(it->text()));
    });
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &Inspector::refresh);
    m_timer->start();
}

void Inspector::follow(TermWindow *w)
{
    if (w)
        m_window = w;
    if (isVisible())
        refresh();
}

void Inspector::focusTitleField()
{
    m_tabsWidget->setCurrentIndex(0);
    m_title->setFocus();
    m_title->selectAll();
}

void Inspector::refresh()
{
    if (!isVisible())
        return;
    TermView *t = m_window ? m_window->current() : nullptr;
    setEnabled(t != nullptr);
    if (!t)
        return;
    if (!m_title->hasFocus())
        m_title->setText(t->customTitle());
    const QStringList procs = t->processes();
    QStringList cur;
    for (int i = 0; i < m_procs->count(); ++i)
        cur << m_procs->item(i)->text();
    if (cur != procs) {
        m_procs->clear();
        m_procs->addItems(procs);
    }
    if (!m_cols->hasFocus()) {
        QSignalBlocker b(m_cols);
        m_cols->setValue(t->columns());
    }
    if (!m_rows->hasFocus()) {
        QSignalBlocker b(m_rows);
        m_rows->setValue(t->rows());
    }
    const QStringList names = Profiles::instance().names();
    if (m_profiles->count() != names.size()) {
        m_profiles->clear();
        m_profiles->addItems(names);
    }
    const auto found = m_profiles->findItems(t->profileName(), Qt::MatchExactly);
    if (!found.isEmpty())
        m_profiles->setCurrentItem(found.first());
}

TermFindPanel *TermFindPanel::instance()
{
    static TermFindPanel *p = new TermFindPanel;
    return p;
}

TermFindPanel::TermFindPanel()
{
    setTitle(tr("Find"));
    auto *body = new QWidget;
    auto *v = new QVBoxLayout(body);
    v->setContentsMargins(18, 14, 18, 12);
    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("Find:")));
    m_field = new QLineEdit;
    m_field->setMinimumWidth(260);
    row->addWidget(m_field, 1);
    v->addLayout(row);
    m_case = new QCheckBox(tr("Ignore Case"));
    m_case->setChecked(true);
    v->addWidget(m_case);
    auto *buttons = new QHBoxLayout;
    m_status = new QLabel;
    m_status->setFont(Theme::font(11));
    buttons->addWidget(m_status, 1);
    auto *prev = new QPushButton(tr("Previous"));
    auto *next = new QPushButton(tr("Next"));
    next->setDefault(true);
    buttons->addWidget(prev);
    buttons->addWidget(next);
    v->addLayout(buttons);
    setCentralWidget(body);
    resize(420, 140);
    connect(next, &QPushButton::clicked, this, [this] { findNext(false); });
    connect(prev, &QPushButton::clicked, this, [this] { findNext(true); });
    connect(m_field, &QLineEdit::returnPressed, this, [this] { findNext(false); });
}

void TermFindPanel::showPanel()
{
    show();
    raise();
    activateWindow();
    m_field->setFocus();
    m_field->selectAll();
}

void TermFindPanel::findNext(bool backwards)
{
    TermWindow *w = TermWindow::active();
    if (!w || !w->current())
        return;
    if (m_field->text().isEmpty()) {
        showPanel();
        return;
    }
    const bool ok = w->current()->find(m_field->text(), backwards, !m_case->isChecked());
    m_status->setText(ok ? QString() : tr("Not found"));
    if (!ok)
        QApplication::beep();
}

void TermFindPanel::useSelection()
{
    TermWindow *w = TermWindow::active();
    if (w && w->current() && w->current()->hasSelection())
        m_field->setText(w->current()->selectedText().section(QLatin1Char('\n'), 0, 0));
}
