#include "overview.hpp"

#include <QFile>

#include <QAbstractButton>
#include <QCheckBox>
#include <QColor>
#include <QIcon>
#include <QKeyEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QStyle>
#include <QStyleOptionFocusRect>

#include <algorithm>
#include <cmath>
#include <utility>

#include "spotlight-shade.hpp"

static QColor parse_color(const QString& text)
{
    // Theme files write #rrggbbaa (CSS order); QColor(QString) reads 8-digit hex as #aarrggbb.
    if (text.size() == 9 && text.startsWith(QLatin1Char('#')))
    {
        bool ok = false;
        const uint value = text.mid(1).toUInt(&ok, 16);
        if (ok)
        {
            return QColor((value >> 24) & 0xff, (value >> 16) & 0xff, (value >> 8) & 0xff, value & 0xff);
        }
    }
    return QColor(text);
}

static int number(const QVariantMap& looks, const char* key, int otherwise)
{
    return looks.value(QLatin1String(key), otherwise).toInt();
}

static QColor color(const QVariantMap& looks, const char* key, const char* otherwise)
{
    return parse_color(looks.value(QLatin1String(key), QLatin1String(otherwise)).toString());
}

// Opacity of a pane's button that does not match the search, in a theme
// without the spotlight's pictures.
static const double paled_opacity = 0.3;
// Opacity of black over a pressed icon.
static const double pressed_darkening = 0.35;

struct CellLooks
{
    int icon_size;
    int icon_top;
    qreal label_baseline;
    // Of the first of two lines.
    qreal label_baseline_two_lines;
    int label_line_pitch;
    QColor label_color;
};

// One pane's button. Drawn here rather than as a tool button, whose style
// pads and centres as it likes: the theme says where icon and words lie.
class OverviewCell : public QAbstractButton
{
  public:
    OverviewCell(const QIcon& icon, const QStringList& lines, const CellLooks& looks, QWidget* parent)
        : QAbstractButton(parent), lines(lines), looks(looks)
    {
        setIcon(icon);
        setFocusPolicy(Qt::TabFocus);
    }

    void setStrength(double strength)
    {
        this->strength = strength;
        update();
    }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setOpacity(strength);

        const int icon_left = (width() - looks.icon_size) / 2;
        // Icon themes hold whole sizes (16, 32, 64, 128…, seldom the one
        // drawn) and an enlarged smaller one is blurred, so ask for the icon
        // in the screen's own pixels: the toolkit takes the nearest size above
        // that and scales it once, where asking for a larger one and scaling
        // it down again would go through two scalings.
        const qreal ratio = devicePixelRatioF();
        const int taken_px = qRound(looks.icon_size * ratio);
        QPixmap picture = icon().pixmap(QSize(taken_px, taken_px));
        if (!picture.isNull())
        {
            picture.setDevicePixelRatio(qreal(taken_px) / looks.icon_size);
        }
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        if (isDown())
        {
            // Darkened only where the icon is, not its whole square.
            QPainter darkener(&picture);
            darkener.setCompositionMode(QPainter::CompositionMode_SourceAtop);
            darkener.fillRect(picture.rect(), QColor(0, 0, 0, int(pressed_darkening * 255)));
        }
        painter.drawPixmap(QRect(icon_left, looks.icon_top, looks.icon_size, looks.icon_size), picture);

        painter.setPen(looks.label_color);
        for (int line = 0; line < lines.size(); line++)
        {
            const qreal text_width = QFontMetricsF(font(), this).horizontalAdvance(lines[line]);
            const qreal left = (width() - text_width) / 2;
            // Half points only where the screen has pixels for them.
            const qreal first = lines.size() > 1 ? looks.label_baseline_two_lines : looks.label_baseline;
            const qreal baseline = std::floor(first * ratio) / ratio;
            painter.drawText(QPointF(left, baseline + line * looks.label_line_pitch), lines[line]);
        }

        if (hasFocus())
        {
            QStyleOptionFocusRect ring;
            ring.initFrom(this);
            style()->drawPrimitive(QStyle::PE_FrameFocusRect, &ring, &painter, this);
        }
    }

  private:
    QStringList lines;
    CellLooks looks;
    double strength = 1.0;
};

// As the config breaks it, else one line, or two broken at the space
// nearest the middle if it is wider than its cell.
static QStringList in_lines(const QString& title, const QFontMetrics& metrics, int widest)
{
    if (title.contains(QLatin1Char('\n')))
    {
        return title.split(QLatin1Char('\n'));
    }
    if (metrics.horizontalAdvance(title) <= widest)
    {
        return {title};
    }
    int best = -1;
    for (int at = title.indexOf(QLatin1Char(' ')); at >= 0; at = title.indexOf(QLatin1Char(' '), at + 1))
    {
        if (best < 0 || qAbs(at - title.size() / 2) < qAbs(best - title.size() / 2))
        {
            best = at;
        }
    }
    if (best < 0)
    {
        return {title};
    }
    return {title.left(best), title.mid(best + 1)};
}

static QStringList words_in(const QString& text)
{
    static const QRegularExpression between(QStringLiteral("[^\\p{L}\\p{N}]+"));
    return text.split(between, Qt::SkipEmptyParts);
}

// Whether `searched` has every word of `text`, the last as far as it's typed.
// OS X asks its index for the text with a * after it.
static bool has_words(const QString& searched, const QString& text)
{
    const QStringList wanted = words_in(text);
    const QStringList words = words_in(searched);
    for (int place = 0; place < wanted.size(); place++)
    {
        const bool last = place + 1 == wanted.size();
        const bool there = std::any_of(words.begin(), words.end(), [&](const QString& word) {
            return last ? word.startsWith(wanted[place], Qt::CaseInsensitive)
                        : word.compare(wanted[place], Qt::CaseInsensitive) == 0;
        });
        if (!there)
        {
            return false;
        }
    }
    return !wanted.isEmpty();
}

static bool term_matches(const Overview::Term& term, const QString& text)
{
    return has_words(term.title + QLatin1Char(' ') + term.index, text);
}

bool Overview::Button::matches(const QString& text) const
{
    return term_matches({title, keywords}, text) ||
           std::any_of(terms.begin(), terms.end(), [&text](const Term& term) { return term_matches(term, text); });
}

Overview::Overview(
    const QList<QList<Entry>>& groups, const QVariantMap& looks, const QString& theme_directory, QWidget* parent)
    : QWidget(parent), looks(looks), shade(new SpotlightShade(looks, theme_directory, this))
{
    const int columns = number(looks, "columns", 6);
    const int cell_pitch = number(looks, "cell_pitch", 110);
    const int first_cell_middle = number(looks, "first_cell_middle", 65);

    CellLooks cell;
    cell.icon_size = number(looks, "icon_size", 48);
    cell.icon_top = number(looks, "icon_top", 14);
    cell.label_baseline = looks.value(QStringLiteral("label_baseline"), 82).toDouble();
    cell.label_baseline_two_lines =
        looks.value(QStringLiteral("label_baseline_two_lines"), cell.label_baseline).toDouble();
    cell.label_line_pitch = number(looks, "label_line_pitch", 15);
    cell.label_color = color(looks, "label_color", "#202020");

    total_width = first_cell_middle + (columns - 1) * cell_pitch + first_cell_middle;

    QFont label_font = font();
    label_font.setPixelSize(number(looks, "label_font_size", 12));
    // A little wider than the pitch, as two neighbours seldom both are.
    const int widest_label = cell_pitch - 4;

    for (int group = 0; group < groups.size(); group++)
    {
        const bool dark = palette().window().color().lightness() < 128;
        for (const Entry& entry : groups[group])
        {
            QIcon icon = entry.icon.startsWith(QLatin1Char('/')) && QFile::exists(entry.icon)
                ? QIcon(entry.icon)
                : QIcon::fromTheme(entry.icon.startsWith(QLatin1Char('/')) ? QStringLiteral("preferences-system-notifications") : entry.icon);
            if (icon.isNull() && entry.name == QLatin1String("notifications") && QFile::exists(QStringLiteral(SETTINGS_DATADIR "/Notifications.png")))
                icon = QIcon(QStringLiteral(SETTINGS_DATADIR "/Notifications.png"));
            if (icon.isNull())
                icon = QIcon::fromTheme(QStringLiteral("preferences-system"));
            if (dark && (entry.name == QLatin1String("users") || entry.name == QLatin1String("startup")))
            {
                QIcon lightened;
                for (const int sz : {32, 64, 128})
                {
                    QPixmap pm = icon.pixmap(sz, sz);
                    if (!pm.isNull())
                    {
                        QImage img = pm.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
                        for (int y = 0; y < img.height(); ++y)
                        {
                            QRgb* row = reinterpret_cast<QRgb*>(img.scanLine(y));
                            for (int x = 0; x < img.width(); ++x)
                            {
                                const int a = qAlpha(row[x]);
                                if (a > 0)
                                {
                                    // Lift dark silhouettes to Mojave Dark's light-grey #9c9c9c while keeping alpha.
                                    const int r = qRed(row[x]) * 255 / a;
                                    const int g = qGreen(row[x]) * 255 / a;
                                    const int b = qBlue(row[x]) * 255 / a;
                                    if (r < 90 && g < 90 && b < 90)
                                    {
                                        const int nr = (156 * a) / 255;
                                        row[x] = qRgba(nr, nr, nr, a);
                                    }
                                }
                            }
                        }
                        lightened.addPixmap(QPixmap::fromImage(img));
                    }
                }
                if (!lightened.isNull())
                    icon = lightened;
            }
            auto* button =
                new OverviewCell(icon, in_lines(entry.title, QFontMetrics(label_font), widest_label), cell, this);
            button->setFont(label_font);
            button->setAccessibleName(QString(entry.title).replace(QLatin1Char('\n'), QLatin1Char(' ')));
            connect(button, &QAbstractButton::clicked, this, [this, name = entry.name]() { emit chosen(name); });

            const QString title = QString(entry.title).replace(QLatin1Char('\n'), QLatin1Char(' '));
            auto* box = new QCheckBox(button);
            box->setAccessibleName(title);
            // At the icon's lower right corner, in the middle of the square of
            // 18 points OS X gives it beside an icon of 40.
            const int mark_width = box->style()->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, box);
            const int square = cell.icon_size * 18 / 40;
            box->resize(box->sizeHint());
            box->move(cell_pitch / 2 + cell.icon_size * 9 / 40 + (square - mark_width) / 2,
                cell.icon_top + cell.icon_size * 28 / 40 + (square - box->height()) / 2);
            box->hide();
            connect(
                box, &QCheckBox::clicked, this, [this, name = entry.name](bool kept) { emit keptChanged(name, kept); });
            button->installEventFilter(this);
            buttons.append({button, box, group, entry.name, title, entry.keywords, entry.terms});
        }
    }
    arrange({});
}

void Overview::arrange(const Arrangement& wanted)
{
    const int columns = number(looks, "columns", 6);
    const int cell_pitch = number(looks, "cell_pitch", 110);
    const int first_cell_middle = number(looks, "first_cell_middle", 65);
    // By name the lines stand closer, with more room under the last.
    const int grouped_pitch = number(looks, "line_pitch", 104);
    const int grouped_bottom = number(looks, "group_bottom", 12);
    const int line_pitch =
        wanted.alphabetical ? number(looks, "alphabetical_line_pitch", grouped_pitch) : grouped_pitch;
    const int group_bottom =
        wanted.alphabetical ? number(looks, "alphabetical_bottom", grouped_bottom) : grouped_bottom;
    // Room for the two lines between stripes; with none they lie on the edge.
    const int lines_between = number(looks, "group_gap", 2);

    // The places in `buttons` of the panes shown, one list for each stripe.
    QList<QList<int>> rows;
    int last_group = -1;
    for (int index = 0; index < buttons.size(); index++)
    {
        const Button& entry = buttons[index];
        const bool left_out = wanted.hidden.contains(entry.name);
        const bool shown = wanted.customizing || !left_out;
        entry.button->setVisible(shown);
        entry.box->setVisible(wanted.customizing);
        entry.box->setChecked(!left_out);
        if (!shown)
        {
            continue;
        }
        if (rows.isEmpty() || (!wanted.alphabetical && entry.group != last_group))
        {
            rows.append(QList<int>());
        }
        last_group = entry.group;
        rows.last().append(index);
    }
    if (wanted.alphabetical && !rows.isEmpty())
    {
        std::sort(rows.first().begin(), rows.first().end(), [this](int first, int second) {
            return buttons[first].title.localeAwareCompare(buttons[second].title) < 0;
        });
    }

    stripes.clear();
    lines.clear();
    for (const QList<int>& row : rows)
    {
        for (int start = 0; start < row.size(); start += columns)
        {
            lines.append(row.mid(start, columns));
        }
    }
    int top = 0;
    QWidget* before = nullptr;
    for (const QList<int>& row : rows)
    {
        const int row_lines = (int(row.size()) + columns - 1) / columns;
        const int height = row_lines * line_pitch + group_bottom;
        stripes.append({top, height});
        for (int place = 0; place < row.size(); place++)
        {
            OverviewCell* button = buttons[row[place]].button;
            // A cell reaches into the room under its line, for a name's second line.
            button->setGeometry(first_cell_middle - cell_pitch / 2 + (place % columns) * cell_pitch,
                top + (place / columns) * line_pitch, cell_pitch, grouped_pitch + grouped_bottom);
            // Where a cell reaches under the next line, that line's come first.
            button->raise();
            if (before)
            {
                setTabOrder(before, button);
            }
            before = button;
        }
        top += height + lines_between;
    }
    shade->raise();
    // With every pane left out there is still a stripe's room.
    total_height = rows.isEmpty() ? line_pitch + group_bottom : top - lines_between;
    updateGeometry();
    update();
}

QSize Overview::sizeHint() const
{
    return QSize(total_width, total_height);
}

void Overview::mark(const QString& text, const QString& chosen)
{
    if (!shade->usable())
    {
        for (const Button& entry : buttons)
        {
            const bool paled = !text.isEmpty() && !entry.matches(text);
            entry.button->setStrength(paled ? paled_opacity : 1.0);
        }
        return;
    }
    if (text.isEmpty())
    {
        shade->fadeOut();
        return;
    }

    const int icon_top = number(looks, "icon_top", 14);
    const int middle = number(looks, "spotlight_middle", icon_top + number(looks, "icon_size", 48) / 2);
    QList<SpotlightShade::Light> lights;
    for (const Button& entry : buttons)
    {
        if (!entry.button->isHidden() && entry.matches(text))
        {
            const QRect cell = entry.button->geometry();
            lights.append({QPointF(cell.left() + cell.width() / 2.0, cell.top() + middle), entry.name == chosen});
        }
    }
    shade->shine(lights);
}

QList<Overview::Entry> Overview::found(const QString& text) const
{
    QList<Entry> entries;
    for (const Button& entry : buttons)
    {
        if (term_matches({entry.title, entry.keywords}, text))
        {
            entries.append({entry.name, entry.title, QString(), entry.keywords});
        }
        for (const Term& term : entry.terms)
        {
            if (term_matches(term, text))
            {
                entries.append({entry.name, term.title, QString(), term.index});
            }
        }
    }
    const auto place = [&text](const Entry& entry) {
        const qsizetype at = entry.title.indexOf(text, 0, Qt::CaseInsensitive);
        // Only among those that start with it does the length count.
        return std::pair(at < 0 ? 2 : at > 0 ? 1 : 0, at == 0 ? entry.title.size() : 0);
    };
    std::stable_sort(entries.begin(), entries.end(),
        [&place](const Entry& first, const Entry& second) { return place(first) < place(second); });
    return entries;
}

bool Overview::focusPane(const QString& title_start)
{
    const Button* first = nullptr;
    for (const Button& entry : buttons)
    {
        if (!entry.button->isHidden() && entry.title.startsWith(title_start, Qt::CaseInsensitive) &&
            (!first || entry.title.localeAwareCompare(first->title) < 0))
        {
            first = &entry;
        }
    }
    if (first)
    {
        first->button->setFocus(Qt::OtherFocusReason);
    }
    return first != nullptr;
}

int Overview::paneBeside(int index, int by) const
{
    for (int line = 0; line < lines.size(); line++)
    {
        const qsizetype column = lines[line].indexOf(index);
        if (column < 0)
        {
            continue;
        }
        const int count = int(lines.size());
        int other = line;
        do
        {
            other = (other + by + count) % count;
        } while (lines[other].size() <= column);
        return lines[other][column];
    }
    return index;
}

// The arrows go from pane to pane: up and down in a column, left and right as
// Tab does.
bool Overview::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress)
    {
        const int key = static_cast<QKeyEvent*>(event)->key();
        for (int index = 0; index < buttons.size(); index++)
        {
            if (buttons[index].button != watched)
            {
                continue;
            }
            if (key == Qt::Key_Up || key == Qt::Key_Down)
            {
                buttons[paneBeside(index, key == Qt::Key_Up ? -1 : 1)].button->setFocus(Qt::OtherFocusReason);
                return true;
            }
            if (key == Qt::Key_Left || key == Qt::Key_Right)
            {
                focusNextPrevChild(key == Qt::Key_Right);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void Overview::blinkChosen(const std::function<void()>& done)
{
    shade->blink(done);
}

void Overview::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    shade->setGeometry(rect());
}

void Overview::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    const QColor shades[] = {color(looks, "stripe", "#f4f4f4"), color(looks, "stripe_alternate", "#ebebeb")};
    // The lines under a stripe have their own colours for each shade.
    const QStringList dark_lines = looks.value(QStringLiteral("line_colors")).toStringList();
    const QStringList light_lines = looks.value(QStringLiteral("light_line_colors")).toStringList();
    const auto line_color = [](const QStringList& colors, int index, const char* otherwise) {
        return colors.isEmpty() ? QColor(QLatin1String(otherwise)) : parse_color(colors[index % colors.size()]);
    };

    const int gap = number(looks, "group_gap", 2);
    for (int index = 0; index < stripes.size(); index++)
    {
        const Stripe& stripe = stripes[index];
        painter.fillRect(0, stripe.top, width(), stripe.height, shades[index % 2]);
    }
    // Below the last stripe the first shade goes on to the window's end.
    if (!stripes.isEmpty())
    {
        const int below = stripes.last().top + stripes.last().height + gap;
        painter.fillRect(0, below, width(), height() - below, shades[stripes.size() % 2]);
    }
    // A line under each stripe, and a lighter one under that.
    for (int index = 0; index < stripes.size(); index++)
    {
        const int line = stripes[index].top + stripes[index].height + gap / 2 - 1;
        if (index + 1 < stripes.size() || line + 2 < height())
        {
            painter.fillRect(0, line, width(), 1, line_color(dark_lines, index, "#d0d0d0"));
            painter.fillRect(0, line + 1, width(), 1, line_color(light_lines, index, "#f8f8f8"));
        }
    }
}
