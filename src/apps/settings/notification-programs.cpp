#include "notification-programs.hpp"

#include <QSet>

#include <algorithm>

// GLib defines `signals` as a struct member's name, which Qt's own
// `signals` keyword would spoil; these includes must not see the keyword.
#undef signals
#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>

static QIcon icon_named(const QString& name)
{
    const QIcon plain_program = QIcon::fromTheme(QStringLiteral("application-x-executable"));
    if (name.startsWith(QLatin1Char('/')))
    {
        return QIcon(name);
    }
    return name.isEmpty() ? plain_program : QIcon::fromTheme(name, plain_program);
}

static QString entry_text(GDesktopAppInfo* entry, const char* key)
{
    char* text = g_desktop_app_info_get_string(entry, key);
    const QString read = QString::fromUtf8(text);
    g_free(text);
    return read;
}

QString plain_program_id(const QString& id)
{
    const QString plain = id.toLower();
    const QLatin1String ending(".desktop");
    return plain.endsWith(ending) ? plain.chopped(ending.size()) : plain;
}

QList<NotificationProgram> notification_programs(const QVariantMap& seen)
{
    QList<NotificationProgram> found;
    QSet<QString> known;
    GList* every = g_app_info_get_all();
    for (GList* place = every; place != nullptr; place = place->next)
    {
        GAppInfo* program = G_APP_INFO(place->data);
        const QString id = plain_program_id(QString::fromUtf8(g_app_info_get_id(program)));
        if (!G_IS_DESKTOP_APP_INFO(program) || known.contains(id))
        {
            continue;
        }
        GDesktopAppInfo* entry = G_DESKTOP_APP_INFO(program);
        const bool says_so = g_desktop_app_info_get_boolean(entry, "X-GNOME-UsesNotifications");
        if (!seen.contains(id) && !(says_so && g_app_info_should_show(program)))
        {
            continue;
        }
        const QStringList kinds =
            QString::fromUtf8(g_desktop_app_info_get_categories(entry)).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        const bool quotes = kinds.contains(QLatin1String("Email")) ||
                            kinds.contains(QLatin1String("InstantMessaging")) || kinds.contains(QLatin1String("Chat"));
        found.append(
            {id, QString::fromUtf8(g_app_info_get_name(program)), icon_named(entry_text(entry, "Icon")), quotes});
        known.insert(id);
    }
    g_list_free_full(every, g_object_unref);

    // Programs without a desktop entry, by what their notifications said.
    for (auto sender = seen.cbegin(); sender != seen.cend(); ++sender)
    {
        const QVariantMap said = sender.value().toMap();
        const QString name = said.value(QStringLiteral("name")).toString();
        if (!known.contains(sender.key()) && !said.isEmpty())
        {
            found.append({sender.key(), name.isEmpty() ? sender.key() : name,
                icon_named(said.value(QStringLiteral("icon")).toString()), false});
        }
    }
    std::sort(found.begin(), found.end(), [](const NotificationProgram& first, const NotificationProgram& second) {
        const int order = first.name.localeAwareCompare(second.name);
        return order != 0 ? order < 0 : first.id < second.id;
    });
    return found;
}

NotificationWishes notification_wishes(const QVariantMap& programs, const QString& id, int usual_most)
{
    const QVariantMap chosen = programs.value(id).toMap();
    NotificationWishes wishes;
    wishes.in_list = chosen.value(QStringLiteral("in_list"), true).toBool();
    wishes.most = chosen.value(QStringLiteral("most"), usual_most).toInt();
    wishes.style = chosen.value(QStringLiteral("style")).toString();
    wishes.badge = chosen.value(QStringLiteral("badge"), true).toBool();
    wishes.sound = chosen.value(QStringLiteral("sound"), true).toBool();
    wishes.lock_screen = chosen.value(QStringLiteral("lock_screen"), true).toBool();
    wishes.preview = chosen.value(QStringLiteral("preview"), QStringLiteral("always")).toString();
    return wishes;
}
