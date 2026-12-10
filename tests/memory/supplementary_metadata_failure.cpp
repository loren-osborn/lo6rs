#include "../noninteractive_errors.hpp"
#include <lo6rs/reflected_geometry.hpp>
#include <iostream>
#include <sstream>

namespace probe {
std::size_t outstanding();
void fail_after(std::size_t n);
void cancel_failure();
} // namespace probe
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
using Line = CLine<int>;
using Point = CPoint<int>;
void check(bool condition) {
    if (!condition)
        throw std::runtime_error("supplementary metadata allocation failure contract");
}
template <class F> void sweep(unsigned int mode) {
    CSerializationRegistry registry;
    const Line prototype;
    auto plan_ptr = registry.selectInlineLayout(prototype, mode);
    Line source(Point{1, 2}, Point{3, 4});
    source.m_start.addDynamicProperty("Number", "int", 7);
    source.m_end.addDynamicProperty("Number", "int", 8);
    source.addDynamicProperty("Number", "int", 9);
    const auto document = plan_ptr->encodeSupplemented<F>(source);
    auto read = [&](Line& target) {
        std::istringstream primary(document.m_primary), metadata(document.m_supplementary);
        plan_ptr->readSupplemented<F>(primary, document.m_primary.size(), metadata,
                                      document.m_supplementary.size(), target);
    };
    auto same = [](const CSupplementedRecord& a, const CSupplementedRecord& b) {
        return a.m_primary == b.m_primary && a.m_supplementary == b.m_supplementary;
    };
    // Warm up before measuring the live provider allocations.
    {
        Line warm;
        read(warm);
        check(same(plan_ptr->encodeSupplemented<F>(warm), document));
    }
    std::size_t failures = 0;
    bool success = false;
    for (std::size_t i = 0; i < 2048 && !success; ++i) {
        auto baseline = probe::outstanding();
        {
            Line target(Point{11, 12}, Point{13, 14});
            target.m_end.addDynamicProperty("Number", "int", 2);
            target.addDynamicProperty("Number", "int", 3);
            const auto before = plan_ptr->encodeSupplemented<F>(target);
            probe::fail_after(i);
            try {
                read(target);
                probe::cancel_failure();
                check(same(plan_ptr->encodeSupplemented<F>(target), document));
                success = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                check(same(plan_ptr->encodeSupplemented<F>(target), before));
                ++failures;
            } catch (...) {
                probe::cancel_failure();
                throw;
            }
        }
        check(probe::outstanding() == baseline);
    }
    check(success && failures > 0);
    std::cout << F::ID << " supplementary read: " << failures
              << " provider allocation failures rolled back\n";
}
} // namespace
int main() {
    configure_noninteractive_test_errors();
    try {
        configure_dynamic_properties({{"int", integer_type<int>(0, 100)}});
        sweep<CBinary>(DefaultSerializationTypes::BINARY);
        sweep<CWire>(DefaultSerializationTypes::WIRE);
    } catch (const std::exception& error) {
        probe::cancel_failure();
        std::cerr << error.what() << '\n';
        return 1;
    }
}
