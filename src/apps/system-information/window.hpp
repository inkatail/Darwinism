// OS X 10.9's System Information window (SystemProfiler), as Mavericks lays it
// out: the report's sections down the left, the items of the chosen part in
// the Contents list at the top right, and the chosen item's own rows under it,
// with the path to it along the window's bottom edge (SPWindow.nib).
//
// It shows what this machine can tell: the same sections and the same rows,
// read from the files any user may read.

#pragma once

#include <QList>
#include <QMainWindow>
#include <QPointer>
#include <QString>
#include <QStringList>

#include "report.hpp"

class QAction;
class QBoxLayout;
class QDialog;
class QEvent;
class QLabel;
class QLineEdit;
class QShowEvent;
class QSplitter;
class QStyledItemDelegate;
class QTextEdit;
class QTextToSpeech;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class Session;

struct SystemInformationWindowTestAccess;

class SystemInformationWindow : public QMainWindow
{
    Q_OBJECT

    friend struct SystemInformationWindowTestAccess;

  public:
    explicit SystemInformationWindow(const Session& session);

    // Writes the whole report where the person asks for it; returns what went
    // wrong, else empty.
    QString saveReport();
    // The whole report as plain text for the port's current TXT/--text path.
    // Original GUI Save uses this representation with UTF-16 encoding.
    QString reportText() const;
    // Chooses a part of the report by its name, as a click in the sidebar does:
    // "Storage", "Applications". Does nothing for a name the report lacks.
    void selectPart(const QString& name);

  protected:
    // A Mac opens its window with the keys in the list of items, not in the
    // sections, so the window hands them over once it stands in front.
    void showEvent(QShowEvent* event) override;
    // A Mac greys the choice in its lists while the window is not the one in
    // front; both lists are asked again whenever that changes.
    void changeEvent(QEvent* event) override;
    // NSPathCell recalculates its component widths when the bar changes size.
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    // The menus Mavericks' System Information has, in its order and under its
    // own words.
    void buildMenus();
    // Asks for the words to find, then finds them; and steps to the next or the
    // last one in the report, round its end as a Mac's find does.
    void findInReport(bool forward);
    void findStep(bool forward);
    // Shows the print panel with Mavericks' Current section/Entire report
    // choice, and updates the detail-level item as its menu opens.
    void printReport();
    void updateDetailAction();
    void updateEditActions();
    void updateFindActions();
    QLineEdit* editLine() const;
    // NSTextView and SPWindowController both validate Speech from the text and
    // the synthesizer's current state, rather than leaving it permanently grey.
    void initializeSpeech();
    void updateSpeechActions();
    void speakText(const QString& text);
    // Fills the sidebar from the report, keeping the place chosen.
    void buildSidebar();
    // Shows a section's overview or a part's items.
    void showSection(QTreeWidgetItem* section);
    void showPart(QTreeWidgetItem* part);
    // Fills the Contents list with these items, a tree of them where they have
    // children, and remembers each by its place in shown_items.
    void fillContents(const QList<ReportItem>& items, QTreeWidgetItem* parent);
    // Sorts only the top-level report objects, preserving every child array's
    // reporter order. resetContentsSort restores the initial LTR display state.
    void sortContents(int column, Qt::SortOrder order);
    void resetContentsSort();
    // Numbers the rows in the order they stand in the list, so that the stripes
    // of a Mac's table fall on every second one however the list is sorted.
    void numberRows();
    // SPWindowController's text-versus-outline condition. Kept pure so empty,
    // single, present-empty and multiple-item reports can be tested without
    // depending on the machine's hardware.
    static bool shouldUseTextView(int column_count, const QList<ReportItem>& items);
    // Shows the selected Contents rows in visual order, or one programmatic
    // selection, and updates the path to the current row.
    void showItem(int index);
    // Appends every supplied item to one cleared text storage, then resets the
    // selection to {0,0}. An empty list displays the reporter's note instead.
    void showItems(const QList<ReportItem>& items, int path_index);
    void showDetails(const ReportItem& item);
    void showPath(int index);
    void updatePathWidths();
    void refreshReport();

    const Session& session;
    Report report;
    QTreeWidget* sidebar = nullptr;
    QTreeWidget* contents = nullptr;
    // Draws the rows of the Contents list; it steps them in for a part whose
    // items open, and sets them flush under the column's name for one that does
    // not, as showPart tells it.
    QStyledItemDelegate* contents_rows = nullptr;
    // What Find last looked for, and the Copy of the Edit menu, which is only
    // there when there is something chosen to copy.
    QString find_term;
    QPointer<QDialog> find_panel;
    QAction* cut_action = nullptr;
    QAction* copy_action = nullptr;
    QAction* paste_action = nullptr;
    QAction* delete_action = nullptr;
    QAction* select_all_action = nullptr;
    QAction* detail_action = nullptr;
    QAction* find_selection_action = nullptr;
    QAction* speak_serial_action = nullptr;
    QAction* hide_others_action = nullptr;
    QAction* show_all_action = nullptr;
    QAction* about_mac_action = nullptr;
    QAction* context_start_speaking_action = nullptr;
    QAction* context_stop_speaking_action = nullptr;
    QTextToSpeech* speech = nullptr;
    int detail_level = 1;
    // The list that had keys before a menu popup took them, for Copy and
    // Select All while the Edit menu is open.
    QTreeWidget* list_with_focus = nullptr;
    QPointer<QLineEdit> line_with_focus;
    bool report_with_focus = true;
    // The report's text view, a MacReportText in window.cpp.
    QTextEdit* details = nullptr;
    QWidget* path_bar = nullptr;
    QBoxLayout* path_steps = nullptr;
    QLabel* path_computer = nullptr;
    QList<QToolButton*> path_buttons;
    // One entry per button; entry zero is null and every later entry is the
    // separator immediately before that button.
    QList<QLabel*> path_separators;

    // Where in the report the window stands: the section and its part, and the
    // items shown in the Contents list.
    QTreeWidgetItem* chosen = nullptr;
    QString shown_section;
    QString shown_part;
    // The line the part in front of the person says about having nothing to
    // list, if it is one of those.
    QString shown_note;
    QList<ReportItem> shown_items;
    // The labels of the columns the Contents list shows beside the names, and
    // whether it is there at all (a section's own page has no list).
    QStringList shown_columns;
    bool list_shown = false;
    bool first_show = true;
};
