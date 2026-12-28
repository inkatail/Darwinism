#include "search-results.hpp"

#include <QGraphicsDropShadowEffect>
#include <QListWidget>
#include <QPainter>
#include <QScreen>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
QColor read_color(const QVariantMap& looks, const char* key, const QColor& otherwise)
{
    const QString text = looks.value(QLatin1String(key)).toString();
    // Theme files write #rrggbbaa, which QColor would read as #aarrggbb.
    if (text.size() == 9 && text.startsWith(QLatin1Char('#')))
    {
        return QColor(QLatin1Char('#') + text.right(2) + text.mid(1, 6));
    }
    return text.isEmpty() ? otherwise : QColor(text);
}

class RowDelegate : public QStyledItemDelegate
{
  public:
    RowDelegate(const QVariantMap& looks, int row_height, double opacity, QListWidget* list)
        : QStyledItemDelegate(list), row_height(row_height), opacity(opacity),
          text_inset(looks.value(QStringLiteral("text_inset"), 6).toInt()),
          text_top(looks.value(QStringLiteral("text_top"), 1).toInt()),
          text(read_color(looks, "text_color", list->palette().color(QPalette::Text))),
          selection(read_color(looks, "selection", list->palette().color(QPalette::Highlight))),
          selected_text(read_color(looks, "selected_text_color", list->palette().color(QPalette::HighlightedText)))
    {}

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {0, row_height}; }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const bool selected = option.state & QStyle::State_Selected;
        painter->save();
        painter->setOpacity(opacity);
        if (selected)
        {
            painter->fillRect(option.rect, selection);
        }
        painter->setFont(option.font);
        painter->setPen(selected ? selected_text : text);
        const QRect room = option.rect.adjusted(text_inset, text_top, 0, 0);
        painter->drawText(QPoint(room.left(), room.top() + QFontMetrics(option.font).ascent()),
            index.data(Qt::DisplayRole).toString());
        painter->restore();
    }

  private:
    int row_height;
    double opacity;
    int text_inset;
    int text_top;
    QColor text;
    QColor selection;
    QColor selected_text;
};
} // namespace

// A tool tip's kind of window, as that is the one that can stand beside a
// window without taking the keyboard from it.
SearchResults::SearchResults(const QVariantMap& looks, const QVariantMap& shadow, QWidget* parent)
    : QWidget(parent, Qt::ToolTip | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint),
      row_height(looks.value(QStringLiteral("row_height"), 20).toInt()),
      extra_width(looks.value(QStringLiteral("extra_width"), 30).toInt()),
      screen_margin(looks.value(QStringLiteral("screen_margin"), 100).toInt()), list(new QListWidget(this))
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFocusPolicy(Qt::NoFocus);

    list->setFocusPolicy(Qt::NoFocus);
    list->setFrameShape(QFrame::NoFrame);
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setUniformItemSizes(true);
    QFont font = list->font();
    font.setPixelSize(looks.value(QStringLiteral("font_size"), 12).toInt());
    list->setFont(font);
    QPalette colors = list->palette();
    // Wayland has no opacity for a whole window, so what is drawn has it.
    const double opacity = looks.value(QStringLiteral("opacity"), 1.0).toDouble();
    QColor paper = read_color(looks, "background", colors.color(QPalette::Base));
    paper.setAlphaF(float(paper.alphaF() * opacity));
    colors.setColor(QPalette::Base, paper);
    list->setPalette(colors);
    list->setItemDelegate(new RowDelegate(looks, row_height, opacity, list));

    if (!shadow.isEmpty())
    {
        const QVariantList offset = shadow.value(QStringLiteral("offset")).toList();
        const int x = offset.value(0).toInt();
        const int y = offset.value(1).toInt();
        const int blur = shadow.value(QStringLiteral("blur")).toInt();
        // Twice the blur is as far as it can be seen.
        const int reach = 2 * blur;
        shadow_room = QMargins(std::max(0, reach - x), std::max(0, reach - y), reach + x, reach + y);
        auto* cast = new QGraphicsDropShadowEffect(list);
        cast->setColor(read_color(shadow, "color", QColor(0, 0, 0, 77)));
        cast->setOffset(x, y);
        cast->setBlurRadius(reach);
        list->setGraphicsEffect(cast);
    }
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(shadow_room);
    layout->addWidget(list);

    connect(list, &QListWidget::currentRowChanged, this, [this]() { emit selectionMoved(selected()); });
    connect(list, &QListWidget::itemClicked, this, [this]() { emit picked(selected()); });
}

void SearchResults::setRows(const QList<Row>& rows)
{
    const QSignalBlocker quiet(list);
    list->clear();
    widest_title = 0;
    for (const Row& row : rows)
    {
        auto* item = new QListWidgetItem(row.title, list);
        item->setData(Qt::UserRole, row.name);
        widest_title = std::max(widest_title, QFontMetrics(list->font()).horizontalAdvance(row.title));
    }
    list->setCurrentRow(-1);
}

void SearchResults::showUnder(const QWidget* field)
{
    const int width = std::max(field->width(), widest_title + extra_width);
    const int tallest = field->screen()->geometry().height() - screen_margin;
    const int height = std::min(list->count() * row_height, tallest);
    const QPoint corner = field->mapToGlobal(QPoint(0, field->height()));
    setGeometry(QRect(corner, QSize(width, height)).marginsAdded(shadow_room));
    show();
}

void SearchResults::select(int row)
{
    list->setCurrentRow(row);
    if (row >= 0)
    {
        list->scrollToItem(list->item(row));
    }
}

// The first, with nothing selected yet.
void SearchResults::selectNext()
{
    select(std::min(list->currentRow() + 1, list->count() - 1));
}

// Nothing stays selected at -1, as in System Preferences.
void SearchResults::selectPrevious()
{
    select(list->currentRow() > 0 ? list->currentRow() - 1 : list->currentRow());
}

QString SearchResults::selected() const
{
    const QListWidgetItem* item = list->currentItem();
    return item && list->currentRow() >= 0 ? item->data(Qt::UserRole).toString() : QString();
}
