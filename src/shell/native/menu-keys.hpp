// Tells when one of a menu's shortcuts is pressed while its program has the
// keyboard, through the compositor's "menu-keys" plugin.
//
// Usage in QML:
//   MenuKeys {
//       combinations: [["Control", "S"], ["Control", "Shift", "S"]]
//       onPressed: index => ...
//   }

#pragma once

#include <QObject>
#include <QTimer>
#include <QVariantList>

#include "compositor-socket.hpp"

class MenuKeys : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList combinations READ combinations WRITE setCombinations NOTIFY combinationsChanged)

  public:
    explicit MenuKeys(QObject* parent = nullptr);

    QVariantList combinations() const;
    void setCombinations(const QVariantList& wanted);

  signals:
    void combinationsChanged();
    void pressed(int index);

  private:
    void tell();

    CompositorSocket compositor;
    QVariantList wantedCombinations;
    // A program's menu arrives in several parts; the compositor is told once.
    QTimer tellSoon;
    bool warned = false;
};
