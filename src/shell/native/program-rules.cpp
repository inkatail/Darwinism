#include "program-rules.hpp"

#include <QJsonArray>
#include <QJsonObject>

namespace
{
constexpr int ASK_EVERY_MS = 1000;
}

ProgramRules::ProgramRules(QObject* parent) : QObject(parent)
{
    nextQuestion.setInterval(ASK_EVERY_MS);
    connect(&nextQuestion, &QTimer::timeout, this, &ProgramRules::ask);
    connect(&compositor, &CompositorSocket::connected, this, [this]() {
        assignedSent = false;
        sendAssigned();
        if (isWatching)
        {
            ask();
        }
    });
    compositor.open();
}

void ProgramRules::setWatching(bool watching)
{
    if (watching == isWatching)
    {
        return;
    }
    isWatching = watching;
    if (watching)
    {
        if (!compositor.isConnected() && !compositor.isConnecting())
        {
            compositor.open();
        }
        ask();
        nextQuestion.start();
    }
    else
    {
        nextQuestion.stop();
    }
    emit watchingChanged();
}

void ProgramRules::ask()
{
    if (!compositor.isConnected())
    {
        return;
    }
    compositor.request("program-rules/hung", {}, [this](const QJsonObject& answer) {
        QStringList names;
        for (const QJsonValue& name : answer.value("app-ids").toArray())
        {
            names.append(name.toString());
        }
        if (names != hungPrograms)
        {
            hungPrograms = names;
            emit hungChanged();
        }
    });
}

void ProgramRules::setAssigned(const QVariantMap& assigned)
{
    if (assigned == assignedPrograms)
    {
        return;
    }
    assignedPrograms = assigned;
    assignedSent = false;
    sendAssigned();
    emit assignedChanged();
}

void ProgramRules::sendAssigned()
{
    // Nothing assigned is what the compositor starts with.
    if (assignedSent || !compositor.isConnected())
    {
        return;
    }
    assignedSent = true;
    QJsonObject programs;
    for (auto program = assignedPrograms.cbegin(); program != assignedPrograms.cend(); ++program)
    {
        programs[program.key()] = QJsonValue::fromVariant(program.value());
    }
    compositor.request("program-rules/assign", QJsonObject{{"programs", programs}}, [](const QJsonObject&) {});
}
