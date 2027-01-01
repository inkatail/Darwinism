#pragma once

#include <QString>

#include <dirent.h>

// Goes through one folder. The folder itself says which of its items are
// folders and links, so nothing is asked about each file, which is what makes
// a walk through many of them slow.
class FolderReader {
public:
    enum Hidden { WithHidden, WithoutHidden };
    FolderReader(const QString &folder, Hidden hidden);
    ~FolderReader();
    FolderReader(const FolderReader &) = delete;
    FolderReader &operator=(const FolderReader &) = delete;

    bool next();
    const QString &name() const { return m_name; }
    QString path() const { return m_folder + m_name; }
    // Not links to folders.
    bool isFolder() const { return m_type == DT_DIR; }
    bool isLink() const { return m_type == DT_LNK; }
    // The size of a file, without following a link.
    qint64 size() const;

private:
    QString m_folder;
    DIR *m_dir = nullptr;
    const dirent *m_item = nullptr;
    QString m_name;
    unsigned char m_type = DT_UNKNOWN;
    bool m_hidden;
};
