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
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
using namespace lo6rs;
struct alignas(128) CItem final : CObject {
    int value = 7;
    memory::Vector<int> numbers{1, 2, 3};
    LO6RS_DECLARE_CLASS(CItem, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CItem, "Item", "Item") LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(numbers, "Numbers",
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
    int value = 42;
};
int main(int argc, char** argv) {
    configure_noninteractive_test_errors();
    try {
        CHECK(argc == 2);
        std::string_view test = argv[1];
        if (test == "startup") {
            CHECK(probe::initialization_count() == 1 && probe::count() > 0);
            CHECK(CItem::staticClassInfo().name().m_human == "Item");
        } else if (test == "location") {
            auto line = static_cast<unsigned>(__LINE__ + 1);
            auto p = memory::allocate(17, alignof(int));
            CHECK(probe::line() == line);
            CHECK(std::strstr(probe::file(), "main.cpp"));
            memory::deallocate(p, 17, alignof(int));
        } else if (test == "containers") {
            auto baseline = probe::outstanding();
            auto count = probe::count();
            {
                memory::Vector<CAligned> v;
                v.resize(9);
                CHECK(reinterpret_cast<std::uintptr_t>(v.data()) % alignof(CAligned) == 0);
                std::list<int, memory::CAllocator<int>> l{1, 2, 3};
                auto copy = l;
                CHECK(copy == l);
                memory::UnorderedMap<int, int> map;
                map.emplace(4, 5);
                CHECK(map.at(4) == 5);
                CHECK(probe::count() > count);
            }
            CHECK(probe::outstanding() == baseline);
        } else if (test == "shared") {
            auto baseline = probe::outstanding();
            std::weak_ptr<CAligned> weak;
            {
                auto p = memory::make_shared<CAligned>();
                weak = p;
                CHECK(p->value == 42);
                CHECK(reinterpret_cast<std::uintptr_t>(p.get()) % alignof(CAligned) == 0);
            }
            CHECK(weak.expired());
            CHECK(probe::outstanding() > baseline);
            weak.reset();
            CHECK(probe::outstanding() == baseline);
        } else if (test == "overflow") {
            memory::CAllocator<CAligned> a;
            auto count = probe::count();
            bool threw = false;
            try {
                (void)a.allocate(std::numeric_limits<std::size_t>::max() / sizeof(CAligned) + 1);
            } catch (const std::bad_array_new_length&) {
                threw = true;
            }
            CHECK(threw && probe::count() == count);
        } else if (test == "failure") {
            memory::Vector<int> v{1, 2, 3};
            auto count = probe::outstanding();
            probe::fail();
            bool threw = false;
            try {
                v.reserve(v.capacity() + 100);
            } catch (const std::bad_alloc&) {
                threw = true;
            }
            CHECK(threw && v.size() == 3 && v[2] == 3 && probe::outstanding() == count);
        } else if (test == "objects") {
            auto baseline = probe::outstanding();
            auto count = probe::count();
            {
                auto p = CItem::staticClassInfo().create();
                CHECK(dynamic_cast<CItem&>(*p).value == 7);
                CHECK(reinterpret_cast<std::uintptr_t>(p.get()) % alignof(CItem) == 0);
                CHECK(probe::count() > count);
            }
            CHECK(probe::outstanding() == baseline);
        } else if (test == "constructor_failure") {
            auto baseline = probe::outstanding();
            bool threw = false;
            try {
                (void)new CThrowing;
            } catch (int) {
                threw = true;
            }
            CHECK(threw && probe::outstanding() == baseline);
        } else if (test == "ordinary_constructor_failure") {
            auto baseline = probe::outstanding();
            bool threw = false;
            try {
                (void)new COrdinaryThrowing;
            } catch (int) {
                threw = true;
            }
            CHECK(threw && probe::outstanding() == baseline);
        } else if (test == "unique") {
            auto baseline = probe::outstanding();
            {
                auto p = memory::make_unique<CAligned>();
                CHECK(p->value == 42);
                CHECK(reinterpret_cast<std::uintptr_t>(p.get()) % alignof(CAligned) == 0);
            }
            CHECK(probe::outstanding() == baseline);
            bool threw = false;
            try {
                (void)memory::make_unique<CThrowing>();
            } catch (int) {
                threw = true;
            }
            CHECK(threw && probe::outstanding() == baseline);
        } else if (test == "adoption") {
            auto baseline = probe::outstanding();
            {
                auto p = memory::share(CItem::staticClassInfo().create());
                CHECK(p->shared_from_this() == p);
            }
            CHECK(probe::outstanding() == baseline);
            CHECK(!memory::share(std::unique_ptr<CItem>{}));
        } else if (test == "adoption_failure") {
            auto baseline = probe::outstanding();
            auto p = CItem::staticClassInfo().create();
            probe::fail();
            bool threw = false;
            try {
                (void)memory::share(std::move(p));
            } catch (const std::bad_alloc&) {
                threw = true;
            }
            CHECK(threw && !p && probe::outstanding() == baseline);
        } else if (test == "catalog") {
            struct CTag {
                using Dependencies = resources::CDependencies<>;
            };
            {
                resources::DynamicResourceList<CItem, CTag> catalog({"items", "Items"});
                auto id = catalog.append({"one", "One"}, [] { return std::make_unique<CItem>(); });
                CHECK(!catalog.resident(id));
                auto baseline = probe::outstanding();
                auto count = probe::count();
                catalog.preload(id);
                CHECK(catalog.resident(id) && probe::count() > count);
                CHECK(catalog.purge() == 1 && !catalog.resident(id) &&
                      probe::outstanding() == baseline);
            }
        } else if (test == "reflected_sequence") {
            CItem obj;
            editor::CSession session;
            session.select(obj);
            session.edit("numbers", memory::Vector<int>{4, 5});
            CHECK(obj.numbers.size() == 2 && obj.numbers[0] == 4);
            CHECK(session.undo() && obj.numbers.size() == 3);
            for (auto f : serialization::formats()) {
                std::stringstream out;
                serialization::write_object(out, obj, *f);
                CItem restored;
                restored.numbers.clear();
                serialization::read_object(out, restored, *f);
                CHECK(restored.numbers == obj.numbers);
            }
        } else if (test == "catalog_failure") {
            std::cerr << "catalog failure: append rollback\n";
            struct CTag {
                using Dependencies = resources::CDependencies<>;
            };
            bool failed = false, completed = false;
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
                    CHECK(next != first && catalog.size() == 2);
                    completed = true;
                    break;
                } catch (const std::bad_alloc&) {
                    probe::cancel_failure();
                    failed = true;
                    CHECK(catalog.size() == 1 && catalog.findId("old") == first &&
                          catalog.resident(first) && catalog.get(first) == 3);
                    bool absent = false;
                    try {
                        (void)catalog.findId("new");
                    } catch (const std::out_of_range&) {
                        absent = true;
                    }
                    CHECK(absent);
                }
            }
            CHECK(failed && completed);
            std::cerr << "catalog failure: append contract passed\n";
            // Failed reinstatement must preserve the canonical tombstone.
            std::cerr << "catalog failure: reinstatement contract\n";
            failed = completed = false;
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
                    CHECK(restored == first && catalog.extent() == 2 && catalog.size() == 2);
                    CHECK(!catalog.resident(restored) && catalog.count(restored) == 0);
                    completed = true;
                    break;
                } catch (const std::bad_alloc&) {
                    probe::cancel_failure();
                    CHECK(catalog.extent() == 2 && catalog.size() == 1 && catalog.deleted(first));
                    CHECK(catalog.findId("other") == other && catalog.resident(other));
                    for (auto name : {"old", "alias"}) {
                        bool absent = false;
                        try {
                            (void)catalog.findId(name);
                        } catch (const std::out_of_range&) {
                            absent = true;
                        }
                        CHECK(absent);
                    }
                    bool absent = false;
                    try {
                        (void)catalog.findCanonicalId("Old");
                    } catch (const std::out_of_range&) {
                        absent = true;
                    }
                    CHECK(absent);
                    CHECK(catalog.append({"retry", "Old"},
                                         [] { return std::make_unique<int>(4); }) == first);
                    CHECK(catalog.findCanonicalId("Old") == first && catalog.get(first) == 4);
                    failed = true;
                }
            }
            CHECK(failed && completed);
        } else if (test == "editor_failure") {
            std::cerr << "editor failure: undo and redo rollback\n";
            CItem item;
            editor::CSession session;
            session.select(item);
            session.edit("value", 9);
            CHECK(session.undo() && item.value == 7);
            probe::fail();
            bool failed = false;
            try {
                session.edit("value", 8);
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            CHECK(failed && item.value == 7);
            CHECK(session.redo() && item.value == 9);
            std::cerr << "editor failure: undo and redo contract passed\n";
            // Discard mode never keeps a successful scalar edit's snapshots.
            // A failed allocation in a grouped edit must still roll back.
            std::cerr << "editor failure: grouped edit contract\n";
            bool completed = false;
            std::size_t failures = 0;
            for (std::size_t n = 0; n < 64 && !completed; ++n) {
                const auto baseline = probe::outstanding();
                {
                    CItem transient;
                    editor::CSession edit(editor::HistoryRetention::DISCARD);
                    edit.select(transient);
                    const auto before = probe::outstanding();
                    edit.edit("value", 10);
                    CHECK(probe::outstanding() == before && !edit.undo());
                    std::cerr << "editor failure: grouped edit allocation " << n << '\n';
                    probe::fail_after(n);
                    try {
                        edit.transaction([](editor::CSession& e) {
                            e.edit("value", 11);
                            e.edit("value", 12);
                        });
                        probe::cancel_failure();
                        CHECK(transient.value == 12);
                        completed = true;
                    } catch (const std::bad_alloc&) {
                        probe::cancel_failure();
                        ++failures;
                        CHECK(transient.value == 10);
                        edit.edit("value", 13);
                        CHECK(transient.value == 13);
                    }
                    CHECK(!edit.undo() && !edit.redo());
                }
                CHECK(probe::outstanding() == baseline);
            }
            CHECK(completed && failures > 0);
        } else if (test == "zero") {
            auto baseline = probe::outstanding();
            memory::CAllocator<int> a;
            auto p = a.allocate(0);
            a.deallocate(p, 0);
            CHECK(probe::outstanding() == baseline);
        } else
            return 2;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
