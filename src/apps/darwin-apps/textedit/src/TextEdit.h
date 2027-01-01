#pragma once

#include "AquaWindow.h"
#include "Formats.h"

#include <QPointer>
#include <QTextBlockFormat>
#include <QTextEdit>

#include <memory>

class Ruler;
class QAction;
class QLabel;
class QMenu;

struct Prefs {
    bool richText = true;
    bool wrapToPage = false;
    int widthChars = 90;
    int heightLines = 30;
    QString plainFamily;
    qreal plainSize = 11;
    QString richFamily;
    qreal richSize = 12;
    bool showRuler = true;
    bool smartQuotes = true;
    bool smartDashes = true;
    bool smartLinks = false;
    bool ignoreHtml = false;
    bool ignoreRtf = false;
    // Codecs from Formats::encodings(); empty is Automatic.
    QString openEncoding, saveEncoding;
    bool addTxtExtension = true;
    bool darkBackground = true;
    QString author, company, copyright;

    static Prefs &get();
    void load();
    void save() const;
};

class TextView : public QTextEdit {
    Q_OBJECT
public:
    explicit TextView(QWidget *parent = nullptr);
    void setRich(bool rich);
    bool isRich() const { return m_rich; }
    void setWrapToPage(bool page);
    bool wrapToPage() const { return m_page; }
    // How much larger the text is shown than it is; the document keeps its sizes.
    qreal scaleFactor() const { return m_scale; }
    void setScaleFactor(qreal scale);
    // What View > Zoom In and Zoom Out go to: twice and half as large, but
    // never past the actual size when about there.
    static qreal zoomedIn(qreal scale) { return scale > 0.4 && scale < 0.6 ? 1 : scale * 2; }
    static qreal zoomedOut(qreal scale) { return scale > 1.8 && scale < 2.2 ? 1 : scale / 2; }
    void pasteAndMatchStyle();
    void setEditable(bool on);
    void applyAppearance();
    void adaptColors();
    void setLineNumbers(bool on);
    bool lineNumbers() const { return m_lineNumbers; }
    int gutterWidth() const;
    void paintGutter(QPainter &p, const QRect &r);

protected:
    void paintEvent(QPaintEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    bool canInsertFromMimeData(const QMimeData *source) const override;
    void insertFromMimeData(const QMimeData *source) override;
    QMimeData *createMimeDataFromSelection() const override;

private:
    void layoutPage();
    std::unique_ptr<QPaintDevice> m_scaled;
    qreal m_scale = 1;
    bool m_rich = true;
    bool m_page = false;
    bool m_adaptQueued = false;
    bool m_lineNumbers = false;
    QWidget *m_gutter = nullptr;
    void placeGutter();
};

class DocWindow : public Aqua::Window {
    Q_OBJECT
public:
    explicit DocWindow(bool rich);
    ~DocWindow() override;

    static DocWindow *newDocument();
    static DocWindow *openFile(const QString &path, QWidget *alertParent = nullptr);
    static DocWindow *active();
    static QList<DocWindow *> all();
    static void showOpenPanel(QWidget *parent);

    TextView *view() const { return m_view; }
    QString path() const { return m_path; }
    bool isUntouchedUntitled() const;
    bool save();
    bool saveAs();

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *e) override;

private:
    bool load(const QString &path);
    bool writeTo(const QString &path, Formats::Kind kind, const QString &encoding = QString());
    void buildMenus();
    void updateTitle();
    void updateMenus();
    void setRichText(bool rich, bool convert);
    void setList(int style);
    void toggleRuler();
    void attachFormatBar();
    void showSpacingPanel();
    void revert();
    void print();
    void exportPdf();
    void changeFontSize(int delta);
    void transform(int how);
    void showProperties();

    TextView *m_view;
    Ruler *m_ruler;
    QString m_path;
    Formats::Kind m_kind = Formats::Kind::Rtf;
    int m_untitledNo = 0;
    QString m_encoding;
    QTextBlockFormat m_copiedRuler;
    QTextCharFormat m_copiedStyle;
    QHash<QString, QAction *> m_act;
};
