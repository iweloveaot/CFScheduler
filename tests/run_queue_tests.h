#ifndef SCHEDULER_RUN_QUEUE_TESTS_H
#define SCHEDULER_RUN_QUEUE_TESTS_H

#include "test_framework.h"
#include "../run_queue.h"
#include <limits>

TEST_CASE(RunQueue_DefaultCtor) {
    RunQueue queue;
    ASSERT_TRUE(queue.empty());
    ASSERT_EQ(queue.size(), 0);
}

TEST_CASE(RunQueue_EnqueueSingle) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_EQ(queue.size(), 1);
    ASSERT_FALSE(queue.empty());
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EnqueueDuplicate) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.enqueue({3.0, 5}), std::logic_error);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.popMin(), 5);
}

TEST_CASE(RunQueue_SameVruntimeDifferentPids) {
    RunQueue queue;
    queue.enqueue({3.0, 8});
    queue.enqueue({3.0, 5});
    ASSERT_EQ(queue.popMin(), 5);
    ASSERT_EQ(queue.popMin(), 8);
}

TEST_CASE(RunQueue_VruntimeBeforePid) {
    RunQueue queue;
    queue.enqueue({7.0, 1});
    queue.enqueue({3.0, 5});
    ASSERT_EQ(queue.popMin(), 5);
    ASSERT_EQ(queue.popMin(), 1);
}

TEST_CASE(RunQueue_PeekEmpty) {
    RunQueue queue;
    ASSERT_FALSE(queue.peekMin().has_value());
}

TEST_CASE(RunQueue_PeekDoesNotRemove) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_EQ(queue.peekMin()->id, 5);
    ASSERT_EQ(queue.peekMin()->id, 5);
    ASSERT_EQ(queue.size(), 1);
}

TEST_CASE(RunQueue_PopEmpty) {
    RunQueue queue;
    ASSERT_FALSE(queue.popMin().has_value());
    ASSERT_EQ(queue.size(), 0);
}

TEST_CASE(RunQueue_PopUntilEmpty) {
    RunQueue queue;
    queue.enqueue({7.0, 1});
    queue.enqueue({3.0, 8});
    queue.enqueue({3.0, 5});
    ASSERT_EQ(queue.popMin(), 5);
    ASSERT_EQ(queue.popMin(), 8);
    ASSERT_EQ(queue.popMin(), 1);
    ASSERT_FALSE(queue.popMin().has_value());
    ASSERT_EQ(queue.size(), 0);
}

TEST_CASE(RunQueue_EraseExisting) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    queue.enqueue({7.0, 8});
    ASSERT_TRUE(queue.erase({3.0, 5}));
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 8);
}

TEST_CASE(RunQueue_EraseMissing) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_FALSE(queue.erase({9.0, 9}));
    ASSERT_EQ(queue.size(), 1);
}

TEST_CASE(RunQueue_EraseEmpty) {
    RunQueue queue;
    ASSERT_FALSE(queue.erase({3.0, 5}));
    ASSERT_EQ(queue.size(), 0);
}

TEST_CASE(RunQueue_EraseWrongVruntime) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_FALSE(queue.erase({4.0, 5}));
    ASSERT_EQ(queue.popMin(), 5);
}

TEST_CASE(RunQueue_EraseTwice) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_TRUE(queue.erase({3.0, 5}));
    ASSERT_FALSE(queue.erase({3.0, 5}));
    ASSERT_EQ(queue.size(), 0);
}

TEST_CASE(RunQueue_OrderedKeys) {
    RunQueue queue;
    queue.enqueue({7.0, 1});
    queue.enqueue({3.0, 8});
    queue.enqueue({3.0, 5});
    auto keys = queue.orderedKeys();
    ASSERT_EQ(keys.GetSize(), 3);
    ASSERT_EQ(keys.Get(0).id, 5);
    ASSERT_EQ(keys.Get(1).id, 8);
    ASSERT_EQ(keys.Get(2).id, 1);
    ASSERT_EQ(queue.size(), 3);
}

TEST_CASE(RunQueue_OrderedKeysEmpty) {
    RunQueue queue;
    ASSERT_TRUE(queue.orderedKeys().IsEmpty());
}

TEST_CASE(RunQueue_CopyCtorIndependent) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    RunQueue copy(queue);
    ASSERT_TRUE(copy.erase({3.0, 5}));
    ASSERT_EQ(queue.size(), 1);
    ASSERT_TRUE(copy.empty());
}

TEST_CASE(RunQueue_CopyAssignReplaces) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    RunQueue copy;
    copy.enqueue({7.0, 8});
    copy = queue;
    ASSERT_EQ(copy.size(), 1);
    ASSERT_EQ(copy.popMin(), 5);
    ASSERT_EQ(queue.size(), 1);
}

TEST_CASE(RunQueue_SelfAssignment) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    queue = queue;
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.popMin(), 5);
}

TEST_CASE(RunQueue_EnqueueAfterEmpty) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    queue.popMin();
    queue.enqueue({1.0, 8});
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.popMin(), 8);
}

TEST_CASE(RunQueue_DeleteMixedKeys) {
    RunQueue queue;
    for (PID id = 1000; id > 0; --id) {
        queue.enqueue({static_cast<double>(id % 17), id});
    }
    for (PID id = 2; id <= 1000; id += 2) {
        ASSERT_TRUE(queue.erase({static_cast<double>(id % 17), id}));
    }
    ASSERT_EQ(queue.size(), 500);
    for (PID remainder = 0; remainder < 17; ++remainder) {
        for (PID id = 1; id <= 1000; id += 2) {
            if (id % 17 == remainder) {
                ASSERT_EQ(queue.peekMin()->vruntime, static_cast<double>(remainder));
                ASSERT_EQ(queue.popMin(), id);
            }
        }
    }
    ASSERT_TRUE(queue.empty());
    ASSERT_EQ(queue.size(), 0);
}

TEST_CASE(RunQueue_EnqueueNaN) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.enqueue({std::numeric_limits<double>::quiet_NaN(), 8}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EraseNaN) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.erase({std::numeric_limits<double>::quiet_NaN(), 8}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EnqueueInfinity) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.enqueue({std::numeric_limits<double>::infinity(), 8}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EraseInfinity) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.erase({std::numeric_limits<double>::infinity(), 8}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EnqueueNegativeInfinity) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.enqueue({-std::numeric_limits<double>::infinity(), 8}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EraseNegativeInfinity) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.erase({-std::numeric_limits<double>::infinity(), 8}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EnqueueZeroPid) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.enqueue({0.0, 0}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

TEST_CASE(RunQueue_EraseZeroPid) {
    RunQueue queue;
    queue.enqueue({3.0, 5});
    ASSERT_THROW(queue.erase({0.0, 0}), std::invalid_argument);
    ASSERT_EQ(queue.size(), 1);
    ASSERT_EQ(queue.peekMin()->id, 5);
}

void run_run_queue_tests() {
    std::cout << "\n=== run_run_queue_tests ===\n";
    RUN_TEST(RunQueue_DefaultCtor);
    RUN_TEST(RunQueue_EnqueueSingle);
    RUN_TEST(RunQueue_EnqueueDuplicate);
    RUN_TEST(RunQueue_SameVruntimeDifferentPids);
    RUN_TEST(RunQueue_VruntimeBeforePid);
    RUN_TEST(RunQueue_PeekEmpty);
    RUN_TEST(RunQueue_PeekDoesNotRemove);
    RUN_TEST(RunQueue_PopEmpty);
    RUN_TEST(RunQueue_PopUntilEmpty);
    RUN_TEST(RunQueue_EraseExisting);
    RUN_TEST(RunQueue_EraseMissing);
    RUN_TEST(RunQueue_EraseEmpty);
    RUN_TEST(RunQueue_EraseWrongVruntime);
    RUN_TEST(RunQueue_EraseTwice);
    RUN_TEST(RunQueue_OrderedKeys);
    RUN_TEST(RunQueue_OrderedKeysEmpty);
    RUN_TEST(RunQueue_CopyCtorIndependent);
    RUN_TEST(RunQueue_CopyAssignReplaces);
    RUN_TEST(RunQueue_SelfAssignment);
    RUN_TEST(RunQueue_EnqueueAfterEmpty);
    RUN_TEST(RunQueue_DeleteMixedKeys);
    RUN_TEST(RunQueue_EnqueueNaN);
    RUN_TEST(RunQueue_EraseNaN);
    RUN_TEST(RunQueue_EnqueueInfinity);
    RUN_TEST(RunQueue_EraseInfinity);
    RUN_TEST(RunQueue_EnqueueNegativeInfinity);
    RUN_TEST(RunQueue_EraseNegativeInfinity);
    RUN_TEST(RunQueue_EnqueueZeroPid);
    RUN_TEST(RunQueue_EraseZeroPid);
}

#endif

