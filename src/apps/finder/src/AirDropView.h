#pragma once

#include <QHash>
#include <QImage>
#include <QTimer>
#include <QWidget>

// The AirDrop window's contents (TAirDropLayoutController): the people nearby
// on circles around you.
class AirDropView : public QWidget {
    Q_OBJECT
public:
    explicit AirDropView(QWidget *parent = nullptr);
    ~AirDropView() override;
    // Files to send to whoever is clicked, from the Share menu.
    void setPending(const QStringList &paths);

protected:
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dragLeaveEvent(QDragLeaveEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    QPointF me() const;
    double firstRadius() const;
    QPointF placeOf(int index, int count) const;
    QString personAt(const QPoint &at) const;
    void paintPerson(QPainter &p, const QPointF &at, const QImage &picture, const QString &name, const QString &status, double scale,
                     double progress, bool lit);
    void offer(const QString &person, QStringList paths);

    QHash<QString, qint64> m_met; // when each person appeared
    QStringList m_pending;
    QString m_over;
    QTimer m_frames;
    QImage m_myPicture;
};
