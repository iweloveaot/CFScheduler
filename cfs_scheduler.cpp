#include "cfs_scheduler.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

CFSScheduler::CFSScheduler(SchedulerConfig config) {
    setConfig(config);
}

void CFSScheduler::validateVruntime(double vruntime) const {
    if (!std::isfinite(vruntime) || vruntime < 0.0) {
        throw std::invalid_argument("vruntime must be finite and nonnegative");
    }
}

void CFSScheduler::validateEntity(const SchedulingEntity& entity) const {
    validateVruntime(entity.vruntime);
    if (entity.weight == 0) {
        throw std::invalid_argument("Task weight must be positive");
    }
}

std::uint64_t CFSScheduler::weightForNice(int nice) const {
    switch (nice) {
        case -2: return 2048;
        case -1: return 1536;
        case 0: return 1024;
        case 1: return 768;
        case 2: return 512;
        default: throw std::invalid_argument("nice must be between -2 and 2");
    }
}

void CFSScheduler::enqueueNew(PID id, SchedulingEntity& entity) {
    validateEntity(entity);
    runQueue.enqueue({minimumVruntime, id});
    entity.vruntime = minimumVruntime;
}

void CFSScheduler::enqueueWoken(PID id, SchedulingEntity& entity) {
    validateEntity(entity);
    double vruntime = std::max(entity.vruntime, minimumVruntime);
    runQueue.enqueue({vruntime, id});
    entity.vruntime = vruntime;
}

void CFSScheduler::requeue(PID id, const SchedulingEntity& entity) {
    validateEntity(entity);
    runQueue.enqueue({entity.vruntime, id});
}

bool CFSScheduler::removeReady(PID id, const SchedulingEntity& entity) {
    validateEntity(entity);
    return runQueue.erase({entity.vruntime, id});
}

std::optional<PID> CFSScheduler::pickNext() {
    return runQueue.popMin();
}

void CFSScheduler::accountCpuTick(SchedulingEntity& entity) {
    validateEntity(entity);
    if (entity.sumExecRuntime == std::numeric_limits<Tick>::max()) {
        throw std::overflow_error("Task CPU time overflow");
    }

    double nextVruntime = entity.vruntime + 1024.0 / entity.weight;
    if (!std::isfinite(nextVruntime) || nextVruntime <= entity.vruntime) {
        throw std::overflow_error("vruntime cannot be increased accurately");
    }

    // Меняем оба счётчика только после проверок.
    ++entity.sumExecRuntime;
    entity.vruntime = nextVruntime;
}

void CFSScheduler::updateMinVruntime(std::optional<double> currentVruntime) {
    if (currentVruntime.has_value()) {
        validateVruntime(*currentVruntime);
    }

    std::optional<SchedulingKey> first = runQueue.peekMin();
    std::optional<double> candidate = currentVruntime;
    if (first.has_value()) {
        if (!candidate.has_value() || first->vruntime < *candidate) {
            candidate = first->vruntime;
        }
    }

    if (candidate.has_value()) {
        minimumVruntime = std::max(minimumVruntime, *candidate);
    }
}

Tick CFSScheduler::idealRuntime(std::uint64_t weight, std::size_t nrRunning,
                               std::uint64_t totalWeight) const {
    if (nrRunning == 0 || weight == 0 || totalWeight == 0 || weight > totalWeight) {
        throw std::invalid_argument("Invalid runnable task count or weights");
    }

    const Tick maxTick = std::numeric_limits<Tick>::max();
    if (nrRunning > maxTick / schedulerConfig.minGranularity) {
        throw std::overflow_error("Scheduling period overflow");
    }

    Tick period = std::max(schedulerConfig.targetLatency,
                           nrRunning * schedulerConfig.minGranularity);

    
    long double weighted = static_cast<long double>(period) * weight / totalWeight;
    long double rounded = std::ceil(weighted);

    if (rounded >= std::ldexp(1.0L, std::numeric_limits<Tick>::digits)) {
        throw std::overflow_error("Task CPU budget overflow");
    }

    return std::max(schedulerConfig.minGranularity, static_cast<Tick>(rounded));
}

bool CFSScheduler::shouldPreemptOnWakeup(double currentVruntime,
                                        double wakingVruntime) const {
    validateVruntime(currentVruntime);
    validateVruntime(wakingVruntime);
    return currentVruntime - wakingVruntime > schedulerConfig.wakeupGranularity;
}

void CFSScheduler::setConfig(SchedulerConfig config) {
    if (config.targetLatency == 0 || config.minGranularity == 0) {
        throw std::invalid_argument("Latency and minimum granularity must be positive");
    }
    if (!std::isfinite(config.wakeupGranularity) || config.wakeupGranularity < 0.0) {
        throw std::invalid_argument("Wakeup granularity must be finite and nonnegative");
    }
    schedulerConfig = config;
}

const SchedulerConfig& CFSScheduler::config() const {
    return schedulerConfig;
}

double CFSScheduler::minVruntime() const {
    return minimumVruntime;
}

const RunQueue& CFSScheduler::readyQueue() const {
    return runQueue;
}
