// OS X 10.9's System Information window (SystemProfiler), as Mavericks lays it
// out: the report's sections down the left, the items of the chosen part in
// the Contents list at the top right, and the chosen item's own rows under it,
// with the path to it along the window's bottom edge (SPWindow.nib).
//
// The details are set the way 10.8 and 10.9 set them: the item's name in bold,
// then its rows with their values in a column of their own, as the reference
// windows show. The path bar names the computer first and then each step down
// to what is shown, as NSPathControl draws it.

#include "window.hpp"

#include "session.hpp"

#include <QApplication>

#include <algorithm>
#include <QClipboard>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLinearGradient>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QProxyStyle>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QStyleOptionViewItem>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextDocument>
#include <QTextStream>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QSysInfo>

namespace
{

// Where a row of the sidebar says which section and which part of it it stands
// for; and where a row of the Contents list says which item it is.
enum RowData
{
    SectionRole = Qt::UserRole,
    PartRole = Qt::UserRole + 1,
    ItemRole = Qt::UserRole + 2,
    TrailRole = Qt::UserRole + 3,
};

// The bar along the window's bottom edge: a light gradient under a hairline,
// as a Mac paints its path bar.
class PathBar : public QWidget
{
  public:
    explicit PathBar(QWidget* parent) : QWidget(parent) { setFixedHeight(21); }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const QPalette colours = palette();
        QLinearGradient gradient(0, 1, 0, height());
        gradient.setColorAt(0.0, colours.color(QPalette::Base));
        gradient.setColorAt(1.0, colours.color(QPalette::Window));
        painter.fillRect(rect(), gradient);
        painter.setPen(colours.color(QPalette::Mid));
        painter.drawLine(0, 0, width() - 1, 0);
    }
};

// A flat button for one step of the way, as NSPathControl draws one.
QToolButton* path_button(const QString& text, QWidget* parent)
{
    auto* button = new QToolButton(parent);
    button->setText(text);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    return button;
}

QLabel* path_separator(QWidget* parent)
{
    auto* separator = new QLabel(QStringLiteral("\u203a"), parent);
    separator->setEnabled(false);
    return separator;
}

// The colours a Mac gives the row a list is standing on: the blue of a list that
// is taking keys, and the grey of one that is not, both read off the reference
// windows of 10.8 and 10.9.
const QColor chosen_blue(0x3c, 0x78, 0xd0);
const QColor chosen_grey(0xd3, 0xd3, 0xd3);
// The grey of the triangle that opens a row, as a source list draws it.
const QColor branch_grey(0x66, 0x66, 0x66);

// How far in a column's own name stands from the list's left edge, as this
// style sets a header's words; the rows of a plain list start under it, so that
// nothing stands between the edge and an item.
const int column_inset = 5;
// How wide one step in is in the list of items: as wide as the triangle a row
// that opens carries before its words.
const int item_step = 10;

// How deep in a row stands: none of the window's lists goes further than three.
int depth_of(const QModelIndex& index)
{
    int depth = 0;
    for (QModelIndex up = index.parent(); up.isValid(); up = up.parent())
    {
        ++depth;
    }
    return depth;
}

// A style that leaves two marks of a desktop's list alone: the dotted ring that
// a keyboard would step around, and the boxes and dashes set before a row that
// opens. A Mac draws neither — the words are simply stepped in, and the small
// triangle is the only mark a row carries (MacRowDelegate draws it).
class MacListStyle : public QProxyStyle
{
  public:
    using QProxyStyle::QProxyStyle;

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
        const QWidget* widget = nullptr) const override
    {
        if (element == PE_FrameFocusRect || element == PE_IndicatorBranch)
        {
            return;
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

// Draws the names over the list of items. The theme draws the ground each
// column stands on and the line after it; the words are set here, at the same
// place in from the column's edge that a row's words keep to, so that a row
// stands under its column's name and nothing looks stepped in.
class MacHeader : public QHeaderView
{
  public:
    explicit MacHeader(QWidget* parent) : QHeaderView(Qt::Horizontal, parent) {}

  protected:
    void paintSection(QPainter* painter, const QRect& rect, int section) const override
    {
        QStyleOptionHeader ground;
        initStyleOption(&ground);
        ground.rect = rect;
        ground.section = section;
        ground.position = QStyleOptionHeader::Middle;
        // The words are left to this class, so the ground is drawn without them.
        ground.text.clear();
        style()->drawControl(QStyle::CE_Header, &ground, painter, this);

        const QRect room = rect.adjusted(column_inset, 0, -4, 0);
        if (room.width() <= 0)
        {
            return;
        }
        painter->save();
        painter->setFont(font());
        painter->setPen(palette().color(QPalette::ButtonText));
        const QString words = painter->fontMetrics().elidedText(
            model()->headerData(section, Qt::Horizontal, Qt::DisplayRole).toString(), Qt::ElideRight, room.width());
        painter->drawText(room, Qt::AlignLeft | Qt::AlignVCenter, words);
        painter->restore();
    }
};

// Draws a row of one of the window's lists as a Mac draws it: a band across the
// row for the choice, blue while that list is the one taking keys and grey while
// it is not, the small triangle for a row that opens, and the words stepped in by
// the depth of their row. `inset` is where the words of a top-level row begin,
// `step` how much further each step in moves them, so that a row that opens
// carries its triangle in the step before its words.
class MacRowDelegate : public QStyledItemDelegate
{
  public:
    // `triangle` says whether a row that opens carries a triangle and its class
    // of rows their heavier face, as a source list does; a plain list of items
    // sets every row alike.
    MacRowDelegate(int inset, int step, bool triangle, QObject* parent = nullptr)
        : QStyledItemDelegate(parent), inset(inset), step(step), triangle(triangle)
    {}

    // Where the words of a row at this depth begin, measured from the list's own
    // left edge; the window asks so it can set its columns wide enough.
    int words_left(int depth) const { return inset + depth * step; }

    void set_inset(int where) { inset = where; }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();
        painter->setFont(option.font);
        const QRect cell = option.rect;
        // Every row starts on the list's own ground, so a repaint never leaves
        // the marks of the row that was there before.
        painter->fillRect(cell, option.palette.brush(QPalette::Base));

        const bool chosen = option.state & QStyle::State_Selected;
        // The style sets State_Active for the window; MacTree takes it away
        // while this list is not the one taking keys, as a Mac greys its own
        // choice then.
        const bool awake = option.state & QStyle::State_Active;
        if (chosen)
        {
            QRect band = cell;
            // The band runs on to the list's own edge past the last column, as
            // it does under the empty room beside the last one a Mac draws.
            if (auto* view = qobject_cast<QAbstractItemView*>(parent()))
            {
                if (index.column() == index.model()->columnCount() - 1)
                {
                    band.setRight(view->viewport()->width() - 1);
                }
            }
            painter->fillRect(band, awake ? chosen_blue : chosen_grey);
        }

        const int depth = depth_of(index);
        // Only the column of the names is stepped in; the ones beside it keep
        // to the little room their words need.
        const int words = cell.left() + (index.column() == 0 ? words_left(depth) : column_inset);
        const bool opens = triangle && index.column() == 0 && index.model()->hasChildren(index);
        if (opens && step > 0)
        {
            // Seven points of triangle in the step before the words, pointing
            // down while the row is open and right while it is shut.
            const QRectF room(words - step, cell.top(), step, cell.height());
            // The list tells the delegate which of its rows stand open.
            const bool open = option.state & QStyle::State_Open;
            const QPointF middle(room.center().x(), std::floor(room.center().y()) + 0.5);
            QPolygonF mark;
            if (open)
            {
                mark << QPointF(middle.x() - 3.5, middle.y() - 2.0) << QPointF(middle.x() + 3.5, middle.y() - 2.0)
                     << QPointF(middle.x(), middle.y() + 2.5);
            }
            else
            {
                mark << QPointF(middle.x() - 2.0, middle.y() - 3.5) << QPointF(middle.x() + 2.5, middle.y())
                     << QPointF(middle.x() - 2.0, middle.y() + 3.5);
            }
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(chosen ? (awake ? QColor(Qt::white) : QColor(0x55, 0x55, 0x55)) : branch_grey);
            painter->drawPolygon(mark);
            painter->setRenderHint(QPainter::Antialiasing, false);
        }

        QFont face = option.font;
        // A source list sets the names of its groups heavier than the rows
        // under them.
        if (triangle && depth == 0)
        {
            face.setBold(true);
        }
        painter->setFont(face);
        const QRect room(words, cell.top(), cell.right() - words, cell.height());
        if (room.width() > 8)
        {
            const QString text = painter->fontMetrics().elidedText(
                index.data(Qt::DisplayRole).toString(), Qt::ElideRight, room.width() - 4);
            QColor ink = option.palette.color(QPalette::Text);
            if (chosen)
            {
                ink = awake ? QColor(Qt::white) : option.palette.color(QPalette::Text);
            }
            painter->setPen(ink);
            painter->drawText(room.adjusted(0, 0, -4, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
        }
        painter->restore();
    }

    bool editorEvent(
        QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override
    {
        // The triangle a Mac puts before a row is what opens it, so a click
        // there opens and shuts it as a Mac's own list does.
        if (triangle && step > 0 && event->type() == QEvent::MouseButtonRelease && index.column() == 0 &&
            model->hasChildren(index))
        {
            const auto* click = static_cast<QMouseEvent*>(event);
            const int depth = depth_of(index);
            const QRect room(
                option.rect.left() + words_left(depth) - step, option.rect.top(), step, option.rect.height());
            if (room.contains(click->pos()))
            {
                auto* list = static_cast<QTreeWidget*>(parent());
                list->setExpanded(index, !(option.state & QStyle::State_Open));
                return true;
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

  private:
    int inset;
    int step;
    bool triangle;
};

// A list that greys the row it stands on while it is not the list taking keys,
// as a Mac's lists do: the choice stays put, it just stops being blue.
class MacTree : public QTreeWidget
{
  public:
    explicit MacTree(QWidget* parent = nullptr) : QTreeWidget(parent) {}

  protected:
    void initViewItemOption(QStyleOptionViewItem* option) const override
    {
        QTreeWidget::initViewItemOption(option);
        if (!hasFocus() || !isActiveWindow())
        {
            option->state &= ~QStyle::State_Active;
        }
    }

    void focusInEvent(QFocusEvent* event) override
    {
        QTreeWidget::focusInEvent(event);
        viewport()->update();
    }

    void focusOutEvent(QFocusEvent* event) override
    {
        QTreeWidget::focusOutEvent(event);
        viewport()->update();
    }
};

} // namespace

SystemInformationWindow::SystemInformationWindow(const Session& session) : session(session), report(session)
{
    setWindowTitle(session.name());
    setWindowIcon(QIcon::fromTheme(session.iconName(), QIcon::fromTheme(QStringLiteral("preferences-system"))));
    // Mavericks' own window is 751 by 498, and no smaller than 400 by 322.
    resize(751, 498);
    setMinimumSize(400, 322);

    auto* middle = new QSplitter(Qt::Horizontal, this);
    middle->setChildrenCollapsible(false);
    middle->setHandleWidth(1);

    // The sections, as the window's own outline view lists them. A Mac's list
    // steps a row in by itself and marks a group with the small triangle before
    // it, so the boxes and dashes a desktop's style draws are left out and the
    // rows are drawn as MacRowDelegate draws them.
    sidebar = new MacTree(middle);
    sidebar->setHeaderHidden(true);
    sidebar->setRootIsDecorated(false);
    sidebar->setUniformRowHeights(true);
    sidebar->setSelectionMode(QAbstractItemView::SingleSelection);
    sidebar->setFrameShape(QFrame::NoFrame);
    // No indent of the style's own: the delegate sets each row's words in as
    // far as the row's depth asks for, and not a point further.
    sidebar->setIndentation(0);
    sidebar->setStyle(new MacListStyle(sidebar->style()));
    auto* section_rows = new MacRowDelegate(13, 11, true);
    section_rows->setParent(sidebar);
    sidebar->setItemDelegate(section_rows);

    auto* right = new QSplitter(Qt::Vertical, middle);
    right->setChildrenCollapsible(false);
    right->setHandleWidth(1);

    // The items of the chosen part, under the column Mavericks names for them
    // ("Contents", or "USB Device Tree" over the buses).
    contents = new MacTree(right);
    contents->setColumnCount(1);
    // The names over the columns are set by this window, in the same place in
    // from each column's edge that its rows keep to.
    contents->setHeader(new MacHeader(contents));
    contents->setHeaderLabels({session.word("contents", "Contents")});
    // The room past the last column is the last column's own, so the band of a
    // chosen row and the header run on to the list's edge as a Mac's do.
    contents->header()->setStretchLastSection(true);
    contents->setRootIsDecorated(false);
    contents->setUniformRowHeights(true);
    contents->setSelectionMode(QAbstractItemView::SingleSelection);
    contents->setFrameShape(QFrame::NoFrame);
    contents->setIndentation(0);
    contents->setStyle(new MacListStyle(contents->style()));
    // A plain list of items starts its words right under the column's own name;
    // only a list that opens (the buses of USB) steps its rows in, and showPart
    // sets the delegate that far in when it fills the list.
    auto* item_rows = new MacRowDelegate(column_inset, item_step, false);
    item_rows->setParent(contents);
    contents->setItemDelegate(item_rows);
    contents_rows = item_rows;

    // The chosen item's rows, as the report's own text view has them.
    details = new QTextEdit(right);
    details->setReadOnly(true);
    details->setFrameShape(QFrame::NoFrame);
    details->setLineWrapMode(QTextEdit::NoWrap);
    details->setWordWrapMode(QTextOption::NoWrap);
    details->document()->setDocumentMargin(10);
    // A Mac sets each row's value in a column of its own, about 115 points in.
    details->setTabStopDistance(120);
    details->setFont(QApplication::font());

    right->addWidget(contents);
    right->addWidget(details);
    // The nib's split: the items 192 points deep, the rows under them 275.
    right->setSizes({192, 275});

    middle->addWidget(sidebar);
    middle->addWidget(right);
    middle->setSizes({163, 588});
    // The sidebar keeps its width as the window grows, the rows take the room.
    middle->setStretchFactor(0, 0);
    middle->setStretchFactor(1, 1);

    // The way to what is shown, along the window's bottom edge.
    auto* path_bar = new PathBar(this);
    auto* path_layout = new QHBoxLayout(path_bar);
    path_layout->setContentsMargins(6, 0, 6, 0);
    path_layout->setSpacing(4);
    auto* computer = new QLabel(path_bar);
    computer->setPixmap(QIcon::fromTheme(QStringLiteral("computer")).pixmap(16, 16));
    path_layout->addWidget(computer);
    // The way itself, rebuilt as the person moves: a bar of its own keeps the
    // computer's picture where it is.
    auto* steps = new QWidget(path_bar);
    steps->setObjectName(QStringLiteral("pathSteps"));
    auto* steps_layout = new QHBoxLayout(steps);
    steps_layout->setContentsMargins(0, 0, 0, 0);
    steps_layout->setSpacing(2);
    path_layout->addWidget(steps, 0);
    path_layout->addStretch(1);
    this->path_bar = path_bar;
    this->path_steps = steps_layout;

    auto* central = new QWidget(this);
    auto* column = new QVBoxLayout(central);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(middle, 1);
    column->addWidget(path_bar);
    setCentralWidget(central);

    // The menus a Mac's System Information has, as far as this program can
    // carry them out.
    QMenu* file = menuBar()->addMenu(session.word("menu_file", "File"));
    file->addAction(
        session.word("menu_save", "Save Report…"), QKeySequence::Save, this, &SystemInformationWindow::saveReport);
    file->addSeparator();
    file->addAction(session.word("menu_close", "Close"), QKeySequence::Close, this, &QWidget::close);
    QMenu* edit = menuBar()->addMenu(session.word("menu_edit", "Edit"));
    edit->addAction(session.word("menu_copy", "Copy"), QKeySequence::Copy, this, [this]() {
        if (details->hasFocus() || details->textCursor().hasSelection())
        {
            details->copy();
        }
        else if (contents->hasFocus())
        {
            // The item's own rows, as copying them from the report does.
            QApplication::clipboard()->setText(details->toPlainText());
        }
    });
    edit->addAction(session.word("menu_select_all", "Select All"), QKeySequence::SelectAll, this,
        [this]() { details->selectAll(); });
    // A Mac's own window has no View menu; reading the machine again stays on
    // a key of its own.
    auto* refresh = new QAction(this);
    refresh->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));
    connect(refresh, &QAction::triggered, this, [this]() { refreshReport(); });
    addAction(refresh);
    QMenu* window = menuBar()->addMenu(session.word("menu_window", "Window"));
    window->addAction(
        session.word("menu_minimize", "Minimize"), QKeySequence(Qt::CTRL | Qt::Key_M), this, &QWidget::showMinimized);

    connect(sidebar, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item, QTreeWidgetItem*) {
        if (!item)
        {
            return;
        }
        if (item->data(0, PartRole).toInt() >= 0)
        {
            showPart(item);
        }
        else
        {
            showSection(item);
        }
    });
    connect(contents, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item, QTreeWidgetItem*) {
        if (item)
        {
            showItem(item->data(0, ItemRole).toInt());
        }
    });

    buildSidebar();
}

void SystemInformationWindow::buildSidebar()
{
    const QSignalBlocker quiet(sidebar);
    const int kept_section = chosen ? chosen->data(0, SectionRole).toInt() : 0;
    const int kept_part = chosen ? chosen->data(0, PartRole).toInt() : -1;

    sidebar->clear();
    const QList<ReportSection> sections = report.sections();
    QTreeWidgetItem* wanted = nullptr;
    for (int index = 0; index < sections.size(); ++index)
    {
        auto* section = new QTreeWidgetItem(sidebar, {sections[index].name});
        section->setData(0, SectionRole, index);
        section->setData(0, PartRole, -1);
        for (int part = 0; part < sections[index].parts.size(); ++part)
        {
            auto* child = new QTreeWidgetItem(section, {sections[index].parts[part].name});
            child->setData(0, SectionRole, index);
            child->setData(0, PartRole, part);
            if (index == kept_section && part == kept_part)
            {
                wanted = child;
            }
        }
        if (index == kept_section && kept_part < 0)
        {
            wanted = section;
        }
    }
    sidebar->expandAll();
    if (!wanted && sidebar->topLevelItemCount() > 0)
    {
        wanted = sidebar->topLevelItem(0);
    }
    chosen = wanted;
    if (wanted)
    {
        sidebar->setCurrentItem(wanted);
    }
    if (wanted && wanted->data(0, PartRole).toInt() >= 0)
    {
        showPart(wanted);
    }
    else if (wanted)
    {
        showSection(wanted);
    }
}

void SystemInformationWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    // A Mac opens its window with the keys in the list of items, so the sidebar
    // shows its choice greyed until the person clicks a section of their own.
    if (contents->isVisible())
    {
        contents->setFocus();
    }
}

void SystemInformationWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ActivationChange || event->type() == QEvent::WindowStateChange)
    {
        sidebar->viewport()->update();
        contents->viewport()->update();
    }
}

void SystemInformationWindow::fillContents(const QList<ReportItem>& items, QTreeWidgetItem* parent)
{
    for (const ReportItem& item : items)
    {
        auto* row = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(contents);
        row->setText(0, item.name);
        row->setData(0, ItemRole, shown_items.size());
        // A Mac's list carries a column for some of an item's rows beside its
        // name: Type, Bus and Slot beside a video card.
        for (int column = 0; column < shown_columns.size(); ++column)
        {
            for (const ReportRow& value : item.rows)
            {
                if (!value.heading && !value.paragraph && value.label == shown_columns[column])
                {
                    row->setText(column + 1, value.value);
                    break;
                }
            }
        }
        shown_items.append(item);
        fillContents(item.children, row);
    }
}

void SystemInformationWindow::showSection(QTreeWidgetItem* section)
{
    const QList<ReportSection> sections = report.sections();
    const int index = section->data(0, SectionRole).toInt();
    if (index < 0 || index >= sections.size())
    {
        return;
    }
    chosen = section;
    shown_section = sections[index].name;
    shown_part.clear();
    shown_items.clear();
    shown_columns.clear();
    const QSignalBlocker quiet(contents);
    contents->clear();
    contents->setColumnCount(1);
    contents->setHeaderLabels({session.word("contents", "Contents")});
    fillContents(sections[index].overview, nullptr);
    // A Mac shows a section's own overview with no list over it, the words
    // taking the whole side.
    contents->setVisible(false);
    list_shown = false;
    if (contents->topLevelItemCount() > 0)
    {
        contents->setCurrentItem(contents->topLevelItem(0));
        showItem(0);
    }
    else
    {
        showItem(-1);
    }
}

void SystemInformationWindow::showPart(QTreeWidgetItem* part)
{
    const QList<ReportSection> sections = report.sections();
    const int index = part->data(0, SectionRole).toInt();
    const int number = part->data(0, PartRole).toInt();
    if (index < 0 || index >= sections.size() || number < 0 || number >= sections[index].parts.size())
    {
        return;
    }
    chosen = part;
    shown_section = sections[index].name;
    shown_part = sections[index].parts[number].name;
    shown_items.clear();
    const QSignalBlocker quiet(contents);
    contents->clear();
    const ReportPart& chosen_part = sections[index].parts[number];
    // A column no item can fill is left out, as a Mac leaves out a column a
    // machine has nothing for.
    shown_columns.clear();
    for (const QString& column : chosen_part.extra_columns)
    {
        for (const ReportItem& item : chosen_part.items)
        {
            const bool filled = std::any_of(item.rows.cbegin(), item.rows.cend(), [&column](const ReportRow& row) {
                return !row.heading && !row.paragraph && row.label == column && !row.value.isEmpty();
            });
            if (filled)
            {
                shown_columns.append(column);
                break;
            }
        }
    }
    QStringList headers;
    headers.append(chosen_part.column.isEmpty() ? chosen_part.name : chosen_part.column);
    headers.append(shown_columns);
    contents->setColumnCount(headers.size());
    contents->setHeaderLabels(headers);
    // The room left over past the last column stays empty, as in a Mac's own
    // list: the widths are worked out once the rows are in.
    for (int column = 0; column < headers.size(); ++column)
    {
        contents->header()->setSectionResizeMode(column, QHeaderView::Fixed);
    }
    contents->setVisible(true);
    list_shown = true;
    // A part whose items open is the only one that steps its rows in; every
    // other part sets its names flush under the first column's own name, and
    // the rows that open carry their triangle in the step before them.
    const bool opens = std::any_of(chosen_part.items.cbegin(), chosen_part.items.cend(),
        [](const ReportItem& item) { return !item.children.isEmpty(); });
    auto* rows = static_cast<MacRowDelegate*>(contents_rows);
    // A column's own name is set in off the list's edge; a row of a list that
    // does not open starts under it, and one of a list that does starts a step
    // further in, with its triangle in the step before it.
    rows->set_inset(column_inset + (opens ? item_step : 0));
    fillContents(chosen_part.items, nullptr);
    // Each column as wide as what it holds, now that it holds it: the widest
    // row of the column with the place its branch takes, its header included.
    const QFontMetrics measures(contents->font());
    for (int column = 0; column < headers.size(); ++column)
    {
        int widest = measures.horizontalAdvance(headers[column]) + (column == 0 ? rows->words_left(0) : column_inset);
        // Only the first column carries the branch that steps a row in.
        const auto wide_enough = [&](const QString& text, int depth) {
            const int inset = column == 0 ? rows->words_left(depth) : column_inset;
            return measures.horizontalAdvance(text) + inset;
        };
        for (int row = 0; row < contents->topLevelItemCount(); ++row)
        {
            QTreeWidgetItem* item = contents->topLevelItem(row);
            widest = qMax(widest, wide_enough(item->text(column), 0));
            for (int child = 0; child < item->childCount(); ++child)
            {
                widest = qMax(widest, wide_enough(item->child(child)->text(column), 1));
                for (int under = 0; under < item->child(child)->childCount(); ++under)
                {
                    widest = qMax(widest, wide_enough(item->child(child)->child(under)->text(column), 2));
                }
            }
        }
        contents->setColumnWidth(column, widest + 14);
    }
    contents->expandAll();
    if (contents->topLevelItemCount() > 0)
    {
        contents->setCurrentItem(contents->topLevelItem(0));
        showItem(0);
    }
    else
    {
        showItem(-1);
    }
}

void SystemInformationWindow::showItem(int index)
{
    if (index >= 0 && index < shown_items.size())
    {
        showDetails(shown_items[index]);
    }
    else
    {
        QTextDocument* document = details->document();
        document->clear();
        QTextCursor cursor(document);
        cursor.insertText(session.word("no_information", "No information is available about this machine here."));
    }
    showPath(index);
}

void SystemInformationWindow::showDetails(const ReportItem& item)
{
    QTextDocument* document = details->document();
    document->clear();
    QTextCursor cursor(document);

    QTextCharFormat bold;
    bold.setFontWeight(QFont::Bold);
    QTextCharFormat plain;

    // One column for the values, a little past the widest label a Mac sets
    // there: 110 points in at the report's own face, which comes to this much
    // at ours. A label that runs past it takes its value along with it, one
    // space after the label, as a Mac's own report does.
    const QString step = QStringLiteral("   ");
    const QFontMetricsF measures(details->font());
    const qreal stop = measures.horizontalAdvance(QStringLiteral("        ")) * (110.0 / 26.5);
    details->setTabStopDistance(qBound<qreal>(110.0, std::round(stop), 200.0));

    cursor.setCharFormat(bold);
    cursor.insertText(item.name + QLatin1Char(':'));
    cursor.insertBlock();

    // Three places in for each step under the item, as a Mac sets a display
    // out under the card that drives it; the values keep to their column all
    // the same.
    for (const ReportRow& row : item.rows)
    {
        cursor.setCharFormat(row.bold ? bold : plain);
        if (row.heading)
        {
            cursor.insertText(step.repeated(row.indent) + row.label + QLatin1Char(':'));
            cursor.insertBlock();
            continue;
        }
        if (row.paragraph)
        {
            cursor.insertBlock();
            cursor.insertText(row.value);
            cursor.insertBlock();
            continue;
        }
        const QString label = step.repeated(row.indent) + row.label + QLatin1String(":");
        cursor.insertText(label);
        // Past the column already: one space is all a Mac leaves.
        const bool past = measures.horizontalAdvance(label) + 4.0 >= details->tabStopDistance();
        cursor.insertText(past ? QStringLiteral(" ") : QStringLiteral("\t"));
        cursor.insertText(row.value);
        cursor.insertBlock();
    }
    cursor.setCharFormat(plain);
    details->moveCursor(QTextCursor::Start);
}

void SystemInformationWindow::showPath(int index)
{
    while (QLayoutItem* step = path_steps->takeAt(0))
    {
        delete step->widget();
        delete step;
    }
    const auto add_step = [this](const QString& text, QTreeWidgetItem* select) {
        if (path_steps->count() > 0)
        {
            path_steps->addWidget(path_separator(path_steps->parentWidget()));
        }
        auto* button = path_button(text, path_steps->parentWidget());
        if (select)
        {
            connect(button, &QToolButton::clicked, this, [this, select]() { contents->setCurrentItem(select); });
        }
        path_steps->addWidget(button);
    };

    // The computer, as NSPathControl names it, then the section and the part.
    const QString computer = QSysInfo::machineHostName();
    add_step(computer.isEmpty() ? session.word("computer", "Computer") : computer, nullptr);
    if (!shown_section.isEmpty())
    {
        add_step(shown_section, chosen);
    }
    if (!shown_part.isEmpty())
    {
        add_step(shown_part, chosen);
    }
    if (index < 0 || index >= shown_items.size())
    {
        return;
    }
    // A section has no list of its own: the way stops at the section.
    if (!list_shown)
    {
        return;
    }

    // Then each item the chosen one hangs under, and the chosen one itself.
    const ReportItem& item = shown_items[index];
    for (const QString& step : item.trail)
    {
        QTreeWidgetItem* found = nullptr;
        for (QTreeWidgetItemIterator it(contents); *it; ++it)
        {
            if ((*it)->text(0) == step)
            {
                found = *it;
                break;
            }
        }
        add_step(step, found);
    }
    if (!item.name.isEmpty() && !item.trail.contains(item.name))
    {
        QTreeWidgetItem* current = contents->currentItem();
        add_step(item.name, current);
    }
}

void SystemInformationWindow::refreshReport()
{
    report = Report(session);
    chosen = nullptr;
    buildSidebar();
}

void SystemInformationWindow::selectPart(const QString& name)
{
    for (int index = 0; index < sidebar->topLevelItemCount(); ++index)
    {
        QTreeWidgetItem* section = sidebar->topLevelItem(index);
        for (int child = 0; child < section->childCount(); ++child)
        {
            if (section->child(child)->text(0) == name)
            {
                sidebar->setCurrentItem(section->child(child));
                return;
            }
        }
        if (section->text(0) == name)
        {
            sidebar->setCurrentItem(section);
            return;
        }
    }
}

QString SystemInformationWindow::reportText() const
{
    return report.as_text();
}

QString SystemInformationWindow::saveReport()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString name = session.word("report_file", "System Report.txt");
    const QString path = QFileDialog::getSaveFileName(const_cast<SystemInformationWindow*>(this),
        session.word("menu_save", "Save Report…"), folder.isEmpty() ? name : folder + QLatin1Char('/') + name,
        QStringLiteral("Text (*.txt *.spx)"));
    if (path.isEmpty())
    {
        return QString();
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        return QStringLiteral("Could not write %1").arg(path);
    }
    QTextStream out(&file);
    out << reportText();
    return QString();
}
