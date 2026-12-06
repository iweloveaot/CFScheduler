#include "run_queue.h"

#include <cmath>
#include <stdexcept>

bool RunQueue::KeyLess::operator()(const SchedulingKey& a,
                                   const SchedulingKey& b) const {
    if (a.vruntime < b.vruntime) {
        return true;
    }
    if (a.vruntime > b.vruntime) {
        return false;
    }
    return a.id < b.id;
}

void RunQueue::CollectKey::operator()(const SchedulingKey& key,
                                      const PID&) const {
    keys.push_back(key);
}

RunQueue::RunQueue() : tree(KeyLess{}) {
}

void RunQueue::validateKey(const SchedulingKey& key) {
    if (!std::isfinite(key.vruntime)) {
        throw std::invalid_argument("vruntime must be finite");
    }
    if (key.id == 0) {
        throw std::invalid_argument("PID must be positive");
    }
}

void RunQueue::enqueue(SchedulingKey key) {
    validateKey(key);
    if (tree.find(key) != nullptr) {
        throw std::logic_error("Scheduling key is already in RunQueue");
    }

    tree.insert(key, key.id);
    ++count;
}

bool RunQueue::erase(SchedulingKey key) {
    validateKey(key);
    if (!tree.erase(key)) {
        return false;
    }
    --count;
    return true;
}

std::optional<SchedulingKey> RunQueue::peekMin() const {
    if (tree.empty()) {
        return std::nullopt;
    }

    const auto* node = tree.get_root();
    const auto* nil = tree.get_nil();
    while (node->left != nil) {
        node = node->left;
    }
    return node->key;
}

std::optional<PID> RunQueue::popMin() {
    std::optional<SchedulingKey> key = peekMin();
    if (!key.has_value()) {
        return std::nullopt;
    }

    // Ключ уже скопирован: после удаления узел дерева использовать нельзя.
    erase(*key);
    return key->id;
}

std::size_t RunQueue::size() const {
    return count;
}

bool RunQueue::empty() const {
    return tree.empty();
}

std::vector<SchedulingKey> RunQueue::orderedKeys() const {
    std::vector<SchedulingKey> keys;
    keys.reserve(count);
    tree.traverse(traversal::LNR{}, CollectKey{keys});
    return keys;
}
