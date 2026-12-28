// The list under the search field of the panes a search finds, as System
// Preferences' mSearchResultWindow: it never takes the keyboard, which stays
// in the field, so the window moves its selection for it. Sizes and colours
// are the theme's [settings.search_results].

#pragma once

#include <QList>
#include <QString>
#include <QVariantMap>
#include <QWidget>

class QListWidget;

class SearchResults : public QWidget
{
    Q_OBJECT

  public:
    struct Row
    {
        QString name;
        QString title;
    };

    // `shadow` is the theme's [menu] shadow.
    SearchResults(const QVariantMap& looks, const QVariantMap& shadow, QWidget* parent);

    // Fills the list, with nothing selected.
    void setRows(const QList<Row>& rows);
    // Under `field`, at least as wide.
    void showUnder(const QWidget* field);

    void select(int row);
    void selectNext();
    void selectPrevious();
    // The selected pane's name; empty if none is.
    QString selected() const;

  signals:
    void selectionMoved(const QString& name);
    void picked(const QString& name);

  private:
    int widest_title = 0;
    int row_height;
    int extra_width;
    int screen_margin;
    QMargins shadow_room;
    QListWidget* list;
};
