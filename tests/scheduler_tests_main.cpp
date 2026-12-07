#include "scheduler_tests.h"

int main() {
    run_scheduler_tests();
    return scheduler_tests_failed == 0 ? 0 : 1;
}
