#include "general-pane.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFileInfo>
#include <QFontMetrics>
#include <QLabel>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QProcess>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QStyleOptionButton>
#include <QStylePainter>

#include <algorithm>
#include <utility>

#include "choices.hpp"
#include "confirm-sheet.hpp"
#include "nib-controls.hpp"
#include "pane-parts.hpp"
#include "settings-toolbar.hpp"

namespace
{
// LookPref.nib's frames, in points from the page's upper left corner. Where
// text begins and ends inside them is measured on a picture of the original.
const QSize page_size(668, 442);
// The labels end here, the controls begin here.
const int labels_end = 243;
const int controls_left = 249;
const int row_pitch = 20;
const int row_height = 18;
const int note_width = 339;
// The lines between the sections.
const QRect divider_box(37, 0, 594, 2);
// "Other…" before a colour was ever mixed, and how long the pointer has to rest
// on a colour in the panel until it is the one picked.
const QColor no_mixed_color(0x7f, 0x7f, 0x7f);
const int pick_ms = 250;
const int divider_tops[] = {124, 253, 394};

const int pop_up_width = 141;
const int recent_width = 93;
const int pop_up_height = 26;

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
    QButtonGroup* scroll_bars = addRadios("general_scroll_bars",
        {word("general_scroll_bars_automatic", "Automatically based on mouse or trackpad"),
            word("general_scroll_bars_scrolling", "When scrolling"), word("general_scroll_bars_always", "Always")},
        controls_left, 138);
    const QStringList scroll_bar_modes{
        QStringLiteral("automatic"), QStringLiteral("when_scrolling"), QStringLiteral("always")};
    const QString scroll_bar_mode = choices.value(QStringLiteral("interface"), QStringLiteral("scroll_bars")).toString();
    scroll_bars->button(int(qMax(0, scroll_bar_modes.indexOf(scroll_bar_mode))))->setChecked(true);
    connect(scroll_bars, &QButtonGroup::idClicked, this, [this, scroll_bar_modes](int id) {
        const QString problem =
            this->choices.set(QStringLiteral("interface"), QStringLiteral("scroll_bars"), scroll_bar_modes.value(id));
        if (!problem.isEmpty())
        {
            tellNotSaved(this, this->choices, problem);
        }
    });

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
        tellNotSaved(this, choices, problem);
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
        tellNotSaved(this, choices, problem);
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
    choices.followSwitch();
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
        tellNotSaved(this, choices, problem);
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
    auto* label = new Words(text, baseline_px, line_px, this);
    label->setAlignment(Qt::AlignRight);
    label->setGeometry(0, top, labels_end, row_height);
}

void GeneralPane::addWords(const QString& text, int left, int top, bool small)
{
    const int baseline = small ? small_baseline_px : baseline_px;
    auto* label = new Words(text, baseline, small_line_px, this);
    if (small)
    {
        label->setFont(scaled_font(label->font(), small_words_scale));
    }
    const QFontMetrics metrics(label->font());
    label->setText(in_lines_of(text, metrics, note_width));
    const int lines = int(label->text().count(QLatin1Char('\n'))) + 1;
    label->setGeometry(left, top, page_size.width() - left, baseline + (lines - 1) * small_line_px + metrics.descent());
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
