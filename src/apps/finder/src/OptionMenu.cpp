#include "OptionMenu.h"

#include <QAction>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QPointer>

static const char kAlternate[] = "finderOptionAlternate";
static const char kWhen[] = "finderOption";

namespace {
class Follower : public QObject {
    using Pair = QPair<QPointer<QAction>, QPointer<QAction>>;

public:
    explicit Follower(QMenu *menu)
        : QObject(menu)
        , m_menu(menu)
    {
        for (QAction *a : menu->actions()) {
            QAction *other = OptionMenu::alternateOf(a);
            if (other) {
                const QList<QAction *> all = menu->actions();
                menu->insertAction(all.value(all.indexOf(a) + 1), other);
                m_pairs.append(Pair{a, other});
            } else if (OptionMenu::whenOf(a) == OptionMenu::When::With) {
                m_pairs.append(Pair{nullptr, a});
            } else if (OptionMenu::whenOf(a) == OptionMenu::When::Without) {
                m_pairs.append(Pair{a, nullptr});
            }
        }
        menu->installEventFilter(this);
        show(QGuiApplication::queryKeyboardModifiers() & Qt::AltModifier);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (o != m_menu)
            return false;
        if (e->type() == QEvent::KeyPress || e->type() == QEvent::KeyRelease) {
            if (static_cast<QKeyEvent *>(e)->key() != Qt::Key_Alt)
                return false;
            show(e->type() == QEvent::KeyPress);
            return true;
        }
        if (e->type() == QEvent::Show)
            show(QGuiApplication::queryKeyboardModifiers() & Qt::AltModifier);
        return false;
    }

private:
    void show(bool option)
    {
        for (const auto &pair : m_pairs) {
            if (pair.first)
                pair.first->setVisible(!option);
            if (pair.second)
                pair.second->setVisible(option);
        }
    }

    QMenu *m_menu;
    QList<Pair> m_pairs;
};
}

namespace OptionMenu {
void setAlternate(QAction *action, QAction *alternate)
{
    action->setProperty(kAlternate, QVariant::fromValue<QObject *>(alternate));
}

QAction *alternateOf(const QAction *action)
{
    return qobject_cast<QAction *>(action->property(kAlternate).value<QObject *>());
}

void setWhen(QAction *action, When when)
{
    action->setProperty(kWhen, int(when));
}

When whenOf(const QAction *action)
{
    return When(action->property(kWhen).toInt());
}

void follow(QMenu *menu)
{
    new Follower(menu);
}
}
