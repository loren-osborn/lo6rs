#include <lo6rs/reflection.hpp>
#include <lo6rs/detail/object_traversal.hpp>
#include <iostream>
#include <utility>

namespace probe {
std::size_t outstanding();
void fail_after(std::size_t n);
void cancel_failure();
} // namespace probe

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

static_assert(std::is_aggregate_v<CContext>);
struct Node : CObject {
    const CClassInfo& classInfo() const override {
        return CObject::staticClassInfo();
    }
};

// A failed binding must leave both directions of the identity mapping intact.
// Sweep every allocation, not a particular implementation's node/bucket order.
template <class Object> void binding_failure_sweep(Object& target) {
    Node existing, observer;
    bool succeeded = false;
    std::size_t failures = 0;
    for (std::size_t n = 0; n < 32 && !succeeded; ++n) {
        const auto before = probe::outstanding();
        {
            CContext c;
            c.bind("existing", existing);
            c.bind("observer", std::as_const(observer));
            auto check_existing = [&] {
                CHECK(c.objects.at("existing") == &existing);
                CHECK(c.const_objects.at("observer") == &observer);
                CHECK(c.object_ids.at(&existing) == "existing");
                CHECK(c.object_ids.at(&observer) == "observer");
            };
            auto check_target = [&] {
                check_existing();
                CHECK(c.object_ids.size() == 3 && c.object_ids.at(&target) == "target");
                if constexpr (std::is_const_v<Object>) {
                    CHECK(c.objects.size() == 1 && c.const_objects.size() == 2);
                    CHECK(c.const_objects.at("target") == &target);
                } else {
                    CHECK(c.objects.size() == 2 && c.const_objects.size() == 1);
                    CHECK(c.objects.at("target") == &target);
                }
            };
            probe::fail_after(n);
            try {
                c.bind("target", target);
                probe::cancel_failure();
                check_target();
                succeeded = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                ++failures;
                check_existing();
                CHECK(c.objects.size() == 1 && c.const_objects.size() == 1 &&
                      c.object_ids.size() == 2);
                CHECK(!c.objects.contains("target") && !c.const_objects.contains("target") &&
                      !c.object_ids.contains(&target));
                // In particular, a failure must not poison a later retry.
                c.bind("target", target);
                check_target();
            }
        }
        CHECK(probe::outstanding() == before);
    }
    CHECK(succeeded && failures > 0);
}

static void invalid_bindings() {
    Node a, b;
    CContext c;
    c.bind("a", a);
    auto reject = [&](std::string id, auto& obj) {
        bool rejected = false;
        try {
            c.bind(std::move(id), obj);
        } catch (const CError&) {
            rejected = true;
        }
        CHECK(rejected);
        CHECK(c.objects.size() == 1 && c.const_objects.empty() && c.object_ids.size() == 1);
        CHECK(c.objects.at("a") == &a && c.object_ids.at(&a) == "a");
    };
    reject("", b);
    reject("", std::as_const(b));
    reject("a", b);
    reject("a", std::as_const(b));
    reject("b", a);
    reject("b", std::as_const(a));
}

// The shared traversal publishes a native address and an ordered graph node
// together. Failure of either allocation must permit a clean retry.
static void traversal_failure_sweep() {
    using namespace lo6rs::serialization::detail;
    Node existing, target;
    bool succeeded = false;
    std::size_t failures = 0;
    for (std::size_t n = 0; n < 32 && !succeeded; ++n) {
        const auto before = probe::outstanding();
        {
            CObjectWriteTraversal graph(TraversalTopology::GRAPH);
            graph.retain_identity(existing, "existing");
            CHECK(graph.begin_definition(existing, 2));
            probe::fail_after(n);
            try {
                graph.retain_identity(target, "target");
                probe::cancel_failure();
                succeeded = true;
            } catch (const std::bad_alloc&) {
                probe::cancel_failure();
                ++failures;
                CHECK(graph.node_count() == 1 && &graph.node(0) == &existing);
                CHECK(graph.identity(0) == "existing");
                graph.retain_identity(target, "target");
            }
            CHECK(graph.node_count() == 2 && &graph.node(1) == &target);
            CHECK(graph.identity(1) == "target" && graph.begin_definition(target, 2));
            CHECK(!graph.begin_definition(existing, 2));
        }
        CHECK(probe::outstanding() == before);
    }
    CHECK(succeeded && failures > 0);
}

int main() {
    try {
        Node target;
        binding_failure_sweep(target);
        binding_failure_sweep(std::as_const(target));
        invalid_bindings();
        traversal_failure_sweep();
        std::cout << "context and traversal identity publication failure sweeps passed\n";
    } catch (const std::exception& error) {
        probe::cancel_failure();
        std::cerr << error.what() << '\n';
        return 1;
    }
}
