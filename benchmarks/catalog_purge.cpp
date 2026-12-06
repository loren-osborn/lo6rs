// Standalone microbenchmark; see docs/performance.md for build and interpretation.
#include <lo6rs/catalogs.hpp>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace lo6rs;
using namespace lo6rs::resources;
struct CBenchTag {
    using Dependencies = CDependencies<>;
};
using Clock = std::chrono::steady_clock;
int main(int argc, char** argv_ptr) {
    try {
        std::size_t n = argc > 1 ? std::stoull(argv_ptr[1]) : 100000;
        std::size_t k = argc > 2 ? std::stoull(argv_ptr[2]) : 32;
        std::size_t repetitions = argc > 3 ? std::stoull(argv_ptr[3]) : 200;
        if (!n || n > 1000000 || k > n || !repetitions || repetitions > 100000)
            throw std::invalid_argument(
                "use 1..1000000 entries, 0..entries candidates, 1..100000 repetitions");
        StaticResourceList<int, CBenchTag> catalog({"bench", "Benchmark"});
        // Zero padding gives monotonically increasing names and avoids measuring
        // insertion into the middle of the sorted enumeration vector.
        for (std::size_t i = 0; i < n; ++i) {
            auto name = std::to_string(1000000 + i);
            catalog.append({name, name}, [] { return std::make_unique<int>(1); });
        }
        catalog.seal();
        std::chrono::nanoseconds scanning{}, purging{};
        std::size_t observed = 0, removed = 0;
        for (std::size_t trial = 0; trial < repetitions; ++trial) {
            for (std::size_t i = 0; i < k; ++i)
                catalog.preload(static_cast<std::int32_t>(i));
            auto t = Clock::now();
            for (auto i : catalog)
                if (catalog.resident(i) && !catalog.count(i))
                    ++observed;
            auto u = Clock::now();
            scanning += std::chrono::duration_cast<std::chrono::nanoseconds>(u - t);
            auto count = catalog.purge();
            auto v = Clock::now();
            purging += std::chrono::duration_cast<std::chrono::nanoseconds>(v - u);
            removed += count;
            if (count != k || catalog.purgeCandidateCount() != 0)
                throw std::runtime_error("incorrect purge result");
        }
        if (observed != removed)
            throw std::runtime_error("scan and purge disagreed");
        std::cout << "entries=" << n << " candidates=" << k << " repetitions=" << repetitions
                  << "\n"
                  << std::fixed << std::setprecision(2)
                  << "scan-only mean us: " << scanning.count() / 1000.0 / repetitions << "\n"
                  << "candidate purge mean us: " << purging.count() / 1000.0 / repetitions << "\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
