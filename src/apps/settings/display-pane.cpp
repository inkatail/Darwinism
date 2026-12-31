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
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QScreen>
#include <QSlider>
#include <QStandardPaths>
#include <QStyledItemDelegate>
#include <QStyleOptionTabWidgetFrame>
#include <QStylePainter>
#include <QTabBar>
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
#include "resolution-buttons.hpp"
#include "screen-arrangement.hpp"
#include "settings-toolbar.hpp"

// The pane's metrics, in points from the page's upper left corner. The window
// layout is MonitorPanelController.nib's (668x410 with the AirPlay row), the
// tab content box and the strip over its border as the reference screenshot
// measures them, and the tab pages' insides are Display.nib's, ProfilePanel's
// and Arrange.nib's frames. See docs/re/RE_SPEC_DisplaysPane.md.
static const int page_width_px = 668;
static const QRect content_box(27, 31, 614, 297);
// The panels begin this far under the box's top edge and end 3 above its bottom.
static const int panel_in_box_px = 17;
static const int box_overhead_px = 20;
// From the box's bottom to the page's: the AirPlay row, the mirroring
// checkbox and the buttons.
static const int below_box_px = 92;
// The tab view's content starts at x=30; layoutPanel: puts its first panel
// 12 pt farther right and keeps the nib's own width.
static const int panel_left_px = 42;
// A text field's words begin this far inside its frame.
static const int label_inset_px = 2;
static const int display_panel_width_px = 609;
static const int color_panel_width_px = 600;
static const int arrangement_panel_width_px = 585;
// The Display tab's right column and its first offset from the panel's top.
static const int column_left_px = 223;
static const int first_group_top_px = 16;
// The groups' heights in the nib. finishSetup: stacks them without gaps.
static const int best_for_group_px = 42;
static const int resolution_group_px = 129;
// What opens under Scaled covers this much of the group below it (syncCollapsed).
static const int resolution_overlap_px = 15;
static const int low_resolution_group_px = 27; // "Show low resolution modes", which the port leaves out
static const int brightness_group_px = 63;
static const int pop_up_group_px = 31;
// Brightness is moved up into the empty rows of the group above it, and what
// follows moves up too, further if its checkbox is missing.
static const int brightness_raise_px = 11;
static const int after_brightness_px = 3;
static const int no_auto_brightness_px = 20;
static const int below_groups_px = 8;
// The first row of the display's picture that shows anything stands here.
static const int picture_top_px = 20;
// The looks-like line is 17 high and has 20 more under it.
static const int looks_like_height_px = 17;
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

namespace
{

// The Color tab's rows (Profile.monitorPanel, tableView:heightOfRow: and
// MyTextFieldCell): the empty name between the display's own profiles and the
// others is a row 3 high with a line, which can't be chosen.
constexpr int separator_role = Qt::UserRole + 2;

class ProfileRows : public TableRows
{
  public:
    ProfileRows(TableList* list, const QColor& line) : TableRows(list), line(line) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const QSize row = TableRows::sizeHint(option, index);
        return index.data(separator_role).toBool() ? QSize(row.width(), 5) : row;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (!index.data(separator_role).toBool())
        {
            TableRows::paint(painter, option, index);
            return;
        }
        painter->fillRect(option.rect.x() + 1, option.rect.y() + 2, option.rect.width() - 2, 1, line);
    }

  private:
    QColor line;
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

    strip = new TabStrip(choices.themeDirectory(),
        choices.themeTable(QStringLiteral("controls")).value(QStringLiteral("tabs")).toMap(), this);
    connect(strip, &QTabBar::currentChanged, this, [this](int index) { selectTab(tab_order[index]); });

    connect(modes, &DisplayModes::changed, this, [this]() {
        // A screen's description, which may name it, comes with its modes.
        applyWindowTitle();
        reloadProfiles();
        showResolution();
        showRefresh();
        showVrr();
        relayout();
    });
    connect(modes, &DisplayModes::modeKept, this, [this](const QString&, const ScreenMode&) {
        showResolution();
        showRefresh();
        showVrr();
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

// A right-aligned label. Its geometry ends where its words do, 2 before the
// nib's frame.
static QLabel* column_label(const QString& text, QWidget* page)
{
    auto* label = new Words(text, baseline_px, line_px, page);
    label->setAlignment(Qt::AlignRight);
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
    looks_like = new Words(QString(), small_baseline_px, small_line_px, display_page);
    looks_like->setAlignment(Qt::AlignHCenter);
    looks_like->setEnabled(false);
    looks_like->setFont(scaled_font(looks_like->font(), small_words_scale));

    resolution_label = column_label(word("display_resolution", "Resolution:"), display_page);
    best_for = new RadioButton(word("display_best_for", "Best for display"), display_page);
    scaled = new RadioButton(word("display_scaled", "Scaled"), display_page);
    auto* radios = new QButtonGroup(display_page);
    radios->addButton(best_for);
    radios->addButton(scaled);
    resolution_list = new TableList(choices, display_page);
    resolution_buttons = new ResolutionButtons(choices, words, display_page);

    connect(best_for, &QRadioButton::clicked, this, [this]() {
        expanded = false;
        if (isDense())
        {
            writeScale(QStringLiteral("auto"));
        }
        else if (pickedScreen() != nullptr)
        {
            modes->chooseBest(pickedScreen()->name());
        }
        showResolution();
        relayout();
    });
    connect(scaled, &QRadioButton::clicked, this, [this]() {
        // Only opens the sizes; the screen stays as it is until one is chosen.
        expanded = true;
        if (option_down)
        {
            sizes_as_list = !sizes_as_list;
        }
        showResolution();
        relayout();
    });
    connect(resolution_buttons, &ResolutionButtons::picked, this, &DisplayPane::chooseStop);
    connect(resolution_buttons, &ResolutionButtons::pointedAt, this, &DisplayPane::showLooksLike);
    connect(resolution_list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const QScreen* screen = pickedScreen();
        if (screen == nullptr || item == nullptr)
        {
            return;
        }
        expanded = true;
        if (isDense())
        {
            chooseStop(resolution_list->row(item));
            return;
        }
        modes->chooseMode(screen->name(), item->data(Qt::UserRole).value<ScreenMode>(), this);
    });

    brightness_label = column_label(word("display_brightness", "Brightness:"), display_page);
    brightness = new QSlider(Qt::Horizontal, display_page);
    brightness->setRange(5, 100);
    follow_slider(brightness, brightness_step_ms, [this](int percent) { set_backlight_percent(backlight, percent); });
    auto_brightness = new CheckBox(word("display_auto_brightness", "Automatically adjust brightness"), display_page);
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
    profile_list = new TableList(choices, color_page);
    profile_list->setGeometry(11, 40, 300, 192);
    const QVariantMap list_looks =
        choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("notifications")).toMap();
    profile_list->setItemDelegate(
        new ProfileRows(profile_list, settings_toolbar::read_color(list_looks.value(QStringLiteral("group_line_color")),
                                          profile_list->palette().color(QPalette::Mid))));
    // tableViewSelectionDidChange: selecting a row applies the profile at
    // once; there is no Apply button in the original either.
    connect(profile_list, &QListWidget::currentRowChanged, this, [this](int row) { applyProfileRow(row); });

    profile_filter = new CheckBox(word("display_filter_profiles", "Show profiles for this display only"), color_page);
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
        auto* button = new PushButton(word(key, fallback), choices.themeDirectory(),
            choices.themeTable(QStringLiteral("controls")).value(QStringLiteral("button")).toMap(), color_page);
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

    arrangement = new ScreenArrangement(
        choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("display")).toMap(), arrangement_page);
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

    mirror_displays = new CheckBox(word("display_mirror_displays", "Mirror Displays"), arrangement_page);
    mirror_displays->setGeometry(4, 282, 118, 18);
    mirror_displays->setChecked(choices.value(QStringLiteral("display"), QStringLiteral("mirror_displays")).toBool());
    connect(mirror_displays, &QCheckBox::toggled, this, [this](bool on) {
        choices.set(QStringLiteral("display"), QStringLiteral("mirror_displays"), on);
        modes->applyChanges();
    });
}

void DisplayPane::buildBottomRows()
{
    airplay_label = new Words(word("display_airplay", "AirPlay Display:"), baseline_px, line_px, this);
    airplay_list = new PopUpMenu(pop_up_looks(choices), this);
    airplay_list->addItem(word("display_airplay_off", "Off"), QStringLiteral("off"));
    airplay_list->addItem(word("display_airplay_none", "No Devices Detected"), QString());
    set_item_enabled(airplay_list, 1, false); // disabled, as the nib's item is
    connect(airplay_list, qOverload<int>(&QComboBox::activated), this, [this]() {
        // No AirPlay stack on Linux; the row stands as the reference shows
        // it, with nothing to connect to.
        qWarning("darwinism-settings: AirPlay displays have no backend");
    });
    overscan = new CheckBox(word("display_overscan", "Overscan correction"), this);
    overscan->hide(); // only with an AirPlay device selected, as updateOverscanCheckbox does

    mirror_menu =
        new CheckBox(word("display_mirror_menu", "Show mirroring options in the menu bar when available"), this);
    const QVariant mirror_held = choices.value(QStringLiteral("display"), QStringLiteral("mirror_menu"));
    mirror_menu->setChecked(mirror_held.isValid() ? mirror_held.toBool() : true);
    connect(mirror_menu, &QCheckBox::toggled, this,
        [this](bool on) { choices.set(QStringLiteral("display"), QStringLiteral("mirror_menu"), on); });

    bottom_button = new PushButton(word("display_gather_windows", "Gather Windows"), choices.themeDirectory(),
        choices.themeTable(QStringLiteral("controls")).value(QStringLiteral("button")).toMap(), this);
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
        QDirIterator it(
            directory, {QStringLiteral("*.icc"), QStringLiteral("*.icm")}, QDir::Files, QDirIterator::Subdirectories);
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
    std::sort(found.begin(), found.end(), [](const IccProfile& one, const IccProfile& other) {
        return QString::localeAwareCompare(one.name, other.name) < 0;
    });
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

    // The display's own profiles, a separator, and the others; those are left
    // out while only this display's are wanted. The first row is the display
    // itself: OS X makes it a profile from its EDID, which is what a screen
    // without a profile shows here.
    profile_list->clear();
    internal_select = true;
    const auto addSeparator = [&]() {
        auto* item = new QListWidgetItem(QString(), profile_list);
        item->setData(separator_role, true);
        item->setFlags(Qt::NoItemFlags);
    };
    const auto addProfile = [&](const QString& name, const QString& path) {
        auto* item = new QListWidgetItem(name, profile_list);
        item->setData(Qt::UserRole, path);
        item->setToolTip(path.isEmpty() ? QString() : tildePath(path));
    };
    if (screen != nullptr)
    {
        addProfile(titleOf(screen), QString());
    }
    QList<IccProfile> others;
    for (const IccProfile& profile : found)
    {
        if (matches(profile))
        {
            addProfile(profile.name, profile.path);
        }
        else if (!filter)
        {
            others.append(profile);
        }
    }
    if (!others.isEmpty())
    {
        addSeparator();
    }
    for (const IccProfile& profile : others)
    {
        addProfile(profile.name, profile.path);
    }

    // The current profile: the session config's assignment (the ColorSync
    // device lookup has no Linux counterpart yet), matched by real path and
    // marked only by the row selection, as the original marks it.
    const QString current_path =
        screen != nullptr ? modes->screenValue(screen->name(), QStringLiteral("profile")) : QString();
    int current_row = current_path.isEmpty() && profile_list->count() > 0 ? 0 : -1;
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
            if (others.isEmpty())
            {
                addSeparator();
            }
            addProfile(current.name, current.path);
            current_row = profile_list->count() - 1;
            current_profile_path = current.path;
            current_profile_name = current.name;
        }
    }
    // A profile that is gone leaves the screen as it is without one.
    if (current_row < 0 && profile_list->count() > 0)
    {
        current_row = 0;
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
    // makeProfileForDisplay:, through the session's config. The row chosen
    // already is the one in use.
    const QString path = item->data(Qt::UserRole).toString();
    if (path == modes->screenValue(screen->name(), QStringLiteral("profile")))
    {
        return;
    }
    modes->writeScreenValue(screen->name(), QStringLiteral("profile"), path);
    modes->applyChanges();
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
    // The display's own row stands for no file.
    open_profile_button->setEnabled(!current_profile_path.isEmpty());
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

    // While the screens mirror each other there is one to be seen, but the way
    // back stays open.
    const bool several = found.size() > 1 || modes->mirroring();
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
    if (picked != name)
    {
        expanded = false;
        sizes_as_list = false;
    }
    picked = name;
    arrangement->setPicked(name);
    applyWindowTitle();
    showResolution();
    showBrightness();
    showRefresh();
    showRotation();
    showVrr();
    showLooksLike(-1);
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
}

bool DisplayPane::isDense() const
{
    const QScreen* screen = pickedScreen();
    if (screen == nullptr)
    {
        return false;
    }
    // More Space draws a dense screen at 1, which leaves only the choice to tell.
    const QString own = modes->screenValue(screen->name(), QStringLiteral("scale"));
    return screen->devicePixelRatio() > 1.0 || (!own.isEmpty() && own != QLatin1String("auto"));
}

bool DisplayPane::inDefaultMode() const
{
    if (isDense())
    {
        return scaleValue() == QLatin1String("auto");
    }
    const ModedScreen* shown = modes->screenNamed(picked);
    return shown == nullptr || DisplayModes::isBest(*shown);
}

void DisplayPane::chooseStop(int stop)
{
    expanded = true;
    writeScale(QString::number(DisplayModes::scaleStops()[stop]));
    showResolution();
    relayout();
}

// How much room the screen has if it is drawn at `scale`.
static QSize sizeAt(const QScreen& screen, double scale)
{
    const QSizeF native = QSizeF(screen.size()) * screen.devicePixelRatio();
    return (native / scale).toSize();
}

// Whether a program's picture has to be scaled for the screen at `scale`.
static bool slowerAt(double scale)
{
    return std::abs(scale - std::round(scale)) > 0.001;
}

void DisplayPane::showResolution()
{
    const QScreen* screen = pickedScreen();
    const ModedScreen* shown = screen != nullptr ? modes->screenNamed(screen->name()) : nullptr;
    const bool dense = isDense();
    const bool has_modes = shown != nullptr && !shown->modes.isEmpty();
    const bool present = dense || has_modes;
    const bool opened = present && (expanded || !inDefaultMode());

    resolution_label->setVisible(present);
    best_for->setVisible(present);
    scaled->setVisible(present);
    (opened ? scaled : best_for)->setChecked(true);
    const bool as_pictures = dense && !sizes_as_list && resolution_buttons->usable();
    resolution_buttons->setVisible(opened && as_pictures);
    resolution_list->setVisible(opened && !as_pictures);

    resolution_list->clear();
    if (dense)
    {
        // The stop nearest to what the screen is drawn at.
        const double current =
            scaleValue() == QLatin1String("auto") ? screen->devicePixelRatio() : scaleValue().toDouble();
        const QList<double>& stops = DisplayModes::scaleStops();
        int nearest = 0;
        for (int stop = 0; stop < stops.size(); stop++)
        {
            const QSize looks = sizeAt(*screen, stops[stop]);
            resolution_list->addItem(QStringLiteral("%1 × %2").arg(looks.width()).arg(looks.height()));
            if (std::abs(stops[stop] - current) < std::abs(stops[nearest] - current))
            {
                nearest = stop;
            }
        }
        resolution_list->setCurrentRow(nearest);
        resolution_buttons->setChosen(nearest);
        resolution_buttons->setWarning(slowerAt(stops[nearest]));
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

void DisplayPane::showLooksLike(int stop)
{
    const QScreen* screen = pickedScreen();
    const bool shown = screen != nullptr && isDense() && stop >= 0;
    looks_like->setVisible(shown);
    resolution_buttons->setWarning(
        slowerAt(DisplayModes::scaleStops()[shown ? stop : qMax(0, resolution_buttons->chosen())]));
    if (!shown)
    {
        return;
    }
    const double scale = DisplayModes::scaleStops()[stop];
    const QSize size = sizeAt(*screen, scale);
    // The panel's own pixels are what they are, and look like nothing else.
    const QString format = scale == 1.0 ? QStringLiteral("%1 × %2") : word("display_looks_like", "Looks like %1 × %2");
    looks_like->setText(format.arg(size.width()).arg(size.height()));
}

// The first row of the picture's frame that shows something, looked for in
// every tenth column as finishSetup: does; 0 without a picture.
static int first_visible_row(const QPixmap& drawn)
{
    const QImage image = drawn.toImage();
    const QSizeF size = drawn.deviceIndependentSize();
    for (int row = 0; row < image.height(); row++)
    {
        for (int column = 0; column < image.width(); column += 10)
        {
            if (qAlpha(image.pixel(column, row)) > 0.2 * 255)
            {
                return qRound((picture_size.height() - size.height()) / 2 + row / drawn.devicePixelRatio());
            }
        }
    }
    return 0;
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
        picture_first_row = 0;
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
        drawn =
            drawn.scaled(qRound(side * density), qRound(side * density), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        drawn.setDevicePixelRatio(density);
    }
    picture->setPixmap(drawn);
    picture_first_row = first_visible_row(drawn);
}

void DisplayPane::relayout()
{
    const QList<QScreen*> screens = QGuiApplication::screens();
    const bool several = screens.size() > 1 || modes->mirroring();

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

    if (strip->count() != tab_titles.size())
    {
        const QSignalBlocker quiet(strip);
        while (strip->count() > 0)
        {
            strip->removeTab(0);
        }
        for (const QString& title : tab_titles)
        {
            strip->addTab(title);
        }
    }
    {
        const QSignalBlocker quiet(strip);
        strip->setCurrentIndex(int(tab_order.indexOf(current_tab)));
    }
    const QSize strip_size = strip->sizeHint();
    strip->setGeometry((page_width_px - strip_size.width()) / 2, content_box.y() + 1 - strip_size.height() / 2,
        strip_size.width(), strip_size.height());

    // The Display panel's height, with room for everything it may show, so
    // that choosing Scaled does not move the window. Own flags, not
    // isVisible(): the pane lays itself out while it is still hidden (built
    // before the window shows), and isVisible() also asks the ancestors, so
    // every group would read as hidden.
    int groups_height = first_group_top_px + (best_for->isHidden() ? 0 : best_for_group_px + resolution_group_px) +
                        (brightness->isHidden() ? 0 : brightness_group_px) + below_groups_px;
    for (const QWidget* pop_up :
        {static_cast<QWidget*>(refresh_list), static_cast<QWidget*>(rotation_list), static_cast<QWidget*>(vrr_list)})
    {
        groups_height += pop_up->isHidden() ? 0 : pop_up_group_px;
    }
    const int picture_top = picture_top_px - picture_first_row;
    const int display_panel_height =
        std::max(groups_height, picture_top + picture_size.height() + looks_like_height_px);

    // One height for all tabs, the tallest panel's (secondaryInit), so the
    // window stays as it is when another tab is chosen.
    const int panel_height =
        std::max({display_panel_height, color_panel_height_px, several ? arrangement_panel_height_px : 0});
    box_height = panel_height + box_overhead_px;
    page_height = content_box.y() + box_height + below_box_px;

    // The tab pages, all from the same top.
    const int box_bottom = content_box.y() + box_height;
    const int panel_top = content_box.y() + panel_in_box_px;
    display_page->setGeometry(panel_left_px, panel_top, display_panel_width_px, display_panel_height);
    color_page->setGeometry(panel_left_px, panel_top, color_panel_width_px, color_panel_height_px);
    arrangement_page->setGeometry(panel_left_px, panel_top, arrangement_panel_width_px, arrangement_panel_height_px);
    display_page->setVisible(current_tab == tab_display);
    color_page->setVisible(current_tab == tab_color);
    arrangement_page->setVisible(current_tab == tab_arrangement && several);

    // The Display tab's right column, stacked from the panel's top.
    int y = first_group_top_px;
    if (!best_for->isHidden())
    {
        resolution_label->setGeometry(column_left_px - 3, y + 2, 108 - label_inset_px, 17);
        best_for->setGeometry(column_left_px + 110, y + 2, 266, 18);
        scaled->setGeometry(column_left_px + 110, y + 22, 266, 18);
        y += best_for_group_px;
        resolution_list->setGeometry(column_left_px + 132, y + 7, 226, 107);
        resolution_buttons->move(column_left_px, y);
        if (!resolution_list->isHidden() || !resolution_buttons->isHidden())
        {
            y += resolution_group_px - resolution_overlap_px;
        }
    }
    if (!brightness->isHidden())
    {
        y += (isDense() ? low_resolution_group_px : 0) - brightness_raise_px;
        brightness_label->setGeometry(column_left_px - 3, y + 8, 108 - label_inset_px, 17);
        brightness->setGeometry(column_left_px + 114, y + 7, 246, 21);
        auto_brightness->setGeometry(column_left_px + 114, y + 32, 277, 18);
        y += brightness_group_px + after_brightness_px - (auto_brightness->isHidden() ? no_auto_brightness_px : 0);
    }
    if (!rotation_list->isHidden())
    {
        rotation_label->setGeometry(column_left_px - 3, y + 3, 108 - label_inset_px, 17);
        rotation_list->setGeometry(column_left_px + 109, y, 252, 26);
        y += pop_up_group_px;
    }
    if (!refresh_list->isHidden())
    {
        refresh_label->setGeometry(column_left_px - 3, y + 2, 108 - label_inset_px, 17);
        refresh_list->setGeometry(column_left_px + 109, y - 1, 252, 26);
        y += pop_up_group_px;
    }
    if (!vrr_list->isHidden())
    {
        // "Variable refresh rate:" is wider than the usual 108 px label, so
        // the box grows leftwards from the same right edge.
        const int width = vrr_label->fontMetrics().horizontalAdvance(vrr_label->text()) + 1;
        vrr_label->setGeometry(column_left_px + 105 - label_inset_px - width, y + 3, width, 17);
        vrr_list->setGeometry(column_left_px + 109, y, 252, 26);
    }

    picture->setGeometry(8, picture_top, picture_size.width(), picture_size.height());
    // Up to the picture's empty last rows, or under it for another display.
    const bool built_in = pickedScreen() != nullptr && is_built_in(pickedScreen()->name());
    looks_like->setGeometry(21, picture_top + picture_size.height() - (built_in ? 29 : -10), 201, looks_like_height_px);

    // Below the box: the AirPlay row, the mirroring checkbox, the buttons.
    airplay_label->setGeometry(19 + label_inset_px, box_bottom + 19, 100, 17);
    airplay_list->setGeometry(124, box_bottom + 16, 222, 26);
    overscan->setGeometry(359, box_bottom + 19, 148, 18);
    mirror_menu->setGeometry(18, box_bottom + 52, 372, 18);
    bottom_button->setGeometry(479, box_bottom + 47, 142, 32);
    help_button->setGeometry(625, box_bottom + 50, 25, 25);
    bottom_button->setVisible(screens.size() > 1 || option_down);

    updateGeometry();
    // The page's layout request refits the window to the new height, as it
    // does for a pane that grows while shown.
    update();
}

void DisplayPane::selectTab(Tab tab)
{
    // A page that hides passes the keyboard on as Tab would, which marks the
    // control it reaches.
    strip->setFocus(Qt::OtherFocusReason);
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
    QStylePainter painter(this);
    // The tab view's box; its strip is a tab bar of its own over the top edge.
    QStyleOptionTabWidgetFrame box;
    box.initFrom(this);
    box.rect = QRect(content_box.x(), content_box.y(), content_box.width(), box_height);
    box.lineWidth = style()->pixelMetric(QStyle::PM_DefaultFrameWidth, nullptr, this);
    box.shape = QTabBar::RoundedNorth;
    painter.drawPrimitive(QStyle::PE_FrameTabWidget, box);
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
    // moveWindowsTo: brings this pane's windows on the other screens, one for
    // each, to this one. Here the pane has a single window, which is here.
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
