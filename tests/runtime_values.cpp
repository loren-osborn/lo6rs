#include "noninteractive_errors.hpp"
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/runtime_value.hpp>
#include <any>
#include <lo6rs/memory/any.hpp>
#include <cstddef>
#include <iostream>
#include <memory>
#include <string_view>
#include <utility>

namespace probe {
std::size_t outstanding();
bool owns(const void*);
void fail();
} // namespace probe
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
template <class E, class F> void rejects(F f) {
    try {
        f();
    } catch (const E&) {
        return;
    }
    throw std::runtime_error("expected rejection");
}
struct alignas(128) CTracked {
    static inline int sm_live = 0;
    static inline bool sm_bFail = false;
    int m_value = 3;
    // Make the intentionally over-aligned test object's padding explicit.
    std::byte m_padding[128 - sizeof(int)]{};
    CTracked() {
        ++sm_live;
    }
    CTracked(const CTracked& r) : m_value(r.m_value) {
        if (sm_bFail)
            throw std::runtime_error("copy failure");
        ++sm_live;
    }
    CTracked& operator=(const CTracked&) = default;
    ~CTracked() {
        --sm_live;
    }
};
// Isolate compiler/STL exception paths from LO6RS's type-erased storage.
// Run in a separate process so a native heap failure cannot hide its origin.
static int native_probe() {
    try {
        {
            CTracked sample;
            std::any boxed(sample);
            LO6RS_TEST_CHECK(CTracked::sm_live == 2);
            CTracked::sm_bFail = true;
            std::cerr << "native probe: throwing aligned new\n";
            rejects<std::runtime_error>(
                [&] { auto copy_ptr = std::make_unique<CTracked>(sample); });
            LO6RS_TEST_CHECK(CTracked::sm_live == 2);
            std::cerr << "native probe: throwing std::any construction\n";
            rejects<std::runtime_error>([&] { std::any copy(std::as_const(sample)); });
            LO6RS_TEST_CHECK(CTracked::sm_live == 2);
            std::cerr << "native probe: throwing std::any copy\n";
            rejects<std::runtime_error>([&] { std::any copy(boxed); });
            LO6RS_TEST_CHECK(CTracked::sm_live == 2);
            std::cerr << "native probe: throwing placement construction\n";
            alignas(CTracked) std::byte storage[sizeof(CTracked)];
            rejects<std::runtime_error>([&] {
                auto* copy_ptr = std::construct_at(reinterpret_cast<CTracked*>(storage), sample);
                std::destroy_at(copy_ptr);
            });
            LO6RS_TEST_CHECK(CTracked::sm_live == 2);
            CTracked::sm_bFail = false;
            std::cerr << "native probe: destroying original objects\n";
        }
        LO6RS_TEST_CHECK(CTracked::sm_live == 0);
        std::cout << "native probe PASS" << std::endl;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
// A native type with a usable explicit value but no default constructor.
struct CNoDefault {
    int m_number;
    explicit CNoDefault(int n) : m_number(n) {}
};
// Copying an owned value should require just one native copy.
struct CCopyCounted {
    static inline int sm_copies = 0;
    int m_number = 0;
    explicit CCopyCounted(int n) : m_number(n) {}
    CCopyCounted(const CCopyCounted& other) : m_number(other.m_number) {
        ++sm_copies;
    }
    CCopyCounted& operator=(const CCopyCounted&) = default;
};
class CCustomCopyDescriptor final : public CNativeTypeBase<CCopyCounted> {
public:
    mutable int m_constructions = 0;
    void constructOwnedValue(void* ptr, const memory::any& value) const override {
        CNativeTypeBase<CCopyCounted>::constructOwnedValue(ptr, value);
        ++m_constructions;
    }
};
// Fail only on the second native construction, after a previous sample has
// already been staged. This must not leak either slot on graph-read failure.
class CFailingCandidate final : public CNativeTypeBase<int> {
public:
    mutable int m_constructed = 0, m_destroyed = 0;
    void constructOwnedValue(void* ptr, const memory::any& value) const override {
        if (m_constructed == 1)
            throw std::bad_alloc();
        CNativeTypeBase<int>::constructOwnedValue(ptr, value);
        ++m_constructed;
    }
    void destroyOwnedValue(void* ptr) const noexcept override {
        CNativeTypeBase<int>::destroyOwnedValue(ptr);
        ++m_destroyed;
    }
};
static int run() {
    try {
        std::cerr << "runtime values: integer lifetime and assignment\n";
        auto integer_ptr = integer_type<int>(1, 100, 7);
        CRuntimeValue value(integer_ptr);
        LO6RS_TEST_CHECK(value.get<int>() == 7 && probe::owns(value.address()));
        auto copy = value;
        LO6RS_TEST_CHECK(copy.address() != value.address());
        copy.assign(12);
        LO6RS_TEST_CHECK(copy.get<int>() == 12 && value.get<int>() == 7);
        rejects<std::out_of_range>([&] { copy.assign(101); });
        rejects<memory::bad_any_cast>([&] { copy.assign(std::string("bad")); });
        LO6RS_TEST_CHECK(copy.get<int>() == 12);
        auto before = probe::outstanding();
        auto address_ptr = copy.address();
        probe::fail();
        rejects<std::bad_alloc>([&] { copy.assign(13); });
        LO6RS_TEST_CHECK(copy.address() == address_ptr && copy.get<int>() == 12 &&
                         probe::outstanding() == before);
        rejects<std::invalid_argument>([&] { (void)copy.get<double>(); });
        copy.reset();
        LO6RS_TEST_CHECK(copy.get<int>() == 7);
        auto moved = std::move(copy);
        LO6RS_TEST_CHECK(!copy && moved.get<int>() == 7);
        rejects<std::logic_error>([&] { (void)copy.type(); });
        copy = moved;
        LO6RS_TEST_CHECK(copy.get<int>() == 7);
        rejects<std::invalid_argument>([] { CRuntimeValue bad(TypePtr{}); });
        rejects<std::invalid_argument>([] { CRuntimeValue bad(void_type()); });
        std::cerr << "runtime values: explicit construction without a default\n";
        auto no_default_ptr = make_type<CNativeType<CNoDefault>>();
        before = probe::outstanding();
        rejects<std::logic_error>([&] { CRuntimeValue bad(no_default_ptr); });
        LO6RS_TEST_CHECK(probe::outstanding() == before);
        CRuntimeValue explicit_value(no_default_ptr, CNoDefault(18));
        LO6RS_TEST_CHECK(explicit_value.get<CNoDefault>().m_number == 18);
        auto counted_ptr = make_type<CNativeType<CCopyCounted>>();
        CRuntimeValue original(counted_ptr, CCopyCounted(24));
        CCopyCounted::sm_copies = 0;
        CRuntimeValue duplicate(original);
        LO6RS_TEST_CHECK(CCopyCounted::sm_copies == 1 &&
                         duplicate.get<CCopyCounted>().m_number == 24);
        LO6RS_TEST_CHECK(duplicate.address() != original.address());
        CCopyCounted::sm_copies = 0;
        duplicate = original;
        LO6RS_TEST_CHECK(CCopyCounted::sm_copies == 1 &&
                         duplicate.get<CCopyCounted>().m_number == 24);
        auto custom_ptr = memory::make_shared<CCustomCopyDescriptor>();
        CRuntimeValue custom_original(custom_ptr, CCopyCounted(42));
        CRuntimeValue custom_copy(custom_original);
        LO6RS_TEST_CHECK(custom_ptr->m_constructions == 2 &&
                         custom_copy.get<CCopyCounted>().m_number == 42);
        std::cerr << "runtime values: allocator-aware string copies\n";
        auto text_ptr = make_type<CNativeType<std::pmr::string>>();
        std::pmr::string source(300, 'x');
        CRuntimeValue pmr(text_ptr, memory::any(source));
        LO6RS_TEST_CHECK(pmr.get<std::pmr::string>().get_allocator().resource() ==
                         memory::resource());
        LO6RS_TEST_CHECK(probe::owns(pmr.get<std::pmr::string>().data()));
        auto pmr_copy = pmr;
        LO6RS_TEST_CHECK(pmr_copy.get<std::pmr::string>().get_allocator().resource() ==
                         memory::resource());
        LO6RS_TEST_CHECK(pmr_copy.get<std::pmr::string>() == source);
        LO6RS_TEST_CHECK(pmr_copy.get<std::pmr::string>().data() !=
                         pmr.get<std::pmr::string>().data());
        std::cerr << "runtime values: over-aligned storage and throwing copies\n";
        auto tracked_ptr = make_type<CNativeType<CTracked>>();
        before = probe::outstanding();
        {
            CRuntimeValue a(tracked_ptr);
            LO6RS_TEST_CHECK(CTracked::sm_live == 1);
            LO6RS_TEST_CHECK(reinterpret_cast<std::uintptr_t>(a.address()) % alignof(CTracked) ==
                             0);
            CRuntimeValue b(a);
            LO6RS_TEST_CHECK(CTracked::sm_live == 2);
            // Explicit boxed assignment and independent owned copies both preserve the old value.
            CTracked sample;
            memory::any boxed(sample);
            auto count = probe::outstanding();
            std::cerr << "runtime values: expect copy failure during value copy\n";
            CTracked::sm_bFail = true;
            rejects<std::runtime_error>([&] { b = a; });
            LO6RS_TEST_CHECK(CTracked::sm_live == 4 && b.get<CTracked>().m_value == 3);
            LO6RS_TEST_CHECK(probe::outstanding() == count);
            std::cerr << "runtime values: expect failure during owned construction\n";
            rejects<std::runtime_error>([&] { b.assign(boxed); });
            LO6RS_TEST_CHECK(CTracked::sm_live == 4 && b.get<CTracked>().m_value == 3);
            LO6RS_TEST_CHECK(probe::outstanding() == count);
            CTracked::sm_bFail = false;
            std::cerr << "runtime values: destroying over-aligned values\n";
        }
        LO6RS_TEST_CHECK(CTracked::sm_live == 0 && probe::outstanding() == before);
        std::cerr << "runtime values: graph population rollback\n";
        // Warm the lazy descriptors before checking the population rollback.
        (void)CUnknownObject::GetStaticClassInfo();
        auto candidate_ptr = memory::make_shared<CFailingCandidate>();
        CContext c;
        c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        c.policy().m_bPromoteUnknownProperties = true;
        c.policy().m_unknownPropertyCandidates = [&](const CUnknownPropertySet&,
                                                     const CUnknownProperty&, const CFormat&) {
            return memory::Vector<TypePtr>{candidate_ptr};
        };
        const std::string bytes = R"({"Classes" = [2;"Missing";"Missing";];
          "Objects" = [2;{"Value" = 1;};{"Value" = 2;};];})";
        before = probe::outstanding();
        rejects<std::bad_alloc>([&] {
            std::istringstream input(bytes);
            (void)read_graph(input, format<CLegacyText>(), c);
        });
        std::cerr << "runtime values: rollback constructed=" << candidate_ptr->m_constructed
                  << " destroyed=" << candidate_ptr->m_destroyed << '\n';
        LO6RS_TEST_CHECK(candidate_ptr->m_constructed == 1 && candidate_ptr->m_destroyed == 1);
        LO6RS_TEST_CHECK(probe::outstanding() == before);
        std::cerr << "runtime values: assertions complete; destroying local values\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

int main(int argc, char** argv_ptr) {
    configure_noninteractive_test_errors();
    if (argc == 2 && std::string_view(argv_ptr[1]) == "--native-probe")
        return native_probe();
    if (argc != 1)
        return 2;
    const auto status = run();
    if (status == 0)
        std::cout << "runtime value lifetime PASS (local teardown complete)" << std::endl;
    return status;
}
