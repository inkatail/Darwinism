#include "TapeText.h"

void TapeText::setText(const QString &text)
{
    m_text = text;
    if (changed)
        changed();
}

void TapeText::setCurrentEquation(const QString &equation)
{
    setText(m_text.left(m_text.lastIndexOf(u'\n') + 1) + equation);
}

void TapeText::completeEquation(const QString &result)
{
    setText(m_text + QStringLiteral("\n= ") + result + QStringLiteral("\n\n"));
}
