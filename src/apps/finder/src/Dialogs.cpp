#include "Dialogs.h"
#include "Alert.h"

#include "Chrome.h"
#include "FileOps.h"
#include "FileUtil.h"
#include "Glyphs.h"
#include "FilePanel.h"
#include "Panels.h"
#include "Theme.h"
#include "AlbumArt.h"
#ifdef HAVE_MULTIMEDIA
#include "MediaPreview.h"
#endif

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QProcess>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScreen>
#include <QSettings>
#include <QThreadPool>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <cmath>
#include <sys/types.h>
#include <unistd.h>

static const int kTitleHeight = 22;
static const int kShadowPad = 14;

static QRectF lerpRect(const QRectF &a, const QRectF &b, qreal t)
{
    return QRectF(a.x() + (b.x() - a.x()) * t,
                  a.y() + (b.y() - a.y()) * t,
                  a.width() + (b.width() - a.width()) * t,
                  a.height() + (b.height() - a.height()) * t);
}

static void paintSoftShadow(QPainter &p, const QRectF &r, qreal radius = 6.0)
{
    p.save();
    p.setPen(Qt::NoPen);
    for (int i = 6; i >= 1; --i) {
        const qreal spread = i * 2.0;
        const int alpha = (7 - i) * 7;
        p.setBrush(QColor(0, 0, 0, alpha));
        p.drawRoundedRect(r.adjusted(-spread * 0.7, -spread * 0.4 + 2, spread * 0.7, spread * 0.8 + 3),
                          radius + spread * 0.3, radius + spread * 0.3);
    }
    p.restore();
}

static QPixmap blurQuickLookBackdrop(const QPixmap &src, const QSize &logicalSize)
{
    if (src.isNull() || src.width() < 4 || src.height() < 4 || !logicalSize.isValid())
        return QPixmap();
    // Blur cheaply at ~1/10 size, then upscale ONCE to logical size so every
    // subsequent paintPanel/drag/resize is a pure 1:1 blit with zero CPU scaling.
    const QImage small = src.toImage()
                             .scaled(qMax(1, logicalSize.width() / 10), qMax(1, logicalSize.height() / 10),
                                     Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_RGB32);
    const QImage mid = small.scaled(qMax(1, logicalSize.width() / 3), qMax(1, logicalSize.height() / 3),
                                    Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return QPixmap::fromImage(mid.scaled(logicalSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
}

QuickLook::QuickLook(QWidget *parent)
    : QWidget(parent)
    , m_text(new QPlainTextEdit(this))
    , m_anim(new QVariantAnimation(this))
    , m_maskTimer(new QTimer(this))
{
    m_text->setReadOnly(true);
    m_text->setFrameShape(QFrame::NoFrame);
    m_text->hide();
    m_maskTimer->setSingleShot(true);
    connect(m_maskTimer, &QTimer::timeout, this, [this]() {
        if (isVisible() && m_animMode == Idle && !m_dragArmed && !m_panelRect.isEmpty())
            applyMaskFor(m_panelRect);
    });
    setFocusPolicy(Qt::StrongFocus);
    setAutoFillBackground(false);
    setMouseTracking(true);
    if (parent)
        setGeometry(parent->rect());
    hide();

    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_animProgress = v.toReal();
        const QRect prev = m_lastDrawRect;
        QRect next;
        if (m_animMode == Resizing) {
            m_panelRect = lerpRect(m_animFrom, m_animTo, m_animProgress).toAlignedRect();
            updateTextGeometry();
            next = paddedRect(m_panelRect);
        } else {
            const QRectF cur = lerpRect(m_animFrom, m_animTo, m_animProgress);
            next = paddedRect(isIconOnlyPreview() ? cur.united(m_sourceRect) : cur);
        }
        m_lastDrawRect = next;
        update(prev.united(next));
    });
    connect(m_anim, &QVariantAnimation::finished, this, [this]() {
        const AnimMode finishedMode = m_animMode;
        m_animMode = Idle;
        m_animProgress = 1.0;
        if (finishedMode == Closing) {
            const QRect dirty = m_lastDrawRect;
            m_lastDrawRect = QRect();
            m_panelSnap = QPixmap();
            m_textSnap = QPixmap();
            m_backdrop = QPixmap();
            clearMaskForTransition();
            hide();
            if (parentWidget()) {
                parentWidget()->update(dirty);
                parentWidget()->window()->activateWindow();
            }
            return;
        }
        m_panelRect = m_animTo.toAlignedRect();
        m_panelSnap = QPixmap();
        if (m_hasText)
            m_text->show();
        updateTextGeometry();
        m_lastDrawRect = paddedRect(m_panelRect);
        applyMaskFor(m_panelRect);
        update();
    });
}

void QuickLook::syncToParent()
{
    if (!parentWidget())
        return;
    setGeometry(parentWidget()->rect());
    if (!isVisible())
        return;
    if (!m_panelRect.isEmpty()) {
        const QRect fitted = fitPanelRect(m_panelRect.size(), m_panelRect.center(), true);
        if (fitted != m_panelRect) {
            const QRect prev = m_lastDrawRect;
            m_panelRect = fitted;
            if (m_animMode == Resizing)
                m_animTo = fitted;
            updateTextGeometry();
            clearMaskForTransition();
            m_lastDrawRect = paddedRect(m_panelRect);
            update(prev.united(m_lastDrawRect));
            if (m_animMode == Idle && !m_dragArmed)
                m_maskTimer->start(120);
        }
    }
}

QRect QuickLook::availableBounds() const
{
    const QRect local = parentWidget() ? parentWidget()->rect() : rect();
    QRect b = local.adjusted(16, 16, -16, -16);
    if (const QScreen *scr = screen()) {
        const QSize avail = scr->availableSize();
        if (avail.isValid() && (b.width() > avail.width() - 32 || b.height() > avail.height() - 32)) {
            const int w = qMin(b.width(), avail.width() - 32);
            const int h = qMin(b.height(), avail.height() - 32);
            b = QRect(b.center().x() - w / 2, b.center().y() - h / 2, w, h);
        }
    }
    if (b.width() < 120)
        b.setWidth(qMax(120, local.width() - 8));
    if (b.height() < 120)
        b.setHeight(qMax(120, local.height() - 8));
    return b;
}

QRect QuickLook::fitPanelRect(const QSize &want, const QPoint &preferredCenter, bool usePreferred) const
{
    const QRect bounds = availableBounds();
    QSize s = want;
    if (s.width() > bounds.width() || s.height() > bounds.height())
        s = s.scaled(bounds.size(), Qt::KeepAspectRatio);
    s = s.expandedTo(QSize(qMin(240, bounds.width()), qMin(180, bounds.height())));
    const QPoint c = usePreferred ? preferredCenter : bounds.center();
    int x = c.x() - s.width() / 2;
    int y = c.y() - s.height() / 2;
    x = qBound(bounds.left(), x, bounds.right() - s.width() + 1);
    y = qBound(bounds.top(), y, bounds.bottom() - s.height() + 1);
    return QRect(x, y, s.width(), s.height());
}

void QuickLook::captureBackdrop()
{
    m_backdrop = QPixmap();
    if (!Theme::mojave() || !parentWidget())
        return;
    const bool wasVis = isVisible();
    if (wasVis)
        hide();
    const QPixmap shot = parentWidget()->grab();
    if (wasVis)
        show();
    if (!shot.isNull())
        m_backdrop = blurQuickLookBackdrop(shot, parentWidget()->size());
}

QRect QuickLook::paddedRect(const QRectF &r) const
{
    if (r.isEmpty())
        return QRect();
    return r.toAlignedRect().adjusted(-kShadowPad, -kShadowPad, kShadowPad, kShadowPad).intersected(rect());
}

void QuickLook::clearMaskForTransition()
{
    if (m_hasMask) {
        m_hasMask = false;
        clearMask();
    }
}

void QuickLook::applyMaskFor(const QRectF &r)
{
    const QRect padded = paddedRect(r);
    if (padded.isEmpty()) {
        clearMaskForTransition();
        return;
    }
    m_lastDrawRect = padded;
    m_hasMask = true;
    setMask(QRegion(padded));
}

void QuickLook::updateTextGeometry()
{
    if (m_hasText && !m_panelRect.isEmpty())
        m_text->setGeometry(contentRect(m_panelRect).adjusted(8, 4, -2, -2));
}

QRectF QuickLook::controlsRect(const QRect &panel) const
{
    const QRect area = contentRect(panel);
    const qreal w = qMin<qreal>(area.width() - 40, 540);
    return QRectF(area.center().x() - w / 2, area.bottom() - 16 - 30, w, 30);
}

QRect QuickLook::iconPreviewRect(const QRect &panel) const
{
    const int s = qMax(64, qMin(276, panel.height() - 36));
    return QRect(panel.left() + 26, panel.center().y() - s / 2, s, s);
}

bool QuickLook::isIconOnlyPreview() const
{
    if (m_hasText || !m_image.isNull())
        return false;
#ifdef HAVE_MULTIMEDIA
    if (m_isVideo)
        return false;
    if (m_isMedia && !m_art.isNull())
        return false;
#endif
    return true;
}

bool QuickLook::showsControls() const
{
#ifdef HAVE_MULTIMEDIA
    return m_media && m_isMedia && (!m_isVideo || m_hover || !m_media->playing() || m_scrubbing || m_volumeDragging);
#else
    return false;
#endif
}

void QuickLook::startAnim(AnimMode mode, int durationMs, bool easeIn)
{
    m_anim->stop();
    m_maskTimer->stop();
    clearMaskForTransition();
    m_animMode = mode;
    m_animProgress = 0.0;
    m_anim->setDuration(durationMs);
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->setEasingCurve(easeIn ? QEasingCurve::InCubic : QEasingCurve::OutCubic);
    m_anim->start();
}

void QuickLook::hideEvent(QHideEvent *e)
{
    m_anim->stop();
    m_maskTimer->stop();
    m_animMode = Idle;
    m_panelSnap = QPixmap();
    m_textSnap = QPixmap();
    clearMaskForTransition();
    if (parentWidget() && !m_lastDrawRect.isEmpty()) {
        const QRect dirty = m_lastDrawRect;
        m_lastDrawRect = QRect();
        parentWidget()->update(dirty);
        for (QWidget *child : parentWidget()->findChildren<QWidget *>()) {
            if (child == this || isAncestorOf(child) || !child->isVisible())
                continue;
            const QRect cl = QRect(child->mapFrom(parentWidget(), dirty.topLeft()), dirty.size());
            if (child->rect().intersects(cl))
                child->update(child->rect().intersected(cl));
        }
    }
#ifdef HAVE_MULTIMEDIA
    if (m_media)
        m_media->setSource(QString());
#endif
    QWidget::hideEvent(e);
}

void QuickLook::wheelEvent(QWheelEvent *e)
{
#ifdef HAVE_MULTIMEDIA
    if (m_media && m_isMedia) {
        const QPoint d = e->angleDelta();
        const int steps = std::abs(d.y()) >= std::abs(d.x()) ? d.y() : -d.x();
        if (steps != 0) {
            m_media->setVolume((m_media->muted() ? 0.0 : m_media->volume()) + steps / 120.0 * 0.05);
            m_hover = true;
        }
        e->accept();
        return;
    }
#endif
    QWidget::wheelEvent(e);
}

void QuickLook::leaveEvent(QEvent *e)
{
    m_hover = false;
    update();
    QWidget::leaveEvent(e);
}

QRect QuickLook::contentRect(const QRect &panel) const
{
    return panel.adjusted(1, kTitleHeight + 1, -1, -1);
}

QRect QuickLook::openRect(const QRect &panel) const
{
    return QRect(panel.right() - 109, panel.top() + 2, 102, 18);
}

QPixmap QuickLook::renderPanelSnapshot(const QRect &panel)
{
    const qreal dpr = devicePixelRatioF();
    const QSize full(panel.width() + kShadowPad * 2, panel.height() + kShadowPad * 2);
    QPixmap pm(full * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    const QRect localPanel(kShadowPad, kShadowPad, panel.width(), panel.height());
    const qreal radius = (isIconOnlyPreview() && Theme::mojave()) ? 8.0 : (isIconOnlyPreview() ? 5.0 : 6.0);
    paintSoftShadow(p, localPanel, radius);
    paintPanel(p, localPanel, true, panel.topLeft());
    return pm;
}

void QuickLook::closeAnimated(const QRect &targetIconRect)
{
    if (!isVisible() || m_animMode == Closing)
        return;
    if (!targetIconRect.isEmpty())
        m_sourceRect = targetIconRect;
    const QRect target = m_sourceRect.isEmpty()
        ? QRect(m_panelRect.center().x() - m_panelRect.width() / 4,
                m_panelRect.center().y() - m_panelRect.height() / 4,
                m_panelRect.width() / 2, m_panelRect.height() / 2)
        : m_sourceRect;
    if (m_hasText && m_text->isVisible())
        m_textSnap = m_text->grab();
    m_text->hide();
    m_panelSnap = renderPanelSnapshot(m_panelRect);
    m_animFrom = m_panelRect;
    m_animTo = target;
    startAnim(Closing, 200, true);
}

void QuickLook::showForDesktop(const QString &path)
{
    static QPointer<QuickLook> open;
    if (open) {
        open->closeAnimated();
        return;
    }
    const QSize screen = QGuiApplication::primaryScreen()->availableSize();
    auto *host = new QWidget(nullptr, Qt::Window | Qt::FramelessWindowHint);
    host->setAttribute(Qt::WA_TranslucentBackground);
    host->setAttribute(Qt::WA_DeleteOnClose);
    host->setWindowTitle(QFileInfo(path).fileName());
    host->resize(screen * 0.85);
    open = new QuickLook(host);
    host->show();
    open->showPath(path);
    open->setFocus();
    // It hides itself when it is done.
    auto *watch = new QTimer(host);
    connect(watch, &QTimer::timeout, host, [host] {
        if (open && !open->isVisible())
            host->close();
    });
    watch->start(100);
}

void QuickLook::showPath(const QString &path, const QRect &sourceIconRect, const QPixmap &sourceIcon)
{
    if (parentWidget())
        setGeometry(parentWidget()->rect());

    const bool wasOpen = isVisible() && m_animMode != Closing;
    m_path = path;
    m_image = QImage();
    m_art = QImage();
    m_hasText = false;
    m_textSnap = QPixmap();
    m_text->hide();
    if (!sourceIconRect.isEmpty())
        m_sourceRect = sourceIconRect;
    if (!sourceIcon.isNull())
        m_sourceIcon = sourceIcon;

    const QFileInfo fi(path);
    const QMimeType mime = QMimeDatabase().mimeTypeForFile(fi);
    QSize want(680, 340);
    const QRect bounds = availableBounds();
    const QSize limit = bounds.size();
#ifdef HAVE_MULTIMEDIA
    m_isVideo = MediaPreview::isVideo(path);
    m_isMedia = m_isVideo || MediaPreview::isAudio(path);
    m_sizedToVideo = false;
    if (m_isMedia) {
        if (!m_media) {
            m_media = new MediaPreview(this);
            connect(m_media, &MediaPreview::changed, this, qOverload<>(&QWidget::update));
            connect(m_media, &MediaPreview::firstFrame, this, [this](const QSize &size) {
                if (!m_isVideo || m_sizedToVideo || size.isEmpty())
                    return;
                m_sizedToVideo = true;
                const QSize lim = availableBounds().size();
                const QSize fit = size.scaled(lim.boundedTo(size.expandedTo(QSize(480, 270))), Qt::KeepAspectRatio);
                const QRect next = fitPanelRect(fit + QSize(2, kTitleHeight + 2), m_panelRect.center(), true);
                if (next != m_panelRect && isVisible() && m_animMode != Closing) {
                    m_animFrom = m_panelRect;
                    m_animTo = next;
                    startAnim(Resizing, 200, false);
                }
            });
        }
        m_media->setSource(path);
        m_media->play();
        if (m_isVideo) {
            want = QSize(722, 406 + kTitleHeight + 2);
        } else {
            m_art = AlbumArt::cover(path);
            want = QSize(520, 520);
        }
    } else if (m_media) {
        m_media->setSource(QString());
    }
#endif
    if (fi.isFile() && mime.name().startsWith(QLatin1String("image/"))) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        const QSize s = reader.size();
        if (s.isValid() && (s.width() > 2400 || s.height() > 2400))
            reader.setScaledSize(s.scaled(2400, 2400, Qt::KeepAspectRatio));
        m_image = reader.read();
        if (!m_image.isNull())
            want = m_image.size().scaled(limit.boundedTo(m_image.size().expandedTo(QSize(320, 240))), Qt::KeepAspectRatio) +
                   QSize(2, kTitleHeight + 2);
    } else if (fi.isFile() && (mime.inherits(QStringLiteral("text/plain")) || mime.name().startsWith(QLatin1String("text/"))) &&
               fi.size() < 4 * 1024 * 1024) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            m_text->setPlainText(QString::fromUtf8(f.read(512 * 1024)));
            QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
            mono.setPixelSize(12);
            m_text->setFont(mono);
            m_hasText = true;
            want = QSize(720, 560);
        }
    }
    QPalette pal = m_text->palette();
    pal.setColor(QPalette::Base, Theme::c().listBase);
    pal.setColor(QPalette::Text, Theme::c().listText);
    m_text->setPalette(pal);
    setWindowTitle(fi.fileName());

    const QRect targetRect = fitPanelRect(want, wasOpen ? m_panelRect.center() : bounds.center(), wasOpen);
    if (!wasOpen) {
        captureBackdrop();
        m_panelRect = targetRect;
        updateTextGeometry();
        if (m_hasText) {
            m_text->show();
            m_textSnap = m_text->grab();
            m_text->hide();
        }
        m_panelSnap = renderPanelSnapshot(targetRect);
        const QRect startRect = m_sourceRect.isEmpty()
            ? QRect(targetRect.center().x() - targetRect.width() * 3 / 8,
                    targetRect.center().y() - targetRect.height() * 3 / 8,
                    targetRect.width() * 3 / 4, targetRect.height() * 3 / 4)
            : m_sourceRect;
        m_animFrom = startRect;
        m_animTo = targetRect;
        show();
        raise();
        m_lastDrawRect = paddedRect(isIconOnlyPreview() ? startRect.united(m_sourceRect) : startRect);
        startAnim(Opening, 230, false);
        update(m_lastDrawRect);
    } else if (targetRect != m_panelRect) {
        m_animFrom = m_panelRect;
        m_animTo = targetRect;
        if (m_hasText)
            m_text->show();
        updateTextGeometry();
        raise();
        startAnim(Resizing, 180, false);
    } else {
        m_panelRect = targetRect;
        if (m_hasText)
            m_text->show();
        updateTextGeometry();
        applyMaskFor(m_panelRect);
        raise();
        update();
    }
}

void QuickLook::resizeEvent(QResizeEvent *)
{
    updateTextGeometry();
}

void QuickLook::paintPanel(QPainter &p, const QRect &panel, bool drawTextSnap, const QPoint &backdropOrigin)
{
    const FinderColors &c = Theme::c();
    const bool active = window() ? window()->isActiveWindow() : true;
    const QFileInfo fi(m_path);
    const bool iconOnly = isIconOnlyPreview();

    if (iconOnly) {
        // Horizontal macOS info-card Quick Look (no title bar, no Open button).
        const qreal radius = Theme::mojave() ? 8.0 : 5.0;
        p.save();
        p.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(panel).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        p.setClipPath(clip);

        if (Theme::mojave() && !m_backdrop.isNull()) {
            const QPoint bgOrigin = backdropOrigin.x() >= 0 ? backdropOrigin : panel.topLeft();
            const QRect src = QRect(bgOrigin, panel.size()).intersected(m_backdrop.rect());
            if (!src.isEmpty())
                p.drawPixmap(QRect(panel.topLeft() + (src.topLeft() - bgOrigin), src.size()), m_backdrop, src);
            p.fillRect(panel, c.dark ? QColor(42, 42, 46, 192) : QColor(232, 232, 238, 178));
        } else {
            p.fillRect(panel, c.dark ? QColor(44, 44, 48) : QColor(232, 232, 234));
        }
        p.setClipping(false);

        p.setPen(QPen(c.dark ? QColor(255, 255, 255, 42) : QColor(0, 0, 0, 48), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(panel).adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        p.restore();

        // Close button in top-left corner (matching Apple's compact Quick Look card).
        Glyph::trafficLight(p, QRectF(panel.left() + 10, panel.top() + 10, 12, 12), Glyph::CloseLight, true, m_closePressed, m_closePressed);

        // Large icon on the left (cached pre-scaled at DPR so idle/drag paints are 1:1 blits).
        const QRect ir = iconPreviewRect(panel);
        const qreal dpr = devicePixelRatioF();
        const QSize targetPx = ir.size() * dpr;
        if (m_cachedIconPath != m_path || m_cachedIconSize != targetPx || m_cachedIcon.isNull()) {
            m_cachedIconPath = m_path;
            m_cachedIconSize = targetPx;
            const QPixmap full = FileUtil::icon(fi).pixmap(QSize(512, 512));
            if (!full.isNull()) {
                m_cachedIcon = full.scaled(targetPx, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                m_cachedIcon.setDevicePixelRatio(dpr);
            } else {
                m_cachedIcon = QPixmap();
            }
        }
        if (!m_cachedIcon.isNull()) {
            const QSize logical = m_cachedIcon.size() / dpr;
            p.drawPixmap(ir.center().x() - logical.width() / 2, ir.center().y() - logical.height() / 2, m_cachedIcon);
        }

        // File metadata on the right.
        const int textLeft = ir.right() + 26;
        const int textW = qMax(40, panel.right() - textLeft - 26);
        const int textTop = panel.center().y() - 54;

        p.setFont(Theme::font(20, true));
        p.setPen(c.listText);
        const QString name = p.fontMetrics().elidedText(FileUtil::displayName(fi), Qt::ElideMiddle, textW);
        p.drawText(QRect(textLeft, textTop, textW, 30), Qt::AlignLeft | Qt::AlignVCenter, name);

        p.setFont(Theme::font(14));
        p.setPen(c.listSecondary);
        const QString sizeOrKind = fi.isDir() ? FileUtil::kind(fi) : FileUtil::sizeString(fi.size());
        p.drawText(QRect(textLeft, textTop + 34, textW, 22), Qt::AlignLeft | Qt::AlignVCenter, sizeOrKind);

        const QString modified = tr("Last modified %1").arg(FileUtil::dateString(fi.lastModified()));
        p.drawText(QRect(textLeft, textTop + 62, textW, 22), Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(modified, Qt::ElideRight, textW));
        return;
    }

    p.fillRect(panel, c.listBase);
    QLinearGradient g(0, panel.top(), 0, panel.top() + kTitleHeight);
    g.setColorAt(0, active ? c.toolbarTop : c.toolbarTopInactive);
    g.setColorAt(1, active ? c.toolbarTop.darker(110) : c.toolbarBottomInactive);
    p.fillRect(QRect(panel.left(), panel.top(), panel.width(), kTitleHeight), g);
    p.fillRect(QRect(panel.left(), panel.top(), panel.width(), 1), c.toolbarHighlight);
    p.fillRect(QRect(panel.left(), panel.top() + kTitleHeight, panel.width(), 1), c.toolbarLine);
    p.setPen(c.windowHairline);
    p.drawRect(panel.adjusted(0, 0, -1, -1));
    Glyph::trafficLight(p, QRectF(panel.left() + 8, panel.top() + 5, 12, 12), Glyph::CloseLight, true, m_closePressed, m_closePressed);

    p.setFont(Theme::font(13));
    const int titleW = qMax(0, panel.width() - 240);
    Glyph::titleText(p, QRect(panel.left() + 120, panel.top(), titleW, kTitleHeight), Qt::AlignCenter,
                     p.fontMetrics().elidedText(FileUtil::displayName(fi), Qt::ElideMiddle, titleW), true);

    p.setRenderHint(QPainter::Antialiasing, true);
    const QRect obRect = openRect(panel);
    const QRectF ob = QRectF(obRect).adjusted(0.5, 0.5, -0.5, -0.5);
    QLinearGradient bg(0, ob.top(), 0, ob.bottom());
    bg.setColorAt(0, c.btnTop);
    bg.setColorAt(1, c.btnBottom);
    p.setPen(QPen(c.btnBorderBottom, 1));
    p.setBrush(bg);
    p.drawRoundedRect(ob, 3, 3);
    p.setFont(Theme::font(11));
    p.setPen(c.glyph);
    p.drawText(obRect, Qt::AlignCenter, tr("Open"));
    p.setRenderHint(QPainter::Antialiasing, false);

    const QRect area = contentRect(panel);
#ifdef HAVE_MULTIMEDIA
    if (m_isMedia && m_media) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        if (m_isVideo) {
            p.fillRect(area, Qt::black);
            const QImage frame = m_media->frame();
            if (!frame.isNull()) {
                const QSize s = frame.size().scaled(area.size(), Qt::KeepAspectRatio);
                p.drawImage(QRect(area.center().x() - s.width() / 2, area.center().y() - s.height() / 2, s.width(), s.height()), frame);
            }
        } else {
            const int s = qMax(32, qMin(320, qMin(area.width() - 80, area.height() - 150)));
            const QRect ir(area.center().x() - s / 2, area.y() + 28, s, s);
            if (!m_art.isNull()) {
                const QSize as = m_art.size().scaled(ir.size(), Qt::KeepAspectRatio);
                p.drawImage(QRect(ir.center().x() - as.width() / 2, ir.center().y() - as.height() / 2, as.width(), as.height()), m_art);
            } else {
                FileUtil::icon(fi).paint(&p, ir);
            }
            p.setFont(Theme::font(15, true));
            p.setPen(c.listText);
            p.drawText(QRect(area.x() + 20, ir.bottom() + 12, area.width() - 40, 22), Qt::AlignCenter,
                       p.fontMetrics().elidedText(FileUtil::displayName(fi), Qt::ElideMiddle, area.width() - 40));
            p.setFont(Theme::font(12));
            p.setPen(c.listSecondary);
            p.drawText(QRect(area.x() + 20, ir.bottom() + 36, area.width() - 40, 18), Qt::AlignCenter,
                       FileUtil::kind(fi) + QStringLiteral(" - ") + FileUtil::sizeString(fi.size()));
        }
        if (!m_media->error().isEmpty()) {
            p.setFont(Theme::font(12));
            p.setPen(m_isVideo ? QColor(220, 220, 220) : c.listSecondary);
            p.drawText(area.adjusted(20, 0, -20, -60), Qt::AlignHCenter | Qt::AlignBottom,
                       tr("This file can’t be played: %1").arg(m_media->error()));
        }
        if (showsControls())
            MediaControls::paintBar(p, controlsRect(panel), *m_media);
        return;
    }
#endif
    if (!m_image.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        QSize s = m_image.size().scaled(area.size(), Qt::KeepAspectRatio);
        if (m_image.width() <= area.width() && m_image.height() <= area.height())
            s = m_image.size();
        p.drawImage(QRect(area.center().x() - s.width() / 2, area.center().y() - s.height() / 2, s.width(), s.height()),
                    m_image);
    } else if (m_hasText) {
        if (drawTextSnap && !m_textSnap.isNull())
            p.drawPixmap(area.adjusted(8, 4, -2, -2), m_textSnap);
    }
}

void QuickLook::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    const qreal radius = (isIconOnlyPreview() && Theme::mojave()) ? 8.0 : (isIconOnlyPreview() ? 5.0 : 6.0);
    if ((m_animMode == Opening || m_animMode == Closing) && !m_panelSnap.isNull()) {
        const qreal t = m_animMode == Opening ? m_animProgress : (1.0 - m_animProgress);
        const QRectF drawRect = lerpRect(m_animFrom, m_animTo, m_animProgress);
        const QRectF snapDst = drawRect.adjusted(-kShadowPad, -kShadowPad, kShadowPad, kShadowPad);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.save();
        p.setOpacity(qBound(0.0, t, 1.0));
        p.drawPixmap(snapDst, m_panelSnap, m_panelSnap.rect());
        p.restore();
        if (isIconOnlyPreview() && !m_sourceRect.isEmpty()) {
            const QRect targetIcon = iconPreviewRect(m_panelRect);
            const QRectF ir = m_animMode == Opening
                ? lerpRect(m_sourceRect, targetIcon, m_animProgress)
                : lerpRect(targetIcon, m_sourceRect, m_animProgress);
            p.save();
            // Cross-fade smoothly into the panel's rendered icon so it lands seamlessly.
            p.setOpacity(qBound(0.0, 1.0 - t * 0.85, 1.0));
            if (!m_sourceIcon.isNull()) {
                p.drawPixmap(ir, m_sourceIcon, m_sourceIcon.rect());
            } else {
                const QPixmap pm = FileUtil::icon(QFileInfo(m_path)).pixmap(QSize(512, 512));
                if (!pm.isNull())
                    p.drawPixmap(ir, pm, pm.rect());
            }
            p.restore();
        }
        return;
    }
    paintSoftShadow(p, m_panelRect, radius);
    paintPanel(p, m_panelRect, false);
}

void QuickLook::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Space || e->key() == Qt::Key_Escape) {
        closeAnimated();
        return;
    }
    if (parentWidget() && QApplication::focusWidget() != m_text) {
        QWidget *target = parentWidget()->window()->focusWidget();
        if (target && target != this) {
            QApplication::sendEvent(target, e);
            return;
        }
    }
    QWidget::keyPressEvent(e);
}

void QuickLook::mousePressEvent(QMouseEvent *e)
{
    if (m_animMode == Opening || m_animMode == Closing)
        return;
    const bool iconOnly = isIconOnlyPreview();
    const QRectF closeHit = iconOnly
        ? QRectF(m_panelRect.left() + 8, m_panelRect.top() + 8, 16, 16)
        : QRectF(m_panelRect.left() + 6, m_panelRect.top() + 3, 16, 16);
    if (closeHit.contains(e->pos())) {
        m_closePressed = true;
        update();
        return;
    }
    if (!iconOnly && openRect(m_panelRect).contains(e->pos())) {
        FileUtil::open(m_path);
        closeAnimated();
        return;
    }
#ifdef HAVE_MULTIMEDIA
    if (m_media && m_isMedia && e->button() == Qt::LeftButton) {
        qreal f = 0;
        const QRectF ctrl = controlsRect(m_panelRect);
        const auto hit = showsControls() ? MediaControls::hitBar(ctrl, e->pos(), &f) : MediaControls::Nothing;
        if (hit == MediaControls::PlayPause) {
            m_media->toggle();
            return;
        }
        if (hit == MediaControls::Scrub) {
            m_scrubbing = true;
            m_media->seek(qint64(f * m_media->duration()));
            return;
        }
        if (hit == MediaControls::Mute) {
            m_media->setMuted(!m_media->muted());
            return;
        }
        if (hit == MediaControls::Volume) {
            m_volumeDragging = true;
            m_media->setVolume(f);
            return;
        }
        if (ctrl.contains(e->pos()))
            return;
        if (m_isVideo && contentRect(m_panelRect).contains(e->pos())) {
            m_media->toggle();
            return;
        }
    }
#endif
    if ((iconOnly || e->pos().y() < m_panelRect.top() + kTitleHeight) &&
        m_panelRect.contains(e->pos())) {
        m_pressPos = e->pos();
        m_dragPanelOrigin = m_panelRect.topLeft();
        m_dragArmed = true;
        m_maskTimer->stop();
        clearMaskForTransition();
    }
}

void QuickLook::mouseMoveEvent(QMouseEvent *e)
{
#ifdef HAVE_MULTIMEDIA
    if (m_volumeDragging && m_media) {
        m_media->setVolume(MediaControls::volumeFraction(controlsRect(m_panelRect), e->pos().x()));
        return;
    }
    if (m_scrubbing && m_media) {
        m_media->seek(qint64(MediaControls::scrubFraction(controlsRect(m_panelRect), e->pos().x()) * m_media->duration()));
        return;
    }
    const bool hover = contentRect(m_panelRect).contains(e->pos());
    if (hover != m_hover) {
        m_hover = hover;
        update();
    }
#endif
    if (m_dragArmed && (e->buttons() & Qt::LeftButton)) {
        const QPoint delta = e->pos() - m_pressPos;
        const QRect bounds = availableBounds();
        int x = qBound(bounds.left(), m_dragPanelOrigin.x() + delta.x(), bounds.right() - m_panelRect.width() + 1);
        int y = qBound(bounds.top(), m_dragPanelOrigin.y() + delta.y(), bounds.bottom() - m_panelRect.height() + 1);
        const QRect prev = m_lastDrawRect;
        m_panelRect.moveTopLeft(QPoint(x, y));
        m_lastDrawRect = paddedRect(m_panelRect);
        updateTextGeometry();
        update(prev.united(m_lastDrawRect));
    }
}

void QuickLook::mouseReleaseEvent(QMouseEvent *e)
{
    const bool wasDragging = m_dragArmed;
    m_dragArmed = false;
    m_scrubbing = false;
    m_volumeDragging = false;
    if (wasDragging && isVisible() && m_animMode == Idle && !m_panelRect.isEmpty())
        applyMaskFor(m_panelRect);
    if (m_closePressed) {
        m_closePressed = false;
        update();
        const QRectF closeHit = isIconOnlyPreview()
            ? QRectF(m_panelRect.left() + 8, m_panelRect.top() + 8, 16, 16)
            : QRectF(m_panelRect.left() + 6, m_panelRect.top() + 3, 16, 16);
        if (closeHit.contains(e->pos()))
            closeAnimated();
    }
}
