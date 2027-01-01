#pragma once

#include <QPixmap>
#include <QPointer>
#include <QWidget>

class QPainter;

namespace Aqua {

// How a sheet comes out from under a title bar and goes back ("Sheets" in
// docs/re/APPKIT_FACTS.md). A plain one slides. One that bends rolls out of a
// slit towards the eye, hangs down, and swings flat against the window; where
// it is wider than the window the slit is narrower, and it spreads at the end.
struct SheetMotion {
    QSizeF sheet;
    double slit = 0; // the slit's width, at most the sheet's
    bool bends = false;

    static SheetMotion of(const QSizeF &sheet, double window, bool bends);

    int duration() const;
    // The share of the way done after `time`, a share of the duration.
    static double eased(double time);

    struct Row {
        double y;    // below the slit
        double half; // half the row's width
    };
    struct Shape {
        double out;    // how much of the sheet is out, counted along it
        double depth;  // how far it bulges towards the eye
        double roll;   // the length of the rolled part
        double spread; // what is missing of half the width at the slit
        double flat;   // 1 when it hangs flat
    };
    Shape shape(double progress) const;
    // The row that lies `along` below the slit, measured on the sheet.
    Row row(const Shape &shape, double along) const;

private:
    double fallMs() const;
    double spreadMs() const;
};

// Shows a picture of the sheet on its way, over the whole window.
class SheetPicture : public QWidget {
public:
    SheetPicture(QWidget *window, const QPixmap &picture, const QPoint &slit, const SheetMotion &motion);
    void setProgress(double progress);
    // Lets a sheet placed in its window come out, or go back; returns when it has.
    static void run(QWidget *sheet, const SheetMotion &motion, bool out);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QPixmap m_picture;
    QPoint m_slit;
    SheetMotion m_motion;
    double m_progress = 0;
};

} // namespace Aqua
