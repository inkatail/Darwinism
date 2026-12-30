#include "Services.h"

#include "Alert.h"
#include "Convert.h"
#include "FilePanel.h"
#include "FileUtil.h"
#include "Theme.h"

#include <QApplication>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMimeDatabase>
#include <QProcess>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <functional>

namespace {
QString tr(const char *text)
{
    return QApplication::translate("Finder", text);
}

bool allAre(const QStringList &paths, const char *kind)
{
    static const QMimeDatabase types;
    for (const QString &path : paths)
        if (!QFileInfo(path).isFile() || !types.mimeTypeForFile(path).name().startsWith(QLatin1String(kind)))
            return false;
    return !paths.isEmpty();
}

// The Encode Media action asks for a setting before it starts.
void encode(QWidget *window, const QString &title, const QStringList &paths)
{
    QList<Convert::Target> targets;
    for (const Convert::Target &target : Convert::targetsFor(paths))
        if (target.missing.isEmpty())
            targets << target;
    if (targets.isEmpty()) {
        Alerts::warning(window, tr("These files can’t be encoded."), tr("Encoding needs ffmpeg."));
        return;
    }
    MacDialog dialog(window);
    dialog.setWindowTitle(title);
    dialog.setLightsEnabled(false, false, false);
    auto *column = new QVBoxLayout(dialog.body());
    column->setContentsMargins(20, 16, 20, 16);
    column->setSpacing(18);
    auto *row = new QHBoxLayout;
    auto *label = new QLabel(tr("Setting:"), dialog.body());
    label->setFont(Theme::font(13));
    label->setStyleSheet(Alerts::textStyle());
    auto *setting = new AquaPopup(dialog.body());
    QVector<AquaPopup::Item> items;
    for (const Convert::Target &target : targets)
        items.append({QIcon(), target.label, target.id, false});
    setting->setItems(items, 0);
    setting->setMinimumWidth(240);
    row->addWidget(label);
    row->addWidget(setting, 1);
    column->addLayout(row);
    auto *buttons = new QHBoxLayout;
    auto *cancel = new AquaButton(tr("Cancel"), dialog.body());
    auto *go = new AquaButton(tr("Continue"), dialog.body());
    go->setDefault(true);
    buttons->addStretch(1);
    buttons->addWidget(cancel);
    buttons->addWidget(go);
    column->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(go, &QPushButton::clicked, &dialog, &QDialog::accept);
    if (dialog.exec() == QDialog::Accepted)
        Convert::run(window, paths, targets.value(setting->current()));
}

struct Service {
    QString kind, name;
    std::function<void()> run;
};

QList<Service> servicesFor(QWidget *window, const QStringList &paths)
{
    QList<Service> out;
    if (allAre(paths, "image/"))
        out << Service{tr("Pictures"), tr("Set Desktop Picture"), [window, paths] {
                           if (!FileUtil::setDesktopPicture(paths.first()))
                               Alerts::warning(window, tr("The desktop picture couldn’t be changed."));
                       }};
    for (const bool video : {false, true}) {
        if (!allAre(paths, video ? "video/" : "audio/"))
            continue;
        const QString name = video ? tr("Encode Selected Video Files") : tr("Encode Selected Audio Files");
        out << Service{video ? tr("Movies") : tr("Music"), name, [window, name, paths] { encode(window, name, paths); }};
    }
    return out;
}
}

namespace Services {
void fillMenu(QMenu *menu, QWidget *window, const QStringList &paths)
{
    QString kind;
    const QList<Service> services = servicesFor(window, paths);
    for (const Service &service : services) {
        if (service.kind != kind) {
            if (!kind.isEmpty())
                menu->addSeparator();
            kind = service.kind;
            menu->addAction(kind)->setEnabled(false);
        }
        QObject::connect(menu->addAction(service.name), &QAction::triggered, window, service.run);
    }
    if (services.isEmpty())
        menu->addAction(tr("No Services Apply"))->setEnabled(false);
    menu->addSeparator();
    const QString settings = QStandardPaths::findExecutable(QStringLiteral("darwinism-settings"));
    QAction *preferences = menu->addAction(tr("Services Preferences…"));
    preferences->setEnabled(!settings.isEmpty());
    QObject::connect(preferences, &QAction::triggered, window,
                     [settings] { QProcess::startDetached(settings, {QStringLiteral("keyboard")}); });
}

void addToShortcutMenu(QMenu *menu, QWidget *window, const QStringList &paths)
{
    const QList<Service> services = servicesFor(window, paths);
    if (services.isEmpty())
        return;
    menu->addSeparator();
    QMenu *into = services.size() >= 5 ? menu->addMenu(tr("Services")) : menu;
    for (const Service &service : services)
        QObject::connect(into->addAction(service.name), &QAction::triggered, window, service.run);
}
}
