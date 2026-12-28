// How long the settings window takes from one page to the next, from the
// theme's [animation.settings_page].

#pragma once

#include <QEasingCurve>
#include <QVariantMap>

struct PageTiming
{
    int resize_ms;
    int fade_ms;
};

// For a page this many points higher or lower than the one before it.
PageTiming page_timing(const QVariantMap& motion, int height_change);

QEasingCurve page_curve(const QVariantMap& motion);
