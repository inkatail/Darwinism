#pragma once

#include "Glyphs.h"

#include <QString>

#include <array>

// The sidebar picture for a computer's model code ("Macmini6,2"), as
// CoreTypes' Info.plist sorts them. One without a code, or with one that
// Mavericks does not know, is an ordinary Mac.
inline Glyph::Id computerGlyph(const QString &model)
{
    struct Rule { const char *start; Glyph::Id glyph; };
    // The first that fits counts, so the exceptions of a family come first.
    static constexpr std::array<Rule, 32> rules{{
        {"MacBook", Glyph::SbLaptop}, {"PowerBook", Glyph::SbLaptop}, {"Laptop", Glyph::SbLaptop},
        {"Macmini", Glyph::SbMacMini}, {"PowerMac10,", Glyph::SbMacMini},
        {"MacPro6,1", Glyph::SbMacProCylinder}, {"MacPro", Glyph::SbMacPro}, {"Tower", Glyph::SbMacPro},
        {"iMac", Glyph::SbComputer},
        {"PowerMac4,2", Glyph::SbComputer}, {"PowerMac4,4", Glyph::SbComputer}, {"PowerMac4,5", Glyph::SbComputer},
        {"PowerMac6,1", Glyph::SbComputer}, {"PowerMac6,3", Glyph::SbComputer}, {"PowerMac6,4", Glyph::SbComputer},
        {"PowerMac8,1", Glyph::SbComputer}, {"PowerMac8,2", Glyph::SbComputer}, {"PowerMac12,1", Glyph::SbComputer},
        {"PowerMac", Glyph::SbMacPro},
        {"RackMac", Glyph::SbXserve}, {"Xserve", Glyph::SbXserve},
        {"AirPort4", Glyph::SbAirportExpress}, {"AirPort5", Glyph::SbAirportExtreme},
        {"AirPort6", Glyph::SbTimeCapsule}, {"AirPort7,120", Glyph::SbAirportTower},
        {"AirPort", Glyph::SbAirportExtreme},
        {"TimeCapsule8,119", Glyph::SbAirportTower}, {"TimeCapsule", Glyph::SbTimeCapsule},
        {"Windows", Glyph::SbPc},
    }};
    for (const Rule &rule : rules)
        if (rule.start && model.startsWith(QLatin1String(rule.start)))
            return rule.glyph;
    return Glyph::SbComputer;
}
