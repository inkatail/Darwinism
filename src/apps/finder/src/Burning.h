#pragma once

#include <QStringList>
#include <QWidget>

class AquaButton;

// Burning files to a disc, with xorriso.
namespace Burning {
// A folder made with New Burn Folder: what is put in it stays where it is,
// and is burned from there.
bool isBurnFolder(const QString &path);
// Makes one in a folder and returns its path, or nothing.
QString newBurnFolder(QWidget *parent, const QString &dir);
// Puts aliases to files in a burn folder.
void addToBurnFolder(QWidget *parent, const QStringList &paths, const QString &folder);
// Asks for a disc and burns the items; the contents, if it is one folder.
void burn(QWidget *window, const QStringList &paths);
}

// The strip above an open burn folder.
class BurnBar : public QWidget {
    Q_OBJECT
public:
    explicit BurnBar(QWidget *parent = nullptr);

signals:
    void burnClicked();

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    AquaButton *m_burn;
};
