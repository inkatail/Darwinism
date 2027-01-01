#pragma once

#include "Profiles.h"

#include <QHash>
#include <QPointer>
#include <QStringDecoder>
#include <QStringEncoder>
#include <QVector>
#include <QUrl>
#include <QWidget>

#include <deque>

extern "C" {
#include <vterm.h>
}

class QScrollBar;
class QSocketNotifier;
class QTimer;

class TermView;

// Marked text: from and to a place between characters, as { line, column }.
struct TermSelection {
    QPair<qint64, int> start{0, 0}, end{0, 0}, anchor{0, 0};
    int mode = 0; // 0 characters, 1 a word, 2 lines
};

// A pane above the live text that shows the same text at a place of its own.
class TermPane : public QWidget {
    Q_OBJECT
public:
    explicit TermPane(TermView *view);

    // The first line shown, counted as TermView counts them.
    qint64 top() const;
    void linesChanged();
    void setHeightWanted(int height) { m_heightWanted = height; }
    int heightWanted() const { return m_heightWanted; }
    // Lines that fit into it.
    int rows() const;
    void scrollLines(int lines);
    // Puts `line` at its top, as far as there are lines.
    void scrollTo(qint64 line);
    TermSelection selection;

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;

private:
    TermView *m_view;
    QScrollBar *m_bar;
    QWidget *m_buttons;
    int m_heightWanted = 0;
    bool m_atEnd = true;
};

class TermView : public QWidget {
    Q_OBJECT
public:
    explicit TermView(const Profile &profile, QWidget *parent = nullptr);
    ~TermView() override;

    bool start(const QString &dir = QString(), const QString &command = QString());

    Profile profile() const { return m_profile; }
    void setProfile(const Profile &p);
    QString profileName() const { return m_profile.name; }

    int columns() const { return m_cols; }
    int rows() const { return m_rows; }
    QSize sizeForGrid(int cols, int rows) const;
    QSize sizeHint() const override { return sizeForGrid(m_profile.columns, m_profile.rows); }
    void setGrid(int cols, int rows);

    QString title() const;
    QString tabTitle() const;
    QString processName() const;
    QStringList processes() const;
    QString ttyName() const { return m_tty; }
    QString customTitle() const { return m_customTitle; }
    void setCustomTitle(const QString &t);
    QString workingDirectory() const;
    bool hasRunningProcesses() const;
    bool isFinished() const { return m_pid <= 0; }
    bool bellPending() const { return m_bellPending; }

    void copy();
    void paste();
    void pasteSelection();
    void pasteEscaped(bool selection);
    void selectAll();
    void clearScrollback();
    void clearAll();
    void centerSelectionInVisibleArea();
    // -[NSString stringByEscapingPathAndInitialTilde:] of Terminal.app:
    // backslash-escapes every character of its set; a leading '~' is left
    // alone unless escapeInitialTilde (escapedFilename, Paste Escaped Text).
    static QString escapePath(const QString &text, bool escapeInitialTilde);
    // Control-V before each byte beyond ASCII.
    static QByteArray escapeEightBit(const QByteArray &data);
    void reset(bool hard);
    void scrollToTop();
    void scrollToBottom();
    void scrollLines(int n);
    void scrollPages(int n);
    void zoomFont(int delta);
    // Splits the live pane, or `above`; the new pane comes over it.
    void splitPane(TermPane *above = nullptr);
    // Closes `pane`, or the last one over the live text.
    void closePane(TermPane *pane = nullptr);
    // The pane clicked last, null for the live text. Selecting, copying,
    // splitting, closing and scrolling are about it; typing never is.
    TermPane *chosenPane() const { return m_chosenPane; }
    void choosePane(TermPane *pane);
    bool isSplit() const { return !m_panes.isEmpty(); }
    bool canBeSplit(const TermPane *pane = nullptr) const;
    bool hasSelection() const { return sel().start != sel().end; }
    QString selectedText() const;
    QString allText() const;
    bool find(const QString &needle, bool backwards, bool caseSensitive);
    void sendText(const QString &text);

    // What a context menu is about: the selection under the pointer, or the
    // word there, which gets selected.
    struct Target {
        QString text;
        QUrl url;
        QString folder; // of a path that exists
    };
    Target targetAt(const QPoint &pos);
    // What `text`, read in a shell whose folder is `folder`, stands for.
    static Target targetFor(const QString &text, const QString &folder);
    // The command it was started with instead of a shell, or nothing.
    QString command() const { return m_command; }

signals:
    void textMenuWanted(const QPoint &globalPos, const TermView::Target &target);
    // On the scroll bar.
    void edgeMenuWanted(const QPoint &globalPos);
    void titleChanged();
    void finished(int exitCode, bool clean);
    void bell();
    void gridChanged(int cols, int rows);
    void panesChanged();
    void selectionChanged();

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void inputMethodEvent(QInputMethodEvent *e) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery q) const override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    bool focusNextPrevChild(bool) override { return false; }
    bool event(QEvent *e) override;

private:
    friend class TermPane;
    static constexpr int DividerHeight = 7;
    void layoutPanes();
    int panesHeight() const;
    TermPane *dividerAt(const QPoint &pos) const;
    void paintText(QPainter &p, const QRect &clip, int width, int originY, int rows, qint64 top, const TermSelection &selection, bool chosen);

    struct Cell {
        char32_t ch = 0;
        VTermColor fg, bg;
        quint16 attrs = 0;
        quint8 width = 1;
    };
    using Line = QVector<Cell>;

    static int cbDamage(VTermRect r, void *u);
    static int cbMoveRect(VTermRect d, VTermRect s, void *u);
    static int cbMoveCursor(VTermPos pos, VTermPos old, int visible, void *u);
    static int cbSetTermProp(VTermProp prop, VTermValue *val, void *u);
    static int cbBell(void *u);
    static int cbResize(int rows, int cols, void *u);
    static int cbPushLine(int cols, const VTermScreenCell *cells, void *u);
    static int cbPopLine(int cols, VTermScreenCell *cells, void *u);
    static int cbClear(void *u);
    static void cbOutput(const char *s, size_t len, void *u);

    static Cell fromVTerm(const VTermScreenCell &c);
    Line lineAt(qint64 abs) const;
    const Line &lineRef(qint64 abs) const;
    QRect cellPixelRect(int screenRow, int startCol, int endCol) const;
    qint64 firstAbs() const { return m_dropped; }
    qint64 screenAbs() const { return m_dropped + qint64(m_scrollback.size()); }
    qint64 topAbs() const { return screenAbs() - m_scroll; }
    QPoint cellAt(const QPoint &pos, bool clamp = true) const;
    QPair<qint64, int> absAt(const QPoint &pos) const;
    QColor resolve(const VTermColor &c, bool fg, bool bold) const;
    QColor readable(const QColor &fg, const QColor &bg) const;
    void readPty();
    void writePty(const QByteArray &data);
    void writeBytes(const QByteArray &data);
    QByteArray encoded(const QByteArray &typed);
    void childExited();
    void updateScrollBar();
    void scheduleUpdate(const QRect &rect = QRect());
    void applyFont();
    void resizeGrid();
    void clearSelections();
    void updateAll();
    void scrollText(int lines);
    void followOutput();
    // The chosen pane's selection, lines and place.
    TermSelection &sel() { return m_chosenPane ? m_chosenPane->selection : m_selection; }
    const TermSelection &sel() const { return m_chosenPane ? m_chosenPane->selection : m_selection; }
    qint64 chosenTop() const { return m_chosenPane ? m_chosenPane->top() : topAbs(); }
    int chosenRows() const { return m_chosenPane ? m_chosenPane->rows() : m_rows; }
    int chosenTextTop() const { return m_chosenPane ? m_padTop : textTop(); }
    void scrollChosenTo(qint64 line);
    void startSelecting(QMouseEvent *e);
    void goOnSelecting(QMouseEvent *e, int height);
    void endSelecting();
    void selectWordAt(QMouseEvent *e);
    void selectWord(qint64 line, int col);
    void askForMenu(QContextMenuEvent *e, const QScrollBar *bar);
    void flashBell();
    bool mouseReporting() const;
    VTermModifier mods(Qt::KeyboardModifiers m) const;

    Profile m_profile;
    Profile m_shown;
    QString m_command;
    VTerm *m_vt = nullptr;
    VTermScreen *m_screen = nullptr;
    int m_rows = 24, m_cols = 80;
    int m_fd = -1;
    int m_pid = -1;
    QString m_tty;
    QString m_shellName;
    QSocketNotifier *m_notifier = nullptr;
    QScrollBar *m_bar;
    QWidget *m_buttons;
    QList<TermPane *> m_panes;
    TermPane *m_draggedDivider = nullptr;
    TermPane *m_chosenPane = nullptr;
    QTimer *m_blink, *m_textBlink, *m_paintTimer, *m_titleTimer;
    // Only for programs that speak something else than UTF-8.
    QString m_codec = QStringLiteral("UTF-8");
    QStringDecoder m_decoder;
    QStringEncoder m_encoder;

    std::deque<Line> m_scrollback;
    qint64 m_dropped = 0;
    int m_scroll = 0;

    QFont m_font, m_boldFont;
    int m_cw = 7;
    int m_ch = 14, m_ascent = 11;
    // Left, right and below the text; above it, the font's descent less.
    int m_pad = 5, m_padTop = 2;
    // Where the live text's pane begins, under the other panes.
    int m_paneTop = 0;
    int textTop() const { return m_paneTop + m_padTop; }

    VTermPos m_cursor{0, 0};
    bool m_cursorVisible = true;
    bool m_cursorBlinkOn = true;
    bool m_textBlinkOn = true;
    bool m_sawBlinkingText = false;
    void sendCharacter(uint ch, int modifiers);
    bool m_appCursorBlink = false;
    int m_cursorShape = 0;
    bool m_altScreen = false;
    bool m_reverse = false;
    int m_mouseMode = VTERM_PROP_MOUSE_NONE;
    bool m_focused = false;
    QString m_vtTitle;
    QString m_customTitle;
    QString m_preedit;

    TermSelection m_selection;
    bool m_selecting = false;
    bool m_bellPending = false;
    qreal m_flash = 0;
    mutable QHash<quint64, QColor> m_contrastCache;
    mutable Line m_rowBuf;
    QRect m_dirtyRect;
    bool m_dirtyAll = true;
    int m_exitCode = 0;
    qint64 m_doubleAt = 0;
    qint64 m_doubleLine = -1;
};
