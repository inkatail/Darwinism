// The keyboard's layouts as the compositor has them, and the one in use.
// Asked again whenever `refresh` is called and every two seconds while there
// is more than one, as the compositor doesn't announce a change made by key.

#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include "compositor-socket.hpp"

class KeyboardLayouts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList names READ names NOTIFY changed)
    // The layouts as XKB names them, such as "pl" for "Polish" and
    // "pl(dvorak)" for "Polish (Dvorak)"; "" where unknown.
    Q_PROPERTY(QStringList codes READ codes NOTIFY changed)
    Q_PROPERTY(int current READ current NOTIFY changed)

  public:
    explicit KeyboardLayouts(QObject* parent = nullptr);

    QStringList names() const { return layoutNames; }
    QStringList codes() const;
    int current() const { return currentIndex; }
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void choose(int index);

    // {name: code} from the text of xkeyboard-config's evdev.lst.
    static QHash<QString, QString> codesFrom(const QString& list);

  signals:
    void changed();

  private:
    CompositorSocket compositor;
    QTimer again;
    QStringList layoutNames;
    QHash<QString, QString> codeByName;
    int currentIndex = 0;
};
