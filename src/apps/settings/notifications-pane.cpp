#include "notifications-pane.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDropEvent>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QGroupBox>
#include <QLinearGradient>
#include <QListWidget>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QSignalBlocker>
#include <QStyleOption>
#include <QStyledItemDelegate>
#include <QTimeEdit>
#include <QTimer>

#include <algorithm>
#include <functional>

#include "choices.hpp"
#include "nib-controls.hpp"
#include "pane-parts.hpp"
#include "settings-toolbar.hpp"

namespace
{
// The nibs' frames, in points from the page's upper left corner.
const QSize page_size(668, 490);
// The list with its frame, one point wide.
const QRect list_box(20, 72, 232, 361);
const QRect detail_frame(257, 70, 391, 367);
// Where a page stands in the box.
const QPoint page_corner(258, 71);
const QSize detail_size(389, 365);
const QRect sorting_box(177, 450, 90, 26);
const QRect help_box(622, 451, 25, 25);
const int control_height = 18;
// A text field's words begin this far in.
const int field_inset = 3;
const QRect time_box(0, 123, 69, 23);
// The arrows' picture, beside the field.
const QRect stepper_box(69, 121, 19, 27);

// The list's rows, the 2 points between AppKit's included. A group's heading
// has a line above it.
const int program_row = 41;
const int heading_row = 31;
const int heading_line = 5;
const int heading_baseline = 22;
const int heading_left = 9;
const QRect icon_box(10, 4, 32, 32);
const int name_left = 52;
const int name_baseline = 16;
const int summary_baseline = 32;
const int lone_name_baseline = 26;

enum Role
{
    IdRole = Qt::UserRole,
    KindRole,
    SummaryRole,
};
enum Kind
{
    QuietRow,
    HeadingRow,
    ProgramRow,
};
// Do Not Disturb and the first heading stay on top.
const int first_program_row = 2;

const int recent_counts[] = {1, 5, 10, 20};
const char* const style_names[] = {"none", "banner", "alert"};

QTime time_of(int minutes)
{
    return QTime(minutes / 60 % 24, minutes % 60);
}

QString picture_path(const QVariantMap& looks, const QString& directory, const char* key)
{
    const QString named = looks.value(QLatin1String(key)).toString();
    return named.isEmpty() ? QString() : directory + QLatin1Char('/') + named;
}

// The theme's gradient for a chosen row, as AppKit's source lists draw it.
bool paint_chosen_row(QPainter& painter, const QRect& row, const QStringList& colors)
{
    if (colors.size() != 3 && colors.size() != 5)
    {
        return false;
    }
    const bool whole = colors.size() == 5;
    const auto color = [&colors](int index) { return settings_toolbar::read_color(colors[index]); };
    const QRect inside = row.adjusted(0, whole ? 2 : 1, 0, whole ? -1 : 0);
    QLinearGradient gradient(inside.topLeft(), QPoint(inside.left(), inside.bottom() + 1));
    gradient.setColorAt(0, color(whole ? 2 : 1));
    gradient.setColorAt(1, color(whole ? 3 : 2));
    painter.fillRect(inside, gradient);
    painter.fillRect(QRect(row.left(), row.top(), row.width(), 1), color(0));
    if (whole)
    {
        painter.fillRect(QRect(row.left(), row.top() + 1, row.width(), 1), color(1));
        painter.fillRect(QRect(row.left(), row.bottom(), row.width(), 1), color(4));
    }
    return true;
}

class ProgramRows : public QStyledItemDelegate
{
  public:
    ProgramRows(const QVariantMap& looks, QObject* parent) : QStyledItemDelegate(parent), looks(looks) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        return QSize(option.rect.width(), index.data(KindRole).toInt() == HeadingRow ? heading_row : program_row);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        painter->save();
        const QRect row = option.rect;
        const QPalette& palette = option.palette;
        const QFont small = scaled_font(option.font, small_words_scale);
        if (index.data(KindRole).toInt() == HeadingRow)
        {
            QFont heading = small;
            heading.setBold(true);
            painter->fillRect(QRect(row.left(), row.top() + heading_line, row.width(), 1),
                color("group_line_color", palette.color(QPalette::Mid)));
            painter->setFont(heading);
            painter->setPen(color("group_text_color", palette.color(QPalette::Disabled, QPalette::Text)));
            painter->drawText(QPoint(row.left() + heading_left, row.top() + heading_baseline),
                index.data(Qt::DisplayRole).toString());
            painter->restore();
            return;
        }

        const bool chosen = option.state & QStyle::State_Selected;
        const bool active = option.state & QStyle::State_Active;
        bool shadowed = false;
        if (chosen)
        {
            shadowed = paint_chosen_row(*painter, row,
                looks.value(active ? QStringLiteral("selected_row") : QStringLiteral("selected_row_inactive"))
                    .toStringList());
        }
        if (!shadowed)
        {
            QStyleOptionViewItem plain_row = option;
            initStyleOption(&plain_row, index);
            plain_row.text.clear();
            plain_row.icon = QIcon();
            const QStyle* style = option.widget != nullptr ? option.widget->style() : QApplication::style();
            style->drawControl(QStyle::CE_ItemViewItem, &plain_row, painter, option.widget);
        }

        index.data(Qt::DecorationRole).value<QIcon>().paint(painter, icon_box.translated(row.topLeft()));

        const QString summary = index.data(SummaryRole).toString();
        // A source list's chosen row has its name in bold, on a shadow.
        QFont name = option.font;
        name.setBold(chosen && shadowed);
        const QColor words = palette.color(QPalette::Active, chosen ? QPalette::HighlightedText : QPalette::Text);
        const auto write = [&](const QString& text, const QFont& font, int baseline, const QColor& ink) {
            const QString shown =
                QFontMetrics(font).elidedText(text, Qt::ElideRight, row.width() - name_left - heading_left);
            const QPoint at(row.left() + name_left, row.top() + baseline);
            painter->setFont(font);
            if (shadowed)
            {
                painter->setPen(color("selected_row_text_shadow", Qt::transparent));
                painter->drawText(at + QPoint(0, 1), shown);
            }
            painter->setPen(ink);
            painter->drawText(at, shown);
        };
        write(index.data(Qt::DisplayRole).toString(), name, summary.isEmpty() ? lone_name_baseline : name_baseline,
            shadowed ? QColor(Qt::white) : words);
        if (!summary.isEmpty())
        {
            write(summary, small, summary_baseline,
                shadowed ? QColor(Qt::white)
                : chosen ? words
                         : color("summary_text_color", palette.color(QPalette::Disabled, QPalette::Text)));
        }
        painter->restore();
    }

  private:
    QColor color(const char* key, const QColor& otherwise) const
    {
        return settings_toolbar::read_color(looks.value(QLatin1String(key)), otherwise);
    }

    QVariantMap looks;
};

// The sample of the list beside Do Not Disturb's settings; pressing it shows
// the real one.
class QuietSample : public QAbstractButton
{
  public:
    QuietSample(const QString& path, const QColor& ink, const QString& text, QWidget* parent)
        : QAbstractButton(parent), path(path), ink(ink)
    {
        setText(text);
        setAccessibleName(text);
        setFocusPolicy(Qt::TabFocus);
    }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        const QPixmap drawn = settings_toolbar::picture(path, devicePixelRatioF());
        if (drawn.isNull())
        {
            return;
        }
        QPainter painter(this);
        painter.drawPixmap(QPointF(0, 0), drawn);
        painter.setFont(scaled_font(font(), 7.0 / 13.0));
        painter.setPen(ink);
        painter.drawText(QPointF(18, 26), text());
    }

  private:
    QString path;
    QColor ink;
};

// Around the list and around the details, as the theme draws them.
class Frame : public QWidget
{
  public:
    using QWidget::QWidget;
    std::function<void(QPainter&)> paint;

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        paint(painter);
    }
};

// The two arrows beside a time.
class Stepper : public QAbstractButton
{
  public:
    Stepper(const QVariantMap& looks, const QString& directory, QTimeEdit* time, QWidget* parent)
        : QAbstractButton(parent), normal(picture_path(looks, directory, "stepper")),
          up(picture_path(looks, directory, "stepper_pressed_up")),
          down(picture_path(looks, directory, "stepper_pressed_down"))
    {
        setFocusPolicy(Qt::NoFocus);
        setAutoRepeat(true);
        connect(this, &QAbstractButton::pressed, time, [this, time]() { time->stepBy(upper ? 1 : -1); });
        connect(this, &QAbstractButton::clicked, time, [this, time]() {
            // A click comes after each repeat, and once more when let go.
            if (isDown())
            {
                time->stepBy(upper ? 1 : -1);
            }
        });
    }

  protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        upper = event->position().y() < height() / 2.0;
        QAbstractButton::mousePressEvent(event);
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const QPixmap drawn = settings_toolbar::picture(!isDown() ? normal : upper ? up : down, devicePixelRatioF());
        if (!drawn.isNull())
        {
            painter.drawPixmap(QPointF(0, 0), drawn);
            return;
        }
        QStyleOption option;
        option.initFrom(this);
        option.rect = QRect(5, 4, 9, 9);
        style()->drawPrimitive(QStyle::PE_IndicatorArrowUp, &option, &painter, this);
        option.rect = QRect(5, 14, 9, 9);
        style()->drawPrimitive(QStyle::PE_IndicatorArrowDown, &option, &painter, this);
    }

  private:
    QString normal;
    QString up;
    QString down;
    bool upper = false;
};

QStringList ids_of(const QList<const NotificationProgram*>& programs)
{
    QStringList ids;
    for (const NotificationProgram* program : programs)
    {
        ids << program->id;
    }
    return ids;
}

// The programs' ids in the user's order, then the rest as they are.
int place_in(const QStringList& order, const QString& id)
{
    const qsizetype at = order.indexOf(id);
    return int(at < 0 ? order.size() : at);
}
} // namespace

namespace notifications_pane
{
// Programs are dragged to another place, also into the other group.
class ProgramList : public QListWidget
{
  public:
    using QListWidget::QListWidget;

    std::function<void(const QString& id, int row)> moved;
    bool dragging = false;

  protected:
    void startDrag(Qt::DropActions actions) override
    {
        dragging = true;
        QListWidget::startDrag(actions);
        dragging = false;
    }

    void dragMoveEvent(QDragMoveEvent* event) override
    {
        QListWidget::dragMoveEvent(event);
        if (event->source() != this || row_for(event->position().toPoint()) < first_program_row)
        {
            event->ignore();
        }
    }

    void dropEvent(QDropEvent* event) override
    {
        const int row = row_for(event->position().toPoint());
        if (event->source() != this || row < first_program_row || currentItem() == nullptr)
        {
            event->ignore();
            return;
        }
        // The pane fills the list anew: nothing to take out of it here.
        event->setDropAction(Qt::CopyAction);
        event->accept();
        const QString id = currentItem()->data(IdRole).toString();
        QTimer::singleShot(0, this, [this, id, row]() { moved(id, row); });
    }

  private:
    // The row a drop at `place` goes before.
    int row_for(const QPoint& place) const
    {
        const QModelIndex under = indexAt(place);
        if (!under.isValid())
        {
            return count();
        }
        return under.row() + (place.y() > visualRect(under).center().y() ? 1 : 0);
    }
};

// The three alert styles, side by side; the chosen one's name stands on a
// lozenge.
class StyleChooser : public Marked<QWidget>
{
  public:
    StyleChooser(const QVariantMap& looks, const QString& directory, const QStringList& names, QWidget* parent)
        : Marked<QWidget>(parent), directory(directory), names(names),
          mark(settings_toolbar::fill_from(looks.value(QStringLiteral("style_mark")))),
          ink(settings_toolbar::read_color(looks.value(QStringLiteral("style_mark_text_color")))),
          shadow(settings_toolbar::read_color(looks.value(QStringLiteral("style_mark_text_shadow"))))
    {
        for (const char* key : {"style_none", "style_banner", "style_alert"})
        {
            pictures << picture_path(looks, directory, key);
        }
        setFocusPolicy(Qt::TabFocus);
    }

    std::function<void(int)> chosen;

    int current() const { return picked; }
    void setCurrent(int index)
    {
        picked = index;
        setAccessibleDescription(names.value(index));
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        const QFontMetrics metrics(font());
        for (int index = 0; index < names.size(); index++)
        {
            const QRect cell = cell_of(index);
            const QRect picture((cell.width() - picture_size.width()) / 2 + cell.left(), picture_top,
                picture_size.width(), picture_size.height());
            const QPixmap drawn = settings_toolbar::picture(pictures[index], devicePixelRatioF());
            if (drawn.isNull())
            {
                painter.setPen(palette().color(QPalette::Mid));
                painter.drawRect(picture.adjusted(8, 2, -9, -5));
            }
            else
            {
                painter.drawPixmap(picture.topLeft(), drawn);
            }

            // -[NCPrefAlertStyleCell drawTitle:withFrame:inView:]
            const int words = metrics.horizontalAdvance(names[index]);
            const QPoint at(cell.left() + (cell.width() - words) / 2, title_baseline);
            painter.setPen(palette().color(QPalette::Active, QPalette::WindowText));
            if (index == picked)
            {
                const int width = std::min(cell.width(), std::max(cell.width() - 40, words + 20));
                const QRect box(cell.left() + (cell.width() - width) / 2, mark_top, width, mark_height);
                if (!mark.image.isEmpty() && ink.isValid())
                {
                    settings_toolbar::paint_fill(painter, box, mark, directory);
                    if (shadow.isValid())
                    {
                        painter.setPen(shadow);
                        painter.drawText(at + QPoint(0, 1), names[index]);
                    }
                    painter.setPen(ink);
                }
                else
                {
                    painter.save();
                    painter.setRenderHint(QPainter::Antialiasing);
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(palette().color(QPalette::Highlight));
                    painter.drawRoundedRect(box, mark_height / 2.0, mark_height / 2.0);
                    painter.restore();
                    painter.setPen(palette().color(QPalette::HighlightedText));
                }
                paintMark(painter, box, mark_height / 2.0);
                painter.setRenderHint(QPainter::Antialiasing, false);
            }
            painter.drawText(at, names[index]);
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        for (int index = 0; index < names.size(); index++)
        {
            if (event->button() == Qt::LeftButton && cell_of(index).contains(event->position().toPoint()))
            {
                pick(index);
            }
        }
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        const int step = event->key() == Qt::Key_Right ? 1 : event->key() == Qt::Key_Left ? -1 : 0;
        if (step == 0)
        {
            Marked<QWidget>::keyPressEvent(event);
            return;
        }
        pick(std::clamp(picked + step, 0, int(names.size()) - 1));
    }

  private:
    void pick(int index)
    {
        if (index != picked)
        {
            setCurrent(index);
            chosen(index);
        }
    }
    static QRect cell_of(int index) { return QRect(index * 125, 0, 123, 87); }

    static constexpr QSize picture_size{92, 61};
    static constexpr int picture_top = 3;
    static constexpr int mark_top = 65;
    static constexpr int mark_height = 20;
    static constexpr int title_baseline = 79;

    QString directory;
    QStringList names;
    QStringList pictures;
    settings_toolbar::Fill mark;
    QColor ink;
    QColor shadow;
    int picked = -1;
};
} // namespace notifications_pane

using notifications_pane::ProgramList;
using notifications_pane::StyleChooser;

namespace
{
// Words in a nib's text field, broken at `width`; notes are 11 point.
Words* add_words(QWidget* page, const QString& text, const QRect& field, bool small = false, bool quiet = false)
{
    auto* label = new Words(text, small ? small_baseline_px : baseline_px, small ? small_line_px : line_px, page);
    if (small)
    {
        label->setFont(scaled_font(label->font(), small_words_scale));
    }
    if (field.height() >= 2 * (small ? small_line_px : line_px))
    {
        label->setText(in_lines_of(text, QFontMetrics(label->font()), field.width() - 4));
    }
    // Drawn as a disabled one: the pane has no other quiet words.
    label->setEnabled(!quiet);
    label->setGeometry(field.adjusted(field_inset, 0, 60, 6));
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    return label;
}

CheckBox* add_box(QWidget* page, const char* name, const QString& text, int left, int top)
{
    auto* box = new CheckBox(text, page);
    box->setObjectName(QLatin1String(name));
    // By Tab only: a click leaves the keyboard, and the chosen row's color,
    // with the list, as in OS X.
    box->setFocusPolicy(Qt::TabFocus);
    box->setGeometry(
        left, top, button_text_left + QFontMetrics(box->font()).horizontalAdvance(text) + 2, control_height);
    return box;
}

QTimeEdit* add_time(QWidget* page, const char* name, int left, const QVariantMap& looks, const QString& directory)
{
    auto* field = new Frame(page);
    field->setGeometry(time_box.translated(left, 0));
    const QStringList edge = looks.value(QStringLiteral("time_field_edge")).toStringList();
    field->paint = [field, edge](QPainter& painter) {
        const QRect box = field->rect();
        if (edge.size() != 4)
        {
            painter.fillRect(box, field->palette().color(QPalette::Mid));
            painter.fillRect(box.adjusted(1, 1, -1, -1), field->palette().color(QPalette::Base));
            return;
        }
        painter.fillRect(box.adjusted(1, 1, -1, -1), field->palette().color(QPalette::Base));
        const auto line = [&](const QRect& place, int index) {
            painter.fillRect(place, settings_toolbar::read_color(edge[index]));
        };
        line(QRect(0, 0, box.width(), 1), 0);
        line(QRect(1, 1, box.width() - 2, 1), 1);
        line(QRect(0, 1, 1, box.height() - 1), 2);
        line(QRect(box.width() - 1, 1, 1, box.height() - 1), 2);
        line(QRect(1, box.height() - 1, box.width() - 2, 1), 3);
    };
    auto* time = new QTimeEdit(field);
    time->setFrame(false);
    time->setButtonSymbols(QAbstractSpinBox::NoButtons);
    time->setObjectName(QLatin1String(name));
    time->setAlignment(Qt::AlignRight);
    time->setDisplayFormat(QLocale().timeFormat(QLocale::ShortFormat));
    time->setWrapping(true);
    time->setGeometry(1, 2, time_box.width() - 2, time_box.height() - 3);
    auto* arrows = new Stepper(looks, directory, time, page);
    arrows->setObjectName(QLatin1String(name) + QStringLiteral("_arrows"));
    arrows->setGeometry(stepper_box.translated(left, 0));
    return time;
}
} // namespace

NotificationsPane::NotificationsPane(Choices& choices, QWidget* parent) : QWidget(parent), choices(choices)
{
    words = choices.configTable(QStringLiteral("settings")).value(QStringLiteral("words")).toMap();
    const QVariantMap settings_looks = choices.themeTable(QStringLiteral("settings"));
    looks = settings_looks.value(QStringLiteral("notifications")).toMap();
    mark_color = ring_color(choices);
    setFixedSize(page_size);

    add_words(this,
        word("notifications_intro",
            "Notification Center shows your alerts in the upper-right of your screen, without interrupting what you’re "
            "doing. Show and hide Notification Center by clicking its icon in the menu bar."),
        QRect(17, 20, 631, 40));

    auto* list_frame = new Frame(this);
    list_frame->setGeometry(list_box);
    list_frame->paint = [this, list_frame](QPainter& painter) {
        const QStringList colors = looks.value(QStringLiteral("list_frame")).toStringList();
        const QColor plain = list_frame->palette().color(QPalette::Mid);
        const auto color = [&](int index) { return settings_toolbar::read_color(colors.value(index), plain); };
        painter.fillRect(list_frame->rect(), color(1));
        painter.fillRect(QRect(0, 0, list_frame->width(), 1), color(0));
    };
    list = new ProgramList(list_frame);
    list->setObjectName(QStringLiteral("notifications_list"));
    list->setFrameShape(QFrame::NoFrame);
    list->setGeometry(list_frame->rect().adjusted(1, 1, -1, -1));
    list->setItemDelegate(new ProgramRows(looks, list));
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setDragDropMode(QAbstractItemView::InternalMove);
    list->moved = [this](const QString& id, int row) { moveProgram(id, row); };
    connect(list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        // A heading cannot be chosen; the arrow keys step over it.
        if (item != nullptr && item->data(KindRole).toInt() != HeadingRow)
        {
            shown_id = item->data(IdRole).toString();
            showChosen();
        }
    });

    const settings_toolbar::Fill box_fill = settings_toolbar::fill_from(looks.value(QStringLiteral("detail_box")));
    if (box_fill.image.isEmpty() || !QFileInfo::exists(choices.themeDirectory() + QLatin1Char('/') + box_fill.image))
    {
        auto* box = new QGroupBox(this);
        box->setGeometry(detail_frame.adjusted(3, 2, -3, -4));
    }
    else
    {
        auto* box = new Frame(this);
        box->setGeometry(detail_frame);
        box->paint = [box, box_fill, directory = choices.themeDirectory()](QPainter& painter) {
            settings_toolbar::paint_fill(painter, box->rect(), box_fill, directory);
        };
    }
    quiet_page = buildQuietPage();
    program_page = buildProgramPage();

    add_words(this, word("notifications_sort", "Sort Notification Center:"), QRect(17, 453, 157, 17));
    sorting = new PopUpMenu(pop_up_looks(choices), this);
    sorting->setObjectName(QStringLiteral("notifications_sort"));
    sorting->addItems({word("notifications_sort_manually", "Manually"), word("notifications_sort_time", "By time")});
    sorting->setFocusPolicy(Qt::TabFocus);
    sorting->setGeometry(sorting_box);
    connect(
        sorting, &QComboBox::activated, this, [this](int index) { keep(QStringLiteral("sort_manually"), index == 0); });

    auto* help =
        new HelpButton(choices.themeDirectory(), settings_looks.value(QStringLiteral("general")).toMap(), this);
    help->setAccessibleName(word("menu_help", "Help"));
    help->setGeometry(help_box);

    readAgain();
    list->setCurrentRow(0);

    // The shell notes new senders, and turns Do Not Disturb on and off.
    const QString choices_file = choices.userChoicesFile();
    watcher = new QFileSystemWatcher(this);
    watcher->addPath(QFileInfo(choices_file).absolutePath());
    const auto follow = [this, choices_file]() {
        if (QFileInfo::exists(choices_file) && !watcher->files().contains(choices_file))
        {
            watcher->addPath(choices_file);
        }
        readAgain();
    };
    follow();
    connect(watcher, &QFileSystemWatcher::fileChanged, this, follow);
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, follow);
}

QSize NotificationsPane::sizeHint() const
{
    return page_size;
}

QSize NotificationsPane::minimumSizeHint() const
{
    return page_size;
}

QString NotificationsPane::word(const char* key, const char* fallback) const
{
    return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
}

QVariant NotificationsPane::wish(const char* key, const QVariant& otherwise) const
{
    const QVariant kept = choices.current(QStringLiteral("notifications"), QLatin1String(key));
    return kept.isValid() && !kept.isNull() ? kept : otherwise;
}

void NotificationsPane::keep(const QString& key, const QVariant& value)
{
    const QString problem = choices.set(QStringLiteral("notifications"), key, value);
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, window()->windowTitle(), problem);
    }
}

void NotificationsPane::choose(const char* key, const QVariant& value)
{
    QVariantMap every = wish("programs", QVariantMap()).toMap();
    QVariantMap chosen = every.value(shown_id).toMap();
    chosen.insert(QLatin1String(key), value);
    every.insert(shown_id, chosen);
    keep(QStringLiteral("programs"), every);
    fillList();
}

NotificationWishes NotificationsPane::wishesOf(const QString& id) const
{
    return notification_wishes(wish("programs", QVariantMap()).toMap(), id, wish("most_of_a_program", 0).toInt());
}

// -[NCPrefAppEntity _summaryText]
QString NotificationsPane::summaryOf(const NotificationWishes& wishes) const
{
    QStringList parts;
    if (wishes.badge)
    {
        parts << word("notifications_summary_badges", "Badges");
    }
    if (wishes.sound)
    {
        parts << word("notifications_summary_sounds", "Sounds");
    }
    if (wishes.style == QLatin1String("alert"))
    {
        parts << word("notifications_style_alert", "Alerts");
    }
    else if (wishes.style != QLatin1String("none"))
    {
        parts << word("notifications_style_banner", "Banners");
    }
    return parts.join(QStringLiteral(", "));
}

QList<const NotificationProgram*> NotificationsPane::ordered(bool in_list) const
{
    QList<const NotificationProgram*> found;
    for (const NotificationProgram& program : programs)
    {
        if (wishesOf(program.id).in_list == in_list)
        {
            found << &program;
        }
    }
    const QStringList order = wish("order", QStringList()).toStringList();
    std::stable_sort(
        found.begin(), found.end(), [&order](const NotificationProgram* one, const NotificationProgram* other) {
        return place_in(order, one->id) < place_in(order, other->id);
    });
    return found;
}

// Programs that are gone for now keep their place behind the others.
void NotificationsPane::keepOrder(const QStringList& ids)
{
    QStringList order = ids;
    for (const QString& id : wish("order", QStringList()).toStringList())
    {
        if (!order.contains(id))
        {
            order << id;
        }
    }
    keep(QStringLiteral("order"), order);
}

void NotificationsPane::moveProgram(const QString& id, int row)
{
    QStringList inside = ids_of(ordered(true));
    QStringList outside = ids_of(ordered(false));
    // Rows: Do Not Disturb, a heading, those inside, a heading, those outside.
    const int second_heading = first_program_row + int(inside.size());
    if (id.isEmpty() || row < first_program_row || !(inside.contains(id) || outside.contains(id)))
    {
        return;
    }
    const bool into = row <= second_heading;
    QStringList& group = into ? inside : outside;
    int place = into ? row - first_program_row : row - second_heading - 1;
    const qsizetype before = group.indexOf(id);
    if (before >= 0 && before < place)
    {
        place--;
    }
    const bool changes_group = before < 0;
    inside.removeAll(id);
    outside.removeAll(id);
    group.insert(std::clamp(place, 0, int(group.size())), id);
    shown_id = id;
    keepOrder(inside + outside);
    if (changes_group)
    {
        choose("in_list", into);
    }
    fillList();
    showChosen();
}

QWidget* NotificationsPane::buildQuietPage()
{
    auto* page = new QWidget(this);
    page->setGeometry(QRect(page_corner, detail_size));
    add_words(page, word("notifications_quiet_intro", "Scroll down in Notification Center to turn on Do Not Disturb."),
        QRect(17, 18, 223, 34));
    add_words(page,
        word("notifications_quiet_note", "Banners and alerts will be hidden and notification sounds will be silenced."),
        QRect(17, 57, 226, 28), true, true);
    auto* sample = new QuietSample(picture_path(looks, choices.themeDirectory(), "quiet_sample"),
        settings_toolbar::read_color(
            looks.value(QStringLiteral("quiet_sample_text_color")), palette().color(QPalette::Mid)),
        word("notifications_quiet", "Do Not Disturb"), page);
    sample->setObjectName(QStringLiteral("notifications_quiet_sample"));
    sample->setGeometry(261, 20, 103, 61);
    connect(sample, &QAbstractButton::clicked, this, []() {
        QProcess::startDetached(
            QStringLiteral("qs"), {QStringLiteral("-p"), QDir::cleanPath(QStringLiteral(SETTINGS_DATADIR "/../shell")),
                                      QStringLiteral("ipc"), QStringLiteral("call"), QStringLiteral("shell"),
                                      QStringLiteral("run"), QStringLiteral("do_not_disturb")});
    });

    add_words(page, word("notifications_quiet_when", "Turn on Do Not Disturb:"), QRect(17, 99, 344, 17));
    scheduled = add_box(page, "notifications_quiet_scheduled", word("notifications_quiet_from", "From:"), 30, 127);
    from = add_time(page, "notifications_quiet_from", 95, looks, choices.themeDirectory());
    add_words(page, word("notifications_quiet_to", "to:"), QRect(185, 127, 21, 17));
    to = add_time(page, "notifications_quiet_to", 213, looks, choices.themeDirectory());
    mirroring = add_box(page, "notifications_quiet_mirroring",
        word("notifications_quiet_mirroring", "When mirroring to TVs and projectors"), 30, 151);
    connect(
        scheduled, &QAbstractButton::clicked, this, [this](bool on) { keep(QStringLiteral("quiet_scheduled"), on); });
    connect(mirroring, &QAbstractButton::clicked, this,
        [this](bool on) { keep(QStringLiteral("quiet_when_mirroring"), on); });
    connect(from, &QTimeEdit::timeChanged, this,
        [this](QTime time) { keep(QStringLiteral("quiet_from"), time.hour() * 60 + time.minute()); });
    connect(to, &QTimeEdit::timeChanged, this,
        [this](QTime time) { keep(QStringLiteral("quiet_to"), time.hour() * 60 + time.minute()); });

    // Calls are FaceTime's; the original greys these too when it has none.
    add_words(page, word("notifications_quiet_on", "When Do Not Disturb is turned on:"), QRect(17, 182, 343, 17));
    add_box(page, "notifications_calls", word("notifications_calls", "Allow FaceTime calls from:"), 30, 205)
        ->setEnabled(false);
    auto* callers = new PopUpMenu(pop_up_looks(choices), page);
    callers->setObjectName(QStringLiteral("notifications_callers"));
    callers->setGeometry(223, 202, 90, 26);
    callers->setEnabled(false);
    add_box(page, "notifications_repeated", word("notifications_repeated", "Allow repeated calls"), 30, 229)
        ->setEnabled(false);
    add_words(page,
        word("notifications_repeated_note",
            "When enabled, a second FaceTime call from the same person within three minutes will not be silenced."),
        QRect(49, 253, 311, 28), true, true);
    return page;
}

QWidget* NotificationsPane::buildProgramPage()
{
    auto* page = new QWidget(this);
    page->setGeometry(QRect(page_corner, detail_size));
    page->hide();
    style_title = add_words(page, QString(), QRect(18, 18, 357, 17));
    style = new StyleChooser(looks, choices.themeDirectory(),
        {word("notifications_style_none", "None"), word("notifications_style_banner", "Banners"),
            word("notifications_style_alert", "Alerts")},
        page);
    style->setObjectName(QStringLiteral("notifications_style"));
    style->setGeometry(10, 45, 374, 87);
    style->chosen = [this](int index) { choose("style", QLatin1String(style_names[index])); };
    add_words(page,
        word("notifications_style_note",
            "Banners appear in the upper-right corner and go away automatically. Alerts stay on screen until "
            "dismissed."),
        QRect(21, 143, 351, 42), true, true);

    lock_screen = add_box(page, "notifications_lock_screen",
        word("notifications_lock_screen", "Show notifications on lock screen"), 18, 191);
    preview = add_box(page, "notifications_preview", word("notifications_preview", "Show message preview"), 18, 213);
    preview_when = new PopUpMenu(pop_up_looks(choices), page);
    preview_when->setObjectName(QStringLiteral("notifications_preview_when"));
    preview_when->addItem(word("notifications_preview_always", "always"), QStringLiteral("always"));
    preview_when->addItem(word("notifications_preview_unlocked", "when unlocked"), QStringLiteral("unlocked"));
    preview_when->setFocusPolicy(Qt::TabFocus);
    preview_when->setGeometry(188, 210, 129, 26);
    in_list =
        add_box(page, "notifications_in_list", word("notifications_in_list", "Show in Notification Center:"), 18, 253);
    most = new PopUpMenu(pop_up_looks(choices), page);
    most->setObjectName(QStringLiteral("notifications_most"));
    for (const int count : recent_counts)
    {
        most->addItem((count == 1 ? word("notifications_most_one", "%1 Recent Item")
                                  : word("notifications_most", "%1 Recent Items"))
                          .arg(QLocale().toString(count)),
            count);
    }
    most->setFocusPolicy(Qt::TabFocus);
    most->resize(135, 26);
    badge = add_box(page, "notifications_badge", word("notifications_badge", "Badge app icon"), 18, 275);
    sound = add_box(page, "notifications_sound", word("notifications_sound", "Play sound for notifications"), 18, 297);

    connect(lock_screen, &QAbstractButton::clicked, this, [this](bool on) {
        choose("lock_screen", on);
        showChosen();
    });
    connect(preview, &QAbstractButton::clicked, this, [this](bool on) {
        choose("preview", on ? preview_when->currentData() : QVariant(QStringLiteral("never")));
        showChosen();
    });
    connect(preview_when, &QComboBox::activated, this,
        [this](int index) { choose("preview", preview_when->itemData(index)); });
    connect(in_list, &QAbstractButton::clicked, this, [this](bool on) {
        // To the end of the other group.
        QStringList order = ids_of(ordered(true)) + ids_of(ordered(false));
        order.removeAll(shown_id);
        keepOrder(order << shown_id);
        choose("in_list", on);
    });
    connect(most, &QComboBox::activated, this, [this](int index) { choose("most", most->itemData(index)); });
    connect(badge, &QAbstractButton::clicked, this, [this](bool on) { choose("badge", on); });
    connect(sound, &QAbstractButton::clicked, this, [this](bool on) { choose("sound", on); });
    return page;
}

void NotificationsPane::readAgain()
{
    if (list->dragging)
    {
        return;
    }
    programs = notification_programs(wish("seen", QVariantMap()).toMap());
    sorting->setCurrentIndex(wish("sort_manually", true).toBool() ? 0 : 1);
    fillList();
    showChosen();
}

void NotificationsPane::fillList()
{
    struct Row
    {
        Kind kind;
        QString id;
        QString title;
        QString summary;
        QIcon icon;
    };
    const QString moon = picture_path(looks, choices.themeDirectory(), "quiet_icon");
    QIcon quiet_icon = QIcon::fromTheme(QStringLiteral("notifications-disabled"));
    if (const QPixmap drawn = settings_toolbar::picture(moon, 1); !drawn.isNull())
    {
        quiet_icon = QIcon();
        quiet_icon.addPixmap(drawn);
        quiet_icon.addPixmap(settings_toolbar::picture(moon, 2));
    }
    QList<Row> rows{{QuietRow, QString(), word("notifications_quiet", "Do Not Disturb"), QString(), quiet_icon}};
    for (const bool inside : {true, false})
    {
        rows.append({HeadingRow, QString(),
            inside ? word("notifications_group_in", "In Notification Center")
                   : word("notifications_group_out", "Not In Notification Center"),
            QString(), QIcon()});
        for (const NotificationProgram* program : ordered(inside))
        {
            rows.append({ProgramRow, program->id, program->name, summaryOf(wishesOf(program->id)), program->icon});
        }
    }

    QStringList wanted;
    for (const Row& row : rows)
    {
        wanted << QStringLiteral("%1 %2 %3").arg(QString::number(row.kind), row.id, row.title);
    }
    const QSignalBlocker blocker(list);
    if (wanted != filled)
    {
        filled = wanted;
        list->clear();
        for (const Row& row : rows)
        {
            auto* item = new QListWidgetItem(row.icon, row.title, list);
            item->setData(KindRole, row.kind);
            item->setData(IdRole, row.id);
            item->setFlags(row.kind == HeadingRow ? Qt::NoItemFlags
                           : row.kind == QuietRow ? Qt::ItemIsEnabled | Qt::ItemIsSelectable
                                                  : Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled);
        }
    }
    int chosen = 0;
    for (int index = 0; index < rows.size(); index++)
    {
        list->item(index)->setData(SummaryRole, rows[index].summary);
        if (rows[index].kind == ProgramRow && rows[index].id == shown_id)
        {
            chosen = index;
        }
    }
    if (chosen == 0)
    {
        shown_id.clear();
    }
    if (list->currentRow() != chosen)
    {
        list->setCurrentRow(chosen);
        list->scrollToItem(list->item(chosen));
    }
}

void NotificationsPane::showChosen()
{
    const auto program = std::find_if(
        programs.cbegin(), programs.cend(), [this](const NotificationProgram& one) { return one.id == shown_id; });
    const bool quiet = shown_id.isEmpty() || program == programs.cend();
    if (quiet)
    {
        showQuiet();
    }
    else
    {
        showProgram(*program);
    }
    quiet_page->setVisible(quiet);
    program_page->setVisible(!quiet);
}

void NotificationsPane::showQuiet()
{
    scheduled->setChecked(wish("quiet_scheduled", false).toBool());
    mirroring->setChecked(wish("quiet_when_mirroring", true).toBool());
    const QSignalBlocker from_blocker(from);
    const QSignalBlocker to_blocker(to);
    const QTime starts = time_of(wish("quiet_from", 22 * 60).toInt());
    const QTime ends = time_of(wish("quiet_to", 7 * 60).toInt());
    // Set only when they differ, to leave the field being typed in alone.
    if (from->time() != starts)
    {
        from->setTime(starts);
    }
    if (to->time() != ends)
    {
        to->setTime(ends);
    }
}

void NotificationsPane::showProgram(const NotificationProgram& program)
{
    const NotificationWishes wishes = wishesOf(program.id);
    static_cast<Words*>(style_title)
        ->setText(QFontMetrics(style_title->font())
                .elidedText(word("notifications_style", "%1 alert style:").arg(program.name), Qt::ElideMiddle, 353));
    style->setCurrent(wishes.style == QLatin1String("none") ? 0 : wishes.style == QLatin1String("alert") ? 2 : 1);

    lock_screen->setChecked(wishes.lock_screen);
    const bool previews = wishes.preview != QLatin1String("never");
    preview->setVisible(program.quotes);
    preview->setChecked(previews);
    preview_when->setVisible(program.quotes && wishes.lock_screen);
    preview_when->setEnabled(previews);
    if (previews)
    {
        preview_when->setCurrentIndex(wishes.preview == QLatin1String("unlocked") ? 1 : 0);
    }
    in_list->setChecked(wishes.in_list);
    int count = 0;
    while (count + 1 < most->count() && (wishes.most <= 0 || most->itemData(count).toInt() < wishes.most))
    {
        count++;
    }
    most->setCurrentIndex(count);
    badge->setChecked(wishes.badge);
    sound->setChecked(wishes.sound);

    // Without the preview's row those below move up.
    const int top = program.quotes ? 253 : 213;
    in_list->move(18, top);
    most->move(221, top - 3);
    badge->move(18, top + 22);
    sound->move(18, top + 44);
}
