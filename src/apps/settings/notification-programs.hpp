// The programs the Notifications pane lists: those that say they send
// notifications, and those that have.

#pragma once

#include <QIcon>
#include <QList>
#include <QString>
#include <QVariantMap>

struct NotificationProgram
{
    // The desktop entry's name without ".desktop", in small letters, as the
    // shell keeps the user's choices (src/shell/NotificationPrograms.js).
    QString id;
    QString name;
    QIcon icon;
    // Its notifications quote what somebody wrote: mail and chat.
    bool quotes = false;
};

// What the user chose for one program ([notifications] programs), as the
// shell reads it.
struct NotificationWishes
{
    bool in_list = true;
    int most = 0;
    // "" (the program's own choice), "none", "banner" or "alert".
    QString style;
    bool badge = true;
    bool sound = true;
    bool lock_screen = true;
    QString preview;
};

QString plain_program_id(const QString& id);

// By name. `seen` is [notifications] seen, by id: { name, icon }.
QList<NotificationProgram> notification_programs(const QVariantMap& seen);

NotificationWishes notification_wishes(const QVariantMap& programs, const QString& id, int usual_most);
