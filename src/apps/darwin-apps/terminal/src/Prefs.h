#pragma once

#include "AquaWindow.h"
#include "Profiles.h"

#include <QPointer>

class QStackedWidget;
class QTreeWidget;
namespace Aqua {
class FramedPane;
class GradientButton;
class ToolItem;
}

namespace Prefs {
bool newTabsSameSettings();
bool newTabsSameDirectory();
int promptOnClose();
// Programs that may run while a window closes without a question.
QStringList processesWithoutPrompt();
bool newWindowsSameSettings();
bool newWindowsSameDirectory();
}

class ColorWell : public QWidget {
    Q_OBJECT
public:
    explicit ColorWell(QWidget *parent = nullptr);
    void setColor(const QColor &c);
    QColor color() const { return m_color; }
    QSize sizeHint() const override { return {28, 20}; }

signals:
    void colorChanged(const QColor &c);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    QColor m_color;
};

class PrefsWindow : public Aqua::Panel {
    Q_OBJECT
public:
    static void showPrefs();

private:
    PrefsWindow();
    QWidget *startupPane();
    QWidget *settingsPane();
    QWidget *groupsPane();
    QWidget *encodingsPane();
    void selectPane(int i);
    void loadProfile(const QString &name);
    void store();
    void refreshList();
    void addHelp(Aqua::FramedPane *pane, const QRect &frame);
    static QString fontTitle(const Profile &p);

    QStackedWidget *m_panes;
    QList<Aqua::ToolItem *> m_items;
    QTreeWidget *m_list;
    Aqua::GradientButton *m_makeDefault = nullptr;
    Profile m_edit;
    bool m_loading = false;
    std::function<void()> m_fill;
};
