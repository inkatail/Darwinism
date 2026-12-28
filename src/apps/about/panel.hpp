#pragma once

#include <QDialog>
#include <QIcon>
#include <QString>

// The ordinary About panel shared by System Information and its tabbed About
// This Mac window. The caller can publish its windowHandle() to the shell.
class AboutPanel : public QDialog
{
    Q_OBJECT

  public:
    AboutPanel(const QString& name, const QString& version, const QIcon& icon, const QString& line,
        QWidget* parent = nullptr);
};

// Shows or raises the one panel belonging to this process and returns it.
AboutPanel* showAboutPanel(QWidget* parent, const QString& name, const QString& version, const QIcon& icon,
    const QString& line);
