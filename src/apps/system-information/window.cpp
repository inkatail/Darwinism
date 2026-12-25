#include "window.hpp"

#include "session.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStandardPaths>
#include <QTextStream>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace
{

// Where a part stores which section and which part of it a row stands for.
enum RowData
{
    SectionRole = Qt::UserRole,
    PartRole = Qt::UserRole + 1,
};

// The words under a heading, as a Mac sets them: the item's name, a blank line,
// then one "Label: value" line each.
QString item_text(const ReportItem& item)
{
    QString text = item.name + QLatin1String(":\n\n");
    for (const ReportRow& row : item.rows)
    {
        if (row.paragraph)
        {
            text += row.value + QLatin1String("\n\n");
        }
        else
        {
            text += row.label + QLatin1String(": ") + row.value + QLatin1Char('\n');
        }
    }
    return text;
}

// A flat button for the path along the window's bottom edge, as NSPathControl
// draws one.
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

    auto* right = new QSplitter(Qt::Vertical, middle);
    right->setChildrenCollapsible(false);
    right->setHandleWidth(1);

    // The items of the chosen part, under the column Mavericks names Contents.
    contents = new QTreeWidget(right);
    contents->setColumnCount(1);
    contents->setHeaderLabels({session.word("contents", "Contents")});
    contents->setRootIsDecorated(false);
    contents->setUniformRowHeights(true);
    contents->setSelectionMode(QAbstractItemView::SingleSelection);
    contents->setFrameShape(QFrame::NoFrame);
    contents->header()->setStretchLastSection(true);

    // The chosen item's rows, as the report's own text view has them.
    details = new QPlainTextEdit(right);
    details->setReadOnly(true);
    details->setFrameShape(QFrame::NoFrame);
    details->setLineWrapMode(QPlainTextEdit::NoWrap);
    details->setWordWrapMode(QTextOption::NoWrap);
    QFont words = QApplication::font();
    details->setFont(words);

    right->addWidget(contents);
    right->addWidget(details);
    // The nib's split: the items 192 points deep, the rows under them 275.
    right->setSizes({192, 275});
    items_splitter = right;

    middle->addWidget(sidebar);
    middle->addWidget(right);
    middle->setSizes({163, 588});
    // The sidebar keeps its width as the window grows, the rows take the room.
    middle->setStretchFactor(0, 0);
    middle->setStretchFactor(1, 1);
    side_splitter = middle;

    // The way to what is shown, along the window's bottom edge, as the report
    // window's path control has it.
    path_bar = new QWidget(this);
    path_bar->setFixedHeight(21);
    path_bar->setObjectName(QStringLiteral("pathBar"));
    auto* path_layout = new QHBoxLayout(path_bar);
    path_layout->setContentsMargins(6, 0, 6, 0);
    path_layout->setSpacing(4);
    auto* computer = new QLabel(path_bar);
    computer->setPixmap(QIcon::fromTheme(QStringLiteral("computer")).pixmap(16, 16));
    path_layout->addWidget(computer);
    // The way itself, rebuilt as the person moves: a bar of its own keeps the
    // computer's picture where it is.
    auto* segments = new QWidget(path_bar);
    segments->setObjectName(QStringLiteral("pathSteps"));
    auto* segments_layout = new QHBoxLayout(segments);
    segments_layout->setContentsMargins(0, 0, 0, 0);
    segments_layout->setSpacing(2);
    path_layout->addWidget(segments, 0);
    path_layout->addStretch(1);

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
    file->addAction(session.word("menu_save", "Save Report…"), QKeySequence::Save, this, &SystemInformationWindow::saveReport);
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
    view->addAction(
        session.word("menu_refresh", "Refresh Information"), QKeySequence(Qt::CTRL | Qt::Key_R), this, [this]() {
            refreshReport();
        });
    QMenu* window = menuBar()->addMenu(session.word("menu_window", "Window"));
    window->addAction(session.word("menu_minimize", "Minimize"), QKeySequence(Qt::CTRL | Qt::Key_M), this,
        &QWidget::showMinimized);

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
        const int row = item ? contents->indexOfTopLevelItem(item) : -1;
        if (row >= 0 && row < shown_items.size())
        {
            showItem(row);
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

void SystemInformationWindow::showSection(QTreeWidgetItem* section)
{
    const QList<ReportSection> sections = report.sections();
    const int index = section->data(0, SectionRole).toInt();
    if (index < 0 || index >= sections.size())
    {
        return;
    }
    chosen = section;
    shown_items = sections[index].overview;
    const QSignalBlocker quiet(contents);
    contents->clear();
    for (const ReportItem& item : shown_items)
    {
        contents->addTopLevelItem(new QTreeWidgetItem(contents, {item.name}));
    }
    shown_title = sections[index].name;
    if (!shown_items.isEmpty())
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
    shown_items = sections[index].parts[number].items;
    const QSignalBlocker quiet(contents);
    contents->clear();
    for (const ReportItem& item : shown_items)
    {
        contents->addTopLevelItem(new QTreeWidgetItem(contents, {item.name}));
    }
    shown_title = sections[index].parts[number].name;
    if (!shown_items.isEmpty())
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
        details->setPlainText(item_text(shown_items[index]));
        details->moveCursor(QTextCursor::Start);
    }
    else
    {
        details->setPlainText(session.word("no_information", "No information is available about this machine here."));
    }

    // The way to what is shown: the computer, the section, and the part of it
    // the person went into, each a step back up.
    auto* segments = path_bar->findChild<QWidget*>(QStringLiteral("pathSteps"));
    auto* segments_layout = segments ? qobject_cast<QHBoxLayout*>(segments->layout()) : nullptr;
    if (!segments_layout)
    {
        return;
    }
    while (QLayoutItem* item = segments_layout->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    const auto add_step = [this, segments_layout](const QString& text, QTreeWidgetItem* go_to) {
        if (segments_layout->count() > 0)
        {
            segments_layout->addWidget(path_separator(segments_layout->parentWidget()));
        }
        auto* button = path_button(text, segments_layout->parentWidget());
        if (go_to)
        {
            connect(button, &QToolButton::clicked, this, [this, go_to]() { sidebar->setCurrentItem(go_to); });
        }
        segments_layout->addWidget(button);
    };

    QTreeWidgetItem* section_item = nullptr;
    if (chosen)
    {
        section_item = chosen->data(0, PartRole).toInt() >= 0 ? chosen->parent() : chosen;
    }
    QTreeWidgetItem* first = sidebar->topLevelItemCount() > 0 ? sidebar->topLevelItem(0) : nullptr;
    add_step(session.word("my_computer", "My Computer"), first);
    if (section_item)
    {
        add_step(section_item->text(0), section_item);
        if (chosen && chosen->data(0, PartRole).toInt() >= 0 && chosen->text(0) != section_item->text(0))
        {
            add_step(chosen->text(0), chosen);
        }
    }
    if (index >= 0 && index < shown_items.size() && !shown_items[index].name.isEmpty())
    {
        const QString name = shown_items[index].name;
        const bool already = (chosen && name == chosen->text(0)) || (section_item && name == section_item->text(0));
        if (!already)
        {
            add_step(name, nullptr);
        }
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
    const QString path = QFileDialog::getSaveFileName(
        const_cast<SystemInformationWindow*>(this), session.word("menu_save", "Save Report…"),
        folder.isEmpty() ? name : folder + QLatin1Char('/') + name, QStringLiteral("Text (*.txt *.spx)"));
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
