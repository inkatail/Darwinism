#include "keyboard-layouts.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonObject>

KeyboardLayouts::KeyboardLayouts(QObject* parent) : QObject(parent)
{
    QFile list(QStringLiteral("/usr/share/X11/xkb/rules/evdev.lst"));
    if (list.open(QIODevice::ReadOnly))
    {
        codeByName = codesFrom(QString::fromUtf8(list.readAll()));
    }
    again.setInterval(2000);
    connect(&again, &QTimer::timeout, this, &KeyboardLayouts::refresh);
    connect(&compositor, &CompositorSocket::connected, this, &KeyboardLayouts::refresh);
    QTimer::singleShot(0, &compositor, &CompositorSocket::open);
}

QHash<QString, QString> KeyboardLayouts::codesFrom(const QString& list)
{
    // "  pl   Polish" under "! layout", "  dvorak   pl: Polish (Dvorak)"
    // under "! variant".
    QHash<QString, QString> codes;
    QString section;
    for (const QString& line : list.split(QLatin1Char('\n')))
    {
        const QString text = line.trimmed();
        if (text.startsWith(QLatin1Char('!')))
        {
            section = text.mid(1).trimmed();
            continue;
        }
        const QString first = text.section(QLatin1Char(' '), 0, 0);
        const QString rest = text.mid(first.size()).trimmed();
        if (section == QLatin1String("layout") && !rest.isEmpty())
        {
            codes.insert(rest, first);
        }
        else if (section == QLatin1String("variant") && rest.contains(QLatin1String(": ")))
        {
            codes.insert(rest.section(QLatin1String(": "), 1),
                         QStringLiteral("%1(%2)").arg(rest.section(QLatin1String(": "), 0, 0), first));
        }
    }
    return codes;
}

QStringList KeyboardLayouts::codes() const
{
    QStringList found;
    for (const QString& name : layoutNames)
    {
        found.append(codeByName.value(name));
    }
    return found;
}

void KeyboardLayouts::refresh()
{
    if (!compositor.isConnected())
    {
        if (!compositor.isConnecting())
        {
            compositor.open();
        }
        return;
    }
    compositor.request(QStringLiteral("wayfire/get-keyboard-state"), {}, [this](const QJsonObject& answer) {
        QStringList names;
        const QJsonArray layouts = answer.value(QStringLiteral("possible-layouts")).toArray();
        for (const QJsonValue& layout : layouts)
        {
            names.append(layout.toString());
        }
        const int index = answer.value(QStringLiteral("layout-index")).toInt();
        if (names.size() > 1)
        {
            again.start();
        }
        else
        {
            again.stop();
        }
        if (names != layoutNames || index != currentIndex)
        {
            layoutNames = names;
            currentIndex = index;
            emit changed();
        }
    });
}

void KeyboardLayouts::choose(int index)
{
    if (index < 0 || index >= layoutNames.size() || !compositor.isConnected())
    {
        return;
    }
    compositor.request(QStringLiteral("wayfire/set-keyboard-state"), {{QStringLiteral("layout-index"), index}},
                       [this](const QJsonObject&) { refresh(); });
}
