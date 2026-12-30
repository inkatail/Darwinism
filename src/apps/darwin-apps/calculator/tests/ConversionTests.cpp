#include "ConversionData.h"
#include "ConversionSheet.h"

#include "AquaPopUp.h"

#include <QApplication>
#include <QLabel>
#include <QPushButton>
#include <QStandardPaths>

#include <cstdio>

namespace {
int failures = 0;

void check(bool condition, const char *expression, int line)
{
    if (condition)
        return;
    ++failures;
    std::fprintf(stderr, "line %d: CHECK(%s) failed\n", line, expression);
}

#define CHECK(expression) check((expression), #expression, __LINE__)

QString converted(const char *category, const char *from, const char *to, const char *value)
{
    const ConversionCategory *c = ConversionData::findCategory(QString::fromLatin1(category));
    const ConversionUnit *f = c ? ConversionData::findUnit(*c, QString::fromLatin1(from)) : nullptr;
    const ConversionUnit *t = c ? ConversionData::findUnit(*c, QString::fromLatin1(to)) : nullptr;
    return f && t ? ConversionData::convert(*c, *f, *t, Decimal::fromString(QString::fromLatin1(value))).toString()
                  : QString();
}

void checkConversion(const QString &actual, const char *expected, int line)
{
    if (actual == QLatin1String(expected))
        return;
    ++failures;
    std::fprintf(stderr, "line %d: expected %s, got %s\n", line, expected, qPrintable(actual));
}

#define CHECK_CONVERSION(category, from, to, value, expected) \
    checkConversion(converted(category, from, to, value), expected, __LINE__)

int categoryIndex(const QString &id)
{
    const auto &categories = ConversionData::categories();
    for (int i = 0; i < categories.size(); ++i)
        if (categories[i].id == id)
            return i;
    return -1;
}

void checkGeometry(QWidget *widget, const QRect &expected, int line)
{
    if (!widget) {
        ++failures;
        std::fprintf(stderr, "line %d: missing widget\n", line);
        return;
    }
    if (widget->geometry() == expected)
        return;
    ++failures;
    const QRect actual = widget->geometry();
    std::fprintf(stderr, "line %d: expected geometry %d,%d %dx%d, got %d,%d %dx%d\n", line,
                 expected.x(), expected.y(), expected.width(), expected.height(),
                 actual.x(), actual.y(), actual.width(), actual.height());
}

#define CHECK_GEOM(widget, expected) checkGeometry((widget), (expected), __LINE__)

void testData()
{
    const auto &categories = ConversionData::categories();
    CHECK(categories.size() == 11);
    const QStringList expectedOrder = {QStringLiteral("Area"), QStringLiteral("Currency"),
                                       QStringLiteral("Energy or Work"), QStringLiteral("Length"),
                                       QStringLiteral("Power"), QStringLiteral("Pressure"),
                                       QStringLiteral("Speed"), QStringLiteral("Temperature"),
                                       QStringLiteral("Time"), QStringLiteral("Volume"),
                                       QStringLiteral("Weights and Masses")};
    QStringList actualOrder;
    int unitCount = 0;
    for (const ConversionCategory &category : categories) {
        actualOrder.push_back(category.name);
        unitCount += category.units.size();
    }
    CHECK(actualOrder == expectedOrder);
    CHECK(unitCount == 117);

    const ConversionCategory *length = ConversionData::findCategory(QStringLiteral("length"));
    const ConversionCategory *temperature = ConversionData::findCategory(QStringLiteral("temperature"));
    const ConversionCategory *time = ConversionData::findCategory(QStringLiteral("time"));
    const ConversionCategory *currency = ConversionData::findCategory(QStringLiteral("currency"));
    CHECK(length && length->units.size() == 9);
    CHECK(temperature && temperature->units.size() == 3);
    CHECK(time && time->units.size() == 6);
    CHECK(currency && currency->units.size() == 40);
    CHECK(currency && currency->timestamp == 1353023698);
    if (!length || !temperature || !time || !currency)
        return;

    CHECK(temperature->units[0].id == QLatin1String("celsius"));
    CHECK(temperature->units[1].id == QLatin1String("fahrenheit"));
    CHECK(temperature->units[2].id == QLatin1String("kelvin"));
    const QStringList expectedTime = {QStringLiteral("seconds"), QStringLiteral("minutes"),
                                      QStringLiteral("hours"), QStringLiteral("days"),
                                      QStringLiteral("weeks"), QStringLiteral("years")};
    QStringList actualTime;
    for (const ConversionUnit &unit : time->units)
        actualTime.push_back(unit.id);
    CHECK(actualTime == expectedTime);

    CHECK_CONVERSION("length", "meters", "kilometers", "1", "0.001");
    CHECK_CONVERSION("length", "kilometers", "meters", "1", "1000");
    CHECK_CONVERSION("length", "miles", "kilometers", "1", "1.609344");
    CHECK_CONVERSION("temperature", "celsius", "fahrenheit", "100", "212");
    CHECK_CONVERSION("temperature", "fahrenheit", "celsius", "32", "0");
    CHECK_CONVERSION("temperature", "kelvin", "celsius", "273.15", "0");
    CHECK_CONVERSION("temperature", "celsius", "kelvin", "0", "273.15");
    CHECK_CONVERSION("time", "hours", "minutes", "2", "120.0000000000024");
    CHECK_CONVERSION("currency", "USD", "EUR", "1", "0.782381");
    // Every step keeps 14 decimal places.
    CHECK_CONVERSION("currency", "EUR", "USD", "1", "1.27814964831712");
}

void testSheetGeometryAndCallbacks()
{
    const int lengthIndex = categoryIndex(QStringLiteral("length"));
    const int currencyIndex = categoryIndex(QStringLiteral("currency"));
    CHECK(lengthIndex >= 0);
    CHECK(currencyIndex >= 0);
    if (lengthIndex < 0 || currencyIndex < 0)
        return;

    ConversionSheet sheet(ConversionData::categories(), lengthIndex);
    CHECK(sheet.size() == QSize(326, 192));
    CHECK(sheet.minimumSize() == QSize(326, 192));
    CHECK(sheet.maximumSize() == QSize(326, 192));
    CHECK(sheet.windowModality() == Qt::WindowModal);
    CHECK(bool(sheet.windowFlags() & Qt::Sheet));

    auto *category = sheet.findChild<Aqua::PopUp *>(QStringLiteral("categoryPopup"));
    auto *from = sheet.findChild<Aqua::PopUp *>(QStringLiteral("fromPopup"));
    auto *to = sheet.findChild<Aqua::PopUp *>(QStringLiteral("toPopup"));
    CHECK(category != nullptr);
    CHECK(from != nullptr);
    CHECK(to != nullptr);
    CHECK_GEOM(category, QRect(88, 18, 219, 26));
    CHECK_GEOM(from, QRect(88, 57, 219, 26));
    CHECK_GEOM(to, QRect(88, 83, 219, 26));
    CHECK_GEOM(sheet.findChild<QLabel *>(QStringLiteral("convertLabel")), QRect(26, 21, 58, 17));
    CHECK_GEOM(sheet.findChild<QLabel *>(QStringLiteral("fromLabel")), QRect(38, 60, 41, 17));
    CHECK_GEOM(sheet.findChild<QLabel *>(QStringLiteral("toLabel")), QRect(54, 86, 25, 17));
    CHECK_GEOM(sheet.findChild<QPushButton *>(QStringLiteral("updateButton")), QRect(18, 147, 82, 23));
    CHECK_GEOM(sheet.findChild<QPushButton *>(QStringLiteral("cancelButton")), QRect(136, 147, 82, 23));
    CHECK_GEOM(sheet.findChild<QPushButton *>(QStringLiteral("convertButton")), QRect(226, 147, 82, 23));
    CHECK_GEOM(sheet.findChild<QLabel *>(QStringLiteral("lastUpdated")), QRect(94, 112, 185, 14));
    CHECK_GEOM(sheet.findChild<QLabel *>(QStringLiteral("legalText")), QRect(98, 177, 155, 11));
    CHECK_GEOM(sheet.findChild<QPushButton *>(QStringLiteral("attributionButton")), QRect(76, 174, 22, 16));
    if (!category || !from || !to)
        return;

    CHECK(category->currentData().toString() == QLatin1String("length"));
    CHECK(from->currentIndex() == 0);
    CHECK(to->currentIndex() == 1);
    CHECK(sheet.findChild<QPushButton *>(QStringLiteral("updateButton"))->isHidden());
    CHECK(sheet.findChild<QLabel *>(QStringLiteral("lastUpdated"))->isHidden());
    CHECK(sheet.findChild<QLabel *>(QStringLiteral("legalText"))->isHidden());
    CHECK(sheet.findChild<QPushButton *>(QStringLiteral("attributionButton"))->isHidden());

    from->setCurrentIndex(1);
    CHECK(from->currentIndex() == 1);
    CHECK(to->currentIndex() == 0);
    from->setCurrentIndex(0);
    CHECK(to->currentIndex() == 1);
    from->setCurrentIndex(2);
    CHECK(to->currentIndex() == 1);

    sheet.selectUnits(QStringLiteral("meters"), QStringLiteral("kilometers"));
    CHECK(sheet.fromUnitId() == QLatin1String("meters"));
    CHECK(sheet.toUnitId() == QLatin1String("kilometers"));

    category->setCurrentIndex(currencyIndex);
    CHECK(sheet.categoryId() == QLatin1String("currency"));
    CHECK(sheet.fromUnitId() == QLatin1String("USD"));
    CHECK(!sheet.findChild<QPushButton *>(QStringLiteral("updateButton"))->isHidden());
    CHECK(!sheet.findChild<QLabel *>(QStringLiteral("lastUpdated"))->isHidden());
    CHECK(!sheet.findChild<QLabel *>(QStringLiteral("legalText"))->isHidden());
    CHECK(!sheet.findChild<QPushButton *>(QStringLiteral("attributionButton"))->isHidden());
    CHECK(sheet.findChild<QLabel *>(QStringLiteral("lastUpdated"))->text().startsWith(
        QLatin1String("Last Updated: ")));

    category->setCurrentIndex(lengthIndex);
    CHECK(from->currentIndex() == 0);
    CHECK(to->currentIndex() == 1);
    CHECK(sheet.findChild<QPushButton *>(QStringLiteral("updateButton"))->isHidden());
    CHECK(sheet.findChild<QLabel *>(QStringLiteral("lastUpdated"))->isHidden());
}

void testConvertResult()
{
    const int lengthIndex = categoryIndex(QStringLiteral("length"));
    if (lengthIndex < 0)
        return;

    ConversionSheet identical(ConversionData::categories(), lengthIndex);
    identical.selectUnits(QStringLiteral("meters"), QStringLiteral("meters"));
    identical.findChild<QPushButton *>(QStringLiteral("convertButton"))->click();
    CHECK(identical.result() == QDialog::Accepted);
    CHECK(!identical.conversionPerformed());

    ConversionSheet sheet(ConversionData::categories(), lengthIndex);
    sheet.selectUnits(QStringLiteral("meters"), QStringLiteral("kilometers"));
    sheet.findChild<QPushButton *>(QStringLiteral("convertButton"))->click();
    CHECK(sheet.result() == QDialog::Accepted);
    CHECK(sheet.conversionPerformed());
    CHECK(sheet.categoryId() == QLatin1String("length"));
    CHECK(sheet.fromUnitId() == QLatin1String("meters"));
    CHECK(sheet.toUnitId() == QLatin1String("kilometers"));
}
}

int main(int argc, char **argv)
{
    QStandardPaths::setTestModeEnabled(true);
    QApplication application(argc, argv);
    testData();
    testSheetGeometryAndCallbacks();
    testConvertResult();
    if (failures != 0) {
        std::fprintf(stderr, "%d calculator conversion test(s) failed\n", failures);
        return 1;
    }
    std::puts("All calculator conversion tests passed");
    return 0;
}
