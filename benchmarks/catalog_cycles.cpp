// Standalone comparison of cycle-collector scaling with catalog extent.
#include <lo6rs/catalogs.hpp>
#include <chrono>
#include <iomanip>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
struct CTag {
    using Dependencies = CDependencies<>;
    static constexpr auto SAME_LIST = SameList::CYCLIC;
};
struct CPayload;
using Catalog = StaticResourceList<CPayload, CTag>;
Catalog& catalog();
using Ref = CResourceIndex<catalog, true, CTag>;
struct CPayload {
    Ref m_next;
    explicit CPayload(std::int32_t i) : m_next(i) {}
};
Catalog& catalog() {
    static Catalog c({"bench_cycles", "Cycle Benchmark"},
                     [](const CPayload& p, const Catalog::Visit& visit) {
                         if (p.m_next)
                             visit(p.m_next.index());
                     });
    return c;
}
int main(int argc, char** argv_ptr) {
    try {
        auto n = argc > 1 ? std::stoull(argv_ptr[1]) : 100000;
        auto k = argc > 2 ? std::stoull(argv_ptr[2]) : 32;
        auto repetitions = argc > 3 ? std::stoull(argv_ptr[3]) : 200;
        if (!n || n > 1000000 || k > n || !repetitions || repetitions > 100000)
            throw std::invalid_argument(
                "use 1..1000000 entries, 0..entries residents, 1..100000 repetitions");
        auto& list = catalog();
        for (std::size_t i = 0; i < n; ++i) {
            auto name = std::to_string(1000000 + i);
            list.append({name, name}, [i, k] {
                return std::make_unique<CPayload>(i < k ? static_cast<std::int32_t>((i + 1) % k)
                                                        : NULL_RESOURCE_INDEX);
            });
        }
        list.seal();
        std::chrono::nanoseconds elapsed{};
        for (std::size_t trial = 0; trial < repetitions; ++trial) {
            for (std::size_t i = 0; i < k; ++i)
                list.preload(static_cast<std::int32_t>(i));
            auto start = std::chrono::steady_clock::now();
            auto count = list.purge();
            auto stop = std::chrono::steady_clock::now();
            elapsed += std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start);
            if (count != k)
                throw std::runtime_error("incorrect cycle purge result");
            for (std::size_t i = 0; i < k; ++i)
                if (list.count(static_cast<std::int32_t>(i)) ||
                    list.resident(static_cast<std::int32_t>(i)))
                    throw std::runtime_error("cycle remained resident or retained");
        }
        std::cout << "entries=" << n << " ring residents=" << k << " repetitions=" << repetitions
                  << "\n"
                  << std::fixed << std::setprecision(2)
                  << "cycle purge mean us: " << elapsed.count() / 1000.0 / repetitions << '\n';
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
