#pragma once

#include <QIcon>
#include <QListView>
#include <QPersistentModelIndex>
#include <QTimer>

class QStandardItem;
class QStandardItemModel;

class Sidebar : public QListView {
    Q_OBJECT
public:
    enum Kind { Header, Place, Device, Tag, Computer };
    enum Role {
        KindRole = Qt::UserRole + 1,
        PathRole,
        GlyphRole,
        EjectRole,
        FirstRole,
        DeviceRole,
        // A heading's section, by which it is remembered as collapsed.
        SectionRole,
    };
    static constexpr const char *RecentsToken = "recents:";
    static constexpr const char *AirDropToken = "airdrop:";
    // Neither of the two is a folder.
    static bool isToken(const QString &path) { return path == QLatin1String(RecentsToken) || path == QLatin1String(AirDropToken); }
    static constexpr const char *ComputerToken = "computer:";
    static constexpr const char *AllTagsToken = "alltags:";
    // Before a tag's name, where a folder's path could be.
    static constexpr const char *TagToken = "tag:";

    explicit Sidebar(QWidget *parent = nullptr);
    void applyTheme();
    void selectPath(const QString &path);
    void selectTag(const QString &tag);
    void addFavorite(const QString &path);
    // The row's name turns into a field.
    void startRename(const QModelIndex &index);
    bool isCollapsed(const QString &section) const { return m_collapsed.contains(section); }
    bool headerHovered(const QModelIndex &index) const { return index.isValid() && m_hoveredHeader == index; }
    QRect headerButton(const QModelIndex &index) const;
    void rebuild();
    static void refreshAll();
    // Panels to open and save files have no use for it.
    void setAirDropShown(bool on);
    static QStringList favorites();
    static void setFavorite(const QString &path, bool shown);
    static QStringList serverMounts();
    static QString serverName(const QString &mount);
    static int iconSize();
    static int rowHeight();
    void removeFavorite(const QString &path);
    static QIcon colourIcon(const QModelIndex &index);

signals:
    void placeActivated(const QString &path);
    void tagActivated(const QString &tag);
    void openInNewTab(const QString &path);
    void openInNewWindow(const QString &path);
    void showEnclosing(const QString &path);
    void dropped(const QStringList &paths, const QString &dir, bool move);
    // Files let go over a tag.
    void tagDropped(const QStringList &paths, const QString &tag);
    void addedToDock(const QStringList &paths);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dragLeaveEvent(QDragLeaveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void changeEvent(QEvent *e) override;
    bool viewportEvent(QEvent *e) override;

private:
    void rebuildDevices();
    void rebuildSnowLeopard();
    int m_builtDesign = -1;
    int m_builtIconSize = -1;
    bool m_airDropShown = true;
    bool m_builtMavericksSidebar = false;
    bool m_allTags = false;
    void restoreSelection();
    void saveFavorites(const QStringList &f);
    QStandardItem *header(const QString &section, const QString &title, bool first);
    void toggleSection(const QString &section);
    void applyCollapsed();
    QStringList m_collapsed;
    QPersistentModelIndex m_hoveredHeader;
    QPersistentModelIndex m_connecting;
    QRect ejectRect(const QRect &row) const;
    void eject(const QModelIndex &index);
    void withFolder(const QModelIndex &index, std::function<void(const QString &)> then);
    void activate(const QModelIndex &index);

    QStandardItemModel *m_model;
    QTimer m_devicePoll;
    QStringList m_deviceSignature;
    QString m_selectedKey;
    QPersistentModelIndex m_pressed;
    QPoint m_pressPos;
    QString m_keyBeforePress;
    bool favoriteGap(const QPoint &pos, bool betweenOnly, QString *before, int *lineY) const;
    void placeFavorite(const QString &path, const QString &before);
    int m_dropLine = -1;
    QString m_dropBefore;
    void springAt(const QModelIndex &index);
    QTimer m_spring;
    QPersistentModelIndex m_springIndex;
};
