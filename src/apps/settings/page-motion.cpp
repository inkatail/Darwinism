#include "page-motion.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

PageTiming page_timing(const QVariantMap& motion, int height_change)
{
    const int points = std::abs(height_change);
    if (motion.contains(QStringLiteral("growth_ms")))
    {
        // PreferencePanes.framework's own timing, which grows with the
        // logarithm of the change; the resize and the fade are one motion.
        const auto number = [&motion](const char* key, double otherwise) {
            return motion.value(QLatin1String(key), otherwise).toDouble();
        };
        const double grown_ms =
            std::trunc(number("growth_ms", 0) * std::log(points * number("growth_per_point", 1) + 1));
        const int ms = qRound(std::max(grown_ms, number("shortest_ms", 0)) * number("factor", 1));
        return {points == 0 ? 0 : ms, ms};
    }

    // duration_ms for a change of 150 points, a larger one taking longer in
    // proportion; the fade along with it, but never quicker than half the
    // time for 150 points.
    const int points_per_duration = 150;
    const int duration_ms = motion.value(QStringLiteral("duration_ms"), 200).toInt();
    const int resize_ms = points * duration_ms / points_per_duration;
    return {resize_ms, std::max(duration_ms / 2, resize_ms)};
}

QEasingCurve page_curve(const QVariantMap& motion)
{
    const bool sine = motion.value(QStringLiteral("curve")).toString() == QLatin1String("sine");
    return sine ? QEasingCurve::InOutSine : QEasingCurve::InOutQuad;
}
