// The Displays pane as OS X 10.9 has it (docs/re/RE_SPEC_DisplaysPane.md):
// a tab strip of Display, Color and, with several screens, Arrangement,
// drawn as the joined segments Mavericks draws over the tab content's
// border; the AirPlay row and the mirroring checkbox below it; and at the
// bottom the button that reads Gather Windows and, while Option is held,
// Detect Displays.
//
// The pane shows one screen: the main one, or the one picked in the
// Arrangement tab (OS X opens a window per screen; separate windows are
// still open work, so picking here stands in for focusing that window).
// The window takes the screen's name as its title, as System Preferences
// does when this pane is shown.
//
// What the controls write is the session's own config: [display.screens.NAME]
// mode, scale, transform, position; applied by darwinism-reconfigure.

#pragma once

#include <QList>
#include <QRect>
#include <QSize>
#include <QString>
#include <QVariantMap>
#include <QWidget>

#include "icc-profile.hpp"

class Choices;
class DisplayModes;
class QAbstractButton;
class QCheckBox;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QRadioButton;
class QScreen;
class QSlider;
class QTabBar;
class QTimer;
class ResolutionButtons;
class ScreenArrangement;
class TableList;

class DisplayPane : public QWidget
{
    Q_OBJECT

  public:
    DisplayPane(Choices& choices, QWidget* parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    // Watches the Option key everywhere in the program, as OS X's local
    // event monitor does: the bottom button becomes Detect Displays.
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    enum Tab
    {
        tab_display,
        tab_color,
        tab_arrangement
    };

    void buildDisplayTab();
    void buildColorTab();
    void buildArrangementTab();
    void buildBottomRows();
    // Places every control for the screen now shown and the tab now selected,
    // and sizes the page; the window follows through refitHeight().
    void relayout();
    void selectTab(Tab tab);
    // The screens as Qt knows them now; keeps the picked one if it is still
    // there, else falls back to the main one.
    void readScreens();
    void pick(const QString& name);
    QScreen* pickedScreen() const;
    QString mainName() const;
    // The screen's name as the window title and the pane's labels give it.
    QString titleOf(const QScreen* screen) const;
    void applyWindowTitle();
    // Fills the resolution controls for the picked screen: Best for display
    // and Scaled, and what Scaled opens: a dense screen's five sizes as
    // pictures (as a list if Scaled was clicked with Option held, or without
    // the pictures), an ordinary screen's modes as a list.
    void showResolution();
    // Whether the picked screen is chosen a size to look like, not a mode.
    bool isDense() const;
    // Whether the screen shows what Best for display would give it.
    bool inDefaultMode() const;
    void chooseStop(int stop);
    void showBrightness();
    void showRefresh();
    void showRotation();
    void showVrr();
    // "Looks like 1920 × 1080" while a size is pointed at; none for -1.
    void showLooksLike(int stop);
    // The display's picture at the panel's left: the theme's picture for the
    // screen's EDID vendor and product, else the theme's generic one; empty
    // when the theme has no pictures (no import yet) and on the built-in
    // Retina panels the original hides it on.
    void showPicture();
    // Writes the picked screen's scale; "auto" is Best for display.
    void writeScale(const QString& value);
    QString scaleValue() const;
    // The bottom button: Gather Windows, or Detect Displays while Option is
    // held.
    void bottomButtonHit();
    void detectDisplays();
    void setOptionDown(bool down);
    // The Color tab's profiles: the installed monitor profiles in RGB, with
    // the description tag as the row name, grouped around the separator row
    // by the filter checkbox (REA: Profile.monitorPanel, see the spec §5).
    void reloadProfiles();
    // tableViewSelectionDidChange: clicking a row applies the profile at
    // once; the assignment is kept in the session config.
    void applyProfileRow(int row);
    // deleteHit: acts on the profile currently applied to the display, with
    // the alert sheet's confirmation, and only when the file is deletable.
    void deleteCurrentProfile();
    void updateDeleteButton();
    bool filterEnabled() const;
    QString word(const char* key, const char* fallback) const;

    Choices& choices;
    QVariantMap words;
    DisplayModes* modes;

    Tab current_tab = tab_display;
    QTabBar* strip = nullptr;
    QStringList tab_titles;
    QList<Tab> tab_order;

    // The tab pages, children of the pane, placed inside the content box.
    QWidget* display_page = nullptr;
    QWidget* color_page = nullptr;
    QWidget* arrangement_page = nullptr;

    // Display tab, in the page's coordinates.
    QLabel* picture = nullptr;
    QLabel* looks_like = nullptr;
    QLabel* resolution_label = nullptr;
    QRadioButton* best_for = nullptr;
    QRadioButton* scaled = nullptr;
    TableList* resolution_list = nullptr;
    ResolutionButtons* resolution_buttons = nullptr;
    QLabel* brightness_label = nullptr;
    QSlider* brightness = nullptr;
    QCheckBox* auto_brightness = nullptr;
    QLabel* refresh_label = nullptr;
    QComboBox* refresh_list = nullptr;
    QLabel* rotation_label = nullptr;
    QComboBox* rotation_list = nullptr;
    QLabel* vrr_label = nullptr;
    QComboBox* vrr_list = nullptr;

    // Color tab.
    TableList* profile_list = nullptr;
    QCheckBox* profile_filter = nullptr;
    QPushButton* calibrate_button = nullptr;
    QPushButton* open_profile_button = nullptr;
    QPushButton* delete_profile_button = nullptr;
    QList<IccProfile> profiles;
    // The profile currently applied to the picked screen (the config's
    // assignment), whose row the list selects and whose file Delete acts on.
    QString current_profile_path;
    QString current_profile_name;
    // Set while reloadProfiles selects the current row programmatically, so
    // the selection change does not re-apply it.
    bool internal_select = false;

    // Arrangement tab.
    ScreenArrangement* arrangement = nullptr;
    QCheckBox* mirror_displays = nullptr;

    // Below the content box.
    QLabel* airplay_label = nullptr;
    QComboBox* airplay_list = nullptr;
    QCheckBox* overscan = nullptr;
    QCheckBox* mirror_menu = nullptr;
    QPushButton* bottom_button = nullptr;
    QAbstractButton* help_button = nullptr;

    // The empty rows at the top of the picture now shown.
    int picture_first_row = 0;

    QString picked;
    bool option_down = false;
    // Scaled was clicked and its sizes are open though the screen is still at
    // its best one; and whether a dense screen's are a list.
    bool expanded = false;
    bool sizes_as_list = false;
    // The backlight's name under /sys/class/backlight; empty without one.
    QString backlight;
    // The page's height and the content box's, as relayout computed them.
    int page_height = 420;
    int box_height = 297;
    QTimer* read_later = nullptr;
};
