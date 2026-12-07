#ifndef SCHEDULER_CPU_TESTS_H
#define SCHEDULER_CPU_TESTS_H

#include "test_framework.h"
#include "../cpu.h"
#include <limits>

TEST_CASE(CPU_DefaultCtor) {
    CPU cpu;
    ASSERT_TRUE(cpu.idle());
    ASSERT_FALSE(cpu.current().has_value());
}

TEST_CASE(CPU_Dispatch) {
    CPU cpu;
    cpu.dispatch(7);
    ASSERT_FALSE(cpu.idle());
    ASSERT_EQ(cpu.current(), 7);
}

TEST_CASE(CPU_DispatchZero) {
    CPU cpu;
    ASSERT_THROW(cpu.dispatch(0), std::invalid_argument);
    ASSERT_TRUE(cpu.idle());
}

TEST_CASE(CPU_DispatchOccupied) {
    CPU cpu;
    cpu.dispatch(7);
    ASSERT_THROW(cpu.dispatch(8), std::logic_error);
    ASSERT_EQ(cpu.current(), 7);
}

TEST_CASE(CPU_DispatchSamePidOccupied) {
    CPU cpu;
    cpu.dispatch(7);
    ASSERT_THROW(cpu.dispatch(7), std::logic_error);
    ASSERT_EQ(cpu.current(), 7);
}

TEST_CASE(CPU_Release) {
    CPU cpu;
    cpu.dispatch(7);
    cpu.release();
    ASSERT_TRUE(cpu.idle());
    ASSERT_FALSE(cpu.current().has_value());
}

TEST_CASE(CPU_ReleaseIdle) {
    CPU cpu;
    cpu.release();
    ASSERT_TRUE(cpu.idle());
}

TEST_CASE(CPU_DispatchAfterRelease) {
    CPU cpu;
    cpu.dispatch(7);
    cpu.release();
    cpu.dispatch(8);
    ASSERT_EQ(cpu.current(), 8);
}

TEST_CASE(CPU_MaxPid) {
    CPU cpu;
    cpu.dispatch(std::numeric_limits<PID>::max());
    ASSERT_EQ(cpu.current(), std::numeric_limits<PID>::max());
}

void run_cpu_tests() {
    std::cout << "\n=== run_cpu_tests ===\n";
    RUN_TEST(CPU_DefaultCtor);
    RUN_TEST(CPU_Dispatch);
    RUN_TEST(CPU_DispatchZero);
    RUN_TEST(CPU_DispatchOccupied);
    RUN_TEST(CPU_DispatchSamePidOccupied);
    RUN_TEST(CPU_Release);
    RUN_TEST(CPU_ReleaseIdle);
    RUN_TEST(CPU_DispatchAfterRelease);
    RUN_TEST(CPU_MaxPid);
}

#endif

