#include "icc-profile.hpp"

#include <QFile>
#include <QFileInfo>

#include <cstring>

namespace {

unsigned be32(const char* at)
{
    return (static_cast<unsigned char>(at[0]) << 24) | (static_cast<unsigned char>(at[1]) << 16) |
           (static_cast<unsigned char>(at[2]) << 8) | static_cast<unsigned char>(at[3]);
}

// The 'desc' tag (ICC v2): type 'desc', reserved, ASCII count, then the
// string. Returns empty when the tag is not a 'desc'.
QString desc_text(const char* data, unsigned size)
{
    if (size < 12 || memcmp(data, "desc", 4) != 0)
    {
        return QString();
    }
    const unsigned count = be32(data + 8);
    if (count == 0 || 12 + count > size)
    {
        return QString();
    }
    return QString::fromLatin1(data + 12, count - 1);
}

// The 'mluc' tag (ICC v4): type 'mluc', reserved, record count, record
// size, then records of language(2) country(2) length(4) offset(4) with
// UTF-16BE text. The first record's text is the description.
QString mluc_text(const char* data, unsigned size)
{
    if (size < 16 || memcmp(data, "mluc", 4) != 0)
    {
        return QString();
    }
    const unsigned count = be32(data + 8);
    const unsigned record = be32(data + 12);
    if (count == 0 || record < 12 || 16 + record > size)
    {
        return QString();
    }
    const unsigned length = be32(data + 16 + 4);
    const unsigned offset = be32(data + 16 + 8);
    if (length == 0 || offset + length > size || length % 2 != 0)
    {
        return QString();
    }
    QString text;
    for (unsigned i = 0; i < length; i += 2)
    {
        text += QChar(static_cast<ushort>((static_cast<unsigned char>(data[offset + i]) << 8) |
                                          static_cast<unsigned char>(data[offset + i + 1])));
    }
    return text;
}

} // namespace

IccProfile read_icc_profile(const QString& path, bool* ok)
{
    IccProfile profile;
    profile.path = path;
    *ok = false;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        return profile;
    }
    const QByteArray bytes = file.readAll();
    // Header: size(4) … class sig at 12, color space at 16; tag table at 128.
    if (bytes.size() < 132)
    {
        return profile;
    }
    const char* data = bytes.constData();
    const unsigned declared = be32(data);
    if (declared > static_cast<unsigned>(bytes.size()) || declared < 132)
    {
        return profile;
    }
    profile.monitor = memcmp(data + 12, "mntr", 4) == 0;
    profile.rgb = memcmp(data + 16, "RGB ", 4) == 0;

    const unsigned tags = be32(data + 128);
    if (tags > 256 || 132 + tags * 12 > static_cast<unsigned>(bytes.size()))
    {
        return profile;
    }
    for (unsigned i = 0; i < tags; i++)
    {
        const char* entry = data + 132 + i * 12;
        const unsigned offset = be32(entry + 4);
        const unsigned size = be32(entry + 8);
        if (offset + size > static_cast<unsigned>(bytes.size()))
        {
            continue;
        }
        const char* tag = data + offset;
        if (memcmp(entry, "desc", 4) == 0 && profile.name.isEmpty())
        {
            profile.name = desc_text(tag, size);
            if (profile.name.isEmpty())
            {
                profile.name = mluc_text(tag, size);
            }
        }
        else if (memcmp(entry, "mluc", 4) == 0 && profile.name.isEmpty())
        {
            profile.name = mluc_text(tag, size);
        }
        else if (memcmp(entry, "mmod", 4) == 0 && size >= 0x28)
        {
            // ColorSyncMakeAndModel after the type signature and reserved
            // word: vendor, model, serial, manufacture date as BE u32s. The
            // original accepts the tag only at its full 0x28 length.
            profile.has_mmod = true;
            profile.vendor = be32(tag + 8);
            profile.model = be32(tag + 12);
            profile.serial = be32(tag + 16);
        }
    }
    if (profile.name.isEmpty())
    {
        profile.name = QFileInfo(path).completeBaseName();
    }
    *ok = true;
    return profile;
}
