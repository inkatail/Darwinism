// darwinism-web-clip: draws a part of a web page for the Dashboard's Web Clip.
//
// Qt WebEngine has to be set up before a program's window system is, which
// Quickshell doesn't do; loaded there it ends the whole shell. So the page
// lives here, without a window, and the shell shows the pictures of it.
//
// Lines of JSON come in: {"address", "width", "height", "x", "y"}
// describe the clip, {"go": [x, y]} moves it, {"click": [x, y]} clicks
// in it, {"reload": true} loads it anew.
// Lines of JSON go out: {"frame": path}, {"moved": [x, y]}, {"open": address},
// {"failed": reason}. The program ends when its input does.

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QSocketNotifier>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include <cstdio>
#include <unistd.h>

namespace
{
// How often the page is looked at, just after something happened and later.
constexpr int lively_ms = 60, calm_ms = 1000, lively_for = 50;

class web_clip_t : public QObject
{
    Q_OBJECT

  public:
    web_clip_t(QQuickView& view, const QString& folder) : view(view), folder(folder)
    {
        connect(&clock, &QTimer::timeout, this, &web_clip_t::draw);
        connect(&input, &QSocketNotifier::activated, this, &web_clip_t::read_input);
        clock.start(lively_ms);
    }

    Q_INVOKABLE void say(const QString& what, const QJsonValue& value)
    {
        const auto line = QJsonDocument(QJsonObject{{what, value}}).toJson(QJsonDocument::Compact);
        std::fwrite(line.constData(), 1, line.size(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }

    Q_INVOKABLE void wake()
    {
        turns_left = lively_for;
        clock.setInterval(lively_ms);
    }

  private:
    void read_input()
    {
        char buffer[4096];
        const auto length = ::read(STDIN_FILENO, buffer, sizeof buffer);
        if (length <= 0)
        {
            input.setEnabled(false);
            QCoreApplication::quit();
            return;
        }

        pending.append(buffer, length);
        for (qsizetype end; (end = pending.indexOf('\n')) >= 0; pending.remove(0, end + 1))
        {
            obey(QJsonDocument::fromJson(pending.left(end)).object());
        }
    }

    void obey(const QJsonObject& order)
    {
        wake();
        auto* page = view.rootObject();
        if (order.contains("address"))
        {
            view.resize(qBound(16, order["width"].toInt(344), 2048), qBound(16, order["height"].toInt(232), 4096));
            page->setProperty("scrollX", order["x"].toDouble());
            page->setProperty("scrollY", order["y"].toDouble());
            page->setProperty("address", order["address"].toString());
        }

        const auto pair = [&](const char* name) {
            const auto both = order[QLatin1String(name)].toArray();
            return QPointF(both.at(0).toDouble(), both.at(1).toDouble());
        };
        if (order.contains("go"))
        {
            const auto to = pair("go");
            QMetaObject::invokeMethod(page, "go", Q_ARG(QVariant, to.x()), Q_ARG(QVariant, to.y()));
        }

        if (order.contains("reload"))
        {
            QMetaObject::invokeMethod(page, "reload");
        }

        if (order.contains("click"))
        {
            const auto at = pair("click");
            for (const auto type : {QEvent::MouseMove, QEvent::MouseButtonPress, QEvent::MouseButtonRelease})
            {
                const auto button = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
                const auto held = type == QEvent::MouseButtonPress ? Qt::LeftButton : Qt::NoButton;
                QMouseEvent event(type, at, at, button, held, Qt::NoModifier);
                QCoreApplication::sendEvent(&view, &event);
            }
        }
    }

    void draw()
    {
        if (--turns_left == 0)
        {
            clock.setInterval(calm_ms);
        }

        const auto image = view.grabWindow();
        if (image.isNull() || (image == last))
        {
            return;
        }

        last = image;
        // A new name each time, so that the shell reads it anew; the one it
        // may still be reading stays until the next.
        const auto path = folder + QStringLiteral("/%1.png").arg(++count);
        // Written fast rather than small.
        if (image.save(path, "PNG", 90))
        {
            QFile::remove(folder + QStringLiteral("/%1.png").arg(count - 3));
            say("frame", path);
        }
    }

    QQuickView& view;
    QString folder;
    QTimer clock;
    QSocketNotifier input{STDIN_FILENO, QSocketNotifier::Read};
    QByteArray pending;
    QImage last;
    int count = 0;
    int turns_left = lively_for;
};
} // namespace

int main(int argc, char** argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    if (!qEnvironmentVariableIsSet("QTWEBENGINE_CHROMIUM_FLAGS"))
    {
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", "--disable-gpu");
    }

    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("darwinism-web-clip"));

    auto place = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    QTemporaryDir folder((place.isEmpty() ? QDir::tempPath() : place) + QStringLiteral("/darwinism-web-clip-XXXXXX"));
    if (!folder.isValid())
    {
        std::puts(R"({"failed":"no folder for the pictures"})");
        return 1;
    }

    QQuickView view;
    web_clip_t clip(view, folder.path());
    view.rootContext()->setContextProperty(QStringLiteral("program"), &clip);
    view.setResizeMode(QQuickView::SizeRootObjectToView);
    const auto qml = qEnvironmentVariable("DARWINISM_WEB_CLIP_QML", QStringLiteral(QML_DIRECTORY));
    view.setSource(QUrl::fromLocalFile(qml + QStringLiteral("/Main.qml")));
    if (view.status() != QQuickView::Ready)
    {
        std::puts(R"({"failed":"Qt WebEngine cannot be loaded"})");
        return 1;
    }

    view.resize(344, 232);
    view.show();
    return app.exec();
}

#include "main.moc"
