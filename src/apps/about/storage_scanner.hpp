// The Storage page's per-category byte counts, mapped from OS X 10.9.5's
// Spotlight scan onto a plain Linux filesystem walk.
//
// 10.9.5's System Information gets the five category sizes from
// SPInfoDiskProfiler executeQuery:, which asks Spotlight for the volume's
// accumulated category sizes (kMDStoreAccumulatedSizes) and asks CarbonCore
// for the recoverable local-snapshot space (CSDiskSpaceGetRecoveryEstimate,
// the mtmd daemon). The per-file UTI classification inside mds is not
// statically resolvable, so the Linux mapping below is [INFERRED] from the
// standard UTI families; see docs/re/RE_SPEC_SystemInformation_About.md.
//
// The walk stays strictly on the filesystem the root path lives on (same
// st_dev), which skips /proc, /sys, /dev, /run and every other mount
// without a hardcoded list. Sizes are st_size (logical bytes), matching
// what Spotlight accumulates. "Other" is not counted here: the verified
// 10.9.5 formula computes it as used − sum(categories), which the QML does.

#pragma once

#include <atomic>

struct StorageCategories
{
    unsigned long long music = 0;
    unsigned long long movies = 0;
    unsigned long long photos = 0;
    unsigned long long apps = 0;
    unsigned long long backups = 0;
};

// Walks the tree at root_path and returns the five category byte counts.
// Only entries on the same st_dev as root_path itself are counted; symlinks
// are neither followed nor counted; unreadable entries are skipped. When
// cancel is non-null and becomes true, the walk stops early and returns
// what it has counted so far. Apps counts *.app bundles, AppImage files,
// and whole self-contained application directories: the children of a
// Flatpak ".../flatpak/app" directory and of the /opt under the root.
StorageCategories scan_storage_tree(const char* root_path, const std::atomic<bool>* cancel = nullptr);
