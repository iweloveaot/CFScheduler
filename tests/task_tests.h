#ifndef SCHEDULER_TASK_TESTS_H
#define SCHEDULER_TASK_TESTS_H

#include "test_helpers.h"

TEST_CASE(Task_DefaultCtor) {
    Task task;
    ASSERT_EQ(task.id(), 0);
    ASSERT_EQ(task.currentState(), Task::State::NEW);
    ASSERT_EQ(task.remainingCpuTime(), 0);
    ASSERT_FALSE(task.hasNextBurst());
}

TEST_CASE(Task_CreateCpuBurst) {
    Task task(1, "compiler", 0, cpuOnly(3));
    ASSERT_EQ(task.id(), 1);
    ASSERT_EQ(task.taskName(), "compiler");
    ASSERT_EQ(task.currentBurstIndex(), 0);
    ASSERT_EQ(task.remainingCpuTime(), 3);
}

TEST_CASE(Task_CreateMultipleBursts) {
    Task task(1, "io", 0, ioBursts());
    ASSERT_EQ(task.burstList().GetSize(), 3);
    ASSERT_TRUE(task.hasNextBurst());
    ASSERT_EQ(task.remainingCpuTime(), 2);
}

TEST_CASE(Task_InitialSchedulingEntity) {
    Task task(1, "one", 0, cpuOnly(3));
    ASSERT_EQ(task.scheduling().vruntime, 0.0);
    ASSERT_EQ(task.scheduling().sumExecRuntime, 0);
    ASSERT_EQ(task.scheduling().weight, 1024);
}

TEST_CASE(Task_InitialStatistics) {
    Task task(1, "one", 0, cpuOnly(3));
    ASSERT_EQ(task.statistics().timeInReadiness, 0);
    ASSERT_FALSE(task.statistics().firstRuntime.has_value());
    ASSERT_FALSE(task.statistics().terminateTime.has_value());
    ASSERT_FALSE(task.statistics().reason.has_value());
}

TEST_CASE(Task_ZeroPid) {
    ASSERT_THROW(Task(0, "one", 0, cpuOnly(1)), std::invalid_argument);
}

TEST_CASE(Task_EmptyName) {
    ASSERT_THROW(Task(1, "", 0, cpuOnly(1)), std::invalid_argument);
}

TEST_CASE(Task_NiceBelowRange) {
    ASSERT_THROW(Task(1, "one", -3, cpuOnly(1)), std::invalid_argument);
}

TEST_CASE(Task_NiceAboveRange) {
    ASSERT_THROW(Task(1, "one", 3, cpuOnly(1)), std::invalid_argument);
}

TEST_CASE(Task_EmptyBursts) {
    ASSERT_THROW(Task(1, "one", 0, {}), std::invalid_argument);
}

TEST_CASE(Task_ZeroCpuDuration) {
    ASSERT_THROW(Task(1, "one", 0, cpuOnly(0)), std::invalid_argument);
}

TEST_CASE(Task_ZeroIoDuration) {
    auto bursts = ioBursts();
    bursts.Get(1).interspace = 0;
    ASSERT_THROW(Task(1, "one", 0, bursts), std::invalid_argument);
}

TEST_CASE(Task_FirstBurstIo) {
    auto bursts = ioBursts();
    bursts.Get(0).kind = Burst::Kind::IO;
    ASSERT_THROW(Task(1, "one", 0, bursts), std::invalid_argument);
}

TEST_CASE(Task_LastBurstIo) {
    auto bursts = ioBursts();
    bursts.RemoveLast();
    ASSERT_THROW(Task(1, "one", 0, bursts), std::invalid_argument);
}

TEST_CASE(Task_AdjacentCpuBursts) {
    auto bursts = ioBursts();
    bursts.Get(1).kind = Burst::Kind::CPU;
    ASSERT_THROW(Task(1, "one", 0, bursts), std::invalid_argument);
}

TEST_CASE(Task_AdjacentIoBursts) {
    auto bursts = ioBursts();
    bursts.Get(2).kind = Burst::Kind::IO;
    ASSERT_THROW(Task(1, "one", 0, bursts), std::invalid_argument);
}

TEST_CASE(Task_NoNextBurst) {
    Task task(1, "one", 0, cpuOnly(1));
    ASSERT_FALSE(task.hasNextBurst());
}

TEST_CASE(Task_ConsumeBeforeRunning) {
    Task task(1, "one", 0, cpuOnly(3));
    ASSERT_THROW(task.consumeCpuTick(), std::logic_error);
    ASSERT_EQ(task.remainingCpuTime(), 3);
}

TEST_CASE(Task_StartIoBeforeRunning) {
    Task task(1, "one", 0, ioBursts());
    ASSERT_THROW(task.startIO(0), std::logic_error);
    ASSERT_EQ(task.currentBurstIndex(), 0);
    ASSERT_FALSE(task.ioWakeTick().has_value());
}

TEST_CASE(Task_FinishIoWithoutIo) {
    Task task(1, "one", 0, ioBursts());
    ASSERT_THROW(task.finishIO(), std::logic_error);
    ASSERT_EQ(task.currentBurstIndex(), 0);
}

TEST_CASE(Task_ConsumeRunning) {
    Simulator simulator;
    simulator.createTask("one", 0, cpuOnly(3));
    simulator.run(2);
    ASSERT_EQ(simulator.findTask(1)->remainingCpuTime(), 2);
}

TEST_CASE(Task_StartIoAfterCpuBurst) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->currentBurstIndex(), 1);
    ASSERT_EQ(simulator.findTask(1)->ioWakeTick(), 6);
    ASSERT_EQ(simulator.findTask(1)->remainingIoTime(3), 3);
}

TEST_CASE(Task_FinishIoLoadsNextCpu) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(6);
    ASSERT_EQ(simulator.findTask(1)->currentBurstIndex(), 2);
    ASSERT_EQ(simulator.findTask(1)->remainingCpuTime(), 1);
    ASSERT_FALSE(simulator.findTask(1)->ioWakeTick().has_value());
    ASSERT_FALSE(simulator.findTask(1)->hasNextBurst());
}

TEST_CASE(Task_RemainingIoAtBoundary) {
    Simulator simulator;
    simulator.createTask("io", 0, ioBursts());
    simulator.run(3);
    ASSERT_EQ(simulator.findTask(1)->remainingIoTime(6), 0);
    ASSERT_EQ(simulator.findTask(1)->remainingIoTime(7), 0);
}

TEST_CASE(Task_CopyCtor) {
    Task original(1, "one", 0, ioBursts());
    Task copy(original);
    original = Task(2, "other", 0, cpuOnly(9));
    ASSERT_EQ(copy.id(), 1);
    ASSERT_EQ(copy.taskName(), "one");
    ASSERT_EQ(copy.burstList().GetSize(), 3);
}

TEST_CASE(Task_CopyAssign) {
    Task original(1, "one", 0, ioBursts());
    Task copy;
    copy = original;
    ASSERT_EQ(copy.id(), 1);
    ASSERT_EQ(copy.remainingCpuTime(), 2);
    ASSERT_EQ(copy.burstList().GetSize(), 3);
}

void run_task_tests() {
    std::cout << "\n=== run_task_tests ===\n";
    RUN_TEST(Task_DefaultCtor);
    RUN_TEST(Task_CreateCpuBurst);
    RUN_TEST(Task_CreateMultipleBursts);
    RUN_TEST(Task_InitialSchedulingEntity);
    RUN_TEST(Task_InitialStatistics);
    RUN_TEST(Task_ZeroPid);
    RUN_TEST(Task_EmptyName);
    RUN_TEST(Task_NiceBelowRange);
    RUN_TEST(Task_NiceAboveRange);
    RUN_TEST(Task_EmptyBursts);
    RUN_TEST(Task_ZeroCpuDuration);
    RUN_TEST(Task_ZeroIoDuration);
    RUN_TEST(Task_FirstBurstIo);
    RUN_TEST(Task_LastBurstIo);
    RUN_TEST(Task_AdjacentCpuBursts);
    RUN_TEST(Task_AdjacentIoBursts);
    RUN_TEST(Task_NoNextBurst);
    RUN_TEST(Task_ConsumeBeforeRunning);
    RUN_TEST(Task_StartIoBeforeRunning);
    RUN_TEST(Task_FinishIoWithoutIo);
    RUN_TEST(Task_ConsumeRunning);
    RUN_TEST(Task_StartIoAfterCpuBurst);
    RUN_TEST(Task_FinishIoLoadsNextCpu);
    RUN_TEST(Task_RemainingIoAtBoundary);
    RUN_TEST(Task_CopyCtor);
    RUN_TEST(Task_CopyAssign);
}

#endif

