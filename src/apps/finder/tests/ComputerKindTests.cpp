// Which picture a computer's model code gets, by CoreTypes' Info.plist.
#include "ComputerKind.h"

#include <cstdio>

int main()
{
    const struct { const char *model; Glyph::Id glyph; } cases[] = {
        {"", Glyph::SbComputer},
        {"Mac14,2", Glyph::SbComputer},
        {"MacSamba", Glyph::SbComputer},
        {"iMac13,2", Glyph::SbComputer},
        {"MacBookPro10,1", Glyph::SbLaptop},
        {"MacBookAir6,2", Glyph::SbLaptop},
        {"PowerBook6,3", Glyph::SbLaptop},
        {"Macmini6,2", Glyph::SbMacMini},
        {"PowerMac10,1", Glyph::SbMacMini},
        {"MacPro5,1", Glyph::SbMacPro},
        {"MacPro6,1", Glyph::SbMacProCylinder},
        {"PowerMac11,2", Glyph::SbMacPro},
        {"PowerMac3,6", Glyph::SbMacPro},
        {"PowerMac4,4", Glyph::SbComputer},
        {"PowerMac12,1", Glyph::SbComputer},
        {"RackMac3,1", Glyph::SbXserve},
        {"Xserve3,1", Glyph::SbXserve},
        {"AirPort4,107", Glyph::SbAirportExpress},
        {"AirPort5,117", Glyph::SbAirportExtreme},
        {"AirPort7,120", Glyph::SbAirportTower},
        {"AirPort6,106", Glyph::SbTimeCapsule},
        {"TimeCapsule6,116", Glyph::SbTimeCapsule},
        {"TimeCapsule8,119", Glyph::SbAirportTower},
        {"Windows7", Glyph::SbPc},
    };
    int failures = 0;
    for (const auto &one : cases) {
        const Glyph::Id got = computerGlyph(QString::fromLatin1(one.model));
        if (got != one.glyph) {
            std::fprintf(stderr, "%s: %d, not %d\n", one.model, int(got), int(one.glyph));
            ++failures;
        }
    }
    return failures ? 1 : 0;
}
