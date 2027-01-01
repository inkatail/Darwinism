#pragma once

#include "Glyphs.h"
#include "Theme.h"

#include <QHash>
#include <QIcon>
#include <QImage>
#include <QPointer>
#include <QVector>
#include <QWidget>

class QLineEdit;
class QMargins;
class QRect;

namespace Frame {
bool ownShadow();
QMargins shadowMargins();
QImage makeShadow(int alpha);
// A sheet's ground, with its edges and the shadow of the bar it hangs from.
void paintSheet(QPainter &p, const QRect &sheet);
void drawNinePatch(QPainter &p, const QRect &target, const QImage &src, const QMargins &b);
}
class QMenu;

class SegButton : public QWidget {
    Q_OBJECT
public:
    SegButton(const QVector<Glyph::Id> &glyphs, int segWidth, QWidget *parent = nullptr);
    void setExclusive(bool on) { m_exclusive = on; }
    void setSeparated(bool on);
    void setChecked(int seg);
    int checked() const { return m_checked; }
    void setSegmentEnabled(int seg, bool on);
    bool segmentEnabled(int seg) const { return m_enabled.value(seg); }
    void setMenu(QMenu *menu, bool showArrow = false);
    void setToolTips(const QStringList &tips);
    // Only words, for a tool bar without icons; empty for the button.
    void setWords(const QString &words);
    QSize sizeHint() const override;

signals:
    void clicked(int segment);
    void aboutToShowMenu();

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    bool event(QEvent *e) override;

private:
    int segmentAt(int x) const;
    QVector<Glyph::Id> m_glyphs;
    QVector<bool> m_enabled;
    QStringList m_tips;
    int m_segWidth;
    int m_checked = -1;
    int m_pressed = -1;
    bool m_exclusive = false;
    bool m_separated = false;
    bool m_arrow = false;
    QString m_words;
    QPointer<QMenu> m_menu;
};

class SearchField : public QWidget {
    Q_OBJECT
public:
    explicit SearchField(QWidget *parent = nullptr);
    QLineEdit *edit() const { return m_edit; }
    QString text() const;
    void setText(const QString &text);
    void clear();
    void focusField();

signals:
    void textEdited(const QString &text);
    void returnPressed();
    void cleared();

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QRectF fieldRect() const;
    QLineEdit *m_edit;
};

class TitleToolbar : public QWidget {
    Q_OBJECT
public:
    explicit TitleToolbar(QWidget *parent = nullptr);
    void setTitle(const QString &title, const QIcon &icon);
    void setProxyPath(const QString &path);
    void setTabsVisible(bool visible);
    void setSystemTitleBar(bool system);
    void setSquareCorners(bool square);
    int gradientHeight() const;
    int titleHeight() const { return m_titleHeight; }
    void setToolbarVisible(bool visible);
    bool toolbarVisible() const { return !m_barHidden; }

    SegButton *nav, *view, *arrange, *share, *tags, *quickLook, *action, *newItem;
    // Those only a customized tool bar has.
    SegButton *path, *eject, *burn, *newFolder, *trash, *connect_, *info, *customize;
    SearchField *search;

    // The items by TToolbarController's codes, "BACK" to "SRCH"; "sepa",
    // "spac" and "flxs" are the line and the spaces.
    enum Display { IconAndText, IconOnly, TextOnly };
    static QStringList allowedItems();
    static QStringList defaultItems();
    static QString itemLabel(const QString &id);
    QStringList items() const { return m_items; }
    void setItems(const QStringList &items);
    void setDisplay(Display display);
    void reloadItems(); // from the settings
    // While the Customize sheet is open, items are moved instead of used.
    void setCustomizing(bool on);
    // The picture the sheet shows for an item.
    QPixmap itemPicture(const QString &id);
    static constexpr char kItemMime[] = "application/x-darwinism-finder-toolbar-item";
    static constexpr char kDefaultSet[] = "default-set";

signals:
    void closeClicked();
    void minimizeClicked();
    void zoomClicked();
    void fullscreenClicked();
    void titlePathMenuRequested(const QPoint &globalPos);
    // item: the place of the one under the pointer, or -1.
    void toolbarContextMenuRequested(const QPoint &globalPos, int item);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
    void dragLeaveEvent(QDragLeaveEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    void relayout();
    void relayoutItems();
    QWidget *widgetFor(const QString &id) const;
    int itemAt(int x) const;
    int gapAt(int x) const;
    void dragItem(int item);
    QStringList m_items;
    QVector<QRect> m_places; // of the items; empty for those without room
    Display m_display = IconOnly;
    bool m_customizing = false;
    int m_dropGap = -1;
    int m_armedItem = -1;
    QPoint m_armedPos;
    int lightAt(const QPoint &p) const;
    QRectF lightRect(int i) const { return QRectF(8 + i * 20, 5, 12, 12); }
    QRectF fullscreenRect() const
    {
        return Theme::snowLeopard() ? QRectF(width() - 31, 3, 26, 16) : QRectF(width() - 19, 3, 16, 16);
    }

    QString m_title;
    QIcon m_icon;
    QString m_proxyPath;
    QRect m_titleRect;
    QRect m_iconRect;
    bool m_tabs = false;
    bool m_system = false;
    bool m_barHidden = false;
    bool m_square = false;
    int m_titleHeight = 22;
    bool m_hoverLights = false;
    bool m_hoverFullscreen = false;
    int m_pressedLight = -1;
    QPoint m_pressPos;
    bool m_dragArmed = false;
    bool m_proxyDragArmed = false;
};

class TabBar : public QWidget {
    Q_OBJECT
public:
    explicit TabBar(QWidget *parent = nullptr);
    void setTabs(const QStringList &titles, int current);
    int tabAt(const QPoint &p) const;

signals:
    void tabClicked(int index);
    void tabClosed(int index);
    void newTabClicked();

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *e) override;

private:
    QRect tabRect(int i) const;
    QRect closeRect(int i) const;
    QVector<int> tabBoundaries() const;
    bool hasNativeArt() const { return m_nativeArt && m_titles.size() > 1; }
    QImage nativeArt(const QString &base, int density) const;
    void reloadNativeArt();
    void updateNativeGeometry();
    void paintNativeArt(QPainter &p);
    void paintNativeAdd(QPainter &p);
    QStringList m_titles;
    int m_current = 0;
    int m_hover = -1;
    bool m_nativeArt = false;
    QString m_artThemeDirectory;
    QHash<QString, QImage> m_art;
};

class PathBar : public QWidget {
    Q_OBJECT
public:
    explicit PathBar(QWidget *parent = nullptr);
    void setPath(const QString &path);
    void setLabel(const QString &text, const QIcon &icon);
    QString path() const { return m_crumbs.isEmpty() ? QString() : m_crumbs.last().path; }

signals:
    void pathClicked(const QString &path);
    void menuRequested(const QString &path, const QPoint &globalPos);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;

private:
    struct Crumb {
        QString path, name;
        QIcon icon;
        QRect rect;
    };
    void layoutCrumbs();
    QString pathAt(const QPoint &pos) const;
    QVector<Crumb> m_crumbs;
};

class StatusBar : public QWidget {
    Q_OBJECT
public:
    explicit StatusBar(QWidget *parent = nullptr);
    void setText(const QString &text);
    void setSliderVisible(bool visible);
    void setSliderValue(int px);
    void setSquareCorners(bool square);
    void setTextClickable(bool on);

signals:
    void sliderMoved(int px);
    void textClicked(const QPoint &tip);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    QRect trackRect() const;
    void setFromX(int x);
    QRect textBounds() const;
    QString m_text;
    bool m_clickable = false;
    bool m_slider = false;
    bool m_square = false;
    int m_value = 64;
    bool m_dragging = false;
    QPoint m_pressPos;
    bool m_dragArmed = false;
};

class ScopeBar : public QWidget {
    Q_OBJECT
public:
    explicit ScopeBar(QWidget *parent = nullptr);
    void setScopes(const QStringList &scopes, int current);
    int current() const { return m_current; }

signals:
    void scopeChanged(int index);
    void saveClicked();
    // The round button beside Save: shows or hides the search's criteria.
    void criteriaToggled(bool shown);

public:
    void setCriteriaShown(bool shown);
    // A search typed into the tool bar has criteria of its own that do not
    // show: its round button is a dimmed minus.
    void setCriteriaHidden(bool hidden);

protected:
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    bool m_hiddenCriteria = false;
    QRect saveRect() const;
    QRect criteriaRect() const;
    bool m_criteria = false;
    QStringList m_scopes;
    QVector<QRect> m_rects;
    int m_current = 0;
    bool m_savePressed = false;
};

bool startWindowMoveIfDragged(QWidget *w, const QPoint &pressPos, const QPoint &pos, bool &armed);

class AquaPopup;
class QVBoxLayout;

// The rows under the scope bar that narrow a search down: "Kind is Image".
class CriteriaBar : public QWidget {
    Q_OBJECT
public:
    explicit CriteriaBar(QWidget *parent = nullptr);
    // SmartQuery's kind, and days since the last change; empty and 0 for any.
    void setCriteria(const QString &kind, int days);

signals:
    void changed(const QString &kind, int days);
    void lastRowRemoved();

protected:
    void paintEvent(QPaintEvent *e) override;

private:
    enum What { Kind, Modified };
    struct Row {
        QWidget *box = nullptr;
        AquaPopup *what = nullptr;
        AquaPopup *value = nullptr;
    };
    void addRow(What what);
    void fillValues(const Row &row);
    void tell();
    QVBoxLayout *m_layout;
    QVector<Row> m_rows;
};
