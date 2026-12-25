// What OS X 10.9's System Information says about a machine: the sections its
// window lists on the left (Hardware, Network, Software), the items each of
// them holds, and the rows of each item.
//
// The shape is Mavericks' own (SPPlatformReporter and its fellows): a section
// opens on an overview item, and each part under it lists its items; choosing
// an item shows its rows under them, one "label   value" line each.
//
// Everything is read from files any user may read (/proc, /sys, udev's notes,
// /etc/os-release), from the toolkit's own answers about the screens and the
// network, and from the desktop's tree of .desktop entries; nothing here needs
// root or starts a program. A fact that cannot be found out leaves its row
// out, as a Mac leaves out the rows a machine cannot tell.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

class Session;

// One line of an item's rows: what the row is called and what it says.
struct ReportRow
{
    QString label;
    QString value;
    // A paragraph set apart under the rows, as a Mac sets the memory slots'
    // own words apart from the table.
    bool paragraph = false;
};

// One thing in a part's list, such as one DIMM or one network interface.
struct ReportItem
{
    QString name;
    QList<ReportRow> rows;
    // For a part that lists its items as a tree (USB's buses and what hangs
    // off them), the items it sits under, outermost first.
    QStringList trail;
    QList<ReportItem> children;
};

// A part of a section, as the window's sidebar lists it ("Graphics/Displays",
// "Storage", "Applications").
struct ReportPart
{
    QString name;
    QList<ReportItem> items;
    // The title of the list of this part's items, as a Mac names it: "USB
    // Device Tree" over a tree, "Contents" otherwise.
    QString column;
};

// A section of the report: its own overview, and the parts under it.
struct ReportSection
{
    QString name;
    QList<ReportItem> overview;
    QList<ReportPart> parts;
};

class Report
{
  public:
    // Gathers everything now; a second call gathers nothing new.
    explicit Report(const Session& session);

    QList<ReportSection> sections() const;
    // The whole report as text, as "System Report" saves and prints it.
    QString as_text() const;

  private:
    QList<ReportSection> built;
};
