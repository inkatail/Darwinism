#include "ConversionData.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace {
constexpr int kPlaces = 14;

QVector<ConversionOperation> readOperations(const QJsonValue &value)
{
    QVector<ConversionOperation> operations;
    const QJsonArray array = value.toArray();
    for (const QJsonValue &pairValue : array) {
        const QJsonArray pair = pairValue.toArray();
        if (pair.size() != 2)
            continue;
        const QString operation = pair.at(0).toString();
        if (operation.size() != 1)
            continue;
        operations.push_back({operation.at(0).toLatin1(), pair.at(1).toString()});
    }
    return operations;
}

Decimal applied(Decimal value, const QVector<ConversionOperation> &operations)
{
    for (const ConversionOperation &step : operations) {
        const Decimal operand = Decimal::fromString(step.operand);
        switch (step.operation) {
        case '+': value = value + operand; break;
        case '-': value = value - operand; break;
        case '*': value = value * operand; break;
        case '/': value = value / operand; break;
        default: return Decimal::nan();
        }
        value = value.rounded(kPlaces);
    }
    return value;
}
}

QString ConversionData::dataFilePath()
{
    // Installed: <prefix>/share/darwinism-calculator/conversions.json.
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString installed = appDir + QStringLiteral("/../share/darwinism-calculator/conversions.json");
    if (QFile::exists(installed))
        return QFileInfo(installed).absoluteFilePath();
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                            + QStringLiteral("/darwinism-calculator/conversions.json");
    if (QFile::exists(dataDir))
        return dataDir;
#ifdef CALCULATOR_DATA_DIR
    // Development fallback only; never override an installed data file.
    const QString dev = QStringLiteral(CALCULATOR_DATA_DIR) + QStringLiteral("/conversions.json");
    if (QFile::exists(dev))
        return dev;
#endif
    return QString();
}

const QVector<ConversionCategory> &ConversionData::categories()
{
    static QVector<ConversionCategory> cats;
    static bool loaded = false;
    if (loaded)
        return cats;
    loaded = true;
    const QString path = dataFilePath();
    if (path.isEmpty()) {
        qWarning("ConversionData: conversions.json not found; Convert menu will be empty");
        return cats;
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning("ConversionData: cannot open %s", qUtf8Printable(path));
        return cats;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    const QJsonArray arr = doc.object().value(QStringLiteral("categories")).toArray();
    for (const QJsonValue &cv : arr) {
        const QJsonObject co = cv.toObject();
        ConversionCategory cat;
        cat.id = co.value(QStringLiteral("id")).toString();
        cat.name = co.value(QStringLiteral("name")).toString();
        cat.timestamp = qint64(co.value(QStringLiteral("timestamp")).toDouble());
        const QJsonArray units = co.value(QStringLiteral("units")).toArray();
        for (const QJsonValue &uv : units) {
            const QJsonObject uo = uv.toObject();
            ConversionUnit u;
            u.id = uo.value(QStringLiteral("id")).toString();
            u.name = uo.value(QStringLiteral("name")).toString();
            u.currencyRate = uo.value(QStringLiteral("rate")).toString();
            u.fromBase = readOperations(uo.value(QStringLiteral("from")));
            u.toBase = readOperations(uo.value(QStringLiteral("to")));
            cat.units.push_back(u);
        }
        cats.push_back(cat);
    }
    return cats;
}

const ConversionCategory *ConversionData::findCategory(const QString &id)
{
    for (const ConversionCategory &category : categories())
        if (category.id == id)
            return &category;
    return nullptr;
}

const ConversionUnit *ConversionData::findUnit(const ConversionCategory &category, const QString &id)
{
    for (const ConversionUnit &unit : category.units)
        if (unit.id == id)
            return &unit;
    return nullptr;
}

Decimal ConversionData::convert(const ConversionCategory &category, const ConversionUnit &from,
                                const ConversionUnit &to, const Decimal &value)
{
    if (!category.isCurrency())
        return applied(applied(value, from.fromBase), to.toBase);
    const Decimal reciprocal = (Decimal(1) / Decimal::fromString(from.currencyRate)).rounded(16);
    return ((value * Decimal::fromString(to.currencyRate)).rounded(kPlaces) * reciprocal).rounded(kPlaces);
}
