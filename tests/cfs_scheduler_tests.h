#ifndef SCHEDULER_CFS_TESTS_H
#define SCHEDULER_CFS_TESTS_H

#include "test_framework.h"
#include "../cfs_scheduler.h"
#include <limits>

TEST_CASE(CFSScheduler_DefaultConfig) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.config().targetLatency, 12);
    ASSERT_EQ(scheduler.config().minGranularity, 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 1.0);
    ASSERT_EQ(scheduler.minVruntime(), 0.0);
    ASSERT_TRUE(scheduler.readyQueue().empty());
}

TEST_CASE(CFSScheduler_CustomConfig) {
    CFSScheduler scheduler({6, 1, 0.5});
    ASSERT_EQ(scheduler.config().targetLatency, 6);
    ASSERT_EQ(scheduler.config().minGranularity, 1);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 0.5);
}

TEST_CASE(CFSScheduler_EnqueueNewAtBoundary) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    SchedulingEntity entity{2.0, 1024, 0};
    scheduler.enqueueNew(1, entity);
    ASSERT_EQ(entity.vruntime, 8.0);
    ASSERT_EQ(scheduler.readyQueue().peekMin()->vruntime, 8.0);
}

TEST_CASE(CFSScheduler_EnqueueWokenBelowBoundary) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    SchedulingEntity entity{2.0, 1024, 0};
    scheduler.enqueueWoken(1, entity);
    ASSERT_EQ(entity.vruntime, 8.0);
}

TEST_CASE(CFSScheduler_EnqueueWokenAboveBoundary) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    SchedulingEntity entity{10.0, 1024, 0};
    scheduler.enqueueWoken(1, entity);
    ASSERT_EQ(entity.vruntime, 10.0);
}

TEST_CASE(CFSScheduler_RequeuePreservesVruntime) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    SchedulingEntity entity{2.0, 1024, 0};
    scheduler.requeue(1, entity);
    ASSERT_EQ(scheduler.readyQueue().peekMin()->vruntime, 2.0);
    ASSERT_EQ(entity.vruntime, 2.0);
}

TEST_CASE(CFSScheduler_EnqueueDuplicatePreservesEntity) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    SchedulingEntity first{2.0, 1024, 0};
    scheduler.enqueueWoken(1, first);
    SchedulingEntity duplicate{1.0, 1024, 0};
    ASSERT_THROW(scheduler.enqueueWoken(1, duplicate), std::logic_error);
    ASSERT_EQ(duplicate.vruntime, 1.0);
    ASSERT_EQ(scheduler.readyQueue().size(), 1);
}

TEST_CASE(CFSScheduler_EnqueueNewInvalidPid) {
    CFSScheduler scheduler;
    SchedulingEntity entity{2.0, 1024, 0};
    ASSERT_THROW(scheduler.enqueueNew(0, entity), std::invalid_argument);
    ASSERT_EQ(entity.vruntime, 2.0);
    ASSERT_TRUE(scheduler.readyQueue().empty());
}

TEST_CASE(CFSScheduler_RemoveReady) {
    CFSScheduler scheduler;
    SchedulingEntity entity;
    scheduler.enqueueNew(1, entity);
    ASSERT_TRUE(scheduler.removeReady(1, entity));
    ASSERT_TRUE(scheduler.readyQueue().empty());
}

TEST_CASE(CFSScheduler_RemoveMissing) {
    CFSScheduler scheduler;
    SchedulingEntity entity;
    ASSERT_FALSE(scheduler.removeReady(1, entity));
}

TEST_CASE(CFSScheduler_PickEmpty) {
    CFSScheduler scheduler;
    ASSERT_FALSE(scheduler.pickNext().has_value());
}

TEST_CASE(CFSScheduler_PickLowestVruntime) {
    CFSScheduler scheduler;
    SchedulingEntity first{7.0, 1024, 0};
    SchedulingEntity second{3.0, 1024, 0};
    scheduler.requeue(1, first);
    scheduler.requeue(5, second);
    ASSERT_EQ(scheduler.pickNext(), 5);
}

TEST_CASE(CFSScheduler_PickEqualVruntimeByPid) {
    CFSScheduler scheduler;
    SchedulingEntity entity;
    scheduler.enqueueNew(8, entity);
    scheduler.enqueueNew(5, entity);
    ASSERT_EQ(scheduler.pickNext(), 5);
    ASSERT_EQ(scheduler.pickNext(), 8);
}

TEST_CASE(CFSScheduler_CpuTimeOverflow) {
    CFSScheduler scheduler;
    SchedulingEntity entity{2.0, 1024, std::numeric_limits<Tick>::max()};
    ASSERT_THROW(scheduler.accountCpuTick(entity), std::overflow_error);
    ASSERT_EQ(entity.vruntime, 2.0);
    ASSERT_EQ(entity.sumExecRuntime, std::numeric_limits<Tick>::max());
}

TEST_CASE(CFSScheduler_VruntimePrecisionLimit) {
    CFSScheduler scheduler;
    SchedulingEntity entity{std::numeric_limits<double>::max(), 1024, 0};
    ASSERT_THROW(scheduler.accountCpuTick(entity), std::overflow_error);
    ASSERT_EQ(entity.sumExecRuntime, 0);
}

TEST_CASE(CFSScheduler_MinVruntimeEmpty) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(std::nullopt);
    ASSERT_EQ(scheduler.minVruntime(), 0.0);
}

TEST_CASE(CFSScheduler_MinVruntimeCurrentOnly) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    ASSERT_EQ(scheduler.minVruntime(), 8.0);
}

TEST_CASE(CFSScheduler_MinVruntimeQueueOnly) {
    CFSScheduler scheduler;
    SchedulingEntity entity{5.0, 1024, 0};
    scheduler.requeue(1, entity);
    scheduler.updateMinVruntime(std::nullopt);
    ASSERT_EQ(scheduler.minVruntime(), 5.0);
}

TEST_CASE(CFSScheduler_MinVruntimeCurrentSmaller) {
    CFSScheduler scheduler;
    SchedulingEntity entity{8.0, 1024, 0};
    scheduler.requeue(1, entity);
    scheduler.updateMinVruntime(5.0);
    ASSERT_EQ(scheduler.minVruntime(), 5.0);
}

TEST_CASE(CFSScheduler_MinVruntimeQueueSmaller) {
    CFSScheduler scheduler;
    SchedulingEntity entity{5.0, 1024, 0};
    scheduler.requeue(1, entity);
    scheduler.updateMinVruntime(8.0);
    ASSERT_EQ(scheduler.minVruntime(), 5.0);
}

TEST_CASE(CFSScheduler_MinVruntimeNeverDecreases) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    scheduler.updateMinVruntime(3.0);
    ASSERT_EQ(scheduler.minVruntime(), 8.0);
}

TEST_CASE(CFSScheduler_MinVruntimeRetainedWhenEmpty) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    scheduler.updateMinVruntime(std::nullopt);
    ASSERT_EQ(scheduler.minVruntime(), 8.0);
}

TEST_CASE(CFSScheduler_SetConfig) {
    CFSScheduler scheduler;
    scheduler.setConfig({6, 1, 0.0});
    ASSERT_EQ(scheduler.idealRuntime(1024, 3, 3072), 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 0.0);
}

TEST_CASE(CFSScheduler_BudgetEqualWeights) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.idealRuntime(1024, 3, 3072), 4);
}

TEST_CASE(CFSScheduler_BudgetManyTasks) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.idealRuntime(1024, 10, 10240), 2);
}

TEST_CASE(CFSScheduler_BudgetHeavyTask) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.idealRuntime(1024, 2, 1536), 8);
}

TEST_CASE(CFSScheduler_BudgetLightTask) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.idealRuntime(512, 2, 1536), 4);
}

TEST_CASE(CFSScheduler_BudgetRoundedUp) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.idealRuntime(1024, 5, 5120), 3);
}

TEST_CASE(CFSScheduler_BudgetMinimum) {
    CFSScheduler scheduler({1, 2, 1.0});
    ASSERT_EQ(scheduler.idealRuntime(512, 2, 2560), 2);
}

TEST_CASE(CFSScheduler_BudgetPeriodOverflow) {
    CFSScheduler scheduler({12, std::numeric_limits<Tick>::max(), 1.0});
    ASSERT_THROW(scheduler.idealRuntime(1024, 2, 2048), std::overflow_error);
}

TEST_CASE(CFSScheduler_WakeupAtThreshold) {
    CFSScheduler scheduler;
    ASSERT_FALSE(scheduler.shouldPreemptOnWakeup(10.0, 9.0));
}

TEST_CASE(CFSScheduler_WakeupAboveThreshold) {
    CFSScheduler scheduler;
    ASSERT_TRUE(scheduler.shouldPreemptOnWakeup(10.0, 8.0));
}

TEST_CASE(CFSScheduler_WakeupHigherVruntime) {
    CFSScheduler scheduler;
    ASSERT_FALSE(scheduler.shouldPreemptOnWakeup(8.0, 10.0));
}

TEST_CASE(CFSScheduler_WakeupZeroThreshold) {
    CFSScheduler scheduler({12, 2, 0.0});
    ASSERT_FALSE(scheduler.shouldPreemptOnWakeup(8.0, 8.0));
    ASSERT_TRUE(scheduler.shouldPreemptOnWakeup(8.5, 8.0));
}

TEST_CASE(CFSScheduler_WeightedExecution) {
    CFSScheduler scheduler;
    SchedulingEntity first{0.0, 1024, 0};
    SchedulingEntity second{0.0, 512, 0};
    scheduler.enqueueNew(1, first);
    scheduler.enqueueNew(2, second);
    ASSERT_EQ(scheduler.pickNext(), 1);
    for (int tick = 0; tick < 8; ++tick) {
        scheduler.accountCpuTick(first);
        scheduler.updateMinVruntime(first.vruntime);
    }
    scheduler.requeue(1, first);
    ASSERT_EQ(scheduler.pickNext(), 2);
    for (int tick = 0; tick < 4; ++tick) {
        scheduler.accountCpuTick(second);
        scheduler.updateMinVruntime(second.vruntime);
    }
    ASSERT_EQ(first.sumExecRuntime, 8);
    ASSERT_EQ(second.sumExecRuntime, 4);
    ASSERT_EQ(first.vruntime, 8.0);
    ASSERT_EQ(second.vruntime, 8.0);
    ASSERT_EQ(scheduler.minVruntime(), 8.0);
}

TEST_CASE(CFSScheduler_NiceMinusTwo) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.weightForNice(-2), 2048);
}

TEST_CASE(CFSScheduler_NiceMinusOne) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.weightForNice(-1), 1536);
}

TEST_CASE(CFSScheduler_NiceZero) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.weightForNice(0), 1024);
}

TEST_CASE(CFSScheduler_NiceOne) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.weightForNice(1), 768);
}

TEST_CASE(CFSScheduler_NiceTwo) {
    CFSScheduler scheduler;
    ASSERT_EQ(scheduler.weightForNice(2), 512);
}

TEST_CASE(CFSScheduler_NiceBelowRange) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.weightForNice(-3), std::invalid_argument);
}

TEST_CASE(CFSScheduler_NiceAboveRange) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.weightForNice(3), std::invalid_argument);
}

TEST_CASE(CFSScheduler_AccountWeight2048) {
    CFSScheduler scheduler;
    SchedulingEntity entity{0.0, 2048, 0};
    scheduler.accountCpuTick(entity);
    ASSERT_EQ(entity.sumExecRuntime, 1);
    ASSERT_NEAR(entity.vruntime, 0.5, 0.000000001);
}

TEST_CASE(CFSScheduler_AccountWeight1024) {
    CFSScheduler scheduler;
    SchedulingEntity entity{0.0, 1024, 0};
    scheduler.accountCpuTick(entity);
    ASSERT_EQ(entity.sumExecRuntime, 1);
    ASSERT_NEAR(entity.vruntime, 1.0, 0.000000001);
}

TEST_CASE(CFSScheduler_AccountWeight512) {
    CFSScheduler scheduler;
    SchedulingEntity entity{0.0, 512, 0};
    scheduler.accountCpuTick(entity);
    ASSERT_EQ(entity.sumExecRuntime, 1);
    ASSERT_NEAR(entity.vruntime, 2.0, 0.000000001);
}

TEST_CASE(CFSScheduler_AccountWeight768) {
    CFSScheduler scheduler;
    SchedulingEntity entity{0.0, 768, 0};
    scheduler.accountCpuTick(entity);
    ASSERT_EQ(entity.sumExecRuntime, 1);
    ASSERT_NEAR(entity.vruntime, 4.0 / 3.0, 0.000000001);
}

TEST_CASE(CFSScheduler_AccountZeroWeight) {
    CFSScheduler scheduler;
    SchedulingEntity entity{2.0, 0, 3};
    ASSERT_THROW(scheduler.accountCpuTick(entity), std::invalid_argument);
    ASSERT_EQ(entity.sumExecRuntime, 3);
}

TEST_CASE(CFSScheduler_AccountNegativeVruntime) {
    CFSScheduler scheduler;
    SchedulingEntity entity{-1.0, 1024, 3};
    ASSERT_THROW(scheduler.accountCpuTick(entity), std::invalid_argument);
    ASSERT_EQ(entity.sumExecRuntime, 3);
}

TEST_CASE(CFSScheduler_AccountNaNVruntime) {
    CFSScheduler scheduler;
    SchedulingEntity entity{std::numeric_limits<double>::quiet_NaN(), 1024, 3};
    ASSERT_THROW(scheduler.accountCpuTick(entity), std::invalid_argument);
    ASSERT_EQ(entity.sumExecRuntime, 3);
}

TEST_CASE(CFSScheduler_AccountInfiniteVruntime) {
    CFSScheduler scheduler;
    SchedulingEntity entity{std::numeric_limits<double>::infinity(), 1024, 3};
    ASSERT_THROW(scheduler.accountCpuTick(entity), std::invalid_argument);
    ASSERT_EQ(entity.sumExecRuntime, 3);
}

TEST_CASE(CFSScheduler_ConfigZeroLatency) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.setConfig({0, 2, 1.0}), std::invalid_argument);
    ASSERT_EQ(scheduler.config().targetLatency, 12);
    ASSERT_EQ(scheduler.config().minGranularity, 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 1.0);
}

TEST_CASE(CFSScheduler_ConfigZeroGranularity) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.setConfig({12, 0, 1.0}), std::invalid_argument);
    ASSERT_EQ(scheduler.config().targetLatency, 12);
    ASSERT_EQ(scheduler.config().minGranularity, 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 1.0);
}

TEST_CASE(CFSScheduler_ConfigNegativeWakeup) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.setConfig({12, 2, -1.0}), std::invalid_argument);
    ASSERT_EQ(scheduler.config().targetLatency, 12);
    ASSERT_EQ(scheduler.config().minGranularity, 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 1.0);
}

TEST_CASE(CFSScheduler_ConfigNaNWakeup) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.setConfig({12, 2, std::numeric_limits<double>::quiet_NaN()}), std::invalid_argument);
    ASSERT_EQ(scheduler.config().targetLatency, 12);
    ASSERT_EQ(scheduler.config().minGranularity, 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 1.0);
}

TEST_CASE(CFSScheduler_ConfigInfiniteWakeup) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.setConfig({12, 2, std::numeric_limits<double>::infinity()}), std::invalid_argument);
    ASSERT_EQ(scheduler.config().targetLatency, 12);
    ASSERT_EQ(scheduler.config().minGranularity, 2);
    ASSERT_EQ(scheduler.config().wakeupGranularity, 1.0);
}

TEST_CASE(CFSScheduler_BudgetZeroCount) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.idealRuntime(1024, 0, 1024), std::invalid_argument);
}

TEST_CASE(CFSScheduler_BudgetZeroWeight) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.idealRuntime(0, 2, 1024), std::invalid_argument);
}

TEST_CASE(CFSScheduler_BudgetZeroTotalWeight) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.idealRuntime(1024, 2, 0), std::invalid_argument);
}

TEST_CASE(CFSScheduler_BudgetWeightExceedsTotal) {
    CFSScheduler scheduler;
    ASSERT_THROW(scheduler.idealRuntime(2048, 2, 1024), std::invalid_argument);
}

TEST_CASE(CFSScheduler_MinVruntimeNaN) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    ASSERT_THROW(scheduler.updateMinVruntime(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
    ASSERT_EQ(scheduler.minVruntime(), 8.0);
}

TEST_CASE(CFSScheduler_MinVruntimeNegative) {
    CFSScheduler scheduler;
    scheduler.updateMinVruntime(8.0);
    ASSERT_THROW(scheduler.updateMinVruntime(-1.0), std::invalid_argument);
    ASSERT_EQ(scheduler.minVruntime(), 8.0);
}

void run_cfs_scheduler_tests() {
    std::cout << "\n=== run_cfs_scheduler_tests ===\n";
    RUN_TEST(CFSScheduler_DefaultConfig);
    RUN_TEST(CFSScheduler_CustomConfig);
    RUN_TEST(CFSScheduler_EnqueueNewAtBoundary);
    RUN_TEST(CFSScheduler_EnqueueWokenBelowBoundary);
    RUN_TEST(CFSScheduler_EnqueueWokenAboveBoundary);
    RUN_TEST(CFSScheduler_RequeuePreservesVruntime);
    RUN_TEST(CFSScheduler_EnqueueDuplicatePreservesEntity);
    RUN_TEST(CFSScheduler_EnqueueNewInvalidPid);
    RUN_TEST(CFSScheduler_RemoveReady);
    RUN_TEST(CFSScheduler_RemoveMissing);
    RUN_TEST(CFSScheduler_PickEmpty);
    RUN_TEST(CFSScheduler_PickLowestVruntime);
    RUN_TEST(CFSScheduler_PickEqualVruntimeByPid);
    RUN_TEST(CFSScheduler_CpuTimeOverflow);
    RUN_TEST(CFSScheduler_VruntimePrecisionLimit);
    RUN_TEST(CFSScheduler_MinVruntimeEmpty);
    RUN_TEST(CFSScheduler_MinVruntimeCurrentOnly);
    RUN_TEST(CFSScheduler_MinVruntimeQueueOnly);
    RUN_TEST(CFSScheduler_MinVruntimeCurrentSmaller);
    RUN_TEST(CFSScheduler_MinVruntimeQueueSmaller);
    RUN_TEST(CFSScheduler_MinVruntimeNeverDecreases);
    RUN_TEST(CFSScheduler_MinVruntimeRetainedWhenEmpty);
    RUN_TEST(CFSScheduler_SetConfig);
    RUN_TEST(CFSScheduler_BudgetEqualWeights);
    RUN_TEST(CFSScheduler_BudgetManyTasks);
    RUN_TEST(CFSScheduler_BudgetHeavyTask);
    RUN_TEST(CFSScheduler_BudgetLightTask);
    RUN_TEST(CFSScheduler_BudgetRoundedUp);
    RUN_TEST(CFSScheduler_BudgetMinimum);
    RUN_TEST(CFSScheduler_BudgetPeriodOverflow);
    RUN_TEST(CFSScheduler_WakeupAtThreshold);
    RUN_TEST(CFSScheduler_WakeupAboveThreshold);
    RUN_TEST(CFSScheduler_WakeupHigherVruntime);
    RUN_TEST(CFSScheduler_WakeupZeroThreshold);
    RUN_TEST(CFSScheduler_WeightedExecution);
    RUN_TEST(CFSScheduler_NiceMinusTwo);
    RUN_TEST(CFSScheduler_NiceMinusOne);
    RUN_TEST(CFSScheduler_NiceZero);
    RUN_TEST(CFSScheduler_NiceOne);
    RUN_TEST(CFSScheduler_NiceTwo);
    RUN_TEST(CFSScheduler_NiceBelowRange);
    RUN_TEST(CFSScheduler_NiceAboveRange);
    RUN_TEST(CFSScheduler_AccountWeight2048);
    RUN_TEST(CFSScheduler_AccountWeight1024);
    RUN_TEST(CFSScheduler_AccountWeight512);
    RUN_TEST(CFSScheduler_AccountWeight768);
    RUN_TEST(CFSScheduler_AccountZeroWeight);
    RUN_TEST(CFSScheduler_AccountNegativeVruntime);
    RUN_TEST(CFSScheduler_AccountNaNVruntime);
    RUN_TEST(CFSScheduler_AccountInfiniteVruntime);
    RUN_TEST(CFSScheduler_ConfigZeroLatency);
    RUN_TEST(CFSScheduler_ConfigZeroGranularity);
    RUN_TEST(CFSScheduler_ConfigNegativeWakeup);
    RUN_TEST(CFSScheduler_ConfigNaNWakeup);
    RUN_TEST(CFSScheduler_ConfigInfiniteWakeup);
    RUN_TEST(CFSScheduler_BudgetZeroCount);
    RUN_TEST(CFSScheduler_BudgetZeroWeight);
    RUN_TEST(CFSScheduler_BudgetZeroTotalWeight);
    RUN_TEST(CFSScheduler_BudgetWeightExceedsTotal);
    RUN_TEST(CFSScheduler_MinVruntimeNaN);
    RUN_TEST(CFSScheduler_MinVruntimeNegative);
}

#endif

