#include "report_text.hpp"

#include <QFontMetricsF>
#include <QLocale>
#include <QTextBlockFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextOption>

#include <algorithm>
#include <cmath>

namespace
{

qreal font_pixels(const QFont& font)
{
    if (font.pixelSize() > 0)
    {
        return font.pixelSize();
    }
    if (font.pointSizeF() > 0.0)
    {
        return font.pointSizeF() * 4.0 / 3.0;
    }
    return 13.0;
}

QFont reference_font(const QFont& base, int point_size)
{
    QFont font(base);
    if (base.pixelSize() > 0)
    {
        font.setPixelSize(qMax(1, qRound(font_pixels(base) * point_size / 13.0)));
    }
    else if (base.pointSizeF() > 0.0)
    {
        font.setPointSizeF(base.pointSizeF() * point_size / 13.0);
    }
    return font;
}

QString plain_item(const ReportItem& item, int indentation, bool is_unit)
{
    QString text;
    const QString indent(qMax(0, indentation), QLatin1Char(' '));
    if (!item.name.isEmpty())
    {
        text += indent + item.name + QLatin1String(":\n");
        // A report root's title format already contains two LFs. A named
        // item's format contains one and adds the second when isUnit is false.
        if (item.report_root || !is_unit)
        {
            text += QLatin1Char('\n');
        }
    }

    bool wrote_row = false;
    for (int row_index = 0; row_index < item.rows.size(); ++row_index)
    {
        const ReportRow& row = item.rows.at(row_index);
        if (row.label.isEmpty())
        {
            continue;
        }
        wrote_row = true;
        // plain key_format = "%@  %@%@\n" and
        // plain value_format = "%@  %@%@ %@\n". The space before a value is
        // literal and is present even when the value is empty.
        text += indent + QLatin1String("  ") + row.label + QLatin1Char(':');
        if (!row.heading)
        {
            text += QLatin1Char(' ') + row.value;
        }
        text += QLatin1Char('\n');

        // An array-of-dictionaries value recurses with isUnit=true.
        for (const ReportItem& child : item.children)
        {
            if (child.group_row == row_index)
            {
                text += plain_item(child, indentation + 4, true);
            }
        }
    }
    if (wrote_row && !is_unit)
    {
        text += QLatin1Char('\n');
    }

    // SPDocument's final _items collection is a separate recursion path. In
    // plain text it also adds four spaces, but passes isUnit=false.
    for (const ReportItem& child : item.children)
    {
        if (child.group_row < 0)
        {
            text += plain_item(child, indentation + 4, false);
        }
    }
    return text;
}

QTextBlockFormat paragraph_format(qreal widest, qreal indentation, qreal gap)
{
    const qreal tab_location = widest + indentation + gap;
    QTextBlockFormat format;
    format.setLeftMargin(tab_location); // NSParagraphStyle.headIndent
    format.setTextIndent(indentation - tab_location); // firstLineHeadIndent
    format.setTabPositions({QTextOption::Tab(widest + gap, QTextOption::LeftTab)});
    return format;
}

void append_blank_line(QTextCursor& cursor)
{
    // lineFeedAttrString carries no title/key attributes of its own.
    cursor.setBlockFormat(QTextBlockFormat());
    cursor.setCharFormat(QTextCharFormat());
    cursor.insertBlock();
}

void append_rich_item(QTextCursor& cursor, const ReportItem& item,
    const QFont& base_font, qreal indentation, bool is_unit)
{
    const qreal scale = font_pixels(base_font) / 13.0;
    const qreal gap = qMax<qreal>(1.0, std::ceil(8.0 * scale));
    const qreal group_step = 20.0 * scale;
    const qreal items_step = 40.0 * scale;
    const QFont small = reference_font(base_font, 11);
    const QFontMetricsF measures(small);

    // SPDocument measures every ordered key in this recursive object,
    // including a key whose value is an array of child dictionaries. Each
    // recursive object gets its own widest key and its own NSTextTab.
    qreal widest = 0.0;
    for (const ReportRow& row : item.rows)
    {
        if (row.label.isEmpty())
        {
            continue;
        }
        const QString key = QLatin1String("  ") + row.label + QLatin1Char(':');
        widest = qMax(widest, measures.horizontalAdvance(key));
    }
    const QTextBlockFormat paragraph = paragraph_format(widest, indentation, gap);

    if (!item.name.isEmpty())
    {
        QFont title_font = item.report_root ? base_font : small;
        title_font.setBold(true);
        QTextCharFormat title_format;
        title_format.setFont(title_font);
        title_format.setFontWeight(QFont::Bold);
        cursor.setBlockFormat(paragraph);
        cursor.setCharFormat(title_format);
        // rich title_format = "%@:\n".
        cursor.insertText(item.name + QLatin1Char(':'));
        cursor.insertBlock();
        if (item.report_root || !is_unit)
        {
            append_blank_line(cursor);
        }
    }

    bool wrote_row = false;
    for (int row_index = 0; row_index < item.rows.size(); ++row_index)
    {
        const ReportRow& row = item.rows.at(row_index);
        if (row.label.isEmpty())
        {
            continue;
        }
        wrote_row = true;
        QTextCharFormat char_format;
        char_format.setFont(small);
        if (row.heading && row.bold)
        {
            // Compatibility for older flattened synthetic rows. Production
            // group titles are ReportItem names and never need this flag.
            char_format.setFontWeight(QFont::Bold);
        }
        cursor.setBlockFormat(paragraph);
        cursor.setCharFormat(char_format);
        // rich key_format = "  %@:" for values and array headings alike.
        cursor.insertText(QLatin1String("  ") + row.label + QLatin1Char(':'));
        if (!row.heading)
        {
            // rich value_format = "\t%@\n". Never replace this tab with a
            // literal space, including when the key is the widest one.
            cursor.insertText(QStringLiteral("\t"));
            cursor.insertText(row.value);
        }
        cursor.insertBlock();

        // Array-of-dictionaries recursion adds 20 points and isUnit=true.
        for (const ReportItem& child : item.children)
        {
            if (child.group_row == row_index)
            {
                append_rich_item(cursor, child, base_font, indentation + group_step, true);
            }
        }
    }
    if (wrote_row && !is_unit)
    {
        append_blank_line(cursor);
    }

    // The final _items collection is distinct: +40 points and isUnit=false.
    for (const ReportItem& child : item.children)
    {
        if (child.group_row < 0)
        {
            append_rich_item(cursor, child, base_font, indentation + items_step, false);
        }
    }
}

void append_rich_header(QTextDocument& document, const QString& host_name,
    const QDateTime& timestamp, const QFont& base_font)
{
    QTextCursor cursor(&document);
    cursor.movePosition(QTextCursor::End);
    QTextCharFormat char_format;
    char_format.setFont(base_font);
    char_format.setFontWeight(QFont::Bold);
    QTextBlockFormat block_format;
    block_format.setAlignment(Qt::AlignRight); // NSTextAlignmentRight = 2

    const QStringList lines = ReportText::header(host_name, timestamp).split(QLatin1Char('\n'));
    for (int index = 0; index < lines.size(); ++index)
    {
        cursor.setBlockFormat(block_format);
        cursor.setCharFormat(char_format);
        cursor.insertText(lines.at(index));
        if (index + 1 < lines.size())
        {
            cursor.insertBlock();
        }
    }
}

ReportItem report_root(const QString& name, const QList<ReportItem>& items)
{
    ReportItem root;
    root.name = name;
    root.report_root = true;
    root.has_items = true;
    root.children = items;
    return root;
}

void append_part_root(QList<ReportItem>& roots, const ReportPart& part)
{
    // stringForDataTypes: skips a report whose _items count is zero.
    if (!part.items.isEmpty())
    {
        roots.append(report_root(part.name, part.items));
    }
}

} // namespace

QList<ReportItem> ReportText::textReports(const QList<ReportSection>& sections,
    int section_index, int part_index)
{
    QList<ReportItem> roots;
    if (part_index >= 0 && section_index < 0)
    {
        return roots;
    }
    if (section_index >= 0)
    {
        if (section_index >= sections.size())
        {
            return roots;
        }
        const ReportSection& section = sections.at(section_index);
        if (part_index >= 0)
        {
            if (part_index >= section.parts.size())
            {
                return roots;
            }
            // printOperationWithSettings:error: prints selectedDataType alone.
            append_part_root(roots, section.parts.at(part_index));
        }
        else
        {
            if (!section.overview.isEmpty())
            {
                roots.append(report_root(section.name, section.overview));
            }
            for (const ReportPart& part : section.parts)
            {
                append_part_root(roots, part);
            }
        }
    }
    else
    {
        for (const ReportSection& section : sections)
        {
            if (!section.overview.isEmpty())
            {
                roots.append(report_root(section.name, section.overview));
            }
            for (const ReportPart& part : section.parts)
            {
                append_part_root(roots, part);
            }
        }
    }

    // SPDocument::dataTypes sorts localized data-type names with compare:.
    std::stable_sort(roots.begin(), roots.end(), [](const ReportItem& left, const ReportItem& right) {
        return QString::compare(left.name, right.name, Qt::CaseSensitive) < 0;
    });
    return roots;
}

QString ReportText::header(const QString& host_name, const QDateTime& timestamp)
{
    // NSDateFormatter.localizedStringFromDate:dateStyle:timeStyle: with both
    // styles equal to 1 (ShortStyle). QLocale is the platform equivalent; its
    // exact punctuation remains locale/toolkit dependent.
    const QString date = timestamp.isValid()
        ? QLocale::system().toString(timestamp, QLocale::ShortFormat)
        : QString();
    // CFString format at SPSupport 0x3f00f910: "%@\n%@\n\n\n".
    return host_name + QLatin1Char('\n') + date + QLatin1String("\n\n\n");
}

QString ReportText::plainItem(const ReportItem& item, int indentation, bool is_unit)
{
    QString text = plain_item(item, indentation, is_unit);
    // The original replaces the NUL produced by stringWithFormat:"%c", 0.
    text.replace(QChar(0), QLatin1Char(' '));
    return text;
}

void ReportText::appendRichItem(QTextDocument& document, const ReportItem& item,
    const QFont& base_font, qreal indentation, bool is_unit)
{
    QTextCursor cursor(&document);
    cursor.movePosition(QTextCursor::End);
    append_rich_item(cursor, item, base_font, indentation, is_unit);
}

void ReportText::appendRichRepresentation(QTextDocument& document,
    const QList<ReportItem>& reports, const QString& host_name,
    const QDateTime& timestamp, const QFont& base_font)
{
    append_rich_header(document, host_name, timestamp, base_font);
    for (const ReportItem& report : reports)
    {
        appendRichItem(document, report, base_font, 0.0, false);
    }
}
