// Whole programs as the compositor's "program-rules" plugin sees and places
// them: which do not respond, and the desktops they are assigned to.

#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include "compositor-socket.hpp"

class ProgramRules : public QObject
{
    Q_OBJECT
    // The app IDs of programs that do not respond. Kept up to date while
    // `watching`; the first are known a few seconds after it starts.
    Q_PROPERTY(QStringList hung READ hung NOTIFY hungChanged)
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY watchingChanged)
    // App ID -> desktop, counted from 0, or -1 for every desktop, or
    // { output, desktop } for one of a screen.
    Q_PROPERTY(QVariantMap assigned READ assigned WRITE setAssigned NOTIFY assignedChanged)

  public:
    explicit ProgramRules(QObject* parent = nullptr);

    QStringList hung() const { return hungPrograms; }
    bool watching() const { return isWatching; }
    void setWatching(bool watching);
    QVariantMap assigned() const { return assignedPrograms; }
    void setAssigned(const QVariantMap& assigned);

  signals:
    void hungChanged();
    void watchingChanged();
    void assignedChanged();

  private:
    void ask();
    void sendAssigned();

    CompositorSocket compositor;
    QTimer nextQuestion;
    QStringList hungPrograms;
    bool isWatching = false;
    QVariantMap assignedPrograms;
    bool assignedSent = false;
};
