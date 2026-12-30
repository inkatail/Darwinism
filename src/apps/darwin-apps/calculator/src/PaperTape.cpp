#include "PaperTape.h"

#include "Metal.h"

#include "AquaTheme.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFontDatabase>
#include <QPageSetupDialog>
#include <QPainter>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QSaveFile>
#include <QScrollBar>
#include <QTextEdit>

namespace {
// The text field covers most of the width and starts here, so the lighter
// part of the metal ends here too.
constexpr int kTextTop = 10;

class TapeContent : public QWidget {
protected:
    void paintEvent(QPaintEvent *) override
    {
        if (Metal::available()) {
            QPainter p(this);
            Metal::drawWindow(p, rect(), -Metal::kTitleHeight, Aqua::Theme::isActive(this), kTextTop);
        }
    }
};

QFont tapeFont()
{
    QFont font = QFontDatabase::hasFamily(QStringLiteral("Helvetica")) ? QFont(QStringLiteral("Helvetica"))
                                                                       : Aqua::Theme::font(12);
    font.setPixelSize(12);
    return font;
}
}

PaperTape::PaperTape(TapeText &tape)
    : m_tape(tape)
{
    setTitle(tr("Paper Tape"));
    titleBar()->setButtonsEnabled(true, true, false);
    Metal::setTitleBar(this, kTextTop);

    auto *content = new TapeContent;
    content->setFixedSize(228, 270);
    m_text = new QTextEdit(content);
    m_text->setGeometry(10, kTextTop, 208, 225);
    m_text->setReadOnly(true);
    m_text->setAcceptRichText(false);
    m_text->setFont(tapeFont());
    m_text->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);

    auto *clear = new QPushButton(tr("Clear"), content);
    clear->setGeometry(164, 243, 52, 21);
    clear->setFont(Aqua::Theme::font(11));
    clear->setFocusPolicy(Qt::NoFocus);
    connect(clear, &QPushButton::clicked, this, [this] { m_tape.clear(); });

    setCentralWidget(content);
    setFixedSize(sizeHint());

    m_tape.changed = [this] {
        m_text->setPlainText(m_tape.text());
        m_text->verticalScrollBar()->setValue(m_text->verticalScrollBar()->maximum());
        emit usableChanged();
    };
}

PaperTape::~PaperTape()
{
    m_tape.changed = nullptr;
}

bool PaperTape::isUsable() const
{
    return isVisible() && !m_tape.text().isEmpty();
}

void PaperTape::closeEvent(QCloseEvent *event)
{
    Aqua::Window::closeEvent(event);
    // A close that is part of the application quitting is not a user close:
    // the tape's visibility must survive the quit for the next launch.
    if (event->isAccepted() && !qApp->property("darwinismQuitting").toBool())
        emit closedByUser();
}

void PaperTape::showEvent(QShowEvent *event)
{
    Aqua::Window::showEvent(event);
    emit usableChanged();
}

void PaperTape::hideEvent(QHideEvent *event)
{
    Aqua::Window::hideEvent(event);
    emit usableChanged();
}

void PaperTape::saveAs()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("Save"), QDir::homePath() + QStringLiteral("/tape.txt"));
    if (path.isEmpty())
        return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(m_tape.text().toUtf8()) < 0 || !file.commit())
        qWarning("Calculator: cannot save the tape to %s: %s", qUtf8Printable(path), qUtf8Printable(file.errorString()));
}

QPrinter *PaperTape::printer()
{
    if (!m_printer)
        m_printer = std::make_unique<QPrinter>(QPrinter::HighResolution);
    return m_printer.get();
}

void PaperTape::pageSetup(QWidget *parent)
{
    QPageSetupDialog(printer(), parent).exec();
}

void PaperTape::print()
{
    if (QPrintDialog(printer(), this).exec() == QDialog::Accepted)
        m_text->print(printer());
}
