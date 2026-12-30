#pragma once

#include <QColor>

#include <QColumnView>
#include <QElapsedTimer>
#include <QHash>
#include <QHeaderView>
#include <QImage>
#include <QListView>
#include <QPersistentModelIndex>
#include <QPixmap>
#include <QPointer>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QTreeView>
#include <QVariantAnimation>
#include <functional>

class QAbstractItemView;

constexpr int kMostIconPixels = 512;

namespace ViewKit {
QString pathOf(const QModelIndex &index);
bool isDir(const QModelIndex &index);
bool viewHasFocus(const QWidget *view);
void styleScrollBars(QAbstractScrollArea *area, const QColor &behind = QColor());
// Starts a spring-loaded folder's delay; the space bar cuts it short.
void startSpring(QTimer *timer);
void elidedName(QPainter &p, const QRect &r, const QString &text, int flags);
}

class DropHandler : public QObject {
    Q_OBJECT
public:
    DropHandler(QAbstractItemView *view, std::function<QString()> currentDir);
    static QString dropTarget(const QWidget *view);

signals:
    void dropped(const QStringList &paths, const QString &dir, bool move);
    void springOpen(const QString &dir);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void springAt(const QString &dir);
    QAbstractItemView *m_view;
    std::function<QString()> m_currentDir;
    QTimer m_spring;
    QString m_springDir;
};

class FinderHeader : public QHeaderView {
    Q_OBJECT
public:
    explicit FinderHeader(QWidget *parent = nullptr);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *e) override;
    void paintSection(QPainter *p, const QRect &rect, int logical) const override;
};

class ListDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    void destroyEditor(QWidget *editor, const QModelIndex &index) const override;

    bool columnMode = false;

private:
    mutable QPersistentModelIndex m_editing;
};

class FinderListView : public QTreeView {
    Q_OBJECT
public:
    explicit FinderListView(QWidget *parent = nullptr);
    void applyTheme();
    void applyColumnLayout();
    // Whether the model has headings of groups among its files.
    void setGrouped(bool grouped);

signals:
    void sortRequested(int column, Qt::SortOrder order);

protected:
    void paintEvent(QPaintEvent *e) override;
    void drawRow(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    void drawBranches(QPainter *p, const QRect &rect, const QModelIndex &index) const override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;

private:
    bool m_grouped = false;
};

class IconDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    // The room one icon and its name take.
    static QSize cell(int px);
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    void setEditorData(QWidget *editor, const QModelIndex &index) const override;
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &opt, const QModelIndex &index) const override;
    void destroyEditor(QWidget *editor, const QModelIndex &index) const override;
    int iconSize = 64;

private:
    mutable QPersistentModelIndex m_editing;
};

class FinderIconView : public QListView {
    Q_OBJECT
public:
    explicit FinderIconView(QWidget *parent = nullptr);
    void applyTheme();
    void setIconPixels(int px);
    int iconPixels() const { return m_delegate->iconSize; }
    void setGrouped(bool grouped);
    // Without a colour of its own the view is the look's.
    void setBackground(const QColor &color, const QString &picture);

protected:
    void paintEvent(QPaintEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;

private:
    IconDelegate *m_delegate;
    bool m_grouped = false;
    QColor m_background;
    QPixmap m_picture;
    QString m_picturePath;
};

class MediaPreview;

class PreviewPane : public QWidget {
    Q_OBJECT
public:
    explicit PreviewPane(QWidget *parent = nullptr);
    void setPath(const QString &path);
    QString path() const { return m_path; }

protected:
    bool eventFilter(QObject *o, QEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void hideEvent(QHideEvent *e) override;

private:
    QString m_path;
    MediaPreview *m_media = nullptr;
    QRect m_box;
    bool m_hover = false;
};

class FinderColumnView : public QColumnView {
    Q_OBJECT
public:
    explicit FinderColumnView(QWidget *parent = nullptr);
    void applyTheme();
    QAbstractItemView *focusColumn() const;
    // Whether files have headings of groups above them.
    void setGrouped(bool grouped);

signals:
    void columnCreated(QAbstractItemView *column);

protected:
    void paintEvent(QPaintEvent *e) override;
    QAbstractItemView *createColumn(const QModelIndex &index) override;

private:
    PreviewPane *m_preview;
    bool m_grouped = false;
};

class CoverFlow : public QWidget {
    Q_OBJECT
public:
    explicit CoverFlow(QAbstractItemView *list, QWidget *parent = nullptr);
    void reset();

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;

private:
    QModelIndex itemAt(int row) const;
    const QVector<int> &files() const;
    int currentPlace() const;
    int rowCount() const;
    void stepTo(int row);
    void glideTo(qreal target);
    void tick();
    QImage card(const QModelIndex &index, int size);
    QRectF trackRect() const;
    QRectF knobRect() const;
    void dragKnob(qreal x);
    struct Slot {
        int row;
        QPolygonF quad;
    };
    QAbstractItemView *m_list;
    qreal m_pos = 0;
    qreal m_target = 0;
    qreal m_vel = 0;
    QTimer m_tick;
    QElapsedTimer m_clock;
    QHash<QString, QImage> m_cards;
    QPixmap m_bgCache;
    QVector<Slot> m_slots;
    int m_wheel = 0;
    bool m_dragging = false;
    qreal m_dragGrab = 0;
    QMetaObject::Connection m_currentConn;
    QPointer<QAbstractItemModel> m_watched;
    mutable QVector<int> m_files;
    mutable bool m_filesKnown = false;
};
