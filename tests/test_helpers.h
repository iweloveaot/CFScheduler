#ifndef SCHEDULER_TEST_HELPERS_H
#define SCHEDULER_TEST_HELPERS_H

#include "test_framework.h"
#include "../simulator.h"
#include <iomanip>
#include <limits>
#include <sstream>

DynamicArray<Burst> cpuOnly(Tick duration) {
    Burst items[] = {{Burst::Kind::CPU, duration}};
    return DynamicArray<Burst>(items, 1);
}

DynamicArray<Burst> ioBursts(Tick cpu = 2, Tick io = 3, Tick lastCpu = 1) {
    Burst items[] = {{Burst::Kind::CPU, cpu}, {Burst::Kind::IO, io}, {Burst::Kind::CPU, lastCpu}};
    return DynamicArray<Burst>(items, 3);
}

// Сравниваем всё доступное состояние до и после отклонённой команды.
std::string simulator_snapshot(const Simulator& simulator) {
    std::ostringstream stream;
    stream << std::setprecision(std::numeric_limits<double>::max_digits10);
    stream << simulator.now() << ' ' << simulator.minVruntime() << ' ';
    if (simulator.currentTaskId().has_value()) {
        stream << *simulator.currentTaskId();
    } else {
        stream << "IDLE";
    }
    const SchedulerConfig& config = simulator.config();
    stream << ' ' << config.targetLatency << ' ' << config.minGranularity << ' '
           << config.wakeupGranularity;
    for (const Task& task : simulator.tasks()) {
        const TaskStats& stats = task.statistics();
        stream << '\n' << task.id() << ' ' << std::quoted(task.taskName()) << ' '
               << static_cast<int>(task.currentState()) << ' ' << task.niceValue() << ' '
               << task.currentBurstIndex() << ' ' << task.remainingCpuTime() << ' '
               << task.scheduling().vruntime << ' ' << task.scheduling().weight << ' '
               << task.scheduling().sumExecRuntime << ' ' << stats.startTime << ' '
               << stats.timeInReadiness << ' ';
        if (task.ioWakeTick().has_value()) stream << *task.ioWakeTick();
        stream << ' ';
        if (stats.firstRuntime.has_value()) stream << *stats.firstRuntime;
        stream << ' ';
        if (stats.terminateTime.has_value()) stream << *stats.terminateTime;
        stream << ' ';
        if (stats.reason.has_value()) stream << static_cast<int>(*stats.reason);
        for (const Burst& burst : task.burstList()) {
            stream << ' ' << static_cast<int>(burst.kind) << ':' << burst.interspace;
        }
    }
    for (const SchedulingKey& key : simulator.readyQueue().orderedKeys()) {
        stream << "\nREADY " << key.vruntime << ' ' << key.id;
    }
    stream << "\nBUSY " << simulator.stats().busyTicks << ' '
           << simulator.stats().contextSwitches;
    return stream.str();
}

void checkInvariants(const Simulator& simulator) {
    DynamicArray<SchedulingKey> keys = simulator.readyQueue().orderedKeys();
    std::size_t readyCount = 0;
    std::size_t runningCount = 0;
    Tick cpuTime = 0;
    PID expectedId = 1;
    for (const Task& task : simulator.tasks()) {
        ASSERT_TRUE(task.id() == expectedId);
        ++expectedId;
        ASSERT_TRUE(simulator.findTask(task.id()) == &task);
        ASSERT_TRUE(std::isfinite(task.scheduling().vruntime));
        ASSERT_TRUE(task.scheduling().weight > 0);
        cpuTime += task.scheduling().sumExecRuntime;
        std::size_t occurrences = 0;
        for (const SchedulingKey& key : keys) {
            if (key.id == task.id()) {
                ++occurrences;
                ASSERT_TRUE(key.vruntime == task.scheduling().vruntime);
            }
        }
        if (task.currentState() == Task::State::READY) {
            ++readyCount;
            ASSERT_TRUE(occurrences == 1);
        } else {
            ASSERT_TRUE(occurrences == 0);
        }
        if (task.currentState() == Task::State::RUNNING) {
            ++runningCount;
            ASSERT_TRUE(simulator.currentTaskId() == task.id());
        }
        if (task.currentState() == Task::State::TERMINATED) {
            ASSERT_TRUE(task.statistics().terminateTime.has_value());
            ASSERT_TRUE(task.statistics().reason.has_value());
            ASSERT_TRUE(!task.ioWakeTick().has_value());
        }
    }
    ASSERT_TRUE(readyCount == static_cast<std::size_t>(keys.GetSize()));
    ASSERT_TRUE(readyCount == simulator.readyQueue().size());
    ASSERT_TRUE(runningCount <= 1);
    ASSERT_TRUE(simulator.currentTaskId().has_value() == (runningCount == 1));
    ASSERT_TRUE(cpuTime == simulator.stats().busyTicks);
    ASSERT_TRUE(simulator.stats().busyTicks <= simulator.now());
    for (int i = 1; i < keys.GetSize(); ++i) {
        ASSERT_TRUE(keys.Get(i - 1).vruntime < keys.Get(i).vruntime ||
               (keys.Get(i - 1).vruntime == keys.Get(i).vruntime && keys.Get(i - 1).id < keys.Get(i).id));
    }
}


void exerciseMixedCommands(Simulator& simulator) {
    for (int step = 0; step < 240; ++step) {
        if (step % 11 == 0) {
            simulator.createTask("mixed", step % 5 - 2,
                ioBursts(3, 2, 4));
        }
        PID id = static_cast<PID>(step) % static_cast<PID>(simulator.tasks().GetSize()) + 1;
        const Task* task = simulator.findTask(id);
        switch (step % 7) {
            case 0:
                if (task->currentState() == Task::State::READY ||
                    task->currentState() == Task::State::RUNNING) {
                    simulator.blockTask(id);
                }
                break;
            case 1:
                if (task->currentState() == Task::State::BLOCKED &&
                    !task->ioWakeTick().has_value()) {
                    simulator.unblockTask(id);
                }
                break;
            case 2:
                if (task->currentState() != Task::State::TERMINATED) {
                    simulator.setNice(id, step % 5 - 2);
                }
                break;
            case 3:
                if (task->currentState() != Task::State::TERMINATED) {
                    simulator.killTask(id);
                }
                break;
            case 4: simulator.setConfig({6, 1, 0.5}); break;
            case 5: simulator.setConfig({12, 2, 1.0}); break;
            case 6: break;
        }
        checkInvariants(simulator);
        double previousMinimum = simulator.minVruntime();
        simulator.tick();
        ASSERT_TRUE(simulator.minVruntime() >= previousMinimum);
        checkInvariants(simulator);
    }
    for (const Task& task : simulator.tasks()) {
        if (task.currentState() == Task::State::BLOCKED && !task.ioWakeTick().has_value()) {
            simulator.unblockTask(task.id());
        }
    }
    ASSERT_TRUE(simulator.runUntilDone() == RunResult::Completed);
    checkInvariants(simulator);
}


#endif

