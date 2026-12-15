#include "../noninteractive_errors.hpp"
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/memory.hpp>
#include <cstdint>
#include <iostream>
#include <list>
#include <limits>
#include <cstring>
namespace probe {
std::size_t count();
std::size_t outstanding();
std::size_t initialization_count();
void fail();
void fail_after(std::size_t);
void cancel_failure();
unsigned line();
const char* file();
} // namespace probe
#define LO6RS_TEST_CHECK(x)                                                                        \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
using namespace lo6rs;
struct alignas(128) CItem final : CObject {
    int m_value = 7;
    memory::Vector<int> m_numbers{1, 2, 3};
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CItem, "Item", "Item")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_numbers, "numbers", "Numbers",
                     sequence_type<int, memory::CAllocator<int>>(integer_type<int>(0, 10)));
LO6RS_END_CLASS()
struct alignas(128) CThrowing : memory::CAllocated {
    CThrowing() {
        throw 1;
    }
};
struct COrdinaryThrowing : memory::CAllocated {
    COrdinaryThrowing() {
        throw 1;
    }
};
struct alignas(128) CAligned {
    int m_value = 42;
};
int main(int argc, char** argv_ptr) {
    configure_noninteractive_test_errors();
    try {
        LO6RS_TEST_CHECK(argc == 2);
        std::string_view test = argv_ptr[1];
        if (test == "startup") {
            LO6RS_TEST_CHECK(probe::initialization_count() == 1 && probe::count() > 0);
            LO6RS_TEST_CHECK(CItem::GetStaticClassInfo().name().m_human == "Item");
        } else if (test == "location") {
            auto line = static_cast<unsigned>(__LINE__ + 1);
            auto ptr = memory::allocate(17, alignof(int));
            LO6RS_TEST_CHECK(probe::line() == line);
            LO6RS_TEST_CHECK(std::strstr(probe::file(), "main.cpp"));
            memory::deallocate(ptr, 17, alignof(int));
        } else if (test == "containers") {
            auto baseline = probe::outstanding();
            auto count = probe::count();
            {
                memory::Vector<CAligned> v;
                v.resize(9);
                LO6RS_TEST_CHECK(reinterpret_cast<std::uintptr_t>(v.data()) % alignof(CAligned) ==
                                 0);
                std::list<int, memory::CAllocator<int>> l{1, 2, 3};
                auto copy = l;
                LO6RS_TEST_CHECK(copy == l);
                memory::UnorderedMap<int, int> map;
                map.emplace(4, 5);
                LO6RS_TEST_CHECK(map.at(4) == 5);
                LO6RS_TEST_CHECK(probe::count() > count);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == baseline);
        } else if (test == "shared") {
            auto baseline = probe::outstanding();
            std::weak_ptr<CAligned> weak_ptr;
            {
                auto ptr = memory::make_shared<CAligned>();
                weak_ptr = ptr;
                LO6RS_TEST_CHECK(ptr->m_value == 42);
                LO6RS_TEST_CHECK(reinterpret_cast<std::uintptr_t>(ptr.get()) % alignof(CAligned) ==
                                 0);
            }
            LO6RS_TEST_CHECK(weak_ptr.expired());
            LO6RS_TEST_CHECK(probe::outstanding() > baseline);
            weak_ptr.reset();
            LO6RS_TEST_CHECK(probe::outstanding() == baseline);
        } else if (test == "overflow") {
            memory::CAllocator<CAligned> a;
            auto count = probe::count();
            bool threw_bool = false;
            try {
                (void)a.allocate(std::numeric_limits<std::size_t>::max() / sizeof(CAligned) + 1);
            } catch (const std::bad_array_new_length&) {
                threw_bool = true;
            }
            LO6RS_TEST_CHECK(threw_bool && probe::count() == count);
        } else if (test == "failure") {
            memory::Vector<int> v{1, 2, 3};
            auto count = probe::outstanding();
            probe::fail();
            bool threw_bool = false;
            try {
                v.reserve(v.capacity() + 100);
            } catch (const std::bad_alloc&) {
                threw_bool = true;
            }
            LO6RS_TEST_CHECK(threw_bool && v.size() == 3 && v[2] == 3 &&
                             probe::outstanding() == count);
        } else if (test == "objects") {
            auto baseline = probe::outstanding();
            auto count = probe::count();
            {
                auto ptr = CItem::GetStaticClassInfo().create();
                LO6RS_TEST_CHECK(dynamic_cast<CItem&>(*ptr).m_value == 7);
                LO6RS_TEST_CHECK(reinterpret_cast<std::uintptr_t>(ptr.get()) % alignof(CItem) == 0);
                LO6RS_TEST_CHECK(probe::count() > count);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == baseline);
        } else if (test == "constructor_failure") {
            auto baseline = probe::outstanding();
            bool threw_bool = false;
            try {
                (void)new CThrowing;
            } catch (int) {
                threw_bool = true;
            }
            LO6RS_TEST_CHECK(threw_bool && probe::outstanding() == baseline);
        } else if (test == "ordinary_constructor_failure") {
            auto baseline = probe::outstanding();
            bool threw_bool = false;
            try {
                (void)new COrdinaryThrowing;
            } catch (int) {
                threw_bool = true;
            }
            LO6RS_TEST_CHECK(threw_bool && probe::outstanding() == baseline);
        } else if (test == "unique") {
            auto baseline = probe::outstanding();
            {
                auto ptr = memory::make_unique<CAligned>();
                LO6RS_TEST_CHECK(ptr->m_value == 42);
                LO6RS_TEST_CHECK(reinterpret_cast<std::uintptr_t>(ptr.get()) % alignof(CAligned) ==
                                 0);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == baseline);
            bool threw_bool = false;
            try {
                (void)memory::make_unique<CThrowing>();
            } catch (int) {
                threw_bool = true;
            }
            LO6RS_TEST_CHECK(threw_bool && probe::outstanding() == baseline);
            struct CTrackedUnique {
                int& m_constructed;
                int& m_destroyed;
                CTrackedUnique(int& constructed, int& destroyed)
                    : m_constructed(constructed), m_destroyed(destroyed) {
                    ++m_constructed;
                }
                ~CTrackedUnique() {
                    ++m_destroyed;
                }
            };
            int constructed = 0, destroyed = 0;
            {
                auto ptr = memory::make_unique<CTrackedUnique>(constructed, destroyed);
                LO6RS_TEST_CHECK(ptr && constructed == 1 && destroyed == 0);
            }
            LO6RS_TEST_CHECK(constructed == 1 && destroyed == 1 &&
                             probe::outstanding() == baseline);
            probe::fail();
            bool allocation_failed_bool = false;
            try {
                (void)memory::make_unique<CTrackedUnique>(constructed, destroyed);
            } catch (const std::bad_alloc&) {
                allocation_failed_bool = true;
            }
            LO6RS_TEST_CHECK(allocation_failed_bool && constructed == 1 && destroyed == 1 &&
                             probe::outstanding() == baseline);
        } else if (test == "adoption") {
            auto baseline = probe::outstanding();
            {
                auto ptr = memory::share(CItem::GetStaticClassInfo().create());
                LO6RS_TEST_CHECK(ptr->shared_from_this() == ptr);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == baseline);
            LO6RS_TEST_CHECK(!memory::share(std::unique_ptr<CItem>{}));
        } else if (test == "adoption_failure") {
            auto baseline = probe::outstanding();
            auto ptr = CItem::GetStaticClassInfo().create();
            probe::fail();
            bool threw_bool = false;
            try {
                (void)memory::share(std::move(ptr));
            } catch (const std::bad_alloc&) {
                threw_bool = true;
            }
            LO6RS_TEST_CHECK(threw_bool && !ptr && probe::outstanding() == baseline);
        } else if (test == "catalog") {
            struct CTag {
                using Dependencies = resources::CDependencies<>;
            };
            {
                resources::DynamicResourceList<CItem, CTag> catalog({"items", "Items"});
                auto id = catalog.append({"one", "One"}, [] { return std::make_unique<CItem>(); });
                LO6RS_TEST_CHECK(!catalog.resident(id));
                auto baseline = probe::outstanding();
                auto count = probe::count();
                catalog.preload(id);
                LO6RS_TEST_CHECK(catalog.resident(id) && probe::count() > count);
                LO6RS_TEST_CHECK(catalog.purge() == 1 && !catalog.resident(id) &&
                                 probe::outstanding() == baseline);
            }
        } else if (test == "reflected_sequence") {
            CItem obj;
            editor::CSession session;
            session.select(obj);
            session.edit("numbers", memory::Vector<int>{4, 5});
            LO6RS_TEST_CHECK(obj.m_numbers.size() == 2 && obj.m_numbers[0] == 4);
            LO6RS_TEST_CHECK(session.undo() && obj.m_numbers.size() == 3);
            for (auto f_ptr : serialization::formats()) {
                std::stringstream out;
                serialization::write_object(out, obj, *f_ptr);
                CItem restored;
                restored.m_numbers.clear();
                serialization::read_object(out, restored, *f_ptr);
                LO6RS_TEST_CHECK(restored.m_numbers == obj.m_numbers);
            }
        } else if (test == "catalog_failure") {
            std::cerr << "catalog failure: append rollback\n";
            struct CTag {
                using Dependencies = resources::CDependencies<>;
            };
            bool failed_bool = false, completed_bool = false;
            for (std::size_t n = 0; n < 64; ++n) {
                resources::DynamicResourceList<int, CTag> catalog({"faults", "Faults"});
                auto first =
                    catalog.append({"old", "Old"}, [] { return std::make_unique<int>(3); });
                catalog.preload(first);
                std::cerr << "catalog failure: append allocation " << n << '\n';
                probe::fail_after(n);
                try {
                    auto next =
                        catalog.append({"new", "New"}, [] { return std::make_unique<int>(4); });
                    probe::cancel_failure();
                    LO6RS_TEST_CHECK(next != first && catalog.size() == 2);
                    completed_bool = true;
                    break;
                } catch (const std::bad_alloc&) {
                    probe::cancel_failure();
                    failed_bool = true;
                    LO6RS_TEST_CHECK(catalog.size() == 1 && catalog.findId("old") == first &&
                                     catalog.resident(first) && catalog.get(first) == 3);
                    bool absent_bool = false;
                    try {
                        (void)catalog.findId("new");
                    } catch (const std::out_of_range&) {
                        absent_bool = true;
                    }
                    LO6RS_TEST_CHECK(absent_bool);
                }
            }
            LO6RS_TEST_CHECK(failed_bool && completed_bool);
            std::cerr << "catalog failure: append contract passed\n";
            // Failed reinstatement must preserve the canonical tombstone.
            std::cerr << "catalog failure: reinstatement contract\n";
            failed_bool = completed_bool = false;
            for (std::size_t n = 0; n < 64; ++n) {
                resources::DynamicResourceList<int, CTag> catalog({"faults", "Faults"});
                auto first =
                    catalog.append({"old", "Old"}, [] { return std::make_unique<int>(3); });
                auto other =
                    catalog.append({"other", "Other"}, [] { return std::make_unique<int>(5); });
                catalog.preload(other);
                catalog.erase(first);
                std::cerr << "catalog failure: reinstate allocation " << n << '\n';
                probe::fail_after(n);
                try {
                    auto restored =
                        catalog.append({"alias", "Old"}, [] { return std::make_unique<int>(4); });
                    probe::cancel_failure();
                    LO6RS_TEST_CHECK(restored == first && catalog.extent() == 2 &&
                                     catalog.size() == 2);
                    LO6RS_TEST_CHECK(!catalog.resident(restored) && catalog.count(restored) == 0);
                    completed_bool = true;
                    break;
                } catch (const std::bad_alloc&) {
                    probe::cancel_failure();
                    LO6RS_TEST_CHECK(catalog.extent() == 2 && catalog.size() == 1 &&
                                     catalog.deleted(first));
                    LO6RS_TEST_CHECK(catalog.findId("other") == other && catalog.resident(other));
                    for (auto name_ptr : {"old", "alias"}) {
                        bool absent_bool = false;
                        try {
                            (void)catalog.findId(name_ptr);
                        } catch (const std::out_of_range&) {
                            absent_bool = true;
                        }
                        LO6RS_TEST_CHECK(absent_bool);
                    }
                    bool absent_bool = false;
                    try {
                        (void)catalog.findCanonicalId("Old");
                    } catch (const std::out_of_range&) {
                        absent_bool = true;
                    }
                    LO6RS_TEST_CHECK(absent_bool);
                    LO6RS_TEST_CHECK(catalog.append({"retry", "Old"}, [] {
                        return std::make_unique<int>(4);
                    }) == first);
                    LO6RS_TEST_CHECK(catalog.findCanonicalId("Old") == first &&
                                     catalog.get(first) == 4);
                    failed_bool = true;
                }
            }
            LO6RS_TEST_CHECK(failed_bool && completed_bool);
        } else if (test == "editor_failure") {
            std::cerr << "editor failure: undo and redo rollback\n";
            CItem item;
            editor::CSession session;
            session.select(item);
            session.edit("value", 9);
            LO6RS_TEST_CHECK(session.undo() && item.m_value == 7);
            probe::fail();
            bool failed_bool = false;
            try {
                session.edit("value", 8);
            } catch (const std::bad_alloc&) {
                failed_bool = true;
            }
            LO6RS_TEST_CHECK(failed_bool && item.m_value == 7);
            LO6RS_TEST_CHECK(session.redo() && item.m_value == 9);
            std::cerr << "editor failure: undo and redo contract passed\n";
            // Discard mode never keeps a successful scalar edit's snapshots.
            // A failed allocation in a grouped edit must still roll back.
            std::cerr << "editor failure: grouped edit contract\n";
            bool completed_bool = false;
            std::size_t failures = 0;
            for (std::size_t n = 0; n < 64 && !completed_bool; ++n) {
                const auto baseline = probe::outstanding();
                {
                    CItem transient;
                    editor::CSession edit(editor::HistoryRetention::DISCARD);
                    edit.select(transient);
                    const auto before = probe::outstanding();
                    edit.edit("value", 10);
                    LO6RS_TEST_CHECK(probe::outstanding() == before && !edit.undo());
                    std::cerr << "editor failure: grouped edit allocation " << n << '\n';
                    probe::fail_after(n);
                    try {
                        edit.transaction([](editor::CSession& e) {
                            e.edit("value", 11);
                            e.edit("value", 12);
                        });
                        probe::cancel_failure();
                        LO6RS_TEST_CHECK(transient.m_value == 12);
                        completed_bool = true;
                    } catch (const std::bad_alloc&) {
                        probe::cancel_failure();
                        ++failures;
                        LO6RS_TEST_CHECK(transient.m_value == 10);
                        edit.edit("value", 13);
                        LO6RS_TEST_CHECK(transient.m_value == 13);
                    }
                    LO6RS_TEST_CHECK(!edit.undo() && !edit.redo());
                }
                LO6RS_TEST_CHECK(probe::outstanding() == baseline);
            }
            LO6RS_TEST_CHECK(completed_bool && failures > 0);
        } else if (test == "zero") {
            auto baseline = probe::outstanding();
            memory::CAllocator<int> a;
            auto ptr = a.allocate(0);
            a.deallocate(ptr, 0);
            LO6RS_TEST_CHECK(probe::outstanding() == baseline);
        } else
            return 2;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
