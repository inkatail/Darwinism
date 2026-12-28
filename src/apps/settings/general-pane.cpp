#include "general-pane.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFileInfo>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QProxyStyle>
#include <QRadioButton>
#include <QStandardItemModel>
#include <QSignalBlocker>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyleOptionMenuItem>
#include <QStylePainter>
#include <QWheelEvent>

#include <algorithm>
#include <utility>

#include "choices.hpp"
#include "pane-parts.hpp"
#include "settings-toolbar.hpp"

namespace
{
// LookPref.nib's frames, in points from the page's upper left corner. Where
// text begins and ends inside them is measured on a picture of the original.
const QSize page_size(668, 442);
// From the top of a field to the baseline: 13 point text, 11 point notes.
const int baseline_px = 14;
const int small_baseline_px = 11;
// The labels end here, the controls begin here.
const int labels_end = 243;
const int controls_left = 249;
const int row_pitch = 20;
const int row_height = 18;
const int note_width = 339;
const int note_line_px = 14;
// The lines between the sections.
const QRect divider_box(37, 0, 594, 2);
// "Other…" before a colour was ever mixed, and how long the pointer has to rest
// on a colour in the panel until it is the one picked.
const QColor no_mixed_color(0x7f, 0x7f, 0x7f);
const int pick_ms = 250;
const int divider_tops[] = {124, 253, 394};
// From a checkbox's or radio button's left edge to its words.
const int button_text_left = 20;

const int pop_up_width = 141;
const int recent_width = 93;
const int pop_up_height = 26;
// Inside a pop-up menu's frame: the swatch and the words.
const int pop_up_content_left = 11;
const int pop_up_swatch_top = 6;
const int pop_up_swatch_gap = 4;
const int pop_up_baseline = 17;
const QSize swatch_size(24, 12);

// A colour well's picture: the colour with a line of `frame` around it, which
// stands in the picture instead of the colour, not over it.
QPixmap swatch(const QBrush& fill, const QColor& frame, qreal ratio)
{
    QPixmap drawn(swatch_size * ratio);
    drawn.setDevicePixelRatio(ratio);
    drawn.fill(frame);
    QPainter painter(&drawn);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(QRect(QPoint(0, 0), swatch_size).adjusted(1, 1, -1, -1), fill);
    return drawn;
}

QIcon swatch_icon(const QBrush& fill, const QColor& frame)
{
    QIcon icon;
    icon.addPixmap(swatch(fill, frame, 1));
    icon.addPixmap(swatch(fill, frame, 2));
    return icon;
}

// The theme's picture at both densities, or else a swatch of `otherwise`.
QIcon picture_icon(const QString& path, const QColor& otherwise, const QColor& frame)
{
    const QPixmap single = settings_toolbar::picture(path, 1);
    if (single.isNull())
    {
        return swatch_icon(otherwise, frame);
    }
    QIcon icon;
    icon.addPixmap(single);
    icon.addPixmap(settings_toolbar::picture(path, 2));
    return icon;
}

// Text with its baseline on a given line of the page, whatever the font.
class Words : public QLabel
{
  public:
    Words(const QString& text, int baseline, QWidget* parent) : QLabel(text, parent), baseline(baseline) {}

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setPen(palette().color(foregroundRole()));
        qreal line_top = baseline;
        for (const QString& line : text().split(QLatin1Char('\n')))
        {
            const qreal left =
                alignment() & Qt::AlignRight ? width() - QFontMetricsF(font()).horizontalAdvance(line) : 0;
            painter.drawText(QPointF(left, line_top), line);
            line_top += note_line_px;
        }
    }

  private:
    int baseline;
};

// The ring of the control with the keyboard; the palette's highlight if unset.
QColor mark_color;

// Marks the control the keyboard has reached with Tab. A click leaves no mark,
// as OS X's controls don't take the keyboard by one.
template <class Control> class Marked : public Control
{
  public:
    using Control::Control;

  protected:
    void focusInEvent(QFocusEvent* event) override
    {
        marked = event->reason() == Qt::TabFocusReason || event->reason() == Qt::BacktabFocusReason;
        Control::focusInEvent(event);
    }

    void paintMark(QPainter& painter, const QRectF& box, qreal radius)
    {
        if (!marked || !this->hasFocus())
        {
            return;
        }
        QColor color = mark_color.isValid() ? mark_color : this->palette().color(QPalette::Highlight);
        color.setAlphaF(0.6F);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(color, 2));
        painter.drawRoundedRect(box, radius, radius);
    }

  private:
    bool marked = false;
};

// A checkbox or radio button: the style's own, with its words where AppKit
// puts them.
template <class Button, QStyle::ControlElement element> class Choice : public Marked<Button>
{
  public:
    using Marked<Button>::Marked;

  protected:
    void paintEvent(QPaintEvent*) override
    {
        QStylePainter painter(this);
        QStyleOptionButton option;
        this->initStyleOption(&option);
        option.text.clear();
        option.state &= ~QStyle::State_HasFocus;
        painter.drawControl(element, option);
        const auto group = this->isEnabled() ? QPalette::Active : QPalette::Disabled;
        painter.setPen(this->palette().color(group, QPalette::WindowText));
        painter.drawText(QPoint(button_text_left, baseline_px), this->text());
        const QSizeF box(16, 16);
        this->paintMark(painter, QRectF(QPointF(1, 1), box), element == QStyle::CE_RadioButton ? 8 : 3);
    }
};
using CheckBox = Choice<QCheckBox, QStyle::CE_CheckBox>;
using RadioButton = Choice<QRadioButton, QStyle::CE_RadioButton>;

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
                                 : settings_toolbar::read_color(looks.value(QStringLiteral("disabled_text_color")),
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

// A pop-up menu's bezel in its three states, and its menu's looks.
struct PopUpLooks
{
    QString directory;
    QVariantMap menu;
    settings_toolbar::Fill normal;
    settings_toolbar::Fill pressed;
    settings_toolbar::Fill disabled;
};

// A pop-up menu drawn with the theme's picture at its own height, its swatch
// and words where AppKit puts them; the style's own box without a picture.
class PopUpMenu : public Marked<QComboBox>
{
  public:
    PopUpMenu(PopUpLooks looks, QWidget* parent) : Marked<QComboBox>(parent), looks(std::move(looks)) {}

  protected:
    // A menu with the chosen item over the button and ticked, as AppKit's,
    // instead of the toolkit's list.
    void showPopup() override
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

    // Neither the wheel nor the arrow keys change it with the menu shut.
    void wheelEvent(QWheelEvent* event) override { event->ignore(); }

    void keyPressEvent(QKeyEvent* event) override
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

    void hidePopup() override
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

    void paintEvent(QPaintEvent*) override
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

  private:
    PopUpLooks looks;
    QMenu* menu = nullptr;
};

// The bezels of [settings.general], or else those the theme's other pop-up
// menus have ([controls.popup_button]).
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

// The round button with a question mark: AppKit's, from the theme's pictures.
class HelpButton : public Marked<QAbstractButton>
{
  public:
    HelpButton(const QString& directory, const QVariantMap& looks, QWidget* parent) : Marked<QAbstractButton>(parent)
    {
        const auto path = [&](const char* key) {
            const QString named = looks.value(QLatin1String(key)).toString();
            return named.isEmpty() ? QString() : directory + QLatin1Char('/') + named;
        };
        normal = path("help_button");
        pressed = path("help_button_pressed");
        inactive = path("help_button_inactive");
        setFocusPolicy(Qt::TabFocus);
    }

  protected:
    void paintEvent(QPaintEvent*) override
    {
        const QString& wanted = isDown() ? pressed : (isActiveWindow() ? normal : inactive);
        QPixmap drawn = settings_toolbar::picture(wanted, devicePixelRatioF());
        if (drawn.isNull())
        {
            drawn = settings_toolbar::picture(normal, devicePixelRatioF());
        }
        QPainter painter(this);
        const QRectF circle(2.5, 2.5, 20, 20);
        if (!drawn.isNull())
        {
            painter.drawPixmap(QPointF(2, 1.5), drawn);
            paintMark(painter, circle, 10);
            return;
        }
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(palette().color(QPalette::Mid));
        painter.setBrush(palette().color(isDown() ? QPalette::Midlight : QPalette::Button));
        painter.drawEllipse(circle);
        QFont bold = font();
        bold.setBold(true);
        painter.setFont(bold);
        painter.setPen(palette().color(QPalette::ButtonText));
        painter.drawText(circle, Qt::AlignCenter, QStringLiteral("?"));
        paintMark(painter, circle, 10);
    }

  private:
    QString normal;
    QString pressed;
    QString inactive;
};
const QLatin1String graphite("graphite");
const QLatin1String other("other");
// What a theme's own highlight colour goes by.
const QLatin1String own_highlight("blue");

QString appearance_value(const Choices& choices, const char* key)
{
    return choices.value(QStringLiteral("appearance"), QLatin1String(key)).toString();
}

int sidebar_mode(const Choices& choices)
{
    bool ok = false;
    const int mode = choices.value(QStringLiteral("appearance"), QStringLiteral("sidebar_icon_size")).toInt(&ok);
    return ok ? qBound(1, mode, 3) : 2;
}

// The colour mixed last with "Other…".
QColor mixed_color(const Choices& choices)
{
    const QColor color = settings_toolbar::read_color(appearance_value(choices, "highlight_other"));
    return color.isValid() ? color : no_mixed_color;
}

QColor ring_color(const Choices& choices)
{
    const QVariantMap toolbar = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("toolbar")).toMap();
    return settings_toolbar::read_color(toolbar.value(QStringLiteral("focus_color")));
}

void set_item_enabled(QComboBox* menu, int index, bool enabled)
{
    if (auto* model = qobject_cast<QStandardItemModel*>(menu->model()))
    {
        model->item(index)->setEnabled(enabled);
    }
}
} // namespace

GeneralPane::GeneralPane(Choices& choices, QWidget* parent) : QWidget(parent), choices(choices)
{
    const QVariantMap words = choices.configTable(QStringLiteral("settings")).value(QStringLiteral("words")).toMap();
    const auto word = [&words](const char* key, const char* fallback) {
        return words.value(QLatin1String(key), QString::fromUtf8(fallback)).toString();
    };
    const QVariantMap looks = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("general")).toMap();
    const QString directory = choices.themeDirectory();
    const auto picture_path = [&](const char* key) {
        const QString named = looks.value(QLatin1String(key)).toString();
        return named.isEmpty() ? QString() : directory + QLatin1Char('/') + named;
    };
    divider = picture_path("divider");
    const QColor frame =
        settings_toolbar::read_color(looks.value(QStringLiteral("swatch_frame")), palette().color(QPalette::Mid));

    mark_color = ring_color(choices);

    setFixedSize(page_size);

    addLabel(word("general_appearance", "Appearance:"), 25);
    appearance = addPopUp("general_appearance", controls_left, 22, pop_up_width);
    appearance->addItem(picture_icon(picture_path("appearance_blue"), palette().color(QPalette::Highlight), frame),
        word("general_blue", "Blue"));
    appearance->addItem(picture_icon(picture_path("appearance_graphite"), palette().color(QPalette::Mid), frame),
        word("general_graphite", "Graphite"));
    appearance->setItemData(0, QString());
    appearance->setItemData(1, graphite);
    // Not every theme has the other colouring.
    set_item_enabled(appearance, 1, QFileInfo::exists(directory + QStringLiteral("/appearances/graphite/theme.toml")));
    appearance->setCurrentIndex(appearance_value(choices, "color") == graphite ? 1 : 0);
    connect(appearance, &QComboBox::activated, this,
        [this](int index) { choose(QStringLiteral("color"), appearance->itemData(index).toString()); });
    addWords(word("general_appearance_note", "For Buttons, Menus, and Windows"), 395, 28, true);

    addLabel(word("general_highlight", "Highlight color:"), 57);
    highlight = addPopUp("general_highlight", controls_left, 54, pop_up_width);
    const QVariantMap colors = looks.value(QStringLiteral("highlight_colors")).toMap();
    // highlightColors.plist's order.
    const struct
    {
        const char* name;
        const char* title;
    } highlights[] = {{"graphite", "Graphite"}, {"silver", "Silver"}, {"blue", "Blue"}, {"gold", "Gold"},
        {"red", "Red"}, {"orange", "Orange"}, {"green", "Green"}, {"purple", "Purple"}, {"other", "Other…"}};
    for (const auto& [name, title] : highlights)
    {
        const QColor color = settings_toolbar::read_color(colors.value(QLatin1String(name)));
        const QString shown = word((QByteArray("general_") + name).constData(), title);
        if (color.isValid())
        {
            highlight->addItem(swatch_icon(color, frame), shown);
        }
        else
        {
            highlight->addItem(shown);
        }
    }
    const QVariantMap highlight_choices =
        choices.themeTable(QStringLiteral("controls")).value(QStringLiteral("highlight_choices")).toMap();
    for (int index = 0; index < highlight->count(); index++)
    {
        const QString name = QLatin1String(highlights[index].name);
        highlight->setItemData(index, name);
        set_item_enabled(highlight, index, name == other || name == own_highlight || highlight_choices.contains(name));
    }
    showHighlight();
    picked.setSingleShot(true);
    picked.setInterval(pick_ms);
    connect(&picked, &QTimer::timeout, this, &GeneralPane::takeMixed);
    connect(highlight, &QComboBox::activated, this, [this](int index) {
        const QString name = highlight->itemData(index).toString();
        // Another colour chosen meanwhile wins over one just picked in the panel.
        picked.stop();
        if (name == other)
        {
            mixHighlight();
            return;
        }
        // Blue is the theme's own colour, whatever that is in a dark one.
        choose(QStringLiteral("highlight"), name == own_highlight ? QString() : name);
    });

    addLabel(word("general_sidebar", "Sidebar icon size:"), 89);
    QComboBox* sidebar = addPopUp("general_sidebar", controls_left, 86, pop_up_width);
    sidebar->addItems({word("general_sidebar_small", "Small"), word("general_sidebar_medium", "Medium"),
        word("general_sidebar_large", "Large")});
    for (int index = 0; index < sidebar->count(); index++)
    {
        sidebar->setItemData(index, index + 1); // NSTableViewDefaultSizeMode's tags.
    }
    sidebar->setCurrentIndex(sidebar_mode(choices) - 1);
    connect(sidebar, &QComboBox::activated, this,
        [this, sidebar](int index) { chooseSidebarSize(sidebar->itemData(index).toInt()); });

    addLabel(word("general_scroll_bars", "Show scroll bars:"), 138);
    addRadios("general_scroll_bars",
        {word("general_scroll_bars_automatic", "Automatically based on mouse or trackpad"),
            word("general_scroll_bars_scrolling", "When scrolling"), word("general_scroll_bars_always", "Always")},
        controls_left, 138);

    addLabel(word("general_scroll_click", "Click in the scroll bar to:"), 201);
    addRadios("general_scroll_click",
        {word("general_scroll_click_page", "Jump to the next page"),
            word("general_scroll_click_spot", "Jump to the spot that’s clicked")},
        controls_left, 201);

    auto* ask = new CheckBox(word("general_ask_changes", "Ask to keep changes when closing documents"), this);
    ask->setObjectName(QStringLiteral("general_ask_changes"));
    place(ask, controls_left, 267);
    auto* close = new CheckBox(word("general_close_windows", "Close windows when quitting an application"), this);
    close->setObjectName(QStringLiteral("general_close_windows"));
    close->setChecked(true);
    place(close, controls_left, 291);
    addWords(word("general_close_windows_note",
                 "When selected, open documents and windows will not be restored when you re-open an application."),
        271, 313, true);

    addLabel(word("general_recent", "Recent items:"), 359);
    QComboBox* recent = addPopUp("general_recent", controls_left, 356, recent_width);
    recent->addItem(word("general_recent_none", "None"));
    for (const int count : {5, 10, 15, 20, 30, 50})
    {
        recent->addItem(QLocale().toString(count), count);
    }
    recent->setCurrentIndex(2);
    addWords(word("general_recent_note", "Documents, Apps, and Servers"), 348, 359);

    auto* smoothing = new CheckBox(word("general_smoothing", "Use LCD font smoothing when available"), this);
    smoothing->setObjectName(QStringLiteral("general_smoothing"));
    smoothing->setChecked(true);
    place(smoothing, controls_left, 406);

    auto* help = new HelpButton(directory, looks, this);
    help->setAccessibleName(word("menu_help", "Help"));
    help->setGeometry(625, 400, 25, 25);
}

void GeneralPane::choose(const QString& key, const QString& value)
{
    if (appearance_value(choices, key.toLatin1().constData()) == value)
    {
        return;
    }
    const QString problem = choices.set(QStringLiteral("appearance"), key, value);
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, window()->windowTitle(), problem);
        return;
    }
    applyLook();
}

void GeneralPane::chooseSidebarSize(int mode)
{
    mode = qBound(1, mode, 3);
    if (sidebar_mode(choices) == mode)
    {
        return;
    }
    const QString problem = choices.set(QStringLiteral("appearance"), QStringLiteral("sidebar_icon_size"), mode);
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, window()->windowTitle(), problem);
    }
}

void GeneralPane::applyLook()
{
    if (applying != nullptr)
    {
        apply_again = true;
        return;
    }
    applying = new QProcess(this);
    applying->setProcessChannelMode(QProcess::ForwardedChannels);
    connect(applying, &QProcess::finished, this, &GeneralPane::lookApplied);
    // Started outside the session there is no such command; the choice is kept
    // for the next login.
    connect(applying, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
        {
            applying->deleteLater();
            applying = nullptr;
            apply_again = false;
        }
    });
    applying->start(QStringLiteral("darwinism-reconfigure"), {QStringLiteral("--look")});
}

void GeneralPane::lookApplied()
{
    applying->deleteLater();
    applying = nullptr;
    if (apply_again)
    {
        apply_again = false;
        applyLook();
        return;
    }
    // This window follows too: the style reads its theme when it is made.
    choices.reread();
    mark_color = ring_color(choices);
    QApplication::setStyle(QApplication::style()->name());
    showHighlight();
    update();
}

void GeneralPane::showHighlight()
{
    const QString chosen = appearance_value(choices, "highlight");
    const int last = highlight->count() - 1;
    const bool mixed = chosen.startsWith(QLatin1Char('#'));
    const QColor color = mixed ? settings_toolbar::read_color(chosen) : mixed_color(choices);
    const QVariantMap looks = choices.themeTable(QStringLiteral("settings")).value(QStringLiteral("general")).toMap();
    highlight->setItemIcon(last,
        swatch_icon(color,
            settings_toolbar::read_color(looks.value(QStringLiteral("swatch_frame")), palette().color(QPalette::Mid))));
    const int found = highlight->findData(chosen.isEmpty() ? QString(own_highlight) : chosen);
    highlight->setCurrentIndex(mixed ? last : std::max(0, found));
}

// Like the original: the colour mixed last is taken at once, and a color panel
// without an OK opens beside the pane, each colour picked in it counting as soon
// as the pointer rests (docs/re/RE_SPEC_GeneralPane.md, section 7).
void GeneralPane::mixHighlight()
{
    const QColor last = mixed_color(choices);
    if (mixer == nullptr)
    {
        mixer = new QColorDialog(this);
        mixer->setObjectName(QStringLiteral("general_highlight_other"));
        mixer->setOption(QColorDialog::NoButtons);
        mixer->setModal(false);
        connect(mixer, &QColorDialog::currentColorChanged, &picked, [this]() { picked.start(); });
        // Closed right after a pick, or before any.
        connect(mixer, &QDialog::finished, this, [this]() {
            if (picked.isActive())
            {
                picked.stop();
                takeMixed();
            }
            showHighlight();
        });
    }
    {
        const QSignalBlocker blocker(mixer);
        mixer->setCurrentColor(last);
    }
    choose(QStringLiteral("highlight"), last.name());
    mixer->show();
    mixer->raise();
    mixer->activateWindow();
}

void GeneralPane::takeMixed()
{
    const QString color = mixer->currentColor().name();
    const QString problem = choices.set(QStringLiteral("appearance"), QStringLiteral("highlight_other"), color);
    if (!problem.isEmpty())
    {
        QMessageBox::warning(this, window()->windowTitle(), problem);
        return;
    }
    choose(QStringLiteral("highlight"), color);
    showHighlight();
}

GeneralPane::~GeneralPane()
{
    if (applying == nullptr)
    {
        return;
    }
    applying->disconnect(this);
    const int patience_ms = 20000;
    applying->waitForFinished(patience_ms);
    if (apply_again)
    {
        QProcess::startDetached(applying->program(), applying->arguments());
    }
}

QSize GeneralPane::sizeHint() const
{
    return page_size;
}

QSize GeneralPane::minimumSizeHint() const
{
    return page_size;
}

void GeneralPane::addLabel(const QString& text, int top)
{
    auto* label = new Words(text, baseline_px, this);
    label->setAlignment(Qt::AlignRight);
    label->setGeometry(0, top, labels_end, row_height);
}

void GeneralPane::addWords(const QString& text, int left, int top, bool small)
{
    const int baseline = small ? small_baseline_px : baseline_px;
    auto* label = new Words(text, baseline, this);
    if (small)
    {
        label->setFont(scaled_font(label->font(), small_words_scale));
    }
    const QFontMetrics metrics(label->font());
    label->setText(in_lines_of(text, metrics, note_width));
    const int lines = int(label->text().count(QLatin1Char('\n'))) + 1;
    label->setGeometry(left, top, page_size.width() - left, baseline + (lines - 1) * note_line_px + metrics.descent());
}

// No wider than its words, so only they and the box take a click.
void GeneralPane::place(QAbstractButton* button, int left, int top)
{
    const int words = QFontMetrics(button->font()).horizontalAdvance(button->text());
    button->setGeometry(left, top, button_text_left + words + 2, row_height);
}

QComboBox* GeneralPane::addPopUp(const char* name, int left, int top, int width)
{
    auto* menu = new PopUpMenu(pop_up_looks(choices), this);
    menu->setObjectName(QLatin1String(name));
    menu->setIconSize(swatch_size);
    menu->setFixedSize(width, pop_up_height);
    menu->move(left, top);
    return menu;
}

QButtonGroup* GeneralPane::addRadios(const char* name, const QStringList& titles, int left, int top)
{
    auto* group = new QButtonGroup(this);
    group->setObjectName(QLatin1String(name));
    for (const QString& title : titles)
    {
        auto* button = new RadioButton(title, this);
        const int row = int(group->buttons().size());
        place(button, left, top + row * row_pitch);
        group->addButton(button, row);
    }
    group->button(0)->setChecked(true);
    return group;
}

void GeneralPane::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const QPixmap line = settings_toolbar::picture(divider, devicePixelRatioF());
    for (const int top : divider_tops)
    {
        const QRect box = divider_box.translated(0, top);
        if (!line.isNull())
        {
            painter.drawPixmap(box, line);
            continue;
        }
        QColor middle = palette().color(QPalette::Mid);
        QColor end = middle;
        end.setAlpha(0);
        QLinearGradient fading(box.topLeft(), box.topRight());
        fading.setColorAt(0, end);
        fading.setColorAt(0.5, middle);
        fading.setColorAt(1, end);
        painter.fillRect(QRect(box.left(), box.top(), box.width(), 1), fading);
    }
}
