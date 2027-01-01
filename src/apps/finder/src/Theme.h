#pragma once

#include <QColor>
#include <QFont>
#include <QIcon>
#include <QObject>
#include <QString>

class QProcess;

struct FinderColors {
    bool dark = false;
    bool snowLeopard = false;
    bool mojave = false;

    QColor windowHairline;
    QColor contentBase;

    QColor toolbarTop, toolbarBottom, toolbarHighlight, toolbarLine;
    QColor toolbarMid;
    // Half and three quarters down an active bar, instead of toolbarMid.
    QColor toolbarUpper, toolbarLower;
    QColor toolbarTopInactive, toolbarBottomInactive, toolbarLineInactive;
    QColor titleText, titleTextInactive;
    // At the lower edge of the letters, where the design shades them.
    QColor titleTextBottom, titleTextInactiveBottom;

    QColor btnBorderTop, btnBorderBottom, btnTop, btnBottom, btnUnderHighlight, btnDivider;
    QColor btnPressedTop, btnPressedBottom, btnPressedBorder, btnPressedShade;
    QColor glyph, glyphEmboss, glyphOn, glyphOnEmboss, glyphFullscreen;

    QColor fieldBorderTop, fieldBorderBottom, fieldFill, fieldShade, fieldText, fieldIcon;
    QColor focusRing;

    QColor tabTop, tabBottom, tabShade, tabLine, tabText, tabTextActive, tabActiveBottom;

    QColor sidebarTop, sidebarBottom, sidebarHeader, sidebarText, sidebarIcon, sidebarEmboss, sidebarBorder;
    QColor selTop, selBottom, selLineTop, selLineBottom;
    // The row under the top line, where the design has one.
    QColor selHigh, selInactiveHigh;
    QColor selInactiveTop, selInactiveBottom, selInactiveLineTop, selInactiveLineBottom;
    QColor sidebarSelText;

    QColor listBase, listAlt, listText, listSecondary, listSel, listSelInactive, listSelText, listSelTextInactive;
    QColor textSel, textSelText;
    QColor headerBg, headerText, headerSep, headerLine;
    QColor headerBgBottom;
    QColor disclosure, columnLine;
    QColor iconSelBg, labelSel, labelSelInactive;

    QColor pathBg, pathLine, pathText, pathArrow;
    QColor statusTop, statusBottom, statusLine, statusHighlight, statusText;
    QColor statusTopInactive, statusBottomInactive;
    QColor scopeTop, scopeBottom, scopeLine, scopeText;

    QColor scrollTrack, scrollTrackLine, scrollThumb;

    QColor coverTop, coverBottom, coverText;
};

class Theme : public QObject {
    Q_OBJECT
public:
    enum Mode { Auto, Light, Dark };

    static Theme &instance();
    static const FinderColors &c() { return instance().m_colors; }
    static bool dark() { return instance().m_colors.dark; }
    static bool snowLeopard() { return instance().m_colors.snowLeopard; }
    static bool mountainLion();
    static bool mojave() { return instance().m_colors.mojave; }
    // Design 1 is shared by Mavericks and Mountain Lion; mountainLion()
    // supplies the distinction. Unknown future designs must not silently get
    // the strict Mavericks menu.
    static bool mavericks() { return design() == 1 && !mountainLion() && !snowLeopard() && !mojave(); }
    static bool plain();
    // Scroll bars that only show under the pointer.
    static bool transientScrollBars();
    // One of the Go menu's 16 pt pictures; null if the theme has none.
    static QIcon menuPicture(const QString &name);
    // The file the shell writes what it shows now to.
    static QString shellSettingsPath();
    static QString themeDirectory();
    static QString assetPath(const QString &relative);
    static QString appDisplayName(const QString &appId, const QString &plainFallback);
    static int design() { return instance().m_design; }
    static QFont font(qreal px, bool bold = false);
    static QString styleSheet();
    static QString menuStyleSheet();
    static QString menuBarStyleSheet(bool roundedTop);
    static void setTranslucentMenus(bool on);
    static int sidebarIconSize() { return instance().m_sidebarIconSize; }
    static int listTextPx();
    static void setListTextPx(int px);
    static int rowHeight() { return qMax(18, listTextPx() + 6); }
    static bool isActive(const QWidget *w);
    static bool startSystemMove(QWidget *w);

    Mode mode() const { return m_mode; }
    void setMode(Mode m, bool persist = true);
    void reevaluate();

signals:
    void changed();
    // The user changed something about the desktop, a look or not.
    void choicesChanged();

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    Theme();
    bool systemPrefersDark() const;
    void startWatching();
    void readGSettings();
    void apply(bool dark, bool force = false);
    bool refreshFont();
    void watchDesign();
    int m_design = 1;
    int m_sidebarIconSize = 18;
    QString m_look;
    QString m_sfFamily;

    Mode m_mode = Auto;
    FinderColors m_colors;
    QString m_family;
    QString m_colorScheme;
    QString m_gtkTheme;
    QProcess *m_monitor = nullptr;
    bool m_applying = false;
};
