#include "ConversionSheet.h"

#include "AquaPopUp.h"
#include "AquaTheme.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QImage>
#include <QLabel>
#include <QLocale>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QSignalBlocker>
#include <QUrl>

ConversionSheet::ConversionSheet(const QVector<ConversionCategory> &categories, int initialCategory, QWidget *parent)
    : QDialog(parent)
    , m_categories(categories)
{
    setWindowTitle(tr("Convert"));
    setWindowFlag(Qt::Sheet, true);
    setWindowModality(Qt::WindowModal);
    setFixedSize(326, 192);
    setSizeGripEnabled(false);

    // The frames of the original's buttons and pop-ups include room around what
    // is drawn. The ones here are smaller by that.
    auto *convertLabel = new QLabel(tr("Convert:"), this);
    convertLabel->setObjectName(QStringLiteral("convertLabel"));
    convertLabel->setGeometry(26, 21, 58, 17);
    convertLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    convertLabel->setFont(Aqua::Theme::font(13));

    auto *fromLabel = new QLabel(tr("From:"), this);
    fromLabel->setObjectName(QStringLiteral("fromLabel"));
    fromLabel->setGeometry(38, 60, 41, 17);
    fromLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    fromLabel->setFont(Aqua::Theme::font(13));

    auto *toLabel = new QLabel(tr("To:"), this);
    toLabel->setObjectName(QStringLiteral("toLabel"));
    toLabel->setGeometry(54, 86, 25, 17);
    toLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    toLabel->setFont(Aqua::Theme::font(13));

    m_category = new Aqua::PopUp(this);
    m_category->setObjectName(QStringLiteral("categoryPopup"));
    m_category->setGeometry(88, 18, 219, 26);
    for (const ConversionCategory &category : m_categories)
        m_category->addItem(category.name, category.id);
    m_category->setCurrentIndex(initialCategory);

    m_from = new Aqua::PopUp(this);
    m_from->setObjectName(QStringLiteral("fromPopup"));
    m_from->setGeometry(88, 57, 219, 26);

    m_to = new Aqua::PopUp(this);
    m_to->setObjectName(QStringLiteral("toPopup"));
    m_to->setGeometry(88, 83, 219, 26);

    m_lastUpdated = new QLabel(this);
    m_lastUpdated->setObjectName(QStringLiteral("lastUpdated"));
    m_lastUpdated->setGeometry(94, 112, 185, 14);
    m_lastUpdated->setFont(Aqua::Theme::font(11));

    m_legal = new QLabel(tr("Actual conversion rates may vary."), this);
    m_legal->setObjectName(QStringLiteral("legalText"));
    m_legal->setGeometry(98, 177, 155, 11);
    m_legal->setFont(Aqua::Theme::font(9));

    m_attribution = new QPushButton(this);
    m_attribution->setObjectName(QStringLiteral("attributionButton"));
    m_attribution->setGeometry(76, 174, 22, 16);
    m_attribution->setFlat(true);
    m_attribution->setIconSize(QSize(22, 16));
    QString logoPath = Aqua::Theme::assetPath(QStringLiteral("calculator/Yahoologo.png"));
    qreal scale = 1.0;
    if (logoPath.isEmpty()) {
        logoPath = Aqua::Theme::assetPath(QStringLiteral("calculator/Yahoologo@2x.png"));
        scale = 2.0;
    }
    QImage logo(logoPath);
    if (!logo.isNull()) {
        logo.setDevicePixelRatio(scale);
        m_attribution->setIcon(QIcon(QPixmap::fromImage(logo)));
    } else {
        // Plain themes have no Apple artwork; retain an accessible text fallback.
        m_attribution->setText(tr("Yahoo"));
        m_attribution->setFont(Aqua::Theme::font(9));
        m_attribution->setToolTip(tr("Yahoo! Finance"));
    }
    connect(m_attribution, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral(
            "http://finance.yahoo.com/currency-converter/#from=USD;to=EUR;amt=1")));
    });

    m_update = new QPushButton(tr("Update"), this);
    m_update->setObjectName(QStringLiteral("updateButton"));
    m_update->setGeometry(18, 147, 82, 23);
    m_update->setFont(Aqua::Theme::font(13));
    // The original NSURLDownload endpoint is obsolete. Do not claim a refresh
    // when no verified replacement service is available.
    m_update->setEnabled(false);
    m_update->setToolTip(tr("Currency rate updates are unavailable in this port"));

    auto *cancel = new QPushButton(tr("Cancel"), this);
    cancel->setObjectName(QStringLiteral("cancelButton"));
    cancel->setGeometry(136, 147, 82, 23);
    cancel->setFont(Aqua::Theme::font(13));
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);

    auto *convert = new QPushButton(tr("Convert"), this);
    convert->setObjectName(QStringLiteral("convertButton"));
    convert->setGeometry(226, 147, 82, 23);
    convert->setFont(Aqua::Theme::font(13));
    convert->setDefault(true);
    connect(convert, &QPushButton::clicked, this, &ConversionSheet::acceptConversion);

    // The keyboard only reaches text fields and lists.
    for (Aqua::PopUp *popUp : {m_category, m_from, m_to})
        popUp->setFocusPolicy(Qt::NoFocus);

    connect(m_category, &Aqua::PopUp::currentIndexChanged,
            this, &ConversionSheet::categoryChanged);
    connect(m_from, &Aqua::PopUp::currentIndexChanged, this, [this](int) { fromChanged(); });
    // conversionToPopupDidChange: is empty in the original controller.

    populateUnits();
    updateCaveats();
}

const ConversionCategory *ConversionSheet::currentCategory() const
{
    const int index = m_category->currentIndex();
    return index >= 0 && index < m_categories.size() ? &m_categories[index] : nullptr;
}

QString ConversionSheet::categoryId() const
{
    return m_category->currentData().toString();
}

QString ConversionSheet::fromUnitId() const
{
    return m_from->currentData().toString();
}

QString ConversionSheet::toUnitId() const
{
    return m_to->currentData().toString();
}

void ConversionSheet::selectUnits(const QString &fromId, const QString &toId)
{
    const int from = m_from->findData(fromId);
    const int to = m_to->findData(toId);
    const QSignalBlocker blockFrom(m_from);
    const QSignalBlocker blockTo(m_to);
    if (from >= 0)
        m_from->setCurrentIndex(from);
    if (to >= 0)
        m_to->setCurrentIndex(to);
}

void ConversionSheet::categoryChanged(int index)
{
    Q_UNUSED(index)
    populateUnits();
    updateCaveats();
}

void ConversionSheet::fromChanged()
{
    if (m_from->currentIndex() != m_to->currentIndex())
        return;
    const int current = m_to->currentIndex();
    const int replacement = current == 0 ? 1 : current - 1;
    if (replacement >= 0 && replacement < m_to->count())
        m_to->setCurrentIndex(replacement);
}

void ConversionSheet::populateUnits()
{
    const ConversionCategory *category = currentCategory();
    const QSignalBlocker blockFrom(m_from);
    const QSignalBlocker blockTo(m_to);
    m_from->clear();
    m_to->clear();
    if (!category) {
        m_update->hide();
        return;
    }
    for (const ConversionUnit &unit : category->units) {
        m_from->addItem(unit.name, unit.id);
        m_to->addItem(unit.name, unit.id);
    }

    m_update->setVisible(category->isCurrency());
    if (category->isCurrency()) {
        m_to->setCurrentIndex(0);
        const int usd = m_from->findData(QStringLiteral("USD"));
        m_from->setCurrentIndex(usd >= 0 ? usd : 0);
        fromChanged();
    } else {
        m_from->setCurrentIndex(0);
        m_to->setCurrentIndex(m_to->count() > 1 ? 1 : 0);
    }

    if (category->timestamp > 0) {
        const QDateTime date = QDateTime::fromSecsSinceEpoch(category->timestamp);
        m_lastUpdated->setText(tr("Last Updated: ")
                               + QLocale::system().toString(date.date(), QLocale::ShortFormat));
        QPalette palette = m_lastUpdated->palette();
        const bool stale = date.secsTo(QDateTime::currentDateTime()) > 3600;
        palette.setColor(QPalette::WindowText, stale ? QColor(Qt::red) : QColor(Qt::black));
        m_lastUpdated->setPalette(palette);
    }
}

void ConversionSheet::updateCaveats()
{
    const ConversionCategory *category = currentCategory();
    const bool currency = category && category->isCurrency();
    m_legal->setVisible(currency);
    m_lastUpdated->setVisible(currency);
    m_attribution->setVisible(currency);
}

void ConversionSheet::acceptConversion()
{
    // Two units with the same name need no conversion.
    m_conversionPerformed = currentCategory() && m_from->currentText() != m_to->currentText();
    accept();
}
