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
#include <QString>

#include "report.hpp"

class QPlainTextEdit;
class QSplitter;
class QTableWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class Session;

class SystemInformationWindow : public QMainWindow
{
    Q_OBJECT

  public:
    explicit SystemInformationWindow(const Session& session);

    // Writes the whole report where the person asks for it; returns what went
    // wrong, else empty.
    QString saveReport();
    // The whole report as text, as Save… writes it.
    QString reportText() const;
    // Chooses a part of the report by its name, as a click in the sidebar does:
    // "Storage", "Applications". Does nothing for a name the report lacks.
    void selectPart(const QString& name);

  private:
    // Fills the sidebar from the report, keeping the place chosen.
    void buildSidebar();
    // Shows a section's overview or a part's items.
    void showSection(QTreeWidgetItem* section);
    void showPart(QTreeWidgetItem* part);
    // Shows one item's rows under the Contents list, and the way to it.
    void showItem(int index);
    void refreshReport();

    const Session& session;
    Report report;
    QTreeWidget* sidebar = nullptr;
    QTreeWidget* contents = nullptr;
    QPlainTextEdit* details = nullptr;
    QWidget* path_bar = nullptr;
    QSplitter* side_splitter = nullptr;
    QSplitter* items_splitter = nullptr;

    // Where in the report the window stands: the section and its part, and the
    // items shown in the Contents list.
    QTreeWidgetItem* chosen = nullptr;
    QList<ReportItem> shown_items;
    QString shown_title;
};
