#include "DBusMenuExporter.h"

#include "OptionMenu.h"

#include <QAction>
#include <QActionEvent>
#include <QActionGroup>
#include <QBuffer>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QEvent>
#include <QKeySequence>
#include <QMenu>

QDBusArgument &operator<<(QDBusArgument &arg, const DBusMenuItem &item)
{
    arg.beginStructure();
    arg << item.id << item.properties;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, DBusMenuItem &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const DBusMenuItemKeys &keys)
{
    arg.beginStructure();
    arg << keys.id << keys.properties;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, DBusMenuItemKeys &keys)
{
    arg.beginStructure();
    arg >> keys.id >> keys.properties;
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const DBusMenuLayoutItem &item)
{
    arg.beginStructure();
    arg << item.id << item.properties;
    arg.beginArray(qMetaTypeId<QDBusVariant>());
    for (const DBusMenuLayoutItem &child : item.children)
        arg << QDBusVariant(QVariant::fromValue(child));
    arg.endArray();
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, DBusMenuLayoutItem &item)
{
    arg.beginStructure();
    arg >> item.id >> item.properties;
    arg.beginArray();
    while (!arg.atEnd()) {
        QDBusVariant v;
        arg >> v;
        item.children << qdbus_cast<DBusMenuLayoutItem>(v.variant());
    }
    arg.endArray();
    arg.endStructure();
    return arg;
}

QDBusArgument &operator<<(QDBusArgument &arg, const DBusMenuEvent &ev)
{
    arg.beginStructure();
    arg << ev.id << ev.eventId << ev.data << ev.timestamp;
    arg.endStructure();
    return arg;
}

const QDBusArgument &operator>>(const QDBusArgument &arg, DBusMenuEvent &ev)
{
    arg.beginStructure();
    arg >> ev.id >> ev.eventId >> ev.data >> ev.timestamp;
    arg.endStructure();
    return arg;
}

static void registerTypes()
{
    static bool done = false;
    if (done)
        return;
    done = true;
    qDBusRegisterMetaType<DBusMenuItem>();
    qDBusRegisterMetaType<DBusMenuItemList>();
    qDBusRegisterMetaType<DBusMenuItemKeys>();
    qDBusRegisterMetaType<DBusMenuItemKeysList>();
    qDBusRegisterMetaType<DBusMenuLayoutItem>();
    qDBusRegisterMetaType<DBusMenuEvent>();
    qDBusRegisterMetaType<DBusMenuEventList>();
    qDBusRegisterMetaType<QList<int>>();
    qDBusRegisterMetaType<QList<QStringList>>();
    qRegisterMetaType<DBusMenuItemList>("DBusMenuItemList");
    qRegisterMetaType<DBusMenuItemKeysList>("DBusMenuItemKeysList");
    qRegisterMetaType<DBusMenuEventList>("DBusMenuEventList");
}

DBusMenuExporter::DBusMenuExporter(const QList<QMenu *> &menus, QObject *parent)
    : QObject(parent)
{
    registerTypes();
    for (QMenu *m : menus) {
        m_menus << m;
        idFor(m->menuAction());
        watch(m);
    }
    m_update.setSingleShot(true);
    m_update.setInterval(0);
    connect(&m_update, &QTimer::timeout, this, [this] {
        m_dirty = false;
        emit LayoutUpdated(++m_revision, 0);
    });
}

DBusMenuExporter::DBusMenuExporter(QMenu *root, QObject *parent)
    : DBusMenuExporter(QList<QMenu *>{}, parent)
{
    m_root = root;
    watch(root);
}

bool DBusMenuExporter::publish(const QString &objectPath)
{
    return publish(objectPath, QDBusConnection::sessionBus());
}

bool DBusMenuExporter::publish(const QString &objectPath, QDBusConnection bus)
{
    return bus.registerObject(
        objectPath, this,
        QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals | QDBusConnection::ExportAllProperties);
}

void DBusMenuExporter::publishForDock(const QString &objectPath, const QString &desktopEntry)
{
    if (!publish(objectPath))
        return;
    QDBusMessage update = QDBusMessage::createSignal(objectPath, QStringLiteral("com.canonical.Unity.LauncherEntry"),
                                                     QStringLiteral("Update"));
    update << QStringLiteral("application://%1.desktop").arg(desktopEntry)
           << QVariantMap{{QStringLiteral("quicklist"), objectPath}};
    QDBusConnection::sessionBus().send(update);
}

void DBusMenuExporter::watch(QMenu *menu)
{
    menu->installEventFilter(this);
    for (QAction *a : menu->actions())
        if (a->menu())
            watch(a->menu());
}

bool DBusMenuExporter::eventFilter(QObject *o, QEvent *e)
{
    switch (e->type()) {
    case QEvent::ActionAdded:
        if (auto *ae = static_cast<QActionEvent *>(e); ae->action()->menu())
            watch(ae->action()->menu());
        scheduleUpdate();
        break;
    case QEvent::ActionRemoved:
    case QEvent::ActionChanged:
        scheduleUpdate();
        break;
    default:
        break;
    }
    return QObject::eventFilter(o, e);
}

void DBusMenuExporter::scheduleUpdate()
{
    m_dirty = true;
    m_update.start();
}

int DBusMenuExporter::idFor(QAction *a)
{
    auto it = m_ids.constFind(a);
    if (it != m_ids.constEnd())
        return *it;
    const int id = m_nextId++;
    m_ids.insert(a, id);
    m_actions.insert(id, a);
    connect(a, &QObject::destroyed, this, [this, a, id] {
        m_ids.remove(a);
        m_actions.remove(id);
    });
    return id;
}

QList<QAction *> DBusMenuExporter::childrenOf(int id) const
{
    QList<QAction *> out;
    if (id == 0 && m_root)
        return m_root->actions();
    if (id == 0) {
        for (const QPointer<QMenu> &m : m_menus)
            if (m)
                out << m->menuAction();
        return out;
    }
    QAction *a = m_actions.value(id);
    if (a && a->menu())
        out = a->menu()->actions();
    return out;
}

static QString dbusLabel(QString text)
{
    QString out;
    for (int i = 0; i < text.size(); ++i) {
        const QChar c = text[i];
        if (c == QLatin1Char('&')) {
            if (i + 1 < text.size() && text[i + 1] == QLatin1Char('&')) {
                out += QLatin1Char('&');
                ++i;
            } else {
                out += QLatin1Char('_');
            }
        } else if (c == QLatin1Char('_')) {
            out += QStringLiteral("__");
        } else {
            out += c;
        }
    }
    return out;
}

// Programs name their shortcuts the way Mac Qt code does: Ctrl is the Command
// key, Meta the Control key, Alt the Option key (docs/re/PARITY.md,
// docs/re/RE_SPEC_Finder.md). The shell draws the Mac glyph for each name it
// is given, so the names go out by role — Command as "Super", Control as
// "Control" — in the order AppKit draws the modifiers: Control, Option,
// Shift, Command (docs/mavericks-porting.md, "Menu shortcuts").
static QList<QStringList> dbusShortcut(const QKeySequence &seq)
{
    QList<QStringList> out;
    for (int i = 0; i < seq.count(); ++i) {
        const QString text = QKeySequence(seq[i]).toString(QKeySequence::PortableText);
        const QStringList parts = text.split(QLatin1Char('+'));
        QString key;
        bool control = false, option = false, shift = false, command = false;
        for (const QString &p : parts) {
            if (p == QLatin1String("Ctrl"))
                command = true;
            else if (p == QLatin1String("Meta"))
                control = true;
            else if (p == QLatin1String("Alt"))
                option = true;
            else if (p == QLatin1String("Shift"))
                shift = true;
            else if (!p.isEmpty())
                key = p;
        }
        // "Ctrl++" splits into empty parts; the key is the plus itself.
        if (key.isEmpty() && text.endsWith(QLatin1Char('+')))
            key = QStringLiteral("+");
        if (key.isEmpty())
            continue;
        QStringList keys;
        if (control)
            keys << QStringLiteral("Control");
        if (option)
            keys << QStringLiteral("Alt");
        if (shift)
            keys << QStringLiteral("Shift");
        if (command)
            keys << QStringLiteral("Super");
        keys << key;
        out << keys;
    }
    return out;
}

QVariantMap DBusMenuExporter::properties(QAction *a) const
{
    QVariantMap p;
    p.insert(QStringLiteral("visible"), a->isVisible());
    if (a->isSeparator()) {
        p.insert(QStringLiteral("type"), QStringLiteral("separator"));
        return p;
    }
    p.insert(QStringLiteral("label"), dbusLabel(a->text()));
    p.insert(QStringLiteral("enabled"), a->isEnabled());
    if (a->isCheckable()) {
        const bool radio = a->actionGroup() && a->actionGroup()->isExclusive();
        p.insert(QStringLiteral("toggle-type"), radio ? QStringLiteral("radio") : QStringLiteral("checkmark"));
        p.insert(QStringLiteral("toggle-state"), a->isChecked() ? 1 : 0);
    }
    if (a->menu())
        p.insert(QStringLiteral("children-display"), QStringLiteral("submenu"));
    if (!a->shortcut().isEmpty())
        p.insert(QStringLiteral("shortcut"), QVariant::fromValue(dbusShortcut(a->shortcut())));
    // "Super" above is pressed as Control (src/shell/MenuShortcuts.js).
    p.insert(QStringLiteral("x-darwinism-control-is-command"), true);
    if (!a->icon().isNull() && a->isIconVisibleInMenu()) {
        QByteArray png;
        QBuffer file(&png);
        file.open(QIODevice::WriteOnly);
        // Drawn at 16; twice that stays sharp on a scaled display.
        a->icon().pixmap(QSize(32, 32), 1.0).save(&file, "PNG");
        p.insert(QStringLiteral("icon-data"), png);
    }
    // Darwinism's own: what the entry is while Option is held, whether it is
    // only there then, and that a program's menu has no Quit.
    if (QAction *other = OptionMenu::alternateOf(a)) {
        QVariantMap held{{QStringLiteral("id"), const_cast<DBusMenuExporter *>(this)->idFor(other)},
                         {QStringLiteral("label"), dbusLabel(other->text())},
                         {QStringLiteral("enabled"), other->isEnabled()}};
        if (!other->shortcut().isEmpty())
            held.insert(QStringLiteral("shortcut"), QVariant::fromValue(dbusShortcut(other->shortcut())));
        p.insert(QStringLiteral("x-darwinism-option"), held);
    }
    if (const auto when = OptionMenu::whenOf(a); when != OptionMenu::When::Always)
        p.insert(QStringLiteral("x-darwinism-when"),
                 when == OptionMenu::When::With ? QStringLiteral("option") : QStringLiteral("no-option"));
    if (a->property("finderNoQuit").toBool())
        p.insert(QStringLiteral("x-darwinism-no-quit"), true);
    return p;
}

DBusMenuLayoutItem DBusMenuExporter::layoutOf(int id, int depth)
{
    DBusMenuLayoutItem item;
    item.id = id;
    if (id == 0)
        item.properties.insert(QStringLiteral("children-display"), QStringLiteral("submenu"));
    else if (QAction *a = m_actions.value(id))
        item.properties = properties(a);
    if (depth == 0)
        return item;
    for (QAction *child : childrenOf(id))
        item.children << layoutOf(idFor(child), depth < 0 ? -1 : depth - 1);
    return item;
}

uint DBusMenuExporter::GetLayout(int parentId, int recursionDepth, const QStringList &, DBusMenuLayoutItem &layout)
{
    layout = layoutOf(parentId, recursionDepth);
    return m_revision;
}

DBusMenuItemList DBusMenuExporter::GetGroupProperties(const QList<int> &ids, const QStringList &propertyNames)
{
    DBusMenuItemList out;
    for (int id : ids) {
        DBusMenuItem item;
        item.id = id;
        if (QAction *a = m_actions.value(id))
            item.properties = properties(a);
        if (!propertyNames.isEmpty()) {
            for (const QString &k : item.properties.keys())
                if (!propertyNames.contains(k))
                    item.properties.remove(k);
        }
        out << item;
    }
    return out;
}

QDBusVariant DBusMenuExporter::GetProperty(int id, const QString &name)
{
    QAction *a = m_actions.value(id);
    return QDBusVariant(a ? properties(a).value(name) : QVariant());
}

void DBusMenuExporter::Event(int id, const QString &eventId, const QDBusVariant &, uint)
{
    QAction *a = m_actions.value(id);
    if (!a)
        return;
    if (eventId == QLatin1String("clicked")) {
        QPointer<QAction> target(a);
        QTimer::singleShot(0, this, [target] {
            if (target && target->isEnabled())
                target->trigger();
        });
    } else if (eventId == QLatin1String("opened") && a->menu()) {
        emit a->menu()->aboutToShow();
    } else if (eventId == QLatin1String("closed") && a->menu()) {
        emit a->menu()->aboutToHide();
    }
}

QList<int> DBusMenuExporter::EventGroup(const DBusMenuEventList &events)
{
    QList<int> errors;
    for (const DBusMenuEvent &ev : events) {
        if (!m_actions.value(ev.id))
            errors << ev.id;
        else
            Event(ev.id, ev.eventId, ev.data, ev.timestamp);
    }
    return errors;
}

bool DBusMenuExporter::AboutToShow(int id)
{
    QAction *a = m_actions.value(id);
    if (!a || !a->menu())
        return false;
    m_dirty = false;
    emit a->menu()->aboutToShow();
    if (m_dirty) {
        m_update.stop();
        m_dirty = false;
        emit LayoutUpdated(++m_revision, id);
        return true;
    }
    return false;
}

QList<int> DBusMenuExporter::AboutToShowGroup(const QList<int> &ids, QList<int> &idErrors)
{
    QList<int> updates;
    for (int id : ids) {
        if (!m_actions.value(id))
            idErrors << id;
        else if (AboutToShow(id))
            updates << id;
    }
    return updates;
}
