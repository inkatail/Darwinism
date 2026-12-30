// The Spotlight pane: the kinds of results, their order, and the folders
// left out. Kept in the user's [search] table as `hidden`, `order` and
// `exclude`.

#pragma once

#include <QWidget>

class Choices;
class QListWidget;

class SpotlightPane : public QWidget
{
    Q_OBJECT

  public:
    SpotlightPane(Choices& choices, QWidget* parent = nullptr);

  private:
    void saveCategories();
    void saveExcludes();

    Choices& choices;
    // One item for each kind of result; its id is the item's Qt::UserRole.
    QListWidget* category_list = nullptr;
    QListWidget* exclude_list = nullptr;
};
