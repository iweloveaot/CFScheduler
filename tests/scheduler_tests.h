#ifndef SCHEDULER_ALL_TESTS_H
#define SCHEDULER_ALL_TESTS_H

#include "task_tests.h"
#include "cpu_tests.h"
#include "run_queue_tests.h"
#include "cfs_scheduler_tests.h"
#include "simulator_tests.h"

void run_scheduler_tests() {
    std::cout << "\n========================================\n";
    std::cout << "       Scheduler Functional Tests\n";
    std::cout << "========================================\n";

    run_task_tests();
    run_cpu_tests();
    run_run_queue_tests();
    run_cfs_scheduler_tests();
    run_simulator_tests();

    print_test_results();
}

#endif
