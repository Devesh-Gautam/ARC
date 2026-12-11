#include "policies.hpp"
#include <chrono>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
static double elapsed_clock_seconds() {
    static const double frequency = [] {
        LARGE_INTEGER hz;
        if (!QueryPerformanceFrequency(&hz)) throw std::runtime_error("Timer unavailable");
        return double(hz.QuadPart);
    }();
    LARGE_INTEGER ticks;
    QueryPerformanceCounter(&ticks);
    return ticks.QuadPart / frequency;
}
#else
static double elapsed_clock_seconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
#endif

static std::unique_ptr<Cache> make_cache(const std::string& name, std::size_t size) {
    if (name == "ARC") return std::make_unique<ArcCache>(size);
    if (name == "LFU") return std::make_unique<LfuCache>(size);
    return std::make_unique<RecencyCache>(size, name == "MRU");
}

int main() {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);
    std::vector<Block> blocks;
    Block block;
    while (std::cin >> block) blocks.push_back(block);
    if (blocks.empty() || !std::cin.eof()) {
        std::cerr << "Expected a nonempty stream of numeric block IDs\n";
        return 1;
    }
    std::cout << "policy,capacity,block_accesses,hits,hit_percent,median_ns_per_access\n";
    std::cout << std::fixed << std::setprecision(3);
    for (const auto capacity : {100, 250, 500, 1000, 2500, 5000}) {
        for (const std::string policy : {"LRU", "LFU", "MRU", "ARC"}) {
            std::array<double, 5> times;
            std::uint64_t hits = 0;
            for (auto& elapsed : times) {
                auto cache = make_cache(policy, capacity);
                hits = 0;
                const double start = elapsed_clock_seconds();
                for (auto id : blocks) hits += cache->access(id);
                elapsed = (elapsed_clock_seconds() - start) * 1e9 / blocks.size();
            }
            std::sort(times.begin(), times.end());
            std::cout << policy << ',' << capacity << ',' << blocks.size() << ',' << hits
                      << ',' << 100.0 * hits / blocks.size() << ',' << times[2] << '\n';
        }
    }
}
