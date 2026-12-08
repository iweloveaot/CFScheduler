#include "simulator.h"

#include <limits>
#include <stdexcept>

Simulator::Simulator(SchedulerConfig config) : scheduler(config) {
}

const Task* Simulator::findTask(PID id) const {
    if (id == 0 || id > static_cast<PID>(taskList.GetSize())) {
        return nullptr;
    }
    return &taskList.Get(static_cast<int>(id) - 1);
}

Task& Simulator::requireTask(PID id) {
    if (findTask(id) == nullptr) {
        throw std::invalid_argument("Unknown PID");
    }
    return taskList.Get(static_cast<int>(id) - 1);
}

PID Simulator::createTask(const std::string& name, int nice,
                          const DynamicArray<Burst>& bursts) {
    std::uint64_t weight = scheduler.weightForNice(nice);
    if (taskList.GetSize() == std::numeric_limits<int>::max()) {
        throw std::overflow_error("PID overflow");
    }
    PID id = static_cast<PID>(taskList.GetSize()) + 1;
    Task task(id, name, nice, bursts);
    task.shedEntity.weight = weight;
    task.stats.startTime = currentTime;
    taskList.Append(task);

    try {
        scheduler.enqueueNew(id, taskList.Get(taskList.GetSize() - 1).shedEntity);
    } catch (...) {
        // Удаляется только неудавшаяся новая запись. PID остаётся свободным.
        taskList.RemoveLast();
        throw;
    }
    taskList.Get(taskList.GetSize() - 1).state = Task::State::READY;
    refreshMinVruntime();
    return id;
}

void Simulator::setNice(PID id, int nice) {
    Task& task = requireTask(id);
    if (task.state == Task::State::TERMINATED) {
        throw std::logic_error("Cannot change nice of a terminated task");
    }
    std::uint64_t weight = scheduler.weightForNice(nice);
    task.nice = nice;
    task.shedEntity.weight = weight;
}

void Simulator::blockTask(PID id) {
    Task& task = requireTask(id);
    if (task.state != Task::State::READY && task.state != Task::State::RUNNING) {
        throw std::logic_error("Only READY or RUNNING tasks can be blocked manually");
    }
    if (task.state == Task::State::READY) {
        if (!scheduler.removeReady(id, task.shedEntity)) {
            throw std::logic_error("READY task is missing from RunQueue");
        }
    } else {
        cpu.release();
        runtimeSinceDispatch = 0;
    }
    task.state = Task::State::BLOCKED;
    task.wakeTick.reset();
    refreshMinVruntime();
}

void Simulator::unblockTask(PID id) {
    Task& task = requireTask(id);
    if (task.state != Task::State::BLOCKED || task.wakeTick.has_value()) {
        throw std::logic_error("Only a manually blocked task can be unblocked");
    }
    pendingWoken.Append(id);
    try {
        scheduler.enqueueWoken(id, task.shedEntity);
    } catch (...) {
        pendingWoken.RemoveLast();
        throw;
    }
    task.state = Task::State::READY;
    refreshMinVruntime();
}

void Simulator::killTask(PID id) {
    Task& task = requireTask(id);
    if (task.state == Task::State::TERMINATED) {
        throw std::logic_error("Task is already terminated");
    }
    if (task.state == Task::State::READY) {
        if (!scheduler.removeReady(id, task.shedEntity)) {
            throw std::logic_error("READY task is missing from RunQueue");
        }
    } else if (task.state == Task::State::RUNNING) {
        cpu.release();
        runtimeSinceDispatch = 0;
    }
    task.state = Task::State::TERMINATED;
    task.wakeTick.reset();
    task.stats.terminateTime = currentTime;
    task.stats.reason = TaskStats::Reason::Killed;
    refreshMinVruntime();
}

void Simulator::refreshMinVruntime() {
    std::optional<double> currentVruntime;
    if (!cpu.idle()) {
        currentVruntime = requireTask(*cpu.current()).shedEntity.vruntime;
    }
    scheduler.updateMinVruntime(currentVruntime);
}

void Simulator::wakeDueTasks() {
    // Вектор хранит задачи в порядке PID. Границу между пробуждениями не меняем.
    for (Task& task : taskList) {
        if (task.state == Task::State::BLOCKED && task.wakeTick.has_value() &&
            *task.wakeTick <= currentTime) {
            pendingWoken.Append(task.TaskID);
            scheduler.enqueueWoken(task.TaskID, task.shedEntity);
            task.finishIO();
            task.state = Task::State::READY;
        }
    }
    refreshMinVruntime();
}

void Simulator::dispatchNext() {
    if (!cpu.idle()) {
        return;
    }
    std::optional<PID> next = scheduler.pickNext();
    if (!next.has_value()) {
        return;
    }
    Task& task = requireTask(*next);
    cpu.dispatch(*next);
    task.state = Task::State::RUNNING;
    runtimeSinceDispatch = 0;
    if (!task.stats.firstRuntime.has_value()) {
        task.stats.firstRuntime = currentTime;
    }
    refreshMinVruntime();
}

void Simulator::preemptCurrent() {
    Task& task = requireTask(*cpu.current());
    scheduler.requeue(task.TaskID, task.shedEntity);
    task.state = Task::State::READY;
    cpu.release();
    runtimeSinceDispatch = 0;
    refreshMinVruntime();
}

void Simulator::finishCurrentCpuBurst() {
    Task& task = requireTask(*cpu.current());
    if (task.hasNextBurst()) {
        task.startIO(currentTime);
        task.state = Task::State::BLOCKED;
    } else {
        task.state = Task::State::TERMINATED;
        task.stats.terminateTime = currentTime;
        task.stats.reason = TaskStats::Reason::Completed;
    }
    cpu.release();
    runtimeSinceDispatch = 0;
    refreshMinVruntime();
}

std::optional<Tick> Simulator::budgetForNextTick(Tick boundary) const {
    if (cpu.idle()) {
        return std::nullopt;
    }
    const Task& current = *findTask(*cpu.current());
    if (current.timeLastForCPU == 1) {
        return std::nullopt; // Завершение CPU-burst важнее вытеснения.
    }

    std::size_t count = 0;
    std::uint64_t totalWeight = 0;
    for (const Task& task : taskList) {
        bool due = task.state == Task::State::BLOCKED && task.wakeTick.has_value() &&
                   *task.wakeTick <= boundary;
        if (task.state == Task::State::READY || task.state == Task::State::RUNNING || due) {
            if (task.shedEntity.weight > std::numeric_limits<std::uint64_t>::max() - totalWeight) {
                throw std::overflow_error("Total task weight overflow");
            }
            totalWeight += task.shedEntity.weight;
            ++count;
        }
    }
    if (count < 2) {
        return std::nullopt;
    }
    return scheduler.idealRuntime(current.shedEntity.weight, count, totalWeight);
}

void Simulator::tick() {
    if (currentTime == std::numeric_limits<Tick>::max()) {
        throw std::overflow_error("Simulation time overflow");
    }
    Tick boundary = currentTime + 1;
    std::optional<PID> executed = cpu.current();
    std::optional<Tick> budget = budgetForNextTick(boundary);
    SchedulingEntity nextEntity;

    // Проверяем арифметику до продвижения времени и изменения задач.
    if (executed.has_value()) {
        const Task& task = *findTask(*executed);
        nextEntity = task.shedEntity;
        scheduler.accountCpuTick(nextEntity);
        if (task.timeLastForCPU == 1 && task.hasNextBurst()) {
            Tick ioDuration = task.bursts.Get(task.curr_burst + 1).interspace;
            if (ioDuration > std::numeric_limits<Tick>::max() - boundary) {
                throw std::overflow_error("IO wake time overflow");
            }
        }
    }

    DynamicArray<PID> waiting;
    for (const Task& task : taskList) {
        if (task.state == Task::State::READY) {
            waiting.Append(task.TaskID);
        }
    }

    currentTime = boundary;
    wakeDueTasks();

    if (executed.has_value()) {
        Task& task = requireTask(*executed);
        bool finished = task.consumeCpuTick();
        task.shedEntity = nextEntity;
        ++runtimeSinceDispatch;
        refreshMinVruntime();
        if (finished) {
            finishCurrentCpuBurst();
        }
    }

    if (!cpu.idle() && !scheduler.readyQueue().empty()) {
        bool preempt = budget.has_value() && runtimeSinceDispatch >= *budget;
        const Task& current = requireTask(*cpu.current());
        for (PID id : pendingWoken) {
            const Task& waking = requireTask(id);
            if (waking.state == Task::State::READY &&
                scheduler.shouldPreemptOnWakeup(current.shedEntity.vruntime,
                                                 waking.shedEntity.vruntime)) {
                preempt = true;
            }
        }
        if (preempt) {
            preemptCurrent();
        }
    }
    pendingWoken.Clear();
    dispatchNext();

    for (PID id : waiting) {
        ++requireTask(id).stats.timeInReadiness;
    }
    if (executed.has_value()) {
        ++busyTicks;
        if (previousExecutedId.has_value() && previousExecutedId != executed) {
            ++contextSwitches;
        }
    }
    previousExecutedId = executed;
}

void Simulator::run(Tick count) {
    if (count > std::numeric_limits<Tick>::max() - currentTime) {
        throw std::overflow_error("Simulation time overflow");
    }
    for (Tick i = 0; i < count; ++i) {
        tick();
    }
}

RunResult Simulator::runUntilDone() {
    while (true) {
        bool unfinished = false;
        bool canProgress = false;
        for (const Task& task : taskList) {
            if (task.state != Task::State::TERMINATED) {
                unfinished = true;
                if (task.state == Task::State::READY || task.state == Task::State::RUNNING ||
                    task.wakeTick.has_value()) {
                    canProgress = true;
                }
            }
        }
        if (!unfinished) {
            return RunResult::Completed;
        }
        if (!canProgress) {
            return RunResult::ManuallyBlocked;
        }
        tick();
    }
}

void Simulator::setConfig(SchedulerConfig config) { scheduler.setConfig(config); }
const DynamicArray<Task>& Simulator::tasks() const { return taskList; }
const RunQueue& Simulator::readyQueue() const { return scheduler.readyQueue(); }
std::optional<PID> Simulator::currentTaskId() const { return cpu.current(); }
Tick Simulator::now() const { return currentTime; }
const SchedulerConfig& Simulator::config() const { return scheduler.config(); }
double Simulator::minVruntime() const { return scheduler.minVruntime(); }

SimulatorStats Simulator::stats() const {
    SimulatorStats result;
    result.totalTicks = currentTime;
    result.busyTicks = busyTicks;
    result.contextSwitches = contextSwitches;
    result.createdTasks = taskList.GetSize();
    if (currentTime > 0) {
        result.cpuUtilization = 100.0 * busyTicks / currentTime;
    }

    long double waiting = 0.0L;
    long double response = 0.0L;
    long double turnaround = 0.0L;
    std::size_t dispatched = 0;
    for (const Task& task : taskList) {
        switch (task.state) {
            case Task::State::READY: ++result.readyTasks; break;
            case Task::State::RUNNING: ++result.runningTasks; break;
            case Task::State::BLOCKED: ++result.blockedTasks; break;
            case Task::State::TERMINATED:
                if (task.stats.reason == TaskStats::Reason::Completed) {
                    ++result.completedTasks;
                    turnaround += *task.stats.terminateTime - task.stats.startTime;
                } else {
                    ++result.killedTasks;
                }
                break;
            case Task::State::NEW: break;
        }
        waiting += task.stats.timeInReadiness;
        if (task.stats.firstRuntime.has_value()) {
            response += *task.stats.firstRuntime - task.stats.startTime;
            ++dispatched;
        }
    }
    if (!taskList.IsEmpty()) {
        result.averageWaitingTime = static_cast<double>(waiting / taskList.GetSize());
    }
    if (dispatched > 0) {
        result.averageResponseTime = static_cast<double>(response / dispatched);
    }
    if (result.completedTasks > 0) {
        result.averageTurnaroundTime = static_cast<double>(turnaround / result.completedTasks);
    }
    return result;
}
