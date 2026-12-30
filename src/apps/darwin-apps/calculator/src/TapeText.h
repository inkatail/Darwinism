#pragma once

#include <QString>
#include <functional>

// Text of the paper tape. The last line is the running equation until its
// result completes it.
class TapeText {
public:
    std::function<void()> changed;

    QString text() const { return m_text; }
    void setText(const QString &text);
    void clear() { setText(QString()); }
    void setCurrentEquation(const QString &equation);
    void completeEquation(const QString &result);

private:
    QString m_text;
};
