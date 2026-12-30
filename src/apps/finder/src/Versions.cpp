#include "Versions.h"

#include "FileUtil.h"

#include <QFileInfo>
#include <QProcess>
#include <QSettings>

Versions &Versions::instance()
{
    static Versions *v = new Versions;
    return *v;
}

QString Versions::of(const QString &path)
{
    if (!FileUtil::isDesktopFile(path))
        return QString();
    const auto it = m_known.constFind(path);
    if (it != m_known.constEnd())
        return *it;
    const QString own = QSettings(path, QSettings::IniFormat).value(QStringLiteral("Desktop Entry/X-AppImage-Version")).toString();
    m_known.insert(path, own);
    ask(QFileInfo(path).absolutePath());
    return own;
}

// Prints a file and its package's version, with a tab between, for each program.
static const char kAsk[] = R"sh(
cd "$1" || exit
if command -v pacman >/dev/null; then
    LC_ALL=C pacman -Qo ./*.desktop 2>/dev/null | sed -nE 's/^(.*) is owned by [^ ]+ (.*)$/\1\t\2/p'
elif command -v rpm >/dev/null; then
    rpm -qf --qf '[%{FILENAMES}\t%{VERSION}\n]' ./*.desktop 2>/dev/null | grep '\.desktop' | sort -u
elif command -v dpkg-query >/dev/null; then
    dpkg-query -S "$PWD"/*.desktop 2>/dev/null | sed 's/: /\t/' | while IFS="$(printf '\t')" read -r package file; do
        printf '%s\t%s\n' "$file" "$(dpkg-query -W -f '${Version}' "${package%%,*}" 2>/dev/null)"
    done
fi
)sh";

void Versions::ask(const QString &dir)
{
    if (m_asked.contains(dir))
        return;
    m_asked.insert(dir);
    auto *p = new QProcess(this);
    connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
    connect(p, &QProcess::finished, this, [this, p, dir] {
        const QStringList lines = QString::fromUtf8(p->readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const int tab = line.indexOf(QLatin1Char('\t'));
            QString version = line.mid(tab + 1);
            version = version.mid(version.indexOf(QLatin1Char(':')) + 1); // the epoch
            const int release = version.lastIndexOf(QLatin1Char('-'));
            if (release > 0)
                version.truncate(release);
            const QString path = dir + QLatin1Char('/') + QFileInfo(line.left(tab)).fileName();
            if (tab > 0 && m_known.value(path).isEmpty())
                m_known.insert(path, version);
        }
        p->deleteLater();
        emit ready(dir);
    });
    p->start(QStringLiteral("sh"), {QStringLiteral("-c"), QString::fromLatin1(kAsk), QStringLiteral("sh"), dir});
}
