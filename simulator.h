#ifndef _SCHEDULER_SIMULATOR_H_
#define _SCHEDULER_SIMULATOR_H_

#include "cpu.h"
#include "cfs_scheduler.h"

enum class RunResult {
    Completed,
    ManuallyBlocked
};

struct SimulatorStats {
    Tick totalTicks = 0;
    Tick busyTicks = 0;
    Tick contextSwitches = 0;
    std::size_t createdTasks = 0;
    std::size_t readyTasks = 0;
    std::size_t runningTasks = 0;
    std::size_t blockedTasks = 0;
    std::size_t completedTasks = 0;
    std::size_t killedTasks = 0;
    double cpuUtilization = 0.0;
    double averageWaitingTime = 0.0;
    double averageResponseTime = 0.0;
    double averageTurnaroundTime = 0.0;
};

class Simulator {
private:
    DynamicArray<Task> taskList;
    CPU cpu;
    CFSScheduler scheduler;
    Tick currentTime = 0;
    Tick runtimeSinceDispatch = 0;
    Tick busyTicks = 0;
    Tick contextSwitches = 0;
    std::optional<PID> previousExecutedId;
    DynamicArray<PID> pendingWoken;

    Task& requireTask(PID id);
    void wakeDueTasks();
    void dispatchNext();
    void preemptCurrent();
    void finishCurrentCpuBurst();
    void refreshMinVruntime();
    std::optional<Tick> budgetForNextTick(Tick boundary) const;

public:
    explicit Simulator(SchedulerConfig config = SchedulerConfig{});

    PID createTask(const std::string& name, int nice, const DynamicArray<Burst>& bursts);
    const Task* findTask(PID id) const;
    void setNice(PID id, int nice);
    void blockTask(PID id);
    void unblockTask(PID id);
    void killTask(PID id);

    void tick();
    void run(Tick count);
    RunResult runUntilDone();
    void setConfig(SchedulerConfig config);

    const DynamicArray<Task>& tasks() const;
    const RunQueue& readyQueue() const;
    std::optional<PID> currentTaskId() const;
    Tick now() const;
    SimulatorStats stats() const;
    const SchedulerConfig& config() const;
    double minVruntime() const;
};

#endif
