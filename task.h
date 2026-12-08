#ifndef SCHEDULER_TASK_H
#define SCHEDULER_TASK_H

#include <cstdint>
#include <cstddef>
#include <string>
#include "lib/dynamic_array.h"
#include <limits>
#include <optional>
#include <stdexcept>

using Tick = std::uint64_t;
using PID = std::uint64_t;

struct Burst {
    enum struct Kind {CPU, IO};

    Kind kind;
    Tick interspace;
};

struct SchedulingEntity {
    double vruntime = 0.0;
    std::uint64_t weight = 1024;
    Tick sumExecRuntime = 0;
};

struct SchedulingKey {
    double vruntime;
    PID id;
};

struct TaskStats {
    enum struct Reason {Completed, Killed};

    Tick startTime = 0;
    std::optional<Tick> firstRuntime;
    std::optional<Tick> terminateTime;
    Tick timeInReadiness = 0;
    std::optional<Reason> reason;
};

class Task {
    public:
        enum struct State {NEW, READY, RUNNING, BLOCKED, TERMINATED};

    private:
        friend class Simulator;

        PID TaskID = 0;
        std::string name = "";
        State state = State::NEW;
        int nice = 0;
        DynamicArray<Burst> bursts;

        int curr_burst = 0;
        Tick timeLastForCPU = 0;
        std::optional<Tick> wakeTick;

        SchedulingEntity shedEntity;
        TaskStats stats;
    
    public:
        Task() = default;
        
        Task(PID id, std::string name, int nice, const DynamicArray<Burst>& bursts) : TaskID(id), name(name), nice(nice), bursts(bursts) {
            if (id == 0 || name.empty() || nice < -2 || nice > 2 || bursts.IsEmpty()) {
                throw std::invalid_argument("Invalid task parameters");
            }
            if (bursts.GetSize() % 2 == 0) {
                throw std::invalid_argument("Bursts must follow CPU (IO CPU)*");
            }
            for (int i = 0; i < bursts.GetSize(); ++i) {
                Burst::Kind expected = Burst::Kind::CPU;
                if (i % 2 == 1) {
                    expected = Burst::Kind::IO;
                }
                if (bursts.Get(i).kind != expected || bursts.Get(i).interspace == 0) {
                    throw std::invalid_argument("Invalid burst kind or duration");
                }
            }
            timeLastForCPU = bursts.Get(0).interspace;
        } 

        bool consumeCpuTick() {
            if (state != State::RUNNING || timeLastForCPU == 0) {
                throw std::logic_error("Task cannot consume a CPU tick");
            }
            --timeLastForCPU;
            return timeLastForCPU == 0;
        }

        bool hasNextBurst() const {
            return (curr_burst + 1 < bursts.GetSize());
        }

        void startIO(Tick boundary) {
            if (state != State::RUNNING || timeLastForCPU != 0 || !hasNextBurst() ||
                bursts.Get(curr_burst + 1).kind != Burst::Kind::IO) {
                throw std::logic_error("Task cannot start IO");
            }
            Tick duration = bursts.Get(curr_burst + 1).interspace;
            if (duration > std::numeric_limits<Tick>::max() - boundary) {
                throw std::overflow_error("IO wake time overflow");
            }
            ++curr_burst;
            wakeTick = boundary + duration;
        }

        void finishIO() {
            if (state != State::BLOCKED || !wakeTick.has_value() || !hasNextBurst() ||
                bursts.Get(curr_burst).kind != Burst::Kind::IO ||
                bursts.Get(curr_burst + 1).kind != Burst::Kind::CPU) {
                throw std::logic_error("Task cannot finish IO");
            }
            ++curr_burst;
            timeLastForCPU = bursts.Get(curr_burst).interspace;
            wakeTick.reset();
        }

        PID id() const { return TaskID; }
        const std::string& taskName() const { return name; }
        State currentState() const { return state; }
        int niceValue() const { return nice; }
        const DynamicArray<Burst>& burstList() const { return bursts; }
        std::size_t currentBurstIndex() const { return curr_burst; }
        Tick remainingCpuTime() const { return timeLastForCPU; }
        std::optional<Tick> ioWakeTick() const { return wakeTick; }
        const SchedulingEntity& scheduling() const { return shedEntity; }
        const TaskStats& statistics() const { return stats; }

        Tick remainingIoTime(Tick now) const {
            if (!wakeTick.has_value() || *wakeTick <= now) {
                return 0;
            }
            return *wakeTick - now;
        }
};

#endif
