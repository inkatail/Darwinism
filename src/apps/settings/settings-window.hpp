// The settings window: an overview of the panes (overview.hpp) and one pane
// at a time, with back and forward and a search field, and the menus a Mac's
// System Preferences has. The config's [settings] panes
// and [settings.words] say which panes there are.

#pragma once

#include <QList>
#include <QMainWindow>
#include <QMap>
#include <QPair>
#include <QPointer>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class Choices;
class DockMenu;
class Overview;
class QAbstractButton;
class QAction;
class QLineEdit;
class QPixmap;
class QVariantAnimation;
class SearchResults;
class QStackedWidget;
class QTimer;
class QToolButton;

namespace settings_toolbar
{
class HistoryPair;
}

class SettingsWindow : public QMainWindow
{
    Q_OBJECT

  public:
    explicit SettingsWindow(Choices& choices);
    ~SettingsWindow() override;

    // Does nothing for a name the window has no pane for.
    void showPane(const QString& name);
    void showOverview();

    // The panes not hidden, by title: { name, title } each, as the View menu
    // and the Dock's menu list them.
    static QList<QPair<QString, QString>> shownPanes(const Choices& choices);
    // The icon name of the pane called `name`; empty for one there isn't.
    static QString paneIcon(const QString& name);

  protected:
    // Tells a Dock started since then of the menu for it.
    void changeEvent(QEvent* event) override;
    // A pane that grows or shrinks while shown (a row appearing later) refits the window.
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    // On the overview, typing a pane's name goes to it.
    void keyPressEvent(QKeyEvent* event) override;

  private:
    // The window takes the shown page's height.
    void fitHeight();
    // With [animation.settings_page] "resize", a change of page grows or
    // shrinks the window to the new page, as a Mac's System Preferences
    // does, while the page left behind fades out over it.
    void changePage(const QPixmap& leftPage, int leftHeight);
    void endTransition();
    // Null for a name this program does not know.
    QWidget* makePane(const QString& name);
    QWidget* makeKeyboardPane();
    void makeMenus(const QVariantMap& words);

    // Restore Defaults… on a pane asks first (pane-resets.hpp lists what a
    // pane takes back), then makes the panes anew, so they show the desktop's
    // values. OS X's overview has no such button under it, so neither do we.
    void restoreDefaults(const QString& name);
    void remakePane(const QString& name);
    bool askFirst(const QString& question, const QString& note, const QString& button);
    QString word(const char* key, const char* fallback) const;

    Choices& choices;
    QString program_name;
    // [animation.settings_page], see page-motion.hpp.
    QVariantMap page_motion;
    QVariantAnimation* resizing = nullptr;
    // While pages change: pictures of both over the real pages.
    QPointer<QWidget> transition;
    QStackedWidget* pages = nullptr;
    QMap<QString, int> pane_pages;
    QMap<QString, QString> pane_titles;
    // The pane in each page, to be made anew after a reset.
    QMap<QString, QPointer<QWidget>> pane_widgets;
    // [settings.words].
    QVariantMap words;

    // "" is the overview.
    void visit(const QString& name);
    // Back (-1) or forward (1).
    void stepInHistory(int by);
    void showPlace();
    // The toolbar's Show All, which is Done while customizing.
    void showAllOrDone();
    // As Show All, which also ends a search.
    void showAll();
    void updateNavigation();
    // Ticks the open pane in the menus.
    void markPane();

    // Lights the panes the search field's words find, and lists them under it.
    void runSearch();
    // A result chosen: its light blinks, then its pane opens.
    void openResult(const QString& name);

    void makeApplicationMenu();
    // Out of sight, but in the Dock to be brought back.
    void hideProgram();

    // Lays the overview out as [settings] order and hidden_panes say.
    void arrangeOverview();
    void organize(bool alphabetical);
    // Customize…: boxes on the overview's panes say which of them stay, and
    // Show All reads Done until it is over.
    void setCustomizing(bool on);
    void keepPane(const QString& name, bool kept);
    bool alphabetical() const;

    // The text field the Edit menu works on; null if none has the keyboard.
    QWidget* editedField() const;
    void updateEditMenu();

    Overview* overview = nullptr;
    // The theme's own toolbar controls ([settings.toolbar]); else the
    // toolkit's buttons.
    settings_toolbar::HistoryPair* history_pair = nullptr;
    QAbstractButton* show_all_button = nullptr;
    QToolButton* back_button = nullptr;
    QToolButton* forward_button = nullptr;
    QAction* back_action = nullptr;
    QAction* forward_action = nullptr;
    QAction* show_all_action = nullptr;
    QAction* customize_action = nullptr;
    QAction* categories_action = nullptr;
    QAction* alphabetical_action = nullptr;
    QAction* search_action = nullptr;
    QMap<QString, QAction*> pane_actions;
    DockMenu* dock_menu = nullptr;
    // Each with the slot of a text field it stands for.
    QList<QPair<QAction*, const char*>> edit_actions;
    bool customizing = false;
    QLineEdit* search = nullptr;
    SearchResults* results = nullptr;
    QAction* hide_others_action = nullptr;
    // The search field takes the keyboard once, when the window opens, as
    // System Preferences' does; Show All later leaves it with the panes.
    bool search_took_keyboard = false;
    // What was typed on the overview, forgotten half a second after the last key.
    QString typed;
    QTimer* typed_timeout = nullptr;
    QStringList history;
    int history_place = -1;
};
