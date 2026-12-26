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
// root. The framework inventory asks ldconfig for its public cache when that
// tool is available. A fact that cannot be found out leaves its row out, as a
// Mac leaves out the rows a machine cannot tell.

#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

class Session;

// One line of an item's rows: what the row is called and what it says.
struct ReportRow
{
    QString label;
    QString value;
    // A key standing on a line of its own rather than a row with a value,
    // such as "Displays:" under a card. Child names such as "Color LCD:" are
    // ReportItem names attached with group_row, not flattened bold rows.
    bool heading = false;
    // Legacy flattened-title flag, retained for older synthetic reporters.
    bool bold = false;
    // Legacy flattened indentation. New recursive text uses ReportItem's
    // group_row instead, so separate objects never share a tab measurement.
    int indent = 0;
    // The reporter's SPProperties.plist _detailLevel. The default keeps the
    // row at both levels exposed by Show Less/Show More Information.
    int detail_level = -1;
};

// One thing in a part's list, such as one DIMM or one network interface.
struct ReportItem
{
    QString name;
    QList<ReportRow> rows;
    // For a part that lists its items as a tree (USB's buses and what hangs
    // off them), the items it sits under, outermost first.
    QStringList trail;
    // SPDocument has two recursive paths. group_row >= 0 attaches this child
    // to an array-of-dictionaries value at that row (rich +20, plain +4,
    // isUnit=true). group_row < 0 is the final _items collection (rich +40,
    // plain +4, isUnit=false) and is also the outline's visible child tree.
    QList<ReportItem> children;
    int group_row = -1;
    // Whether this dictionary has its own final `_items` key. This is not the
    // same as having children: a present-but-empty array still selects the
    // outline path in SPWindowController, while an absent key selects text.
    // Array-of-dictionaries properties such as spdisplays_ndrvs never set it.
    // A reporter with unrecovered metadata uses false as an absent fallback;
    // that is a documented limitation, not proof about the original dictionary.
    bool has_items = false;
    // A top-level report uses its data-type title and bold 13 pt face; a named
    // item uses the bold 11 pt face and isUnit-dependent blank line.
    bool report_root = false;
};

// A part of a section, as the window's sidebar lists it ("Graphics/Displays",
// "Storage", "Applications").
struct ReportPart
{
    QString name;
    QList<ReportItem> items;
    // What the list of this part's items is headed, as a Mac heads it: "Video
    // Card" over the cards of Graphics/Displays, "USB Device Tree" over its
    // buses. The part's own name when a Mac names it nothing else.
    QString column;
    // More columns beside that one, by the labels of the rows they show:
    // Type, Bus and Slot beside each video card.
    QStringList extra_columns;
    // The line the part says when it has nothing to list, as a Mac's reporters
    // say one ("No FireWire ports were found.", SPFireWireReporter's
    // no_info_found) rather than leaving the part out of the window.
    QString note;
    // The reporter bundle's SPDetailLevel. Mavericks' full level is 1 and the
    // level selected by Show Less Information is 0.
    int detail_level = -1;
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

    // The categories visible at this SPDocument detail level. The default is
    // Mavericks' full level, 1; Show Less Information selects level 0.
    QList<ReportSection> sections(int detail_level = 1) const;
    // The model name Mavericks puts in the window title (for example MacBook
    // Pro), which is distinct from the computer's host name in the path bar.
    QString computerName() const;
    // The board's serial number, without the placeholder strings that some
    // boards and virtual machines report. Speak Serial Number uses this value.
    QString serialNumber() const;
    // Flat, name-sorted report roots for SPDocument's plain/rich export. A
    // nonnegative section index limits the roots; a part index selects one
    // reporter alone, as printOperationWithSettings:error: does.
    QList<ReportItem> textReports(int detail_level = 1, int section_index = -1, int part_index = -1) const;
    // plainTextRepresentationForDataTypes:, including reportHeader. This feeds
    // the port's additional --text option and its current TXT shortcut; the
    // original GUI Save maps this representation to UTF-16, not UTF-8.
    QString as_text(int detail_level = 1, int section_index = -1, int part_index = -1) const;
    QString hostName() const;
    QDateTime timestamp() const;

  private:
    QList<ReportSection> built;
    QString machine_name;
    QString serial_number;
    QString host_name;
    QDateTime report_timestamp;
};
