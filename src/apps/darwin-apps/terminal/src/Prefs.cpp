#include "Prefs.h"
#include "TermView.h"
#include "TermWindow.h"

#include "AquaPaint.h"
#include "AquaPopUp.h"
#include "AquaTheme.h"
#include "AquaWidgets.h"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QFontDatabase>
#include <QFontDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStringEncoder>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTreeWidget>

using namespace Aqua;

namespace Prefs {
// Registered defaults of Terminal.app: NewTabSettingsBehavior = 2 (Same
// Settings), NewTabWorkingDirectoryBehavior = 2 (Same Working Directory).
bool newTabsSameSettings()
{
    return QSettings().value(QStringLiteral("Startup/NewTabsSameSettings"), true).toBool();
}
bool newTabsSameDirectory()
{
    return QSettings().value(QStringLiteral("Startup/NewTabsSameDirectory"), true).toBool();
}
int promptOnClose()
{
    return QSettings().value(QStringLiteral("Startup/PromptOnClose"), 2).toInt();
}
QStringList processesWithoutPrompt()
{
    return QSettings().value(QStringLiteral("Startup/NoPromptProcesses"), QStringList{QStringLiteral("screen"), QStringLiteral("tmux")}).toStringList();
}
bool newWindowsSameSettings()
{
    return QSettings().value(QStringLiteral("Startup/NewWindowsSameSettings"), false).toBool();
}
bool newWindowsSameDirectory()
{
    return QSettings().value(QStringLiteral("Startup/NewWindowsSameDirectory"), false).toBool();
}
}

ColorWell::ColorWell(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(28, 20);
}

void ColorWell::setColor(const QColor &c)
{
    m_color = c;
    update();
}

void ColorWell::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    Paint::vgradient(p, r, QColor(240, 240, 240), QColor(252, 252, 252));
    p.setPen(QColor(163, 163, 163));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);
    const QRectF inner = r.adjusted(5, 5, -5, -5);
    p.fillRect(inner, QColor(m_color.red(), m_color.green(), m_color.blue()));
    p.setPen(QColor(128, 128, 128));
    p.drawRect(inner);
}

void ColorWell::mouseReleaseEvent(QMouseEvent *e)
{
    if (!rect().contains(e->position().toPoint()))
        return;
    const QColor c = QColorDialog::getColor(m_color, this, tr("Colors"));
    if (c.isValid()) {
        setColor(c);
        emit colorChanged(c);
    }
}

namespace {
// Every frame below is the one in TTAppPreferences.nib.
constexpr int paneWidth = 637;
constexpr int paneHeight = 456;
constexpr int tabPageHeight = 389;

// A picture of a window with the profile's colors: a few lines of output, some
// bold and some selected, and the prompt.
// Painted large and made smaller, as small letters would be all pixels.
QPixmap previewTile(const Profile &raw, qreal shownDpr)
{
    const Profile p = raw.resolved();
    const qreal dpr = shownDpr * 4;
    QPixmap pm(QSize(44, 30) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(QColor(163, 163, 163));
    QPainter g(&pm);
    const QRectF page(1.5, 1.5, 41, 27);
    QColor ground = p.background;
    ground.setAlpha(255);
    g.fillRect(page, ground);
    g.fillRect(QRectF(18, 12, 24.5, 4), p.selection);
    g.fillRect(QRectF(1.5, 16, 31, 4), p.selection);
    QFont f = p.font();
    f.setPixelSize(4);
    for (int line = 0; line < 6; ++line) {
        const bool bold = line == 1;
        f.setBold(bold);
        g.setFont(f);
        g.setPen(bold ? p.boldText : p.text);
        const qreal y = 3 + line * 3.4;
        if (line == 5) {
            g.drawText(QPointF(3, 26), QStringLiteral("Terminal $"));
            break;
        }
        g.drawText(QPointF(3, y + 3), line < 2 ? QStringLiteral("Filesystem") : QStringLiteral("/dev/disk"));
        g.drawText(QPointF(23, y + 3), QStringLiteral("%1").arg(480 - line * 37));
        g.drawText(QPointF(32, y + 3), QStringLiteral("%1").arg(210 + line * 13));
    }
    g.end();
    pm = pm.scaled(QSize(44, 30) * shownDpr, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    pm.setDevicePixelRatio(shownDpr);
    return pm;
}

class ProfileRow : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override { return {100, 45}; }

    void paint(QPainter *p, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        p->save();
        const QRect r = option.rect;
        const bool selected = option.state & QStyle::State_Selected;
        if (selected)
            Paint::vgradient(*p, r, QColor(165, 178, 208), QColor(134, 150, 190));
        else if (index.row() % 2)
            p->fillRect(r, QColor(243, 246, 250));
        const QString name = index.data(Qt::UserRole).toString();
        p->drawPixmap(r.left() + 3, r.top() + 7, previewTile(Profiles::instance().get(name), p->device()->devicePixelRatioF()));
        p->setPen(selected ? QColor(Qt::white) : option.palette.color(QPalette::Text));
        p->setFont(Theme::font(13));
        const QRect words(r.left() + 53, r.top(), r.width() - 55, r.height());
        const QString shown = p->fontMetrics().elidedText(name, Qt::ElideRight, words.width());
        if (name == Profiles::instance().defaultName()) {
            p->drawText(words.adjusted(0, 5, 0, -22), Qt::AlignLeft | Qt::AlignVCenter, shown);
            p->setFont(Theme::font(11));
            p->drawText(words.adjusted(0, 22, 0, -6), Qt::AlignLeft | Qt::AlignVCenter, PrefsWindow::tr("Default"));
        } else {
            p->drawText(words, Qt::AlignLeft | Qt::AlignVCenter, shown);
        }
        p->restore();
    }
};

// The empty striped list of a pane, with what it says while it has nothing.
class EmptyList : public QWidget {
public:
    explicit EmptyList(const QString &message) : m_message(message) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), palette().base());
        for (int y = 20; y < height(); y += 38)
            p.fillRect(1, y, width() - 2, 19, QColor(243, 246, 250));
        p.setPen(QColor(176, 176, 176));
        p.drawRect(rect().adjusted(0, 0, -1, -1));
        p.setPen(QColor(150, 150, 150));
        p.setFont(Theme::font(18));
        p.drawText(rect(), Qt::AlignCenter, m_message);
    }

private:
    QString m_message;
};

GradientButton::Glyph words(const QString &text)
{
    return [text](QPainter &p, const QRectF &r, const QColor &c) {
        p.setPen(c);
        p.setFont(Theme::font(11));
        p.drawText(r, Qt::AlignCenter, text);
    };
}

// The block, the underline or the bar before the name of a cursor.
QIcon cursorPicture(int shape)
{
    QPixmap pm(24, 24);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.fillRect(shape == 0 ? QRectF(1, 0.5, 9, 11) : shape == 1 ? QRectF(1, 10, 11, 1.5) : QRectF(5.5, 0.5, 1, 11), Qt::black);
    return QIcon(pm);
}

struct Encoding {
    const char *name;
    const char *codec;
    bool on;
};

// The names of the original's list which the codecs here can read, in its
// order; the first ones are checked as they are there.
const Encoding allEncodings[] = {
    {"Unicode (UTF-16)", "UTF-16", false},
    {"Unicode (UTF-7)", "UTF-7", false},
    {"Unicode (UTF-8)", "UTF-8", true},
    {"Unicode (UTF-32)", "UTF-32", false},
    {"Unicode (UTF-16BE)", "UTF-16BE", false},
    {"Unicode (UTF-16LE)", "UTF-16LE", false},
    {"Unicode (UTF-32BE)", "UTF-32BE", false},
    {"Unicode (UTF-32LE)", "UTF-32LE", false},
    {"Western (Mac OS Roman)", "macintosh", true},
    {"Western (ISO Latin 1)", "ISO-8859-1", true},
    {"Western (ISO Latin 3)", "ISO-8859-3", false},
    {"Western (ISO Latin 9)", "ISO-8859-15", true},
    {"Latin-US (DOS)", "IBM437", false},
    {"Western (DOS Latin 1)", "IBM850", false},
    {"Portuguese (DOS)", "IBM860", false},
    {"Canadian French (DOS)", "IBM863", false},
    {"Western (Windows Latin 1)", "windows-1252", true},
    {"Western (ASCII)", "US-ASCII", true},
    {"Japanese (Windows, DOS)", "windows-31j", false},
    {"Japanese (Shift JIS)", "Shift_JIS", false},
    {"Japanese (EUC)", "EUC-JP", false},
    {"Traditional Chinese (Big 5)", "Big5", false},
    {"Traditional Chinese (EUC)", "EUC-TW", false},
    {"Korean (EUC)", "EUC-KR", false},
    {"Arabic (ISO 8859-6)", "ISO-8859-6", false},
    {"Arabic (Windows)", "windows-1256", false},
    {"Greek (ISO 8859-7)", "ISO-8859-7", false},
    {"Greek (Windows)", "windows-1253", false},
    {"Hebrew (ISO 8859-8)", "ISO-8859-8", false},
    {"Hebrew (Windows)", "windows-1255", false},
    {"Cyrillic (ISO 8859-5)", "ISO-8859-5", false},
    {"Cyrillic (KOI8-R)", "KOI8-R", false},
    {"Cyrillic (Windows)", "windows-1251", false},
    {"Ukrainian (KOI8-U)", "KOI8-U", false},
    {"Thai (Windows, DOS)", "windows-874", false},
    {"Simplified Chinese (GB 2312)", "GB2312", false},
    {"Chinese (GBK)", "GBK", false},
    {"Chinese (GB 18030)", "GB18030", false},
    {"Central European (ISO Latin 2)", "ISO-8859-2", false},
    {"Central European (Windows Latin 2)", "windows-1250", false},
    {"Turkish (ISO Latin 5)", "ISO-8859-9", false},
    {"Turkish (Windows Latin 5)", "windows-1254", false},
    {"Nordic (ISO Latin 6)", "ISO-8859-10", false},
    {"Baltic (ISO Latin 7)", "ISO-8859-13", false},
    {"Baltic (Windows)", "windows-1257", false},
    {"Celtic (ISO Latin 8)", "ISO-8859-14", false},
    {"Vietnamese (Windows)", "windows-1258", false},
};

QStringList enabledEncodings()
{
    QStringList standard;
    for (const Encoding &e : allEncodings)
        if (e.on)
            standard << QString::fromLatin1(e.codec);
    return QSettings().value(QStringLiteral("Encodings/Enabled"), standard).toStringList();
}

QCheckBox *check(FramedPane *on, const QString &text, const QRect &frame)
{
    auto *box = new QCheckBox(text);
    box->setFont(Theme::font(11));
    on->place(box, frame);
    return box;
}

// What this Terminal cannot do yet keeps its place, greyed out.
void missing(FramedPane *on, const QString &text, const QRect &frame, bool checked = false)
{
    QCheckBox *box = check(on, text, frame);
    box->setChecked(checked);
    box->setEnabled(false);
}

QLineEdit *field(FramedPane *on, const QRect &frame, int size = 11)
{
    auto *edit = new QLineEdit;
    edit->setFont(Theme::font(size));
    on->place(edit, frame);
    return edit;
}

QLineEdit *numberField(FramedPane *on, const QRect &frame, int least, int most)
{
    QLineEdit *edit = field(on, frame);
    edit->setValidator(new QIntValidator(least, most, edit));
    return edit;
}

QPushButton *button(FramedPane *on, const QString &text, const QRect &frame)
{
    auto *b = new QPushButton(text);
    b->setFont(Theme::font(11));
    b->setFocusPolicy(Qt::NoFocus);
    on->place(b, frame);
    return b;
}

GradientButton *bevel(FramedPane *on, const GradientButton::Glyph &glyph, const QRect &frame)
{
    auto *b = new GradientButton(glyph);
    on->place(b, frame);
    return b;
}
}

void PrefsWindow::showPrefs()
{
    static QPointer<PrefsWindow> w;
    if (!w)
        w = new PrefsWindow;
    w->show();
    w->raise();
    w->activateWindow();
}

PrefsWindow::PrefsWindow()
{
    setAttribute(Qt::WA_DeleteOnClose);
    QHBoxLayout *tl = titleBar()->toolbarLayout();
    const struct {
        QString label;
        const char *picture;
        QStringList icons;
    } items[] = {
        {tr("Startup"), "startup", {QStringLiteral("system-run"), QStringLiteral("utilities-terminal")}},
        {tr("Settings"), "settings", {QStringLiteral("preferences-desktop"), QStringLiteral("preferences-system")}},
        {tr("Window Groups"), "window-groups", {QStringLiteral("window-duplicate"), QStringLiteral("view-grid")}},
        {tr("Encodings"), "encodings", {QStringLiteral("preferences-desktop-locale"), QStringLiteral("format-text-direction-ltr")}},
    };
    tl->setContentsMargins(3, 0, 0, 0);
    tl->setSpacing(0);
    for (const auto &it : items) {
        QIcon icon;
        const QString picture = Theme::assetPath(QStringLiteral("terminal/%1.png").arg(QLatin1String(it.picture)));
        if (!picture.isEmpty())
            icon = QIcon(picture);
        for (const QString &n : it.icons)
            if (icon.isNull())
                icon = QIcon::fromTheme(n);
        auto *ti = new ToolItem(icon, it.label);
        ti->setCheckable(true);
        const int i = int(m_items.size());
        connect(ti, &ToolItem::clicked, this, [this, i] { selectPane(i); });
        tl->addWidget(ti);
        m_items << ti;
    }
    tl->addStretch();
    titleBar()->setToolbarVisible(true);

    m_panes = new QStackedWidget;
    m_panes->setFixedSize(paneWidth, paneHeight);
    for (QWidget *pane : {startupPane(), settingsPane(), groupsPane(), encodingsPane()})
        m_panes->addWidget(pane);
    setCentralWidget(m_panes);
    setFixedSize(sizeHint());
    // The pane used last is shown first.
    selectPane(qBound(0, QSettings().value(QStringLiteral("Preferences/Pane"), 0).toInt(), 3));
}

void PrefsWindow::selectPane(int i)
{
    m_panes->setCurrentIndex(i);
    for (int k = 0; k < m_items.size(); ++k)
        m_items[k]->setChecked(k == i);
    const QString titles[] = {tr("Startup"), tr("Settings"), tr("Window Groups"), tr("Encodings")};
    setTitle(titles[i]);
    QSettings().setValue(QStringLiteral("Preferences/Pane"), i);
}

void PrefsWindow::addHelp(FramedPane *pane, const QRect &frame)
{
    auto *help = new HelpButton;
    pane->place(help, frame);
    connect(help, &HelpButton::clicked, this, [] {
        // The same as the first item of the Help menu.
        for (TermWindow *w : TermWindow::all()) {
            const QList<QAction *> menus = w->menuBar()->actions();
            if (menus.isEmpty() || !menus.last()->menu())
                continue;
            menus.last()->menu()->actions().first()->trigger();
            return;
        }
    });
}

QWidget *PrefsWindow::startupPane()
{
    auto *w = new FramedPane(paneHeight);
    auto name = [w](const QString &text, const QRect &frame) { w->label(text, frame, 13, false, Qt::AlignRight); };
    auto radio = [w](const QString &text, const QRect &frame) {
        auto *r = new QRadioButton(text);
        r->setFont(Theme::font(13));
        w->place(r, frame);
        return r;
    };
    auto popUp = [w](const QRect &frame, const QStringList &items) {
        auto *p = new PopUp;
        p->setItems(items);
        w->place(p, frame);
        return p;
    };

    name(tr("On startup, open:"), {49, 402, 135, 17});
    auto *opens = new QButtonGroup(this);
    auto *window = radio(tr("New window with settings:"), {186, 401, 260, 18});
    window->setChecked(true);
    opens->addButton(window);
    PopUp *startup = popUp({210, 368, 402, 26}, Profiles::instance().names());
    startup->setCurrentIndex(startup->findText(Profiles::instance().startupName()));
    connect(startup, &PopUp::activated, this, [startup] { Profiles::instance().setStartupName(startup->currentText()); });
    // No window groups are kept yet, and without one the choice is greyed.
    auto *group = radio(tr("Window group:"), {186, 343, 260, 18});
    opens->addButton(group);
    group->setEnabled(false);
    popUp({210, 308, 402, 26}, {tr("None")})->setEnabled(false);

    name(tr("Shells open with:"), {49, 274, 135, 17});
    auto *shells = new QButtonGroup(this);
    auto *login = radio(tr("Default login shell"), {186, 273, 260, 18});
    auto *custom = radio(tr("Command (complete path):"), {186, 249, 260, 18});
    shells->addButton(login);
    shells->addButton(custom);
    QLineEdit *cmd = field(w, {212, 219, 397, 22}, 13);
    cmd->setText(QSettings().value(QStringLiteral("Startup/ShellCommand"), QStringLiteral("/bin/bash")).toString());
    const bool useCustom = QSettings().value(QStringLiteral("Startup/UseShellCommand"), false).toBool();
    (useCustom ? custom : login)->setChecked(true);
    cmd->setEnabled(useCustom);
    connect(custom, &QRadioButton::toggled, cmd, &QWidget::setEnabled);
    connect(custom, &QRadioButton::toggled, this, [](bool on) { QSettings().setValue(QStringLiteral("Startup/UseShellCommand"), on); });
    connect(cmd, &QLineEdit::editingFinished, this, [cmd] { QSettings().setValue(QStringLiteral("Startup/ShellCommand"), cmd->text()); });

    auto pair = [&](int y, const QStringList &items, const QString &key, bool same) {
        PopUp *p = popUp({187, y, 243, 26}, items);
        p->setCurrentIndex(same ? 1 : 0);
        connect(p, &PopUp::activated, this, [p, key] { QSettings().setValue(key, p->currentIndex() == 1); });
    };
    const QStringList settings = {tr("Default Settings"), tr("Same Settings")};
    const QStringList folders = {tr("Default Working Directory"), tr("Same Working Directory*")};
    name(tr("New windows open with:"), {4, 182, 180, 17});
    pair(176, settings, QStringLiteral("Startup/NewWindowsSameSettings"), Prefs::newWindowsSameSettings());
    pair(151, folders, QStringLiteral("Startup/NewWindowsSameDirectory"), Prefs::newWindowsSameDirectory());
    name(tr("New tabs open with:"), {4, 128, 180, 17});
    pair(122, settings, QStringLiteral("Startup/NewTabsSameSettings"), Prefs::newTabsSameSettings());
    pair(97, folders, QStringLiteral("Startup/NewTabsSameDirectory"), Prefs::newTabsSameDirectory());
    w->label(tr("* Programs notify Terminal of the current working directory using escape sequences. You may need to configure your shell "
                "or other programs to enable this behavior."),
             {186, 20, 411, 68});
    addHelp(w, {594, 17, 25, 25});
    return w;
}

QWidget *PrefsWindow::groupsPane()
{
    auto *w = new FramedPane(paneHeight);
    w->label(tr("A window group is a configuration of one or more Terminal windows. Use the “Save Windows as Group…” item in the Window "
                "menu to save a new one."),
             {17, 386, 603, 50}, 13);
    w->place(new EmptyList(tr("No Window Groups Saved")), {20, 55, 597, 329});
    bevel(w, GradientButton::minus(), {20, 25, 22, 22})->setEnabled(false);
    bevel(w, GradientButton::gear(), {41, 25, 36, 22})->setEnabled(false);
    addHelp(w, {594, 17, 25, 25});
    return w;
}

QWidget *PrefsWindow::encodingsPane()
{
    auto *w = new FramedPane(paneHeight);
    w->label(tr("Enable the encodings to display in character encoding pop-up menus."), {17, 422, 500, 14});
    auto *list = new QTreeWidget;
    list->setHeaderHidden(true);
    list->setRootIsDecorated(false);
    list->setIndentation(0);
    list->setAlternatingRowColors(true);
    list->setUniformRowHeights(true);
    list->setSelectionMode(QAbstractItemView::NoSelection);
    list->setFont(Theme::font(11));
    w->place(list, {20, 76, 597, 335});
    const QStringList on = enabledEncodings();
    for (const Encoding &e : allEncodings) {
        if (!QStringEncoder(e.codec).isValid())
            continue;
        auto *it = new QTreeWidgetItem(list, {QString::fromLatin1(e.name)});
        it->setData(0, Qt::UserRole, QString::fromLatin1(e.codec));
        it->setSizeHint(0, QSize(0, 16));
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        it->setCheckState(0, on.contains(QLatin1String(e.codec)) ? Qt::Checked : Qt::Unchecked);
    }
    auto keep = [this, list] {
        QStringList enabled;
        for (int i = 0; i < list->topLevelItemCount(); ++i)
            if (list->topLevelItem(i)->checkState(0) == Qt::Checked)
                enabled << list->topLevelItem(i)->data(0, Qt::UserRole).toString();
        QSettings().setValue(QStringLiteral("Encodings/Enabled"), enabled);
        if (m_fill)
            m_fill();
    };
    auto setAll = [list, keep](const std::function<bool(const QString &)> &wanted) {
        {
            const QSignalBlocker quiet(list);
            for (int i = 0; i < list->topLevelItemCount(); ++i) {
                QTreeWidgetItem *it = list->topLevelItem(i);
                it->setCheckState(0, wanted(it->data(0, Qt::UserRole).toString()) ? Qt::Checked : Qt::Unchecked);
            }
        }
        list->viewport()->update();
        keep();
    };
    connect(list, &QTreeWidget::itemChanged, this, keep);
    connect(button(w, tr("Enable All"), {15, 44, 79, 28}), &QPushButton::clicked, this, [setAll] { setAll([](const QString &) { return true; }); });
    connect(button(w, tr("Disable All"), {92, 44, 83, 28}), &QPushButton::clicked, this, [setAll] { setAll([](const QString &) { return false; }); });
    connect(button(w, tr("Revert to Defaults"), {500, 44, 122, 28}), &QPushButton::clicked, this, [setAll] {
        QSettings().remove(QStringLiteral("Encodings/Enabled"));
        const QStringList standard = enabledEncodings();
        setAll([standard](const QString &codec) { return standard.contains(codec); });
    });
    addHelp(w, {594, 17, 25, 25});
    return w;
}

QWidget *PrefsWindow::settingsPane()
{
    auto *w = new FramedPane(paneHeight);
    m_list = new QTreeWidget;
    m_list->setHeaderLabels({tr("Profiles")});
    m_list->header()->setFixedHeight(17);
    m_list->header()->setFont(Theme::font(11));
    m_list->setRootIsDecorated(false);
    m_list->setIndentation(0);
    m_list->setItemDelegate(new ProfileRow(m_list));
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    w->place(m_list, {20, 46, 172, 390});
    GradientButton *plus = bevel(w, GradientButton::plus(), {20, 24, 32, 23});
    GradientButton *minus = bevel(w, GradientButton::minus(), {51, 24, 32, 23});
    GradientButton *gear = bevel(w, GradientButton::gear(), {82, 24, 36, 23});
    GradientButton *def = m_makeDefault = bevel(w, words(tr("Default")), {117, 24, 75, 23});

    auto *tabs = new QTabWidget(w);
    tabs->setFont(Theme::font(11));
    tabs->setGeometry(208, 21, 409, 412);
    auto page = [&](const QString &title) {
        auto *pane = new FramedPane(tabPageHeight);
        pane->setOrigin(QPoint(2, -2));
        tabs->addTab(pane, title);
        addHelp(pane, {365, 3, 25, 25});
        return pane;
    };
    auto heading = [](FramedPane *pane, const QString &text, int y) { pane->label(text, {14, y, 180, 14}, 11, true); };
    auto well = [](FramedPane *pane, const QRect &frame) {
        auto *cell = new ColorWell;
        pane->place(cell, frame);
        return cell;
    };

    FramedPane *text = page(tr("Text"));
    heading(text, tr("Font"), 369);
    QLabel *fontName = text->label(QString(), {14, 349, 215, 14});
    QPushButton *fontChange = button(text, tr("Change…"), {229, 341, 78, 28});
    heading(text, tr("Text"), 316);
    QCheckBox *aa = check(text, tr("Antialias text"), {14, 293, 183, 18});
    QCheckBox *boldF = check(text, tr("Use bold fonts"), {14, 275, 183, 18});
    QCheckBox *blinkText = check(text, tr("Allow blinking text"), {14, 257, 183, 18});
    QCheckBox *ansiOn = check(text, tr("Display ANSI colors"), {14, 239, 183, 18});
    QCheckBox *bright = check(text, tr("Use bright colors for bold text"), {14, 221, 200, 18});
    ColorWell *wText = well(text, {234, 288, 28, 20});
    text->label(tr("Text"), {267, 291, 100, 14});
    ColorWell *wBold = well(text, {234, 263, 28, 20});
    text->label(tr("Bold Text"), {267, 266, 100, 14});
    ColorWell *wSel = well(text, {234, 238, 28, 20});
    text->label(tr("Selection"), {267, 241, 100, 14});
    heading(text, tr("ANSI Colors"), 181);
    QList<ColorWell *> ansi;
    for (int i = 0; i < 16; ++i)
        ansi << well(text, {17 + 31 * (i % 8), i < 8 ? 153 : 130, 28, 20});
    text->label(tr("Normal"), {266, 156, 100, 14});
    text->label(tr("Bright"), {266, 133, 100, 14});
    heading(text, tr("Cursor"), 97);
    auto *shapeGroup = new QButtonGroup(this);
    const QString shapes[] = {tr("Block"), tr("Underline"), tr("Vertical Bar")};
    for (int i = 0; i < 3; ++i) {
        auto *r = new QRadioButton(shapes[i]);
        r->setFont(Theme::font(11));
        r->setIcon(cursorPicture(i));
        r->setIconSize(QSize(12, 12));
        text->place(r, {15, 72 - 20 * i, 120, 18});
        shapeGroup->addButton(r, i);
    }
    QCheckBox *blink = check(text, tr("Blink cursor"), {16, 9, 120, 18});
    ColorWell *wCursor = well(text, {234, 70, 28, 20});
    text->label(tr("Cursor"), {266, 73, 100, 14});

    FramedPane *win = page(tr("Window"));
    heading(win, tr("Title"), 369);
    QLineEdit *custom = field(win, {17, 345, 369, 19});
    QCheckBox *tProc = check(win, tr("Active process name"), {14, 322, 180, 18});
    QCheckBox *tShell = check(win, tr("Shell command name"), {14, 304, 180, 18});
    QCheckBox *tName = check(win, tr("Settings name"), {14, 286, 180, 18});
    QCheckBox *tTty = check(win, tr("TTY name"), {213, 322, 150, 18});
    QCheckBox *tSize = check(win, tr("Dimensions"), {213, 304, 150, 18});
    missing(win, tr("Command key"), {213, 286, 150, 18});
    heading(win, tr("Background"), 251);
    ColorWell *wBg = well(win, {17, 223, 28, 20});
    win->label(tr("Color & Effects"), {50, 226, 110, 14});
    heading(win, tr("Window Size"), 194);
    win->label(tr("Columns:"), {14, 169, 58, 14});
    QLineEdit *cols = numberField(win, {74, 167, 46, 19}, 10, 500);
    win->label(tr("Rows:"), {176, 169, 38, 14});
    QLineEdit *rows = numberField(win, {216, 167, 46, 19}, 2, 300);
    heading(win, tr("Scrollback"), 137);
    auto *kept = new QButtonGroup(this);
    auto *allRows = new QRadioButton(tr("Limit to available memory"));
    auto *someRows = new QRadioButton(tr("Limit number of rows to:"));
    int y = 111;
    for (QRadioButton *r : {allRows, someRows}) {
        r->setFont(Theme::font(11));
        win->place(r, {12, y, 200, 18});
        kept->addButton(r);
        y -= 20;
    }
    QLineEdit *sbRows = numberField(win, {216, 91, 60, 19}, 1, 100000000);

    FramedPane *sh = page(tr("Shell"));
    heading(sh, tr("Startup"), 369);
    QCheckBox *runs = check(sh, tr("Run command:"), {14, 348, 108, 18});
    QLineEdit *runCmd = field(sh, {123, 348, 263, 19});
    missing(sh, tr("Run inside shell"), {120, 325, 140, 18}, true);
    heading(sh, tr("When the shell exits:"), 301);
    auto *exit = new PopUp(nullptr, PopUp::Small);
    exit->setItems({tr("Close the window"), tr("Close if the shell exited cleanly"), tr("Don’t close the window")});
    sh->place(exit, {13, 276, 220, 22});
    heading(sh, tr("Prompt before closing:"), 252);
    auto *prompt = new QButtonGroup(this);
    const QString prompts[] = {tr("Always"), tr("Never"), tr("Only if there are processes other than the login shell and:")};
    for (int i = 0; i < 3; ++i) {
        auto *r = new QRadioButton(prompts[i]);
        r->setFont(Theme::font(11));
        sh->place(r, {15, 229 - 20 * i, 360, 18});
        prompt->addButton(r, i);
    }
    prompt->button(qBound(0, Prefs::promptOnClose(), 2))->setChecked(true);
    connect(prompt, &QButtonGroup::idClicked, this, [](int id) { QSettings().setValue(QStringLiteral("Startup/PromptOnClose"), id); });
    auto *names = new QTreeWidget;
    names->setHeaderHidden(true);
    names->setRootIsDecorated(false);
    names->setIndentation(0);
    names->setAlternatingRowColors(true);
    names->setFont(Theme::font(11));
    sh->place(names, {37, 37, 349, 147});
    auto addName = [names](const QString &name) {
        auto *it = new QTreeWidgetItem(names, {name});
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
        return it;
    };
    for (const QString &name : Prefs::processesWithoutPrompt())
        addName(name);
    auto keepNames = [names] {
        QStringList l;
        for (int i = 0; i < names->topLevelItemCount(); ++i)
            if (const QString name = names->topLevelItem(i)->text(0).trimmed(); !name.isEmpty())
                l << name;
        QSettings().setValue(QStringLiteral("Startup/NoPromptProcesses"), l);
    };
    connect(names, &QTreeWidget::itemChanged, this, keepNames);
    connect(bevel(sh, GradientButton::plus(), {37, 8, 22, 22}), &GradientButton::clicked, this, [names, addName] {
        QTreeWidgetItem *it = addName(QString());
        names->setCurrentItem(it);
        names->editItem(it, 0);
    });
    connect(bevel(sh, GradientButton::minus(), {58, 8, 22, 22}), &GradientButton::clicked, this, [names, keepNames] {
        delete names->currentItem();
        keepNames();
    });

    FramedPane *keys = page(tr("Keyboard"));
    auto *mappings = new QTreeWidget;
    mappings->setHeaderLabels({tr("Key"), tr("Action")});
    mappings->header()->setFixedHeight(17);
    mappings->header()->setFont(Theme::font(11));
    mappings->setColumnWidth(0, 120);
    mappings->setEnabled(false);
    keys->place(mappings, {17, 65, 369, 318});
    bevel(keys, GradientButton::plus(), {17, 36, 22, 22})->setEnabled(false);
    bevel(keys, GradientButton::minus(), {38, 36, 22, 22})->setEnabled(false);
    bevel(keys, words(tr("Edit")), {59, 36, 34, 22})->setEnabled(false);
    QCheckBox *meta = check(keys, tr("Use option as meta key"), {14, 9, 200, 18});

    FramedPane *adv = page(tr("Advanced"));
    heading(adv, tr("Emulation"), 369);
    adv->label(tr("Declare terminal as:"), {14, 347, 112, 14});
    auto *term = new PopUp(nullptr, PopUp::Small);
    term->setItems({QStringLiteral("ansi"), QStringLiteral("dtterm"), QStringLiteral("nsterm"), QStringLiteral("rxvt"),
                    QStringLiteral("vt52"), QStringLiteral("vt100"), QStringLiteral("vt102"), QStringLiteral("xterm"),
                    QStringLiteral("xterm-16color"), QStringLiteral("xterm-256color")});
    adv->place(term, {126, 342, 263, 22});
    QCheckBox *controlH = check(adv, tr("Delete sends Control-H"), {14, 324, 250, 18});
    QCheckBox *escapes = check(adv, tr("Escape non-ASCII input with Control-V"), {14, 306, 250, 18});
    QCheckBox *returns = check(adv, tr("Paste newlines as carriage returns"), {14, 288, 250, 18});
    QCheckBox *keypad = check(adv, tr("Allow VT100 application keypad mode"), {14, 270, 250, 18});
    QCheckBox *scrolls = check(adv, tr("Scroll to bottom on input"), {14, 252, 250, 18});
    heading(adv, tr("Bell"), 223);
    QCheckBox *audible = check(adv, tr("Audible bell"), {14, 198, 200, 18});
    QCheckBox *visual = check(adv, tr("Visual bell"), {14, 180, 200, 18});
    heading(adv, tr("International"), 151);
    adv->label(tr("Character encoding:"), {14, 129, 114, 14});
    auto *encoding = new PopUp(nullptr, PopUp::Small);
    adv->place(encoding, {128, 124, 261, 22});
    QCheckBox *locale = check(adv, tr("Set locale environment variables on startup"), {14, 106, 280, 18});
    missing(adv, tr("Unicode East Asian Ambiguous characters are wide"), {14, 88, 320, 18});

    auto changed = [this] {
        if (!m_loading)
            store();
    };
    m_fill = [=] {
        m_loading = true;
        const Profile &p = m_edit;
        fontName->setText(fontTitle(p));
        aa->setChecked(p.antialias);
        boldF->setChecked(p.boldFonts);
        blinkText->setChecked(p.blinkText);
        escapes->setChecked(p.escapeNonAscii);
        keypad->setChecked(p.keypadMode);
        bright->setChecked(p.brightBold);
        ansiOn->setChecked(p.ansiColors);
        blink->setChecked(p.blinkCursor);
        shapeGroup->button(int(p.cursorShape))->setChecked(true);
        wText->setColor(p.text);
        wBold->setColor(p.boldText);
        wSel->setColor(p.selection);
        wCursor->setColor(p.cursor);
        wBg->setColor(p.background);
        for (int i = 0; i < 16; ++i)
            ansi[i]->setColor(p.ansi[i]);
        custom->setText(p.customTitle);
        tProc->setChecked(p.titleProcess);
        tShell->setChecked(p.titleShell);
        tName->setChecked(p.titleSettings);
        tTty->setChecked(p.titleTty);
        tSize->setChecked(p.titleSize);
        cols->setText(QString::number(p.columns));
        rows->setText(QString::number(p.rows));
        (p.scrollback > 0 ? someRows : allRows)->setChecked(true);
        sbRows->setText(QString::number(p.scrollback > 0 ? p.scrollback : 10000));
        sbRows->setEnabled(p.scrollback > 0);
        runs->setChecked(!p.command.isEmpty());
        runCmd->setText(p.command);
        runCmd->setEnabled(runs->isChecked());
        exit->setCurrentIndex(int(p.onExit));
        term->setCurrentIndex(qMax(0, term->findText(p.termType)));
        meta->setChecked(p.optionAsMeta);
        controlH->setChecked(p.deleteSendsControlH);
        returns->setChecked(p.pasteNewlinesAsReturns);
        scrolls->setChecked(p.scrollOnInput);
        audible->setChecked(p.audibleBell);
        visual->setChecked(p.visualBell);
        locale->setChecked(p.setLocale);
        encoding->clear();
        const QStringList enabled = enabledEncodings();
        for (const Encoding &e : allEncodings)
            if ((enabled.contains(QLatin1String(e.codec)) || p.encoding == QLatin1String(e.codec)) && QStringEncoder(e.codec).isValid())
                encoding->addItem(QString::fromLatin1(e.name), QString::fromLatin1(e.codec));
        encoding->addSeparator();
        encoding->addItem(tr("Customize Encodings List…"));
        encoding->setCurrentIndex(qMax(0, encoding->findData(p.encoding)));
        m_loading = false;
    };
    auto bindCheck = [&](QCheckBox *c, bool Profile::*field) {
        connect(c, &QCheckBox::toggled, this, [this, field, changed](bool on) {
            if (m_loading)
                return;
            m_edit.*field = on;
            changed();
        });
    };
    bindCheck(aa, &Profile::antialias);
    bindCheck(boldF, &Profile::boldFonts);
    bindCheck(bright, &Profile::brightBold);
    bindCheck(ansiOn, &Profile::ansiColors);
    bindCheck(blink, &Profile::blinkCursor);
    bindCheck(blinkText, &Profile::blinkText);
    bindCheck(escapes, &Profile::escapeNonAscii);
    bindCheck(keypad, &Profile::keypadMode);
    bindCheck(tProc, &Profile::titleProcess);
    bindCheck(tShell, &Profile::titleShell);
    bindCheck(tName, &Profile::titleSettings);
    bindCheck(tTty, &Profile::titleTty);
    bindCheck(tSize, &Profile::titleSize);
    bindCheck(meta, &Profile::optionAsMeta);
    bindCheck(controlH, &Profile::deleteSendsControlH);
    bindCheck(returns, &Profile::pasteNewlinesAsReturns);
    bindCheck(scrolls, &Profile::scrollOnInput);
    bindCheck(audible, &Profile::audibleBell);
    bindCheck(visual, &Profile::visualBell);
    bindCheck(locale, &Profile::setLocale);
    auto bindColor = [&](ColorWell *cell, QColor Profile::*field) {
        connect(cell, &ColorWell::colorChanged, this, [this, field, changed](const QColor &c) {
            m_edit.*field = c;
            changed();
        });
    };
    bindColor(wText, &Profile::text);
    bindColor(wBold, &Profile::boldText);
    bindColor(wSel, &Profile::selection);
    bindColor(wCursor, &Profile::cursor);
    bindColor(wBg, &Profile::background);
    for (int i = 0; i < 16; ++i)
        connect(ansi[i], &ColorWell::colorChanged, this, [this, i, changed](const QColor &c) {
            m_edit.ansi[i] = c;
            changed();
        });
    connect(shapeGroup, &QButtonGroup::idClicked, this, [this, changed](int id) {
        m_edit.cursorShape = Profile::CursorShape(id);
        changed();
    });
    connect(fontChange, &QPushButton::clicked, this, [this, fontName, changed] {
        bool ok = false;
        QFont cur(m_edit.fontFamily);
        cur.setPointSizeF(m_edit.fontPointSize);
        const QFont f = QFontDialog::getFont(&ok, cur, this, tr("Fonts"), QFontDialog::MonospacedFonts);
        if (!ok)
            return;
        m_edit.fontFamily = f.family();
        m_edit.fontPointSize = f.pointSizeF();
        fontName->setText(fontTitle(m_edit));
        changed();
    });
    connect(custom, &QLineEdit::editingFinished, this, [this, custom, changed] {
        m_edit.customTitle = custom->text();
        changed();
    });
    auto bindNumber = [&](QLineEdit *edit, int Profile::*field) {
        connect(edit, &QLineEdit::editingFinished, this, [this, edit, field, changed] {
            m_edit.*field = edit->text().toInt();
            changed();
        });
    };
    bindNumber(cols, &Profile::columns);
    bindNumber(rows, &Profile::rows);
    bindNumber(sbRows, &Profile::scrollback);
    connect(someRows, &QRadioButton::toggled, this, [this, sbRows, changed](bool on) {
        sbRows->setEnabled(on);
        if (m_loading)
            return;
        m_edit.scrollback = on ? sbRows->text().toInt() : 0;
        changed();
    });
    connect(runs, &QCheckBox::toggled, this, [this, runCmd, changed](bool on) {
        runCmd->setEnabled(on);
        if (m_loading)
            return;
        m_edit.command = on ? runCmd->text() : QString();
        changed();
    });
    connect(runCmd, &QLineEdit::editingFinished, this, [this, runCmd, changed] {
        m_edit.command = runCmd->text();
        changed();
    });
    connect(exit, &PopUp::activated, this, [this, exit, changed] {
        m_edit.onExit = Profile::ExitAction(exit->currentIndex());
        changed();
    });
    connect(term, &PopUp::activated, this, [this, term, changed] {
        m_edit.termType = term->currentText();
        changed();
    });
    connect(encoding, &PopUp::activated, this, [this, encoding, changed] {
        const QString codec = encoding->currentData().toString();
        if (codec.isEmpty()) {
            encoding->setCurrentIndex(qMax(0, encoding->findData(m_edit.encoding)));
            selectPane(3);
            return;
        }
        m_edit.encoding = codec;
        changed();
    });

    connect(m_list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *it) {
        if (it)
            loadProfile(it->data(0, Qt::UserRole).toString());
    });
    auto add = [this](Profile p, const QString &wanted) {
        // The next free name, as "Basic 1" after "Basic".
        const QStringList taken = Profiles::instance().names();
        p.name = wanted;
        for (int n = 1; taken.contains(p.name); ++n)
            p.name = QStringLiteral("%1 %2").arg(wanted).arg(n);
        p.builtIn = false;
        m_edit = p;
        Profiles::instance().set(p);
        refreshList();
    };
    connect(plus, &GradientButton::clicked, this, [add] { add(Profiles::builtIns().first(), tr("Untitled")); });
    connect(minus, &GradientButton::clicked, this, [this] {
        if (m_edit.builtIn)
            return;
        Profiles::instance().remove(m_edit.name);
        m_edit.name.clear();
        refreshList();
    });
    auto *actions = new QMenu(this);
    actions->addAction(tr("Duplicate Settings"), this, [this, add] { add(m_edit, m_edit.name); });
    actions->addAction(tr("Restore Defaults"), this, [this] {
        Profiles::instance().remove(m_edit.name);
        refreshList();
        store();
    });
    gear->setMenu(actions);
    connect(def, &GradientButton::clicked, this, [this] {
        Profiles::instance().setDefaultName(m_edit.name);
        refreshList();
    });
    refreshList();
    return w;
}

QString PrefsWindow::fontTitle(const Profile &p)
{
    QFont f(p.fontFamily);
    f.setPointSizeF(p.fontPointSize);
    QString style = QFontDatabase::styleString(f);
    // Qt's word for the plain face; the fonts call it Regular.
    if (style == QLatin1String("Normal"))
        style = QStringLiteral("Regular");
    return tr("%1 %2 pt.").arg(style.isEmpty() ? p.fontFamily : p.fontFamily + QLatin1Char(' ') + style).arg(p.fontPointSize);
}

void PrefsWindow::refreshList()
{
    const QString cur = m_edit.name.isEmpty() ? Profiles::instance().defaultName() : m_edit.name;
    const QSignalBlocker b(m_list);
    m_list->clear();
    for (const QString &n : Profiles::instance().names()) {
        auto *it = new QTreeWidgetItem(m_list);
        it->setData(0, Qt::UserRole, n);
        if (n == cur)
            m_list->setCurrentItem(it);
    }
    loadProfile(cur);
}

void PrefsWindow::loadProfile(const QString &name)
{
    m_edit = Profiles::instance().get(name);
    m_makeDefault->setEnabled(m_edit.name != Profiles::instance().defaultName());
    if (m_fill)
        m_fill();
}

void PrefsWindow::store()
{
    Profiles::instance().set(m_edit);
    for (TermWindow *w : TermWindow::all())
        for (TermView *t : w->views())
            if (t->profileName() == m_edit.name)
                t->setProfile(m_edit);
    m_list->viewport()->update();
}
