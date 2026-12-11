#include "policies.hpp"
#include <iostream>
#include <string>

static void check(Cache& cache, const std::string& blocks, const std::string& expected) {
    std::string actual;
    for (char block : blocks) actual += cache.access(block) ? 'H' : 'M';
    if (actual != expected) {
        throw std::logic_error(blocks + " expected " + expected + " got " + actual);
    }
}

int main() {
    RecencyCache lru(2, false), mru(2, true);
    LfuCache lfu(2), tie(2);
    check(lru, "ABAACB", "MMHHMM");
    check(mru, "ABAACB", "MMHHMH");
    check(lfu, "ABAACB", "MMHHMM");
    check(tie, "ABCB", "MMMH");

    ArcCache ghosts(2), scan(3), single(1);
    // B returns from B1, then A from B2. Both fetch the block again.
    check(ghosts, "ABACBAA", "MMHMMMH");
    check(scan, "ABABCDEFAB", "MMHHMMMMHH");
    check(single, "AABBA", "MHMHM");
    std::cout << "Policy checks passed\n";
}
