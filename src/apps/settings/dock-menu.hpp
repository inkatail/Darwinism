// A program's own menu in the Dock, as applicationDockMenu: gives on a Mac:
// a QMenu's entries, over the session bus. It is announced as the "quicklist"
// of com.canonical.Unity.LauncherEntry and served as com.canonical.dbusmenu,
// so other docks that know these show it too. Submenus are not passed on.

#pragma once

#include <QDBusArgument>
#include <QDBusVariant>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

class QAction;
class QMenu;

// An item of com.canonical.dbusmenu's layout, (ia{sv}av).
struct DockMenuItem
{
    int id = 0;
    QVariantMap properties;
    QList<QDBusVariant> children;
};
Q_DECLARE_METATYPE(DockMenuItem)
QDBusArgument& operator<<(QDBusArgument& argument, const DockMenuItem& item);
const QDBusArgument& operator>>(const QDBusArgument& argument, DockMenuItem& item);

class DockMenu : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "com.canonical.dbusmenu")
    Q_PROPERTY(uint Version READ version CONSTANT SCRIPTABLE true)
    Q_PROPERTY(QString Status READ status CONSTANT SCRIPTABLE true)

  public:
    // `desktop_entry` without ".desktop". Every entry of the menu brings the
    // program to the front (the item property "x-darwinism-raises").
    DockMenu(const QString& desktop_entry, QMenu* menu, QObject* parent);

    // Tells the Dock where the menu is; again for a Dock started later.
    void announce();

    uint version() const { return 3; }
    QString status() const { return QStringLiteral("normal"); }

  public slots:
    Q_SCRIPTABLE uint GetLayout(int parent_id, int depth, const QStringList& names, DockMenuItem& layout);
    Q_SCRIPTABLE void Event(int id, const QString& event, const QDBusVariant& data, uint time);
    Q_SCRIPTABLE bool AboutToShow(int id);

  signals:
    Q_SCRIPTABLE void LayoutUpdated(uint revision, int parent_id);

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

  private:
    QVariantMap propertiesOf(const QAction* action) const;

    QString desktop_entry;
    QMenu* menu;
    uint revision = 1;
    // Several changes at once are told as one.
    QTimer changed;
};
