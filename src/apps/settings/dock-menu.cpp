#include "dock-menu.hpp"

#include <QAction>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QEvent>
#include <QMenu>

namespace
{
const QString MENU_PATH = QStringLiteral("/org/darwinism/DockMenu");

// Qt marks a shortcut letter with "&", dbusmenu with "_".
QString menuLabel(const QString& text)
{
    QString label;
    for (qsizetype place = 0; place < text.size(); place++)
    {
        if (text[place] == QLatin1Char('&') && ++place == text.size())
        {
            break;
        }
        label += text[place];
        if (text[place] == QLatin1Char('_'))
        {
            label += QLatin1Char('_');
        }
    }
    return label;
}
} // namespace

QDBusArgument& operator<<(QDBusArgument& argument, const DockMenuItem& item)
{
    argument.beginStructure();
    argument << item.id << item.properties << item.children;
    argument.endStructure();
    return argument;
}

const QDBusArgument& operator>>(const QDBusArgument& argument, DockMenuItem& item)
{
    argument.beginStructure();
    argument >> item.id >> item.properties >> item.children;
    argument.endStructure();
    return argument;
}

DockMenu::DockMenu(const QString& desktop_entry, QMenu* menu, QObject* parent)
    : QObject(parent), desktop_entry(desktop_entry), menu(menu)
{
    qDBusRegisterMetaType<DockMenuItem>();
    qDBusRegisterMetaType<QList<QDBusVariant>>();
    QDBusConnection::sessionBus().registerObject(MENU_PATH, this, QDBusConnection::ExportScriptableContents);

    changed.setSingleShot(true);
    changed.setInterval(0);
    connect(&changed, &QTimer::timeout, this, [this]() { emit LayoutUpdated(++revision, 0); });
    menu->installEventFilter(this);
    announce();
}

void DockMenu::announce()
{
    QDBusMessage update = QDBusMessage::createSignal(
        MENU_PATH, QStringLiteral("com.canonical.Unity.LauncherEntry"), QStringLiteral("Update"));
    update << QStringLiteral("application://%1.desktop").arg(desktop_entry)
           << QVariantMap{{QStringLiteral("quicklist"), MENU_PATH}};
    QDBusConnection::sessionBus().send(update);
}

bool DockMenu::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == menu && (event->type() == QEvent::ActionAdded || event->type() == QEvent::ActionRemoved ||
                               event->type() == QEvent::ActionChanged))
    {
        changed.start();
    }
    return QObject::eventFilter(watched, event);
}

QVariantMap DockMenu::propertiesOf(const QAction* action) const
{
    if (action->isSeparator())
    {
        return {{QStringLiteral("type"), QStringLiteral("separator")},
            {QStringLiteral("visible"), action->isVisible()}};
    }
    QVariantMap properties{
        {QStringLiteral("label"), menuLabel(action->text())},
        {QStringLiteral("enabled"), action->isEnabled()},
        {QStringLiteral("visible"), action->isVisible()},
        {QStringLiteral("x-darwinism-raises"), true},
    };
    if (action->isCheckable())
    {
        properties.insert(QStringLiteral("toggle-type"), QStringLiteral("checkmark"));
        properties.insert(QStringLiteral("toggle-state"), action->isChecked() ? 1 : 0);
    }
    return properties;
}

uint DockMenu::GetLayout(int parent_id, int depth, const QStringList&, DockMenuItem& layout)
{
    // An item's ID is its place, counted from 1; 0 is the menu itself.
    const QList<QAction*> actions = menu->actions();
    layout = DockMenuItem{parent_id, {}, {}};
    if (parent_id > 0 && parent_id <= actions.size())
    {
        layout.properties = propertiesOf(actions[parent_id - 1]);
    }
    else if (parent_id == 0)
    {
        layout.properties.insert(QStringLiteral("children-display"), QStringLiteral("submenu"));
        for (int place = 0; depth != 0 && place < actions.size(); place++)
        {
            const DockMenuItem item{place + 1, propertiesOf(actions[place]), {}};
            layout.children.append(QDBusVariant(QVariant::fromValue(item)));
        }
    }
    return revision;
}

void DockMenu::Event(int id, const QString& event, const QDBusVariant&, uint)
{
    const QList<QAction*> actions = menu->actions();
    if (event != QLatin1String("clicked") || id < 1 || id > actions.size())
    {
        return;
    }
    // After the answer: what the entry does may take a while.
    QTimer::singleShot(0, actions[id - 1], &QAction::trigger);
}

bool DockMenu::AboutToShow(int)
{
    return false;
}
