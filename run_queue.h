#ifndef _SCHEDULER_RUN_QUEUE_H_
#define _SCHEDULER_RUN_QUEUE_H_

#include <cstddef>
#include <optional>
#include <vector>

#include "task.h"
#include "lib/rbTree.h"

class RunQueue {
private:
    struct KeyLess {
        bool operator()(const SchedulingKey& a, const SchedulingKey& b) const;
    };

    struct CollectKey {
        std::vector<SchedulingKey>& keys;
        void operator()(const SchedulingKey& key, const PID& id) const;
    };

    RedBlackTree<SchedulingKey, PID> tree;
    std::size_t count = 0;

    void validateKey(const SchedulingKey& key);

public:
    RunQueue();

    RunQueue(const RunQueue& other) = default;
    RunQueue& operator=(const RunQueue& other) = default;

    void enqueue(SchedulingKey key);
    bool erase(SchedulingKey key);
    std::optional<SchedulingKey> peekMin() const;
    std::optional<PID> popMin();
    std::size_t size() const;
    bool empty() const;
    std::vector<SchedulingKey> orderedKeys() const;
};

#endif
