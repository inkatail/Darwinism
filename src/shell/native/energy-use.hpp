// Which open applications have used much processor time lately, for the
// battery's menu. Counted while `watching`, for each application's own
// processes and all they started, over the last ten minutes at most.

#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include "compositor-socket.hpp"

class EnergyUse : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY watchingChanged)
    // Seconds of processor time within the last ten minutes that count as much.
    Q_PROPERTY(double threshold MEMBER threshold NOTIFY thresholdChanged)
    Q_PROPERTY(int intervalMs READ intervalMs WRITE setIntervalMs NOTIFY intervalMsChanged)
    // False until there are two counts to compare.
    Q_PROPERTY(bool known READ known NOTIFY changed)
    // Application IDs, the heaviest first, at most five.
    Q_PROPERTY(QStringList heavy READ heavy NOTIFY changed)

  public:
    // Processor seconds by application ID, at a moment in milliseconds.
    struct Count
    {
        qint64 moment = 0;
        QHash<QString, double> seconds;
    };

    explicit EnergyUse(QObject* parent = nullptr);

    bool watching() const { return timer.isActive(); }
    void setWatching(bool watching);
    int intervalMs() const { return timer.interval(); }
    void setIntervalMs(int interval);
    bool known() const { return isKnown; }
    QStringList heavy() const { return heavyApps; }

    static QStringList heaviest(const QList<Count>& counts, double threshold, int most);
    // {parent, seconds} of one /proc/PID/stat line; {-1, 0} if unreadable.
    static std::pair<int, double> readStat(const QByteArray& line, long ticksPerSecond);

  signals:
    void watchingChanged();
    void thresholdChanged();
    void intervalMsChanged();
    void changed();

  private:
    void count();
    void take(const QHash<QString, QList<int>>& pidsByApp);

    CompositorSocket compositor;
    QTimer timer;
    QList<Count> counts;
    double threshold = 60;
    bool isKnown = false;
    QStringList heavyApps;
};
