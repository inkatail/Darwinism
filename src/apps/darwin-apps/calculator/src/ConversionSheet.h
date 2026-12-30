#pragma once

#include "ConversionData.h"

#include <QDialog>

class QLabel;
class QPushButton;
namespace Aqua {
class PopUp;
}

// ConversionSheet.nib: a 326x192 window-modal sheet. The input is the
// calculator's current display value; there are no input or result fields.
// Convert returns the selected units and closes the sheet.
class ConversionSheet : public QDialog {
    Q_OBJECT
public:
    ConversionSheet(const QVector<ConversionCategory> &categories, int initialCategory, QWidget *parent = nullptr);

    bool conversionPerformed() const { return m_conversionPerformed; }
    QString categoryId() const;
    QString fromUnitId() const;
    QString toUnitId() const;

    // prepareConversion: restores the most recent unit pair for a category.
    void selectUnits(const QString &fromId, const QString &toId);

private:
    const ConversionCategory *currentCategory() const;
    void categoryChanged(int index);
    void fromChanged();
    void populateUnits();
    void updateCaveats();
    void acceptConversion();

    QVector<ConversionCategory> m_categories;
    bool m_conversionPerformed = false;

    Aqua::PopUp *m_category = nullptr;
    Aqua::PopUp *m_from = nullptr;
    Aqua::PopUp *m_to = nullptr;
    QPushButton *m_update = nullptr;
    QPushButton *m_attribution = nullptr;
    QLabel *m_lastUpdated = nullptr;
    QLabel *m_legal = nullptr;
};
