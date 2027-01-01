#include "ToolbarSheet.h"

#include "Chrome.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Panels.h"
#include "SheetMotion.h"
#include "Theme.h"

#include <QApplication>
#include <QDrag>
#include <QEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QSettings>

namespace {
// Measured in a recording of 10.9.5, from the sheet's top left corner; the
// order and the fonts are those of AppKit's NSToolbarConfigPanel.nib.
constexpr int kWidth = 632, kTextLeft = 28, kItemsLeft = 37, kItemsRight = 600, kGap = 10;
constexpr int kItemsTop = 55, kRowHeight = 56, kLabelMiddle = 39;
constexpr int kSetWidth = 575, kSetHeight = 48, kSetLabelMiddle = 35;

QSize pointsOf(const QPixmap &picture)
{
    return picture.size() / picture.devicePixelRatio();
}

int cellWidth(const QPixmap &picture, const QString &label)
{
    return qMax(pointsOf(picture).width(), QFontMetrics(Theme::font(11)).horizontalAdvance(label));
}

// An item and its name, in a cell whose buttons are all in one line.
void paintItem(QPainter &p, const QRect &cell, const QPixmap &picture, const QString &label,
               int labelMiddle = kLabelMiddle)
{
    const QSize size = pointsOf(picture);
    p.drawPixmap(cell.x() + (cell.width() - size.width()) / 2, cell.y() + (29 - size.height()) / 2, picture);
    p.setFont(Theme::font(11));
    p.setPen(Theme::dark() ? QColor(230, 230, 230) : QColor(0, 0, 0));
    p.drawText(QRect(cell.x() - 10, cell.y() + labelMiddle - 8, cell.width() + 20, 16), Qt::AlignCenter, label);
}

// Something to drag to the tool bar, with its name below.
class Piece : public QWidget {
public:
    Piece(const QString &id, const QPixmap &picture, const QString &label, QWidget *parent)
        : QWidget(parent)
        , m_id(id)
        , m_picture(picture)
        , m_label(label)
    {
        setAccessibleName(label);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        if (m_label.isEmpty())
            p.drawPixmap(0, 0, m_picture);
        else
            paintItem(p, rect(), m_picture, m_label);
    }
    void mousePressEvent(QMouseEvent *e) override { m_press = e->pos(); }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton) || (e->pos() - m_press).manhattanLength() < QApplication::startDragDistance())
            return;
        auto *drag = new QDrag(this);
        auto *mime = new QMimeData;
        mime->setData(QLatin1String(TitleToolbar::kItemMime), m_id.toLatin1());
        drag->setMimeData(mime);
        drag->setPixmap(m_picture);
        drag->setHotSpot(QPoint(int(m_picture.width() / m_picture.devicePixelRatio()) / 2, 12));
        drag->exec(Qt::MoveAction);
    }

private:
    QString m_id;
    QPixmap m_picture;
    QString m_label;
    QPoint m_press;
};

QPixmap defaultSet(TitleToolbar *bar)
{
    const qreal dpr = bar->devicePixelRatioF();
    QPixmap out(QSize(kSetWidth, kSetHeight) * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setPen(QColor(0, 0, 0, 90));
    p.drawRect(QRectF(0.5, 0.5, kSetWidth - 1, kSetHeight - 1));
    int x = kItemsLeft - kTextLeft;
    const QStringList items = TitleToolbar::defaultItems();
    for (const QString &id : items) {
        if (id == QLatin1String("flxs")) {
            x += 3;
            continue;
        }
        const QPixmap picture = bar->itemPicture(id);
        const QString label = TitleToolbar::itemLabel(id);
        const QRect cell(x, 3, cellWidth(picture, label), kSetHeight - 3);
        paintItem(p, cell, picture, label, kSetLabelMiddle);
        x += cell.width() + kGap;
    }
    return out;
}
}

ToolbarSheet::ToolbarSheet(TitleToolbar *bar, QWidget *window)
    : QWidget(window)
    , m_bar(bar)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setFocusPolicy(Qt::StrongFocus);
    auto words = [this](const QString &text, int y) {
        auto *l = new QLabel(text, this);
        l->setFont(Theme::font(13, true));
        l->setStyleSheet(Theme::dark() ? QStringLiteral("color:#e6e6e6;") : QStringLiteral("color:#000000;"));
        l->move(kTextLeft, y);
        l->adjustSize();
    };
    words(tr("Drag your favorite items into the toolbar…"), 18);
    QStringList items = TitleToolbar::allowedItems();
    // Finder allows them, but its sheet does not offer them.
    items.removeAll(QStringLiteral("CMTB"));
    items.removeAll(QStringLiteral("sepa"));
    int x = kItemsLeft, y = kItemsTop;
    for (const QString &id : std::as_const(items)) {
        const QPixmap picture = bar->itemPicture(id);
        const QString label = TitleToolbar::itemLabel(id);
        const int wide = cellWidth(picture, label);
        if (x > kItemsLeft && x + wide > kItemsRight) {
            x = kItemsLeft;
            y += kRowHeight;
        }
        auto *piece = new Piece(id, picture, label, this);
        piece->setGeometry(x, y, wide, kLabelMiddle + 9);
        x += wide + kGap;
    }
    y += 71;
    words(tr("… or drag the default set into the toolbar."), y);
    y += 24;
    auto *set = new Piece(QLatin1String(TitleToolbar::kDefaultSet), defaultSet(bar), QString(), this);
    set->setGeometry(kTextLeft, y, kSetWidth, kSetHeight);
    y += 64;
    m_line = y;
    y += 14;
    words(tr("Show"), y + 3);
    auto *how = new AquaPopup(this);
    how->setFont(Theme::font(13));
    how->setItems({{QIcon(), tr("Icon and Text"), 0}, {QIcon(), tr("Icon Only"), 1}, {QIcon(), tr("Text Only"), 2}},
                  qBound(0, QSettings().value(QStringLiteral("Toolbar/Display"), int(TitleToolbar::IconOnly)).toInt(), 2));
    how->setGeometry(66, y, 130, 24);
    connect(how, &AquaPopup::activated, this, [](int i) {
        QSettings().setValue(QStringLiteral("Toolbar/Display"), i);
        PrefsNotifier::instance().notify();
    });
    auto *done = new AquaButton(tr("Done"), this);
    done->setFont(Theme::font(13));
    done->setDefault(true);
    done->setGeometry(527, y, 72, 24);
    connect(done, &QPushButton::clicked, this, &QWidget::close);
    resize(kWidth, y + 44);
    window->installEventFilter(this);
    bar->setCustomizing(true);
    place();
    raise();
    setFocus();
}

ToolbarSheet::~ToolbarSheet()
{
    m_bar->setCustomizing(false);
}

void ToolbarSheet::comeOut()
{
    place();
    Aqua::SheetPicture::run(this, Aqua::SheetMotion::of(size(), m_bar->width(), false), true);
    show();
    raise();
    setFocus();
}

void ToolbarSheet::closeEvent(QCloseEvent *e)
{
    if (isVisible())
        Aqua::SheetPicture::run(this, Aqua::SheetMotion::of(size(), m_bar->width(), false), false);
    QWidget::closeEvent(e);
}

void ToolbarSheet::place()
{
    const QPoint below = m_bar->mapTo(parentWidget(), QPoint(0, m_bar->height()));
    move(below.x() + (m_bar->width() - width()) / 2, below.y());
}

bool ToolbarSheet::eventFilter(QObject *o, QEvent *e)
{
    if (e->type() == QEvent::Resize || e->type() == QEvent::LayoutRequest)
        QMetaObject::invokeMethod(this, &ToolbarSheet::place, Qt::QueuedConnection);
    return QWidget::eventFilter(o, e);
}

void ToolbarSheet::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter)
        close();
}

void ToolbarSheet::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    Frame::paintSheet(p, rect());
    p.fillRect(QRect(1, m_line, width() - 2, 1), QColor(0, 0, 0, 90));
}
