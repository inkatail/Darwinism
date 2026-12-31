// System Preferences > Notifications: the programs that send notifications in
// two lists, in Notification Center and not, and beside them the settings of
// Do Not Disturb or of the chosen program (docs/re/RE_SPEC_NotificationsPane.md).

#pragma once

#include <QList>
#include <QVariantMap>
#include <QWidget>

#include "notification-programs.hpp"

class Choices;
class QAbstractButton;
class QCheckBox;
class QComboBox;
class QFileSystemWatcher;
class QListWidget;
class QTime;
class QTimeEdit;

namespace notifications_pane
{
class ProgramList;
class StyleChooser;
} // namespace notifications_pane

class NotificationsPane : public QWidget
{
    Q_OBJECT

  public:
    NotificationsPane(Choices& choices, QWidget* parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    // Puts the program before the list's row `row`, which may be in the
    // other group.
    void moveProgram(const QString& id, int row);

  private:
    QString word(const char* key, const char* fallback) const;
    QVariant wish(const char* key, const QVariant& otherwise) const;
    void keep(const QString& key, const QVariant& value);
    // Changes one thing of the chosen program's.
    void choose(const char* key, const QVariant& value);
    NotificationWishes wishesOf(const QString& id) const;
    QString summaryOf(const NotificationWishes& wishes) const;
    // The programs in the user's order, then the others by name.
    QList<const NotificationProgram*> ordered(bool in_list) const;
    void keepOrder(const QStringList& ids);

    QWidget* buildQuietPage();
    QWidget* buildProgramPage();
    void fillList();
    void showChosen();
    void showQuiet();
    void showProgram(const NotificationProgram& program);
    void readAgain();

    Choices& choices;
    QVariantMap words;
    QVariantMap looks;
    QList<NotificationProgram> programs;
    // The chosen program; empty for Do Not Disturb.
    QString shown_id;
    // What the list was last filled with.
    QStringList filled;

    notifications_pane::ProgramList* list = nullptr;
    QComboBox* sorting = nullptr;
    QFileSystemWatcher* watcher = nullptr;

    QWidget* quiet_page = nullptr;
    QCheckBox* scheduled = nullptr;
    QTimeEdit* from = nullptr;
    QTimeEdit* to = nullptr;
    QCheckBox* mirroring = nullptr;

    QWidget* program_page = nullptr;
    QWidget* style_title = nullptr;
    notifications_pane::StyleChooser* style = nullptr;
    QCheckBox* lock_screen = nullptr;
    QCheckBox* preview = nullptr;
    QComboBox* preview_when = nullptr;
    QCheckBox* in_list = nullptr;
    QComboBox* most = nullptr;
    QCheckBox* badge = nullptr;
    QCheckBox* sound = nullptr;
};
