#pragma once

#include <QColor>
#include <QFont>
#include <QObject>
#include <QString>
#include <QStringList>

struct Profile {
    enum CursorShape { Block, Underline, Bar };
    enum ExitAction { CloseAlways, CloseIfClean, DontClose };

    QString name;
    QColor background, text, boldText, selection, cursor;
    QColor ansi[16];
    QString fontFamily;
    qreal fontPointSize = 10;
    bool antialias = true;
    bool boldFonts = true;
    bool brightBold = false;
    bool blinkCursor = false, blinkText = true;
    CursorShape cursorShape = Block;
    int columns = 80, rows = 24;
    // Rows kept; 0 is as many as the memory holds.
    int scrollback = 0;
    ExitAction onExit = DontClose;
    QString command;
    bool audibleBell = true, visualBell = false;
    // Off in Terminal; on here, as the keys of Linux shells expect it.
    bool optionAsMeta = true;
    bool ansiColors = true;
    // Control-V before each byte of a character beyond ASCII.
    bool escapeNonAscii = false;
    // The number pad sends its own codes while a program asks for them.
    bool keypadMode = false;
    bool deleteSendsControlH = false, pasteNewlinesAsReturns = true;
    bool scrollOnInput = true, setLocale = true;
    // The codec the program in the window speaks.
    QString encoding = QStringLiteral("UTF-8");
    QString termType = QStringLiteral("xterm-256color");
    bool titleProcess = true, titleShell = false, titleSize = true, titleTty = false, titleSettings = false;
    QString customTitle = QStringLiteral("Terminal");
    bool builtIn = false;

    QFont font() const;
    Profile resolved() const;
};

class Profiles : public QObject {
    Q_OBJECT
public:
    static Profiles &instance();

    QStringList names() const;
    Profile get(const QString &name) const;
    void set(const Profile &p);
    void remove(const QString &name);
    QString defaultName() const;
    void setDefaultName(const QString &name);
    QString startupName() const;
    void setStartupName(const QString &name);

    static QList<Profile> builtIns();

signals:
    void changed(const QString &name);

private:
    Profiles();
    void load();
    void loadThemeProfiles();
    QList<Profile> m_list;
    QString m_themeDefaultProfile;
};
