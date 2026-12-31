// Reading just enough of an ICC profile for the Displays pane's Color tab
// (docs/re/RE_SPEC_DisplaysPane.md §5 and the Profile.monitorPanel REA in
// /mnt/ziom2/re-workspace/displays-pane/color-rea-findings.md): whether the
// profile is a monitor profile in RGB, the description tag the original
// shows as the row's name (ColorSyncProfileCopyDescriptionString), and the
// 'mmod' make-and-model tag the filter checkbox matches against the
// display's EDID ids. Clean-room parsing of the ICC file format; nothing
// here comes from Apple code.

#pragma once

#include <QByteArray>
#include <QString>

// One installed profile, as the Color tab lists it.
struct IccProfile
{
    QString path;      // the file, as found
    QString name;      // the 'desc' (or 'mluc') description; the file's base name if unreadable
    bool monitor = false;  // header class 'mntr'
    bool rgb = false;      // header color space 'RGB '
    // The 'mmod' tag's make-and-model fields, big-endian u32s; 0 when the
    // tag is absent or short. A zero field is a wildcard in the filter match.
    bool has_mmod = false;
    unsigned vendor = 0;
    unsigned model = 0;
    unsigned serial = 0;
};

// Reads the profile at `path`; `ok` is false when the file is not a
// readable ICC profile (the caller skips those).
IccProfile read_icc_profile(const QString& path, bool* ok);
