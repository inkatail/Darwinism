#include "energy-use.hpp"

#include <algorithm>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>

#include <unistd.h>

namespace
{
const qint64 WINDOW_MS = 10 * 60 * 1000;
const int MOST_APPS = 5;
} // namespace

EnergyUse::EnergyUse(QObject* parent) : QObject(parent)
{
    timer.setInterval(60 * 1000);
    connect(&timer, &QTimer::timeout, this, &EnergyUse::count);
    connect(&compositor, &CompositorSocket::connected, this, [this] {
        if (watching())
        {
            count();
        }
    });
}

void EnergyUse::setWatching(bool watch)
{
    if (watch == watching())
    {
        return;
    }
    if (watch)
    {
        timer.start();
        count();
    }
    else
    {
        timer.stop();
        counts.clear();
        isKnown = false;
        heavyApps.clear();
        emit changed();
    }
    emit watchingChanged();
}

void EnergyUse::setIntervalMs(int interval)
{
    if (interval > 0 && interval != timer.interval())
    {
        timer.setInterval(interval);
        emit intervalMsChanged();
    }
}

std::pair<int, double> EnergyUse::readStat(const QByteArray& line, long ticksPerSecond)
{
    // The name, in brackets, may hold spaces and brackets itself.
    const int end = line.lastIndexOf(')');
    const QList<QByteArray> fields = line.mid(end + 2).split(' ');
    if (end < 0 || fields.size() < 15 || ticksPerSecond <= 0)
    {
        return {-1, 0};
    }
    // Its own time and that of the children it has waited for, so that a
    // process's time isn't lost as it ends.
    double ticks = 0;
    for (int field = 11; field <= 14; ++field)
    {
        ticks += fields[field].toDouble();
    }
    return {fields[1].toInt(), ticks / double(ticksPerSecond)};
}

QStringList EnergyUse::heaviest(const QList<Count>& counts, double threshold, int most)
{
    if (counts.size() < 2)
    {
        return {};
    }
    const Count& last = counts.last();
    QList<std::pair<double, QString>> used;
    for (auto app = last.seconds.begin(); app != last.seconds.end(); ++app)
    {
        // From the first count that has it, so what it used before isn't counted.
        const auto first = std::find_if(counts.begin(), counts.end(),
                                        [&](const Count& count) { return count.seconds.contains(app.key()); });
        const double seconds = app.value() - first->seconds.value(app.key());
        if (seconds > threshold)
        {
            used.append({seconds, app.key()});
        }
    }
    std::sort(used.begin(), used.end(), [](const auto& one, const auto& other) {
        return one.first != other.first ? one.first > other.first : one.second < other.second;
    });
    QStringList names;
    for (const auto& [seconds, name] : used.mid(0, most))
    {
        names.append(name);
    }
    return names;
}

void EnergyUse::count()
{
    if (!compositor.isConnected())
    {
        if (!compositor.isConnecting())
        {
            compositor.open();
        }
        return;
    }
    compositor.request(QStringLiteral("window-rules/list-views"), {}, [this](const QJsonObject& answer) {
        if (!watching())
        {
            return;
        }
        QHash<QString, QList<int>> pids;
        const QJsonArray views = answer.value(QStringLiteral("list")).toArray();
        for (const QJsonValue& value : views)
        {
            const QJsonObject view = value.toObject();
            const QString app = view.value(QStringLiteral("app-id")).toString();
            const int pid = view.value(QStringLiteral("pid")).toInt(-1);
            if (view.value(QStringLiteral("role")).toString() == QLatin1String("toplevel") && !app.isEmpty() &&
                pid > 1 && !pids[app].contains(pid))
            {
                pids[app].append(pid);
            }
        }
        take(pids);
    });
}

void EnergyUse::take(const QHash<QString, QList<int>>& pidsByApp)
{
    const long ticksPerSecond = ::sysconf(_SC_CLK_TCK);
    QHash<int, double> seconds;
    QHash<int, QList<int>> children;
    const QStringList entries = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& entry : entries)
    {
        bool isPid = false;
        const int pid = entry.toInt(&isPid);
        QFile file(QStringLiteral("/proc/%1/stat").arg(entry));
        if (!isPid || !file.open(QIODevice::ReadOnly))
        {
            continue;
        }
        const auto [parent, used] = readStat(file.readAll(), ticksPerSecond);
        if (parent >= 0)
        {
            seconds.insert(pid, used);
            children[parent].append(pid);
        }
    }

    Count now;
    now.moment = QDateTime::currentMSecsSinceEpoch();
    for (auto app = pidsByApp.begin(); app != pidsByApp.end(); ++app)
    {
        // A program started by another one counts as that one's as well, unless
        // it has windows of its own.
        QList<int> waiting = app.value();
        QList<int> seen;
        double sum = 0;
        while (!waiting.isEmpty())
        {
            const int pid = waiting.takeLast();
            if (seen.contains(pid))
            {
                continue;
            }
            seen.append(pid);
            sum += seconds.value(pid);
            for (const int child : children.value(pid))
            {
                const bool isOther = std::any_of(pidsByApp.begin(), pidsByApp.end(), [&](const QList<int>& others) {
                    return &others != &app.value() && others.contains(child);
                });
                if (!isOther)
                {
                    waiting.append(child);
                }
            }
        }
        now.seconds.insert(app.key(), sum);
    }
    counts.append(now);
    while (counts.size() > 2 && now.moment - counts.first().moment > WINDOW_MS)
    {
        counts.removeFirst();
    }
    isKnown = counts.size() > 1;
    heavyApps = heaviest(counts, threshold, MOST_APPS);
    emit changed();
}
