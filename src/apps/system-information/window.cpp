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
#include <QPainter>
#include <QPalette>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStandardPaths>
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
    explicit PathBar(QWidget* parent) : QWidget(parent)
    {
        setFixedHeight(21);
    }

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

} // namespace

SystemInformationWindow::SystemInformationWindow(const Session& session)
    : session(session), report(session)
{
    setWindowTitle(session.name());
    setWindowIcon(QIcon::fromTheme(session.iconName(), QIcon::fromTheme(QStringLiteral("preferences-system"))));
    // Mavericks' own window is 751 by 498, and no smaller than 400 by 322.
    resize(751, 498);
    setMinimumSize(400, 322);

    auto* middle = new QSplitter(Qt::Horizontal, this);
    middle->setChildrenCollapsible(false);
    middle->setHandleWidth(1);

    // The sections, as the window's own outline view lists them.
    sidebar = new QTreeWidget(middle);
    sidebar->setHeaderHidden(true);
    sidebar->setRootIsDecorated(true);
    sidebar->setUniformRowHeights(true);
    sidebar->setSelectionMode(QAbstractItemView::SingleSelection);
    sidebar->setFrameShape(QFrame::NoFrame);
    sidebar->setIndentation(14);

    auto* right = new QSplitter(Qt::Vertical, middle);
    right->setChildrenCollapsible(false);
    right->setHandleWidth(1);

    // The items of the chosen part, under the column Mavericks names for them
    // ("Contents", or "USB Device Tree" over the buses).
    contents = new QTreeWidget(right);
    contents->setColumnCount(1);
    contents->setHeaderLabels({session.word("contents", "Contents")});
    contents->setRootIsDecorated(true);
    contents->setUniformRowHeights(true);
    contents->setSelectionMode(QAbstractItemView::SingleSelection);
    contents->setFrameShape(QFrame::NoFrame);
    contents->header()->setStretchLastSection(true);
    contents->setIndentation(14);

    // The chosen item's rows, as the report's own text view has them.
    details = new QTextEdit(right);
    details->setReadOnly(true);
    details->setFrameShape(QFrame::NoFrame);
    details->setLineWrapMode(QTextEdit::NoWrap);
    details->setWordWrapMode(QTextOption::NoWrap);
    details->document()->setDocumentMargin(10);
    // A Mac sets each row's value in a column of its own, 190 points in.
    details->setTabStopDistance(190);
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
    edit->addAction(session.word("menu_select_all", "Select All"), QKeySequence::SelectAll, this, [this]() {
        details->selectAll();
    });
    QMenu* view = menuBar()->addMenu(session.word("menu_view", "View"));
    view->addAction(session.word("menu_refresh", "Refresh Information"), QKeySequence(Qt::CTRL | Qt::Key_R), this,
        [this]() { refreshReport(); });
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

void SystemInformationWindow::fillContents(const QList<ReportItem>& items, QTreeWidgetItem* parent)
{
    for (const ReportItem& item : items)
    {
        auto* row = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(contents);
        row->setText(0, item.name);
        row->setData(0, ItemRole, shown_items.size());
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
    const QSignalBlocker quiet(contents);
    contents->clear();
    contents->setHeaderLabels({session.word("contents", "Contents")});
    fillContents(sections[index].overview, nullptr);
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
    const QString column = sections[index].parts[number].column;
    contents->setHeaderLabels({column.isEmpty() ? session.word("contents", "Contents") : column});
    fillContents(sections[index].parts[number].items, nullptr);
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
    cursor.setCharFormat(bold);
    cursor.insertText(item.name + QLatin1Char(':'));
    cursor.insertBlock();

    QTextCharFormat plain;
    cursor.setCharFormat(plain);
    for (const ReportRow& row : item.rows)
    {
        if (row.paragraph)
        {
            cursor.insertBlock();
            cursor.insertText(row.value);
            cursor.insertBlock();
            continue;
        }
        cursor.insertText(row.label + QLatin1String(":"));
        // The value in its own column, as a Mac sets the report's rows.
        cursor.insertText(QStringLiteral("\t"));
        cursor.insertText(row.value);
        cursor.insertBlock();
    }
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
