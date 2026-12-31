#include "settings-window.hpp"

#include "dock-menu.hpp"

#include <QAbstractSpinBox>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLineEdit>
#include <QDir>
#include <QEvent>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QStackedWidget>
#include <QStyle>
#include <QPropertyAnimation>
#include <QProxyStyle>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QTimer>
#include <QTabWidget>
#include <QTextEdit>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWindow>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "accessibility-pane.hpp"
#include "bluetooth-pane.hpp"
#include "choices.hpp"
#include "datetime-pane.hpp"
#include "desktop-pane.hpp"
#include "desktops-pane.hpp"
#include "defaults-pane.hpp"
#include "dock-pane.hpp"
#include "input-sources-pane.hpp"
#include "keyboard-pane.hpp"
#include "locale-pane.hpp"
#include "search-results.hpp"
#include "security-pane.hpp"
#include "settings-toolbar.hpp"
#include "sharing-pane.hpp"
#include "sound-pane.hpp"
#include "spotlight-pane.hpp"
#include "startup-pane.hpp"
#include "notifications-pane.hpp"
#include "display-pane.hpp"
#include "energy-pane.hpp"
#include "overview.hpp"
#include "page-motion.hpp"
#include "pane-parts.hpp"
#include "pane-resets.hpp"
#include "extensions-pane.hpp"
#include "general-pane.hpp"
#include "theme-pane.hpp"
#include "icons-pane.hpp"
#include "mouse-pane.hpp"
#include "network-pane.hpp"
#include "printers-pane.hpp"
#include "trackpad-pane.hpp"
#include "toolkits-pane.hpp"
#include "update-pane.hpp"
#include "users-pane.hpp"
#include "windows-pane.hpp"

#include "../about/panel.hpp"
#ifdef HAVE_WAYLAND_TOPLEVELS
#include "../darwin-apps/aqua/src/WaylandToplevels.h"
#endif

// A small magnifying glass in one colour, for the search field: icon themes'
// own are often large and coloured.
static QIcon magnifyingGlass(const QColor& colour)
{
    const int side = 16;
    QIcon icon;
    // At single and double density, so it stays sharp on either.
    for (const int scale : {1, 2})
    {
        QPixmap glass(side * scale, side * scale);
        glass.setDevicePixelRatio(scale);
        glass.fill(Qt::transparent);
        QPainter painter(&glass);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(colour, 1.5, Qt::SolidLine, Qt::RoundCap));
        // The lens, upper left, and the handle down to the lower right.
        painter.drawEllipse(QRectF(3.5, 3.5, 7, 7));
        painter.drawLine(QPointF(9.5, 9.5), QPointF(12.5, 12.5));
        painter.end();
        icon.addPixmap(glass);
    }
    return icon;
}

// OS X keeps 2 points between a window's title bar and the controls of its
// tool bar, and the room they leave below them is the theme's. The toolkit's
// style keeps room of its own around every item of a bar, which would set the
// controls lower than that; the Settings window's bar takes none of it and
// asks for the theme's room itself.
class SettingsToolBarStyle : public QProxyStyle
{
  public:
    explicit SettingsToolBarStyle(QStyle* base) : QProxyStyle(base) {}

    int pixelMetric(PixelMetric metric, const QStyleOption* option = nullptr,
        const QWidget* widget = nullptr) const override
    {
        if (metric == PM_ToolBarItemMargin || metric == PM_ToolBarFrameWidth)
        {
            return 0;
        }
        return QProxyStyle::pixelMetric(metric, option, widget);
    }
};

class TrafficLightsWidget : public QWidget
{
  public:
    TrafficLightsWidget(const QString& imagesDir, QWidget* window)
        : QWidget(window)
        , m_imagesDir(imagesDir)
        , m_window(window)
    {
        setFixedSize(62, 28);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover);
        if (m_window)
            m_window->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_window && event->type() == QEvent::ActivationChange)
            update();
        return QWidget::eventFilter(watched, event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const bool active = m_window && m_window->isActiveWindow();
        const int d = 16;
        const int y = (height() - d) / 2;
        const int xs[3] = {10, 30, 50};
        const char* names[3] = {"close", "minimize", "maximize"};
        const QColor fills[3] = {QColor(255, 95, 86), QColor(255, 189, 46), QColor(120, 120, 125)};
        const QColor inactiveFill = m_window && m_window->palette().window().color().lightness() < 128
            ? QColor(78, 78, 82)
            : QColor(200, 200, 204);
        const bool hiDpi = devicePixelRatioF() > 1.25;
        for (int i = 0; i < 3; ++i)
        {
            const QRect r(xs[i] - d / 2, y, d, d);
            QString state = QStringLiteral("normal");
            if (i == 2)
                state = QStringLiteral("disabled");
            else if (!active)
                state = QStringLiteral("inactive");
            else if (m_pressed == i)
                state = QStringLiteral("pressed");
            else if (m_hovered)
                state = QStringLiteral("hover");

            const QString hiPath = QStringLiteral("%1/%2-%3@2x.png").arg(m_imagesDir, QLatin1String(names[i]), state);
            const QString loPath = QStringLiteral("%1/%2-%3.png").arg(m_imagesDir, QLatin1String(names[i]), state);
            if (hiDpi && QFile::exists(hiPath))
            {
                QPixmap pm(hiPath);
                if (!pm.isNull())
                {
                    pm.setDevicePixelRatio(2.0);
                    p.drawPixmap(r, pm);
                    continue;
                }
            }
            if (QFile::exists(loPath))
            {
                QPixmap pm(loPath);
                if (!pm.isNull())
                {
                    p.drawPixmap(r, pm);
                    continue;
                }
            }
            p.setPen(Qt::NoPen);
            p.setBrush((!active || i == 2) ? inactiveFill : fills[i]);
            p.drawEllipse(r.adjusted(2, 2, -2, -2));
        }
    }

    int hit(const QPoint& pt) const
    {
        const int xs[3] = {10, 30, 50};
        const int cy = height() / 2;
        for (int i = 0; i < 2; ++i)
            if (QRect(xs[i] - 8, cy - 8, 16, 16).contains(pt))
                return i;
        return -1;
    }

    void enterEvent(QEnterEvent*) override
    {
        m_hovered = true;
        update();
    }

    void leaveEvent(QEvent*) override
    {
        m_hovered = false;
        m_pressed = -1;
        update();
    }

    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton)
        {
            m_pressed = hit(e->pos());
            update();
            if (m_pressed >= 0)
                return;
        }
        QWidget::mousePressEvent(e);
    }

    void mouseReleaseEvent(QMouseEvent* e) override
    {
        const int idx = m_pressed;
        m_pressed = -1;
        update();
        if (e->button() == Qt::LeftButton && idx >= 0 && hit(e->pos()) == idx && m_window)
        {
            if (idx == 0)
                m_window->close();
            else if (idx == 1)
                m_window->showMinimized();
            return;
        }
        QWidget::mouseReleaseEvent(e);
    }

  private:
    QString m_imagesDir;
    QWidget* m_window;
    bool m_hovered = false;
    int m_pressed = -1;
};

static QIcon navArrowIcon(bool forward, bool seaLion, const QColor& active, const QColor& disabled)
{
    const int side = 16;
    QIcon icon;
    auto render = [&](const QColor& colour, QIcon::Mode mode) {
        for (const int scale : {1, 2})
        {
            QPixmap pm(side * scale, side * scale);
            pm.setDevicePixelRatio(scale);
            pm.fill(Qt::transparent);
            QPainter painter(&pm);
            painter.setRenderHint(QPainter::Antialiasing);
            if (seaLion)
            {
                painter.setPen(Qt::NoPen);
                painter.setBrush(colour);
                const QPolygonF poly = forward
                    ? QPolygonF({QPointF(11.5, 8.0), QPointF(5.0, 3.5), QPointF(5.0, 12.5)})
                    : QPolygonF({QPointF(4.5, 8.0), QPointF(11.0, 3.5), QPointF(11.0, 12.5)});
                painter.drawPolygon(poly);
            }
            else
            {
                painter.setPen(QPen(colour, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                const QPolygonF poly = forward
                    ? QPolygonF({QPointF(5.5, 2.8), QPointF(10.8, 8.0), QPointF(5.5, 13.2)})
                    : QPolygonF({QPointF(10.5, 2.8), QPointF(5.2, 8.0), QPointF(10.5, 13.2)});
                painter.drawPolyline(poly);
            }
            painter.end();
            icon.addPixmap(pm, mode);
        }
    };
    render(active, QIcon::Normal);
    render(disabled, QIcon::Disabled);
    return icon;
}

static QIcon showAllGridIcon(const QColor& colour)
{
    QIcon icon;
    for (const int scale : {1, 2})
    {
        QPixmap pm(16 * scale, 14 * scale);
        pm.setDevicePixelRatio(scale);
        pm.fill(Qt::transparent);
        QPainter painter(&pm);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(colour);
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 4; ++c)
                painter.drawRoundedRect(QRectF(1.5 + c * 3.5, 2.0 + r * 3.8, 2.2, 2.2), 0.5, 0.5);
        painter.end();
        icon.addPixmap(pm);
    }
    return icon;
}

// Each known pane's theme icon, and the title used when the config gives none.
struct KnownPane
{
    const char* name;
    const char* icon;
    const char* title;
    // Other words people search for, space-separated; the config's
    // [settings.words] NAME_keywords replaces them.
    const char* keywords;
};
static const KnownPane known_panes[] = {
    {"notifications", "preferences-desktop-notification", "Notifications",
        "notification center alerts banners do not disturb badges sounds lock screen sort"},
    {"dock", "preferences-dock", "Dock & Menu Bar",
        "taskbar launcher magnification hide autohide size menu bar clock time 24 hour status icons"},
    {"icons", "applications-other", "App Icons & Names", "application program icon picture change name rename"},
    {"general", "preferences-desktop-theme", "General",
        "appearance blue graphite highlight color sidebar scroll bars recent items font smoothing"},
    {"theme", "preferences-desktop-theme", "Theme",
        "look appearance dark light colours colors style night day schedule"},
    {"desktop", "preferences-desktop-wallpaper", "Desktop", "wallpaper background picture image name icons files"},
    {"sound", "preferences-desktop-sound", "Sound",
        "volume audio speaker headphones microphone input output alert beep"},
    {"trackpad", "input-touchpad", "Touchpad", "touchpad tap click scroll natural gestures"},
    {"mouse", "input-mouse", "Mouse", "pointer cursor speed acceleration scroll wheel left handed button"},
    {"energy", "preferences-system-power-management", "Energy",
        "power battery sleep suspend screen off lock lid saver"},
    {"display", "preferences-desktop-display", "Display",
        "screen monitor resolution refresh rate scale size brightness arrange"},
    {"desktops", "preferences-desktop-virtual", "Desktops", "workspaces spaces virtual mission control"},
    {"windows", "preferences-system-windows", "Windows", "snap tile title bar buttons double click drag move resize"},
    {"extensions", "preferences-plugin", "Extensions", "plugins add-ons addons"},
    {"toolkits", "preferences-system", "App Style", "gtk qt kde programs apps look theme icons icon theme"},
    {"network", "preferences-system-network", "Network",
        "wifi wi-fi wlan wireless internet ethernet cable lan ip router password"},
    {"bluetooth", "preferences-system-bluetooth", "Bluetooth", "pair headphones keyboard mouse speaker devices"},
    {"printers", "preferences-devices-printer", "Printers & Scanners",
        "printer print scanner scan queue cups pdf default add remove"},
    {"keyboard", "input-keyboard", "Keyboard", "shortcuts keys hotkeys layout language input sources typing repeat"},
    {"defaults", "applications-other", "Default Apps", "default programs browser mail open with"},
    {"startup", "preferences-system-startup", "Startup", "login autostart start programs items"},
    {"locale", "preferences-desktop-locale", "Language & Region", "language region locale celsius fahrenheit week"},
    {"security", "preferences-system-privacy", "Security & Privacy",
        "security privacy password lock firewall ufw fingerprint biometric sddm sudo polkit"},
    {"spotlight", "preferences-system-search", "Spotlight", "spotlight search categories exclude privacy"},
    {"update", "system-software-update", "Software Update", "software update packages pacman system"},
    {"sharing", "preferences-system-sharing", "Sharing", "sharing hostname ssh samba remote login"},
    {"users", "preferences-system-users", "Users & Groups", "users groups account password picture avatar"},
    {"datetime", "preferences-system-time", "Date & Time", "date time clock timezone ntp 24 hour"},
    {"accessibility", "preferences-desktop-accessibility", "Accessibility", "accessibility transparency cursor shake"},
};

// The names of the panes the config wants, in its groups.
static QList<QStringList> paneGroups(const QVariantMap& wishes)
{
    // [settings] groups, else one group of [settings] panes, else all known.
    QList<QStringList> wanted_groups;
    for (const QVariant& group : wishes.value(QStringLiteral("groups")).toList())
    {
        wanted_groups.append(group.toStringList());
    }
    if (wanted_groups.isEmpty())
    {
        QStringList wanted = wishes.value(QStringLiteral("panes")).toStringList();
        if (wanted.isEmpty())
        {
            for (const KnownPane& pane : known_panes)
            {
                wanted << QLatin1String(pane.name);
            }
        }
        wanted_groups.append(wanted);
    }

    auto ensurePane = [&wanted_groups](const QString& paneName, const QString& afterPane) {
        for (const QStringList& group : wanted_groups)
            if (group.contains(paneName))
                return;
        for (QStringList& group : wanted_groups)
        {
            const qsizetype pos = group.indexOf(afterPane);
            if (pos >= 0)
            {
                group.insert(pos + 1, paneName);
                return;
            }
        }
        if (!wanted_groups.isEmpty())
            wanted_groups.first().append(paneName);
    };
    ensurePane(QStringLiteral("notifications"), QStringLiteral("dock"));
    ensurePane(QStringLiteral("printers"), QStringLiteral("bluetooth"));
    ensurePane(QStringLiteral("locale"), QStringLiteral("desktops"));
    ensurePane(QStringLiteral("security"), QStringLiteral("locale"));
    ensurePane(QStringLiteral("spotlight"), QStringLiteral("security"));
    ensurePane(QStringLiteral("update"), QStringLiteral("network"));
    ensurePane(QStringLiteral("sharing"), QStringLiteral("extensions"));
    ensurePane(QStringLiteral("users"), QStringLiteral("startup"));
    ensurePane(QStringLiteral("datetime"), QStringLiteral("users"));
    ensurePane(QStringLiteral("accessibility"), QStringLiteral("datetime"));
    return wanted_groups;
}

// Null for a pane this program does not have.
static const KnownPane* knownPane(const QString& name)
{
    for (const KnownPane& pane : known_panes)
    {
        if (name == QLatin1String(pane.name))
        {
            return &pane;
        }
    }
    return nullptr;
}

// A pane's title on one line; the overview may break it in two.
static QString paneTitle(const KnownPane& pane, const QVariantMap& words)
{
    const QString key = QLatin1String(pane.name) + QStringLiteral("_title");
    return words.value(key, QLatin1String(pane.title)).toString().replace(QLatin1Char('\n'), QLatin1Char(' '));
}

static QStringList hiddenPanes(const Choices& choices)
{
    return choices.value(QStringLiteral("settings"), QStringLiteral("hidden_panes")).toStringList();
}

QString SettingsWindow::paneIcon(const QString& name)
{
    const KnownPane* pane = knownPane(name);
    return pane != nullptr ? QString::fromLatin1(pane->icon) : QString();
}

QList<QPair<QString, QString>> SettingsWindow::shownPanes(const Choices& choices)
{
    const QVariantMap wishes = choices.configTable(QStringLiteral("settings"));
    const QVariantMap words = wishes.value(QStringLiteral("words")).toMap();
    const QStringList hidden = hiddenPanes(choices);
    QList<QPair<QString, QString>> panes;
    for (const QStringList& group : paneGroups(wishes))
    {
        for (const QString& name : group)
        {
            const KnownPane* pane = knownPane(name);
            if (pane != nullptr && !hidden.contains(name))
            {
                panes.append({name, paneTitle(*pane, words)});
            }
        }
    }
    std::sort(panes.begin(), panes.end(), [](const auto& first, const auto& second) {
        return first.second.localeAwareCompare(second.second) < 0;
    });
    return panes;
}

SettingsWindow::SettingsWindow(Choices& choices) : choices(choices)
{
    const QVariantMap wishes = choices.configTable(QStringLiteral("settings"));
    words = wishes.value(QStringLiteral("words")).toMap();
    const QVariantMap search_terms = wishes.value(QStringLiteral("search_terms")).toMap();
    program_name = wishes.value(QStringLiteral("name"), QStringLiteral("Settings")).toString();

    page_motion = choices.themeTable(QStringLiteral("animation")).value(QStringLiteral("settings_page")).toMap();
    resizing = new QVariantAnimation(this);
    resizing->setEasingCurve(page_curve(page_motion));
    connect(resizing, &QVariantAnimation::valueChanged, this,
        [this](const QVariant& height) { setFixedHeight(height.toInt()); });

    const bool seaLion = choices.runningDesktop().startsWith(QLatin1String("sea-lion"))
        || choices.themeDirectory().section(QLatin1Char('/'), -1).startsWith(QLatin1String("sea-lion"));
    // A theme that draws the toolbar's own controls ([settings.toolbar]).
    const settings_toolbar::Looks toolbar_looks = settings_toolbar::looks_from(
        choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("toolbar")).toMap(),
        choices.themeDirectory());
    const bool theme_toolbar = toolbar_looks.present;
    if (!seaLion)
    {
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setContentsMargins(1, 0, 1, 1);
    }

    auto* tool_bar = addToolBar(QStringLiteral("navigation"));
    tool_bar->setMovable(false);
    tool_bar->setContextMenuPolicy(Qt::PreventContextMenu);
    if (!seaLion)
    {
        tool_bar->setFixedHeight(38);
        tool_bar->setObjectName(QStringLiteral("unifiedToolbar"));
        tool_bar->setStyleSheet(QStringLiteral("QToolBar { background: transparent; border: none; }"));
        tool_bar->installEventFilter(this);
    }
    else if (theme_toolbar && toolbar_looks.height > 0)
    {
        // The bar's height under the title bar, as the theme measured it.
        tool_bar->setFixedHeight(toolbar_looks.height);
        // The style's room around a bar's items is not OS X's: the theme says
        // where the controls go.
        tool_bar->setStyle(new SettingsToolBarStyle(tool_bar->style()));
    }

    // Room between the window's sides and the controls at its ends, as on a
    // Mac. The theme measures it from the window's edge, and the style keeps a
    // little room of its own around the bar's items, so only the rest is ours
    // to add.
    const int style_room_px = theme_toolbar ? tool_bar->style()->pixelMetric(QStyle::PM_ToolBarItemMargin) +
            tool_bar->style()->pixelMetric(QStyle::PM_ToolBarFrameWidth)
                                           : 0;
    const int end_room_px = qMax(0, (theme_toolbar ? toolbar_looks.margin : 6) - style_room_px);

    // OS X draws a window's toolbar controls at the top of the bar, not in the
    // middle of it, so the theme's own controls go in a bar of their own: the
    // style's room around an item is its own, and the room the controls leave
    // below them is the theme's.
    QWidget* control_bar = nullptr;
    QHBoxLayout* control_layout = nullptr;
    if (theme_toolbar)
    {
        control_bar = new QWidget;
        control_bar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        control_layout = new QHBoxLayout(control_bar);
        control_layout->setSpacing(0);
        const int tallest_px = qMax(toolbar_looks.back_forward_size.height(),
            qMax(toolbar_looks.show_all_size.height(), toolbar_looks.search_field_size.height()));
        const int bar_px = qMax(tallest_px, toolbar_looks.height);
        control_bar->setFixedHeight(bar_px);
        // The controls sit `controls_top` under the bar's top, as OS X draws
        // them, and the room they leave below them fills the rest.
        const int top_px = qBound(0, toolbar_looks.controls_top, bar_px - tallest_px);
        control_layout->setContentsMargins(0, top_px, 0, bar_px - top_px - tallest_px);
        tool_bar->addWidget(control_bar);
    }
    // Where a control goes: the bar of its own, or the toolbar itself.
    const auto place = [tool_bar, control_layout](QWidget* widget) {
        if (control_layout)
        {
            control_layout->addWidget(widget);
        }
        else
        {
            tool_bar->addWidget(widget);
        }
    };

    const auto add_end_room = [place, end_room_px]() {
        auto* room = new QWidget;
        room->setFixedWidth(end_room_px);
        place(room);
    };
    add_end_room();

    const bool dark = palette().window().color().lightness() < 128;
    if (!seaLion)
    {
        place(new TrafficLightsWidget(choices.themeDirectory() + QStringLiteral("/images"), this));
        auto* gapLights = new QWidget;
        gapLights->setFixedWidth(6);
        place(gapLights);
    }

    if (theme_toolbar)
    {
        // One capsule with a line between its halves, as OS X's toolbars
        // have them, from the theme's own pictures of ProKit's.
        auto* pair = new settings_toolbar::HistoryPair(toolbar_looks);
        pair->setWords(words.value(QStringLiteral("menu_back"), QStringLiteral("Back")).toString(),
            words.value(QStringLiteral("menu_forward"), QStringLiteral("Forward")).toString());
        pair->backChosen = [this]() { stepInHistory(-1); };
        pair->forwardChosen = [this]() { stepInHistory(1); };
        history_pair = pair;
        place(pair);
    }
    else
    {
        back_button = new QToolButton;
        forward_button = new QToolButton;
        const QColor navActive = back_button->palette().color(QPalette::ButtonText);
        const QColor navDisabled = back_button->palette().color(QPalette::Disabled, QPalette::ButtonText);
        back_button->setIcon(navArrowIcon(false, seaLion, navActive, navDisabled));
        forward_button->setIcon(navArrowIcon(true, seaLion, navActive, navDisabled));
        back_button->setIconSize(QSize(16, 16));
        forward_button->setIconSize(QSize(16, 16));
        connect(back_button, &QToolButton::clicked, this, [this]() { stepInHistory(-1); });
        connect(forward_button, &QToolButton::clicked, this, [this]() { stepInHistory(1); });
        if (!seaLion)
        {
            // tool-button.png carries transparent outer padding (2px dark, 1px light),
            // so position Back and Forward directly with the exact overlap that leaves
            // a 1px visual hairline gap between the two painted button edges.
            const int edgePad = dark ? 2 : 1;
            const int overlap = 2 * edgePad - 1;
            const QSize btnSize = back_button->sizeHint().expandedTo(forward_button->sizeHint());
            auto* nav_pair = new QWidget;
            back_button->setParent(nav_pair);
            forward_button->setParent(nav_pair);
            back_button->setGeometry(0, 0, btnSize.width(), btnSize.height());
            forward_button->setGeometry(btnSize.width() - overlap, 0, btnSize.width(), btnSize.height());
            nav_pair->setFixedSize(btnSize.width() * 2 - overlap, btnSize.height());
            place(nav_pair);
        }
        else
        {
            // Pre-Yosemite Sea-Lion / Mavericks uses a single joined segmented control
            // with a shared 1px vertical divider between Back and Forward.
            auto* nav_pair = new QWidget;
            nav_pair->setObjectName(QStringLiteral("seaLionNavPair"));
            auto* nav_layout = new QHBoxLayout(nav_pair);
            nav_layout->setContentsMargins(0, 0, 0, 0);
            nav_layout->setSpacing(0);
            const QString base = dark
                ? QStringLiteral(
                    "QToolButton { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #555558, stop:1 #3a3a3d);"
                    " border: 1px solid #232325; margin: 0; padding: 0; }"
                    "QToolButton:pressed { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #2d2d30, stop:1 #444447); }")
                : QStringLiteral(
                    "QToolButton { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #f9f9f9, stop:1 #d7d7d7);"
                    " border: 1px solid #969696; margin: 0; padding: 0; }"
                    "QToolButton:pressed { background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #b9b9b9, stop:1 #d8d8d8); }");
            const QString divider = dark ? QStringLiteral("#2a2a2d") : QStringLiteral("#a8a8a8");
            back_button->setFixedSize(27, 22);
            forward_button->setFixedSize(27, 22);
            back_button->setStyleSheet(base + QStringLiteral(
                "QToolButton { border-top-left-radius: 4px; border-bottom-left-radius: 4px;"
                " border-top-right-radius: 0px; border-bottom-right-radius: 0px; border-right: 1px solid %1; }").arg(divider));
            forward_button->setStyleSheet(base + QStringLiteral(
                "QToolButton { border-top-left-radius: 0px; border-bottom-left-radius: 0px;"
                " border-top-right-radius: 4px; border-bottom-right-radius: 4px; border-left: none; }"));
            nav_layout->addWidget(back_button);
            nav_layout->addWidget(forward_button);
            nav_pair->setFixedSize(54, 22);
            place(nav_pair);
        }
    }

    // A gap between the pair and "Show All", so that a style which joins
    // neighbouring tool buttons into one control joins only the pair.
    const int gap_between_buttons_px = theme_toolbar ? toolbar_looks.gap : 8;
    auto* gap = new QWidget;
    gap->setFixedWidth(gap_between_buttons_px);
    place(gap);

    // A tool button: themes draw tool bar buttons differently
    // (`[controls.tool_button]`).
    const QString showAllLabel = words.value(QStringLiteral("show_all"), QStringLiteral("Show All")).toString();
    if (theme_toolbar)
    {
        // One segment of the same capsule with the words in it, as Mavericks
        // draws Show All; greyed while all the panes are shown.
        auto* show_all = new settings_toolbar::ShowAllButton(toolbar_looks);
        show_all->setText(showAllLabel);
        show_all->setToolTip(showAllLabel);
        connect(show_all, &QAbstractButton::clicked, this, &SettingsWindow::showAllOrDone);
        show_all_button = show_all;
        place(show_all);
    }
    else
    {
        auto* show_all = new QToolButton;
        if (seaLion)
        {
            show_all->setText(showAllLabel);
        }
        else
        {
            show_all->setIcon(showAllGridIcon(show_all->palette().color(QPalette::ButtonText)));
            show_all->setIconSize(QSize(16, 14));
            show_all->setToolTip(showAllLabel);
            show_all->setAccessibleName(showAllLabel);
            show_all->setFixedSize(34, 22);
        }
        show_all->setAutoRaise(false);
        show_all->setFocusPolicy(Qt::TabFocus);
        connect(show_all, &QToolButton::clicked, this, &SettingsWindow::showAllOrDone);
        show_all_button = show_all;
        place(show_all);
    }

    auto* spring = new QWidget;
    spring->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    place(spring);

    // Search field in the tool bar: capsule pill in Sea Lion/Mavericks, rounded rect in Mojave.
    if (theme_toolbar)
    {
        // The theme's own picture of ProKit's toolbar field, with its
        // magnifier at the field's left end.
        auto* field = new settings_toolbar::SearchField(toolbar_looks);
        field->setSearchWord(words.value(QStringLiteral("search"), QStringLiteral("Search")).toString());
        field->setFixedSize(toolbar_looks.search_field_size);
        search = field;
        place(search);
        add_end_room();
    }
    else
    {
        search = new QLineEdit;
        search->setPlaceholderText(words.value(QStringLiteral("search"), QStringLiteral("Search")).toString());
        search->setClearButtonEnabled(true);
        const QColor phColor = seaLion
            ? QColor(125, 125, 130)
            : (dark ? QColor(154, 154, 158) : QColor(115, 115, 120));
        QPalette sp = search->palette();
        sp.setColor(QPalette::PlaceholderText, phColor);
        search->setPalette(sp);
        search->addAction(magnifyingGlass(phColor), QLineEdit::LeadingPosition);
        const int search_width = 164;
        const int search_height = 22;
        search->setFixedSize(search_width, search_height);
        if (seaLion)
        {
            search->setStyleSheet(QStringLiteral(
                "QLineEdit { background: #ffffff; border: 1px solid #9a9a9e;"
                " border-top-color: #7c7c80; border-radius: 11px; padding: 0 4px; }"
                "QLineEdit:focus { border-color: #4a90d9; }"));
        }
        else
        {
            search->setStyleSheet(QStringLiteral(
                "QLineEdit { background: %1; border: 1px solid %2;"
                " border-radius: 5px; padding: 0 4px; }"
                "QLineEdit:focus { border-color: palette(highlight); }")
                    .arg(dark ? QStringLiteral("#262628") : QStringLiteral("#ffffff"),
                         dark ? QStringLiteral("#48484a") : QStringLiteral("#c2c2c6")));
        }
        place(search);
        add_end_room();
    }

    pages = new QStackedWidget;
    setCentralWidget(pages);

    const QList<QStringList> wanted_groups = paneGroups(wishes);
    QList<QList<Overview::Entry>> groups;
    pages->addWidget(new QWidget);
    for (const QStringList& wanted : wanted_groups)
    {
        QList<Overview::Entry> group;
        for (const QString& name : wanted)
        {
            QWidget* pane = makePane(name);
            if (pane == nullptr)
            {
                std::fprintf(stderr,
                    "darwinism-settings: the config asks for a pane \"%s\", "
                    "which this program does not have; known: general, theme, desktop, dock, icons, sound, trackpad, mouse, "
                    "energy, "
                    "display, desktops, windows, toolkits, extensions, network, bluetooth, printers, keyboard, defaults\n",
                    qPrintable(name));
                continue;
            }

            // As OS X draws a pane's forms: menus and fields as wide as the
            // form, not as wide as their longest choice.
            widen_fields(pane);

            const KnownPane* known = knownPane(name);
            const QString title = words.value(name + QStringLiteral("_title"), QLatin1String(known->title)).toString();

            auto* page = new QWidget;
            auto* page_rows = new QVBoxLayout(page);
            // These panes' layouts are the whole page's, margins included.
            const bool whole_page = name == QLatin1String("general") || name == QLatin1String("display") ||
                name == QLatin1String("notifications");
            const int page_margin = whole_page ? 0 : 20;
            page_rows->setContentsMargins(page_margin, page_margin, page_margin, page_margin);
            page_rows->addWidget(pane, 0, Qt::AlignHCenter | Qt::AlignTop);
            page_rows->addStretch();
            pane_widgets.insert(name, pane);
            if (!pane_choices(name).isEmpty())
            {
                auto* restore = new QPushButton(word("restore_defaults", "Restore Defaults…"));
                connect(restore, &QPushButton::clicked, this, [this, name]() { restoreDefaults(name); });
                page_rows->addWidget(restore, 0, Qt::AlignRight);
            }
            pane_pages.insert(name, pages->addWidget(page));
            page->installEventFilter(this);
            // A title may be broken in two lines for the overview.
            pane_titles.insert(name, paneTitle(*known, words));
            const QString keywords =
                words.value(name + QStringLiteral("_keywords"), QLatin1String(known->keywords)).toString();
            // What is in the pane, by a title or the words it is labelled with there.
            QList<Overview::Term> terms;
            for (const QVariant& listed : search_terms.value(name).toList())
            {
                const QVariantMap term = listed.toMap();
                const QVariant labelled = words.value(term.value(QStringLiteral("word")).toString());
                QString label = term.value(QStringLiteral("title"), labelled).toString().trimmed();
                label.replace(QLatin1Char('\n'), QLatin1Char(' '));
                while (label.endsWith(QLatin1Char(':')) || label.endsWith(QStringLiteral("…")))
                {
                    label.chop(1);
                }
                if (!label.isEmpty())
                {
                    terms.append({label, term.value(QStringLiteral("index")).toString()});
                }
            }
            group.append({name, title, QLatin1String(known->icon), keywords, terms});
        }
        groups.append(group);
    }

    overview =
        new Overview(groups, choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("overview")).toMap(),
            choices.themeDirectory());
    connect(overview, &Overview::chosen, this, &SettingsWindow::showPane);
    connect(overview, &Overview::keptChanged, this, &SettingsWindow::keepPane);
    results = new SearchResults(
        choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("search_results")).toMap(),
        choices.themeTable(QStringLiteral("menu")).value(QStringLiteral("shadow")).toMap(), this);
    connect(results, &SearchResults::selectionMoved, this,
        [this](const QString& name) { overview->mark(search->text().trimmed(), name); });
    connect(results, &SearchResults::picked, this, &SettingsWindow::openResult);
    connect(search, &QLineEdit::textChanged, this, &SettingsWindow::runSearch);
    connect(search, &QLineEdit::returnPressed, this, [this]() {
        if (results->isVisible() && !results->selected().isEmpty())
        {
            openResult(results->selected());
        }
    });
    search->installEventFilter(this);
    // The overview takes the focus itself, so no pane button stands marked
    // before a key is touched; Tab still reaches the buttons.
    overview->setFocusPolicy(Qt::ClickFocus);
    QWidget* placeholder = pages->widget(0);
    pages->removeWidget(placeholder);
    delete placeholder;
    // The overview is the page: OS X puts nothing below a window's panes, its
    // last stripe running to the window's edge.
    pages->insertWidget(0, overview);

    typed_timeout = new QTimer(this);
    typed_timeout->setSingleShot(true);
    typed_timeout->setInterval(500);
    connect(typed_timeout, &QTimer::timeout, this, [this]() { typed.clear(); });

    makeMenus(words);
    arrangeOverview();

    // Not resizable by hand: it takes each page's own height.
    setFixedWidth(overview->sizeHint().width());
    showOverview();
}

SettingsWindow::~SettingsWindow()
{
    // The focus moves once more while the fields are taken down, when there
    // is no window left to look after the Edit menu.
    disconnect(qApp, nullptr, this, nullptr);
}

void SettingsWindow::runSearch()
{
    const QString text = search->text().trimmed();
    if (text.isEmpty() || customizing)
    {
        results->hide();
        overview->mark(QString());
        return;
    }
    if (pages->currentIndex() != 0)
    {
        showOverview();
    }
    const QList<Overview::Entry> found = overview->found(text);
    QList<SearchResults::Row> rows;
    for (const Overview::Entry& entry : found)
    {
        rows.append({entry.name, entry.title});
    }
    results->setRows(rows);
    if (rows.isEmpty())
    {
        results->hide();
        overview->mark(text);
        return;
    }
    if (isVisible())
    {
        results->showUnder(search);
    }
    // Sure of it when it is named in full, or when there is no other.
    if (rows.size() == 1 || rows.first().title.compare(text, Qt::CaseInsensitive) == 0)
    {
        results->select(0);
    }
    overview->mark(text, results->selected());
}

void SettingsWindow::openResult(const QString& name)
{
    results->hide();
    if (pages->currentIndex() != 0)
    {
        showPane(name);
        return;
    }
    overview->mark(search->text().trimmed(), name);
    overview->blinkChosen([this, name]() { showPane(name); });
}

void SettingsWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isActiveWindow() && dock_menu != nullptr)
    {
        dock_menu->announce();
    }
}

void SettingsWindow::hideProgram()
{
    for (QWidget* window : QApplication::topLevelWidgets())
    {
        // Wayland has no other hidden state that the Dock could end.
        if (window->isVisible() && window->windowType() != Qt::ToolTip)
        {
            window->showMinimized();
        }
    }
}

// The menu bar folds the first menu under the program's name when it bears
// that name, and adds Quit to it itself (PanelItems.qml), so Quit isn't here.
void SettingsWindow::makeApplicationMenu()
{
    QMenu* menu = menuBar()->addMenu(program_name);
    menu->addAction(word("menu_about", "About %1").arg(program_name), this, [this]() {
        showAboutPanel(this, program_name, word("about_version", "Version %1").arg(QStringLiteral(DARWINISM_VERSION)),
            QIcon::fromTheme(QStringLiteral("preferences-system")), word("about_body", "The desktop's settings."));
    });
    menu->addSeparator();
    // Nothing on this desktop offers a service.
    QMenu* services = menu->addMenu(word("menu_services", "Services"));
    services->addAction(word("menu_no_services", "No Services Apply"))->setEnabled(false);
    menu->addSeparator();
    menu->addAction(word("menu_hide", "Hide %1").arg(program_name), QKeySequence(Qt::CTRL | Qt::Key_H), this,
        &SettingsWindow::hideProgram);
    hide_others_action =
        menu->addAction(word("menu_hide_others", "Hide Others"), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_H));
    QAction* show_programs = menu->addAction(word("menu_show_all_programs", "Show All"));
#ifdef HAVE_WAYLAND_TOPLEVELS
    connect(hide_others_action, &QAction::triggered, this, []() { WaylandToplevels::hideOthers(); });
    const auto update = [this, show_programs]() {
        const bool possible = WaylandToplevels::available();
        hide_others_action->setEnabled(possible);
        show_programs->setEnabled(possible);
    };
    connect(show_programs, &QAction::triggered, this, []() { WaylandToplevels::showAll(); });
    connect(menu, &QMenu::aboutToShow, this, update);
    update();
#else
    hide_others_action->setEnabled(false);
    show_programs->setEnabled(false);
#endif
}

QString SettingsWindow::word(const char* key, const char* fallback) const
{
    return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
}

bool SettingsWindow::askFirst(const QString& question, const QString& note, const QString& button)
{
    QMessageBox asking(this);
    asking.setWindowTitle(windowTitle());
    asking.setIcon(QMessageBox::Warning);
    asking.setText(question);
    asking.setInformativeText(note);
    QPushButton* go = asking.addButton(button, QMessageBox::DestructiveRole);
    QPushButton* cancel = asking.addButton(word("cancel", "Cancel"), QMessageBox::RejectRole);
    // Return and Escape leave everything as it is.
    asking.setDefaultButton(cancel);
    asking.setEscapeButton(cancel);
    asking.exec();
    return asking.clickedButton() == go;
}

void SettingsWindow::restoreDefaults(const QString& name)
{
    const QString title = pane_titles.value(name);
    if (!askFirst(word("restore_defaults_question", "Restore the defaults of %1?").arg(title),
            word("restore_defaults_note", "Your choices in this pane are replaced by the desktop's own. This can't be "
                                          "undone."),
            word("restore_defaults_button", "Restore Defaults")))
    {
        return;
    }
    // The icon themes are the choices here that the session must rewrite its
    // files for at once; the others are read at the next login or by the shell.
    const QStringList icon_themes = icon_theme_choices(choices);
    const QString problem = choices.remove(pane_choices(name));
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, windowTitle(), problem);
    }
    if (icon_theme_choices(choices) != icon_themes)
    {
        apply_icon_theme(choices);
    }
    remakePane(name);
}

void SettingsWindow::remakePane(const QString& name)
{
    QWidget* old_pane = pane_widgets.value(name);
    QWidget* page = pages->widget(pane_pages.value(name));
    QWidget* new_pane = makePane(name);
    if (old_pane == nullptr || page == nullptr || new_pane == nullptr)
    {
        delete new_pane;
        return;
    }
    delete page->layout()->replaceWidget(old_pane, new_pane);
    old_pane->hide();
    old_pane->deleteLater();
    // A widget put into a window already shown stays hidden until told.
    new_pane->show();
    pane_widgets.insert(name, new_pane);
    // Once the layout has taken the new pane's size.
    QTimer::singleShot(0, this, &SettingsWindow::fitHeight);
}

// In the desktop's menu bar, in the order of System Preferences' own
// (MainMenu.nib): Edit works on the text field in use, View moves about (back
// and forward, the overview and how it is laid out, the search field, and
// every pane by name), Window closes and minimises. Command is Ctrl, as in all
// of the desktop's programs.
void SettingsWindow::makeMenus(const QVariantMap& words)
{
    const auto word = [&words](const char* key, const char* fallback) {
        return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
    };

    makeApplicationMenu();

    QMenu* edit = menuBar()->addMenu(word("menu_edit", "Edit"));
    const auto add_edit = [this, edit](const QString& title, const QKeySequence& keys, const char* slot) {
        QAction* action = edit->addAction(title, keys, this, [this, slot]() {
            if (QWidget* field = editedField())
            {
                QMetaObject::invokeMethod(field, slot);
            }
        });
        edit_actions.append({action, slot});
    };
    add_edit(word("menu_undo", "Undo"), QKeySequence::Undo, "undo");
    add_edit(word("menu_redo", "Redo"), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z), "redo");
    edit->addSeparator();
    add_edit(word("menu_cut", "Cut"), QKeySequence::Cut, "cut");
    add_edit(word("menu_copy", "Copy"), QKeySequence::Copy, "copy");
    add_edit(word("menu_paste", "Paste"), QKeySequence::Paste, "paste");
    add_edit(word("menu_clear", "Clear"), QKeySequence(), "clear");
    add_edit(word("menu_select_all", "Select All"), QKeySequence::SelectAll, "selectAll");
    connect(edit, &QMenu::aboutToShow, this, &SettingsWindow::updateEditMenu);
    connect(qApp, &QApplication::focusChanged, this, &SettingsWindow::updateEditMenu);
    updateEditMenu();

    QMenu* view = menuBar()->addMenu(word("menu_view", "View"));
    back_action = view->addAction(
        word("menu_back", "Back"), QKeySequence(Qt::CTRL | Qt::Key_BracketLeft), this, [this]() { stepInHistory(-1); });
    forward_action = view->addAction(word("menu_forward", "Forward"), QKeySequence(Qt::CTRL | Qt::Key_BracketRight),
        this, [this]() { stepInHistory(1); });
    show_all_action = view->addAction(
        word("menu_show_all", "Show All"), QKeySequence(Qt::CTRL | Qt::Key_L), this, &SettingsWindow::showAll);
    customize_action = view->addAction(word("menu_customize", "Customize…"));
    customize_action->setCheckable(true);
    connect(customize_action, &QAction::triggered, this, &SettingsWindow::setCustomizing);
    view->addSeparator();
    auto* orders = new QActionGroup(this);
    const auto add_order = [this, view, orders](const QString& title, bool by_name) {
        QAction* action = view->addAction(title, this, [this, by_name]() { organize(by_name); });
        action->setCheckable(true);
        action->setChecked(by_name == alphabetical());
        orders->addAction(action);
        return action;
    };
    categories_action = add_order(word("menu_organize_categories", "Organize by Categories"), false);
    alphabetical_action = add_order(word("menu_organize_alphabetically", "Organize Alphabetically"), true);
    search_action = view->addAction(word("menu_search", "Search"), QKeySequence::Find, this, [this]() {
        search->setFocus();
        search->selectAll();
    });
    view->addSeparator();
    // The panes, here and in the Dock's menu, as NSPrefPanesManager's
    // _populatePrefPaneMenu makes both.
    auto* dock_panes = new QMenu(this);
    QStringList names = pane_titles.keys();
    std::sort(names.begin(), names.end(), [this](const QString& first, const QString& second) {
        return pane_titles.value(first).localeAwareCompare(pane_titles.value(second)) < 0;
    });
    for (const QString& name : names)
    {
        // "&" would mark a shortcut letter, as in "Dock & Menu Bar".
        const QString title = QString(pane_titles.value(name)).replace(QLatin1Char('&'), QStringLiteral("&&"));
        QAction* action = view->addAction(title, this, [this, name]() {
            showPane(name);
            // Choosing the pane that is open took its tick away.
            markPane();
        });
        action->setCheckable(true);
        pane_actions.insert(name, action);
        dock_panes->addAction(action);
    }
    dock_menu = new DockMenu(QGuiApplication::desktopFileName(), dock_panes, this);

    QMenu* window = menuBar()->addMenu(word("menu_window", "Window"));
    window->addAction(word("menu_close", "Close"), QKeySequence::Close, this, &QWidget::close);
    window->addAction(
        word("menu_minimize", "Minimize"), QKeySequence(Qt::CTRL | Qt::Key_M), this, &QWidget::showMinimized);

    // Greyed, as in the desktop's other programs: there is no help to open.
    QMenu* help = menuBar()->addMenu(word("menu_help", "Help"));
    QAction* help_page = help->addAction(word("menu_help_page", "%1 Help").arg(program_name));
    help_page->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Question));
    help_page->setEnabled(false);
}

QWidget* SettingsWindow::editedField() const
{
    // The window's own, so it is still known while the menu bar is in use.
    QWidget* focused = focusWidget();
    if (focused == nullptr || !focused->isEnabled())
    {
        return nullptr;
    }
    if (auto* menu = qobject_cast<QComboBox*>(focused))
    {
        return menu->lineEdit();
    }
    if (qobject_cast<QAbstractSpinBox*>(focused))
    {
        return focused->findChild<QLineEdit*>();
    }
    const bool is_text = qobject_cast<QLineEdit*>(focused) || qobject_cast<QTextEdit*>(focused) ||
                         qobject_cast<QPlainTextEdit*>(focused);
    return is_text ? focused : nullptr;
}

void SettingsWindow::updateEditMenu()
{
    QWidget* field = editedField();
    const bool read_only = field && field->property("readOnly").toBool();
    for (const auto& [action, slot] : edit_actions)
    {
        const bool only_reads = qstrcmp(slot, "copy") == 0 || qstrcmp(slot, "selectAll") == 0;
        action->setEnabled(field && (only_reads || !read_only));
    }
}

QWidget* SettingsWindow::makePane(const QString& name)
{
    if (name == QLatin1String("dock"))
    {
        return new DockPane(choices);
    }
    if (name == QLatin1String("icons"))
    {
        return new IconsPane(choices);
    }
    if (name == QLatin1String("general"))
    {
        return new GeneralPane(choices);
    }
    if (name == QLatin1String("theme"))
    {
        return new ThemePane(choices);
    }
    if (name == QLatin1String("desktop"))
    {
        return new DesktopPane(choices);
    }
    if (name == QLatin1String("sound"))
    {
        return new SoundPane(choices);
    }
    if (name == QLatin1String("trackpad"))
    {
        return new TrackpadPane(choices);
    }
    if (name == QLatin1String("mouse"))
    {
        return new MousePane(choices);
    }
    if (name == QLatin1String("network"))
    {
        return new NetworkPane(choices);
    }
    if (name == QLatin1String("energy"))
    {
        return new EnergyPane(choices);
    }
    if (name == QLatin1String("display"))
    {
        return new DisplayPane(choices);
    }
    if (name == QLatin1String("desktops"))
    {
        return new DesktopsPane(choices);
    }
    if (name == QLatin1String("windows"))
    {
        return new WindowsPane(choices);
    }
    if (name == QLatin1String("extensions"))
    {
        return new ExtensionsPane(choices);
    }
    if (name == QLatin1String("toolkits"))
    {
        return new ToolkitsPane(choices);
    }
    if (name == QLatin1String("bluetooth"))
    {
        return new BluetoothPane(choices);
    }
    if (name == QLatin1String("printers"))
    {
        return new PrintersPane(choices);
    }
    if (name == QLatin1String("keyboard"))
    {
        return makeKeyboardPane();
    }
    if (name == QLatin1String("defaults"))
    {
        return new DefaultsPane(choices);
    }
    if (name == QLatin1String("startup"))
    {
        return new StartupPane(choices);
    }
    if (name == QLatin1String("notifications"))
    {
        return new NotificationsPane(choices);
    }
    if (name == QLatin1String("locale"))
    {
        return new LocalePane(choices);
    }
    if (name == QLatin1String("security"))
    {
        return new SecurityPane(choices);
    }
    if (name == QLatin1String("spotlight"))
    {
        return new SpotlightPane(choices);
    }
    if (name == QLatin1String("update"))
    {
        return new UpdatePane(choices);
    }
    if (name == QLatin1String("sharing"))
    {
        return new SharingPane(choices);
    }
    if (name == QLatin1String("users"))
    {
        return new UsersPane(choices);
    }
    if (name == QLatin1String("datetime"))
    {
        return new DateTimePane(choices);
    }
    if (name == QLatin1String("accessibility"))
    {
        return new AccessibilityPane(choices);
    }

    return nullptr;
}

// The keyboard's page: tabs for the shortcuts and the input sources.
QWidget* SettingsWindow::makeKeyboardPane()
{
    const QVariantMap words = choices.configTable(QStringLiteral("settings")).value(QStringLiteral("words")).toMap();
    const auto word = [&words](const char* key, const char* fallback) {
        return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
    };

    auto* tabs = new QTabWidget;
    tabs->addTab(new KeyboardPane(choices), word("keyboard_tab_shortcuts", "Shortcuts"));
    tabs->addTab(new InputSourcesPane(choices), word("keyboard_tab_input_sources", "Input Sources"));
    return tabs;
}

void SettingsWindow::showPane(const QString& name)
{
    if (!pane_pages.contains(name))
    {
        return;
    }
    setCustomizing(false);
    visit(name);
}

void SettingsWindow::showOverview()
{
    visit(QString());
}

void SettingsWindow::showAllOrDone()
{
    if (customizing)
    {
        setCustomizing(false);
        return;
    }
    showAll();
}

void SettingsWindow::showAll()
{
    search->clear();
    showOverview();
}

bool SettingsWindow::alphabetical() const
{
    return choices.value(QStringLiteral("settings"), QStringLiteral("order")).toString() ==
           QLatin1String("alphabetical");
}

void SettingsWindow::arrangeOverview()
{
    Overview::Arrangement wanted;
    wanted.alphabetical = alphabetical();
    wanted.hidden = hiddenPanes(choices);
    for (auto pane = pane_actions.cbegin(); pane != pane_actions.cend(); ++pane)
    {
        pane.value()->setVisible(!wanted.hidden.contains(pane.key()));
    }
    wanted.customizing = customizing;

    const bool animated = isVisible() && pages->currentIndex() == 0 &&
                          page_motion.value(QStringLiteral("kind")).toString() == QLatin1String("resize");
    endTransition();
    const QPixmap before = animated ? pages->grab() : QPixmap();
    const int before_height = height();
    overview->arrange(wanted);
    if (pages->currentIndex() != 0)
    {
        return;
    }
    fitHeight();
    if (animated)
    {
        changePage(before, before_height);
    }
}

void SettingsWindow::organize(bool by_name)
{
    if (by_name != alphabetical())
    {
        const QString problem = choices.set(QStringLiteral("settings"), QStringLiteral("order"),
            by_name ? QStringLiteral("alphabetical") : QStringLiteral("categories"));
        if (!problem.isEmpty())
        {
            QMessageBox::warning(this, windowTitle(), problem);
        }
        arrangeOverview();
    }
    showAll();
}

void SettingsWindow::setCustomizing(bool on)
{
    if (on == customizing)
    {
        return;
    }
    customizing = on;
    customize_action->setChecked(on);
    search->clear();
    search->setEnabled(!on);
    const QString label = on ? word("done", "Done") : word("show_all", "Show All");
    show_all_button->setToolTip(label);
    show_all_button->setAccessibleName(label);
    if (auto* tool_button = qobject_cast<QToolButton*>(show_all_button); tool_button && !tool_button->icon().isNull())
    {
        // Show All is a picture in this look, which has none for Done.
        tool_button->setText(on ? label : QString());
        tool_button->setToolButtonStyle(on ? Qt::ToolButtonTextOnly : Qt::ToolButtonIconOnly);
        const int picture_width_px = 34;
        tool_button->setFixedWidth(on ? std::max(picture_width_px, tool_button->sizeHint().width()) : picture_width_px);
    }
    else
    {
        show_all_button->setText(label);
    }
    arrangeOverview();
    if (on)
    {
        showOverview();
    }
    updateNavigation();
}

void SettingsWindow::keepPane(const QString& name, bool kept)
{
    const QString table = QStringLiteral("settings");
    const QString key = QStringLiteral("hidden_panes");
    QStringList hidden = choices.value(table, key).toStringList();
    hidden.removeAll(name);
    if (!kept)
    {
        hidden.append(name);
    }
    const QString problem = choices.set(table, key, hidden);
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, windowTitle(), problem);
    }
}

void SettingsWindow::visit(const QString& name)
{
    // Forget what lay ahead, as in a browser.
    while (history.size() > history_place + 1)
    {
        history.removeLast();
    }
    if (history.isEmpty() || history.last() != name)
    {
        history.append(name);
    }
    history_place = int(history.size()) - 1;
    showPlace();
}

void SettingsWindow::stepInHistory(int by)
{
    const int place = history_place + by;
    if (place < 0 || place >= history.size())
    {
        return;
    }
    history_place = place;
    showPlace();
}

void SettingsWindow::showPlace()
{
    const QString name = history.value(history_place);
    const bool is_overview = name.isEmpty();
    const int index = is_overview ? 0 : pane_pages.value(name);
    const bool animated = isVisible() && index != pages->currentIndex() &&
                          page_motion.value(QStringLiteral("kind")).toString() == QLatin1String("resize");
    // A change of page still under way ends here, so its pictures are not
    // in the picture taken of the page now left.
    endTransition();
    const QPixmap left_page = animated ? pages->grab() : QPixmap();
    const int left_height = height();

    if (!is_overview)
    {
        results->hide();
    }
    pages->setCurrentIndex(index);
    QString title = is_overview ? program_name : pane_titles.value(name);
    // A pane may name the window itself: Displays takes the screen's name, as
    // System Preferences does while its pane is shown.
    if (!is_overview)
    {
        if (const QWidget* pane = pane_widgets.value(name))
        {
            const QString own_title = pane->property("windowTitleOverride").toString();
            if (!own_title.isEmpty())
            {
                title = own_title;
            }
        }
    }
    setWindowTitle(title);
    // Not while searching: the field keeps the keyboard.
    if (is_overview && !search->hasFocus())
    {
        overview->setFocus();
    }
    updateNavigation();

    // The window takes the page's height: every page but the one shown
    // gives up its claim to room, else the highest page would decide.
    for (int index = 0; index < pages->count(); index++)
    {
        const bool shown = index == pages->currentIndex();
        pages->widget(index)->setSizePolicy(
            QSizePolicy::Preferred, shown ? QSizePolicy::Preferred : QSizePolicy::Ignored);
    }
    fitHeight();
    if (animated)
    {
        changePage(left_page, left_height);
    }
}

void SettingsWindow::markPane()
{
    const QString open = history.value(history_place);
    for (auto pane = pane_actions.cbegin(); pane != pane_actions.cend(); ++pane)
    {
        pane.value()->setChecked(pane.key() == open);
    }
}

void SettingsWindow::updateNavigation()
{
    markPane();
    const bool can_go_back = !customizing && history_place > 0;
    const bool can_go_forward = !customizing && history_place + 1 < history.size();
    if (history_pair)
    {
        history_pair->setCanGoBack(can_go_back);
        history_pair->setCanGoForward(can_go_forward);
    }
    if (back_button)
    {
        back_button->setEnabled(can_go_back);
    }
    if (forward_button)
    {
        forward_button->setEnabled(can_go_forward);
    }
    back_action->setEnabled(can_go_back);
    forward_action->setEnabled(can_go_forward);
    // The boxes are done with before anything else.
    show_all_action->setEnabled(!customizing);
    categories_action->setEnabled(!customizing);
    alphabetical_action->setEnabled(!customizing);
    search_action->setEnabled(!customizing);
}

// Screen height kept clear of the window: menu bar, title bar and dock.
static const int screen_room_px = 140;

void SettingsWindow::fitHeight()
{
    // Only the height follows the page: the width is the overview's, fixed.
    pages->updateGeometry();
    // Never taller than the screen leaves room for: a page that doesn't fit
    // gets its least height (a list gives way) instead of parts drawn over
    // each other. The room is for the menu bar, the title bar and the dock.
    int wanted = sizeHint().height();
    if (const QScreen* shown_on = screen())
    {
        const int room = shown_on->availableGeometry().height() - screen_room_px;
        wanted = std::min(wanted, std::max(minimumSizeHint().height(), room));
    }
    if (resizing->state() == QAbstractAnimation::Running)
    {
        // The page changed its mind on the way; the motion goes on there.
        resizing->setEndValue(wanted);
        return;
    }
    setFixedHeight(wanted);
}

void SettingsWindow::changePage(const QPixmap& leftPage, int leftHeight)
{
    // The new page, laid out once at its own height, as a picture: the
    // window's height changes on every frame, and the page itself would be
    // laid out anew on each.
    layout()->activate();
    const QPixmap new_page = pages->grab();
    const int new_height = height();

    // Over the real pages until the motion is done: the new page's picture,
    // and the left page's fading out above it.
    transition = new QWidget(pages);
    transition->setAttribute(Qt::WA_TransparentForMouseEvents);
    transition->setGeometry(0, 0, pages->width(),
        std::max(
            new_page.deviceIndependentSize().toSize().height(), leftPage.deviceIndependentSize().toSize().height()));
    const auto picture_of = [this](const QPixmap& page) {
        auto* shown = new QLabel(transition);
        shown->setPixmap(page);
        shown->setGeometry(QRect(QPoint(0, 0), page.deviceIndependentSize().toSize()));
        return shown;
    };
    picture_of(new_page);
    QLabel* left = picture_of(leftPage);
    auto* opacity = new QGraphicsOpacityEffect(left);
    left->setGraphicsEffect(opacity);
    auto* fading = new QPropertyAnimation(opacity, "opacity", transition);
    fading->setStartValue(1.0);
    fading->setEndValue(0.0);
    fading->setEasingCurve(page_curve(page_motion));
    transition->show();

    const PageTiming timing = page_timing(page_motion, new_height - leftHeight);
    fading->setDuration(timing.fade_ms);
    connect(fading, &QAbstractAnimation::finished, this, &SettingsWindow::endTransition);
    fading->start();

    if (timing.resize_ms > 0)
    {
        setFixedHeight(leftHeight);
        resizing->setDuration(timing.resize_ms);
        resizing->setStartValue(leftHeight);
        resizing->setEndValue(new_height);
        resizing->start();
    }
}

void SettingsWindow::endTransition()
{
    if (transition == nullptr)
    {
        return;
    }
    if (resizing->state() == QAbstractAnimation::Running)
    {
        resizing->stop();
        setFixedHeight(resizing->endValue().toInt());
    }
    delete transition;
}

bool SettingsWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched && watched->objectName() == QLatin1String("unifiedToolbar"))
    {
        auto* tb = qobject_cast<QToolBar*>(watched);
        if (event->type() == QEvent::Paint && tb)
        {
            const bool handled = QMainWindow::eventFilter(watched, event);
            QPainter p(tb);
            const bool dark = tb->palette().window().color().lightness() < 128;
            p.fillRect(0, tb->height() - 1, tb->width(), 1, dark ? QColor(0, 0, 0, 110) : QColor(0, 0, 0, 45));
            QFont f = font();
            f.setPixelSize(13);
            f.setWeight(QFont::Medium);
            p.setFont(f);
            QColor titleCol = tb->palette().color(isActiveWindow() ? QPalette::Active : QPalette::Disabled, QPalette::WindowText);
            p.setPen(titleCol);
            p.drawText(tb->rect(), Qt::AlignCenter, windowTitle());
            return handled;
        }
        if (event->type() == QEvent::MouseButtonPress && tb)
        {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->button() == Qt::LeftButton && tb->childAt(me->pos()) == nullptr && windowHandle())
            {
                windowHandle()->startSystemMove();
                return true;
            }
        }
    }
    if (watched == search && event->type() == QEvent::KeyPress && results->isVisible())
    {
        // The list is moved about in from the field.
        const int key = static_cast<QKeyEvent*>(event)->key();
        if (key == Qt::Key_Down || key == Qt::Key_Up)
        {
            key == Qt::Key_Down ? results->selectNext() : results->selectPrevious();
            return true;
        }
    }
    if (watched == search && event->type() == QEvent::FocusIn && !results->isVisible())
    {
        // Back in a field with words in it, the search is taken up again.
        const int wait_ms = 200;
        QTimer::singleShot(wait_ms, this, [this]() {
            if (search->hasFocus() && !search->text().trimmed().isEmpty() && !results->isVisible())
            {
                runSearch();
            }
        });
    }
    if (event->type() == QEvent::LayoutRequest && watched == pages->currentWidget())
    {
        // After the page has laid itself out anew.
        QTimer::singleShot(0, this, &SettingsWindow::fitHeight);
    }
    return QMainWindow::eventFilter(watched, event);
}

// System Preferences opens with its toolbar's search field as the window's
// first responder, the ring showing round it, and the panes waiting for the
// mouse or for Tab. Only the first time: Show All after that leaves the panes
// the keyboard, so their arrows move about them.
void SettingsWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    if (search_took_keyboard)
    {
        return;
    }
    search_took_keyboard = true;
    if (search != nullptr && pages->currentIndex() == 0)
    {
        search->setFocus(Qt::OtherFocusReason);
    }
}

void SettingsWindow::keyPressEvent(QKeyEvent* event)
{
    const Qt::KeyboardModifiers others = event->modifiers() & ~Qt::ShiftModifier;
    const QString text = event->text();
    if (pages->currentIndex() == 0 && others == Qt::NoModifier && !text.isEmpty() && text[0].isPrint())
    {
        typed += text;
        if (overview->focusPane(typed))
        {
            typed_timeout->start();
            return;
        }
    }
    typed.clear();
    QMainWindow::keyPressEvent(event);
}

void SettingsWindow::paintEvent(QPaintEvent* event)
{
    if (!testAttribute(Qt::WA_TranslucentBackground))
    {
        QMainWindow::paintEvent(event);
        return;
    }
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, 6.0, 6.0);
    p.fillPath(path, palette().window());
    const bool dark = palette().window().color().lightness() < 128;
    p.setPen(QPen(dark ? QColor(0, 0, 0, 180) : QColor(0, 0, 0, 60), 1.0));
    p.drawPath(path);
}
