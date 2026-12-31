#include "display-pane.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QSlider>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QUrl>
#include <QVariantAnimation>

#include <cmath>

#include "choices.hpp"
#include "confirm-sheet.hpp"
#include "display-modes.hpp"
#include "icc-profile.hpp"
#include "pane-parts.hpp"
#include "nib-controls.hpp"
#include "panel-modes.hpp"
#include "screen-arrangement.hpp"
#include "settings-toolbar.hpp"

// The pane's metrics, in points from the page's upper left corner. The window
// layout is MonitorPanelController.nib's (668x410 with the AirPlay row), the
// tab content box and the strip over its border as the reference screenshot
// measures them, and the tab pages' insides are Display.nib's, ProfilePanel's
// and Arrange.nib's frames. See docs/re/RE_SPEC_DisplaysPane.md.
static const int page_width_px = 668;
static const QRect content_box(27, 21, 614, 301);
static const int box_overhead_px = 38;
// From the box's bottom to the page's: the AirPlay row, the mirroring
// checkbox and the buttons.
static const int below_box_px = 88;
static const int strip_height_px = 20;
static const int strip_segment_padding_px = 10;
// The tab item starts inside the box at x=28; layoutPanel: puts its first
// panel 12 pt farther right and keeps the nib's own width.
static const int panel_left_px = 40;
static const int display_panel_width_px = 609;
static const int color_panel_width_px = 600;
static const int arrangement_panel_width_px = 585;
// The Display tab's right column and its first offset from the panel's top.
static const int column_left_px = 223;
static const int column_width_px = 386;
static const int first_group_top_px = 16;
static const int group_gap_px = 4;
// The picture's reserve at the panel's left: 226 for the picture, 17 for the
// looks-like line under it, 20 below.
static const int picture_reserve_px = 263;
static const QSize picture_size(226, 226);
// The Color and Arrangement tabs' panels, as their nibs have them.
static const int color_panel_height_px = 277;
static const int arrangement_panel_height_px = 321;
// How long after screens come and go in a burst they are read again.
static const int screens_settle_ms = 300;
// While the brightness slider is dragged, how often the screen follows it.
static const int brightness_step_ms = 50;
// Millihertz per hertz, as the compositor counts rates.
static const int millihertz_per_hertz = 1000;

// The screen's backlight, as the kernel offers it: the first one under
// /sys/class/backlight. Empty if the screen has none (most desktop screens).
static QString backlight_name()
{
    const QStringList names = QDir(QStringLiteral("/sys/class/backlight")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    return names.isEmpty() ? QString() : names.first();
}

static int backlight_value(const QString& name, const char* file)
{
    QFile reading(QStringLiteral("/sys/class/backlight/%1/%2").arg(name, QLatin1String(file)));
    return reading.open(QIODevice::ReadOnly) ? reading.readAll().trimmed().toInt() : 0;
}

static int backlight_percent(const QString& name)
{
    const int largest = backlight_value(name, "max_brightness");
    return largest > 0 ? qRound(100.0 * backlight_value(name, "brightness") / largest) : 0;
}

// Through the login manager, which lets the person at the computer set the
// backlight without being an administrator.
static void set_backlight_percent(const QString& name, int percent)
{
    const int largest = backlight_value(name, "max_brightness");
    QDBusMessage setting = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.login1"),
        QStringLiteral("/org/freedesktop/login1/session/auto"), QStringLiteral("org.freedesktop.login1.Session"),
        QStringLiteral("SetBrightness"));
    setting << QStringLiteral("backlight") << name << uint(qRound(largest * percent / 100.0));
    QDBusConnection::systemBus().asyncCall(setting);
}

// An ambient light sensor, as the kernel offers it: whether the machine could
// adjust brightness on its own at all.
static bool has_light_sensor()
{
    const QDir devices(QStringLiteral("/sys/bus/iio/devices"));
    for (const QString& device : devices.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (QFile::exists(devices.filePath(device + QStringLiteral("/in_illuminance_input"))))
        {
            return true;
        }
    }
    return false;
}

// The display's EDID ids, as IOKit reads them for the Displays pane: the
// connector's edid file under /sys/class/drm, matched to the screen by its
// connector name. Zero fields when the screen's EDID is not readable (a
// headless output, for one); a zero field is a wildcard in the Color tab's
// filter match, as in the original.
struct EdidIds
{
    unsigned vendor = 0;
    unsigned product = 0;
    unsigned serial = 0;
};

static EdidIds edid_numbers(const QString& screen_name)
{
    const QByteArray magic("\x00\xFF\xFF\xFF\xFF\xFF\xFF\x00", 8);
    const QDir drm(QStringLiteral("/sys/class/drm"));
    for (const QString& entry : drm.entryList({QStringLiteral("card*-*")}, QDir::Dirs | QDir::NoDotAndDotDot))
    {
        const int dash = entry.indexOf(QLatin1Char('-'));
        if (dash < 0 || entry.mid(dash + 1) != screen_name)
        {
            continue;
        }
        QFile edid(drm.filePath(entry + QStringLiteral("/edid")));
        if (!edid.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const QByteArray bytes = edid.readAll();
        if (bytes.size() < 128 || !bytes.startsWith(magic))
        {
            continue;
        }
        EdidIds ids;
        ids.vendor = (static_cast<unsigned char>(bytes[8]) << 8) | static_cast<unsigned char>(bytes[9]);
        ids.product = static_cast<unsigned char>(bytes[10]) | (static_cast<unsigned char>(bytes[11]) << 8);
        ids.serial = (static_cast<unsigned char>(bytes[12]) << 24) | (static_cast<unsigned char>(bytes[13]) << 16) |
                     (static_cast<unsigned char>(bytes[14]) << 8) | static_cast<unsigned char>(bytes[15]);
        return ids;
    }
    return {};
}

// The same ids as the lowercase-hex strings the theme's picture lookup
// table has them (RE_SPEC_DisplaysPane.md §10).
static QPair<QString, QString> edid_ids(const QString& screen_name)
{
    const EdidIds ids = edid_numbers(screen_name);
    if (ids.vendor == 0 && ids.product == 0)
    {
        return {};
    }
    return {QString::number(ids.vendor, 16), QString::number(ids.product, 16)};
}

namespace {

// The Color tab's profile table rows (REA: Profile.monitorPanel,
// tableView:heightOfRow: and MyTextFieldCell): a font-based row height with
// the table's 2pt intercell spacing baked in, and the literal empty-string
// separator row at 3pt, drawn as a 1px line through its middle. Separator
// items carry no flags, so they can neither be selected nor clicked
// (tableView:shouldSelectRow: returns NO for them).
constexpr int separator_role = Qt::UserRole + 2;

class ProfileDelegate : public QStyledItemDelegate
{
  public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const int width = QStyledItemDelegate::sizeHint(option, index).width();
        if (index.data(separator_role).toBool())
        {
            return QSize(width, 5); // 3pt row + 2pt intercell spacing
        }
        return QSize(width, QFontMetrics(option.font).height() + 2); // cellSize height + 2pt intercell spacing
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (index.data(separator_role).toBool())
        {
            painter->setPen(QPen(option.palette.color(QPalette::Mid), 1));
            const int mid = option.rect.y() + option.rect.height() / 2;
            painter->drawLine(option.rect.x(), mid, option.rect.right(), mid);
            return;
        }
        QStyledItemDelegate::paint(painter, option, index);
    }
};

// The NSBeginAlertSheet alerts (the Color tab's delete confirmation and its
// error sheet, and the display-mode warnings) are the shared AlertSheet of
// confirm-sheet.hpp, hosted in-window like the confirmation sheet.

} // namespace

DisplayPane::DisplayPane(Choices& choices, QWidget* parent) : QWidget(parent), choices(choices)
{
    words = choices.configTable(QStringLiteral("settings")).value(QStringLiteral("words")).toMap();
    mark_color = ring_color(choices);
    modes = new DisplayModes(choices, this);
    backlight = backlight_name();

    buildDisplayTab();
    buildColorTab();
    buildArrangementTab();
    buildBottomRows();

    connect(modes, &DisplayModes::changed, this, [this]() {
        showResolution();
        showRefresh();
        showVrr();
        relayout();
    });
    connect(modes, &DisplayModes::modeKept, this, [this](const QString&, const ScreenMode&) {
        showResolution();
        showRefresh();
        showVrr();
        showLooksLike();
        relayout();
    });
    modes->ask();

    read_later = new QTimer(this);
    read_later->setSingleShot(true);
    read_later->setInterval(screens_settle_ms);
    connect(read_later, &QTimer::timeout, this, &DisplayPane::readScreens);
    const auto watch = [this](QScreen* screen) {
        connect(screen, &QScreen::geometryChanged, read_later, qOverload<>(&QTimer::start));
    };
    for (QScreen* screen : QGuiApplication::screens())
    {
        watch(screen);
    }
    connect(qApp, &QGuiApplication::screenAdded, this, [this, watch](QScreen* screen) {
        watch(screen);
        read_later->start();
        modes->ask();
    });
    connect(qApp, &QGuiApplication::screenRemoved, this, [this]() {
        read_later->start();
        modes->ask();
    });

    // The Option key, watched everywhere in the program as OS X's local
    // monitor watches it.
    qApp->installEventFilter(this);

    readScreens();
}

QSize DisplayPane::sizeHint() const
{
    return QSize(page_width_px, page_height);
}

QSize DisplayPane::minimumSizeHint() const
{
    return sizeHint();
}

QString DisplayPane::word(const char* key, const char* fallback) const
{
    return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
}

// A right-aligned label ending where the nib's labels end: the column's
// left edge less 3, 108 wide.
static QLabel* column_label(const QString& text, QWidget* page)
{
    auto* label = new QLabel(text, page);
    label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    label->setGeometry(column_left_px - 3, 0, 108, 17);
    return label;
}

void DisplayPane::buildDisplayTab()
{
    display_page = new QWidget(this);

    picture = new QLabel(display_page);
    picture->setAlignment(Qt::AlignCenter);
    // The picture itself comes from the theme ([settings.display], written by
    // the theme installer from the installer's Displays/Overrides/Icons.plist);
    // without those keys the reserve stays empty, as a display without a
    // picture leaves it. No artwork of a display may be committed here.
    looks_like = new QLabel(display_page);
    looks_like->setEnabled(false);
    looks_like->setFont(scaled_font(looks_like->font(), small_words_scale));

    resolution_label = column_label(word("display_resolution", "Resolution:"), display_page);
    best_for = new QRadioButton(word("display_best_for", "Best for display"), display_page);
    scaled = new QRadioButton(word("display_scaled", "Scaled"), display_page);
    auto* radios = new QButtonGroup(display_page);
    radios->addButton(best_for);
    radios->addButton(scaled);
    resolution_list = new QListWidget(display_page);
    resolution_list->setFocusPolicy(Qt::ClickFocus);

    connect(best_for, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
        {
            writeScale(QStringLiteral("auto"));
        }
    });
    connect(scaled, &QRadioButton::toggled, this, [this](bool on) {
        if (!on)
        {
            return;
        }
        // The stop nearest to what the screen is drawn at now, so choosing
        // Scaled keeps the picture as it is and makes it explicit.
        const QScreen* screen = pickedScreen();
        if (screen == nullptr)
        {
            return;
        }
        const QList<double>& stops = DisplayModes::scaleStops();
        int nearest = 0;
        for (int stop = 0; stop < stops.size(); stop++)
        {
            if (std::abs(stops[stop] - screen->devicePixelRatio()) <
                std::abs(stops[nearest] - screen->devicePixelRatio()))
            {
                nearest = stop;
            }
        }
        writeScale(QString::number(stops[nearest]));
        showResolution();
        relayout();
    });
    connect(resolution_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const QScreen* screen = pickedScreen();
        if (screen == nullptr || item == nullptr)
        {
            return;
        }
        if (best_for->isVisible())
        {
            // A scaled screen: the row is a scale stop.
            writeScale(item->data(Qt::UserRole).toString());
            showLooksLike();
            relayout();
            return;
        }
        const ScreenMode mode = item->data(Qt::UserRole).value<ScreenMode>();
        modes->chooseMode(screen->name(), mode, this);
    });

    brightness_label = column_label(word("display_brightness", "Brightness:"), display_page);
    brightness = new QSlider(Qt::Horizontal, display_page);
    brightness->setRange(5, 100);
    follow_slider(brightness, brightness_step_ms, [this](int percent) { set_backlight_percent(backlight, percent); });
    auto_brightness = new QCheckBox(word("display_auto_brightness", "Automatically adjust brightness"), display_page);
    connect(auto_brightness, &QCheckBox::toggled, this,
        [this](bool on) { choices.set(QStringLiteral("display"), QStringLiteral("auto_brightness"), on); });

    refresh_label = column_label(word("display_refresh", "Refresh Rate:"), display_page);
    refresh_list = new PopUpMenu(pop_up_looks(choices), display_page);
    connect(refresh_list, qOverload<int>(&QComboBox::activated), this, [this]() {
        const QScreen* screen = pickedScreen();
        const ModedScreen* shown = screen != nullptr ? modes->screenNamed(screen->name()) : nullptr;
        if (shown == nullptr)
        {
            return;
        }
        ScreenMode mode = shown->current;
        mode.refresh = refresh_list->currentData().toInt();
        modes->chooseMode(screen->name(), mode, this);
    });

    rotation_label = column_label(word("display_rotation", "Rotation:"), display_page);
    rotation_list = new PopUpMenu(pop_up_looks(choices), display_page);
    rotation_list->addItem(word("display_rotation_standard", "Standard"), QStringLiteral("normal"));
    rotation_list->addItem(QStringLiteral("90°"), QStringLiteral("90"));
    rotation_list->addItem(QStringLiteral("180°"), QStringLiteral("180"));
    rotation_list->addItem(QStringLiteral("270°"), QStringLiteral("270"));
    connect(rotation_list, qOverload<int>(&QComboBox::activated), this, [this]() {
        const QScreen* screen = pickedScreen();
        if (screen == nullptr)
        {
            return;
        }
        const QString transform = rotation_list->currentData().toString();
        modes->writeScreenValue(
            screen->name(), QStringLiteral("transform"), transform == QLatin1String("normal") ? QString() : transform);
        modes->applyChanges();
    });

    // VRR has no 10.9 counterpart (it did not exist yet); the row is a
    // Darwinism extension, shown only on screens that support it, stacked
    // below Rotation like the original stacks its own groups.
    vrr_label = column_label(word("display_vrr", "Variable refresh rate:"), display_page);
    vrr_list = new PopUpMenu(pop_up_looks(choices), display_page);
    vrr_list->addItem(word("display_vrr_off", "Off"), QStringLiteral("off"));
    vrr_list->addItem(word("display_vrr_games", "For full-screen games"), QStringLiteral("games"));
    vrr_list->addItem(word("display_vrr_always", "Always"), QStringLiteral("always"));
    vrr_label->setVisible(false);
    vrr_list->setVisible(false);
    connect(vrr_list, qOverload<int>(&QComboBox::activated), this, [this]() {
        const QScreen* screen = pickedScreen();
        if (screen == nullptr)
        {
            return;
        }
        const QString vrr = vrr_list->currentData().toString();
        modes->writeScreenValue(screen->name(), QStringLiteral("vrr"), vrr == QLatin1String("off") ? QString() : vrr);
        modes->applyChanges();
    });
}

void DisplayPane::buildColorTab()
{
    color_page = new QWidget(this);
    auto* label = new QLabel(word("display_profile", "Display profile:"), color_page);
    label->setGeometry(8, 17, 306, 17);
    profile_list = new QListWidget(color_page);
    profile_list->setGeometry(11, 40, 300, 192);
    profile_list->setFocusPolicy(Qt::ClickFocus);
    profile_list->setUniformItemSizes(false);
    profile_list->setItemDelegate(new ProfileDelegate(profile_list));
    // tableViewSelectionDidChange: selecting a row applies the profile at
    // once; there is no Apply button in the original either.
    connect(profile_list, &QListWidget::currentRowChanged, this, [this](int row) { applyProfileRow(row); });

    profile_filter = new QCheckBox(word("display_filter_profiles", "Show profiles for this display only"), color_page);
    profile_filter->setGeometry(9, 238, 236, 18);
    connect(profile_filter, &QCheckBox::toggled, this, [this](bool on) {
        const QScreen* screen = pickedScreen();
        if (screen == nullptr)
        {
            return;
        }
        // filterCheckboxHit: persists per display and rebuilds the list. The
        // original keys the pref by the display's UUID; the session config
        // keys it by the screen's name.
        modes->writeScreenValue(screen->name(), QStringLiteral("profile_filter"), on ? QStringLiteral("1") : QString());
        reloadProfiles();
    });

    const auto button = [this](const char* key, const char* fallback, int top) {
        auto* button = new QPushButton(word(key, fallback), color_page);
        button->setGeometry(424, top, 156, 32);
        return button;
    };
    open_profile_button = button("display_open_profile", "Open Profile", 36);
    delete_profile_button = button("display_delete_profile", "Delete Profile", 69);
    calibrate_button = button("display_calibrate", "Calibrate…", 102);
    // No projector backend: the button stays hidden, as on a machine without
    // one (the original shows it only for projector displays with the
    // AmbientDisplay framework present).
    auto* projector_button = button("display_projector", "Projector…", 135);
    projector_button->hide();

    connect(open_profile_button, &QPushButton::clicked, this, [this]() {
        // openHit: opens the selected row's file with its default application.
        QListWidgetItem* item = profile_list->currentItem();
        if (item != nullptr && !item->data(separator_role).toBool())
        {
            QDesktopServices::openUrl(QUrl::fromLocalFile(item->data(Qt::UserRole).toString()));
        }
    });
    connect(delete_profile_button, &QPushButton::clicked, this, &DisplayPane::deleteCurrentProfile);
    connect(calibrate_button, &QPushButton::clicked, this, [this]() {
        // calibrateHit: launches a calibrator app from Library/ColorSync/
        // Calibrators; no calibrator backend exists on Linux yet.
        qWarning("darwinism-settings: display calibration has no backend yet");
    });
}

void DisplayPane::buildArrangementTab()
{
    arrangement_page = new QWidget(this);
    auto* note =
        new QLabel(word("display_arrangement_note", "To rearrange the displays, drag them to the desired position.\n"
                                                    "To relocate the menu bar, drag it to a different display."),
            arrangement_page);
    note->setEnabled(false);
    note->setFont(scaled_font(note->font(), small_words_scale));
    note->setGeometry(12, 15, 585, 30);

    arrangement = new ScreenArrangement(arrangement_page);
    arrangement->setGeometry(6, 49, 574, 224);
    connect(arrangement, &ScreenArrangement::picked, this, &DisplayPane::pick);
    connect(arrangement, &ScreenArrangement::arranged, this, [this](const QMap<QString, QRect>& screens) {
        QVariantMap all = choices.value(QStringLiteral("display"), QStringLiteral("screens")).toMap();
        for (auto at = screens.constBegin(); at != screens.constEnd(); ++at)
        {
            QVariantMap own = all.value(at.key()).toMap();
            own.insert(QStringLiteral("position"), QStringLiteral("%1,%2").arg(at.value().x()).arg(at.value().y()));
            all.insert(at.key(), own);
        }
        choices.set(QStringLiteral("display"), QStringLiteral("screens"), all);
        modes->applyChanges();
    });
    connect(arrangement, &ScreenArrangement::mainChosen, this, [this](const QString& name) {
        choices.set(QStringLiteral("display"), QStringLiteral("main_screen"), name);
        modes->applyChanges();
        readScreens();
    });

    mirror_displays = new QCheckBox(word("display_mirror_displays", "Mirror Displays"), arrangement_page);
    mirror_displays->setGeometry(4, 282, 118, 18);
    connect(mirror_displays, &QCheckBox::toggled, this, [this](bool on) {
        // No mirroring backend in the compositor yet; the state is kept.
        choices.set(QStringLiteral("display"), QStringLiteral("mirror_displays"), on);
        qWarning("darwinism-settings: display mirroring has no backend yet");
    });
}

void DisplayPane::buildBottomRows()
{
    airplay_label = new QLabel(word("display_airplay", "AirPlay Display:"), this);
    airplay_label->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    airplay_list = new PopUpMenu(pop_up_looks(choices), this);
    airplay_list->addItem(word("display_airplay_off", "Off"), QStringLiteral("off"));
    airplay_list->addItem(word("display_airplay_none", "No Devices Detected"), QString());
    set_item_enabled(airplay_list, 1, false); // disabled, as the nib's item is
    connect(airplay_list, qOverload<int>(&QComboBox::activated), this, [this]() {
        // No AirPlay stack on Linux; the row stands as the reference shows
        // it, with nothing to connect to.
        qWarning("darwinism-settings: AirPlay displays have no backend");
    });
    overscan = new QCheckBox(word("display_overscan", "Overscan correction"), this);
    overscan->hide(); // only with an AirPlay device selected, as updateOverscanCheckbox does

    mirror_menu =
        new QCheckBox(word("display_mirror_menu", "Show mirroring options in the menu bar when available"), this);
    const QVariant mirror_held = choices.value(QStringLiteral("display"), QStringLiteral("mirror_menu"));
    mirror_menu->setChecked(mirror_held.isValid() ? mirror_held.toBool() : true);
    connect(mirror_menu, &QCheckBox::toggled, this,
        [this](bool on) { choices.set(QStringLiteral("display"), QStringLiteral("mirror_menu"), on); });

    bottom_button = new QPushButton(word("display_gather_windows", "Gather Windows"), this);
    connect(bottom_button, &QPushButton::clicked, this, &DisplayPane::bottomButtonHit);

    // The shared round "?" button, as the other panes have it: the theme's
    // pictures when installed, AppKit's drawn circle without them.
    const QVariantMap looks = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("general")).toMap();
    help_button = new HelpButton(choices.themeDirectory(), looks, this);
    connect(help_button, &QAbstractButton::clicked, this, [this]() {
        const QString url = word("display_help_url", "");
        if (!url.isEmpty())
        {
            QDesktopServices::openUrl(QUrl(url));
        }
        else
        {
            qWarning("darwinism-settings: no help book is installed for the Displays pane");
        }
    });
}

void DisplayPane::reloadProfiles()
{
    profiles.clear();
    current_profile_path.clear();
    current_profile_name.clear();
    const QScreen* screen = pickedScreen();
    const EdidIds display = screen != nullptr ? edid_numbers(screen->name()) : EdidIds{};
    const bool filter = filterEnabled();

    // ColorSyncIterateInstalledProfiles keeps class 'mntr' profiles in 'RGB ';
    // the installed profiles live in the usual ICC directories, searched
    // recursively (colord keeps its own in a subdirectory).
    const QStringList directories = {
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/icc"),
        QStringLiteral("/usr/local/share/color/icc"),
        QStringLiteral("/usr/share/color/icc"),
    };
    QList<IccProfile> found;
    for (const QString& directory : directories)
    {
        QDirIterator it(directory, {QStringLiteral("*.icc"), QStringLiteral("*.icm")}, QDir::Files,
            QDirIterator::Subdirectories);
        while (it.hasNext())
        {
            bool ok = false;
            IccProfile profile = read_icc_profile(it.next(), &ok);
            if (ok && profile.monitor && profile.rgb)
            {
                found.append(profile);
            }
        }
    }
    profiles = found;

    // processProfile:'s match: the profile's 'mmod' tag against the display's
    // EDID ids, a zero field on either side a wildcard. The device's factory
    // and custom profile lists (ColorSyncDeviceCopyDeviceInfo) have no Linux
    // counterpart yet, so membership in them is not part of the match.
    const auto matches = [&](const IccProfile& profile) {
        if (!profile.has_mmod)
        {
            return false;
        }
        if (profile.vendor != 0 && display.vendor != 0 && profile.vendor != display.vendor)
        {
            return false;
        }
        if (profile.model != 0 && display.product != 0 && profile.model != display.product)
        {
            return false;
        }
        if (profile.serial != 0 && display.serial != 0 && profile.serial != display.serial)
        {
            return false;
        }
        return true;
    };
    const auto tildePath = [](const QString& path) {
        const QString real = QFileInfo(path).canonicalFilePath();
        const QString home = QFileInfo(QDir::homePath()).canonicalFilePath();
        return real.startsWith(home) ? QStringLiteral("~") + real.mid(home.size()) : path;
    };

    // The list around the literal empty-string separator row: with the
    // filter off, matching profiles stand before it and the rest after it;
    // with the filter on, non-matching profiles are hidden except for the
    // current one appended below (the device's factory/custom lists, which
    // would keep some others too, have no Linux counterpart yet).
    profile_list->clear();
    internal_select = true;
    int separator_row = -1;
    const auto addSeparator = [&]() {
        auto* item = new QListWidgetItem(QString(), profile_list);
        item->setData(separator_role, true);
        item->setFlags(Qt::NoItemFlags);
        separator_row = profile_list->count() - 1;
    };
    const auto addProfile = [&](const IccProfile& profile, bool beforeSeparator) {
        auto* item = new QListWidgetItem(profile.name);
        item->setData(Qt::UserRole, profile.path);
        item->setToolTip(tildePath(profile.path));
        if (beforeSeparator && separator_row >= 0)
        {
            profile_list->insertItem(separator_row, item);
            separator_row++;
        }
        else
        {
            profile_list->addItem(item);
        }
    };
    for (const IccProfile& profile : found)
    {
        if (matches(profile))
        {
            if (!filter && separator_row < 0)
            {
                addSeparator();
            }
            addProfile(profile, !filter);
        }
        else if (!filter)
        {
            if (separator_row < 0)
            {
                addSeparator();
            }
            addProfile(profile, false);
        }
    }

    // The current profile: the session config's assignment (the ColorSync
    // device lookup has no Linux counterpart yet), matched by real path and
    // marked only by the row selection, as the original marks it.
    const QString current_path = screen != nullptr ? modes->screenValue(screen->name(), QStringLiteral("profile")) : QString();
    int current_row = -1;
    if (!current_path.isEmpty())
    {
        const QString wanted = QFileInfo(current_path).canonicalFilePath();
        for (int row = 0; row < profile_list->count(); row++)
        {
            QListWidgetItem* item = profile_list->item(row);
            if (item->data(separator_role).toBool())
            {
                continue;
            }
            if (QFileInfo(item->data(Qt::UserRole).toString()).canonicalFilePath() == wanted)
            {
                current_row = row;
                current_profile_path = item->data(Qt::UserRole).toString();
                current_profile_name = item->text();
                break;
            }
        }
    }
    // selectCurrentDisplayProfile appends the current profile when the
    // installed-profile iteration did not produce its row (including when
    // the filter hid it), after making sure the separator exists.
    if (current_row < 0 && !current_path.isEmpty())
    {
        bool ok = false;
        const IccProfile current = read_icc_profile(current_path, &ok);
        if (ok)
        {
            if (separator_row < 0)
            {
                addSeparator();
            }
            addProfile(current, false);
            current_row = profile_list->count() - 1;
            current_profile_path = current.path;
            current_profile_name = current.name;
        }
    }
    if (current_row >= 0)
    {
        profile_list->setCurrentRow(current_row);
    }
    internal_select = false;

    const QSignalBlocker quiet(profile_filter);
    profile_filter->setChecked(filter);
    updateDeleteButton();
}

bool DisplayPane::filterEnabled() const
{
    const QScreen* screen = pickedScreen();
    if (screen != nullptr)
    {
        const QString own = modes->screenValue(screen->name(), QStringLiteral("profile_filter"));
        if (!own.isEmpty())
        {
            return own == QLatin1String("1");
        }
    }
    return choices.value(QStringLiteral("display"), QStringLiteral("profile_filter")).toBool();
}

void DisplayPane::applyProfileRow(int row)
{
    if (internal_select || row < 0 || row >= profile_list->count())
    {
        return;
    }
    QListWidgetItem* item = profile_list->item(row);
    if (item == nullptr || item->data(separator_role).toBool())
    {
        return;
    }
    const QScreen* screen = pickedScreen();
    if (screen == nullptr)
    {
        return;
    }
    // makeProfileForDisplay: the assignment is kept in the session config
    // ([display.screens.NAME] profile); applying it to the screen itself
    // needs compositor ICC support, which is open work (spec §9).
    const QString path = item->data(Qt::UserRole).toString();
    modes->writeScreenValue(screen->name(), QStringLiteral("profile"), path);
    current_profile_path = path;
    current_profile_name = item->text();
    updateDeleteButton();
}

void DisplayPane::updateDeleteButton()
{
    // [_deleteButton setEnabled:[_currentProfile isDeletable]]: only a
    // profile file under the user's home (both realpath'd) that is writable.
    bool enabled = false;
    if (!current_profile_path.isEmpty())
    {
        const QString real = QFileInfo(current_profile_path).canonicalFilePath();
        const QString home = QFileInfo(QDir::homePath()).canonicalFilePath();
        enabled = real.startsWith(home + QLatin1Char('/')) && QFileInfo(real).isWritable();
    }
    delete_profile_button->setEnabled(enabled);
}

void DisplayPane::deleteCurrentProfile()
{
    // deleteHit: acts on the profile currently applied to the display, not
    // merely the selected row, and only when that file is deletable.
    updateDeleteButton();
    if (current_profile_path.isEmpty() || !delete_profile_button->isEnabled())
    {
        return;
    }
    const QString path = current_profile_path;
    const QString name = current_profile_name;
    // NSBeginAlertSheet shows the presenting application's icon at the left
    // of the texts; the theme's System Preferences icon is that icon here.
    const QPixmap icon = QIcon::fromTheme(QStringLiteral("preferences-system")).pixmap(64, 64);
    auto* sheet = new AlertSheet(window(), confirmSheetLooks(choices),
        word("display_delete_profile_confirm", "Are you sure you want to delete the profile “%1”?").arg(name),
        word("display_delete_undo_warning", "This action can't be undone."),
        {{word("display_cancel_button", "Cancel"), false}, {word("display_delete_button", "Delete"), true}}, icon);
    const int answer = sheet->exec();
    sheet->deleteLater();
    if (answer != 1)
    {
        return;
    }
    if (QFile::remove(path))
    {
        // MProfile delete plus the unassignment: the file goes, and the
        // display's profile assignment with it.
        const QScreen* screen = pickedScreen();
        if (screen != nullptr)
        {
            modes->writeScreenValue(screen->name(), QStringLiteral("profile"), QString());
        }
        reloadProfiles();
        return;
    }
    auto* error = new AlertSheet(window(), confirmSheetLooks(choices),
        word("display_delete_error", "The profile “%1” couldn't be deleted.").arg(name), QString(),
        {{word("display_ok_button", "OK"), true}}, icon);
    error->exec();
    error->deleteLater();
}

void DisplayPane::readScreens()
{
    const QList<QScreen*> found = QGuiApplication::screens();
    QList<ArrangedScreen> shown;
    for (const QScreen* screen : found)
    {
        shown.append({screen->name(), titleOf(screen), screen->geometry()});
    }
    arrangement->setScreens(shown);
    arrangement->setMain(mainName());

    const bool several = found.size() > 1;
    arrangement_page->setVisible(several && current_tab == tab_arrangement);
    pick(pickedScreen() != nullptr ? picked : mainName());
}

QString DisplayPane::mainName() const
{
    // As the shell decides: [display] main_screen if it is plugged in, else the first.
    const QString wanted = choices.value(QStringLiteral("display"), QStringLiteral("main_screen")).toString();
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (const QScreen* screen : screens)
    {
        if (screen->name() == wanted)
        {
            return wanted;
        }
    }
    return screens.isEmpty() ? QString() : screens.first()->name();
}

QScreen* DisplayPane::pickedScreen() const
{
    for (QScreen* screen : QGuiApplication::screens())
    {
        if (screen->name() == picked)
        {
            return screen;
        }
    }
    return nullptr;
}

QString DisplayPane::titleOf(const QScreen* screen) const
{
    if (is_built_in(screen->name()))
    {
        return screen->devicePixelRatio() > 1.0 ? word("display_built_in_retina", "Built-in Retina Display")
                                                : word("display_built_in", "Built-in Display");
    }
    const QString model = screen->model();
    if (!model.isEmpty() && model != QLatin1String("Unknown"))
    {
        return model;
    }
    const ModedScreen* shown = modes->screenNamed(screen->name());
    if (shown != nullptr && !shown->description.isEmpty())
    {
        return shown->description;
    }
    return screen->name();
}

void DisplayPane::applyWindowTitle()
{
    const QScreen* screen = pickedScreen();
    const QString title = screen != nullptr ? titleOf(screen) : word("display_unknown", "Unknown");
    setProperty("windowTitleOverride", title);
    if (isVisible() && window() != nullptr)
    {
        window()->setWindowTitle(title);
    }
}

void DisplayPane::pick(const QString& name)
{
    picked = name;
    arrangement->setPicked(name);
    applyWindowTitle();
    showResolution();
    showBrightness();
    showRefresh();
    showRotation();
    showVrr();
    showLooksLike();
    showPicture();
    reloadProfiles();
    relayout();
}

QString DisplayPane::scaleValue() const
{
    const QScreen* screen = pickedScreen();
    if (screen == nullptr)
    {
        return QStringLiteral("auto");
    }
    const QVariant own = choices.value(QStringLiteral("display"), QStringLiteral("screens"))
                             .toMap()
                             .value(screen->name())
                             .toMap()
                             .value(QStringLiteral("scale"));
    const QVariant held = own.isValid() ? own : choices.value(QStringLiteral("display"), QStringLiteral("scale"));
    return held.isValid() ? held.toString() : QStringLiteral("auto");
}

void DisplayPane::writeScale(const QString& value)
{
    const QScreen* screen = pickedScreen();
    if (screen == nullptr)
    {
        return;
    }
    modes->writeScreenValue(screen->name(), QStringLiteral("scale"), value);
    modes->applyChanges();
    showLooksLike();
}

void DisplayPane::showResolution()
{
    const QScreen* screen = pickedScreen();
    const ModedScreen* shown = screen != nullptr ? modes->screenNamed(screen->name()) : nullptr;
    const bool hidpi = screen != nullptr && screen->devicePixelRatio() > 1.0;
    const bool has_modes = shown != nullptr && !shown->modes.isEmpty();

    resolution_label->setVisible(screen != nullptr && (hidpi || has_modes));
    best_for->setVisible(hidpi);
    scaled->setVisible(hidpi);

    const QString scale = scaleValue();
    const bool automatic = scale == QLatin1String("auto");
    if (hidpi)
    {
        const QSignalBlocker quiet_best(best_for);
        const QSignalBlocker quiet_scaled(scaled);
        best_for->setChecked(automatic);
        scaled->setChecked(!automatic);
    }

    // The list: a scaled screen's stops, or an ordinary screen's modes.
    resolution_list->clear();
    if (hidpi)
    {
        const QSize native(std::lround(screen->size().width() * screen->devicePixelRatio()),
            std::lround(screen->size().height() * screen->devicePixelRatio()));
        double current = automatic ? screen->devicePixelRatio() : scale.toDouble();
        int nearest = 0;
        const QList<double>& stops = DisplayModes::scaleStops();
        for (int stop = 0; stop < stops.size(); stop++)
        {
            const QSize looks(std::lround(native.width() / stops[stop]), std::lround(native.height() / stops[stop]));
            auto* item =
                new QListWidgetItem(QStringLiteral("%1 × %2").arg(looks.width()).arg(looks.height()), resolution_list);
            item->setData(Qt::UserRole, QString::number(stops[stop]));
            if (std::abs(stops[stop] - current) < std::abs(stops[nearest] - current))
            {
                nearest = stop;
            }
        }
        resolution_list->setVisible(!automatic);
        if (!automatic && resolution_list->count() > 0)
        {
            resolution_list->setCurrentRow(nearest);
        }
    }
    else if (has_modes)
    {
        // Each size once, the most pixels first, as the pane's list had them.
        QList<QSize> sizes;
        for (const ScreenMode& mode : shown->modes)
        {
            const QSize size(mode.width, mode.height);
            if (!sizes.contains(size))
            {
                sizes.append(size);
            }
        }
        std::sort(sizes.begin(), sizes.end(), [](const QSize& one, const QSize& other) {
            const qint64 one_pixels = qint64(one.width()) * one.height();
            const qint64 other_pixels = qint64(other.width()) * other.height();
            return one_pixels != other_pixels ? one_pixels > other_pixels : one.width() > other.width();
        });
        for (const QSize& size : sizes)
        {
            // The mode at the size with the most rates is the one offered.
            ScreenMode offer;
            for (const ScreenMode& mode : shown->modes)
            {
                if (QSize(mode.width, mode.height) == size &&
                    (offer.refresh == 0 || mode.preferred || mode.refresh > offer.refresh))
                {
                    offer = mode;
                }
            }
            auto* item =
                new QListWidgetItem(QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()), resolution_list);
            item->setData(Qt::UserRole, QVariant::fromValue(offer));
            if (size == QSize(shown->current.width, shown->current.height))
            {
                resolution_list->setCurrentItem(item);
            }
        }
        resolution_list->setVisible(true);
    }
    else
    {
        resolution_list->setVisible(false);
    }
}

void DisplayPane::showBrightness()
{
    const bool present = !backlight.isEmpty();
    brightness_label->setVisible(present);
    brightness->setVisible(present);
    if (present)
    {
        const QSignalBlocker quiet(brightness);
        brightness->setValue(backlight_percent(backlight));
    }
    // As OS X hides the control a display cannot do: no sensor, no checkbox.
    auto_brightness->setVisible(present && has_light_sensor());
    if (!auto_brightness->isHidden())
    {
        const QSignalBlocker quiet(auto_brightness);
        auto_brightness->setChecked(
            choices.value(QStringLiteral("display"), QStringLiteral("auto_brightness")).toBool());
    }
}

void DisplayPane::showRefresh()
{
    const QScreen* screen = pickedScreen();
    const ModedScreen* shown = screen != nullptr ? modes->screenNamed(screen->name()) : nullptr;
    QList<int> rates;
    if (shown != nullptr)
    {
        for (const ScreenMode& mode : shown->modes)
        {
            if (mode.width == shown->current.width && mode.height == shown->current.height &&
                !rates.contains(mode.refresh))
            {
                rates.append(mode.refresh);
            }
        }
    }
    std::sort(rates.begin(), rates.end(), std::greater<int>());
    const bool several = rates.size() > 1;
    refresh_label->setVisible(several);
    refresh_list->setVisible(several);
    if (!several)
    {
        return;
    }
    const QSignalBlocker quiet(refresh_list);
    refresh_list->clear();
    const QString hertz = word("display_hertz", "%1 Hz");
    int shown_rate = 0;
    for (int index = 0; index < rates.size(); index++)
    {
        const int rate = rates[index];
        const QString number = rate % millihertz_per_hertz == 0
                                   ? QString::number(rate / millihertz_per_hertz)
                                   : QString::number(double(rate) / millihertz_per_hertz, 'f', 2);
        refresh_list->addItem(hertz.arg(number), rate);
        if (shown != nullptr &&
            std::abs(rate - shown->current.refresh) < std::abs(rates[shown_rate] - shown->current.refresh))
        {
            shown_rate = index;
        }
    }
    refresh_list->setCurrentIndex(shown_rate);
}

void DisplayPane::showRotation()
{
    const QScreen* screen = pickedScreen();
    const bool present = screen != nullptr;
    rotation_label->setVisible(present);
    rotation_list->setVisible(present);
    if (!present)
    {
        return;
    }
    const QString transform = modes->screenValue(screen->name(), QStringLiteral("transform"));
    const QSignalBlocker quiet(rotation_list);
    const int index = rotation_list->findData(transform.isEmpty() ? QStringLiteral("normal") : transform);
    rotation_list->setCurrentIndex(index < 0 ? 0 : index);
}

void DisplayPane::showVrr()
{
    const QScreen* screen = pickedScreen();
    const ModedScreen* shown = screen != nullptr ? modes->screenNamed(screen->name()) : nullptr;
    const bool present = shown != nullptr && shown->vrrSupported;
    vrr_label->setVisible(present);
    vrr_list->setVisible(present);
    if (!present)
    {
        return;
    }
    const QString vrr = modes->screenValue(screen->name(), QStringLiteral("vrr"));
    const QSignalBlocker quiet(vrr_list);
    const int index = vrr_list->findData(vrr.isEmpty() ? QStringLiteral("off") : vrr);
    vrr_list->setCurrentIndex(index < 0 ? 0 : index);
}

void DisplayPane::showLooksLike()
{
    const QScreen* screen = pickedScreen();
    const QString scale = scaleValue();
    const bool scaled = screen != nullptr && scale != QLatin1String("auto");
    looks_like->setVisible(scaled);
    if (!scaled)
    {
        return;
    }
    const double at = scale.toDouble();
    const QSize native(std::lround(screen->size().width() * screen->devicePixelRatio()),
        std::lround(screen->size().height() * screen->devicePixelRatio()));
    looks_like->setText(word("display_looks_like", "Looks like %1 × %2")
            .arg(std::lround(native.width() / at))
            .arg(std::lround(native.height() / at)));
}

void DisplayPane::showPicture()
{
    const QScreen* screen = pickedScreen();
    // setDisplayPicture routes built-in Retina and 4K panels through
    // doHideResolutionPreview:, which does NOT hide the picture: it composes
    // a resolution preview (desktop picture, menu bar, document, Dock) into
    // the board-specific Models/Mac-<board-id>.tiff artwork and sets that.
    // Only a missing preview icon leaves the image nil. Darwinism has no
    // board-id lookup or preview composition yet, so the reserve stays empty
    // here rather than showing a wrong generic picture (spec §10).
    const bool hidden = screen != nullptr && is_built_in(screen->name()) && screen->devicePixelRatio() > 1.0;
    const QVariantMap looks = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("display")).toMap();
    QString relative = looks.value(QStringLiteral("picture")).toString();
    if (hidden || screen == nullptr || relative.isEmpty())
    {
        picture->setPixmap(QPixmap());
        return;
    }
    // The same chain IOKit walks for the "display-icon" property: the
    // product's entry, then the vendor's, then the plist's global one.
    const auto [vendor, product] = edid_ids(screen->name());
    const QVariantMap products = looks.value(QStringLiteral("picture_products")).toMap();
    const QVariantMap vendors = looks.value(QStringLiteral("picture_vendors")).toMap();
    if (!product.isEmpty() && products.contains(vendor + QLatin1Char(':') + product))
    {
        relative = products.value(vendor + QLatin1Char(':') + product).toString();
    }
    else if (!vendor.isEmpty() && vendors.contains(vendor))
    {
        relative = vendors.value(vendor).toString();
    }
    const qreal density = picture->devicePixelRatioF();
    QPixmap drawn = settings_toolbar::picture(choices.themeDirectory() + QLatin1Char('/') + relative, density);
    const int side = looks.value(QStringLiteral("picture_size")).toInt();
    if (!drawn.isNull() && side > 0)
    {
        // The nib's image view scales proportionally, up or down.
        drawn = drawn.scaled(qRound(side * density), qRound(side * density), Qt::KeepAspectRatio,
            Qt::SmoothTransformation);
        drawn.setDevicePixelRatio(density);
    }
    picture->setPixmap(drawn);
}

void DisplayPane::relayout()
{
    const QList<QScreen*> screens = QGuiApplication::screens();
    const bool several = screens.size() > 1;

    // The tab titles, in the order OS X's families come in: Display,
    // Arrangement, Color.
    tab_titles = {word("display_tab_display", "Display")};
    tab_order = {tab_display};
    if (several)
    {
        tab_titles.append(word("display_tab_arrangement", "Arrangement"));
        tab_order.append(tab_arrangement);
    }
    tab_titles.append(word("display_tab_color", "Color"));
    tab_order.append(tab_color);
    if (current_tab == tab_arrangement && !several)
    {
        current_tab = tab_display;
    }

    // The Display panel's height: its groups stacked from the top, and the
    // picture's reserve at the left.
    int groups_height = first_group_top_px;
    const bool hidpi = pickedScreen() != nullptr && pickedScreen()->devicePixelRatio() > 1.0;
    int resolution_height = 129;
    if (hidpi)
    {
        resolution_height = 42;
        if (scaled->isChecked())
        {
            resolution_height += group_gap_px + DisplayModes::scaleStops().size() * 22 + 4;
        }
    }
    else if (modes->screenNamed(picked) == nullptr || modes->screenNamed(picked)->modes.isEmpty())
    {
        resolution_height = 0;
    }
    groups_height += resolution_height;
    // Own flags, not isVisible(): the pane lays itself out while it is still
    // hidden (built before the window shows), and isVisible() also asks the
    // ancestors, so every group would read as hidden.
    if (!brightness->isHidden())
    {
        groups_height += group_gap_px + 63;
    }
    if (!refresh_list->isHidden())
    {
        groups_height += group_gap_px + 31;
    }
    if (!rotation_list->isHidden())
    {
        groups_height += group_gap_px + 31;
    }
    if (!vrr_list->isHidden())
    {
        groups_height += group_gap_px + 31;
    }
    groups_height += 8;
    const int display_panel_height = std::max(groups_height, picture_reserve_px);

    int panel_height = display_panel_height;
    if (current_tab == tab_color)
    {
        panel_height = color_panel_height_px;
    }
    else if (current_tab == tab_arrangement)
    {
        panel_height = arrangement_panel_height_px;
    }
    box_height = panel_height + box_overhead_px;
    page_height = content_box.y() + box_height + below_box_px;

    // The tab pages inside the box, the panel centered in it.
    const int box_bottom = content_box.y() + box_height;
    const int panel_top = content_box.y() + 1 + (box_height - 2 - panel_height) / 2;
    display_page->setGeometry(panel_left_px, panel_top, display_panel_width_px, display_panel_height);
    color_page->setGeometry(panel_left_px, panel_top, color_panel_width_px, color_panel_height_px);
    arrangement_page->setGeometry(panel_left_px, panel_top, arrangement_panel_width_px, arrangement_panel_height_px);
    display_page->setVisible(current_tab == tab_display);
    color_page->setVisible(current_tab == tab_color);
    arrangement_page->setVisible(current_tab == tab_arrangement && several);

    // The Display tab's right column, stacked from the panel's top.
    int y = first_group_top_px;
    resolution_label->setGeometry(column_left_px - 3, y + (hidpi ? 2 : 9), 108, 17);
    best_for->setGeometry(column_left_px + 110, y + 2, 266, 18);
    scaled->setGeometry(column_left_px + 110, y + 22, 266, 18);
    if (hidpi)
    {
        resolution_list->setGeometry(column_left_px + 110, y + 46, 266, DisplayModes::scaleStops().size() * 22 + 4);
    }
    else
    {
        resolution_list->setGeometry(column_left_px + 132, y + 7, 226, 107);
    }
    y += resolution_height;
    if (!brightness->isHidden())
    {
        y += group_gap_px;
        brightness_label->setGeometry(column_left_px - 3, y + 8, 108, 17);
        brightness->setGeometry(column_left_px + 114, y + 7, 246, 21);
        auto_brightness->setGeometry(column_left_px + 114, y + 32, 277, 18);
        y += 63;
    }
    if (!refresh_list->isHidden())
    {
        y += group_gap_px;
        refresh_label->setGeometry(column_left_px - 3, y + 2, 108, 17);
        refresh_list->setGeometry(column_left_px + 109, y + 1, 252, 26);
        y += 31;
    }
    if (!rotation_list->isHidden())
    {
        y += group_gap_px;
        rotation_label->setGeometry(column_left_px - 3, y + 3, 108, 17);
        rotation_list->setGeometry(column_left_px + 109, y + 1, 252, 26);
        y += 31;
    }
    if (!vrr_list->isHidden())
    {
        y += group_gap_px;
        // "Variable refresh rate:" is wider than the usual 108 px label, so
        // the box grows leftwards from the same right edge.
        const int width = vrr_label->fontMetrics().horizontalAdvance(vrr_label->text()) + 2;
        vrr_label->setGeometry(column_left_px + 105 - width, y + 3, width, 17);
        vrr_list->setGeometry(column_left_px + 109, y + 1, 252, 26);
        y += 31;
    }

    // The picture and the looks-like line at the panel's left, bottom kept.
    const bool looks = !looks_like->isHidden();
    picture->setGeometry(8, display_panel_height - 20 - (looks ? 20 : 0) - picture_size.height(), picture_size.width(),
        picture_size.height());
    looks_like->setGeometry(21, display_panel_height - 20 - 17, 201, 17);

    // Below the box: the AirPlay row, the mirroring checkbox, the buttons.
    airplay_label->setGeometry(19, box_bottom + 9 + 6, 102, 17);
    airplay_list->setGeometry(124, box_bottom + 9 + 3, 222, 26);
    overscan->setGeometry(359, box_bottom + 9 + 6, 148, 18);
    mirror_menu->setGeometry(18, box_bottom + 48, 372, 18);
    bottom_button->setGeometry(479, box_bottom + 43, 142, 32);
    help_button->setGeometry(625, box_bottom + 46, 25, 25);
    bottom_button->setVisible(screens.size() > 1 || option_down);

    updateGeometry();
    // The page's layout request refits the window to the new height, as it
    // does for a pane that grows while shown.
    update();
}

void DisplayPane::selectTab(Tab tab)
{
    current_tab = tab;
    if (tab == tab_color)
    {
        // didSelect refreshes the list when the tab is re-entered
        // (_updateOnSelect, set by didUnselect).
        reloadProfiles();
    }
    relayout();
}

void DisplayPane::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    // The tab content's box.
    const QRectF box(content_box.x(), content_box.y(), content_box.width(), box_height);
    painter.setBrush(QColor(0xe5, 0xe5, 0xe5));
    painter.setPen(QPen(QColor(0xa8, 0xa8, 0xa8), 1));
    painter.drawRoundedRect(box, 4, 4);

    // The tab strip, centered, straddling the box's top border.
    const QFontMetrics metrics(font());
    int total = 0;
    for (const QString& title : tab_titles)
    {
        total += metrics.horizontalAdvance(title) + 2 * strip_segment_padding_px;
    }
    int x = (page_width_px - total) / 2;
    const int top = content_box.y() - strip_height_px / 2;
    tab_rects.clear();
    for (int index = 0; index < tab_titles.size(); index++)
    {
        const int width = metrics.horizontalAdvance(tab_titles[index]) + 2 * strip_segment_padding_px;
        const QRect segment(x, top, width, strip_height_px);
        tab_rects.append(segment);
        const bool selected = tab_order[index] == current_tab;
        QPainterPath path;
        // Rounded outer corners, square where the segments join.
        const qreal radius = 5;
        path.moveTo(segment.left() + (index == 0 ? radius : 0), segment.top());
        path.lineTo(segment.right() - (index == tab_titles.size() - 1 ? radius : 0), segment.top());
        if (index == tab_titles.size() - 1)
        {
            path.quadTo(segment.right(), segment.top(), segment.right(), segment.top() + radius);
        }
        path.lineTo(segment.right(), segment.bottom() - (index == tab_titles.size() - 1 ? radius : 0));
        if (index == tab_titles.size() - 1)
        {
            path.quadTo(segment.right(), segment.bottom(), segment.right() - radius, segment.bottom());
        }
        path.lineTo(segment.left() + (index == 0 ? radius : 0), segment.bottom());
        if (index == 0)
        {
            path.quadTo(segment.left(), segment.bottom(), segment.left(), segment.bottom() - radius);
        }
        path.lineTo(segment.left(), segment.top() + (index == 0 ? radius : 0));
        if (index == 0)
        {
            path.quadTo(segment.left(), segment.top(), segment.left() + radius, segment.top());
        }
        path.closeSubpath();

        QLinearGradient gradient(segment.topLeft(), segment.bottomLeft());
        if (selected)
        {
            gradient.setColorAt(0, QColor(0x5e, 0x5e, 0x5e));
            gradient.setColorAt(1, QColor(0xa9, 0xa9, 0xa9));
        }
        else
        {
            gradient.setColorAt(0, QColor(0xff, 0xff, 0xff));
            gradient.setColorAt(1, QColor(0xed, 0xed, 0xed));
        }
        painter.setBrush(gradient);
        painter.setPen(QPen(selected ? QColor(0x4a, 0x4a, 0x4a) : QColor(0xa0, 0xa0, 0xa0), 1));
        painter.drawPath(path);
        painter.setPen(selected ? QColor(0xff, 0xff, 0xff) : QColor(0x00, 0x00, 0x00));
        painter.drawText(segment, Qt::AlignCenter, tab_titles[index]);
        x += width;
    }
}

void DisplayPane::mousePressEvent(QMouseEvent* event)
{
    for (int index = 0; index < tab_rects.size(); index++)
    {
        if (tab_rects[index].contains(event->pos()))
        {
            selectTab(tab_order[index]);
            return;
        }
    }
    QWidget::mousePressEvent(event);
}

bool DisplayPane::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)
    {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key() == Qt::Key_Alt && !key->isAutoRepeat())
        {
            setOptionDown(event->type() == QEvent::KeyPress);
        }
    }
    return QWidget::eventFilter(watched, event);
}

void DisplayPane::setOptionDown(bool down)
{
    if (option_down == down)
    {
        return;
    }
    option_down = down;
    // As OS X's monitor does: the button shows while Option is held, even
    // with one screen, and its title and action change.
    bottom_button->setText(option_down ? word("display_detect_displays", "Detect Displays")
                                       : word("display_gather_windows", "Gather Windows"));
    relayout();
}

void DisplayPane::bottomButtonHit()
{
    if (option_down)
    {
        detectDisplays();
        return;
    }
    // Gathering every window onto the main screen needs a compositor method
    // that does not exist yet; OS X moves them with moveWindowsTo:.
    qWarning("darwinism-settings: gathering windows has no compositor backend yet");
}

void DisplayPane::detectDisplays()
{
    // What IOServiceRequestProbe did on OS X: ask the kernel to probe the
    // connectors again. Reading a connector's status forces the probe.
    const QDir drm(QStringLiteral("/sys/class/drm"));
    for (const QString& connector : drm.entryList({QStringLiteral("card*-*")}, QDir::Dirs | QDir::NoDotAndDotDot))
    {
        QFile status(drm.filePath(connector + QStringLiteral("/status")));
        if (status.open(QIODevice::ReadOnly))
        {
            status.readAll();
        }
    }
    modes->ask();
    read_later->start();
}

void DisplayPane::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    applyWindowTitle();
    showBrightness();
}
