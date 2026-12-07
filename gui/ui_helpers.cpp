#include "ui_helpers.h"

#include <QStringList>

QString ui::number(Tick value) {
    return QString::number(static_cast<qulonglong>(value));
}

bool ui::parseTick(const QString& text, Tick& value) {
    QString input = text.trimmed();
    if (input.isEmpty()) {
        return false;
    }
    for (QChar symbol : input) {
        if (symbol < QLatin1Char('0') || symbol > QLatin1Char('9')) {
            return false;
        }
    }
    bool valid = false;
    qulonglong parsed = input.toULongLong(&valid);
    if (valid) {
        value = static_cast<Tick>(parsed);
    }
    return valid;
}

QString ui::stateName(Task::State state) {
    switch (state) {
        case Task::State::NEW: return QStringLiteral("NEW — новая");
        case Task::State::READY: return QStringLiteral("READY — готова");
        case Task::State::RUNNING: return QStringLiteral("RUNNING — на CPU");
        case Task::State::BLOCKED: return QStringLiteral("BLOCKED — блокировка");
        case Task::State::TERMINATED: return QStringLiteral("TERMINATED — завершена");
    }
    return QString();
}

QString ui::burstDescription(const Task& task) {
    QStringList result;
    for (const Burst& burst : task.burstList()) {
        QString kind = QStringLiteral("CPU");
        if (burst.kind == Burst::Kind::IO) {
            kind = QStringLiteral("IO");
        }
        result.append(kind + QStringLiteral(" ") + number(burst.interspace));
    }
    return result.join(QStringLiteral(" → "));
}

QString ui::optionalTime(std::optional<Tick> value) {
    if (!value.has_value()) {
        return QStringLiteral("—");
    }
    return number(*value);
}
