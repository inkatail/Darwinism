#pragma once

#include <QWidget>

class TitleToolbar;

// The sheet Customize Toolbar opens under a window's tool bar: everything it
// can hold, to be dragged there, and how the items are shown.
class ToolbarSheet : public QWidget {
    Q_OBJECT
public:
    ToolbarSheet(TitleToolbar *bar, QWidget *window);
    ~ToolbarSheet() override;
    void comeOut();
    // Keeps it under the tool bar as the window's size changes.
    void place();

protected:
    void paintEvent(QPaintEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    TitleToolbar *m_bar;
    int m_line = 0; // above the row with Done
};
