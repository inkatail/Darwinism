#include "spotlight-pane.hpp"

#include <QAbstractItemModel>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

#include "choices.hpp"
#include "pane-parts.hpp"

SpotlightPane::SpotlightPane(Choices& choices, QWidget* parent) : QWidget(parent), choices(choices)
{
    auto* tabs = new QTabWidget(this);

    auto* results = new QWidget;
    auto* rl = new QVBoxLayout(results);
    rl->setSpacing(8);
    auto* drag = new QLabel(QStringLiteral("Drag categories to change the order in which results appear."));
    QFont bold = drag->font();
    bold.setBold(true);
    drag->setFont(bold);
    rl->addWidget(drag);
    rl->addWidget(new QLabel(QStringLiteral("Only selected categories will appear in Spotlight search results.")));

    // The kinds the search has, from the desktop config, in the user's order.
    QStringList order = choices.value(QStringLiteral("search"), QStringLiteral("order")).toStringList();
    const QStringList hidden = choices.value(QStringLiteral("search"), QStringLiteral("hidden")).toStringList();
    const QVariantMap wishes = choices.configTable(QStringLiteral("search"));
    QVariantList kinds = wishes.value(QStringLiteral("kinds")).toList();
    if (kinds.isEmpty())
    {
        // As Search.qml has it without the key.
        const auto kind = [&wishes](const char* id, const char* label_key, const char* label) {
            return QVariantMap{{QStringLiteral("kind"), QString::fromLatin1(id)},
                {QStringLiteral("label"), wishes.value(QString::fromLatin1(label_key), QString::fromLatin1(label))}};
        };
        kinds = {kind("applications", "applications_label", "Applications"), kind("other", "files_label", "Files"),
            kind("folders", "folders_label", "Folders")};
    }
    const auto rank = [&order](const QVariant& kind) {
        const auto place = order.indexOf(kind.toMap().value(QStringLiteral("kind")).toString());
        return place < 0 ? order.size() : place;
    };
    std::stable_sort(kinds.begin(), kinds.end(),
        [&rank](const QVariant& first, const QVariant& second) { return rank(first) < rank(second); });

    category_list = new QListWidget;
    category_list->setObjectName(QStringLiteral("spotlight_categories"));
    category_list->setAlternatingRowColors(true);
    category_list->setDragDropMode(QAbstractItemView::InternalMove);
    category_list->setDefaultDropAction(Qt::MoveAction);
    for (const QVariant& entry : std::as_const(kinds))
    {
        const QVariantMap kind = entry.toMap();
        const QString id = kind.value(QStringLiteral("kind")).toString();
        auto* item = new QListWidgetItem(kind.value(QStringLiteral("label")).toString(), category_list);
        item->setData(Qt::UserRole, id);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | Qt::ItemIsDragEnabled);
        item->setCheckState(hidden.contains(id) ? Qt::Unchecked : Qt::Checked);
    }
    connect(category_list, &QListWidget::itemChanged, this, &SpotlightPane::saveCategories);
    connect(category_list->model(), &QAbstractItemModel::rowsMoved, this, &SpotlightPane::saveCategories);
    rl->addWidget(category_list, 1);
    tabs->addTab(results, QStringLiteral("Search Results"));

    auto* privacy = new QWidget;
    auto* pl = new QVBoxLayout(privacy);
    pl->setSpacing(8);
    pl->addWidget(new QLabel(QStringLiteral("Prevent Spotlight from searching these locations:")));

    exclude_list = new QListWidget;
    const QStringList excluded = choices.value(QStringLiteral("search"), QStringLiteral("exclude")).toStringList();
    exclude_list->addItems(excluded);
    pl->addWidget(exclude_list, 1);

    auto* add_btn = new QPushButton(QStringLiteral("+"));
    add_btn->setFixedWidth(30);
    auto* rem_btn = new QPushButton(QStringLiteral("−"));
    rem_btn->setFixedWidth(30);
    connect(add_btn, &QPushButton::clicked, this, [this]() {
        const QString dir = QFileDialog::getExistingDirectory(this, QStringLiteral("Exclude Folder"), QDir::homePath());
        if (dir.isEmpty())
            return;
        if (exclude_list->findItems(dir, Qt::MatchExactly).isEmpty())
        {
            exclude_list->addItem(dir);
            saveExcludes();
        }
    });
    connect(rem_btn, &QPushButton::clicked, this, [this]() {
        delete exclude_list->takeItem(exclude_list->currentRow());
        saveExcludes();
    });

    auto* btns = new QHBoxLayout;
    btns->setSpacing(4);
    btns->addWidget(add_btn);
    btns->addWidget(rem_btn);
    btns->addStretch();
    pl->addLayout(btns);
    tabs->addTab(privacy, QStringLiteral("Privacy"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tabs);
}

void SpotlightPane::saveCategories()
{
    QStringList order;
    QStringList hidden;
    for (int row = 0; row < category_list->count(); ++row)
    {
        const QListWidgetItem* item = category_list->item(row);
        const QString id = item->data(Qt::UserRole).toString();
        order << id;
        if (item->checkState() == Qt::Unchecked)
        {
            hidden << id;
        }
    }
    choices.set(QStringLiteral("search"), QStringLiteral("order"), order);
    choices.set(QStringLiteral("search"), QStringLiteral("hidden"), hidden);
}

void SpotlightPane::saveExcludes()
{
    QStringList out;
    for (int i = 0; i < exclude_list->count(); ++i)
        out << exclude_list->item(i)->text();
    choices.set(QStringLiteral("search"), QStringLiteral("exclude"), out);
}
