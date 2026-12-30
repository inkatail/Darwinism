#include "TagActions.h"

#include "Alert.h"
#include "FileUtil.h"
#include "Panels.h"
#include "Sidebar.h"

#include <QApplication>
#include <QDir>
#include <QMenu>
#include <QPainter>
#include <QPointer>
#include <QThreadPool>

namespace {
QString tr(const char *text)
{
    return QApplication::translate("Finder", text);
}

void tagsChanged()
{
    Sidebar::refreshAll();
    PrefsNotifier::instance().notify();
}

// Gives the files another tag instead of `from`, or none.
void retag(const QStringList &files, const QString &from, const QString &to)
{
    for (const QString &file : files) {
        QStringList tags;
        for (const QString &tag : FileUtil::tags(file)) {
            const QString now = tag.compare(from, Qt::CaseInsensitive) == 0 ? to : tag;
            if (!now.isEmpty() && !tags.contains(now, Qt::CaseInsensitive))
                tags << now;
        }
        FileUtil::setTags(file, tags);
    }
    QMetaObject::invokeMethod(qApp, [] { PrefsNotifier::instance().notify(); }, Qt::QueuedConnection);
}
}

namespace TagActions {
int colourOf(const QString &tag)
{
    for (const FileUtil::TagDef &d : FileUtil::tagDefs())
        if (d.name == tag)
            return d.colour;
    return 0;
}

void drawWell(QPainter &p, const QPointF &centre, qreal radius, int colour)
{
    struct Look {
        QRgb fill, edge;
    };
    static const Look looks[] = {{0x00000000, 0xffaeaeae}, {0xfffa8a8c, 0xffd57273}, {0xfffcc551, 0xfffa9f3d}, {0xfffeed4c, 0xffe7d243},
                                 {0xffc2ec49, 0xffa9ce46}, {0xff9ad4fc, 0xff76a8ce}, {0xffe8b7fc, 0xffd580fa}, {0xffc8c8c8, 0xffa6a6a6}};
    const Look &look = looks[qBound(0, colour, 7)];
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor::fromRgba(look.edge), 1));
    p.setBrush(QColor::fromRgba(look.fill));
    p.drawEllipse(centre, radius, radius);
    p.restore();
}

bool rename(QWidget *parent, const QString &from, const QString &to)
{
    for (const FileUtil::TagDef &d : FileUtil::tagDefs())
        if (d.name != from && d.name.compare(to, Qt::CaseInsensitive) == 0) {
            Alerts::warning(parent, tr("The operation can’t be completed because a tag with the name “%1” already exists.").arg(to));
            return false;
        }
    FileUtil::renameTag(from, to);
    tagsChanged();
    QThreadPool::globalInstance()->start([from, to] { retag(FileUtil::filesTagged(QDir::homePath(), from), from, to); });
    return true;
}

void askToDelete(QWidget *parent, const QString &tag)
{
    // The question says how many items have the tag, so they are found first.
    QPointer<QWidget> asker(parent);
    QThreadPool::globalInstance()->start([asker, tag] {
        const QStringList files = FileUtil::filesTagged(QDir::homePath(), tag);
        QMetaObject::invokeMethod(qApp, [asker, tag, files] {
            if (!asker)
                return;
            const QString question =
                files.isEmpty()     ? tr("Do you want to delete tag “%1”?").arg(tag)
                : files.size() == 1 ? tr("Do you want to delete tag “%1” and remove it from 1 item?").arg(tag)
                                    : tr("Do you want to delete tag “%1” and remove it from %2 items?").arg(tag).arg(files.size());
            if (!Alerts::confirm(asker, question, tr("You can’t undo this action."), tr("Delete Tag")))
                return;
            FileUtil::removeTag(tag);
            tagsChanged();
            QThreadPool::globalInstance()->start([files, tag] { retag(files, tag, QString()); });
        }, Qt::QueuedConnection);
    });
}

void setColour(const QString &tag, int colour)
{
    QVector<FileUtil::TagDef> defs = FileUtil::tagDefs();
    for (FileUtil::TagDef &d : defs)
        if (d.name == tag) {
            d.colour = colour;
            d.color = FileUtil::tagPaletteColor(colour);
        }
    const QStringList favorites = FileUtil::favoriteTags();
    FileUtil::setTagDefs(defs);
    FileUtil::setFavoriteTags(favorites);
    tagsChanged();
}

void addColours(QMenu *menu, const QString &tag)
{
    const int now = colourOf(tag);
    const qreal ratio = menu->devicePixelRatioF();
    for (int i = 0; i <= 7; ++i) {
        // The pictures are 17 points in the original.
        QPixmap dot(QSize(17, 17) * ratio);
        dot.setDevicePixelRatio(ratio);
        dot.fill(Qt::transparent);
        QPainter p(&dot);
        drawWell(p, QPointF(8.5, 8.5), 5.5, i);
        p.end();
        QAction *a = menu->addAction(QIcon(dot), i == 0 ? tr("No Color") : tr(FileUtil::tagPaletteName(i).toUtf8().constData()));
        a->setCheckable(true);
        a->setChecked(i == now);
        QObject::connect(a, &QAction::triggered, menu, [tag, i] { setColour(tag, i); });
    }
}
}
