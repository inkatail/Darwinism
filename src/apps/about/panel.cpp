#include "panel.hpp"

#include <QApplication>
#include <QLabel>
#include <QPointer>
#include <QVBoxLayout>

AboutPanel::AboutPanel(const QString& name, const QString& version, const QIcon& icon, const QString& line,
    QWidget* parent)
    : QDialog(parent)
{
    // A Mac's About panel carries no title of its own; the menu bar names the
    // program while the panel stands. An empty Qt title makes this shell fall
    // back to the executable name, so use one blank space instead.
    setWindowTitle(QStringLiteral(" "));
    setAttribute(Qt::WA_DeleteOnClose);
    // One size, with a button to close it and none to fill the screen with
    // it: a Mac's About panel is neither grown nor zoomed.
    setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint);
    setFixedSize(290, 230);

    const QFont face = QApplication::font();
    const int body = face.pixelSize() > 0 ? face.pixelSize() : qRound(face.pointSizeF() * 4.0 / 3.0);
    const auto sized = [body](qreal points, bool bold) {
        QFont one = QApplication::font();
        one.setPixelSize(qMax(8, qRound(body * points / 13.0)));
        one.setBold(bold);
        return one;
    };

    auto* body_widget = new QWidget(this);
    auto* column = new QVBoxLayout(body_widget);
    column->setContentsMargins(24, 14, 24, 18);
    column->setSpacing(6);

    auto* picture = new QLabel(body_widget);
    picture->setPixmap(icon.pixmap(64, 64));
    picture->setAlignment(Qt::AlignCenter);
    column->addWidget(picture);

    auto* name_line = new QLabel(name, body_widget);
    name_line->setFont(sized(14, true));
    name_line->setAlignment(Qt::AlignCenter);
    column->addWidget(name_line);

    auto* version_line = new QLabel(version, body_widget);
    version_line->setFont(sized(11, false));
    version_line->setAlignment(Qt::AlignCenter);
    column->addWidget(version_line);

    column->addSpacing(12);

    auto* note = new QLabel(line, body_widget);
    note->setFont(sized(10, false));
    note->setAlignment(Qt::AlignCenter);
    note->setWordWrap(true);
    QPalette grey = note->palette();
    grey.setColor(QPalette::WindowText, grey.color(QPalette::Disabled, QPalette::WindowText));
    note->setPalette(grey);
    column->addWidget(note);

    auto* whole = new QVBoxLayout(this);
    whole->setContentsMargins(0, 0, 0, 0);
    whole->addWidget(body_widget);
}

AboutPanel* showAboutPanel(QWidget* parent, const QString& name, const QString& version, const QIcon& icon,
    const QString& line)
{
    static QPointer<AboutPanel> panel;
    if (panel)
    {
        panel->show();
        panel->raise();
        panel->activateWindow();
        return panel;
    }
    panel = new AboutPanel(name, version, icon, line, parent);
    panel->show();
    panel->raise();
    panel->activateWindow();
    return panel;
}
