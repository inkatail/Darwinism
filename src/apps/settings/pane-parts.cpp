#include "pane-parts.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QFontMetrics>
#include <QLabel>
#include <QMenu>
#include <QProxyStyle>
#include <QStandardItemModel>
#include <QStringList>
#include <QStyleOptionMenuItem>
#include <QStylePainter>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <utility>

#include "choices.hpp"

QColor mark_color;

QColor ring_color(const Choices& choices)
{
    const QVariantMap toolbar = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("toolbar")).toMap();
    return settings_toolbar::read_color(toolbar.value(QStringLiteral("focus_color")));
}

namespace
{
// A pop-up button's menu, drawn as the theme's menus are ([menu]): the ticked
// item, then its swatch at its own size and its words.
class PopUpMenuStyle : public QProxyStyle
{
  public:
    PopUpMenuStyle(const QVariantMap& looks, const QString& directory) : looks(looks), directory(directory) {}

    int textInset() const { return number("text_inset", 21); }
    int baselineRow() const { return number("text_baseline_row", 14); }
    int padding() const { return number("padding", 4); }

    int pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const override
    {
        switch (metric)
        {
        case PM_MenuPanelWidth:
        case PM_MenuHMargin:
            return 0;
        case PM_MenuVMargin:
            return padding();
        default:
            return QProxyStyle::pixelMetric(metric, option, widget);
        }
    }

    QSize sizeFromContents(
        ContentsType type, const QStyleOption* option, const QSize& size, const QWidget* widget) const override
    {
        const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
        if (type != CT_MenuItem || item == nullptr)
        {
            return QProxyStyle::sizeFromContents(type, option, size, widget);
        }
        const int swatch = item->icon.isNull() ? 0 : swatch_size.width() + pop_up_swatch_gap;
        return {textInset() + swatch + QFontMetrics(item->font).horizontalAdvance(words(*item)) + textInset(),
            number("item_height", 19)};
    }

    void drawPrimitive(
        PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override
    {
        if (element == PE_FrameMenu)
        {
            return;
        }
        if (element != PE_PanelMenu)
        {
            QProxyStyle::drawPrimitive(element, option, painter, widget);
            return;
        }
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        const QColor rim = settings_toolbar::read_color(looks.value(QStringLiteral("rim")));
        painter->setPen(rim.isValid() ? QPen(rim) : QPen(Qt::NoPen));
        painter->setBrush(settings_toolbar::read_color(
            looks.value(QStringLiteral("background")), option->palette.color(QPalette::Base)));
        const int radius = number("corner_radius", 0);
        painter->drawRoundedRect(QRectF(option->rect).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        painter->restore();
    }

    void drawControl(
        ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const override
    {
        const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
        if (element != CE_MenuItem || item == nullptr)
        {
            // The menu's empty parts show its background.
            if (element != CE_MenuEmptyArea)
            {
                QProxyStyle::drawControl(element, option, painter, widget);
            }
            return;
        }
        painter->save();
        const bool enabled = option->state & State_Enabled;
        const bool chosen = enabled && (option->state & State_Selected);
        if (chosen)
        {
            const settings_toolbar::Fill fill = settings_toolbar::fill_from(looks.value(QStringLiteral("highlight")));
            if (fill.image.isEmpty() && fill.gradient.isEmpty() && !fill.color.isValid())
            {
                painter->fillRect(option->rect, option->palette.color(QPalette::Highlight));
            }
            else
            {
                settings_toolbar::paint_fill(*painter, option->rect, fill, directory);
            }
        }
        const QColor color = chosen ? settings_toolbar::read_color(looks.value(QStringLiteral("highlight_text_color")),
                                          option->palette.color(QPalette::HighlightedText))
                             : enabled
                                 ? settings_toolbar::read_color(
                                       looks.value(QStringLiteral("text_color")), option->palette.color(QPalette::Text))
                                 : settings_toolbar::read_color(
                                       looks.value(QStringLiteral("disabled_text_color")),
                                       option->palette.color(QPalette::Disabled, QPalette::Text));
        const int baseline = option->rect.top() + baselineRow();
        if (item->checked)
        {
            paintTick(*painter, option->rect.left(), baseline, color, chosen);
        }
        int left = option->rect.left() + textInset();
        if (!item->icon.isNull())
        {
            // As far above the words as on the button itself.
            painter->drawPixmap(QPoint(left, baseline - pop_up_baseline + pop_up_swatch_top),
                item->icon.pixmap(swatch_size, painter->device()->devicePixelRatioF()));
            left += swatch_size.width() + pop_up_swatch_gap;
        }
        painter->setFont(item->font);
        painter->setPen(color);
        painter->drawText(QPoint(left, baseline), words(*item));
        painter->restore();
    }

  private:
    int number(const char* key, int otherwise) const { return looks.value(QLatin1String(key), otherwise).toInt(); }

    static QString words(const QStyleOptionMenuItem& item)
    {
        return QString(item.text).replace(QStringLiteral("&&"), QStringLiteral("&"));
    }

    void paintTick(QPainter& painter, int left, int baseline, const QColor& color, bool chosen) const
    {
        const QVariantMap shape = looks.value(QStringLiteral("check_mark_shape")).toMap();
        if (shape.isEmpty())
        {
            painter.setPen(color);
            painter.drawText(
                QPoint(left + 5, baseline), looks.value(QStringLiteral("check_mark"), QStringLiteral("✓")).toString());
            return;
        }
        const auto value = [&shape](const char* key) { return shape.value(QLatin1String(key)).toDouble(); };
        const QPointF corner(
            left + value("left_inset"), baseline - value("middle_above_baseline") - value("height") / 2);
        const auto point = [&](const char* key) {
            const QVariantList pair = shape.value(QLatin1String(key)).toList();
            return corner + QPointF(pair.value(0).toDouble(), pair.value(1).toDouble());
        };
        const QColor own = settings_toolbar::read_color(shape.value(QStringLiteral("color")), color);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(chosen ? color : own, value("stroke")));
        painter.setBrush(Qt::NoBrush);
        painter.drawPolyline(QPolygonF({point("start"), point("bend"), point("end")}));
    }

    QVariantMap looks;
    QString directory;
};
} // namespace

PopUpLooks pop_up_looks(Choices& choices)
{
    PopUpLooks looks;
    looks.directory = choices.themeDirectory();
    looks.menu = choices.themeTable(QStringLiteral("menu"));
    const QVariantMap own = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("general")).toMap();
    if (own.contains(QStringLiteral("pop_up")))
    {
        looks.normal = settings_toolbar::fill_from(own.value(QStringLiteral("pop_up")));
        looks.pressed = settings_toolbar::fill_from(own.value(QStringLiteral("pop_up_pressed")));
        looks.disabled = settings_toolbar::fill_from(own.value(QStringLiteral("pop_up_disabled")));
        return looks;
    }
    const QVariantMap others =
        choices.themeTable(QStringLiteral("controls")).value(QStringLiteral("popup_button")).toMap();
    // Without its arrows the picture is only half of the control.
    if (others.value(QStringLiteral("includes_arrows")).toBool())
    {
        const auto fill = [&others](const char* state) {
            return settings_toolbar::fill_from(
                QVariantMap{{QStringLiteral("image"), others.value(QLatin1String(state))},
                    {QStringLiteral("slice"), others.value(QStringLiteral("slice"))}});
        };
        looks.normal = fill("normal");
        looks.pressed = fill("pressed");
        looks.disabled = fill("disabled");
    }
    return looks;
}

PopUpMenu::PopUpMenu(PopUpLooks looks, QWidget* parent) : Marked<QComboBox>(parent), looks(std::move(looks))
{
}

// A menu with the chosen item over the button and ticked, as AppKit's,
// instead of the toolkit's list.
void PopUpMenu::showPopup()
{
    if (menu != nullptr || count() == 0)
    {
        return;
    }
    menu = new QMenu(this);
    auto* style = new PopUpMenuStyle(looks.menu, looks.directory);
    style->setParent(menu);
    menu->setStyle(style);
    menu->setFont(font());
    menu->setAttribute(Qt::WA_TranslucentBackground);
    // The words stand over the button's own. QMenu leaves its room above
    // the first item out of where it puts the chosen one.
    const QPoint over(
        pop_up_content_left - style->textInset(), pop_up_baseline - style->baselineRow() - style->padding());
    const int bezel_right = width() - 3;
    menu->setMinimumWidth(bezel_right - over.x());
    for (int index = 0; index < count(); index++)
    {
        // "&" would mark a shortcut letter.
        QAction* item =
            menu->addAction(itemIcon(index), itemText(index).replace(QLatin1Char('&'), QStringLiteral("&&")));
        item->setIconVisibleInMenu(true);
        item->setCheckable(true);
        item->setEnabled(model()->flags(model()->index(index, 0)).testFlag(Qt::ItemIsEnabled));
        item->setChecked(index == currentIndex());
        connect(item, &QAction::triggered, this, [this, index]() {
            setCurrentIndex(index);
            Q_EMIT activated(index);
        });
    }
    connect(menu, &QMenu::aboutToHide, this, &PopUpMenu::hidePopup);
    QAction* chosen = menu->actions().value(std::max(0, currentIndex()));
    update();
    menu->popup(mapToGlobal(over), chosen);
}

void PopUpMenu::wheelEvent(QWheelEvent* event)
{
    event->ignore();
}

void PopUpMenu::keyPressEvent(QKeyEvent* event)
{
    switch (event->key())
    {
    case Qt::Key_Space:
    case Qt::Key_Up:
    case Qt::Key_Down:
        showPopup();
        break;
    default:
        // Tab and Return belong to the window; letters choose nothing.
        event->ignore();
    }
}

void PopUpMenu::hidePopup()
{
    if (menu == nullptr)
    {
        return;
    }
    // The item chosen is told after the menu has gone.
    QMenu* closing = menu;
    menu = nullptr;
    closing->close();
    closing->deleteLater();
    update();
}

void PopUpMenu::paintEvent(QPaintEvent*)
{
    QStylePainter painter(this);
    const settings_toolbar::Fill& bezel =
        !isEnabled() ? looks.disabled : (menu != nullptr ? looks.pressed : looks.normal);
    const QPixmap drawn = bezel.image.isEmpty()
                              ? QPixmap()
                              : settings_toolbar::picture(looks.directory + QLatin1Char('/') + bezel.image, 1);
    if (!drawn.isNull())
    {
        const int top = height() - drawn.height();
        settings_toolbar::paint_fill(painter, QRectF(0, top, width(), drawn.height()), bezel, looks.directory);
    }
    else
    {
        QStyleOptionComboBox option;
        initStyleOption(&option);
        option.rect = rect().adjusted(2, 2, -2, -2);
        option.currentText.clear();
        option.currentIcon = QIcon();
        option.state &= ~QStyle::State_HasFocus;
        painter.drawComplexControl(QStyle::CC_ComboBox, option);
    }

    int left = pop_up_content_left;
    const QIcon icon = itemIcon(currentIndex());
    if (!icon.isNull())
    {
        painter.drawPixmap(QPoint(left, pop_up_swatch_top), icon.pixmap(swatch_size, devicePixelRatioF()));
        left += swatch_size.width() + pop_up_swatch_gap;
    }
    painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
    painter.drawText(QPoint(left, pop_up_baseline), currentText());
    paintMark(painter, QRectF(rect()).adjusted(2.5, 2.5, -3.5, -3), 4);
}

void set_item_enabled(QComboBox* menu, int index, bool enabled)
{
    if (auto* model = qobject_cast<QStandardItemModel*>(menu->model()))
    {
        model->item(index)->setEnabled(enabled);
    }
}

void widen_fields(QWidget* pane)
{
    for (QFormLayout* form : pane->findChildren<QFormLayout*>())
    {
        for (int row = 0; row < form->rowCount(); row++)
        {
            QLayoutItem* item = form->itemAt(row, QFormLayout::FieldRole);
            QWidget* field = item != nullptr ? item->widget() : nullptr;
            if (field == nullptr || field->minimumWidth() >= aqua_popup_width_px)
            {
                continue;
            }
            if (auto* menu = qobject_cast<QComboBox*>(field))
            {
                menu->setMinimumWidth(aqua_popup_width_px);
            }
            else if (auto* words = qobject_cast<QLineEdit*>(field))
            {
                words->setMinimumWidth(aqua_field_width_px);
            }
        }
    }
}

QFont scaled_font(const QFont& font, double scale)
{
    // A font says its size in pixels or in points, whichever it was given.
    QFont scaled = font;
    if (scaled.pixelSize() > 0)
    {
        scaled.setPixelSize(qRound(scaled.pixelSize() * scale));
    }
    else
    {
        scaled.setPointSizeF(scaled.pointSizeF() * scale);
    }
    return scaled;
}

// As wide as the panes' other sliders.
static const int stops_slider_width_px = 220;
// Several key steps in a row make one change.
static const int stops_slider_rest_ms = 500;

QSlider* stops_slider(const QList<double>& stops, double current, const std::function<void(double)>& write)
{
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, int(stops.size()) - 1);
    slider->setPageStep(1);
    slider->setTickPosition(QSlider::TicksBelow);
    slider->setTickInterval(1);
    slider->setFixedWidth(stops_slider_width_px);
    int nearest = 0;
    for (int index = 1; index < stops.size(); index++)
    {
        if (qAbs(stops[index] - current) < qAbs(stops[nearest] - current))
        {
            nearest = index;
        }
    }
    slider->setValue(nearest);

    auto* rest = new QTimer(slider);
    rest->setSingleShot(true);
    rest->setInterval(stops_slider_rest_ms);
    const auto write_now = [slider, stops, write, rest]() {
        rest->stop();
        write(stops[slider->value()]);
    };
    QObject::connect(rest, &QTimer::timeout, slider, write_now);
    QObject::connect(slider, &QSlider::valueChanged, slider, [slider, rest]() {
        if (!slider->isSliderDown())
        {
            rest->start();
        }
    });
    QObject::connect(slider, &QSlider::sliderReleased, slider, write_now);
    return slider;
}

QWidget* with_end_words(QSlider* slider, const QString& low, const QString& high)
{
    auto* box = new QWidget;
    auto* rows = new QVBoxLayout(box);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(0);
    rows->addWidget(slider);

    auto* words = new QHBoxLayout;
    auto* low_word = new QLabel(low);
    auto* high_word = new QLabel(high);
    // The words are smaller than the pane's other text.
    const QFont small_font = scaled_font(low_word->font(), 0.8);
    low_word->setFont(small_font);
    high_word->setFont(small_font);
    words->addWidget(low_word);
    words->addStretch();
    words->addWidget(high_word);
    rows->addLayout(words);
    // A slider of a fixed width keeps its words at its own ends, not at the
    // ends of a wider column.
    if (slider->minimumWidth() == slider->maximumWidth())
    {
        box->setFixedWidth(slider->maximumWidth());
    }
    return box;
}

void follow_slider(QSlider* slider, int every_ms, const std::function<void(int)>& apply)
{
    auto* wait = new QTimer(slider);
    wait->setSingleShot(true);
    wait->setInterval(every_ms);
    // The value is read when the wait is over, so the last step is never lost.
    QObject::connect(wait, &QTimer::timeout, slider, [slider, apply]() { apply(slider->value()); });
    QObject::connect(slider, &QSlider::valueChanged, slider, [wait]() {
        if (!wait->isActive())
        {
            wait->start();
        }
    });
}

// (A wrapping label asks its layout for far more height than it fills, and
// the window, which takes its page's height, comes out twice too high.)
QString in_lines_of(const QString& text, const QFontMetrics& metrics, int widest)
{
    QStringList lines;
    QString line;
    for (const QString& word : text.split(QLatin1Char(' ')))
    {
        const QString longer = line.isEmpty() ? word : line + QLatin1Char(' ') + word;
        if (!line.isEmpty() && metrics.horizontalAdvance(longer) > widest)
        {
            lines << line;
            line = word;
        }
        else
        {
            line = longer;
        }
    }
    lines << line;
    return lines.join(QLatin1Char('\n'));
}

QWidget* with_note(QCheckBox* box, const QString& note)
{
    // The note begins under the checkbox's words, not under its box.
    const int box_width = 22;
    return with_note_under(box, note, box_width);
}

QWidget* with_note_under(QWidget* control, const QString& note, int indent_px)
{
    auto* group = new QWidget;
    auto* rows = new QVBoxLayout(group);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(2);
    // The control keeps its own width; the note's line may be wider.
    rows->addWidget(control, 0, Qt::AlignLeft);

    if (!note.isEmpty())
    {
        auto* note_label = new QLabel(note);
        const QFont small_font = scaled_font(note_label->font(), 0.85);
        note_label->setFont(small_font);
        note_label->setEnabled(false);
        note_label->setContentsMargins(indent_px, 0, 0, 0);
        // A long note goes on in a second line rather than out of the
        // window: a note usually stands in a form's right column.
        const int widest_note = 300;
        note_label->setText(in_lines_of(note, note_label->fontMetrics(), widest_note));
        rows->addWidget(note_label);
    }

    return group;
}
