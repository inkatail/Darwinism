// SPSupport's SPDocument text representations. Plain text and rich text are
// deliberately separate: the former uses literal spaces, the latter uses
// per-object paragraph tabs and point indentation.

#pragma once

#include "report.hpp"

#include <QDateTime>
#include <QFont>
#include <QList>
#include <QString>

class QTextDocument;

namespace ReportText
{

// Flat report roots for plain/rich export, sorted by their localized names as
// SPDocument::dataTypes does. GUI section/part order is intentionally separate.
QList<ReportItem> textReports(const QList<ReportSection>& sections,
    int section_index = -1, int part_index = -1);

// reportHeader: local_host_name, localized short date/time, then three LFs.
QString header(const QString& host_name, const QDateTime& timestamp);

// _stringForItem:dataType:indentation:isUnit:, including its literal formats.
QString plainItem(const ReportItem& item, int indentation = 0, bool is_unit = false);

// _attributedStringForItem:dataType:indentation:isUnit:. The base font is the
// regular 13 pt reference face; keys, values and named item titles use 11 pt.
void appendRichItem(QTextDocument& document, const ReportItem& item,
    const QFont& base_font, qreal indentation = 0.0, bool is_unit = false);

// richTextRepresentationForDataTypes:: reportHeader + attributed reports.
void appendRichRepresentation(QTextDocument& document, const QList<ReportItem>& reports,
    const QString& host_name, const QDateTime& timestamp, const QFont& base_font);

} // namespace ReportText
