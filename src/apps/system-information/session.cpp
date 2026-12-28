#include "session.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdio>

Session::Session()
{
    const QString path = qEnvironmentVariable("DESKTOP_SHELL_SETTINGS");
    QFile file(path);
    if (path.isEmpty() || !file.open(QIODevice::ReadOnly))
    {
        std::fprintf(stderr, "system-information: cannot read the desktop's settings from %s\n",
            qUtf8Printable(path));
        std::exit(1);
    }
    settings = QJsonDocument::fromJson(file.readAll()).object().toVariantMap();
}

QVariant Session::value(const QString& table, const QString& key) const
{
    return settings.value(QStringLiteral("config")).toMap().value(table).toMap().value(key);
}

QVariantMap Session::configTable(const QString& table) const
{
    return settings.value(QStringLiteral("config")).toMap().value(table).toMap();
}

QVariantMap Session::themeTable(const QString& table) const
{
    return settings.value(QStringLiteral("theme")).toMap().value(table).toMap();
}

QString Session::word(const char* key, const char* fallback) const
{
    const QVariantMap words = configTable(QStringLiteral("system_information")).value(QStringLiteral("words")).toMap();
    const QString said = words.value(QLatin1String(key)).toString();
    return said.isEmpty() ? QString::fromUtf8(fallback) : said;
}

QString Session::name() const
{
    const QString said = configTable(QStringLiteral("system_information")).value(QStringLiteral("name")).toString();
    return said.isEmpty() ? QStringLiteral("System Information") : said;
}

QString Session::fontFamily() const
{
    const QString chosen = value(QStringLiteral("fonts"), QStringLiteral("family")).toString().trimmed();
    if (!chosen.isEmpty())
    {
        return chosen;
    }
    return themeTable(QStringLiteral("fonts"))
        .value(QStringLiteral("interface"))
        .toMap()
        .value(QStringLiteral("family"))
        .toString()
        .trimmed();
}

int Session::fontSize() const
{
    const QVariantMap face = themeTable(QStringLiteral("fonts")).value(QStringLiteral("interface")).toMap();
    return face.value(QStringLiteral("size"), 13).toInt();
}

void Session::applyApplicationFont(QApplication& application) const
{
    // The user's chosen font or the theme's interface face, as in the shell.
    const QString family = fontFamily();
    if (family.isEmpty())
    {
        return;
    }
    QFont font(family);
    font.setPixelSize(fontSize());
    // Lucida Grande's metrics want no aggressive Linux hinting, the same
    // preference the desktop's other Aqua programs set on their faces.
    font.setHintingPreference(QFont::PreferNoHinting);
    application.setFont(font);
}

QVariantMap Session::extensions() const
{
    return settings.value(QStringLiteral("extensions")).toMap();
}

QString Session::themeDirectory() const
{
    return settings.value(QStringLiteral("theme_directory")).toString();
}

QString Session::iconName() const
{
    const QString said = configTable(QStringLiteral("system_information")).value(QStringLiteral("icon")).toString();
    return said.isEmpty() ? QStringLiteral("com.apple.SystemProfiler") : said;
}

QString Session::iconTheme() const
{
    const QString chosen = value(QStringLiteral("icons"), QStringLiteral("programs")).toString().trimmed();
    if (!chosen.isEmpty())
    {
        return chosen;
    }
    return themeTable(QStringLiteral("icons")).value(QStringLiteral("theme")).toString().trimmed();
}
