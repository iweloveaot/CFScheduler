#ifndef _SCHEDULER_CFS_SCHEDULER_H_
#define _SCHEDULER_CFS_SCHEDULER_H_

#include "run_queue.h"

struct SchedulerConfig {
    Tick targetLatency = 12;
    Tick minGranularity = 2;
    double wakeupGranularity = 1.0;
};

class CFSScheduler {
private:
    RunQueue runQueue;
    SchedulerConfig schedulerConfig;
    double minimumVruntime = 0.0;

    void validateVruntime(double vruntime) const;
    void validateEntity(const SchedulingEntity& entity) const;

public:
    explicit CFSScheduler(SchedulerConfig config = SchedulerConfig{});

    std::uint64_t weightForNice(int nice) const;
    void enqueueNew(PID id, SchedulingEntity& entity);
    void enqueueWoken(PID id, SchedulingEntity& entity);
    void requeue(PID id, const SchedulingEntity& entity);
    bool removeReady(PID id, const SchedulingEntity& entity);
    std::optional<PID> pickNext();

    void accountCpuTick(SchedulingEntity& entity);
    void updateMinVruntime(std::optional<double> currentVruntime);

    Tick idealRuntime(std::uint64_t weight, std::size_t nrRunning,
                      std::uint64_t totalWeight) const;
    bool shouldPreemptOnWakeup(double currentVruntime, double wakingVruntime) const;

    void setConfig(SchedulerConfig config);
    const SchedulerConfig& config() const;
    double minVruntime() const;
    const RunQueue& readyQueue() const;
};

#endif
