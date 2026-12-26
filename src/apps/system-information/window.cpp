// OS X 10.9's System Information window (SystemProfiler), as Mavericks lays it
// out: the report's sections down the left, the items of the chosen part in
// the Contents list at the top right, and the chosen item's own rows under it,
// with the path to it along the window's bottom edge (SPWindow.nib).
//
// The details are set the way 10.8 and 10.9 set them: the item's name in bold,
// then its rows with their values in a column of their own, as the reference
// windows show. The path bar names the computer first and then each step down
// to what is shown, as NSPathControl draws it.

#include "window.hpp"

#include "session.hpp"
#include "report_text.hpp"
#include "menu_style.hpp"

#include <QApplication>

#ifdef HAVE_QT_TEXT_TO_SPEECH
#include <QTextToSpeech>
#endif
#ifdef HAVE_WAYLAND_TOPLEVELS
#include "../darwin-apps/aqua/src/WaylandToplevels.h"
#endif

#include <algorithm>
#include <functional>
#include <QClipboard>
#include <QCollator>
#include <QColorDialog>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QFontDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QLineEdit>
#include <QPalette>
#include <QPointer>
#include <QPrintDialog>
#include <QPrinter>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QProxyStyle>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSplitter>
#include <QStandardPaths>
#include <QStringConverter>
#include <QStyledItemDelegate>
#include <QStyleOptionToolButton>
#include <QStyleOptionViewItem>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextDocument>
#include <QTextOption>
#include <QTextStream>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QSysInfo>

namespace
{

// Where a row of the sidebar says which section and which part of it it stands
// for; and where a row of the Contents list says which item it is.
enum RowData
{
    SectionRole = Qt::UserRole,
    PartRole = Qt::UserRole + 1,
    ItemRole = Qt::UserRole + 2,
    TrailRole = Qt::UserRole + 3,
    RowNumberRole = Qt::UserRole + 4,
};

QFont regular_report_font()
{
    // SPSupport applies smallSystemFontSize/systemFontSize itself. Its rich
    // builder therefore needs the regular 13 pt base, not the report widget's
    // already-small 11 pt font; passing the latter would shrink rows twice.
    return QApplication::font();
}

// SPWindow.nib uses NSSplitViewDividerStyleThin (2) for the sidebar and
// NSSplitViewDividerStylePaneSplitter (3) between Contents and the report.
// AppKit 10.9 makes those 1 and 10 points thick respectively. The latter is
// CoreUI's DividerSplitter/RodMail facet, not QStyle's wide flat splitter grip.
class MacSplitterHandle : public QSplitterHandle
{
  public:
    MacSplitterHandle(Qt::Orientation orientation, int divider_style, QSplitter* parent)
        : QSplitterHandle(orientation, parent), divider_style(divider_style)
    {
        setProperty("dividerStyle", divider_style);
        if (divider_style == 2)
        {
            // QStyle's default handle has a 5-pixel minimum even when the
            // splitter's handleWidth is 1. AppKit's thin divider has no such
            // minimum, so constrain the actual widget as well as the layout.
            const int thickness = qMax(1, parent->handleWidth());
            if (orientation == Qt::Horizontal)
            {
                setFixedWidth(thickness);
            }
            else
            {
                setFixedHeight(thickness);
            }
        }
    }

  protected:
    void paintEvent(QPaintEvent* event) override
    {
        if (palette().color(QPalette::Base).lightness() < 128)
        {
            QSplitterHandle::paintEvent(event);
            return;
        }
        if (divider_style != 2 && divider_style != 3)
        {
            QSplitterHandle::paintEvent(event);
            return;
        }
        QPainter painter(this);
        if (divider_style == 2)
        {
            painter.fillRect(rect(), QColor(0xcc, 0xcc, 0xcc));
            return;
        }

        // Paint the 12x10 CoreUI horizontal RodMail facet as a nine-patch:
        // only its middle is stretched. Scaling the whole bitmap would turn
        // the one-pixel side edges into wide grey bands.
        static const uchar rows[10] = {0xb1, 0xfa, 0xf8, 0xf5, 0xf2, 0xf0, 0xed, 0xea, 0xe8, 0xb1};
        QImage canvas(orientation() == Qt::Vertical ? size() : QSize(height(), width()),
            QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        QPainter facet(&canvas);
        const qreal scale = canvas.height() / 10.0;
        const int edge = qMax(1, qRound(scale));
        for (int y = 0; y < 10; ++y)
        {
            const int top = qRound(y * scale);
            const int bottom = qRound((y + 1) * scale);
            const QColor colour(rows[y], rows[y], rows[y]);
            facet.fillRect(QRect(0, top, canvas.width(), bottom - top), colour);
            if (y > 0 && y < 9)
            {
                const QColor border(0xb1, 0xb1, 0xb1);
                facet.fillRect(QRect(0, top, edge, bottom - top), border);
                facet.fillRect(QRect(canvas.width() - edge, top, edge, bottom - top), border);
            }
        }

        // The matching 4x4 mail-variant dimple, including its original alpha.
        // It is a small centered dot, not the 30-pixel-wide QStyle grip that
        // the old handle showed in the user's screenshot.
        static const uchar dimple[4][4][4] = {
            {{0xa7, 0xa7, 0xa7, 0x49}, {0xab, 0xab, 0xab, 0xe3}, {0xab, 0xab, 0xab, 0xe3}, {0xa7, 0xa7, 0xa7, 0x49}},
            {{0xb4, 0xb4, 0xb4, 0xe3}, {0xcf, 0xcf, 0xcf, 0xff}, {0xcf, 0xcf, 0xcf, 0xff}, {0xb4, 0xb4, 0xb4, 0xe3}},
            {{0xbe, 0xbe, 0xbe, 0xe3}, {0xdc, 0xdc, 0xdc, 0xff}, {0xdc, 0xdc, 0xdc, 0xff}, {0xbe, 0xbe, 0xbe, 0xe3}},
            {{0xca, 0xca, 0xca, 0x49}, {0xca, 0xca, 0xca, 0xe3}, {0xca, 0xca, 0xca, 0xe3}, {0xca, 0xca, 0xca, 0x49}},
        };
        QImage dot(4, 4, QImage::Format_ARGB32);
        for (int y = 0; y < 4; ++y)
        {
            for (int x = 0; x < 4; ++x)
            {
                const auto& rgba = dimple[y][x];
                dot.setPixelColor(x, y, QColor(rgba[0], rgba[1], rgba[2], rgba[3]));
            }
        }
        const QSizeF dot_size(dot.width() * scale, dot.height() * scale);
        const QRectF target(QPointF((canvas.width() - dot_size.width()) / 2.0,
                                  (canvas.height() - dot_size.height()) / 2.0), dot_size);
        facet.setRenderHint(QPainter::SmoothPixmapTransform, true);
        facet.drawImage(target, dot);
        facet.end();
        if (orientation() != Qt::Vertical)
        {
            canvas = canvas.transformed(QTransform().rotate(90.0));
        }
        painter.drawImage(0, 0, canvas);
    }

  private:
    int divider_style;
};

class MacSplitter : public QSplitter
{
  public:
    MacSplitter(Qt::Orientation orientation, int divider_style, QWidget* parent)
        : QSplitter(orientation, parent), divider_style(divider_style)
    {
        setProperty("dividerStyle", divider_style);
    }

  protected:
    QSplitterHandle* createHandle() override
    {
        return new MacSplitterHandle(orientation(), divider_style, this);
    }

  private:
    int divider_style;
};

// The bar along the window's bottom edge: a light gradient under a hairline,
// as a Mac paints its path bar.
class PathBar : public QWidget
{
  public:
    explicit PathBar(QWidget* parent) : QWidget(parent) {}

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const QPalette colours = palette();
        // A Mac's path bar is a pale blue-white, a shade deeper at its top, with
        // a grey line over it — read off the reference window. A dark theme
        // keeps its own ground and line.
        const bool light = colours.color(QPalette::Base).lightness() >= 128;
        QLinearGradient gradient(0, 1, 0, height());
        if (light)
        {
            gradient.setColorAt(0.0, QColor(0xdf, 0xed, 0xf8));
            gradient.setColorAt(1.0, QColor(0xe8, 0xeb, 0xfb));
        }
        else
        {
            gradient.setColorAt(0.0, colours.color(QPalette::Base));
            gradient.setColorAt(1.0, colours.color(QPalette::Window));
        }
        painter.fillRect(rect(), gradient);
        painter.setPen(light ? QColor(0xaa, 0xb1, 0xb1) : colours.color(QPalette::Mid));
        painter.drawLine(0, 0, width() - 1, 0);
    }
};

// A flat button for one step of the way. NSPathComponentCell sets
// NSLineBreakByClipping, so a narrow component cuts its title off rather than
// adding the ellipsis QToolButton would otherwise draw.
class PathComponentButton : public QToolButton
{
  public:
    explicit PathComponentButton(QWidget* parent) : QToolButton(parent) {}

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QStyleOptionToolButton option;
        initStyleOption(&option);
        const QString title = option.text;
        QRect text_rect = style()->subControlRect(QStyle::CC_ToolButton, &option, QStyle::SC_ToolButton, this);
        option.text.clear();
        QPainter painter(this);
        style()->drawComplexControl(QStyle::CC_ToolButton, &option, &painter, this);
        text_rect.adjust(6, 0, -6, 0);
        if (text_rect.width() <= 0)
        {
            return;
        }
        painter.setFont(option.font);
        const QPalette::ColorGroup group = option.state & QStyle::State_Enabled ? QPalette::Active : QPalette::Disabled;
        painter.setPen(option.palette.color(group, QPalette::ButtonText));
        painter.setClipRect(text_rect);
        painter.drawText(text_rect, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, title);
    }
};

QToolButton* path_button(const QString& text, QWidget* parent)
{
    auto* button = new PathComponentButton(parent);
    button->setObjectName(QStringLiteral("pathComponent"));
    button->setText(text);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::NoFocus);
    button->setToolButtonStyle(Qt::ToolButtonTextOnly);
    return button;
}

QLabel* path_separator(QWidget* parent)
{
    auto* separator = new QLabel(QStringLiteral("\u203a"), parent);
    separator->setEnabled(false);
    return separator;
}

// The panel a program's own menu answers About with, drawn as the About panel
// of the desktop's other programs is (AquaWidgets::showAbout): the program's
// picture over its name, the version below that, and a line of its own in the
// small grey face under both. A Mac keeps one such panel for a program and
// raises the one already open rather than standing a second beside it.
class AboutPanel : public QDialog
{
  public:
    AboutPanel(const QString& name, const QString& version, const QIcon& icon, const QString& line, QWidget* parent)
        : QDialog(parent)
    {
        // A Mac's About panel carries no title of its own; the menu bar names the
        // program while the panel stands.
        setWindowTitle(QString());
        setAttribute(Qt::WA_DeleteOnClose);
        // One size, with a button to close it and none to fill the screen with
        // it: a Mac's About panel is neither grown nor zoomed, and a fixed size
        // is what tells the desktop it cannot be.
        setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint);
        setFixedSize(290, 230);
        // The three sizes of the panel's words: fourteen points for the name,
        // the program's own face for the version, ten for the line below, all
        // read off the desktop's body size so a larger face keeps them in step.
        const QFont face = QApplication::font();
        const int body = face.pixelSize() > 0 ? face.pixelSize() : qRound(face.pointSizeF() * 4.0 / 3.0);
        const auto sized = [body](qreal points, bool bold) {
            QFont one = QApplication::font();
            one.setPixelSize(qMax(8, qRound(body * points / 13.0)));
            one.setBold(bold);
            return one;
        };

        auto* body_widget = new QWidget(this);
        auto* column = new QVBoxLayout(body_widget);
        column->setContentsMargins(24, 14, 24, 18);
        column->setSpacing(6);

        auto* picture = new QLabel(body_widget);
        picture->setPixmap(icon.pixmap(64, 64));
        picture->setAlignment(Qt::AlignCenter);
        column->addWidget(picture);

        auto* name_line = new QLabel(name, body_widget);
        name_line->setFont(sized(14, true));
        name_line->setAlignment(Qt::AlignCenter);
        column->addWidget(name_line);

        auto* version_line = new QLabel(version, body_widget);
        version_line->setFont(sized(11, false));
        version_line->setAlignment(Qt::AlignCenter);
        column->addWidget(version_line);

        column->addSpacing(12);

        auto* note = new QLabel(line, body_widget);
        note->setFont(sized(10, false));
        note->setAlignment(Qt::AlignCenter);
        note->setWordWrap(true);
        // The line stands in the grey a Mac sets it in, taken from the palette
        // the desktop gives an unspoken word.
        QPalette grey = note->palette();
        grey.setColor(QPalette::WindowText, grey.color(QPalette::Disabled, QPalette::WindowText));
        note->setPalette(grey);
        column->addWidget(note);

        auto* whole = new QVBoxLayout(this);
        whole->setContentsMargins(0, 0, 0, 0);
        whole->addWidget(body_widget);
    }
};

// The panel itself, kept while it stands so a second About raises the first.
void show_about(QWidget* parent, const Session& session)
{
    static QPointer<AboutPanel> panel;
    if (panel)
    {
        panel->show();
        panel->raise();
        panel->activateWindow();
        return;
    }
    const QString note = session.word("about_body", "OS X 10.9's System Profiler, as Darwinism draws it.");
    const QString version = session.word("about_version", "Version %1").arg(QApplication::applicationVersion());
    panel = new AboutPanel(session.name(), version,
        QIcon::fromTheme(session.iconName(), QIcon::fromTheme(QStringLiteral("com.apple.SystemProfiler"),
            QIcon::fromTheme(QStringLiteral("preferences-system")))), note, parent);
    panel->show();
}

// The report's text view. A right-click asks AppKit's dynamic menu for the
// read-only, selectable, rich-text view archived in SPWindow.nib; the window
// supplies that menu rather than QTextEdit's editable-field menu.
class MacReportText : public QTextEdit
{
  public:
    using QTextEdit::QTextEdit;

    void set_report_menu(QMenu* menu) { report_menu = menu; }

  protected:
    void contextMenuEvent(QContextMenuEvent* event) override
    {
        if (report_menu == nullptr)
        {
            QTextEdit::contextMenuEvent(event);
            return;
        }
        // A context click makes the report the first responder, including when
        // the Find field was key a moment earlier.
        const bool mouse = event->reason() == QContextMenuEvent::Mouse;
        setFocus(mouse ? Qt::MouseFocusReason : Qt::OtherFocusReason);
        if (mouse)
        {
            const QTextCursor clicked = cursorForPosition(event->pos());
            const QTextCursor current = textCursor();
            const int selection_start = qMin(current.anchor(), current.position());
            const int selection_end = qMax(current.anchor(), current.position());
            if (!current.hasSelection() || clicked.position() < selection_start || clicked.position() > selection_end)
            {
                setTextCursor(clicked);
            }
        }
        // Keyboard invocation has no mouse hit to test. Hit-testing its event
        // position would move the caret and destroy the selection that Copy and
        // Start Speaking are supposed to use, so preserve the current range.
        report_menu->exec(event->globalPos());
        event->accept();
    }

  private:
    QMenu* report_menu = nullptr;
};

// The name the desktop's menu bar sets over this program's own menu: the name
// the program's desktop entry carries where the desktop has one for it, and
// where it has none, the name the menu bar makes out of the program's id
// ("Darwinism System Information" for "darwinism-system-information"). Only a
// menu titled with that name is the one the menu bar folds under the program's
// name; a menu titled anything else stands beside the name as a second menu,
// which is what a Mac never shows.
QString menu_bar_name(const Session& session)
{
    // Where the desktop looks for the programs on it, in the order it looks.
    const QString id = QGuiApplication::desktopFileName();
    if (id.isEmpty())
    {
        return session.name();
    }
    QStringList folders = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    const QString data_dirs = qEnvironmentVariable("XDG_DATA_DIRS").isEmpty()
        ? QStringLiteral("/usr/local/share:/usr/share") : qEnvironmentVariable("XDG_DATA_DIRS");
    for (const QString& data_dir : data_dirs.split(QLatin1Char(':'), Qt::SkipEmptyParts))
    {
        folders.append(data_dir + QStringLiteral("/applications"));
    }
    folders.removeDuplicates();
    for (const QString& folder : folders)
    {
        QFile entry(folder + QLatin1Char('/') + id + QStringLiteral(".desktop"));
        if (!entry.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            continue;
        }
        const QStringList lines = QString::fromUtf8(entry.readAll()).split(QLatin1Char('\n'));
        for (const QString& line : lines)
        {
            if (!line.startsWith(QLatin1String("Name=")))
            {
                continue;
            }
            // A program the desktop has an entry for is named by the name set
            // for it in Settings, else by the one its theme gives it, else by
            // the entry's own — the same three, in the same order, that the
            // menu bar asks, so that the two names meet.
            const QString entry_name = line.mid(int(qstrlen("Name="))).trimmed();
            const QString chosen = session.value(QStringLiteral("app_names"), id).toString().trimmed();
            if (!chosen.isEmpty())
            {
                return chosen;
            }
            const QString themed = session.themeTable(QStringLiteral("apps"))
                                       .value(QStringLiteral("names"))
                                       .toMap()
                                       .value(id)
                                       .toString()
                                       .trimmed();
            return themed.isEmpty() ? entry_name : themed;
        }
    }
    // No entry: the menu bar has only the program's id to go on, and makes a
    // name out of it, word for word, so the two still meet.
    QStringList words =
        id.section(QLatin1Char('.'), -1).split(QRegularExpression(QStringLiteral("[-_]+")), Qt::SkipEmptyParts);
    for (QString& one : words)
    {
        one[0] = one.at(0).toUpper();
    }
    return words.isEmpty() ? id : words.join(QLatin1Char(' '));
}

// The colours a Mac gives the row a list is standing on: the blue of a list that
// is taking keys, and the grey of one that is not, both read off the reference
// windows of 10.8 and 10.9.
const QColor chosen_blue(0x3c, 0x78, 0xd0);
const QColor chosen_grey(0xd3, 0xd3, 0xd3);
// The grey of the triangle that opens a row, as a source list draws it.
const QColor branch_grey(0x66, 0x66, 0x66);

// How far in a column's own name stands from the list's left edge, as this
// style sets a header's words; the rows of a plain list start under it, so that
// nothing stands between the edge and an item.
const int column_inset = 5;
// How wide one step in is in the list of items: as wide as the triangle a row
// that opens carries before its words, as the sidebar's own step is.
const int item_step = 16;

// How deep in a row stands: none of the window's lists goes further than three.
int depth_of(const QModelIndex& index)
{
    int depth = 0;
    for (QModelIndex up = index.parent(); up.isValid(); up = up.parent())
    {
        ++depth;
    }
    return depth;
}

// A style that leaves two marks of a desktop's list alone: the dotted ring that
// a keyboard would step around, and the boxes and dashes set before a row that
// opens. A Mac draws neither — the words are simply stepped in, and the small
// triangle is the only mark a row carries (MacRowDelegate draws it).
class MacListStyle : public QProxyStyle
{
  public:
    using QProxyStyle::QProxyStyle;

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
        const QWidget* widget = nullptr) const override
    {
        if (element == PE_FrameFocusRect || element == PE_IndicatorBranch)
        {
            return;
        }
        QProxyStyle::drawPrimitive(element, option, painter, widget);
    }
};

// Draws the names over the list of items. The theme draws the ground each
// column stands on and the line after it; the words are set here, at the same
// place in from the column's edge that a row's words keep to, so that a row
// stands under its column's name and nothing looks stepped in.
class MacHeader : public QHeaderView
{
  public:
    explicit MacHeader(QWidget* parent) : QHeaderView(Qt::Horizontal, parent) {}

    // The column and direction painted for the visible list. Every newly
    // displayed part restores the first column and A to Z; clicking a column
    // then toggles that list. The sorted column's band turns blue.
    void set_sorted(int section, Qt::SortOrder order)
    {
        sorted_column = section;
        sorted_direction = order;
        update();
    }
    int sorted_section() const { return sorted_column; }
    Qt::SortOrder sorted_order() const { return sorted_direction; }

    // The room the arrow of the sorted column takes from that column's right
    // end, past which its name is elided rather than set under the arrow.
    static constexpr int arrow_room = 15;

  protected:
    void paintSection(QPainter* painter, const QRect& rect, int section) const override
    {
        // A Mac sets a band of white, a shade deeper towards its bottom edge,
        // over a table's columns; the column the list is sorted by is the one
        // that turns blue, and only while the window is the one in front
        // (AquaStyle draws a table's header the same way).
        const QPalette colours = palette();
        QColor ink = colours.color(QPalette::ButtonText);
        // Whether the ground under the columns is a light one, which a Mac's own
        // header is drawn for; a dark theme keeps the ground its style gives it.
        const bool light_ground = colours.color(QPalette::Base).lightness() >= 128;
        if (light_ground)
        {
            const bool sorted = section == sorted_column;
            const QRectF band(rect.left(), rect.top(), rect.width(), rect.height() - 1);
            // Two stops and no more, as a Mac's own style draws a table's
            // header: AquaTheme's mavericks colours run white into 236 for a
            // column at rest, and 189,217,242 into 143,194,240 for the column
            // the list is sorted by.
            QLinearGradient gradient(band.topLeft(), band.bottomLeft());
            if (sorted && isActiveWindow())
            {
                gradient.setColorAt(0.0, QColor(189, 217, 242));
                gradient.setColorAt(1.0, QColor(143, 194, 240));
            }
            else
            {
                gradient.setColorAt(0.0, QColor(255, 255, 255));
                gradient.setColorAt(1.0, QColor(236, 236, 236));
            }
            painter->fillRect(band, gradient);
            painter->fillRect(QRectF(rect.left(), band.bottom(), rect.width(), 1), QColor(0xd4, 0xd4, 0xd4));
            // The line after a column, all but the last, as a Mac draws it.
            if (section < model()->columnCount() - 1)
            {
                painter->fillRect(QRectF(rect.right(), rect.top() + 2, 1, rect.height() - 4), QColor(0xde, 0xde, 0xde));
            }
            ink = QColor(0x00, 0x00, 0x00);
            // The column the list is sorted by carries the small triangle that
            // says which way it runs, in the column's own right end. It is the
            // triangle AquaStyle draws for a table's arrow, seven points across
            // in a grey near to black, and it points up for A to Z and down
            // for Z to A, as a Mac's tables do.
            if (sorted)
            {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing, true);
                painter->setPen(Qt::NoPen);
                painter->setBrush(light_ground ? QColor(40, 40, 40) : QColor(220, 220, 220));
                const QPointF middle(rect.right() - 9.5, QRectF(rect).center().y() + 0.5);
                const qreal wide = 3.5;
                const qreal high = 2.4;
                QPolygonF arrow;
                if (sorted_direction == Qt::AscendingOrder)
                {
                    arrow << QPointF(middle.x() - wide, middle.y() + high)
                          << QPointF(middle.x() + wide, middle.y() + high) << QPointF(middle.x(), middle.y() - high);
                }
                else
                {
                    arrow << QPointF(middle.x() - wide, middle.y() - high)
                          << QPointF(middle.x() + wide, middle.y() - high) << QPointF(middle.x(), middle.y() + high);
                }
                painter->drawPolygon(arrow);
                painter->restore();
            }
        }
        else
        {
            QStyleOptionHeader ground;
            initStyleOption(&ground);
            ground.rect = rect;
            ground.section = section;
            ground.position = QStyleOptionHeader::Middle;
            // The words are left to this class, so the ground is drawn without them.
            ground.text.clear();
            style()->drawControl(QStyle::CE_Header, &ground, painter, this);
        }

        const int room_right = section == sorted_column ? -(arrow_room + 2) : -4;
        const QRect room = rect.adjusted(column_inset, 0, room_right, 0);
        if (room.width() <= 0)
        {
            return;
        }
        painter->save();
        painter->setFont(font());
        painter->setPen(ink);
        const QString words = painter->fontMetrics().elidedText(
            model()->headerData(section, Qt::Horizontal, Qt::DisplayRole).toString(), Qt::ElideRight, room.width());
        painter->drawText(room, Qt::AlignLeft | Qt::AlignVCenter, words);
        painter->restore();
    }

  private:
    int sorted_column = 0;
    Qt::SortOrder sorted_direction = Qt::AscendingOrder;
};

// Draws a row of one of the window's lists as a Mac draws it: a band across the
// row for the choice, blue while that list is the one taking keys and grey while
// it is not, the small triangle for a row that opens, and the words stepped in by
// the depth of their row. `inset` is where the words of a top-level row begin,
// `step` how much further each step in moves them, so that a row that opens
// carries its triangle in the step before its words.
class MacRowDelegate : public QStyledItemDelegate
{
  public:
    // `triangle` says whether a row that opens carries a triangle; `stripes`
    // whether every second row is set on a band of its own. Source-list group
    // headings are bold independently: USB item names are not group headings.
    MacRowDelegate(int inset, int step, bool triangle, bool stripes, bool bold_groups = true, QObject* parent = nullptr)
        : QStyledItemDelegate(parent), inset(inset), step(step), triangle(triangle), stripes(stripes), bold_groups(bold_groups)
    {}

    // Where the words of a row at this depth begin, measured from the list's own
    // left edge; the window asks so it can set its columns wide enough.
    int words_left(int depth) const { return inset + depth * step; }

    void set_inset(int where) { inset = where; }

    // How tall a row is: a Mac's table sets fourteen points of text with two
    // points between the rows, sixteen in all (SPWindow.nib). None leaves the
    // height to the style, which is what a window without a Mac number to hand
    // gets.
    void set_row_height(int height) { row_height = height; }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize hint = QStyledItemDelegate::sizeHint(option, index);
        if (row_height > 0)
        {
            hint.setHeight(row_height);
        }
        return hint;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();
        painter->setFont(option.font);
        const QRect cell = option.rect;
        // Every row starts on the list's own ground, so a repaint never leaves
        // the marks of the row that was there before. A Mac's table sets every
        // second row on a band a shade off its white.
        QColor ground = option.palette.color(QPalette::Base);
        // The number of the row is kept by its first cell, and every cell of
        // the row reads it from there.
        if (stripes && index.sibling(index.row(), 0).data(RowNumberRole).toInt() % 2 == 1)
        {
            const QColor other = option.palette.color(QPalette::AlternateBase);
            ground = other == ground ? ground.darker(103) : other;
        }
        painter->fillRect(cell, ground);

        const bool chosen = option.state & QStyle::State_Selected;
        // The style sets State_Active for the window; MacTree takes it away
        // while this list is not the one taking keys, as a Mac greys its own
        // choice then.
        const bool awake = option.state & QStyle::State_Active;
        if (chosen)
        {
            QRect band = cell;
            // The band runs on to the list's own edge past the last column, as
            // it does under the empty room beside the last one a Mac draws.
            if (auto* view = qobject_cast<QAbstractItemView*>(parent()))
            {
                if (index.column() == index.model()->columnCount() - 1)
                {
                    band.setRight(view->viewport()->width() - 1);
                }
            }
            painter->fillRect(band, awake ? chosen_blue : chosen_grey);
        }

        const int depth = depth_of(index);
        // Only the column of the names is stepped in; the ones beside it keep
        // to the little room their words need.
        const int words = cell.left() + (index.column() == 0 ? words_left(depth) : column_inset);
        const bool opens = triangle && index.column() == 0 && index.model()->hasChildren(index);
        if (opens && step > 0)
        {
            // The triangle stands in the step before the words, pointing down
            // while the row is open and right while it is shut. Its size is a
            // Mac's own: as wide as a capital letter of the row's face stands
            // tall, and a little less than that tall, as the reference windows
            // show of 10.8 and 10.9.
            const QRectF room(words - step, cell.top(), step, cell.height());
            const qreal across = qBound<qreal>(6.0, option.fontMetrics.capHeight(), room.width() - 2.0);
            const qreal tall = std::round(across * 0.83);
            // The list tells the delegate which of its rows stand open.
            const bool open = option.state & QStyle::State_Open;
            const QPointF middle(room.center().x(), std::floor(room.center().y()) + 0.5);
            QPolygonF mark;
            if (open)
            {
                mark << QPointF(middle.x() - across / 2.0, middle.y() - tall / 2.0)
                     << QPointF(middle.x() + across / 2.0, middle.y() - tall / 2.0)
                     << QPointF(middle.x(), middle.y() + tall / 2.0);
            }
            else
            {
                mark << QPointF(middle.x() - tall / 2.0, middle.y() - across / 2.0)
                     << QPointF(middle.x() + tall / 2.0, middle.y())
                     << QPointF(middle.x() - tall / 2.0, middle.y() + across / 2.0);
            }
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(Qt::NoPen);
            painter->setBrush(chosen ? (awake ? QColor(Qt::white) : QColor(0x55, 0x55, 0x55)) : branch_grey);
            painter->drawPolygon(mark);
            painter->setRenderHint(QPainter::Antialiasing, false);
        }

        QFont face = option.font;
        // A source list sets the names of its groups heavier than the rows
        // under them.
        if (bold_groups && depth == 0)
        {
            face.setBold(true);
        }
        painter->setFont(face);
        const QRect room(words, cell.top(), cell.right() - words, cell.height());
        if (room.width() > 8)
        {
            const QString text = painter->fontMetrics().elidedText(
                index.data(Qt::DisplayRole).toString(), Qt::ElideRight, room.width() - 4);
            QColor ink = option.palette.color(QPalette::Text);
            if (chosen)
            {
                // The inactive Mac selection is a light grey even when the
                // desktop's ordinary text colour is white (a dark theme).
                // Keep its label dark instead of painting white on white.
                ink = awake ? QColor(Qt::white)
                    : chosen_grey.lightness() >= 128 ? QColor(0x20, 0x20, 0x20)
                                                     : option.palette.color(QPalette::Text);
            }
            painter->setPen(ink);
            painter->drawText(room.adjusted(0, 0, -4, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
        }
        painter->restore();
    }

    bool editorEvent(
        QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override
    {
        // The triangle a Mac puts before a row is what opens it, so a click
        // there opens and shuts it as a Mac's own list does.
        if (triangle && step > 0 && event->type() == QEvent::MouseButtonRelease && index.column() == 0 &&
            model->hasChildren(index))
        {
            const auto* click = static_cast<QMouseEvent*>(event);
            const int depth = depth_of(index);
            const QRect room(
                option.rect.left() + words_left(depth) - step, option.rect.top(), step, option.rect.height());
            if (room.contains(click->pos()))
            {
                auto* list = static_cast<QTreeWidget*>(parent());
                list->setExpanded(index, !(option.state & QStyle::State_Open));
                return true;
            }
        }
        return QStyledItemDelegate::editorEvent(event, model, option, index);
    }

  private:
    int inset;
    int step;
    bool triangle;
    bool stripes;
    bool bold_groups;
    int row_height = 0;
};

// SPWindowController's ascending comparator localizes both values and calls
// CFStringCompareWithOptions with flags 0x71: case-insensitive, nonliteral,
// localized and numeric. The port's rows already contain localized display
// values, so QCollator supplies the corresponding locale, case and numeric
// behavior. Equal values stay equal; the original has no column-zero tie-break.
QCollator macTableCollator()
{
    QCollator result(QLocale::system());
    result.setCaseSensitivity(Qt::CaseInsensitive);
    result.setNumericMode(true);
    return result;
}

class MacTreeItem : public QTreeWidgetItem
{
  public:
    explicit MacTreeItem(QTreeWidget* tree) : QTreeWidgetItem(tree) {}
    explicit MacTreeItem(QTreeWidgetItem* parent) : QTreeWidgetItem(parent) {}

    bool operator<(const QTreeWidgetItem& other) const override
    {
        const QCollator collator = macTableCollator();
        const int column = treeWidget() ? treeWidget()->sortColumn() : 0;
        return collator.compare(text(column), other.text(column)) < 0;
    }
};

void sortTopLevelItems(QTreeWidget* tree, int column, Qt::SortOrder order)
{
    if (!tree || column < 0 || column >= tree->columnCount())
    {
        return;
    }
    QTreeWidgetItem* current = tree->currentItem();
    const int current_column = tree->currentColumn();
    const QList<QTreeWidgetItem*> selected = tree->selectedItems();
    struct ViewState
    {
        QTreeWidgetItem* row;
        bool expanded;
        bool hidden;
    };
    QList<ViewState> view_states;
    for (QTreeWidgetItemIterator it(tree); *it; ++it)
    {
        view_states.append({*it, (*it)->isExpanded(), (*it)->isHidden()});
    }
    const QSignalBlocker quiet(tree);
    QList<QTreeWidgetItem*> rows;
    while (tree->topLevelItemCount() > 0)
    {
        rows.append(tree->takeTopLevelItem(0));
    }
    // Record Qt's sort column/order on an empty model. The actual comparison
    // below is deliberately external: sorting a populated QTreeWidget would
    // recursively reorder children, while sortTableColumn: sorts only _items.
    tree->sortItems(column, order);
    const QCollator collator = macTableCollator();
    std::sort(rows.begin(), rows.end(), [&](const QTreeWidgetItem* left, const QTreeWidgetItem* right) {
        const int result = collator.compare(left->text(column), right->text(column));
        return order == Qt::AscendingOrder ? result < 0 : result > 0;
    });
    for (QTreeWidgetItem* row : rows)
    {
        tree->addTopLevelItem(row);
    }
    for (const ViewState& state : view_states)
    {
        state.row->setHidden(state.hidden);
        state.row->setExpanded(state.expanded);
    }
    tree->clearSelection();
    if (current)
    {
        tree->setCurrentItem(current, current_column, QItemSelectionModel::NoUpdate);
    }
    for (QTreeWidgetItem* row : selected)
    {
        row->setSelected(true);
    }
}

// A list that greys the row it stands on while it is not the list taking keys,
// as a Mac's lists do: the choice stays put, it just stops being blue.
class MacTree : public QTreeWidget
{
  public:
    explicit MacTree(QWidget* parent = nullptr) : QTreeWidget(parent) {}

  protected:
    void initViewItemOption(QStyleOptionViewItem* option) const override
    {
        QTreeWidget::initViewItemOption(option);
        if (!hasFocus() || !isActiveWindow())
        {
            option->state &= ~QStyle::State_Active;
        }
    }

    void focusInEvent(QFocusEvent* event) override
    {
        QTreeWidget::focusInEvent(event);
        viewport()->update();
    }

    void focusOutEvent(QFocusEvent* event) override
    {
        QTreeWidget::focusOutEvent(event);
        viewport()->update();
    }
};

} // namespace

SystemInformationWindow::SystemInformationWindow(const Session& session) : session(session), report(session)
{
    setWindowTitle(report.computerName().isEmpty() ? session.name() : report.computerName());
    setWindowIcon(QIcon::fromTheme(session.iconName(), QIcon::fromTheme(QStringLiteral("com.apple.SystemProfiler"),
            QIcon::fromTheme(QStringLiteral("preferences-system")))));
    // Mavericks' own window is 751 by 498, and no smaller than 400 by 322.
    resize(751, 498);
    setMinimumSize(400, 322);

    // A Mac sets this window's lists, report rows and empty notes in its small
    // face, eleven points where the rest of the desktop is set in thirteen.
    // SPSupport separately uses regular 13 pt for a whole-report title; the
    // rich builder receives that regular base through regular_report_font().
    QFont small = QApplication::font();
    const int body = small.pixelSize() > 0 ? small.pixelSize() : qRound(small.pointSizeF() * 4.0 / 3.0);
    small.setPixelSize(qMax(9, qRound(body * 11.0 / 13.0)));
    // A Mac's table sets fourteen points of text a row with two points between
    // them, and seventeen over the columns (SPWindow.nib). Read off a Mac's own
    // thirteen-point body, they come to sixteen points a row here and seventeen
    // over it.
    const int row_pitch = qMax(11, qRound(body * 16.0 / 13.0));
    const int header_depth = qMax(12, qRound(body * 17.0 / 13.0));

    auto* middle = new MacSplitter(Qt::Horizontal, 2, this);
    middle->setChildrenCollapsible(false);
    middle->setHandleWidth(qMax(1, qRound(body / 13.0)));

    // The sections, as the window's own outline view lists them. A Mac's list
    // steps a row in by itself and marks a group with the small triangle before
    // it, so the boxes and dashes a desktop's style draws are left out and the
    // rows are drawn as MacRowDelegate draws them.
    sidebar = new MacTree(middle);
    sidebar->setObjectName(QStringLiteral("sectionList"));
    sidebar->setHeaderHidden(true);
    sidebar->setRootIsDecorated(false);
    sidebar->setUniformRowHeights(true);
    sidebar->setSelectionMode(QAbstractItemView::SingleSelection);
    sidebar->setFrameShape(QFrame::NoFrame);
    // No indent of the style's own: the delegate sets each row's words in as
    // far as the row's depth asks for, and not a point further.
    sidebar->setIndentation(0);
    sidebar->setStyle(new MacListStyle(sidebar->style()));
    sidebar->setFont(small);
    auto* section_rows = new MacRowDelegate(20, 16, true, false);
    section_rows->setParent(sidebar);
    // A Mac sets the sections of this list sixteen points apart, as it sets
    // every table's rows.
    section_rows->set_row_height(row_pitch);
    sidebar->setItemDelegate(section_rows);

    auto* right = new MacSplitter(Qt::Vertical, 3, middle);
    right->setChildrenCollapsible(false);
    // The nib puts ten points between the 275-point Contents list and the
    // 192-point report, with the small dimple in that divider.
    right->setHandleWidth(qMax(1, qRound(body * 10.0 / 13.0)));

    // The items of the chosen part, under the column Mavericks names for them
    // ("Contents", or "USB Device Tree" over the buses).
    contents = new MacTree(right);
    contents->setObjectName(QStringLiteral("contentsList"));
    contents->setColumnCount(1);
    // The names over the columns are set by this window, in the same place in
    // from each column's edge that its rows keep to.
    contents->setHeader(new MacHeader(contents));
    contents->setHeaderLabels({session.word("contents", "Contents")});
    // The outline column takes the remaining room, so the band of a chosen row
    // and the header run on to the list's edge as a Mac's do.
    // The band over the columns is as deep as a Mac's own header view, which
    // takes seventeen points of the window's height and no more.
    contents->header()->setFixedHeight(header_depth);
    contents->header()->setStretchLastSection(false);
    // A click on a column's name sorts the list by that column, so the names
    // have to take a click. The arrow Qt would draw for the sorted column is
    // left to MacHeader, which sets it as a Mac's own tables do.
    contents->header()->setSectionsClickable(true);
    contents->header()->setSectionsMovable(false);
    contents->header()->setSortIndicatorShown(false);
    contents->setRootIsDecorated(false);
    contents->setUniformRowHeights(true);
    // SPWindow.nib sets allowsMultipleSelection on this outline (but not on
    // the sections outline), so Select All and extended selection belong here.
    contents->setSelectionMode(QAbstractItemView::ExtendedSelection);
    contents->setFrameShape(QFrame::NoFrame);
    contents->setIndentation(0);
    contents->setStyle(new MacListStyle(contents->style()));
    contents->setFont(small);
    // A plain list of items starts its words right under the column's own name;
    // only a list that opens (the buses of USB) steps its rows in, and showPart
    // sets the delegate that far in when it fills the list.
    auto* item_rows = new MacRowDelegate(column_inset, item_step, true, true, false);
    item_rows->setParent(contents);
    item_rows->set_row_height(row_pitch);
    contents->setItemDelegate(item_rows);
    contents_rows = item_rows;

    // The chosen item's rows, as the report's own text view has them.
    details = new MacReportText(right);
    details->setObjectName(QStringLiteral("reportDetails"));
    details->setReadOnly(true);
    // QTextEdit's read-only default does not include keyboard selection;
    // SPWindow.nib's selectable NSTextView allows both mouse and keyboard.
    details->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    details->setFrameShape(QFrame::NoFrame);
    // The nib's text container tracks the view's width; long values wrap
    // instead of disappearing behind a horizontal scroll bar.
    details->setLineWrapMode(QTextEdit::WidgetWidth);
    details->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    details->document()->setDocumentMargin(10);
    // A Mac sets each row's value in a column of its own, about 115 points in.
    details->setTabStopDistance(120);
    details->setFont(small);

    right->addWidget(contents);
    right->addWidget(details);
    // The nib's split: the items 275 points deep, the rows under them 192.
    right->setSizes({275, 192});

    middle->addWidget(sidebar);
    middle->addWidget(right);
    middle->setSizes({163, 588});
    // The sidebar keeps its width as the window grows, the rows take the room.
    middle->setStretchFactor(0, 0);
    middle->setStretchFactor(1, 1);

    // The way to what is shown, along the window's bottom edge.
    auto* path_bar = new PathBar(this);
    path_bar->setObjectName(QStringLiteral("pathBar"));
    // SPWindow.nib gives the path control twenty points.
    path_bar->setFixedHeight(qMax(14, qRound(body * 20.0 / 13.0)));
    // A Mac sets the way along the path bar in its small face too.
    path_bar->setFont(small);
    auto* path_layout = new QHBoxLayout(path_bar);
    path_layout->setContentsMargins(6, 0, 6, 0);
    path_layout->setSpacing(4);
    auto* computer = new QLabel(path_bar);
    computer->setObjectName(QStringLiteral("pathComputer"));
    computer->setPixmap(QIcon::fromTheme(QStringLiteral("computer")).pixmap(16, 16));
    path_layout->addWidget(computer);
    // The way itself, rebuilt as the person moves: a bar of its own keeps the
    // computer's picture where it is. No minimum-size constraint lets
    // NSPathCell's width algorithm, rather than the window minimum size,
    // decide how the components fit.
    auto* steps = new QWidget(path_bar);
    steps->setObjectName(QStringLiteral("pathSteps"));
    steps->setMinimumWidth(0);
    steps->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto* steps_layout = new QHBoxLayout(steps);
    steps_layout->setContentsMargins(0, 0, 0, 0);
    steps_layout->setSpacing(2);
    steps_layout->setSizeConstraint(QLayout::SetNoConstraint);
    path_layout->addWidget(steps, 1);
    this->path_bar = path_bar;
    this->path_steps = steps_layout;
    this->path_computer = computer;
    path_bar->installEventFilter(this);

    auto* central = new QWidget(this);
    auto* column = new QVBoxLayout(central);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(middle, 1);
    column->addWidget(path_bar);
    setCentralWidget(central);

    buildMenus();

    connect(sidebar, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item, QTreeWidgetItem*) {
        if (!item)
        {
            return;
        }
        if (item->data(0, PartRole).toInt() >= 0)
        {
            showPart(item);
        }
        else
        {
            showSection(item);
        }
    });
    // A click on a column's name sorts the list by that column, and a second
    // click turns the order round, as a Mac's own list does; the column sorted
    // by is the one the header turns blue.
    connect(contents->header(), &QHeaderView::sectionClicked, this, [this](int column) {
        auto* head = static_cast<MacHeader*>(contents->header());
        const Qt::SortOrder order = head->sorted_section() == column && head->sorted_order() == Qt::AscendingOrder
                                        ? Qt::DescendingOrder
                                        : Qt::AscendingOrder;
        head->set_sorted(column, order);
        sortContents(column, order);
        // sortTableColumn: finishes through outlineViewSelectionDidChange:.
        // Rebuild every selected object and reset the detail selection to zero.
        showItem(contents->currentItem() ? contents->currentItem()->data(0, ItemRole).toInt() : -1);
    });
    // outlineViewSelectionDidChange: iterates selectedRowIndexes, not just the
    // current row. SelectionChanged also avoids rendering an intermediate
    // current-row-only result while an extended selection is being changed.
    connect(contents, &QTreeWidget::itemSelectionChanged, this, [this]() {
        showItem(contents->currentItem() ? contents->currentItem()->data(0, ItemRole).toInt() : -1);
    });
    connect(contents, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem*) { numberRows(); });
    connect(contents, &QTreeWidget::itemCollapsed, this, [this](QTreeWidgetItem*) { numberRows(); });

    buildSidebar();
}

void SystemInformationWindow::buildMenus()
{
    // A Mac's menus for this window, in Mavericks' own order and under its own
    // words (SPApp.nib): the program's own menu, File, Edit, Window, Help. The
    // menu bar sets that first menu under the program's name, as a Mac folds an
    // application's menu under its name, and sets Quit under that name itself,
    // after a separator — which is why Quit is not among the items below.
    const auto word = [this](const char* key, const char* fallback) { return session.word(key, fallback); };
    // The keys each item answers to, as the nib sets them out: what a Mac calls
    // Command is this desktop's Ctrl.
    const auto keys = [](int extra, Qt::Key key) { return QKeySequence(int(Qt::CTRL) | extra | int(key)); };
    initializeSpeech();
    // Adds one item, with what it does and the keys that reach it; an item
    // without a way to be carried out stays greyed rather than going missing.
    const auto item = [this](QMenu* menu, const QString& name, const QKeySequence& shortcut,
                          std::function<void()> action) {
        auto* entry = menu->addAction(name);
        if (!shortcut.isEmpty())
        {
            entry->setShortcut(shortcut);
            // A modal save/find/print panel or an exec'ing context menu owns
            // keys while it is open. WindowShortcut keeps Ctrl-W/Ctrl-Q from
            // closing the report out from under that UI.
            entry->setShortcutContext(Qt::WindowShortcut);
            addAction(entry);
        }
        if (action)
        {
            connect(entry, &QAction::triggered, this, action);
        }
        else
        {
            entry->setEnabled(false);
        }
        return entry;
    };

    QMenu* application = menuBar()->addMenu(menu_bar_name(session));
    // The words are asked for by the panel itself when the item is chosen: a
    // lambda kept from this frame would be read after the frame is gone.
    item(application, session.word("menu_about", "About System Information"), QKeySequence(),
        [this]() { show_about(this, session); });
    application->addSeparator();
    // A Mac fills Services from the applications that offer one. Nothing on this
    // desktop offers any, so the menu says so in a greyed line of its own, as
    // the desktop's other programs say it (AquaApp's own application menu).
    QMenu* services = application->addMenu(word("menu_services", "Services"));
    services->addAction(word("menu_no_services", "No Services Apply"))->setEnabled(false);
    application->addSeparator();
    item(application, session.word("menu_hide", "Hide System Information"), keys(Qt::NoModifier, Qt::Key_H),
        [this]() {
            // NSApplication's hide: takes every window of the application out
            // of sight, including a floating find or About panel.
            for (QWidget* window : QApplication::topLevelWidgets())
            {
                if (window->isWindow() && window->isVisible())
                {
                    window->hide();
                }
            }
        });
    const auto show_all_local = [this]() {
        for (QWidget* window : QApplication::topLevelWidgets())
        {
            if (window->isWindow() && window->isHidden() && !window->isMinimized())
            {
                window->showNormal();
            }
        }
        raise();
        activateWindow();
    };
#ifdef HAVE_WAYLAND_TOPLEVELS
    hide_others_action = item(application, session.word("menu_hide_others", "Hide Others"), keys(Qt::ALT, Qt::Key_H),
        []() { WaylandToplevels::hideOthers(); });
    show_all_action = item(application, session.word("menu_show_all", "Show All"), QKeySequence(),
        [show_all_local]() {
            WaylandToplevels::showAll();
            show_all_local();
        });
#else
    hide_others_action = item(application, session.word("menu_hide_others", "Hide Others"), keys(Qt::ALT, Qt::Key_H),
        std::function<void()>());
    // Showing this application's own hidden windows does not need compositor
    // support, so this half of Show All remains useful on every platform.
    show_all_action = item(application, session.word("menu_show_all", "Show All"), QKeySequence(), show_all_local);
#endif
    connect(application, &QMenu::aboutToShow, this, [this]() {
#ifdef HAVE_WAYLAND_TOPLEVELS
        hide_others_action->setEnabled(WaylandToplevels::available());
#else
        hide_others_action->setEnabled(false);
#endif
        show_all_action->setEnabled(true);
    });
    // Darwinism's app-name menu appends Quit itself (PanelItems.qml), so this
    // menu deliberately does not add a second Quit entry.

    QMenu* file = menuBar()->addMenu(word("menu_file", "File"));
    // The window shows the report itself, so this brings the report back in
    // front rather than opening a second one.
    item(file, session.word("menu_show_report", "Show System Report"), keys(Qt::NoModifier, Qt::Key_N), [this]() {
        showNormal();
        raise();
        activateWindow();
    });
    item(file, session.word("menu_open", "Open…"), keys(Qt::NoModifier, Qt::Key_O), std::function<void()>());
    QMenu* recent = file->addMenu(word("menu_open_recent", "Open Recent"));
    item(recent, session.word("menu_recent_clear", "Clear Menu"), QKeySequence(), std::function<void()>());
    file->addSeparator();
    item(file, session.word("menu_close", "Close"), keys(Qt::NoModifier, Qt::Key_W), [this]() { close(); });
    item(file, session.word("menu_save", "Save…"), QKeySequence::Save, [this]() {
        const QString error = saveReport();
        if (!error.isEmpty())
        {
            QMessageBox::warning(this, session.word("menu_save", "Save…"), error);
        }
    });
    file->addSeparator();
    item(file, session.word("menu_refresh", "Refresh Information"), keys(Qt::NoModifier, Qt::Key_R),
        [this]() { refreshReport(); });
    detail_action = item(file, session.word("menu_show_less", "Show Less Information"), QKeySequence(), [this]() {
        // SPWindowController::selectDetailLevel: toggles SPDocument between
        // its full level (1) and the level used by Show Less Information (0).
        detail_level = detail_level < 1 ? 1 : 0;
        refreshReport();
        updateDetailAction();
    });
    connect(file, &QMenu::aboutToShow, this, [this]() {
        updateDetailAction();
        updateFindActions();
        updateSpeechActions();
    });
    file->addSeparator();
    item(file, session.word("menu_send_to_apple", "Send to Apple…"), QKeySequence(), std::function<void()>());
    speak_serial_action = item(file, session.word("menu_speak_serial", "Speak Serial Number"), keys(Qt::NoModifier, Qt::Key_4),
        [this]() {
            QString serial = report.serialNumber();
            if (serial.isEmpty())
            {
                return;
            }
            QString spaced;
            spaced.reserve(serial.size() * 2 - 1);
            for (int index = 0; index < serial.size(); ++index)
            {
                if (index > 0)
                {
                    spaced.append(QLatin1Char(' '));
                }
                spaced.append(serial.at(index));
            }
            speakText(spaced);
        });
    file->addSeparator();
    item(file, session.word("menu_print", "Print…"), QKeySequence::Print, [this]() { printReport(); });

    QMenu* edit = menuBar()->addMenu(word("menu_edit", "Edit"));
    // Edit follows the first responder. The report itself cannot be written,
    // but the Find panel's field can, so Cut/Copy/Paste belong to it while it
    // is key instead of always operating on the report behind the panel.
    cut_action = item(edit, session.word("menu_cut", "Cut"), QKeySequence::Cut, [this]() {
        if (QLineEdit* line = editLine())
        {
            line->cut();
        }
    });
    const auto focused_list = [this]() -> QTreeWidget* {
        if (contents->hasFocus())
        {
            return contents;
        }
        if (sidebar->hasFocus())
        {
            return sidebar;
        }
        return list_with_focus;
    };
    copy_action = item(edit, session.word("menu_copy", "Copy"), QKeySequence::Copy, [this]() {
        if (QLineEdit* line = editLine())
        {
            line->copy();
        }
        else if (report_with_focus && details->textCursor().hasSelection())
        {
            details->copy();
        }
    });
    paste_action = item(edit, session.word("menu_paste", "Paste"), QKeySequence::Paste, [this]() {
        if (QLineEdit* line = editLine())
        {
            line->paste();
        }
    });
    delete_action = item(edit, session.word("menu_delete", "Delete"), QKeySequence(), [this]() {
        if (QLineEdit* line = editLine(); line && line->hasSelectedText())
        {
            line->del();
        }
    });
    select_all_action = item(edit, session.word("menu_select_all", "Select All"), QKeySequence::SelectAll,
        [this, focused_list]() {
            if (QLineEdit* line = editLine())
            {
                line->selectAll();
                return;
            }
            QTreeWidget* list = focused_list();
            if (list == contents)
            {
                // The Contents outline allows multiple selection in the nib.
                contents->selectAll();
            }
            else if (!list && report_with_focus)
            {
                details->selectAll();
            }
            // The sections outline is single-selection; NSTableView's
            // selectAll: consequently leaves its one current row unchanged.
        });
    edit->addSeparator();
    QMenu* find = edit->addMenu(word("menu_find", "Find"));
    item(find, session.word("menu_find_find", "Find…"), keys(Qt::NoModifier, Qt::Key_F),
        [this]() { findInReport(true); });
    item(find, session.word("menu_find_next", "Find Next"), keys(Qt::NoModifier, Qt::Key_G),
        [this]() { findStep(true); });
    item(find, session.word("menu_find_previous", "Find Previous"), keys(Qt::SHIFT, Qt::Key_G),
        [this]() { findStep(false); });
    find_selection_action = item(
        find, session.word("menu_find_selection", "Use Selection for Find"), keys(Qt::NoModifier, Qt::Key_E), [this]() {
        // performFindPanelAction: first makes the report text view the first
        // responder; a row in either outline is not a find selection.
        details->setFocus();
        const QString chosen_words = details->textCursor().selectedText();
        if (!chosen_words.isEmpty())
        {
            find_term = chosen_words;
            if (find_panel)
            {
                if (auto* field = find_panel->findChild<QLineEdit*>(QStringLiteral("findField")))
                {
                    field->setText(chosen_words);
                }
            }
        }
        updateFindActions();
    });
    item(find, session.word("menu_find_jump", "Jump to Selection"), keys(Qt::NoModifier, Qt::Key_J),
        [this]() {
            details->setFocus();
            details->ensureCursorVisible();
            QScrollBar* scroll = details->verticalScrollBar();
            const int delta = details->cursorRect().center().y() - details->viewport()->height() / 2;
            scroll->setValue(scroll->value() + delta);
        });

    // NSTextView builds this menu dynamically. For the report's archived
    // flags (selectable, not editable, rich text, usesFontPanel) Mavericks
    // keeps Cut/Copy/Paste, Font, Spelling and Grammar, the remaining
    // Substitutions and Speech; it removes Select All, Transformations,
    // Writing Direction and Layout Orientation. The lists take no right-click.
    auto* report_menu = new QMenu(this);
    report_menu->setObjectName(QStringLiteral("reportContextMenu"));
    QAction* cut_here = report_menu->addAction(session.word("menu_cut", "Cut"));
    cut_here->setEnabled(false);
    QAction* copy_here = report_menu->addAction(session.word("menu_copy", "Copy"));
    connect(copy_here, &QAction::triggered, this, [this]() { copy_action->trigger(); });
    QAction* paste_here = report_menu->addAction(session.word("menu_paste", "Paste"));
    paste_here->setEnabled(false);
    report_menu->addSeparator();

    // AppKit keeps these submenus even where validation greys their items.
    // Font panel commands remain enabled for selectable rich text, while trait
    // changes require editing. validateUserInterfaceItem: also routes
    // orderFrontSubstitutionsPanel: through isEditable, so Show Substitutions
    // is correctly grey here. Show Spelling and Grammar instead uses the
    // isSelectable branch in Mavericks; it stays grey only because Darwinism
    // has no spelling backend, which remains a known functional limitation.
    const auto grey_item = [](QMenu* menu, const QString& title) {
        QAction* entry = menu->addAction(title);
        entry->setEnabled(false);
        return entry;
    };
    QMenu* font_menu = report_menu->addMenu(word("menu_font", "Font"));
    font_menu->setObjectName(QStringLiteral("reportFontMenu"));
    const auto show_font_panel = [this](const QString& title) {
        bool accepted = false;
        const QFont chosen = QFontDialog::getFont(&accepted, details->currentFont(), this, title);
        if (accepted)
        {
            // QTextEdit applies this to the selected rich-text range, as
            // NSTextView's font panel does; without a selection it changes the
            // current typing attributes only.
            details->setCurrentFont(chosen);
        }
    };
    QAction* show_fonts = font_menu->addAction(word("menu_show_fonts", "Show Fonts"));
    connect(show_fonts, &QAction::triggered, this,
        [this, show_font_panel, word]() { show_font_panel(word("menu_show_fonts", "Show Fonts")); });
    grey_item(font_menu, word("menu_bold", "Bold"));
    grey_item(font_menu, word("menu_italic", "Italic"));
    grey_item(font_menu, word("menu_underline", "Underline"));
    grey_item(font_menu, word("menu_outline", "Outline"));
    QAction* styles = font_menu->addAction(word("menu_styles", "Styles…"));
    connect(styles, &QAction::triggered, this,
        [this, show_font_panel, word]() { show_font_panel(word("menu_styles", "Styles…")); });
    QAction* show_colors = font_menu->addAction(word("menu_show_colors", "Show Colors"));
    connect(show_colors, &QAction::triggered, this, [this, word]() {
        const QColor chosen = QColorDialog::getColor(details->textColor(), this,
            word("menu_show_colors", "Show Colors"));
        if (chosen.isValid())
        {
            details->setTextColor(chosen);
        }
    });

    QMenu* spelling_menu = report_menu->addMenu(word("menu_spelling_grammar", "Spelling and Grammar"));
    spelling_menu->setObjectName(QStringLiteral("reportSpellingMenu"));
    grey_item(spelling_menu, word("menu_show_spelling", "Show Spelling and Grammar"));
    grey_item(spelling_menu, word("menu_check_document", "Check Document Now"));
    spelling_menu->addSeparator();
    grey_item(spelling_menu, word("menu_check_spelling_typing", "Check Spelling While Typing"));
    grey_item(spelling_menu, word("menu_check_grammar", "Check Grammar With Spelling"));
    grey_item(spelling_menu, word("menu_correct_spelling", "Correct Spelling Automatically"));

    QMenu* substitutions_menu = report_menu->addMenu(word("menu_substitutions", "Substitutions"));
    substitutions_menu->setObjectName(QStringLiteral("reportSubstitutionsMenu"));
    grey_item(substitutions_menu, word("menu_show_substitutions", "Show Substitutions"));
    substitutions_menu->addSeparator();
    grey_item(substitutions_menu, word("menu_smart_copy_paste", "Smart Copy/Paste"));
    grey_item(substitutions_menu, word("menu_smart_quotes", "Smart Quotes"));
    grey_item(substitutions_menu, word("menu_smart_dashes", "Smart Dashes"));
    grey_item(substitutions_menu, word("menu_smart_links", "Smart Links"));
    grey_item(substitutions_menu, word("menu_data_detectors", "Data Detectors"));
    grey_item(substitutions_menu, word("menu_text_replacement", "Text Replacement"));

    QMenu* speech_menu = report_menu->addMenu(word("menu_speech", "Speech"));
    speech_menu->setObjectName(QStringLiteral("reportSpeechMenu"));
    context_start_speaking_action = speech_menu->addAction(word("menu_start_speaking", "Start Speaking"));
    connect(context_start_speaking_action, &QAction::triggered, this, [this]() {
        QString text = details->textCursor().hasSelection() ? details->textCursor().selectedText()
                                                             : details->toPlainText();
        text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
        speakText(text);
    });
    context_stop_speaking_action = speech_menu->addAction(word("menu_stop_speaking", "Stop Speaking"));
    connect(context_stop_speaking_action, &QAction::triggered, this, [this]() { speakText(QString()); });
    connect(report_menu, &QMenu::aboutToShow, this, [this, copy_here]() {
        updateEditActions();
        copy_here->setEnabled(copy_action->isEnabled());
        updateSpeechActions();
    });
    configureMavericksReportContextMenu(report_menu);
    static_cast<MacReportText*>(details)->set_report_menu(report_menu);

    connect(details, &QTextEdit::copyAvailable, this, [this](bool) { updateEditActions(); });
    connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) {
        if (now == contents || (now && contents->isAncestorOf(now)))
        {
            list_with_focus = contents;
            line_with_focus = nullptr;
            report_with_focus = false;
        }
        else if (now == sidebar || (now && sidebar->isAncestorOf(now)))
        {
            list_with_focus = sidebar;
            line_with_focus = nullptr;
            report_with_focus = false;
        }
        else if (now == details || (now && details->isAncestorOf(now)))
        {
            list_with_focus = nullptr;
            line_with_focus = nullptr;
            report_with_focus = true;
        }
        else if (auto* line = qobject_cast<QLineEdit*>(now))
        {
            list_with_focus = nullptr;
            line_with_focus = line;
            report_with_focus = false;
        }
        else if (!QApplication::activePopupWidget())
        {
            // A menu popup preserves the responder that was using the keys; an
            // ordinary focus change away from it does not.
            list_with_focus = nullptr;
            line_with_focus = nullptr;
            report_with_focus = false;
        }
        updateEditActions();
    });
    updateEditActions();
    connect(edit, &QMenu::aboutToShow, this, [this]() { updateEditActions(); });
    connect(QApplication::clipboard(), &QClipboard::dataChanged, this, [this]() { updateEditActions(); });
    connect(details, &QTextEdit::textChanged, this, [this]() {
        updateEditActions();
        updateSpeechActions();
    });

    QMenu* window = menuBar()->addMenu(word("menu_window", "Window"));
    item(window, session.word("menu_minimize", "Minimize"), keys(Qt::NoModifier, Qt::Key_M),
        [this]() { showMinimized(); });
    item(window, session.word("menu_zoom", "Zoom"), QKeySequence(), [this]() {
        if (isMaximized())
        {
            showNormal();
        }
        else
        {
            showMaximized();
        }
    });
    window->addSeparator();
    // A Mac reaches the Mavericks About This Mac window from this menu (Command-I).
    // The Apple menu's same-named item opens the separate classic OS X logo panel.
    about_mac_action = item(window, session.word("menu_about_mac", "About This Mac"), keys(Qt::NoModifier, Qt::Key_I),
        []() {
            const QString program = QStandardPaths::findExecutable(QStringLiteral("darwinism-about"));
            if (!program.isEmpty())
            {
                QProcess::startDetached(program, {});
            }
        });
    item(window, session.word("menu_network_utility", "Network Utility"), QKeySequence(), std::function<void()>());
    window->addSeparator();
    item(window, session.word("menu_bring_all", "Bring All to Front"), QKeySequence(), [this]() {
        raise();
        activateWindow();
    });
    // _NSWindowsMenu gets its document list from AppKit after Bring All to
    // Front. This port has one document window; floating panels do not belong.
    QAction* window_list_start = window->addSeparator();
    connect(window, &QMenu::aboutToShow, this, [this, window, window_list_start]() {
        about_mac_action->setEnabled(
            !QStandardPaths::findExecutable(QStringLiteral("darwinism-about")).isEmpty());
        const QList<QAction*> entries = window->actions();
        const int first_dynamic = entries.indexOf(window_list_start) + 1;
        for (int index = entries.size() - 1; index >= first_dynamic; --index)
        {
            delete entries.at(index);
        }
        if (!windowTitle().isEmpty())
        {
            QAction* entry = window->addAction(windowTitle());
            entry->setCheckable(true);
            entry->setChecked(isActiveWindow());
            connect(entry, &QAction::triggered, this, [this]() {
                showNormal();
                raise();
                activateWindow();
            });
        }
    });

    QMenu* help = menuBar()->addMenu(word("menu_help", "Help"));
    item(help, session.word("menu_help_page", "System Information Help"), keys(Qt::SHIFT, Qt::Key_Question),
        std::function<void()>());

    // The shell owns the visible Quit item. Keep a window-local shortcut for
    // standalone Linux runs without exporting a duplicate menu entry.
    auto* quit_shortcut = new QAction(this);
    quit_shortcut->setShortcut(QKeySequence(QStringLiteral("Ctrl+Q")));
    quit_shortcut->setShortcutContext(Qt::WindowShortcut);
    connect(quit_shortcut, &QAction::triggered, qApp, []() { QApplication::closeAllWindows(); });
    addAction(quit_shortcut);
    updateDetailAction();
    updateFindActions();
    updateSpeechActions();
    about_mac_action->setEnabled(
        !QStandardPaths::findExecutable(QStringLiteral("darwinism-about")).isEmpty());
#ifdef HAVE_WAYLAND_TOPLEVELS
    hide_others_action->setEnabled(WaylandToplevels::available());
#else
    hide_others_action->setEnabled(false);
#endif
    show_all_action->setEnabled(true);
}

void SystemInformationWindow::updateDetailAction()
{
    if (!detail_action)
    {
        return;
    }
    // SPWindowController::validateMenuItem: uses the opposite title at the
    // reduced level and enables Show More only below maximumDetailLevel (1).
    const bool less = detail_level < 1;
    detail_action->setText(less ? session.word("menu_show_more", "Show More Information")
                                : session.word("menu_show_less", "Show Less Information"));
    // Both available levels (0 and 1) have a valid opposite destination.
    detail_action->setEnabled(true);
}

QLineEdit* SystemInformationWindow::editLine() const
{
    if (auto* line = qobject_cast<QLineEdit*>(QApplication::focusWidget()))
    {
        return line;
    }
    return line_with_focus.data();
}

void SystemInformationWindow::updateEditActions()
{
    QLineEdit* line = editLine();
    const bool line_active = line && (line->hasFocus() || QApplication::activePopupWidget());
    if (line_active)
    {
        const bool selected = line->hasSelectedText();
        const bool writable = !line->isReadOnly();
        cut_action->setEnabled(selected && writable);
        copy_action->setEnabled(selected);
        paste_action->setEnabled(writable && !QApplication::clipboard()->text().isEmpty());
        delete_action->setEnabled(selected && writable);
        select_all_action->setEnabled(!line->text().isEmpty());
    }
    else
    {
        const bool report_active = report_with_focus && !list_with_focus;
        cut_action->setEnabled(false);
        copy_action->setEnabled(report_active && details->textCursor().hasSelection());
        paste_action->setEnabled(false);
        delete_action->setEnabled(false);
        select_all_action->setEnabled(report_active || list_with_focus);
    }
    updateFindActions();
}

void SystemInformationWindow::updateFindActions()
{
    if (!find_selection_action)
    {
        return;
    }
    // _NSFindPanelTextFinder refuses SetSearchString while its own panel is
    // key; otherwise NSTextFinder enables it for a nonempty selected range.
    const QLineEdit* field = find_panel
        ? find_panel->findChild<QLineEdit*>(QStringLiteral("findField")) : nullptr;
    const bool finding_in_panel = find_panel
        && (find_panel->isActiveWindow() || (field && field->hasFocus()));
    find_selection_action->setEnabled(details && details->textCursor().hasSelection() && !finding_in_panel);
}

void SystemInformationWindow::initializeSpeech()
{
#ifdef HAVE_QT_TEXT_TO_SPEECH
    const QStringList available = QTextToSpeech::availableEngines();
    // An installed plugin is not necessarily usable: its runtime library or
    // speech daemon may be absent. Try the real offline and daemon engines and
    // keep the first one that initializes; never use Qt's mock engine as a
    // pretend voice. With neither working, Speech stays grey honestly.
    for (const QString& engine : {QStringLiteral("flite"), QStringLiteral("speechd")})
    {
        if (!available.contains(engine))
        {
            continue;
        }
        auto* candidate = new QTextToSpeech(engine, this);
        if (candidate->state() == QTextToSpeech::Error)
        {
            delete candidate;
            continue;
        }
        speech = candidate;
        break;
    }
    if (!speech)
    {
        return;
    }
    connect(speech, &QTextToSpeech::stateChanged, this,
        [this](QTextToSpeech::State) { updateSpeechActions(); });
    connect(speech, &QTextToSpeech::errorOccurred, this,
        [this](QTextToSpeech::ErrorReason, const QString&) { updateSpeechActions(); });
#endif
}

void SystemInformationWindow::updateSpeechActions()
{
    bool available = false;
    bool busy = false;
#ifdef HAVE_QT_TEXT_TO_SPEECH
    available = speech && speech->state() != QTextToSpeech::Error;
    busy = speech && (speech->state() == QTextToSpeech::Speaking
                      || speech->state() == QTextToSpeech::Synthesizing);
#endif
    if (speak_serial_action)
    {
        // SPWindowController::validateMenuItem: requires a real serial and no
        // speech already running anywhere in the application.
        speak_serial_action->setEnabled(available && !busy && !report.serialNumber().isEmpty());
    }
    if (context_start_speaking_action)
    {
        // NSTextView validates Start Speaking from nonempty text; with no
        // selection its action speaks the whole report.
        context_start_speaking_action->setEnabled(available && details && !details->toPlainText().isEmpty());
    }
    if (context_stop_speaking_action)
    {
        context_stop_speaking_action->setEnabled(available && busy);
    }
}

void SystemInformationWindow::speakText(const QString& text)
{
#ifdef HAVE_QT_TEXT_TO_SPEECH
    if (!speech)
    {
        return;
    }
    speech->stop();
    if (!text.isEmpty())
    {
        speech->say(text);
    }
    updateSpeechActions();
#else
    Q_UNUSED(text);
#endif
}

void SystemInformationWindow::findInReport(bool forward)
{
    Q_UNUSED(forward);
    if (!find_panel)
    {
        // NSTextView uses its standard, non-modal find panel. It is not a
        // modal question dialog and it does not turn Find into a report-wide
        // tree search.
        auto* panel = new QDialog(this);
        panel->setObjectName(QStringLiteral("findPanel"));
        panel->setWindowTitle(session.word("menu_find", "Find"));
        panel->setModal(false);
        panel->setAttribute(Qt::WA_DeleteOnClose);
        panel->setWindowFlags(Qt::Tool | Qt::WindowTitleHint | Qt::WindowCloseButtonHint);

        auto* column = new QVBoxLayout(panel);
        auto* field_row = new QHBoxLayout;
        auto* label = new QLabel(session.word("find_prompt", "Find:"), panel);
        auto* field = new QLineEdit(find_term, panel);
        field->setObjectName(QStringLiteral("findField"));
        field_row->addWidget(label);
        field_row->addWidget(field, 1);
        column->addLayout(field_row);

        auto* buttons = new QHBoxLayout;
        buttons->addStretch(1);
        auto* next = new QPushButton(session.word("find_next_button", "Next"), panel);
        next->setObjectName(QStringLiteral("findNext"));
        auto* previous = new QPushButton(session.word("find_previous_button", "Previous"), panel);
        previous->setObjectName(QStringLiteral("findPrevious"));
        auto* done = new QPushButton(session.word("find_done", "Done"), panel);
        done->setObjectName(QStringLiteral("findDone"));
        buttons->addWidget(next);
        buttons->addWidget(previous);
        buttons->addWidget(done);
        column->addLayout(buttons);

        connect(field, &QLineEdit::textChanged, this, [this](const QString& text) {
            find_term = text;
            updateEditActions();
        });
        connect(field, &QLineEdit::selectionChanged, this, [this]() { updateEditActions(); });
        connect(field, &QLineEdit::returnPressed, this, [this]() { findStep(true); });
        connect(next, &QPushButton::clicked, this, [this]() { findStep(true); });
        connect(previous, &QPushButton::clicked, this, [this]() { findStep(false); });
        connect(done, &QPushButton::clicked, panel, &QDialog::close);
        find_panel = panel;
        panel->resize(qMax(360, panel->sizeHint().width()), panel->sizeHint().height());
        // Like the standard find panel, this is a fixed-size floating panel,
        // not another document window to minimize or zoom.
        panel->setFixedSize(panel->size());
    }
    find_panel->show();
    find_panel->raise();
    find_panel->activateWindow();
    if (auto* field = find_panel->findChild<QLineEdit*>(QStringLiteral("findField")))
    {
        field->setFocus();
        field->selectAll();
    }
}

void SystemInformationWindow::findStep(bool forward)
{
    if (find_term.isEmpty())
    {
        findInReport(forward);
        return;
    }
    if (!find_panel)
    {
        findInReport(forward);
    }

    QTextDocument::FindFlags direction;
    if (!forward)
    {
        direction |= QTextDocument::FindBackward;
    }
    QTextCursor found = details->document()->find(find_term, details->textCursor(), direction);
    if (found.isNull())
    {
        // NSTextFinder continues at the other end of the same text view.
        QTextCursor from(details->document());
        from.movePosition(forward ? QTextCursor::Start : QTextCursor::End);
        found = details->document()->find(find_term, from, direction);
    }
    if (found.isNull())
    {
        return;
    }
    details->setTextCursor(found);
    details->ensureCursorVisible();
    if (!find_panel || !find_panel->isVisible())
    {
        details->setFocus();
    }
}

void SystemInformationWindow::buildSidebar()
{
    const QSignalBlocker quiet(sidebar);
    const int kept_section = chosen ? chosen->data(0, SectionRole).toInt() : 0;
    const int kept_part = chosen ? chosen->data(0, PartRole).toInt() : -1;

    sidebar->clear();
    const QList<ReportSection> sections = report.sections(detail_level);
    QTreeWidgetItem* wanted = nullptr;
    for (int index = 0; index < sections.size(); ++index)
    {
        auto* section = new QTreeWidgetItem(sidebar, {sections[index].name});
        section->setData(0, SectionRole, index);
        section->setData(0, PartRole, -1);
        for (int part = 0; part < sections[index].parts.size(); ++part)
        {
            auto* child = new QTreeWidgetItem(section, {sections[index].parts[part].name});
            child->setData(0, SectionRole, index);
            child->setData(0, PartRole, part);
            if (index == kept_section && part == kept_part)
            {
                wanted = child;
            }
        }
        if (index == kept_section && kept_part < 0)
        {
            wanted = section;
        }
    }
    sidebar->expandAll();
    if (!wanted && sidebar->topLevelItemCount() > 0)
    {
        wanted = sidebar->topLevelItem(0);
    }
    chosen = wanted;
    if (wanted)
    {
        sidebar->setCurrentItem(wanted);
    }
    if (wanted && wanted->data(0, PartRole).toInt() >= 0)
    {
        showPart(wanted);
    }
    else if (wanted)
    {
        showSection(wanted);
    }
}

void SystemInformationWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    // Steer focus only on the first show. On later raises, keep the widget the
    // person was using; on the overview page the sidebar is the visible list.
    if (first_show)
    {
        first_show = false;
        if (contents->isVisible())
        {
            contents->setFocus();
        }
        else
        {
            sidebar->setFocus();
        }
    }
}

void SystemInformationWindow::changeEvent(QEvent* event)
{
    QMainWindow::changeEvent(event);
    if (event->type() == QEvent::ActivationChange || event->type() == QEvent::WindowStateChange)
    {
        sidebar->viewport()->update();
        contents->viewport()->update();
        // The band over the sorted column is blue only while this window is in
        // front, so the header is asked to draw itself again.
        contents->header()->viewport()->update();
    }
}

void SystemInformationWindow::fillContents(const QList<ReportItem>& items, QTreeWidgetItem* parent)
{
    for (const ReportItem& item : items)
    {
        auto* row = parent ? new MacTreeItem(parent) : new MacTreeItem(contents);
        row->setText(0, item.name);
        row->setData(0, ItemRole, shown_items.size());
        // A Mac's list carries a column for some of an item's rows beside its
        // name: Type, Bus and Slot beside a video card.
        for (int column = 0; column < shown_columns.size(); ++column)
        {
            for (const ReportRow& value : item.rows)
            {
                if (!value.heading && value.label == shown_columns[column])
                {
                    row->setText(column + 1, value.value);
                    break;
                }
            }
        }
        shown_items.append(item);
        QList<ReportItem> outline_children;
        for (const ReportItem& child : item.children)
        {
            // Array-of-dictionaries groups belong to the rich/plain report,
            // not to the Contents outline (Graphics/Displays' monitors).
            if (child.group_row < 0)
            {
                outline_children.append(child);
            }
        }
        fillContents(outline_children, row);
    }
}

void SystemInformationWindow::sortContents(int column, Qt::SortOrder order)
{
    sortTopLevelItems(contents, column, order);
    numberRows();
}

void SystemInformationWindow::resetContentsSort()
{
    auto* head = static_cast<MacHeader*>(contents->header());
    head->set_sorted(0, Qt::AscendingOrder);
    sortContents(0, Qt::AscendingOrder);
}

void SystemInformationWindow::numberRows()
{
    int number = 0;
    // Stripes follow the rows a person can actually see. QTreeWidgetItemIterator
    // also visits collapsed children, which made parity jump after expanding a
    // USB bus; walk only expanded branches instead.
    std::function<void(QTreeWidgetItem*)> visit = [&](QTreeWidgetItem* item) {
        if (item->isHidden())
        {
            return;
        }
        item->setData(0, RowNumberRole, number++);
        if (item->isExpanded())
        {
            for (int child = 0; child < item->childCount(); ++child)
            {
                visit(item->child(child));
            }
        }
    };
    for (int row = 0; row < contents->topLevelItemCount(); ++row)
    {
        visit(contents->topLevelItem(row));
    }
    contents->viewport()->update();
}

void SystemInformationWindow::showSection(QTreeWidgetItem* section)
{
    const QList<ReportSection> sections = report.sections(detail_level);
    const int index = section->data(0, SectionRole).toInt();
    if (index < 0 || index >= sections.size())
    {
        return;
    }
    chosen = section;
    shown_section = sections[index].name;
    shown_part.clear();
    shown_note.clear();
    shown_items.clear();
    shown_columns.clear();
    // Contents is hidden on this text path. The next showPart restores the
    // recovered initial sort instead of carrying a click over from another part.
    const QSignalBlocker quiet(contents);
    contents->clear();
    contents->setColumnCount(1);
    contents->setHeaderLabels({session.word("contents", "Contents")});
    fillContents(sections[index].overview, nullptr);
    numberRows();
    // A Mac shows a section's own overview with no list over it, the words
    // taking the whole side.
    contents->setVisible(false);
    list_shown = false;
    // The section overview takes the text path and appends every overview
    // object. It does not display only whichever row happens to be current in
    // the hidden Contents outline.
    showItems(sections[index].overview, -1);
}

void SystemInformationWindow::showPart(QTreeWidgetItem* part)
{
    const QList<ReportSection> sections = report.sections(detail_level);
    const int index = part->data(0, SectionRole).toInt();
    const int number = part->data(0, PartRole).toInt();
    if (index < 0 || index >= sections.size() || number < 0 || number >= sections[index].parts.size())
    {
        return;
    }
    chosen = part;
    shown_section = sections[index].name;
    shown_part = sections[index].parts[number].name;
    shown_note = sections[index].parts[number].note;
    shown_items.clear();
    const QSignalBlocker quiet(contents);
    contents->clear();
    const ReportPart& chosen_part = sections[index].parts[number];
    // Reporter-defined columns stay in the table even when a particular
    // machine has no value for them (Mavericks still shows Graphics/Displays'
    // Slot column with empty cells). An empty part has no item table to fill.
    shown_columns.clear();
    if (!chosen_part.items.isEmpty())
    {
        shown_columns = chosen_part.extra_columns;
    }
    QStringList headers;
    headers.append(chosen_part.column.isEmpty() ? chosen_part.name : chosen_part.column);
    headers.append(shown_columns);
    contents->setColumnCount(headers.size());
    contents->setHeaderLabels(headers);
    // The outline/name column takes the room left after the reporter's
    // fixed-width value columns, as the Mavericks table does.
    for (int column = 0; column < headers.size(); ++column)
    {
        contents->header()->setSectionResizeMode(
            column, column == 0 ? QHeaderView::Stretch : QHeaderView::Fixed);
    }
    const bool text_view = shouldUseTextView(headers.size(), chosen_part.items);
    contents->setVisible(!text_view);
    list_shown = !text_view;
    // A part whose items open is the only one that steps its rows in; every
    // other part sets its names flush under the first column's own name, and
    // the rows that open carry their triangle in the step before them.
    const bool opens = std::any_of(chosen_part.items.cbegin(), chosen_part.items.cend(),
        [](const ReportItem& item) {
            return std::any_of(item.children.cbegin(), item.children.cend(),
                [](const ReportItem& child) { return child.group_row < 0; });
        });
    auto* rows = static_cast<MacRowDelegate*>(contents_rows);
    // A column's own name is set in off the list's edge; a row of a list that
    // does not open starts under it, and one of a list that does starts a step
    // further in, with its triangle in the step before it.
    rows->set_inset(column_inset + (opens ? item_step : 0));
    fillContents(chosen_part.items, nullptr);
    // _prepareToDisplayDataType: clears the old indicator and
    // _displayResultsForDataType: calls sortTableColumn: on the first column
    // after every display. In the verified left-to-right path every part thus
    // starts ascending by name; a header click toggles only the visible list.
    auto* head = static_cast<MacHeader*>(contents->header());
    resetContentsSort();
    // Each column as wide as what it holds, now that it holds it: the widest
    // row of the column with the place its branch takes, its header included.
    const QFontMetrics measures(contents->font());
    for (int column = 1; column < headers.size(); ++column)
    {
        // The header is drawn at column_inset, while rows in a tree may be
        // deeper. Measure every depth, not just the first three. Column zero
        // is the stretching outline column and needs no fixed width.
        int widest = measures.horizontalAdvance(headers[column]) + column_inset;
        if (column == head->sorted_section())
        {
            widest += MacHeader::arrow_room;
        }
        const auto wide_enough = [&](const QString& text, int depth) {
            const int inset = column == 0 ? rows->words_left(depth) : column_inset;
            return measures.horizontalAdvance(text) + inset;
        };
        for (QTreeWidgetItemIterator it(contents); *it; ++it)
        {
            int depth = 0;
            for (QTreeWidgetItem* parent = (*it)->parent(); parent; parent = parent->parent())
            {
                ++depth;
            }
            widest = qMax(widest, wide_enough((*it)->text(column), depth));
        }
        contents->setColumnWidth(column, widest + 14);
    }
    contents->expandAll();
    // expandAll is deliberately inside the signal blocker above, so number the
    // now-visible tree rows here rather than while every branch is collapsed.
    numberRows();
    if (text_view)
    {
        // _displayResultsForDataType: removes the outline and appends all items
        // to the same selectable text view, including the empty-report note.
        showItems(chosen_part.items, -1);
    }
    else if (contents->topLevelItemCount() > 0)
    {
        QTreeWidgetItem* first = contents->topLevelItem(0);
        contents->setCurrentItem(first);
        showItem(first->data(0, ItemRole).toInt());
    }
    else
    {
        showItem(-1);
    }
}

bool SystemInformationWindow::shouldUseTextView(int column_count, const QList<ReportItem>& items)
{
    if (column_count == 0 || items.isEmpty())
    {
        return true;
    }
    if (items.size() > 1)
    {
        return false;
    }
    // Port items are dictionaries, so the original's "does not respond to
    // objectForKey:" branch cannot occur here. The remaining decisive branch
    // is lastObject[_items] == nil. A present-empty array therefore still uses
    // the outline; spdisplays_ndrvs and other property arrays do not count.
    return !items.last().has_items;
}

void SystemInformationWindow::showItem(int index)
{
    QList<ReportItem> selected;
    if (list_shown)
    {
        // selectedRowIndexes is in visual row order. QTreeWidgetItemIterator
        // also visits collapsed children, so explicitly exclude those; they are
        // not rows in the original outline's current selection indexes.
        const auto visible = [](QTreeWidgetItem* row) {
            if (row->isHidden())
            {
                return false;
            }
            for (QTreeWidgetItem* parent = row->parent(); parent; parent = parent->parent())
            {
                if (parent->isHidden() || !parent->isExpanded())
                {
                    return false;
                }
            }
            return true;
        };
        for (QTreeWidgetItemIterator it(contents, QTreeWidgetItemIterator::Selected); *it; ++it)
        {
            const int selected_index = (*it)->data(0, ItemRole).toInt();
            if (visible(*it) && selected_index >= 0 && selected_index < shown_items.size())
            {
                selected.append(shown_items.at(selected_index));
            }
        }

        QTextDocument* document = details->document();
        document->clear();
        for (const ReportItem& item : selected)
        {
            ReportText::appendRichItem(*document, item, regular_report_font(), 0.0, false);
        }
        QTextCursor reset(document);
        reset.setPosition(0);
        details->setTextCursor(reset);
        showPath(index);
        return;
    }

    if (index >= 0 && index < shown_items.size())
    {
        showItems({shown_items.at(index)}, index);
    }
    else
    {
        showItems({}, index);
    }
}

void SystemInformationWindow::showItems(const QList<ReportItem>& items, int path_index)
{
    QTextDocument* document = details->document();
    document->clear();
    if (items.isEmpty())
    {
        QTextCursor cursor(document);
        QFont note_font = details->font();
        note_font.setBold(false);
        note_font.setItalic(false);
        note_font.setUnderline(false);
        QTextCharFormat note_format;
        note_format.setFont(note_font);
        // error_format is "%@": no added newline. The note is regular small
        // system text in the same selectable/searchable view as report rows.
        cursor.insertText(shown_note.isEmpty()
                ? session.word("no_information", "No information found.")
                : shown_note,
            note_format);
    }
    else
    {
        // The screen uses attributedStringForItem:dataType: directly: no
        // reportHeader, per-object tabs, and the same builder that print uses.
        for (const ReportItem& item : items)
        {
            ReportText::appendRichItem(*document, item, regular_report_font(), 0.0, false);
        }
    }
    QTextCursor reset(document);
    reset.setPosition(0);
    details->setTextCursor(reset);
    showPath(path_index);
}

void SystemInformationWindow::showDetails(const ReportItem& item)
{
    QTextDocument* document = details->document();
    document->clear();
    ReportText::appendRichItem(*document, item, regular_report_font(), 0.0, false);
    QTextCursor reset(document);
    reset.setPosition(0);
    details->setTextCursor(reset);
}

void SystemInformationWindow::showPath(int index)
{
    while (QLayoutItem* step = path_steps->takeAt(0))
    {
        // A path button can rebuild this bar from inside its own clicked()
        // emission. Deleting it here would free the sender while QAbstractButton
        // and QMetaObject are still using it; hide immediately and defer only
        // the destruction until control returns to the event loop.
        if (QWidget* widget = step->widget())
        {
            widget->hide();
            widget->deleteLater();
        }
        delete step;
    }
    path_buttons.clear();
    path_separators.clear();
    // Path components keep stable report indexes, not QTreeWidgetItem pointers.
    // A refresh clears those items; a captured pointer would then be dangling.
    const auto select_content = [this](int wanted) {
        for (QTreeWidgetItemIterator it(contents); *it; ++it)
        {
            if ((*it)->data(0, ItemRole).toInt() == wanted)
            {
                contents->setCurrentItem(*it);
                return;
            }
        }
    };
    const auto select_sidebar = [this](int section_index, int part_index) {
        for (int section = 0; section < sidebar->topLevelItemCount(); ++section)
        {
            QTreeWidgetItem* section_item = sidebar->topLevelItem(section);
            if (section_item->data(0, SectionRole).toInt() != section_index)
            {
                continue;
            }
            if (part_index < 0)
            {
                sidebar->setCurrentItem(section_item);
                return;
            }
            for (int part = 0; part < section_item->childCount(); ++part)
            {
                QTreeWidgetItem* part_item = section_item->child(part);
                if (part_item->data(0, PartRole).toInt() == part_index)
                {
                    sidebar->setCurrentItem(part_item);
                    return;
                }
            }
        }
    };
    const auto add_step = [this](const QString& text, const std::function<void()>& action) {
        if (path_steps->count() > 0)
        {
            auto* separator = path_separator(path_steps->parentWidget());
            path_steps->addWidget(separator);
            path_separators.append(separator);
        }
        else
        {
            path_separators.append(nullptr);
        }
        auto* button = path_button(text, path_steps->parentWidget());
        if (action)
        {
            connect(button, &QToolButton::clicked, this, [action]() { action(); });
        }
        path_steps->addWidget(button);
        path_buttons.append(button);
    };
    const auto finish_path = [this]() {
        // Keep the components to the left while their container takes all the
        // width available after the computer's picture.
        path_steps->addStretch(1);
        updatePathWidths();
    };

    // The computer, as NSPathControl names it, then the section and the part.
    const QString computer = QSysInfo::machineHostName();
    // _updatePathControl gives the computer cell SPHardwareDataType and tag
    // zero, so clicking it selects the Hardware root rather than doing nothing.
    add_step(computer.isEmpty() ? session.word("computer", "Computer") : computer,
        [select_sidebar]() { select_sidebar(0, -1); });
    const int section_index = chosen ? chosen->data(0, SectionRole).toInt() : -1;
    const int part_index = chosen ? chosen->data(0, PartRole).toInt() : -1;
    if (!shown_section.isEmpty() && section_index >= 0)
    {
        add_step(shown_section, [select_sidebar, section_index]() { select_sidebar(section_index, -1); });
    }
    if (!shown_part.isEmpty() && section_index >= 0 && part_index >= 0)
    {
        add_step(shown_part, [select_sidebar, section_index, part_index]() { select_sidebar(section_index, part_index); });
    }
    if (index < 0 || index >= shown_items.size())
    {
        finish_path();
        return;
    }
    // A section has no list of its own: the way stops at the section.
    if (!list_shown)
    {
        finish_path();
        return;
    }

    // Then each item the chosen one hangs under, and the chosen one itself.
    // Display names are not identities: two identical docks can have the same
    // device_name, so path links follow the stable reporter identifiers.
    const ReportItem& item = shown_items[index];
    const QStringList trail_identifiers = reportItemTrailIdentifiers(item);
    for (int step = 0; step < item.trail.size(); ++step)
    {
        const QString name = item.trail.at(step);
        const QString identifier = trail_identifiers.at(step);
        const QStringList parent_trail = trail_identifiers.mid(0, step);
        int found = -1;
        for (int candidate = 0; candidate < shown_items.size(); ++candidate)
        {
            if (reportItemIdentifier(shown_items.at(candidate)) == identifier
                && reportItemTrailIdentifiers(shown_items.at(candidate)) == parent_trail)
            {
                found = candidate;
                break;
            }
        }
        add_step(name, found >= 0 ? std::function<void()>([select_content, found]() { select_content(found); })
                                  : std::function<void()>());
    }
    if (!item.name.isEmpty())
    {
        add_step(item.name, [select_content, index]() { select_content(index); });
    }
    finish_path();
}

bool SystemInformationWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == path_bar && event->type() == QEvent::Resize)
    {
        updatePathWidths();
    }
    return QMainWindow::eventFilter(watched, event);
}

void SystemInformationWindow::updatePathWidths()
{
    if (!path_bar || !path_steps || !path_computer || path_buttons.isEmpty())
    {
        return;
    }
    auto* steps = path_steps->parentWidget();
    const int count = path_buttons.size();
    const double minimum_width = 32.0; // regular-size, standard-style NSPathComponentCell
    const int outer_spacing = path_bar->layout()->spacing();
    const int computer_width = path_computer->width() > 0 ? path_computer->width() : path_computer->sizeHint().width();
    const double first_chrome = computer_width + outer_spacing;

    // A separator belongs to the component before it, as the arrow in
    // NSPathComponentCell does. The last component has no arrow of its own.
    const auto trailing_width = [this, count](int index) {
        if (index + 1 >= count)
        {
            return 0.0;
        }
        const QLabel* separator = path_separators.at(index + 1);
        return 2.0 * path_steps->spacing() + (separator ? separator->sizeHint().width() : 0.0);
    };
    QList<double> full_widths;
    QList<double> resized_widths;
    double needed = 0.0;
    for (int index = 0; index < count; ++index)
    {
        const double button = path_buttons.at(index)->sizeHint().width();
        const double full = button + trailing_width(index) + (index == 0 ? first_chrome : 0.0);
        full_widths.append(full);
        resized_widths.append(full);
        needed += full;
    }
    // QBoxLayout also budgets the gap before its trailing stretch; the
    // per-component trailer accounting above contains every other gap.
    needed += path_steps->spacing();

    path_bar->layout()->activate();
    path_steps->activate();
    const double available = steps->width() + first_chrome;
    double overflow = steps->width() > 0 ? needed - available : 0.0;

    // NSPathCell._updateSizesForInteriorFrame first shares the shortage between
    // the middle components, largest first. It never hides them and never
    // adds scroll arrows. The last (current) component keeps its full width.
    if (overflow > 0.5 && count >= 4)
    {
        QList<int> middle;
        for (int index = 1; index <= count - 3; ++index)
        {
            middle.append(index);
        }
        std::sort(middle.begin(), middle.end(), [&full_widths](int left, int right) {
            return full_widths.at(left) > full_widths.at(right);
        });
        int number = 0;
        while (number < middle.size() && overflow > 0.5)
        {
            ++number;
            const int first = middle.at(0);
            double capacity = 0.0;
            if (number == middle.size())
            {
                capacity = (resized_widths.at(first) - minimum_width) * number;
            }
            else
            {
                const int next = middle.at(number);
                capacity = (resized_widths.at(first) - resized_widths.at(next)) * number;
            }
            capacity = qMax(0.0, capacity);
            const double before = overflow;
            const double shrink = qMin(overflow, capacity);
            const double each = shrink / number;
            for (int index = 0; index < number; ++index)
            {
                const int component = middle.at(index);
                resized_widths[component] = qMax(minimum_width, resized_widths.at(component) - each);
            }
            overflow -= shrink;
            if (capacity > before)
            {
                break;
            }
        }
    }

    // Any remainder comes off the first component and then the penultimate
    // one, exactly as the AppKit sizing pass does; the current item is last.
    const auto shrink_component = [&resized_widths, &overflow, minimum_width](int index) {
        const double capacity = qMax(0.0, resized_widths.at(index) - minimum_width);
        const double shrink = qMin(overflow, capacity);
        resized_widths[index] -= shrink;
        overflow -= shrink;
    };
    if (count >= 2 && overflow > 0.5)
    {
        shrink_component(0);
        if (count >= 3 && overflow > 0.5)
        {
            shrink_component(count - 2);
        }
    }

    for (int index = 0; index < count; ++index)
    {
        const double chrome = trailing_width(index) + (index == 0 ? first_chrome : 0.0);
        const double width = resized_widths.at(index) - chrome;
        path_buttons.at(index)->setFixedWidth(qMax(0, qFloor(width)));
        path_buttons.at(index)->show();
        if (path_separators.at(index))
        {
            path_separators.at(index)->show();
        }
    }
    path_steps->activate();
    path_bar->layout()->activate();
}

void SystemInformationWindow::refreshReport()
{
    const QString wanted_section = shown_section;
    const QString wanted_part = shown_part;
    QString wanted_identifier;
    QStringList wanted_trail_identifiers;
    if (contents->currentItem())
    {
        const int current = contents->currentItem()->data(0, ItemRole).toInt();
        if (current >= 0 && current < shown_items.size())
        {
            wanted_identifier = reportItemIdentifier(shown_items.at(current));
            wanted_trail_identifiers = reportItemTrailIdentifiers(shown_items.at(current));
        }
    }
    const auto item_key = [](const ReportItem& item) {
        return reportItemKey(item);
    };
    QMap<QString, bool> section_expansion;
    for (int section = 0; section < sidebar->topLevelItemCount(); ++section)
    {
        QTreeWidgetItem* item = sidebar->topLevelItem(section);
        section_expansion.insert(item->text(0), item->isExpanded());
    }
    QMap<QString, bool> expansion;
    for (QTreeWidgetItemIterator it(contents); *it; ++it)
    {
        const int index = (*it)->data(0, ItemRole).toInt();
        if (index >= 0 && index < shown_items.size() && (*it)->childCount() > 0)
        {
            expansion.insert(item_key(shown_items.at(index)), (*it)->isExpanded());
        }
    }

    report = Report(session);
    chosen = nullptr;
    buildSidebar();
    for (int section = 0; section < sidebar->topLevelItemCount(); ++section)
    {
        QTreeWidgetItem* item = sidebar->topLevelItem(section);
        if (section_expansion.contains(item->text(0)))
        {
            item->setExpanded(section_expansion.value(item->text(0)));
        }
    }
    setWindowTitle(report.computerName().isEmpty() ? session.name() : report.computerName());

    // buildSidebar has a valid default selection. Move it back to the same
    // section/part by name, since reporter indexes can change after refresh.
    for (int section = 0; section < sidebar->topLevelItemCount(); ++section)
    {
        QTreeWidgetItem* section_item = sidebar->topLevelItem(section);
        if (section_item->text(0) != wanted_section)
        {
            continue;
        }
        if (wanted_part.isEmpty())
        {
            sidebar->setCurrentItem(section_item);
            break;
        }
        bool part_found = false;
        for (int part = 0; part < section_item->childCount(); ++part)
        {
            QTreeWidgetItem* part_item = section_item->child(part);
            if (part_item->text(0) == wanted_part)
            {
                sidebar->setCurrentItem(part_item);
                part_found = true;
                break;
            }
        }
        // A reporter can disappear at the reduced detail level. Keep the
        // person in the same section rather than leaving buildSidebar's
        // default Hardware selection in place.
        if (!part_found)
        {
            sidebar->setCurrentItem(section_item);
        }
        break;
    }
    for (QTreeWidgetItemIterator it(contents); *it; ++it)
    {
        const int index = (*it)->data(0, ItemRole).toInt();
        if (index < 0 || index >= shown_items.size())
        {
            continue;
        }
        const ReportItem& item = shown_items.at(index);
        if (expansion.contains(item_key(item)))
        {
            (*it)->setExpanded(expansion.value(item_key(item)));
        }
        if (!wanted_identifier.isEmpty() && reportItemIdentifier(item) == wanted_identifier
            && reportItemTrailIdentifiers(item) == wanted_trail_identifiers)
        {
            contents->setCurrentItem(*it);
            break;
        }
    }
    numberRows();
    updateEditActions();
    updateSpeechActions();
}

void SystemInformationWindow::selectPart(const QString& name)
{
    for (int index = 0; index < sidebar->topLevelItemCount(); ++index)
    {
        QTreeWidgetItem* section = sidebar->topLevelItem(index);
        for (int child = 0; child < section->childCount(); ++child)
        {
            if (section->child(child)->text(0) == name)
            {
                sidebar->setCurrentItem(section->child(child));
                return;
            }
        }
        if (section->text(0) == name)
        {
            sidebar->setCurrentItem(section);
            return;
        }
    }
}

void SystemInformationWindow::printReport()
{
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(report.computerName().isEmpty() ? session.name() : report.computerName());
    QPrintDialog dialog(&printer, this);
    dialog.setWindowTitle(session.word("menu_print", "Print…"));

    // SPWindow.nib's print accessory has these two radio buttons, with
    // Current section selected. Qt's dialog has no public accessory API, so
    // the same small choice is added to its own layout when one is present.
    auto* options = new QWidget(&dialog);
    options->setObjectName(QStringLiteral("printOptions"));
    auto* column = new QVBoxLayout(options);
    column->setContentsMargins(0, 6, 0, 6);
    column->addWidget(new QLabel(session.word("print_label", "Print:"), options));
    auto* current = new QRadioButton(session.word("print_current_section", "Current section"), options);
    current->setObjectName(QStringLiteral("printCurrentSection"));
    current->setChecked(true);
    auto* entire = new QRadioButton(session.word("print_entire_report", "Entire report"), options);
    entire->setObjectName(QStringLiteral("printEntireReport"));
    column->addWidget(current);
    column->addWidget(entire);
    if (dialog.layout())
    {
        dialog.layout()->addWidget(options);
    }

    if (dialog.exec() != QDialog::Accepted)
    {
        return;
    }
    int section = -1;
    int part = -1;
    if (current->isChecked() && chosen)
    {
        section = chosen->data(0, SectionRole).toInt();
        part = chosen->data(0, PartRole).toInt();
    }
    QTextDocument document;
    document.setDefaultFont(regular_report_font());
    // printOperationWithSettings:error: appends richTextRepresentation to an
    // NSTextView, not plainTextRepresentation. Keep the header, fonts and
    // per-object tabs instead of printing the port TXT/--text literal spaces.
    ReportText::appendRichRepresentation(document,
        report.textReports(detail_level, section, part),
        report.hostName(), report.timestamp(), regular_report_font());
    document.print(&printer);
}

QString SystemInformationWindow::reportText() const
{
    return report.as_text(detail_level);
}

QString SystemInformationWindow::saveReport()
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString name = session.word("report_file", "System Report.txt");
    const QString path = QFileDialog::getSaveFileName(this,
        session.word("menu_save", "Save…"), folder.isEmpty() ? name : folder + QLatin1Char('/') + name,
        QStringLiteral("Text (*.txt)"));
    if (path.isEmpty())
    {
        return QString();
    }
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        return QStringLiteral("Could not write %1").arg(path);
    }
    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);
    out << reportText();
    out.flush();
    if (out.status() != QTextStream::Ok || file.error() != QFile::NoError)
    {
        return QStringLiteral("Could not write %1").arg(path);
    }
    return QString();
}
