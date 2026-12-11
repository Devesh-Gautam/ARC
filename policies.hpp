#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <list>
#include <stdexcept>
#include <unordered_map>

using Block = std::uint64_t;
using Queue = std::list<Block>;

class Cache {
protected:
    const std::size_t capacity;
public:
    explicit Cache(std::size_t count) : capacity(count) {
        if (!count) throw std::invalid_argument("Cache capacity must be positive");
    }
    Cache(const Cache&) = delete;
    Cache& operator=(const Cache&) = delete;
    virtual ~Cache() = default;
    virtual bool access(Block block) = 0;
};

class RecencyCache final : public Cache {
    Queue order;
    std::unordered_map<Block, Queue::iterator> index;
    const bool evict_newest;
public:
    RecencyCache(std::size_t count, bool newest) : Cache(count), evict_newest(newest) {}
    bool access(Block block) override {
        auto found = index.find(block);
        if (found != index.end()) {
            order.splice(order.begin(), order, found->second);
            return true;
        }
        if (order.size() == capacity) {
            auto victim = evict_newest ? order.begin() : std::prev(order.end());
            index.erase(*victim);
            order.erase(victim);
        }
        order.push_front(block);
        index.emplace(block, order.begin());
        return false;
    }
};

class LfuCache final : public Cache {
    struct Entry { std::uint64_t frequency; Queue::iterator position; };
    std::unordered_map<Block, Entry> index;
    std::unordered_map<std::uint64_t, Queue> buckets;
    std::uint64_t minimum = 0;
public:
    using Cache::Cache;
    bool access(Block block) override {
        auto found = index.find(block);
        if (found != index.end()) {
            auto& entry = found->second;
            const auto old = entry.frequency++;
            auto& next = buckets[entry.frequency];
            auto& previous = buckets.at(old);
            next.splice(next.begin(), previous, entry.position);
            if (previous.empty()) {
                buckets.erase(old);
                if (minimum == old) minimum = entry.frequency;
            }
            return true;
        }
        if (index.size() == capacity) {
            auto& victims = buckets.at(minimum);
            index.erase(victims.back());
            victims.pop_back();
            if (victims.empty()) buckets.erase(minimum);
        }
        minimum = 1;
        auto& newest = buckets[minimum];
        newest.push_front(block);
        index.emplace(block, Entry{minimum, newest.begin()});
        return false;
    }
};

class ArcCache final : public Cache {
    enum Group { T1, T2, B1, B2 };
    struct Entry { Group group; Queue::iterator position; };
    std::array<Queue, 4> lists;
    std::unordered_map<Block, Entry> directory;
    double target = 0;  // Target resident space for recently seen blocks (T1).

    void move(Entry& entry, Group destination) {
        auto& queue = lists[destination];
        queue.splice(queue.begin(), lists[entry.group], entry.position);
        entry.group = destination;
    }
    void discard(Group group) {
        directory.erase(lists[group].back());
        lists[group].pop_back();
    }
    void replace(bool returning_from_b2) {
        const auto recent = lists[T1].size();
        const bool take_recent = recent > 0 &&
            (recent > target || (returning_from_b2 && recent == target));
        const Group source = take_recent ? T1 : T2;
        move(directory.at(lists[source].back()), take_recent ? B1 : B2);
    }
public:
    using Cache::Cache;
    bool access(Block block) override {
        auto found = directory.find(block);
        if (found != directory.end()) {
            auto& entry = found->second;
            const Group group = entry.group;
            if (group == T1 || group == T2) {
                move(entry, T2);
                return true;
            }
            // A ghost records an evicted identifier. Its return is a cache miss.
            const bool from_b2 = group == B2;
            const auto other_size = lists[from_b2 ? B1 : B2].size();
            const double step = std::max(1.0, double(other_size) / lists[group].size());
            target = from_b2 ? std::max(0.0, target - step)
                             : std::min(double(capacity), target + step);
            replace(from_b2);
            move(entry, T2);
            return false;
        }
        if (lists[T1].size() + lists[B1].size() == capacity) {
            if (lists[T1].size() == capacity) {
                discard(T1);
            } else {
                discard(B1);
                replace(false);
            }
        } else if (directory.size() >= capacity) {
            if (directory.size() - capacity == capacity) discard(B2);
            replace(false);
        }
        lists[T1].push_front(block);
        directory.emplace(block, Entry{T1, lists[T1].begin()});
        return false;
    }
};
