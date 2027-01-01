#include "Chrome.h"
#include "FilePanel.h"

#include "FileUtil.h"
#include "Panels.h"
#include "SmartFolders.h"
#include "Theme.h"
#include "Views.h"

#include <QDragEnterEvent>
#include <QHash>
#include <QContextMenuEvent>
#include <QApplication>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QHelpEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLineEdit>
#include <QAbstractButton>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>
#include <QStandardPaths>
#include <QPainterPath>
#include <QToolTip>
#include <QUrl>
#include <QWindow>

static QColor g118() { return QColor(118, 118, 118); }

static QString darwinismWindowSetting(const QString &key, const QString &fallback)
{
    const QString cfg = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
        + QStringLiteral("/darwinism/plain.json");
    QFile f(cfg);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonValue v = QJsonDocument::fromJson(f.readAll()).object()
            .value(QStringLiteral("window")).toObject().value(key);
        if (v.isString())
            return v.toString();
    }
    return fallback;
}

static bool windowActive(const QWidget *w)
{
    return Theme::isActive(w);
}

static QPainterPath roundedRect(const QRectF &r, qreal radius)
{
    QPainterPath p;
    p.addRoundedRect(r, radius, radius);
    return p;
}

bool startWindowMoveIfDragged(QWidget *w, const QPoint &pressPos, const QPoint &pos, bool &armed)
{
    if (!armed || (pos - pressPos).manhattanLength() < 3)
        return false;
    armed = false;
    return Theme::startSystemMove(w);
}

SegButton::SegButton(const QVector<Glyph::Id> &glyphs, int segWidth, QWidget *parent)
    : QWidget(parent)
    , m_glyphs(glyphs)
    , m_enabled(glyphs.size(), true)
    , m_segWidth(segWidth)
{
    setFixedSize(sizeHint());
    setAttribute(Qt::WA_Hover, true);
}

QSize SegButton::sizeHint() const
{
    if (!m_words.isEmpty())
        return QSize(QFontMetrics(Theme::font(11)).horizontalAdvance(m_words) + 12, 23);
    const int gap = m_separated && m_glyphs.size() > 1 ? 1 : 0;
    return QSize(m_glyphs.size() * m_segWidth + (m_glyphs.size() - 1) * gap + 1, 23);
}

void SegButton::setSeparated(bool on)
{
    if (m_separated == on)
        return;
    m_separated = on;
    setFixedSize(sizeHint());
    update();
}

void SegButton::setChecked(int seg)
{
    m_checked = seg;
    update();
}

void SegButton::setSegmentEnabled(int seg, bool on)
{
    if (seg >= 0 && seg < m_enabled.size() && m_enabled[seg] != on) {
        m_enabled[seg] = on;
        update();
    }
}

void SegButton::setMenu(QMenu *menu, bool showArrow)
{
    m_menu = menu;
    m_arrow = showArrow;
    update();
}

void SegButton::setToolTips(const QStringList &tips)
{
    m_tips = tips;
}

void SegButton::setWords(const QString &words)
{
    if (words == m_words)
        return;
    m_words = words;
    setFixedSize(sizeHint());
    update();
}

int SegButton::segmentAt(int x) const
{
    if (!m_words.isEmpty())
        return 0;
    const int step = m_segWidth + (m_separated ? 1 : 0);
    return qBound(0, x / qMax(1, step), m_glyphs.size() - 1);
}

bool SegButton::event(QEvent *e)
{
    if (e->type() == QEvent::ToolTip) {
        auto *he = static_cast<QHelpEvent *>(e);
        const int seg = segmentAt(he->pos().x());
        if (seg < m_tips.size())
            QToolTip::showText(he->globalPos(), m_tips[seg], this);
        return true;
    }
    return QWidget::event(e);
}

void SegButton::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const FinderColors &c = Theme::c();
    const int W = width();
    const int H = 22;
    const bool active = windowActive(this);
    const qreal radius = 3.5;

    if (!m_words.isEmpty()) {
        QColor ink = c.titleText;
        if (!m_enabled.contains(true) || !active)
            ink.setAlphaF(0.45);
        if (m_pressed >= 0)
            p.fillPath(roundedRect(QRectF(0, 1, W, H - 2), radius), QColor(0, 0, 0, 40));
        p.setFont(Theme::font(11));
        p.setPen(ink);
        p.drawText(QRect(0, 0, W, H), Qt::AlignCenter, m_words);
        return;
    }
    const int n = m_glyphs.size();
    if (m_separated && n > 1) {
        const int gap = 1;
        for (int i = 0; i < n; ++i) {
            const qreal bx = i * (m_segWidth + gap);
            const QRectF bRect(bx, 0, m_segWidth, H);
            const bool on = i == m_pressed || (m_exclusive && i == m_checked);
            const bool drawBorder = (on ? c.btnPressedBorder.alpha() : qMax(c.btnBorderTop.alpha(), c.btnBorderBottom.alpha())) > 0;
            p.fillPath(roundedRect(bRect.translated(0, 1), radius), c.btnUnderHighlight);
            const QPainterPath bOuter = roundedRect(bRect, radius);
            const QPainterPath bFill = drawBorder ? roundedRect(bRect.adjusted(1, 1, -1, -1), radius - 1) : bOuter;
            if (on) {
                if (drawBorder)
                    p.fillPath(bOuter, c.btnPressedBorder);
                QLinearGradient pressed(0, 1, 0, H - 1);
                pressed.setColorAt(0, c.btnPressedTop);
                pressed.setColorAt(1, c.btnPressedBottom);
                p.fillPath(bFill, pressed);
            } else {
                if (drawBorder) {
                    QLinearGradient border(0, 0, 0, H);
                    border.setColorAt(0, c.btnBorderTop);
                    border.setColorAt(1, c.btnBorderBottom);
                    p.fillPath(bOuter, border);
                }
                QLinearGradient fill(0, 1, 0, H - 1);
                fill.setColorAt(0, c.btnTop);
                fill.setColorAt(1, c.btnBottom);
                p.fillPath(bFill, fill);
            }
        }
        if (!active)
            p.setOpacity(0.55);
        for (int i = 0; i < n; ++i) {
            const qreal bx = i * (m_segWidth + gap);
            const bool on = i == m_pressed || (m_exclusive && i == m_checked);
            QColor col = on ? c.glyphOn : c.glyph;
            QColor emb = on ? c.glyphOnEmboss : c.glyphEmboss;
            if (!m_enabled[i]) {
                col.setAlphaF(0.38);
                emb.setAlphaF(emb.alphaF() * 0.5);
            }
            const qreal cx = bx + m_segWidth / 2.0 + 0.5;
            const QRectF glyphRect(cx - 8, H / 2.0 - 8, 16, 16);
            if (!Glyph::paintToolbar(p, m_glyphs[i], glyphRect, col, emb))
                Glyph::paintEmbossed(p, m_glyphs[i], glyphRect, col, emb);
        }
        return;
    }

    p.fillPath(roundedRect(QRectF(0, 1, W, H), radius), c.btnUnderHighlight);
    QLinearGradient border(0, 0, 0, H);
    border.setColorAt(0, c.btnBorderTop);
    border.setColorAt(1, c.btnBorderBottom);
    const QPainterPath outer = roundedRect(QRectF(0, 0, W, H), radius);
    p.fillPath(outer, border);
    const QPainterPath inner = roundedRect(QRectF(1, 1, W - 2, H - 2), radius - 1);
    QLinearGradient fill(0, 1, 0, H - 1);
    fill.setColorAt(0, c.btnTop);
    fill.setColorAt(1, c.btnBottom);
    p.fillPath(inner, fill);

    for (int i = 0; i < n; ++i) {
        const bool on = i == m_pressed || (m_exclusive && i == m_checked);
        if (!on)
            continue;
        const QRectF seg(i * m_segWidth, 0, m_segWidth + 1, H);
        p.save();
        p.setClipRect(seg);
        p.fillPath(outer, c.btnPressedBorder);
        QLinearGradient pressed(0, 1, 0, H - 1);
        pressed.setColorAt(0, c.btnPressedTop);
        pressed.setColorAt(1, c.btnPressedBottom);
        p.fillPath(inner, pressed);
        if (c.mojave) {
            p.restore();
            continue;
        }
        p.setClipPath(inner, Qt::IntersectClip);
        p.fillRect(QRectF(seg.x(), 1, seg.width(), 2), QColor(0, 0, 0, c.dark ? 60 : 30));
        p.fillRect(QRectF(seg.x() + 1, 1, 1, H - 2), QColor(0, 0, 0, 22));
        p.fillRect(QRectF(seg.right() - 2, 1, 1, H - 2), QColor(0, 0, 0, 22));
        p.restore();
    }
    for (int i = 1; i < n; ++i) {
        const bool nearOn = (m_exclusive && (i == m_checked || i - 1 == m_checked)) || i == m_pressed || i - 1 == m_pressed;
        // A line between two raised buttons stops short of the frame.
        const int inset = Theme::mavericks() && !nearOn ? 3 : 1;
        p.fillRect(QRectF(i * m_segWidth, inset, 1, H - 2 * inset), nearOn ? c.btnPressedBorder : c.btnDivider);
    }

    if (!active)
        p.setOpacity(0.55);
    const bool pulldown = m_menu && m_arrow && n == 1;
    for (int i = 0; i < n; ++i) {
        const bool on = i == m_pressed || (m_exclusive && i == m_checked);
        QColor col = on ? c.glyphOn : c.glyph;
        QColor emb = on ? c.glyphOnEmboss : c.glyphEmboss;
        if (!m_enabled[i]) {
            col.setAlphaF(0.38);
            emb.setAlphaF(emb.alphaF() * 0.5);
        }
        const qreal cx = pulldown ? 15 : i * m_segWidth + m_segWidth / 2.0 + 0.5;
        const QRectF glyphRect(cx - 8, H / 2.0 - 8, 16, 16);
        if (!Glyph::paintToolbar(p, m_glyphs[i], glyphRect, col, emb))
            Glyph::paintEmbossed(p, m_glyphs[i], glyphRect, col, emb);
        if (pulldown) {
            const QRectF arrowRect(W - 18, H / 2.0 - 7.5, 16, 16);
            if (!Glyph::paintToolbar(p, Glyph::Dropdown, arrowRect, col, emb))
                Glyph::paintEmbossed(p, Glyph::Dropdown, arrowRect, col, emb);
        }
    }
}

void SegButton::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    const int seg = segmentAt(e->pos().x());
    if (!m_words.isEmpty() && m_glyphs.size() > 1) {
        // One word stands for several buttons: a menu tells them apart.
        QMenu menu(this);
        for (int i = 0; i < m_glyphs.size(); ++i) {
            QAction *a = menu.addAction(m_tips.value(i), this, [this, i] {
                if (m_exclusive)
                    m_checked = i;
                emit clicked(i);
            });
            a->setEnabled(m_enabled[i]);
            a->setCheckable(m_exclusive);
            a->setChecked(m_exclusive && m_checked == i);
        }
        menu.exec(mapToGlobal(QPoint(0, height() + 1)));
        return;
    }
    if (!m_enabled[seg])
        return;
    m_pressed = seg;
    update();
    if (m_menu) {
        emit aboutToShowMenu();
        m_menu->exec(mapToGlobal(QPoint(0, height() + 1)));
        m_pressed = -1;
        update();
    }
}

void SegButton::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_pressed < 0)
        return;
    const int seg = m_pressed;
    m_pressed = -1;
    update();
    if (rect().contains(e->pos()) && segmentAt(e->pos().x()) == seg) {
        if (m_exclusive)
            m_checked = seg;
        emit clicked(seg);
    }
}

SearchField::SearchField(QWidget *parent)
    : QWidget(parent)
    , m_edit(new QLineEdit(this))
{
    m_edit->setFrame(false);
    m_edit->setFocusPolicy(Qt::ClickFocus);
    m_edit->setFont(Theme::font(12));
    m_edit->setAttribute(Qt::WA_MacShowFocusRect, false);
    m_edit->installEventFilter(this);
    auto styleEdit = [this] {
        const FinderColors &c = Theme::c();
        m_edit->setStyleSheet(QStringLiteral("QLineEdit{background:transparent;border:none;padding:0;color:%1;"
                                             "selection-background-color:%2;selection-color:%3;}")
                                  .arg(c.fieldText.name(), c.textSel.name(), c.textSelText.name()));
    };
    styleEdit();
    connect(&Theme::instance(), &Theme::changed, this, styleEdit);
    auto placeholder = [this] { m_edit->setPlaceholderText(Theme::mojave() ? tr("Search") : QString()); };
    placeholder();
    connect(&Theme::instance(), &Theme::changed, this, placeholder);
    connect(m_edit, &QLineEdit::textEdited, this, [this](const QString &t) {
        update();
        emit textEdited(t);
    });
    connect(m_edit, &QLineEdit::returnPressed, this, &SearchField::returnPressed);
    setCursor(Qt::IBeamCursor);
    setFixedHeight(29);
}

QString SearchField::text() const
{
    return m_edit->text();
}

void SearchField::setText(const QString &text)
{
    m_edit->setText(text);
    update();
}

void SearchField::clear()
{
    m_edit->clear();
    update();
}

void SearchField::focusField()
{
    m_edit->setFocus(Qt::ShortcutFocusReason);
    m_edit->selectAll();
}

QRectF SearchField::fieldRect() const
{
    return QRectF(3, 3, width() - 6, 22);
}

void SearchField::resizeEvent(QResizeEvent *)
{
    const QRectF f = fieldRect();
    m_edit->setGeometry(int(f.x()) + 22, int(f.y()) + 3, int(f.width()) - 22 - 22, 16);
}

void SearchField::paintEvent(QPaintEvent *)
{
    const FinderColors &c = Theme::c();
    QPalette pal = m_edit->palette();
    pal.setColor(QPalette::Base, Qt::transparent);
    pal.setColor(QPalette::Text, c.fieldText);
    if (c.mojave)
        pal.setColor(QPalette::PlaceholderText, c.dark ? QColor(143, 143, 146) : QColor(170, 170, 170));
    if (pal != m_edit->palette())
        m_edit->setPalette(pal);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRectF f = fieldRect();
    if (c.mojave) {
        const qreal hh = f.height();
        if (c.dark) {
            QLinearGradient g(f.topLeft(), f.bottomLeft());
            g.setColorAt(0, QColor(112, 112, 115));
            g.setColorAt(0.5 / hh, QColor(112, 112, 115));
            g.setColorAt(0.5 / hh + 0.001, QColor(106, 106, 109));
            g.setColorAt(1, QColor(102, 102, 105));
            p.fillPath(roundedRect(f, 5), g);
        } else {
            QLinearGradient edge(f.topLeft(), f.bottomLeft());
            edge.setColorAt(0, QColor(0, 0, 0, 26));
            edge.setColorAt(1 - 1 / hh, QColor(0, 0, 0, 26));
            edge.setColorAt(1, QColor(0, 0, 0, 62));
            p.fillPath(roundedRect(f, 5), edge);
            QLinearGradient face(f.topLeft(), f.bottomLeft());
            face.setColorAt(0, QColor(252, 252, 252));
            face.setColorAt(0.1, QColor(246, 246, 246));
            face.setColorAt(1, QColor(243, 243, 243));
            p.fillPath(roundedRect(f.adjusted(0.5, 0.5, -0.5, -0.5), 4.5), face);
        }
        if (m_edit->hasFocus()) {
            p.setPen(QPen(c.focusRing, 3.0));
            p.setBrush(Qt::NoBrush);
            p.drawPath(roundedRect(f.adjusted(-1, -1, 1, 1), 6));
        }
        const QColor icon = c.dark ? QColor(233, 233, 233) : QColor(85, 85, 85);
        Glyph::paint(p, Glyph::Search, QRectF(f.x() + 5, f.y() + (hh - 16) / 2, 16, 16), icon);
        if (!m_edit->text().isEmpty())
            Glyph::paint(p, Glyph::ClearField, QRectF(f.right() - 19, f.y() + (hh - 16) / 2, 16, 16), c.fieldIcon);
        return;
    }
    const qreal r = f.height() / 2;
    p.fillPath(roundedRect(f.translated(0, 1), r), c.btnUnderHighlight);
    QLinearGradient border(0, f.top(), 0, f.bottom());
    border.setColorAt(0, c.fieldBorderTop);
    border.setColorAt(1, c.fieldBorderBottom);
    p.fillPath(roundedRect(f, r), border);
    const QRectF in = f.adjusted(1, 1, -1, -1);
    QLinearGradient fill(0, in.top(), 0, in.bottom());
    fill.setColorAt(0, c.fieldShade);
    fill.setColorAt(2.0 / in.height(), c.fieldFill);
    fill.setColorAt(1, c.fieldFill);
    p.fillPath(roundedRect(in, r - 1), fill);
    if (m_edit->hasFocus()) {
        p.setPen(QPen(c.focusRing, 3.0));
        p.setBrush(Qt::NoBrush);
        p.drawPath(roundedRect(f.adjusted(-1, -1, 1, 1), r + 1));
    }
    Glyph::paint(p, Glyph::Search, QRectF(f.x() + 6, f.y() + 3, 16, 16), c.fieldIcon);
    if (!m_edit->text().isEmpty())
        Glyph::paint(p, Glyph::ClearField, QRectF(f.right() - 19, f.y() + 3, 16, 16), c.fieldIcon);
}

void SearchField::mousePressEvent(QMouseEvent *e)
{
    const QRectF f = fieldRect();
    if (!m_edit->text().isEmpty() && e->pos().x() > f.right() - 20) {
        clear();
        emit cleared();
        return;
    }
    m_edit->setFocus(Qt::MouseFocusReason);
}

bool SearchField::eventFilter(QObject *o, QEvent *e)
{
    if (o == m_edit) {
        if (e->type() == QEvent::FocusIn || e->type() == QEvent::FocusOut)
            update();
        if (e->type() == QEvent::KeyPress && static_cast<QKeyEvent *>(e)->key() == Qt::Key_Escape) {
            clear();
            emit cleared();
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}

TitleToolbar::TitleToolbar(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    nav = new SegButton({Glyph::Back, Glyph::Forward}, 26, this);
    nav->setSeparated(Theme::mojave());
    nav->setToolTips({tr("Back"), tr("Forward")});
    view = new SegButton({Glyph::ViewIcons, Glyph::ViewList, Glyph::ViewColumns, Glyph::ViewCoverFlow}, Theme::mojave() ? 27 : 28, this);
    view->setExclusive(true);
    view->setToolTips({tr("Icons"), tr("List"), tr("Columns"), Theme::mojave() ? tr("Gallery") : tr("Cover Flow")});
    const int menuW = Theme::mojave() ? 46 : 39, plainW = Theme::mojave() ? 38 : 39;
    arrange = new SegButton({Glyph::Arrange}, menuW, this);
    arrange->setToolTips({tr("Arrange")});
    share = new SegButton({Glyph::Share}, plainW, this);
    share->setToolTips({tr("Share")});
    tags = new SegButton({Glyph::Tags}, plainW, this);
    tags->setToolTips({tr("Edit Tags")});
    quickLook = new SegButton({Glyph::QuickLook}, 39, this);
    quickLook->setToolTips({tr("Quick Look")});
    action = new SegButton({Glyph::Action}, menuW, this);
    newItem = new SegButton({Glyph::NewItem}, 39, this);
    action->setToolTips({tr("Action")});
    newItem->setToolTips({tr("New Folder or Document")});
    auto single = [this, plainW](Glyph::Id glyph, const QString &tip) {
        auto *b = new SegButton({glyph}, plainW, this);
        b->setToolTips({tip});
        b->hide();
        return b;
    };
    path = new SegButton({Glyph::TbPath}, menuW, this);
    path->setToolTips({tr("See the location of the current folder")});
    path->hide();
    eject = single(Glyph::TbEject, tr("Eject disks and unmount servers"));
    burn = single(Glyph::TbBurn, tr("Burn files, folders, and burn folders to a disc"));
    newFolder = single(Glyph::TbNewFolder, tr("Create a new folder in the current location"));
    trash = single(Glyph::TbDelete, tr("Move the selected item to the Trash"));
    connect_ = single(Glyph::TbConnect, tr("Connect to a server"));
    info = single(Glyph::TbInfo, tr("See information about the selected files and folders"));
    customize = single(Glyph::TbCustomize, tr("Change the items in the toolbar"));
    search = new SearchField(this);
    m_items = defaultItems();
    if (Theme::mavericks())
        reloadItems();
    for (const QString &id : allowedItems())
        if (QWidget *w = widgetFor(id))
            w->installEventFilter(this);
    search->edit()->installEventFilter(this);
    setAcceptDrops(Theme::mavericks());
    setTabsVisible(false);
}

QStringList TitleToolbar::allowedItems()
{
    return QStringLiteral("BACK PATH ARNG SWCH ACTN EJCT BURN CMTB sepa spac flxs NFLD TRSH CNCT INFO SRCH QUIK SHAR LABL")
        .split(QLatin1Char(' '));
}

QStringList TitleToolbar::defaultItems()
{
    return QStringLiteral("BACK flxs SWCH ARNG ACTN SHAR LABL flxs flxs SRCH").split(QLatin1Char(' '));
}

QString TitleToolbar::itemLabel(const QString &id)
{
    static const QHash<QString, const char *> labels = {
        {QStringLiteral("BACK"), QT_TR_NOOP("Back")},           {QStringLiteral("PATH"), QT_TR_NOOP("Path")},
        {QStringLiteral("ARNG"), QT_TR_NOOP("Arrange")},        {QStringLiteral("SWCH"), QT_TR_NOOP("View")},
        {QStringLiteral("ACTN"), QT_TR_NOOP("Action")},         {QStringLiteral("EJCT"), QT_TR_NOOP("Eject")},
        {QStringLiteral("BURN"), QT_TR_NOOP("Burn")},           {QStringLiteral("CMTB"), QT_TR_NOOP("Customize")},
        {QStringLiteral("sepa"), QT_TR_NOOP("Separator")},      {QStringLiteral("spac"), QT_TR_NOOP("Space")},
        {QStringLiteral("flxs"), QT_TR_NOOP("Flexible Space")}, {QStringLiteral("NFLD"), QT_TR_NOOP("New Folder")},
        {QStringLiteral("TRSH"), QT_TR_NOOP("Delete")},         {QStringLiteral("CNCT"), QT_TR_NOOP("Connect")},
        {QStringLiteral("INFO"), QT_TR_NOOP("Get Info")},       {QStringLiteral("SRCH"), QT_TR_NOOP("Search")},
        {QStringLiteral("QUIK"), QT_TR_NOOP("Quick Look")},     {QStringLiteral("SHAR"), QT_TR_NOOP("Share")},
        {QStringLiteral("LABL"), QT_TR_NOOP("Edit Tags")}};
    return labels.contains(id) ? tr(labels.value(id)) : QString();
}

QWidget *TitleToolbar::widgetFor(const QString &id) const
{
    const QHash<QString, QWidget *> all = {
        {QStringLiteral("BACK"), nav},    {QStringLiteral("PATH"), path},      {QStringLiteral("ARNG"), arrange},
        {QStringLiteral("SWCH"), view},   {QStringLiteral("ACTN"), action},    {QStringLiteral("EJCT"), eject},
        {QStringLiteral("BURN"), burn},   {QStringLiteral("CMTB"), customize}, {QStringLiteral("NFLD"), newFolder},
        {QStringLiteral("TRSH"), trash},  {QStringLiteral("CNCT"), connect_},  {QStringLiteral("INFO"), info},
        {QStringLiteral("SRCH"), search}, {QStringLiteral("QUIK"), quickLook}, {QStringLiteral("SHAR"), share},
        {QStringLiteral("LABL"), tags}};
    return all.value(id);
}

void TitleToolbar::reloadItems()
{
    const QSettings s;
    QStringList kept;
    const QStringList known = allowedItems();
    for (const QString &id : s.value(QStringLiteral("Toolbar/Items"), defaultItems()).toStringList())
        // Spaces may come more than once, everything else only once.
        if (known.contains(id) && (!widgetFor(id) || !kept.contains(id)))
            kept << id;
    m_items = kept;
    setDisplay(Display(qBound(0, s.value(QStringLiteral("Toolbar/Display"), int(IconOnly)).toInt(), 2)));
}

void TitleToolbar::setItems(const QStringList &items)
{
    QSettings().setValue(QStringLiteral("Toolbar/Items"), items);
    PrefsNotifier::instance().notify();
}

void TitleToolbar::setDisplay(Display display)
{
    m_display = display;
    for (const QString &id : allowedItems())
        if (auto *b = qobject_cast<SegButton *>(widgetFor(id)))
            b->setWords(display == TextOnly ? itemLabel(id) : QString());
    setTabsVisible(m_tabs);
    relayout();
    update();
}

int TitleToolbar::gradientHeight() const
{
    return m_titleHeight + (m_barHidden ? 0 : m_display == IconAndText ? 48 : Theme::mavericks() ? 32 : 33);
}

void TitleToolbar::setCustomizing(bool on)
{
    m_customizing = on;
    search->edit()->setReadOnly(on);
    relayout();
    update();
}

// The items from left to right. The search field takes what room there is up
// to its greatest width, and flexible spaces share the rest; the first one
// brings what follows it to where the files begin.
void TitleToolbar::relayoutItems()
{
    constexpr int kGap = 8, kLeft = 7, kFilesLeft = 140, kLeastSearch = 120, kMostSearch = 329;
    const int y = m_titleHeight + 2, right = width() - 5;
    m_places.fill(QRect(), m_items.size());
    for (const QString &id : allowedItems())
        if (!m_items.contains(id) || m_barHidden)
            if (QWidget *w = widgetFor(id))
                w->hide();
    if (m_barHidden)
        return;
    auto least = [this](const QString &id) {
        if (id == QLatin1String("SRCH"))
            return kLeastSearch;
        if (id == QLatin1String("flxs"))
            return m_customizing ? 20 : 0;
        if (id == QLatin1String("spac"))
            return 32;
        if (id == QLatin1String("sepa"))
            return 12;
        const QWidget *w = widgetFor(id);
        return qMax(w->width(), m_display == IconAndText ? QFontMetrics(Theme::font(11)).horizontalAdvance(itemLabel(id)) + 4 : 0);
    };
    QVector<bool> shown(m_items.size(), true);
    auto needed = [&] {
        int sum = 0;
        for (int i = 0; i < m_items.size(); ++i)
            if (shown[i])
                sum += least(m_items[i]) + kGap;
        return sum - kGap;
    };
    for (int i = int(m_items.size()) - 1; i >= 0 && needed() > right - kLeft; --i)
        if (m_items[i] != QLatin1String("SRCH"))
            shown[i] = false;
    int spare = qMax(0, right - kLeft - needed());
    const int first = int(m_items.indexOf(QStringLiteral("flxs")));
    int flexes = 0, lead = 0, before = kLeft;
    for (int i = 0; i < m_items.size(); ++i) {
        if (shown[i] && m_items[i] == QLatin1String("flxs"))
            ++flexes;
        if (i < first && shown[i])
            before += least(m_items[i]) + kGap;
    }
    if (first > 0 && flexes > 1 && shown[first])
        lead = qBound(0, kFilesLeft - before - kGap - least(QStringLiteral("flxs")), spare);
    spare -= lead;
    int field = m_items.contains(QStringLiteral("SRCH")) ? qMin(spare, kMostSearch - kLeastSearch) : 0;
    spare -= field;
    const int sharing = lead > 0 ? flexes - 1 : flexes;
    int x = kLeft;
    for (int i = 0; i < m_items.size(); ++i) {
        const QString &id = m_items[i];
        QWidget *w = widgetFor(id);
        if (!shown[i]) {
            if (w)
                w->hide();
            continue;
        }
        int wide = least(id);
        if (id == QLatin1String("flxs"))
            wide += i == first && lead > 0 ? lead : sharing > 0 ? spare / sharing : 0;
        else if (id == QLatin1String("SRCH"))
            wide += field;
        // Without anything flexible to its left, the field still ends at the right.
        m_places[i] = QRect(x, m_titleHeight, wide, gradientHeight() - m_titleHeight);
        if (id == QLatin1String("SRCH"))
            search->setGeometry(x - 3, y - 3, wide + 6, 29);
        else if (w)
            w->move(x + (wide - w->width()) / 2, y);
        if (w) {
            w->show();
        }
        x += wide + kGap;
    }
}

int TitleToolbar::itemAt(int x) const
{
    for (int i = 0; i < m_places.size(); ++i)
        if (!m_places[i].isEmpty() && x >= m_places[i].left() - 4 && x <= m_places[i].right() + 4)
            return i;
    return -1;
}

int TitleToolbar::gapAt(int x) const
{
    int gap = 0;
    for (int i = 0; i < m_places.size(); ++i)
        if (!m_places[i].isEmpty() && x > m_places[i].center().x())
            gap = i + 1;
    return gap;
}

QPixmap TitleToolbar::itemPicture(const QString &id)
{
    QWidget *w = widgetFor(id);
    const qreal dpr = devicePixelRatioF();
    const QSize size = !w ? QSize(32, 29) : w == search ? QSize(146, 29) : w->size();
    QPixmap out(size * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    if (w) {
        const QRect was = w->geometry();
        if (w == search)
            w->resize(size);
        // As if it could be used now; Back and Forward keep their state.
        auto *button = qobject_cast<SegButton *>(w);
        const bool grey = button && id != QLatin1String("BACK") && !button->segmentEnabled(0);
        if (grey)
            button->setSegmentEnabled(0, true);
        w->render(&out, QPoint(), QRegion(), QWidget::DrawChildren);
        if (grey)
            button->setSegmentEnabled(0, false);
        w->setGeometry(was);
        return out;
    }
    QPainter p(&out);
    if (id == QLatin1String("sepa")) {
        for (int y = 5; y < 23; y += 3)
            p.fillRect(QRect(15, y, 1, 1), QColor(90, 90, 90));
        return out;
    }
    p.setPen(QColor(110, 110, 110));
    p.drawRect(QRectF(0.5, 0.5, size.width() - 1, size.height() - 1));
    if (id == QLatin1String("flxs")) {
        p.setPen(QColor(60, 60, 60));
        p.drawLine(QPointF(2, 14.5), QPointF(29, 14.5));
        p.setBrush(QColor(60, 60, 60));
        p.drawPolygon(QPolygonF({QPointF(2, 14.5), QPointF(6, 12.5), QPointF(6, 16.5)}));
        p.drawPolygon(QPolygonF({QPointF(30, 14.5), QPointF(26, 12.5), QPointF(26, 16.5)}));
    }
    return out;
}

// Moves an item, or takes it away if it is let go of outside the bar.
void TitleToolbar::dragItem(int item)
{
    if (item < 0 || item >= m_items.size())
        return;
    const QString id = m_items[item];
    auto *drag = new QDrag(this);
    auto *mime = new QMimeData;
    mime->setData(QLatin1String(kItemMime), id.toLatin1());
    drag->setMimeData(mime);
    const QPixmap picture = itemPicture(id);
    drag->setPixmap(picture);
    drag->setHotSpot(QPoint(int(picture.width() / picture.devicePixelRatio()) / 2, 12));
    QStringList left = m_items;
    left.removeAt(item);
    const QStringList before = m_items;
    m_items = left;
    relayout();
    update();
    if (drag->exec(Qt::MoveAction) == Qt::IgnoreAction)
        setItems(left);
    else if (m_items == left)
        setItems(before);
}

bool TitleToolbar::eventFilter(QObject *o, QEvent *e)
{
    const auto type = e->type();
    if (!Theme::mavericks() || (type != QEvent::MouseButtonPress && type != QEvent::MouseMove && type != QEvent::MouseButtonRelease &&
                                type != QEvent::MouseButtonDblClick && type != QEvent::ContextMenu))
        return QWidget::eventFilter(o, e);
    auto *w = static_cast<QWidget *>(o);
    if (type == QEvent::ContextMenu)
        return w != search->edit();
    auto *m = static_cast<QMouseEvent *>(e);
    const QPoint here = w->mapTo(this, m->pos());
    if (type == QEvent::MouseButtonPress && m->button() == Qt::RightButton && w != search->edit()) {
        emit toolbarContextMenuRequested(m->globalPos(), itemAt(here.x()));
        return true;
    }
    // Command moves an item at any time.
    if (type == QEvent::MouseButtonPress && m->button() == Qt::LeftButton &&
        (m_customizing || (m->modifiers() & Qt::MetaModifier))) {
        m_armedItem = itemAt(here.x());
        m_armedPos = here;
        return true;
    }
    if (m_armedItem >= 0) {
        if (type == QEvent::MouseMove && (here - m_armedPos).manhattanLength() >= QApplication::startDragDistance()) {
            const int item = m_armedItem;
            m_armedItem = -1;
            dragItem(item);
        } else if (type == QEvent::MouseButtonRelease) {
            m_armedItem = -1;
        }
        return true;
    }
    return m_customizing ? true : QWidget::eventFilter(o, e);
}

void TitleToolbar::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasFormat(QLatin1String(kItemMime)))
        e->acceptProposedAction();
}

void TitleToolbar::dragMoveEvent(QDragMoveEvent *e)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPoint at = e->position().toPoint();
#else
    const QPoint at = e->pos();
#endif
    const int gap = at.y() >= m_titleHeight ? gapAt(at.x()) : -1;
    e->setAccepted(gap >= 0 && e->mimeData()->hasFormat(QLatin1String(kItemMime)));
    if (gap != m_dropGap) {
        m_dropGap = gap;
        update();
    }
}

void TitleToolbar::dragLeaveEvent(QDragLeaveEvent *)
{
    m_dropGap = -1;
    update();
}

void TitleToolbar::dropEvent(QDropEvent *e)
{
    const QString id = QString::fromLatin1(e->mimeData()->data(QLatin1String(kItemMime)));
    const int gap = m_dropGap;
    m_dropGap = -1;
    update();
    if (id.isEmpty() || gap < 0)
        return;
    e->acceptProposedAction();
    if (id == QLatin1String(kDefaultSet)) {
        setItems(defaultItems());
        return;
    }
    QStringList items = m_items;
    int at = qMin(gap, int(items.size()));
    const int had = widgetFor(id) ? int(items.indexOf(id)) : -1;
    if (had >= 0) {
        items.removeAt(had);
        if (had < at)
            --at;
    }
    items.insert(at, id);
    setItems(items);
}

void TitleToolbar::setTitle(const QString &title, const QIcon &icon)
{
    m_title = title;
    m_icon = icon;
    update(QRect(0, 0, width(), m_titleHeight));
}

void TitleToolbar::setProxyPath(const QString &path)
{
    m_proxyPath = path;
}

void TitleToolbar::setTabsVisible(bool visible)
{
    m_tabs = visible;
    setFixedHeight(gradientHeight() + (visible ? 0 : 1));
    update();
}

void TitleToolbar::setToolbarVisible(bool visible)
{
    m_barHidden = !visible;
    setTabsVisible(m_tabs);
    relayout();
}

void TitleToolbar::setSystemTitleBar(bool system)
{
    m_system = system;
    m_titleHeight = system ? 0 : 22;
    setTabsVisible(m_tabs);
    relayout();
}

void TitleToolbar::setSquareCorners(bool square)
{
    m_square = square;
    update();
}

void TitleToolbar::resizeEvent(QResizeEvent *)
{
    relayout();
}

void TitleToolbar::relayout()
{
    const int y = m_titleHeight + 2;
    if (Theme::snowLeopard()) {
        nav->move(8, y);
        view->move(70, y);
        action->move(188, y);
        for (SegButton *b : {arrange, share, tags, quickLook, newItem})
            b->hide();
        for (SegButton *b : {nav, view, action})
            b->setVisible(!m_barHidden);
        search->setVisible(!m_barHidden);
        if (m_barHidden)
            return;
        const int right = width() - 8;
        const int w = qBound(120, right - (action->geometry().right() + 24), 243);
        search->setGeometry(right - w - 3, y - 3, w + 6, 29);
        return;
    }
    // The usual items stand where they were measured.
    if (Theme::mavericks() && (m_items != defaultItems() || m_display != IconOnly || m_customizing)) {
        relayoutItems();
        return;
    }
    for (SegButton *b : {path, eject, burn, newFolder, trash, connect_, info, customize})
        b->hide();
    const bool moj = Theme::mojave();
    nav->move(7, y);
    view->move(moj ? 158 : 140, y);
    const bool lion = Theme::mountainLion();
    arrange->move(moj ? 276 : lion ? 308 : 260, y);
    action->move(moj ? 330 : lion ? 260 : 308, y);
    share->move(moj ? 384 : 356, y);
    tags->move(moj ? 430 : 404, y);
    quickLook->hide();
    newItem->hide();

    const int right = width() - (moj ? 4 : 5);
    const int minSearch = 120, maxSearch = moj ? 328 : 329;
    const QList<SegButton *> order = lion ? QList<SegButton *>{share, arrange, action} : QList<SegButton *>{tags, share, action, arrange};
    int lastRight = (lion ? share : tags)->geometry().right();
    for (SegButton *b : {nav, view, arrange, action, share, tags})
        b->setVisible(!m_barHidden && !(lion && b == tags));
    search->setVisible(!m_barHidden);
    if (m_barHidden)
        return;
    for (SegButton *b : order) {
        if (right - (lastRight + 24) >= minSearch)
            break;
        b->hide();
        lastRight = b->x() - 8;
    }
    const int w = qBound(minSearch, right - (lastRight + 24), maxSearch);
    search->setGeometry(right - w - 3, y - 3, w + 6, 29);
    if (!Theme::mavericks())
        return;
    // For the pointer: where each of defaultItems() is.
    m_places.fill(QRect(), m_items.size());
    for (int i = 0; i < m_items.size(); ++i)
        if (const QWidget *item = widgetFor(m_items[i]); item && !item->isHidden())
            m_places[i] = QRect(item->x(), m_titleHeight, item->width(), 33);
}

int TitleToolbar::lightAt(const QPoint &p) const
{
    if (m_system)
        return -1;
    for (int i = 0; i < 3; ++i)
        if (lightRect(i).adjusted(-2, -2, 2, 2).contains(p))
            return i;
    if (fullscreenRect().contains(p) && !Theme::mojave())
        return 3;
    return -1;
}

void TitleToolbar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const FinderColors &c = Theme::c();
    const bool active = windowActive(this);
    const int w = width();
    const int gh = gradientHeight();
    const qreal r = (m_square || m_system) ? 0 : 4.5;

    QPainterPath shape;
    shape.moveTo(0, height());
    shape.lineTo(0, r);
    if (r > 0)
        shape.arcTo(QRectF(0, 0, 2 * r, 2 * r), 180, -90);
    shape.lineTo(w - r, 0);
    if (r > 0)
        shape.arcTo(QRectF(w - 2 * r, 0, 2 * r, 2 * r), 90, -90);
    shape.lineTo(w, height());
    shape.closeSubpath();

    p.fillPath(shape, Glyph::barShading(0, gh, active));
    p.save();
    p.setClipPath(shape);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(QRectF(0, 0, w, 1 / p.device()->devicePixelRatioF()), c.toolbarHighlight); // one device pixel
    if (!m_tabs)
        p.fillRect(QRect(0, gh, w, 1), active ? c.toolbarLine : c.toolbarLineInactive);
    p.restore();

    if (Theme::mavericks() && !m_barHidden) {
        p.setFont(Theme::font(11));
        for (int i = 0; i < m_items.size() && i < m_places.size(); ++i) {
            const QRect &place = m_places[i];
            if (place.isEmpty())
                continue;
            if (m_items[i] == QLatin1String("sepa"))
                for (int y = m_titleHeight + 4; y < m_titleHeight + 24; y += 3)
                    p.fillRect(QRect(place.center().x(), y, 1, 1), QColor(0, 0, 0, 120));
            else if (m_customizing && !widgetFor(m_items[i])) {
                p.setPen(QColor(0, 0, 0, 70));
                p.drawRect(QRectF(place.x() + 0.5, m_titleHeight + 2.5, place.width() - 1, 21));
            }
            if (m_display == IconAndText && widgetFor(m_items[i])) {
                QColor ink = c.titleText;
                ink.setAlphaF(active ? 1.0 : 0.5);
                p.setPen(ink);
                p.drawText(QRect(place.x() - 10, m_titleHeight + 27, place.width() + 20, 15), Qt::AlignCenter, itemLabel(m_items[i]));
            }
        }
        if (m_dropGap >= 0) {
            int x = 4;
            for (int i = 0; i < m_dropGap && i < m_places.size(); ++i)
                if (!m_places[i].isEmpty())
                    x = m_places[i].right() + 4;
            p.fillRect(QRect(x, m_titleHeight + 2, 2, 22), QColor(56, 117, 215));
        }
    }
    if (m_system)
        return;
    for (int i = 0; i < 3; ++i)
        Glyph::trafficLight(p, lightRect(i), Glyph::Light(i), active, m_hoverLights, m_pressedLight == i);
    if (c.snowLeopard) {
        const QRectF pill = QRectF(w - 28, 6, 20, 10);
        p.save();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, c.dark ? 20 : 120));
        p.drawRoundedRect(pill.translated(0, 0.8), 5, 5);
        p.setBrush(c.dark ? QColor(20, 20, 20) : (active ? g118() : QColor(160, 160, 160)));
        p.drawRoundedRect(pill, 5, 5);
        const QRectF in = pill.adjusted(0.9, 0.9, -0.9, -0.9);
        QLinearGradient lg(in.topLeft(), in.bottomLeft());
        const bool down = m_pressedLight == 3;
        lg.setColorAt(0, down ? QColor(170, 170, 170) : c.dark ? QColor(120, 120, 120) : Qt::white);
        lg.setColorAt(0.5, down ? QColor(190, 190, 190) : c.dark ? QColor(96, 96, 96) : QColor(238, 238, 238));
        lg.setColorAt(0.51, down ? QColor(195, 195, 195) : c.dark ? QColor(84, 84, 84) : QColor(222, 222, 222));
        lg.setColorAt(1, down ? QColor(210, 210, 210) : c.dark ? QColor(104, 104, 104) : QColor(250, 250, 250));
        p.setBrush(lg);
        p.drawRoundedRect(in, in.height() / 2, in.height() / 2);
        p.restore();
    } else if (!c.mojave) {
        Glyph::fullscreenButton(p, fullscreenRect(), c.dark, active, m_hoverFullscreen, m_pressedLight == 3);
    }

    const QFont f = Theme::font(13);
    p.setFont(f);
    const QFontMetrics fm(f);
    const int maxText = qMax(0, w - 2 * 80 - 20);
    const QString text = fm.elidedText(m_title, Qt::ElideMiddle, maxText);
    const int tw = fm.horizontalAdvance(text);
    const int total = (m_icon.isNull() ? 0 : 20) + tw;
    int x = (w - total) / 2;
    const int titleStart = x;
    if (!m_icon.isNull()) {
        m_iconRect = QRect(x, 3, 16, 16);
        m_icon.paint(&p, m_iconRect, Qt::AlignCenter, active ? QIcon::Normal : QIcon::Disabled);
        x += 20;
    } else {
        m_iconRect = QRect();
    }
    m_titleRect = QRect(titleStart, 0, total, m_titleHeight);
    Glyph::titleText(p, QRect(x, 0, tw + 2, m_titleHeight), Qt::AlignLeft | Qt::AlignVCenter, text, active);
}

void TitleToolbar::mousePressEvent(QMouseEvent *e)
{
    const bool inTitle = !m_system && m_titleRect.isValid()
        && m_titleRect.adjusted(-6, 0, 6, 0).contains(e->pos());
    const bool contextClick = e->button() == Qt::RightButton
        || (e->button() == Qt::LeftButton && (e->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)));
    if (contextClick) {
        if (inTitle) {
            emit titlePathMenuRequested(mapToGlobal(QPoint(qMax(0, m_titleRect.left() - 22), 0)));
            return;
        }
        if (e->button() == Qt::RightButton && lightAt(e->pos()) < 0) {
            emit toolbarContextMenuRequested(mapToGlobal(e->pos()), e->pos().y() >= m_titleHeight ? itemAt(e->pos().x()) : -1);
            return;
        }
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (m_customizing && e->pos().y() >= m_titleHeight && itemAt(e->pos().x()) >= 0) {
        m_armedItem = itemAt(e->pos().x()); // a space or the separator
        m_armedPos = e->pos();
        return;
    }
    const int light = lightAt(e->pos());
    if (light >= 0) {
        m_pressedLight = light;
        update();
        return;
    }
    m_pressPos = e->pos();
    if (!m_proxyPath.isEmpty() && m_iconRect.isValid() && m_iconRect.adjusted(-2, -2, 2, 2).contains(e->pos())) {
        m_proxyDragArmed = true;
        m_dragArmed = false;
        return;
    }
    m_proxyDragArmed = false;
    m_dragArmed = true;
}

void TitleToolbar::mouseMoveEvent(QMouseEvent *e)
{
    const bool hover = !m_system && QRectF(4, 0, 64, 20).contains(e->pos());
    if (hover != m_hoverLights) {
        m_hoverLights = hover;
        update(QRect(0, 0, 80, 22));
    }
    const bool overFullscreen = lightAt(e->pos()) == 3;
    if (overFullscreen != m_hoverFullscreen) {
        m_hoverFullscreen = overFullscreen;
        update(fullscreenRect().toAlignedRect());
    }
    if (m_armedItem >= 0 && (e->buttons() & Qt::LeftButton)) {
        if ((e->pos() - m_armedPos).manhattanLength() >= QApplication::startDragDistance()) {
            const int item = m_armedItem;
            m_armedItem = -1;
            dragItem(item);
        }
        return;
    }
    if (m_proxyDragArmed && (e->buttons() & Qt::LeftButton)
        && (e->pos() - m_pressPos).manhattanLength() >= QApplication::startDragDistance()) {
        m_proxyDragArmed = false;
        auto *drag = new QDrag(this);
        auto *mime = new QMimeData;
        mime->setUrls({QUrl::fromLocalFile(m_proxyPath)});
        drag->setMimeData(mime);
        if (!m_icon.isNull())
            drag->setPixmap(m_icon.pixmap(16, 16));
        drag->exec(Qt::CopyAction | Qt::MoveAction | Qt::LinkAction);
        return;
    }
    if (e->buttons() & Qt::LeftButton)
        startWindowMoveIfDragged(this, m_pressPos, e->pos(), m_dragArmed);
}

void TitleToolbar::mouseReleaseEvent(QMouseEvent *e)
{
    m_dragArmed = false;
    m_armedItem = -1;
    m_proxyDragArmed = false;
    const int pressed = m_pressedLight;
    m_pressedLight = -1;
    update(QRect(0, 0, 80, 22));
    update(fullscreenRect().toAlignedRect());
    if (pressed < 0 || lightAt(e->pos()) != pressed)
        return;
    switch (pressed) {
    case 0: emit closeClicked(); break;
    case 1: emit minimizeClicked(); break;
    case 2:
        if (!Theme::mojave() || (e->modifiers() & Qt::AltModifier) ||
            darwinismWindowSetting(QStringLiteral("maximize_button"), QStringLiteral("maximize")) != QLatin1String("full_screen"))
            emit zoomClicked();
        else
            emit fullscreenClicked();
        break;
    case 3: emit fullscreenClicked(); break;
    }
}

void TitleToolbar::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && lightAt(e->pos()) < 0) {
        const QString act = darwinismWindowSetting(QStringLiteral("title_double_click"), QStringLiteral("maximize"));
        if (act == QLatin1String("maximize"))
            emit zoomClicked();
        else if (act == QLatin1String("minimize"))
            emit minimizeClicked();
    }
}

void TitleToolbar::leaveEvent(QEvent *)
{
    if (m_hoverLights) {
        m_hoverLights = false;
        update(QRect(0, 0, 80, 22));
    }
    if (m_hoverFullscreen) {
        m_hoverFullscreen = false;
        update(fullscreenRect().toAlignedRect());
    }
}

TabBar::TabBar(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(23);
    setMouseTracking(true);
    connect(&Theme::instance(), &Theme::changed, this, [this] { reloadNativeArt(); });
    reloadNativeArt();
}

void TabBar::setTabs(const QStringList &titles, int current)
{
    m_titles = titles;
    m_current = current;
    updateNativeGeometry();
    update();
}

void TabBar::updateNativeGeometry()
{
    setFixedHeight(hasNativeArt() ? 24 : 23);
}

QImage TabBar::nativeArt(const QString &base, int density) const
{
    const QString suffix = density == 2 ? QStringLiteral("@2x") : QString();
    return m_art.value(base + suffix);
}

void TabBar::reloadNativeArt()
{
    m_art.clear();
    m_artThemeDirectory = Theme::themeDirectory();
    m_nativeArt = false;
    bool complete = Theme::mavericks() && !Theme::dark();
    QStringList bases;
    if (complete) {
        for (const QString &window : {QStringLiteral("aw"), QStringLiteral("iw")})
            for (const QString &state : {QStringLiteral("active"), QStringLiteral("inactive")})
                for (const QString &part : {QStringLiteral("fill"), QStringLiteral("left-cap"), QStringLiteral("right-cap")})
                    bases << QStringLiteral("%1-%2-tab-%3").arg(window, state, part);
        bases << QStringLiteral("add-tab");
        for (const QString &base : bases) {
            for (int density = 1; density <= 2; ++density) {
                const QString suffix = density == 2 ? QStringLiteral("@2x") : QString();
                const QString path = Theme::assetPath(QStringLiteral("finder/tabs/%1%2.png").arg(base, suffix));
                QImage image = path.isEmpty() ? QImage() : QImage(path);
                if (image.isNull()) {
                    complete = false;
                    break;
                }
                image.setDevicePixelRatio(density);
                m_art.insert(base + suffix, image);
            }
            if (!complete)
                break;
        }
    }
    m_nativeArt = complete;
    if (!m_nativeArt)
        m_art.clear();
    updateNativeGeometry();
    update();
}

QVector<int> TabBar::tabBoundaries() const
{
    const bool native = hasNativeArt();
    const int left = native ? 5 : 9;
    const int reserve = native ? 32 : 25;
    const int n = qMax(1, m_titles.size());
    const int avail = native ? qMax(0, width() - left - reserve) : width() - left - reserve;
    QVector<int> boundaries;
    boundaries.reserve(n + 1);
    for (int i = 0; i <= n; ++i)
        boundaries.append(native ? left + qRound(avail * qreal(i) / n) : left + avail * i / n);
    return boundaries;
}

QRect TabBar::tabRect(int i) const
{
    const QVector<int> boundaries = tabBoundaries();
    if (i < 0 || i + 1 >= boundaries.size())
        return QRect();
    return QRect(boundaries[i], 0, boundaries[i + 1] - boundaries[i], hasNativeArt() ? 24 : 22);
}

QRect TabBar::closeRect(int i) const
{
    const QRect r = tabRect(i);
    return QRect(r.x() + 4, 3, 16, 16);
}

int TabBar::tabAt(const QPoint &p) const
{
    for (int i = 0; i < m_titles.size(); ++i)
        if (tabRect(i).contains(p))
            return i;
    return -1;
}

void TabBar::paintNativeArt(QPainter &p)
{
    const bool active = windowActive(this);
    const QString window = active ? QStringLiteral("aw") : QStringLiteral("iw");
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    const int density = dpr > 1.0 ? 2 : 1;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::SmoothPixmapTransform, dpr != density);
    auto draw = [&](const QString &base, const QRectF &target) {
        const QImage image = nativeArt(base, density);
        if (!image.isNull())
            p.drawImage(target, image);
    };
    auto tile = [&](const QString &base, qreal left, qreal right) {
        const QImage image = nativeArt(base, density);
        if (image.isNull() || right <= left)
            return;
        p.save();
        p.setClipRect(QRectF(left, 0, right - left, 24));
        for (qreal x = left; x < right; x += 64)
            p.drawImage(QRectF(x, 0, 64, 24), image);
        p.restore();
    };

    tile(window + QStringLiteral("-inactive-tab-fill"), 0, width());
    const QVector<int> boundaries = tabBoundaries();
    for (int i = 0; i < m_titles.size() && i + 1 < boundaries.size(); ++i) {
        const QString state = i == m_current ? QStringLiteral("active") : QStringLiteral("inactive");
        const QString base = QStringLiteral("%1-%2-tab-").arg(window, state);
        const qreal left = boundaries[i] - (i == 0 ? 6 : 0);
        const qreal right = boundaries[i + 1];
        tile(base + QStringLiteral("fill"), left + 11, right);
        draw(base + QStringLiteral("left-cap"), QRectF(left, 0, 11, 24));
        if (i == m_titles.size() - 1)
            draw(base + QStringLiteral("right-cap"), QRectF(right, 0, 11, 24));
    }
    p.restore();
}

void TabBar::paintNativeAdd(QPainter &p)
{
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    const int density = dpr > 1.0 ? 2 : 1;
    QImage image = nativeArt(QStringLiteral("add-tab"), density).convertToFormat(QImage::Format_ARGB32);
    const QVector<int> boundaries = tabBoundaries();
    if (image.isNull() || boundaries.isEmpty())
        return;
    // The mask and its origin are verified. AppKit's final gradient/emboss is
    // not recovered yet, so the existing theme text colour remains a visible,
    // documented residual rather than a claim of exact plus compositing.
    const QColor colour = Theme::c().tabText;
    for (int y = 0; y < image.height(); ++y) {
        auto *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            line[x] = qRgba(colour.red(), colour.green(), colour.blue(), qAlpha(line[x]));
    }
    image.setDevicePixelRatio(density);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::SmoothPixmapTransform, dpr != density);
    p.drawImage(QRectF(boundaries.constLast() + 14, 8, 8, 8), image);
    p.restore();
}

void TabBar::paintEvent(QPaintEvent *)
{
    if (m_artThemeDirectory != Theme::themeDirectory())
        reloadNativeArt();
    QPainter p(this);
    const FinderColors &c = Theme::c();
    const bool active = windowActive(this);
    const int w = width();

    if (hasNativeArt()) {
        paintNativeArt(p);
    } else {
        QLinearGradient bg(0, 1, 0, 22);
        bg.setColorAt(0, c.tabTop);
        bg.setColorAt(0.3, c.tabBottom);
        bg.setColorAt(1, c.tabBottom);
        p.fillRect(QRect(0, 0, w, 22), bg);
        p.fillRect(QRect(0, 0, w, 1), c.tabLine);
        p.fillRect(QRect(0, 1, w, 1), c.tabShade);
        p.fillRect(QRect(0, 22, w, 1), active ? c.toolbarLine : c.toolbarLineInactive);

        for (int i = 1; i < m_titles.size(); ++i)
            if (i != m_current && i - 1 != m_current)
                p.fillRect(QRect(tabRect(i).x(), 0, 1, 22), c.tabLine);
        p.fillRect(QRect(w - 25, 0, 1, 22), c.tabLine);

        if (m_current >= 0 && m_current < m_titles.size()) {
            const QRect r = tabRect(m_current);
            QLinearGradient g(0, 0, 0, 22);
            g.setColorAt(0, active ? c.toolbarBottom : c.toolbarBottomInactive);
            g.setColorAt(1, active ? c.tabActiveBottom : c.toolbarBottomInactive);
            p.fillRect(QRect(r.x(), 0, r.width(), 22), g);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(QPen(c.tabLine, 1));
            p.setBrush(Qt::NoBrush);
            QPainterPath edges;
            const qreal l = r.x() + 0.5, rr = r.right() + 0.5;
            edges.moveTo(l - 4, 0.5);
            edges.quadTo(l, 0.5, l, 4.5);
            edges.lineTo(l, 22);
            edges.moveTo(rr + 4, 0.5);
            edges.quadTo(rr, 0.5, rr, 4.5);
            edges.lineTo(rr, 22);
            p.drawPath(edges);
            p.setRenderHint(QPainter::Antialiasing, false);
        }
    }

    p.setFont(Theme::font(11, true));
    for (int i = 0; i < m_titles.size(); ++i) {
        const QRect r = hasNativeArt() ? tabRect(i).adjusted(22, 2, -11, 0)
                                       : tabRect(i).adjusted(22, 0, -22, 0);
        p.setPen(i == m_current ? c.tabTextActive : c.tabText);
        p.drawText(r, Qt::AlignCenter, p.fontMetrics().elidedText(m_titles[i], Qt::ElideMiddle, r.width()));
        if (i == m_hover)
            Glyph::paint(p, Glyph::Close, closeRect(i), c.tabText);
    }
    if (hasNativeArt())
        paintNativeAdd(p);
    else
        Glyph::paint(p, Glyph::Plus, QRectF(w - 21, 3, 16, 16), c.tabText);
}

void TabBar::mousePressEvent(QMouseEvent *e)
{
    const int i = tabAt(e->pos());
    if (e->button() == Qt::MiddleButton && i >= 0) {
        emit tabClosed(i);
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    if (e->pos().x() >= width() - (hasNativeArt() ? 32 : 25)) {
        emit newTabClicked();
        return;
    }
    if (i < 0)
        return;
    if (closeRect(i).contains(e->pos()))
        emit tabClosed(i);
    else
        emit tabClicked(i);
}

void TabBar::mouseReleaseEvent(QMouseEvent *) {}

void TabBar::mouseMoveEvent(QMouseEvent *e)
{
    const int i = tabAt(e->pos());
    if (i != m_hover) {
        m_hover = i;
        update();
    }
}

void TabBar::leaveEvent(QEvent *)
{
    m_hover = -1;
    update();
}

PathBar::PathBar(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(23);
}

void PathBar::setPath(const QString &path)
{
    m_crumbs.clear();
    QString p = QDir::cleanPath(path);
    QStringList chain;
    for (;;) {
        chain.prepend(p);
        if (p == QLatin1String("/") || p.isEmpty())
            break;
        p = QFileInfo(p).absolutePath();
    }
    for (const QString &c : chain) {
        const QFileInfo fi(c);
        m_crumbs.append({c, FileUtil::displayName(fi), FileUtil::icon(fi), QRect()});
    }
    layoutCrumbs();
    update();
}

void PathBar::setLabel(const QString &text, const QIcon &icon)
{
    m_crumbs = {{QString(), text, icon, QRect()}};
    layoutCrumbs();
    update();
}

void PathBar::layoutCrumbs()
{
    const QFontMetrics fm(Theme::font(12));
    const int avail = width() - 22;
    QVector<int> textW;
    int total = 0;
    for (const Crumb &c : m_crumbs) {
        textW << fm.horizontalAdvance(c.name) + 2;
        total += 16 + 3 + textW.last() + 19;
    }
    for (int i = 0; i < textW.size() - 1 && total > avail; ++i) {
        const int give = qMin(textW[i] - 24, total - avail);
        if (give > 0) {
            textW[i] -= give;
            total -= give;
        }
    }
    int x = 11;
    for (int i = 0; i < m_crumbs.size(); ++i) {
        m_crumbs[i].rect = QRect(x, 1, 16 + 3 + qMax(0, textW[i]), 22);
        x = m_crumbs[i].rect.right() + 1 + 19;
    }
}

void PathBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const FinderColors &c = Theme::c();
    p.fillRect(rect(), c.pathBg);
    p.fillRect(QRect(0, 0, width(), 1), c.pathLine);
    layoutCrumbs();
    p.setFont(Theme::font(12));
    for (int i = 0; i < m_crumbs.size(); ++i) {
        const Crumb &cr = m_crumbs[i];
        cr.icon.paint(&p, QRect(cr.rect.x(), cr.rect.y() + 3, 16, 16));
        p.setPen(c.pathText);
        const QRect tr(cr.rect.x() + 19, cr.rect.y(), cr.rect.width() - 19, 21);
        p.drawText(tr, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(cr.name, Qt::ElideMiddle, tr.width()));
        if (i + 1 < m_crumbs.size())
            Glyph::paint(p, Glyph::PathArrow, QRectF(cr.rect.right() + 2, cr.rect.y() + 2.5, 16, 16), c.pathArrow);
    }
}

QString PathBar::pathAt(const QPoint &pos) const
{
    for (const Crumb &c : m_crumbs)
        if (c.rect.contains(pos))
            return c.path;
    return QString();
}

void PathBar::mousePressEvent(QMouseEvent *e)
{
    // OS X opens a folder of the path with two clicks.
    if (!Theme::mavericks() && e->button() == Qt::LeftButton && !pathAt(e->pos()).isEmpty())
        emit pathClicked(pathAt(e->pos()));
}

void PathBar::mouseDoubleClickEvent(QMouseEvent *e)
{
    if (Theme::mavericks() && e->button() == Qt::LeftButton && !pathAt(e->pos()).isEmpty())
        emit pathClicked(pathAt(e->pos()));
}

void PathBar::contextMenuEvent(QContextMenuEvent *e)
{
    if (!pathAt(e->pos()).isEmpty())
        emit menuRequested(pathAt(e->pos()), e->globalPos());
}

StatusBar::StatusBar(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(24);
    setMouseTracking(true);
}

void StatusBar::setText(const QString &text)
{
    if (text != m_text) {
        m_text = text;
        update();
    }
}

void StatusBar::setTextClickable(bool on)
{
    m_clickable = on;
    if (!on)
        unsetCursor();
}

QRect StatusBar::textBounds() const
{
    const QRect tr(m_slider ? 130 : 10, 1, width() - (m_slider ? 260 : 20), height() - 1);
    const QFontMetrics fm(Theme::font(12));
    const int w = qMin(tr.width(), fm.horizontalAdvance(m_text)) + 12;
    return QRect(tr.center().x() - w / 2, 0, w, height());
}

void StatusBar::setSliderVisible(bool visible)
{
    m_slider = visible;
    update();
}

void StatusBar::setSliderValue(int px)
{
    m_value = px;
    update();
}

void StatusBar::setSquareCorners(bool square)
{
    m_square = square;
    update();
}

QRect StatusBar::trackRect() const
{
    return QRect(width() - 112, 7, 82, 11);
}

void StatusBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const FinderColors &c = Theme::c();
    const bool active = windowActive(this);
    const int w = width(), h = height();
    const qreal r = m_square ? 0 : 4.5;

    QPainterPath shape;
    shape.moveTo(0, 0);
    shape.lineTo(w, 0);
    shape.lineTo(w, h - r);
    if (r > 0)
        shape.arcTo(QRectF(w - 2 * r, h - 2 * r, 2 * r, 2 * r), 0, -90);
    shape.lineTo(r, h);
    if (r > 0)
        shape.arcTo(QRectF(0, h - 2 * r, 2 * r, 2 * r), 270, -90);
    shape.closeSubpath();
    QLinearGradient g(0, 2, 0, h);
    g.setColorAt(0, active ? c.statusTop : c.statusTopInactive);
    g.setColorAt(1, active ? c.statusBottom : c.statusBottomInactive);
    p.fillPath(shape, g);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.fillRect(QRect(0, 0, w, 1), c.statusLine);
    p.fillRect(QRect(0, 1, w, 1), c.statusHighlight);

    p.setFont(Theme::font(12));
    p.setPen(active ? c.statusText : c.titleTextInactive);
    const QRect tr(m_slider ? 130 : 10, 1, w - (m_slider ? 260 : 20), h - 1);
    p.drawText(tr, Qt::AlignCenter, p.fontMetrics().elidedText(m_text, Qt::ElideRight, tr.width()));

    if (m_slider) {
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRect t = trackRect();
        const QColor glyph = c.dark ? QColor(200, 200, 200) : QColor(110, 110, 110);
        p.setPen(QPen(glyph, 1));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(t.x() - 14.5, t.center().y() - 2.5, 6, 5));
        p.drawRect(QRectF(t.right() + 6.5, t.center().y() - 5.5, 11, 10));
        const qreal ty = t.center().y() + 0.5;
        p.setPen(QPen(c.dark ? QColor(20, 20, 20) : QColor(120, 120, 120), 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(t.x() + 4, ty), QPointF(t.right() - 4, ty));
        p.setPen(QPen(c.dark ? QColor(90, 90, 90) : QColor(200, 200, 200), 1.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(t.x() + 4, ty + 0.5), QPointF(t.right() - 4, ty + 0.5));
        const qreal f = (m_value - 16) / qreal(kMostIconPixels - 16);
        const QPointF knob(t.x() + 5 + f * (t.width() - 10), ty);
        QLinearGradient kg(knob.x(), knob.y() - 5.5, knob.x(), knob.y() + 5.5);
        kg.setColorAt(0, c.dark ? QColor(200, 200, 200) : Qt::white);
        kg.setColorAt(1, c.dark ? QColor(140, 140, 140) : QColor(214, 214, 214));
        p.setPen(QPen(c.dark ? QColor(30, 30, 30) : QColor(130, 130, 130), 1));
        p.setBrush(kg);
        p.drawEllipse(knob, 5.5, 5.5);
    }
}

void StatusBar::setFromX(int x)
{
    const QRect t = trackRect();
    const qreal f = qBound(0.0, (x - t.x() - 5) / qreal(t.width() - 10), 1.0);
    const int v = int(16 + f * (kMostIconPixels - 16));
    const int snapped = v < 24 ? 16 : v;
    if (snapped != m_value) {
        m_value = snapped;
        update();
        emit sliderMoved(m_value);
    }
}

void StatusBar::mousePressEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton)
        return;
    if (m_slider && trackRect().adjusted(-4, -4, 4, 4).contains(e->pos())) {
        m_dragging = true;
        setFromX(e->pos().x());
        return;
    }
    m_pressPos = e->pos();
    m_dragArmed = true;
}

void StatusBar::mouseMoveEvent(QMouseEvent *e)
{
    if (m_clickable && !(e->buttons() & Qt::LeftButton))
        setCursor(textBounds().contains(e->pos()) ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (m_dragging)
        setFromX(e->pos().x());
    else if (e->buttons() & Qt::LeftButton)
        startWindowMoveIfDragged(this, m_pressPos, e->pos(), m_dragArmed);
}

void StatusBar::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_dragArmed && !m_dragging && m_clickable && textBounds().contains(e->pos()))
        emit textClicked(mapToGlobal(QPoint(textBounds().center().x(), 2)));
    m_dragging = false;
    m_dragArmed = false;
}

static void paintRound(QPainter &p, const QRectF &r, bool plus);

ScopeBar::ScopeBar(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(26);
}

void ScopeBar::setScopes(const QStringList &scopes, int current)
{
    m_scopes = scopes;
    m_current = current;
    update();
}

void ScopeBar::paintEvent(QPaintEvent *)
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
    const QString label = tr("Search:");
    p.drawText(QRect(10, 0, 80, height() - 1), Qt::AlignLeft | Qt::AlignVCenter, label);
    int x = 10 + p.fontMetrics().horizontalAdvance(label) + 10;
    m_rects.clear();
    p.setRenderHint(QPainter::Antialiasing, true);
    for (int i = 0; i < m_scopes.size(); ++i) {
        const bool bold = i == m_current || Theme::mavericks();
        const QFontMetrics fm(Theme::font(12, bold));
        const QRect r(x, 4, fm.horizontalAdvance(m_scopes[i]) + 18, 17);
        m_rects << r;
        if (i == m_current) {
            p.setPen(Qt::NoPen);
            p.setBrush(c.dark ? QColor(255, 255, 255, 40) : Theme::mavericks() ? QColor(0, 0, 0, 82) : QColor(0, 0, 0, 52));
            p.drawRoundedRect(QRectF(r), 8.5, 8.5);
        }
        p.setFont(Theme::font(12, bold));
        p.setPen(i == m_current && !c.dark ? Qt::white : c.scopeText);
        p.drawText(r, Qt::AlignCenter, m_scopes[i]);
        x = r.right() + 8;
    }

    const QRectF b = QRectF(saveRect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QLinearGradient bg(b.topLeft(), b.bottomLeft());
    if (c.dark) {
        bg.setColorAt(0, m_savePressed ? QColor(60, 60, 62) : QColor(92, 92, 94));
        bg.setColorAt(1, m_savePressed ? QColor(50, 50, 52) : QColor(74, 74, 76));
    } else {
        bg.setColorAt(0, m_savePressed ? QColor(210, 210, 210) : QColor(255, 255, 255));
        bg.setColorAt(1, m_savePressed ? QColor(196, 196, 196) : QColor(236, 236, 236));
    }
    p.setPen(QPen(c.dark ? QColor(20, 20, 20) : QColor(0, 0, 0, 80), 1));
    p.setBrush(bg);
    const qreal round = Theme::mavericks() ? b.height() / 2 : 4;
    p.drawRoundedRect(b, round, round);
    p.setFont(Theme::font(11));
    p.setPen(c.dark ? QColor(230, 230, 230) : QColor(30, 30, 30));
    p.drawText(saveRect(), Qt::AlignCenter, tr("Save"));
    if (Theme::mavericks()) {
        const bool hidden = m_hiddenCriteria && !m_criteria;
        p.setOpacity(hidden ? 0.5 : 1);
        paintRound(p, criteriaRect(), !m_criteria && !hidden);
    }
}

QRect ScopeBar::saveRect() const
{
    const int w = QFontMetrics(Theme::font(11)).horizontalAdvance(tr("Save")) + 22;
    return QRect(width() - w - (Theme::mavericks() ? 32 : 10), 4, w, 17);
}

QRect ScopeBar::criteriaRect() const
{
    return Theme::mavericks() ? QRect(width() - 28, 4, 17, 17) : QRect();
}

void ScopeBar::setCriteriaShown(bool shown)
{
    m_criteria = shown;
    update();
}

void ScopeBar::setCriteriaHidden(bool hidden)
{
    m_hiddenCriteria = hidden;
    update();
}

// The small round buttons of a search's bars.
static void paintRound(QPainter &p, const QRectF &r, bool plus)
{
    const FinderColors &c = Theme::c();
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient shade(r.topLeft(), r.bottomLeft());
    shade.setColorAt(0, c.dark ? QColor(92, 92, 94) : QColor(255, 255, 255));
    shade.setColorAt(1, c.dark ? QColor(74, 74, 76) : QColor(236, 236, 236));
    p.setPen(QPen(c.dark ? QColor(20, 20, 20) : QColor(0, 0, 0, 110), 1));
    p.setBrush(shade);
    p.drawEllipse(r.adjusted(0.5, 0.5, -0.5, -0.5));
    p.setPen(QPen(c.dark ? QColor(230, 230, 230) : QColor(90, 90, 90), 1.6));
    const QPointF m = r.center();
    p.drawLine(QPointF(m.x() - 3.5, m.y()), QPointF(m.x() + 3.5, m.y()));
    if (plus)
        p.drawLine(QPointF(m.x(), m.y() - 3.5), QPointF(m.x(), m.y() + 3.5));
    p.restore();
}

namespace {
class RoundButton : public QAbstractButton {
public:
    RoundButton(bool plus, QWidget *parent)
        : QAbstractButton(parent)
        , m_plus(plus)
    {
        setFixedSize(17, 17);
        setFocusPolicy(Qt::NoFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        if (!isEnabled())
            p.setOpacity(0.4);
        else if (isDown())
            p.setOpacity(0.7);
        paintRound(p, rect(), m_plus);
    }

private:
    bool m_plus;
};
}

CriteriaBar::CriteriaBar(QWidget *parent)
    : QWidget(parent)
    , m_layout(new QVBoxLayout(this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
    addRow(Kind);
}

void CriteriaBar::addRow(What what)
{
    Row row;
    row.box = new QWidget(this);
    row.box->setFixedHeight(26);
    auto *h = new QHBoxLayout(row.box);
    h->setContentsMargins(8, 0, 11, 1);
    h->setSpacing(6);
    row.what = new AquaPopup(row.box);
    row.what->setItems({{QIcon(), tr("Kind"), Kind}, {QIcon(), tr("Last modified date"), Modified}}, what);
    row.value = new AquaPopup(row.box);
    auto *verb = new QLabel(row.box);
    for (QWidget *w : {static_cast<QWidget *>(row.what), static_cast<QWidget *>(row.value), static_cast<QWidget *>(verb)})
        w->setFont(Theme::font(11));
    verb->setText(tr("is"));
    verb->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::c().listText.name()));
    auto *less = new RoundButton(false, row.box);
    auto *more = new RoundButton(true, row.box);
    less->setAccessibleName(tr("Remove search criteria"));
    more->setAccessibleName(tr("Add search criteria"));
    h->addWidget(row.what);
    h->addWidget(verb);
    h->addWidget(row.value);
    h->addStretch(1);
    h->addWidget(less);
    h->addWidget(more);
    fillValues(row);
    QWidget *box = row.box;
    connect(row.what, &AquaPopup::activated, this, [this, row] {
        fillValues(row);
        tell();
    });
    connect(row.value, &AquaPopup::activated, this, [this] { tell(); });
    connect(less, &QAbstractButton::clicked, this, [this, box] {
        if (m_rows.size() == 1) {
            setCriteria(QString(), 0);
            emit lastRowRemoved();
            return;
        }
        for (int i = 0; i < m_rows.size(); ++i)
            if (m_rows[i].box == box)
                m_rows.removeAt(i);
        box->hide();
        box->deleteLater();
        tell();
    });
    connect(more, &QAbstractButton::clicked, this, [this] {
        // One of each is all that is told apart.
        if (m_rows.size() < 2)
            addRow(m_rows.first().what->current() == Kind ? Modified : Kind);
    });
    m_layout->addWidget(row.box);
    m_rows << row;
}

void CriteriaBar::fillValues(const Row &row)
{
    QVector<AquaPopup::Item> items;
    if (row.what->current() == Kind) {
        for (const auto &kind : SmartQuery::kinds())
            items.append({QIcon(), kind.second, kind.first});
    } else {
        items = {{QIcon(), tr("Any time"), 0}, {QIcon(), tr("Today"), 1}, {QIcon(), tr("Within the last week"), 7},
                 {QIcon(), tr("Within the last month"), 30}, {QIcon(), tr("Within the last year"), 365}};
    }
    row.value->setItems(items, 0);
}

void CriteriaBar::setCriteria(const QString &kind, int days)
{
    for (const Row &row : std::as_const(m_rows)) {
        const QVariant wanted = row.what->current() == Kind ? QVariant(kind) : QVariant(days);
        const int before = row.value->current();
        for (int i = 0;; ++i) {
            row.value->setCurrent(i);
            if (row.value->current() != i || row.value->currentData() == wanted)
                break;
            if (!row.value->currentData().isValid()) {
                row.value->setCurrent(before);
                break;
            }
        }
    }
}

void CriteriaBar::tell()
{
    QString kind;
    int days = 0;
    for (const Row &row : std::as_const(m_rows)) {
        if (row.what->current() == Kind)
            kind = row.value->currentData().toString();
        else
            days = row.value->currentData().toInt();
    }
    emit changed(kind, days);
}

void CriteriaBar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const FinderColors &c = Theme::c();
    p.fillRect(rect(), c.dark ? c.scopeBottom : QColor(237, 237, 237));
    for (int y = 25; y < height(); y += 26)
        p.fillRect(QRect(0, y, width(), 1), c.scopeLine);
}

void ScopeBar::mouseReleaseEvent(QMouseEvent *e)
{
    const bool was = m_savePressed;
    m_savePressed = false;
    update();
    if (was && saveRect().contains(e->pos()))
        emit saveClicked();
}

void ScopeBar::mousePressEvent(QMouseEvent *e)
{
    if (criteriaRect().contains(e->pos())) {
        if (m_hiddenCriteria && !m_criteria)
            return;
        setCriteriaShown(!m_criteria);
        emit criteriaToggled(m_criteria);
        return;
    }
    if (saveRect().contains(e->pos())) {
        m_savePressed = true;
        update();
        return;
    }
    for (int i = 0; i < m_rects.size(); ++i) {
        if (m_rects[i].contains(e->pos()) && i != m_current) {
            m_current = i;
            update();
            emit scopeChanged(i);
        }
    }
}

namespace Frame {
const int kShadowBlur = 7;
const int kShadowOffsetY = 8;
const int kShadowCore = 40;

bool ownShadow()
{
    const QSettings s;
    if (s.contains(QStringLiteral("Window/Shadow")))
        return s.value(QStringLiteral("Window/Shadow")).toBool();
    static const bool framedByCompositor = [] {
        if (qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE") || qEnvironmentVariableIsSet("SWAYSOCK") ||
            qEnvironmentVariableIsSet("NIRI_SOCKET"))
            return true;
        const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
        for (const char *wm : {"hyprland", "sway", "niri", "river"})
            if (desktop.contains(QLatin1String(wm)))
                return true;
        return false;
    }();
    return !framedByCompositor;
}

QMargins shadowMargins()
{
    return QMargins(22, 14, 22, 30);
}

void blurAlpha(QImage &img, int radius)
{
    const int w = img.width(), h = img.height();
    QVector<int> a(w * h), t(w * h);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            a[y * w + x] = qAlpha(img.pixel(x, y));
    const int div = 2 * radius + 1;
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {
            int sum = 0;
            for (int x = -radius; x <= radius; ++x)
                sum += (x >= 0 && x < w) ? a[y * w + x] : 0;
            for (int x = 0; x < w; ++x) {
                t[y * w + x] = sum / div;
                const int out = x - radius, in = x + radius + 1;
                sum += (in < w ? a[y * w + in] : 0) - (out >= 0 ? a[y * w + out] : 0);
            }
        }
        for (int x = 0; x < w; ++x) {
            int sum = 0;
            for (int y = -radius; y <= radius; ++y)
                sum += (y >= 0 && y < h) ? t[y * w + x] : 0;
            for (int y = 0; y < h; ++y) {
                a[y * w + x] = sum / div;
                const int out = y - radius, in = y + radius + 1;
                sum += (in < h ? t[in * w + x] : 0) - (out >= 0 ? t[out * w + x] : 0);
            }
        }
    }
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            img.setPixel(x, y, qRgba(0, 0, 0, a[y * w + x]));
}

void paintSheet(QPainter &p, const QRect &sheet)
{
    p.fillRect(sheet, Theme::dark() ? QColor(50, 50, 52) : QColor(237, 237, 237));
    p.setPen(QColor(0, 0, 0, 110));
    p.drawPolyline(QPolygon({sheet.topLeft(), sheet.bottomLeft(), sheet.bottomRight(), sheet.topRight()}));
    QLinearGradient shade(0, sheet.top(), 0, sheet.top() + 6);
    shade.setColorAt(0, QColor(0, 0, 0, 80));
    shade.setColorAt(1, Qt::transparent);
    p.fillRect(QRect(sheet.left() + 1, sheet.top(), sheet.width() - 2, 6), shade);
}

QImage makeShadow(int alpha)
{
    const QMargins m = shadowMargins();
    QImage img(m.left() + m.right() + kShadowCore, m.top() + m.bottom() + kShadowCore,
               QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, alpha));
        p.drawRoundedRect(QRectF(m.left(), m.top() + kShadowOffsetY, kShadowCore, kShadowCore), 5, 5);
    }
    blurAlpha(img, kShadowBlur);
    return img;
}

void drawNinePatch(QPainter &p, const QRect &target, const QImage &src, const QMargins &b)
{
    const int sw = src.width(), sh = src.height();
    const int tw = target.width(), th = target.height();
    const int xs[4] = {0, b.left(), sw - b.right(), sw};
    const int ys[4] = {0, b.top(), sh - b.bottom(), sh};
    const int xt[4] = {target.x(), target.x() + b.left(), target.x() + tw - b.right(), target.x() + tw};
    const int yt[4] = {target.y(), target.y() + b.top(), target.y() + th - b.bottom(), target.y() + th};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            if (i == 1 && j == 1)
                continue;
            p.drawImage(QRect(xt[i], yt[j], xt[i + 1] - xt[i], yt[j + 1] - yt[j]),
                        src, QRect(xs[i], ys[j], xs[i + 1] - xs[i], ys[j + 1] - ys[j]));
        }
}
}
