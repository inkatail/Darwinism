// What this machine is made of, as short lines a person can read: its
// processor, memory, graphics, model, the disk it started from, and the
// system that runs on it.
//
// Hardware and system facts are read from files any user may read (/proc,
// /sys, udev's notes, /etc/os-release); nothing needs root or starts a program.
// The copyright year alone comes from the current date.
// A fact that cannot be found out is an empty text, and the window then
// leaves its row out.

#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QVariantMap>

#include <atomic>
#include <memory>

#include "storage_scanner.hpp"

class Machine : public QObject
{
    Q_OBJECT

  public:
    // One fact by its name: "processor", "memory", "graphics", "computer",
    // "startup_disk", "serial_number", "software", "os_name", "os_version",
    // "kernel", "host_name", "copyright_year". Empty for an unknown name or a fact
    // that was not found.
    Q_INVOKABLE QString fact(const QString& name) const;
    Q_INVOKABLE QVariantMap storageStats() const;
    Q_INVOKABLE QVariantMap memoryStats() const;

    // SPInfoDiskProfiler's verified flow, mapped to Linux: the category
    // sizes come from a background scan of the startup volume (10.9.5 asks
    // Spotlight on a dispatch queue; startProfiler: shows the spinner until
    // DiskScanCompleted). Runs once; storageScanFinished carries the five
    // category byte counts (music_bytes, movies_bytes, photos_bytes,
    // apps_bytes, backups_bytes) of each volume, one after the other as
    // _scanLock makes them.
    Q_INVOKABLE void startStorageScan(const QStringList& volumes);

    // What the last finished scan of the volume found, or an empty map. As
    // with Spotlight's index, a window can show sizes before its own scan ends.
    Q_INVOKABLE QVariantMap rememberedStorage(const QString& volume) const;

  signals:
    void storageScanFinished(const QString& volume, const QVariantMap& categories);

  private:
    QFutureWatcher<StorageCategories> m_storageWatcher;
    std::shared_ptr<std::atomic<bool>> m_scanCancel;
    bool m_scanStarted = false;
    QStringList m_volumesToScan;

    void scanNextVolume();
    static QVariantList disks();

    QString processor() const;
    QString memory() const;
    QString graphics() const;
    QString computer() const;
    QString startupDisk() const;
    QString serialNumber() const;
    QString software() const;
    QString osName() const;
    QString osVersion() const;
    QString kernel() const;
    QString hostName() const;
};
