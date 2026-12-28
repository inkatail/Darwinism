// The settings window's first page: every pane as an icon with its name, in
// stripes of alternating shades, one for each group, or all in one by name.
// Sizes and colours are the theme's [settings.overview]; the groups are the
// config's [settings] groups.

#pragma once

#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class OverviewCell;
class QCheckBox;
class SpotlightShade;

class Overview : public QWidget
{
    Q_OBJECT

  public:
    // Something in a pane that a search finds by itself.
    struct Term
    {
        QString title;
        // Space-separated words that also find it.
        QString index;
    };
    struct Entry
    {
        QString name;
        QString title;
        QString icon;
        // Space-separated words that also find it.
        QString keywords;
        QList<Term> terms = {};
    };

    // The theme's pictures are looked for in `theme_directory`.
    Overview(const QList<QList<Entry>>& groups, const QVariantMap& looks, const QString& theme_directory,
        QWidget* parent = nullptr);

    QSize sizeHint() const override;

    // How the panes are laid out.
    struct Arrangement
    {
        // By name in one stripe, instead of in their groups.
        bool alphabetical = false;
        // Panes left out.
        QStringList hidden;
        // All of them, each with a box that says whether it is left in.
        bool customizing = false;
    };
    void arrange(const Arrangement& wanted);

    // Lights the panes a search for `text` finds: with the theme's spotlight
    // over a shade, or without its pictures by paling the others.
    // `chosen` is the pane selected in the list of results, lit brighter.
    void mark(const QString& text, const QString& chosen = QString());
    // What a search for `text` finds, panes and terms in them, each as an
    // entry with its pane's name; the likeliest first: the titles that
    // start with it, the shorter before the longer, then those with it
    // further on, then those only a keyword finds.
    QList<Entry> found(const QString& text) const;
    // Gives the keyboard to the first pane by name whose title starts so.
    bool focusPane(const QString& title_start);
    // Blinks the chosen pane's light, then calls `done`.
    void blinkChosen(const std::function<void()>& done);

  signals:
    void chosen(const QString& name);
    // While customizing: whether the pane is to stay in the overview.
    void keptChanged(const QString& name, bool kept);

  protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    // The pane above (-1) or below (1) the one at `index` in `buttons`, going
    // round at the ends and past lines that have none there; itself if alone.
    int paneBeside(int index, int by) const;
    // The places in `buttons` of the panes in each line, from the left.
    QList<QList<int>> lines;
    struct Stripe
    {
        int top;
        int height;
    };
    QList<Stripe> stripes;
    struct Button
    {
        OverviewCell* button;
        QCheckBox* box;
        int group;
        QString name;
        QString title;
        QString keywords;
        QList<Term> terms;

        // Whether a search for `text` finds it or a term of its.
        bool matches(const QString& text) const;
    };
    QList<Button> buttons;

    QVariantMap looks;
    SpotlightShade* shade;
    int total_width = 0;
    int total_height = 0;
};
