#include "ToolbarSheet.h"

#include "Chrome.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Panels.h"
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
constexpr int kWidth = 620, kRowHeight = 58, kColumns = 7, kTop = 38, kSide = 20;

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
        const QSize s = m_picture.size() / m_picture.devicePixelRatio();
        p.drawPixmap((width() - s.width()) / 2, m_label.isEmpty() ? (height() - s.height()) / 2 : (28 - s.height()) / 2 + 1, m_picture);
        p.setFont(Theme::font(11));
        p.setPen(Theme::dark() ? QColor(230, 230, 230) : QColor(0, 0, 0));
        p.drawText(QRect(-10, 32, width() + 20, 16), Qt::AlignCenter, m_label);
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
    QPixmap out(QSize(kWidth - 2 * kSide, 40) * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setPen(QColor(0, 0, 0, 70));
    p.setBrush(QColor(0, 0, 0, 12));
    p.drawRect(QRectF(0.5, 0.5, kWidth - 2 * kSide - 1, 39));
    int x = 12;
    const QStringList items = TitleToolbar::defaultItems();
    for (const QString &id : items) {
        if (id == QLatin1String("flxs")) {
            x += 12;
            continue;
        }
        const QPixmap one = bar->itemPicture(id);
        const QSize s = one.size() / one.devicePixelRatio();
        p.drawPixmap(x, (40 - s.height()) / 2, one);
        x += s.width() + 8;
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
        l->setFont(Theme::font(13));
        l->setStyleSheet(Theme::dark() ? QStringLiteral("color:#e6e6e6;") : QStringLiteral("color:#000000;"));
        l->setGeometry(kSide, y, kWidth - 2 * kSide, 18);
    };
    words(tr("Drag your favorite items into the toolbar…"), 12);
    const QStringList items = TitleToolbar::allowedItems();
    const int cell = (kWidth - 2 * kSide) / kColumns;
    // The search field and the view buttons are wider than a cell.
    int column = 0, row = 0;
    for (const QString &id : items) {
        const QPixmap picture = bar->itemPicture(id);
        const int span = picture.width() / picture.devicePixelRatio() > cell ? 2 : 1;
        if (column + span > kColumns) {
            column = 0;
            ++row;
        }
        auto *piece = new Piece(id, picture, TitleToolbar::itemLabel(id), this);
        piece->setGeometry(kSide + column * cell, kTop + row * kRowHeight, cell * span, 50);
        column += span;
    }
    int y = kTop + (row + 1) * kRowHeight + 4;
    words(tr("… or drag the default set into the toolbar."), y);
    auto *set = new Piece(QLatin1String(TitleToolbar::kDefaultSet), defaultSet(bar), QString(), this);
    set->setGeometry(kSide, y + 24, kWidth - 2 * kSide, 40);
    y += 78;
    auto *show = new QLabel(tr("Show"), this);
    show->setFont(Theme::font(13));
    show->setStyleSheet(Theme::dark() ? QStringLiteral("color:#e6e6e6;") : QStringLiteral("color:#000000;"));
    show->setGeometry(kSide, y + 3, 42, 18);
    auto *how = new AquaPopup(this);
    how->setFont(Theme::font(13));
    how->setItems({{QIcon(), tr("Icon and Text"), 0}, {QIcon(), tr("Icon Only"), 1}, {QIcon(), tr("Text Only"), 2}},
                  qBound(0, QSettings().value(QStringLiteral("Toolbar/Display"), int(TitleToolbar::IconOnly)).toInt(), 2));
    how->setGeometry(kSide + 44, y, 130, 24);
    connect(how, &AquaPopup::activated, this, [](int i) {
        QSettings().setValue(QStringLiteral("Toolbar/Display"), i);
        PrefsNotifier::instance().notify();
    });
    auto *done = new AquaButton(tr("Done"), this);
    done->setFont(Theme::font(13));
    done->setDefault(true);
    done->setGeometry(kWidth - kSide - 82, y, 82, 24);
    connect(done, &QPushButton::clicked, this, &QWidget::close);
    resize(kWidth, y + 40);
    window->installEventFilter(this);
    bar->setCustomizing(true);
    place();
    show->show();
    raise();
    setFocus();
}

ToolbarSheet::~ToolbarSheet()
{
    m_bar->setCustomizing(false);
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
    p.fillRect(rect(), Theme::dark() ? QColor(50, 50, 52) : QColor(237, 237, 237));
    p.setPen(QColor(0, 0, 0, 110));
    p.drawPolyline(QPolygon({QPoint(0, 0), QPoint(0, height() - 1), QPoint(width() - 1, height() - 1), QPoint(width() - 1, 0)}));
    // The window's title bar casts a shadow on it.
    QLinearGradient shade(0, 0, 0, 6);
    shade.setColorAt(0, QColor(0, 0, 0, 80));
    shade.setColorAt(1, Qt::transparent);
    p.fillRect(QRect(1, 0, width() - 2, 6), shade);
}
