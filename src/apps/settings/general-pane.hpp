// General, as System Preferences has it in OS X 10.9: the appearance, the
// highlight colour, scroll bars, documents, recent items and font smoothing.
// Its layout is LookPref.nib's (docs/re/RE_SPEC_GeneralPane.md), so it fills
// the window's whole page.
//
// Appearance, Highlight color and Sidebar icon size are the config's
// [appearance]. The session lays the first two over the theme
// (src/session/themes.py); Finder reads the sidebar size from the user's
// choices directly. The other controls stand at OS X's own defaults and can
// be used, but they change nothing yet and nothing is kept.

#pragma once

#include <QTimer>
#include <QWidget>

class Choices;
class QAbstractButton;
class QButtonGroup;
class QColorDialog;
class QComboBox;
class QProcess;

class GeneralPane : public QWidget
{
    Q_OBJECT

  public:
    GeneralPane(Choices& choices, QWidget* parent = nullptr);

    // Waits for the session's command: ended halfway it would leave a look half written.
    ~GeneralPane() override;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

  protected:
    void paintEvent(QPaintEvent* event) override;

  private:
    void addLabel(const QString& text, int top);
    void addWords(const QString& text, int left, int top, bool small = false);
    void place(QAbstractButton* button, int left, int top);
    QComboBox* addPopUp(const char* name, int left, int top, int width);
    QButtonGroup* addRadios(const char* name, const QStringList& titles, int left, int top);

    // Keeps an [appearance] key and has the session take it up.
    void choose(const QString& key, const QString& value);
    // Finder watches this key itself, so this one needs no session command.
    void chooseSidebarSize(int mode);
    void applyLook();
    void lookApplied();
    // Opens the color panel for "Other…", and takes the colour picked in it.
    void mixHighlight();
    void takeMixed();
    // The item for the highlight colour in use, "Other…" with its swatch.
    void showHighlight();

    Choices& choices;
    QComboBox* appearance = nullptr;
    QComboBox* highlight = nullptr;
    // The session's command while it runs, and whether to run it once more.
    QProcess* applying = nullptr;
    bool apply_again = false;
    QColorDialog* mixer = nullptr;
    // Runs from a pick in the color panel until it counts.
    QTimer picked;
    QString divider;
};
