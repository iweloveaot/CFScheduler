#ifndef SCHEDULER_UI_HELPERS_H
#define SCHEDULER_UI_HELPERS_H

#include <QString>
#include "task.h"

namespace ui {
    QString number(Tick value);
    bool parseTick(const QString& text, Tick& value);
    QString stateName(Task::State state);
    QString burstDescription(const Task& task);
    QString optionalTime(std::optional<Tick> value);
}

#endif
