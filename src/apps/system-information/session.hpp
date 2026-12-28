// The desktop's settings, as this program reads them.
//
// The session's JSON file (DESKTOP_SHELL_SETTINGS, written by
// src/session/make_shell_config.py) holds the config with the user's changes
// and the theme. Nothing here writes: System Information only reads what the
// desktop already decided, its words and the theme's face among them.

#pragma once

#include <QString>
#include <QVariant>
#include <QVariantMap>

class QApplication;

class Session
{
  public:
    // Ends the program with a message if there is no settings file.
    Session();

    QVariant value(const QString& table, const QString& key) const;
    QVariantMap configTable(const QString& table) const;
    QVariantMap themeTable(const QString& table) const;

    // A word of this program's own ([system_information.words]), else the one
    // given. The fallback is English, as the config's own words are.
    QString word(const char* key, const char* fallback) const;
    // The program's name, for the window's title and the desktop entry.
    QString name() const;

    // The theme's interface face and size, or the user's own choice of them.
    QString fontFamily() const;
    int fontSize() const;
    // Sets the application's font from that face and size, with the no-hinting
    // preference every Aqua program here keeps for Lucida Grande's metrics.
    // Does nothing when the session names no face (the plain fallback keeps
    // the system's own font).
    void applyApplicationFont(QApplication& application) const;
    // The icon theme the desktop uses, as [icons] or the theme names it.
    QString iconTheme() const;
    // The desktop's extensions, by name: each { directory, manifest, looks,
    // settings }, as the session found them.
    QVariantMap extensions() const;
    // The directory the active theme was installed into, so app-local artwork
    // the theme carries (images/…) can be loaded from it. Empty when the
    // session names none.
    QString themeDirectory() const;
    // The picture this program is known by ([system_information] icon), which
    // the sea-lion desktop names after the original's own.
    QString iconName() const;

  private:
    QVariantMap settings;
};
