
#pragma once

#include <QString>
#include <QVariant>
#include <QVariantMap>

#include "choices.hpp"

namespace classic_desktop
{
inline const QString table = QStringLiteral("classic");

inline bool installed(const Choices&)
{
    return true;
}

inline QVariant setting(const Choices& choices, const QString& key, const QVariant& fallback)
{
    const QVariant own = choices.current(table, key);
    if (own.isValid())
        return own;
    const QVariantMap old = choices.current(QStringLiteral("extensions"), QStringLiteral("classic-desktop")).toMap();
    return old.value(key, fallback);
}

inline void set(Choices& choices, const QString& key, const QVariant& value)
{
    choices.set(table, key, value);
}
}
