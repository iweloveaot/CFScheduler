#ifndef _SCHEDULER_CPU_H_
#define _SCHEDULER_CPU_H_

#include <stdexcept>
#include <optional>

#include "task.h"

class CPU {
private:
    std::optional<PID> currentId;

public:
    std::optional<PID> current() const {
        return currentId;
    }

    bool idle() const {
        return !currentId.has_value();
    }

    void dispatch(PID id) {
        if (!idle()) {
            throw std::logic_error("CPU is already occupied");
        }
        if (id == 0) {
            throw std::invalid_argument("PID must be positive");
        }
        currentId = id;
    }

    void release() {
        currentId.reset();
    }
};

#endif
