#pragma once

#include "Decimal.h"

#include <QString>
#include <QVector>

// Clean-room conversion data derived from Calculator.app's ConversionCategories,
// ConversionsFromBase/ConversionsToBase, UnitNames and FinancialRates resources.
// Operands stay as decimal strings so the original values are not truncated in
// the data file. Each pair is an RPN-style operation applied to the running value.
struct ConversionOperation {
    char operation = '*';
    QString operand;
};

struct ConversionUnit {
    QString id;
    QString name;
    QVector<ConversionOperation> fromBase;
    QVector<ConversionOperation> toBase;
    QString currencyRate; // USD -> this currency; used only by the currency category
};

struct ConversionCategory {
    QString id;
    QString name;
    qint64 timestamp = 0; // FinancialRates.xml result/@timestamp, currency only
    QVector<ConversionUnit> units;

    bool isCurrency() const { return id == QLatin1String("currency"); }
};

class ConversionData {
public:
    static const QVector<ConversionCategory> &categories();
    static const ConversionCategory *findCategory(const QString &id);
    static const ConversionUnit *findUnit(const ConversionCategory &category, const QString &id);
    static QString dataFilePath();

    // Every step is rounded to 14 decimal places. A currency without a rate
    // gives NaN.
    static Decimal convert(const ConversionCategory &category, const ConversionUnit &from, const ConversionUnit &to,
                           const Decimal &value);
};
