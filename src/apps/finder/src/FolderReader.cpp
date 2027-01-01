#include "FolderReader.h"

#include <QFile>

#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>

FolderReader::FolderReader(const QString &folder, Hidden hidden)
    : m_folder(folder.endsWith(QLatin1Char('/')) ? folder : folder + QLatin1Char('/'))
    , m_dir(opendir(QFile::encodeName(folder).constData()))
    , m_hidden(hidden == WithHidden)
{
}

FolderReader::~FolderReader()
{
    if (m_dir)
        closedir(m_dir);
}

bool FolderReader::next()
{
    while (m_dir && (m_item = readdir(m_dir))) {
        const char *name = m_item->d_name;
        if (name[0] == '.' && (!m_hidden || !strcmp(name, ".") || !strcmp(name, "..")))
            continue;
        m_name = QFile::decodeName(name);
        m_type = m_item->d_type;
        if (m_type == DT_UNKNOWN) { // some file systems do not say
            struct stat about;
            if (fstatat(dirfd(m_dir), name, &about, AT_SYMLINK_NOFOLLOW) == 0)
                m_type = IFTODT(about.st_mode);
        }
        return true;
    }
    return false;
}

qint64 FolderReader::size() const
{
    struct stat about;
    return m_item && fstatat(dirfd(m_dir), m_item->d_name, &about, AT_SYMLINK_NOFOLLOW) == 0 ? about.st_size : 0;
}
