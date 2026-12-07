#ifndef SCHEDULER_SIMULATOR_TESTS_H
#define SCHEDULER_SIMULATOR_TESTS_H

#include "test_helpers.h"

TEST_CASE(Simulator_DefaultCtor) {
    Simulator simulator;
    ASSERT_EQ(simulator.now(), 0);
    ASSERT_TRUE(simulator.tasks().empty());
    ASSERT_TRUE(simulator.readyQueue().empty());
    ASSERT_FALSE(simulator.currentTaskId().has_value());
    checkInvariants(simulator);
}

TEST_CASE(Simulator_CreateTask) {
    Simulator simulator;
    PID id = simulator.createTask("one", 0, cpuOnly(3));
    ASSERT_EQ(id, 1);
    ASSERT_EQ(simulator.findTask(id)->currentState(), Task::State::READY);
    ASSERT_EQ(simulator.readyQueue().size(), 1);
    ASSERT_EQ(simulator.now(), 0);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_CreateSequentialPids) {
    Simulator simulator;
    ASSERT_EQ(simulator.createTask("one", 0, cpuOnly(1)), 1);
    ASSERT_EQ(simulator.createTask("two", 0, cpuOnly(1)), 2);
}

TEST_CASE(Simulator_CreateTaskWeight) {
    Simulator simulator;
    simulator.createTask("heavy", -2, cpuOnly(1));
    ASSERT_EQ(simulator.findTask(1)->scheduling().weight, 2048);
}

TEST_CASE(Simulator_CreateAtCurrentTime) {
    Simulator simulator;
    simulator.run(3);
    simulator.createTask("one", 0, cpuOnly(1));
    ASSERT_EQ(simulator.findTask(1)->statistics().startTime, 3);
}

TEST_CASE(Simulator_FindExisting) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    ASSERT_NOT_NULL(simulator.findTask(1));
    ASSERT_EQ(simulator.findTask(1)->id(), 1);
}

TEST_CASE(Simulator_FindZero) {
    Simulator simulator;
    ASSERT_NULL(simulator.findTask(0));
}

TEST_CASE(Simulator_FindMissing) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    ASSERT_NULL(simulator.findTask(2));
}

TEST_CASE(Simulator_TickEmpty) {
    Simulator simulator;
    simulator.tick();
    ASSERT_EQ(simulator.now(), 1);
    ASSERT_EQ(simulator.stats().busyTicks, 0);
}

TEST_CASE(Simulator_RunEmpty) {
    Simulator simulator;
    simulator.run(3);
    ASSERT_EQ(simulator.now(), 3);
    ASSERT_EQ(simulator.stats().busyTicks, 0);
    ASSERT_FALSE(simulator.currentTaskId().has_value());
}

TEST_CASE(Simulator_RunZeroPreservesState) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    simulator.run(0);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_FirstTickOnlyDispatches) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 1);
    ASSERT_EQ(simulator.findTask(1)->statistics().firstRuntime, 1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 0);
    ASSERT_EQ(simulator.findTask(1)->remainingCpuTime(), 2);
}

TEST_CASE(Simulator_SecondTickExecutes) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.run(2);
    ASSERT_EQ(simulator.findTask(1)->remainingCpuTime(), 1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, 1.0);
}

TEST_CASE(Simulator_CompleteSingleTask) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->currentState(), Task::State::TERMINATED);
    ASSERT_EQ(simulator.findTask(1)->statistics().terminateTime, 3);
    ASSERT_EQ(simulator.findTask(1)->statistics().reason, TaskStats::Reason::Completed);
    ASSERT_FALSE(simulator.currentTaskId().has_value());
    checkInvariants(simulator);
}

TEST_CASE(Simulator_RunExactCountAfterCompletion) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    simulator.run(5);
    ASSERT_EQ(simulator.now(), 5);
    ASSERT_EQ(simulator.stats().busyTicks, 1);
}

TEST_CASE(Simulator_RunUntilDoneEmpty) {
    Simulator simulator;
    ASSERT_EQ(simulator.runUntilDone(), RunResult::Completed);
    ASSERT_EQ(simulator.now(), 0);
}

TEST_CASE(Simulator_RunUntilDoneCompletes) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    ASSERT_EQ(simulator.runUntilDone(), RunResult::Completed);
    ASSERT_EQ(simulator.now(), 3);
}

TEST_CASE(Simulator_RunUntilDoneManualPause) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.blockTask(1);
    ASSERT_EQ(simulator.runUntilDone(), RunResult::ManuallyBlocked);
    ASSERT_EQ(simulator.now(), 0);
}

TEST_CASE(Simulator_RunUntilDoneMixedBlocked) {
    Simulator simulator;
    simulator.createTask("paused", 0, cpuOnly(2));
    simulator.createTask("active", 0, cpuOnly(1));
    simulator.blockTask(1);
    ASSERT_EQ(simulator.runUntilDone(), RunResult::ManuallyBlocked);
    ASSERT_EQ(simulator.findTask(2)->currentState(), Task::State::TERMINATED);
    ASSERT_EQ(simulator.now(), 2);
}

TEST_CASE(Simulator_EqualWeightBudgets) {
    Simulator simulator;
    for (int i = 0; i < 3; ++i) simulator.createTask("equal", 0, cpuOnly(30));
    simulator.run(13);
    for (const Task& task : simulator.tasks()) ASSERT_EQ(task.scheduling().sumExecRuntime, 4);
    ASSERT_EQ(simulator.stats().contextSwitches, 2);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_DifferentWeightBudgets) {
    Simulator simulator;
    simulator.createTask("heavy", 0, cpuOnly(30));
    simulator.createTask("light", 2, cpuOnly(30));
    simulator.run(13);
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 8);
    ASSERT_EQ(simulator.findTask(2)->scheduling().sumExecRuntime, 4);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, 8.0);
    ASSERT_EQ(simulator.findTask(2)->scheduling().vruntime, 8.0);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_ManyTaskBudgets) {
    Simulator simulator;
    for (int i = 0; i < 10; ++i) simulator.createTask("equal", 0, cpuOnly(30));
    simulator.run(21);
    for (const Task& task : simulator.tasks()) ASSERT_EQ(task.scheduling().sumExecRuntime, 2);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_NoCompetitorKeepsCpu) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(30));
    simulator.run(20);
    ASSERT_EQ(simulator.currentTaskId(), 1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 19);
    ASSERT_EQ(simulator.stats().contextSwitches, 0);
}

TEST_CASE(Simulator_IoStartsAtCpuEnd) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->currentState(), Task::State::BLOCKED);
    ASSERT_EQ(simulator.findTask(1)->ioWakeTick(), 6);
    ASSERT_TRUE(simulator.readyQueue().empty());
    ASSERT_FALSE(simulator.currentTaskId().has_value());
    checkInvariants(simulator);
}

TEST_CASE(Simulator_IoDoesNotWakeEarly) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(5);
    ASSERT_EQ(simulator.findTask(1)->currentState(), Task::State::BLOCKED);
    ASSERT_EQ(simulator.findTask(1)->remainingIoTime(simulator.now()), 1);
    ASSERT_EQ(simulator.stats().busyTicks, 2);
}

TEST_CASE(Simulator_IoWakeAtBoundary) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(6);
    ASSERT_EQ(simulator.currentTaskId(), 1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 2);
    ASSERT_FALSE(simulator.findTask(1)->ioWakeTick().has_value());
    checkInvariants(simulator);
}

TEST_CASE(Simulator_IoTaskCompletes) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    ASSERT_EQ(simulator.runUntilDone(), RunResult::Completed);
    ASSERT_EQ(simulator.now(), 7);
    ASSERT_EQ(simulator.stats().busyTicks, 3);
    ASSERT_EQ(simulator.findTask(1)->statistics().terminateTime, 7);
}

TEST_CASE(Simulator_SimultaneousIoWake) {
    Simulator simulator;
    simulator.createTask("first", 0, {{Burst::Kind::CPU, 1}, {Burst::Kind::IO, 2}, {Burst::Kind::CPU, 1}});
    simulator.createTask("second", 0, {{Burst::Kind::CPU, 1}, {Burst::Kind::IO, 1}, {Burst::Kind::CPU, 1}});
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->ioWakeTick(), 4);
    ASSERT_EQ(simulator.findTask(2)->ioWakeTick(), 4);
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, simulator.findTask(2)->scheduling().vruntime);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_BlockReady) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.blockTask(1);
    ASSERT_EQ(simulator.findTask(1)->currentState(), Task::State::BLOCKED);
    ASSERT_FALSE(simulator.findTask(1)->ioWakeTick().has_value());
    ASSERT_TRUE(simulator.readyQueue().empty());
    ASSERT_EQ(simulator.now(), 0);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_BlockRunningPreservesRemainder) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.run(2);
    simulator.blockTask(1);
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->remainingCpuTime(), 3);
    ASSERT_FALSE(simulator.currentTaskId().has_value());
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 1);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_UnblockManual) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.blockTask(1);
    simulator.unblockTask(1);
    ASSERT_EQ(simulator.findTask(1)->currentState(), Task::State::READY);
    ASSERT_EQ(simulator.readyQueue().size(), 1);
    ASSERT_EQ(simulator.findTask(1)->remainingCpuTime(), 4);
    ASSERT_EQ(simulator.now(), 0);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_ResumeAfterManualPause) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.run(2);
    simulator.blockTask(1);
    simulator.run(3);
    simulator.unblockTask(1);
    simulator.runUntilDone();
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 4);
    ASSERT_EQ(simulator.stats().contextSwitches, 0);
}

TEST_CASE(Simulator_UnblockClampsVruntime) {
    Simulator simulator;
    simulator.createTask("paused", 0, cpuOnly(10));
    simulator.createTask("running", 0, cpuOnly(20));
    simulator.blockTask(1);
    simulator.run(6);
    ASSERT_EQ(simulator.minVruntime(), 5.0);
    simulator.unblockTask(1);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, 5.0);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_KillReady) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.killTask(1);
    ASSERT_TRUE(simulator.readyQueue().empty());
    ASSERT_EQ(simulator.findTask(1)->statistics().reason, TaskStats::Reason::Killed);
    ASSERT_EQ(simulator.findTask(1)->statistics().terminateTime, 0);
    ASSERT_EQ(simulator.tasks().size(), 1);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_KillRunning) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.run(2);
    simulator.killTask(1);
    ASSERT_FALSE(simulator.currentTaskId().has_value());
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 1);
    ASSERT_EQ(simulator.findTask(1)->statistics().terminateTime, 2);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_KillManuallyBlocked) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(4));
    simulator.blockTask(1);
    simulator.killTask(1);
    ASSERT_EQ(simulator.findTask(1)->currentState(), Task::State::TERMINATED);
    ASSERT_EQ(simulator.runUntilDone(), RunResult::Completed);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_KillIoBlocked) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(3);
    simulator.killTask(1);
    simulator.run(5);
    ASSERT_EQ(simulator.findTask(1)->statistics().reason, TaskStats::Reason::Killed);
    ASSERT_FALSE(simulator.findTask(1)->ioWakeTick().has_value());
    ASSERT_EQ(simulator.findTask(1)->scheduling().sumExecRuntime, 2);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_SetConfigNextTick) {
    Simulator simulator;
    for (int i = 0; i < 3; ++i) simulator.createTask("equal", 0, cpuOnly(30));
    simulator.run(2);
    simulator.setConfig({3, 1, 1.0});
    ASSERT_EQ(simulator.now(), 2);
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 2);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_AddTasksDuringExecution) {
    Simulator simulator;
    simulator.createTask("first", 0, cpuOnly(30));
    simulator.run(2);
    for (int i = 0; i < 200; ++i) simulator.createTask("added", i % 5 - 2, cpuOnly(2));
    ASSERT_EQ(simulator.currentTaskId(), 1);
    checkInvariants(simulator);
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().completedTasks, 201);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_NewTaskAtMinVruntime) {
    Simulator simulator;
    simulator.createTask("first", 0, cpuOnly(30));
    simulator.run(6);
    simulator.createTask("new", 0, cpuOnly(2));
    ASSERT_EQ(simulator.findTask(2)->scheduling().vruntime, 5.0);
}

TEST_CASE(Simulator_ZeroDurationStatistics) {
    Simulator simulator;
    ASSERT_EQ(simulator.stats().cpuUtilization, 0.0);
    ASSERT_EQ(simulator.stats().averageWaitingTime, 0.0);
    ASSERT_EQ(simulator.stats().averageResponseTime, 0.0);
    ASSERT_EQ(simulator.stats().averageTurnaroundTime, 0.0);
}

TEST_CASE(Simulator_WaitingCountsInitialIdle) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->statistics().timeInReadiness, 1);
}

TEST_CASE(Simulator_WaitingBeforeDispatch) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    simulator.createTask("two", 0, cpuOnly(1));
    simulator.runUntilDone();
    ASSERT_EQ(simulator.findTask(1)->statistics().timeInReadiness, 1);
    ASSERT_EQ(simulator.findTask(2)->statistics().timeInReadiness, 2);
    ASSERT_EQ(simulator.stats().averageWaitingTime, 1.5);
}

TEST_CASE(Simulator_IoTimeIsNotWaiting) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.runUntilDone();
    ASSERT_EQ(simulator.findTask(1)->statistics().timeInReadiness, 1);
}

TEST_CASE(Simulator_ManualPauseIsNotWaiting) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.blockTask(1);
    simulator.run(5);
    ASSERT_EQ(simulator.findTask(1)->statistics().timeInReadiness, 0);
}

TEST_CASE(Simulator_AverageResponse) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    simulator.createTask("two", 0, cpuOnly(1));
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().averageResponseTime, 1.5);
}

TEST_CASE(Simulator_AverageTurnaround) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    simulator.createTask("two", 0, cpuOnly(1));
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().averageTurnaroundTime, 2.5);
}

TEST_CASE(Simulator_KilledExcludedFromTurnaround) {
    Simulator simulator;
    simulator.createTask("killed", 0, cpuOnly(10));
    simulator.createTask("completed", 0, cpuOnly(1));
    simulator.killTask(1);
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().averageTurnaroundTime, 2.0);
    ASSERT_EQ(simulator.stats().killedTasks, 1);
    ASSERT_EQ(simulator.stats().completedTasks, 1);
}

TEST_CASE(Simulator_CpuUtilization) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(2));
    simulator.run(3);
    ASSERT_NEAR(simulator.stats().cpuUtilization, 200.0 / 3.0, 0.000001);
}

TEST_CASE(Simulator_ContextSwitchDifferentPids) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    simulator.createTask("two", 0, cpuOnly(1));
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().contextSwitches, 1);
}

TEST_CASE(Simulator_ContextSwitchAcrossIdle) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(1));
    simulator.runUntilDone();
    simulator.createTask("two", 0, cpuOnly(1));
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().contextSwitches, 0);
}

TEST_CASE(Simulator_ContextSwitchSamePidAfterIo) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.runUntilDone();
    ASSERT_EQ(simulator.stats().contextSwitches, 0);
}

TEST_CASE(Simulator_FirstDispatchTimeNotOverwritten) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.runUntilDone();
    ASSERT_EQ(simulator.findTask(1)->statistics().firstRuntime, 1);
}

TEST_CASE(Simulator_IoWakeOverflowPreservesState) {
    Simulator simulator;
    simulator.createTask("overflow", 0, {{Burst::Kind::CPU, 1},
        {Burst::Kind::IO, std::numeric_limits<Tick>::max()}, {Burst::Kind::CPU, 1}});
    simulator.tick();
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.tick(), std::overflow_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_PeriodOverflowPreservesState) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.createTask("two", 0, cpuOnly(3));
    simulator.tick();
    simulator.setConfig({12, std::numeric_limits<Tick>::max(), 1.0});
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.tick(), std::overflow_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_RunTimeOverflowPreservesState) {
    Simulator simulator;
    simulator.tick();
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.run(std::numeric_limits<Tick>::max()), std::overflow_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_MixedCommandsInvariants) {
    Simulator simulator;
    exerciseMixedCommands(simulator);
}

TEST_CASE(Simulator_Repeatability) {
    Simulator first;
    Simulator second;
    exerciseMixedCommands(first);
    exerciseMixedCommands(second);
    ASSERT_EQ(simulator_snapshot(first), simulator_snapshot(second));
}

TEST_CASE(Simulator_WakeupAboveThreshold) {
    Simulator simulator({12, 2, 2.0});
    simulator.createTask("running", 0, cpuOnly(30));
    simulator.createTask("sleeper", 0, cpuOnly(30));
    simulator.createTask("competitor", 0, cpuOnly(30));
    simulator.blockTask(2);
    simulator.run(3);
    simulator.unblockTask(2);
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 2);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_WakeupAtThreshold) {
    Simulator simulator({12, 2, 3.0});
    simulator.createTask("running", 0, cpuOnly(30));
    simulator.createTask("sleeper", 0, cpuOnly(30));
    simulator.createTask("competitor", 0, cpuOnly(30));
    simulator.blockTask(2);
    simulator.run(3);
    simulator.unblockTask(2);
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 1);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_StaleWakeupKilled) {
    Simulator simulator;
    simulator.createTask("running", 0, cpuOnly(30));
    simulator.createTask("sleeper", 0, cpuOnly(30));
    simulator.createTask("competitor", 0, cpuOnly(30));
    simulator.blockTask(2);
    simulator.run(3);
    simulator.unblockTask(2);
    simulator.killTask(2);
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 1);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_StaleWakeupReblocked) {
    Simulator simulator;
    simulator.createTask("running", 0, cpuOnly(30));
    simulator.createTask("sleeper", 0, cpuOnly(30));
    simulator.createTask("competitor", 0, cpuOnly(30));
    simulator.blockTask(2);
    simulator.run(3);
    simulator.unblockTask(2);
    simulator.blockTask(2);
    simulator.tick();
    ASSERT_EQ(simulator.currentTaskId(), 1);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_SetNiceReady) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    
    double vruntime = simulator.findTask(1)->scheduling().vruntime;
    simulator.setNice(1, -2);
    ASSERT_EQ(simulator.findTask(1)->niceValue(), -2);
    ASSERT_EQ(simulator.findTask(1)->scheduling().weight, 2048);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, vruntime);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_SetNiceRunning) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.tick();
    double vruntime = simulator.findTask(1)->scheduling().vruntime;
    simulator.setNice(1, -2);
    ASSERT_EQ(simulator.findTask(1)->niceValue(), -2);
    ASSERT_EQ(simulator.findTask(1)->scheduling().weight, 2048);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, vruntime);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_SetNiceBlocked) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.blockTask(1);
    double vruntime = simulator.findTask(1)->scheduling().vruntime;
    simulator.setNice(1, -2);
    ASSERT_EQ(simulator.findTask(1)->niceValue(), -2);
    ASSERT_EQ(simulator.findTask(1)->scheduling().weight, 2048);
    ASSERT_EQ(simulator.findTask(1)->scheduling().vruntime, vruntime);
    checkInvariants(simulator);
}

TEST_CASE(Simulator_CreateEmptyName) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.createTask("", 0, cpuOnly(1)), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
    ASSERT_EQ(simulator.createTask("next", 0, cpuOnly(1)), 2);
}

TEST_CASE(Simulator_CreateInvalidNice) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.createTask("bad", 3, cpuOnly(1)), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
    ASSERT_EQ(simulator.createTask("next", 0, cpuOnly(1)), 2);
}

TEST_CASE(Simulator_CreateZeroBurst) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.createTask("bad", 0, cpuOnly(0)), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
    ASSERT_EQ(simulator.createTask("next", 0, cpuOnly(1)), 2);
}

TEST_CASE(Simulator_CreateEmptyBursts) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.createTask("bad", 0, {}), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
    ASSERT_EQ(simulator.createTask("next", 0, cpuOnly(1)), 2);
}

TEST_CASE(Simulator_CreateInvalidSequence) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.createTask("bad", 0, {{Burst::Kind::CPU, 1}, {Burst::Kind::IO, 1}}), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
    ASSERT_EQ(simulator.createTask("next", 0, cpuOnly(1)), 2);
}

TEST_CASE(Simulator_blockTask_UnknownPid) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.blockTask(99), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_unblockTask_UnknownPid) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.unblockTask(99), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_killTask_UnknownPid) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.killTask(99), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_setNice_UnknownPid) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.setNice(99, 0), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_BlockAlreadyBlocked) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.blockTask(1);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.blockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_BlockTerminated) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.killTask(1);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.blockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_UnblockReady) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.unblockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_UnblockRunning) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.tick();
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.unblockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_UnblockTerminated) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.killTask(1);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.unblockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_KillAlreadyTerminated) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.killTask(1);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.killTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_SetNiceTerminated) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.killTask(1);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.setNice(1, 1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_SetNiceOutOfRange) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.setNice(1, 3), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_InvalidConfig) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.setConfig({0, 2, 1.0}), std::invalid_argument);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_blockTask_AutomaticIo) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(3);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.blockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

TEST_CASE(Simulator_unblockTask_AutomaticIo) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(3);
    std::string before = simulator_snapshot(simulator);
    ASSERT_THROW(simulator.unblockTask(1), std::logic_error);
    ASSERT_EQ(simulator_snapshot(simulator), before);
}

void run_simulator_tests() {
    std::cout << "\n=== run_simulator_tests ===\n";
    RUN_TEST(Simulator_DefaultCtor);
    RUN_TEST(Simulator_CreateTask);
    RUN_TEST(Simulator_CreateSequentialPids);
    RUN_TEST(Simulator_CreateTaskWeight);
    RUN_TEST(Simulator_CreateAtCurrentTime);
    RUN_TEST(Simulator_FindExisting);
    RUN_TEST(Simulator_FindZero);
    RUN_TEST(Simulator_FindMissing);
    RUN_TEST(Simulator_TickEmpty);
    RUN_TEST(Simulator_RunEmpty);
    RUN_TEST(Simulator_RunZeroPreservesState);
    RUN_TEST(Simulator_FirstTickOnlyDispatches);
    RUN_TEST(Simulator_SecondTickExecutes);
    RUN_TEST(Simulator_CompleteSingleTask);
    RUN_TEST(Simulator_RunExactCountAfterCompletion);
    RUN_TEST(Simulator_RunUntilDoneEmpty);
    RUN_TEST(Simulator_RunUntilDoneCompletes);
    RUN_TEST(Simulator_RunUntilDoneManualPause);
    RUN_TEST(Simulator_RunUntilDoneMixedBlocked);
    RUN_TEST(Simulator_EqualWeightBudgets);
    RUN_TEST(Simulator_DifferentWeightBudgets);
    RUN_TEST(Simulator_ManyTaskBudgets);
    RUN_TEST(Simulator_NoCompetitorKeepsCpu);
    RUN_TEST(Simulator_IoStartsAtCpuEnd);
    RUN_TEST(Simulator_IoDoesNotWakeEarly);
    RUN_TEST(Simulator_IoWakeAtBoundary);
    RUN_TEST(Simulator_IoTaskCompletes);
    RUN_TEST(Simulator_SimultaneousIoWake);
    RUN_TEST(Simulator_BlockReady);
    RUN_TEST(Simulator_BlockRunningPreservesRemainder);
    RUN_TEST(Simulator_UnblockManual);
    RUN_TEST(Simulator_ResumeAfterManualPause);
    RUN_TEST(Simulator_UnblockClampsVruntime);
    RUN_TEST(Simulator_KillReady);
    RUN_TEST(Simulator_KillRunning);
    RUN_TEST(Simulator_KillManuallyBlocked);
    RUN_TEST(Simulator_KillIoBlocked);
    RUN_TEST(Simulator_SetConfigNextTick);
    RUN_TEST(Simulator_AddTasksDuringExecution);
    RUN_TEST(Simulator_NewTaskAtMinVruntime);
    RUN_TEST(Simulator_ZeroDurationStatistics);
    RUN_TEST(Simulator_WaitingCountsInitialIdle);
    RUN_TEST(Simulator_WaitingBeforeDispatch);
    RUN_TEST(Simulator_IoTimeIsNotWaiting);
    RUN_TEST(Simulator_ManualPauseIsNotWaiting);
    RUN_TEST(Simulator_AverageResponse);
    RUN_TEST(Simulator_AverageTurnaround);
    RUN_TEST(Simulator_KilledExcludedFromTurnaround);
    RUN_TEST(Simulator_CpuUtilization);
    RUN_TEST(Simulator_ContextSwitchDifferentPids);
    RUN_TEST(Simulator_ContextSwitchAcrossIdle);
    RUN_TEST(Simulator_ContextSwitchSamePidAfterIo);
    RUN_TEST(Simulator_FirstDispatchTimeNotOverwritten);
    RUN_TEST(Simulator_IoWakeOverflowPreservesState);
    RUN_TEST(Simulator_PeriodOverflowPreservesState);
    RUN_TEST(Simulator_RunTimeOverflowPreservesState);
    RUN_TEST(Simulator_MixedCommandsInvariants);
    RUN_TEST(Simulator_Repeatability);
    RUN_TEST(Simulator_WakeupAboveThreshold);
    RUN_TEST(Simulator_WakeupAtThreshold);
    RUN_TEST(Simulator_StaleWakeupKilled);
    RUN_TEST(Simulator_StaleWakeupReblocked);
    RUN_TEST(Simulator_SetNiceReady);
    RUN_TEST(Simulator_SetNiceRunning);
    RUN_TEST(Simulator_SetNiceBlocked);
    RUN_TEST(Simulator_CreateEmptyName);
    RUN_TEST(Simulator_CreateInvalidNice);
    RUN_TEST(Simulator_CreateZeroBurst);
    RUN_TEST(Simulator_CreateEmptyBursts);
    RUN_TEST(Simulator_CreateInvalidSequence);
    RUN_TEST(Simulator_blockTask_UnknownPid);
    RUN_TEST(Simulator_unblockTask_UnknownPid);
    RUN_TEST(Simulator_killTask_UnknownPid);
    RUN_TEST(Simulator_setNice_UnknownPid);
    RUN_TEST(Simulator_BlockAlreadyBlocked);
    RUN_TEST(Simulator_BlockTerminated);
    RUN_TEST(Simulator_UnblockReady);
    RUN_TEST(Simulator_UnblockRunning);
    RUN_TEST(Simulator_UnblockTerminated);
    RUN_TEST(Simulator_KillAlreadyTerminated);
    RUN_TEST(Simulator_SetNiceTerminated);
    RUN_TEST(Simulator_SetNiceOutOfRange);
    RUN_TEST(Simulator_InvalidConfig);
    RUN_TEST(Simulator_blockTask_AutomaticIo);
    RUN_TEST(Simulator_unblockTask_AutomaticIo);
}

#endif

